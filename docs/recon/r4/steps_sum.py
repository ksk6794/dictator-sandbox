"""R4's steps every way: one line a setting of a sweep, summed over its step scenarios by docs/recon/r4/steps_measure.py: the feet's slide in
all and the worst foot, the runs that did not end standing, the mean of the pelvis's and the feet's mean distance from the clip, the world's
mean help while led (body weights) and the largest command jump.
   python -I docs/recon/r4/steps_sum.py <the sweep's folder, e.g. Saved/Sweeps/r4s_d> [scenario filter, a substring]"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sweep = sys.argv[1]
only = sys.argv[2] if len(sys.argv) > 2 else ''
runs = os.path.join(sweep, 'runs')
for setting in sorted(os.listdir(runs)):
    out = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'steps_measure.py'), os.path.join(runs, setting)], capture_output=True,
                         text=True).stdout.splitlines()
    left = right = worst = 0.0
    down = 0
    n = 0
    pelvis = []
    feet = []
    world = []
    jump = 0.0
    name = ''
    keep = False
    for line in out:
        head = re.match(r'(\S+): (\w+), fell (\w+).*world ([\d.]+) mean.*jump ([\d.]+) N', line)
        if head:
            name = head.group(1)
            keep = only in name
            if keep:
                n += 1
                down += head.group(2) != 'standing'
                world.append(float(head.group(4)))
                jump = max(jump, float(head.group(5)))
            continue
        if not keep:
            continue
        slid = re.search(r'slid: left ([\d.]+) cm, right ([\d.]+)', line)
        if slid:
            a, b = float(slid.group(1)), float(slid.group(2))
            left += a
            right += b
            worst = max(worst, a, b)
        lead = re.search(r'pelvis ([\d.]+) cm mean.*foot_l ([\d.]+) cm mean.*foot_r ([\d.]+) cm mean', line)
        if lead:
            pelvis.append(float(lead.group(1)))
            feet.append(0.5 * (float(lead.group(2)) + float(lead.group(3))))
    mean = lambda v: sum(v) / len(v) if v else 0.0
    print('setting %s: %d runs; slid %.0f cm (left %.0f, right %.0f), worst foot %.1f; not standing %d; from the clip: pelvis %.1f, feet %.1f cm; '
          'world %.1f weights; jump %.0f N*m' % (setting, n, left + right, left, right, worst, down, mean(pelvis), mean(feet), mean(world), jump))
