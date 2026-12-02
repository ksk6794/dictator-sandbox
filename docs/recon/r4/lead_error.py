"""Decision 246: how closely a led body follows its clip, read from the run's log ("led at T s: pelvis ... along ... across ... up; foot_l ...;
foot_r ..."): for the pelvis and each foot, the mean and the largest distance from where the clip has it, over the lead.
   python -I docs/recon/r4/lead_error.py <run.log>"""
import math
import re
import sys

parts = {'pelvis': [], 'foot_l': [], 'foot_r': []}
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    if 'led at' not in line:
        continue
    for name in parts:
        m = re.search(name + r' ([-+\d.]+) along ([-+\d.]+) across ([-+\d.]+) up', line)
        if m:
            a, b, c = (float(x) for x in m.groups())
            parts[name].append(math.sqrt(a * a + b * b + c * c))
print('; '.join('%s %.1f cm mean, %.1f most' % (name, sum(v) / len(v), max(v)) for name, v in parts.items() if v))
