"""R4 after the owner's look at the struck step made again: a sweep of struck led steps summed, a row a run and a setting.
   python -I docs/recon/r4/calm_sum.py <sweep name>
For each: the time it teeters on one foot in the first 1.5 s (one foot loaded, the centre of mass 8 cm or more outside it), the trunk's largest lean from upright (pelvis to neck) from 0.3 to 2.0 s after it and its largest lean back (the struck steps of
Saved/Recon/r4/hitmany face +y), the steps after the hit, the longest, a step that crosses round the other foot, when it stood, whether it fell, the head's fastest
turn and its largest swing back and forth after the hit's first 0.1 s, and how far each hand went out to the side at most. Read only."""
import csv
import glob
import json
import math
import os
import re
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
HERE = os.path.dirname(os.path.abspath(__file__))


def main():
    root = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
    by_set = {}
    for run in sorted(glob.glob(os.path.join(root, '*', '*'))):
        log = open(os.path.join(run, 'run.log'), encoding='utf-8', errors='replace').read()
        spec = json.load(open(os.path.join(run, 'metrics.json'), encoding='utf-8-sig'))
        hit = re.search(r'at ([\d.]+) s: the lead finishes the step', log) or re.search(r'dropped at ([\d.]+) s', log)
        t0 = float(hit.group(1)) if hit else 4.0
        steps = [(float(a), float(b)) for a, b in re.findall(r'step \d with foot_\w at ([\d.]+) s, ([\d.]+) cm', log) if float(a) >= t0]
        cross = len(re.findall(r'round the other foot', log))
        stood = [float(x) for x in re.findall(r'standing at ([\d.]+) s \(centre', log)]
        fell = 'falling at' in log or bool(re.search(r'\blying at', log))
        out = subprocess.run([sys.executable, '-I', os.path.join(HERE, 'head_arms.py'), run, str(t0 + 0.1), str(t0 + 2.5)], capture_output=True,
                             text=True).stdout.splitlines()[1:]
        rows = [[float(x) for x in line.replace('|', ' ').split()] for line in out if line.strip()]
        fastest = max(r[4] for r in rows) if rows else 0.0
        swing = (max(r[2] for r in rows) - min(r[2] for r in rows)) if rows else 0.0
        hand_out = max(max(r[6], r[8]) for r in rows) if rows else 0.0
        teeter = 0.0
        prev = None
        for x in csv.DictReader(open(os.path.join(run, 'series.csv'), encoding='utf-8')):
            t = float(x['t'])
            if prev is not None and t0 <= t <= t0 + 1.5 and x['feet'] == '1' and x['com_margin_cm'] and float(x['com_margin_cm']) <= -8.0:
                teeter += t - prev
            prev = t
        lean = 0.0
        back = 0.0
        for c in json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))['checkpoints']:
            if t0 + 0.3 <= c['t'] <= t0 + 2.0:
                b = {x['bone']: x['p'] for x in c['bodies']}
                d = [b['neck_01'][i] - b['pelvis'][i] for i in range(3)]
                size = math.sqrt(sum(x * x for x in d)) or 1.0
                lean = max(lean, math.degrees(math.acos(d[2] / size)))
                back = max(back, math.degrees(math.asin(max(-1.0, min(1.0, -d[1] / size)))))
        setting = os.path.basename(os.path.dirname(run))
        name = os.path.basename(run)
        line = '%-12s lean %4.1f back %4.1f teeter %.2f s steps %d longest %5.1f cross %d stood %5s fell %-5s head %4.0f deg/s swing %4.1f hands out %4.1f' % (
            name, lean, back, teeter, len(steps), max([s[1] for s in steps] or [0.0]), cross, ('%.2f' % (stood[-1] - t0)) if stood else '-', fell, fastest, swing,
            hand_out)
        by_set.setdefault(setting, []).append((line, len(steps), cross, fell, fastest, swing, hand_out, teeter, lean, back))
    for setting, rows in sorted(by_set.items()):
        print('== setting', setting)
        for row in rows:
            print('  ' + row[0])
        n = len(rows)
        print('  sum: lean %.1f deg, back %.1f, teeter %.2f s, steps %.1f a run, %d crossing, %d fell, head %.0f deg/s, swing %.1f, hands out %.1f' % (
            sum(r[8] for r in rows) / n, sum(r[9] for r in rows) / n, sum(r[7] for r in rows) / n, sum(r[1] for r in rows) / n, sum(r[2] for r in rows), sum(1 for r in rows if r[3]), sum(r[4] for r in rows) / n,
            sum(r[5] for r in rows) / n, sum(r[6] for r in rows) / n))


if __name__ == '__main__':
    main()
