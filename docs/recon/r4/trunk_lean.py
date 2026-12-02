"""Decision 247: how far the trunk leans forward in a led walk and in its clip. The body's lean from its trace (the pelvis to the chest,
spine_04, from the vertical along the body's way +y, degrees, every 0.1 s); the clip's from the log line the lead writes as it is laid
("clip at T s: ... trunk L"), at the clip's own time; the lead's start in the run is taken from the log ("is asked for at T s").
   python -I docs/recon/r4/trunk_lean.py <run dir>"""
import json
import math
import os
import re
import sys

run = sys.argv[1]
log = open(os.path.join(run, 'run.log'), encoding='utf-8', errors='replace').read()
start = float(re.search(r'at 0\.00 s is asked for at ([\d.]+) s', log).group(1))
clip = {}
for m in re.finditer(r'clip at ([\d.]+) s: .*?trunk ([-+\d.]+)', log):
    t = round(float(m.group(1)), 2)
    if t in clip:
        break
    clip[t] = float(m.group(2))
cps = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))['checkpoints']
rows = []
for cp in cps:
    t = cp['t']
    if abs(t * 10 - round(t * 10)) > 0.006 or t < start - 0.05:
        continue
    b = {x['bone']: x['p'] for x in cp['bodies']}
    v = [b['spine_04'][i] - b['pelvis'][i] for i in range(3)]
    lean = math.degrees(math.atan2(v[1], v[2]))
    c = clip.get(round(t - start, 1))
    rows.append((t, lean, c))
for t, lean, c in rows:
    print('%.1f  body %+5.1f  clip %s' % (t, lean, '%+5.1f' % c if c is not None else '  -'))
both = [(l, c) for _, l, c in rows if c is not None]
if both:
    print('mean: body %+.1f, clip %+.1f (over the clip\'s first %.1f s)' % (sum(l for l, _ in both) / len(both), sum(c for _, c in both) / len(both), len(both) / 10.0))
