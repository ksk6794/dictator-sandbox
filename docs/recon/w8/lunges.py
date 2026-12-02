"""Window 8, R4: a table of steps asked of a standing body (no blow), 8 ways at 40, 50 and 58 cm, by the foot on that side, to see
whether the body can stand its own long step without the stagger's hold.
   python -I docs/recon/w8/lunges.py                 writes Saved/Recon/w8/lunges/*.json (for Tools/sweep.ps1 -Files)
   python -I docs/recon/w8/lunges.py read <sweep>    falls by set and by length"""
import collections
import copy
import glob
import json
import math
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'lunges')

if len(sys.argv) > 2 and sys.argv[1] == 'read':
    table = collections.defaultdict(lambda: collections.Counter())
    for f in glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'runs', '*', 'lunge_*', 'metrics.json')):
        parts = f.replace(os.sep, '/').split('/')
        d = json.load(open(f, encoding='utf-8-sig'))
        if 'metrics' not in d:
            continue
        length = parts[-2].split('_')[-1]
        table[parts[-3]][length + (' fell' if d['metrics'].get('fell') else ' stood')] += 1
    for key in sorted(table):
        c = table[key]
        print(key, ' '.join('%s cm: %d of %d fell' % (n, c[n + ' fell'], c[n + ' fell'] + c[n + ' stood']) for n in ('40', '50', '58')))
    sys.exit(0)

base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
os.makedirs(OUT, exist_ok=True)
count = 0
for deg in range(0, 360, 45):
    # The body faces +y; 0 is forward, 90 to its left (-x), 180 back.
    a = math.radians(deg)
    way = (-math.sin(a), math.cos(a))
    foot = 'foot_l' if way[0] < -0.01 else ('foot_r' if way[0] > 0.01 else ('foot_l' if deg == 0 else 'foot_r'))
    for cm in (40, 50, 58):
        d = copy.deepcopy(base)
        d['name'] = 'lunge_%03d_%d' % (deg, cm)
        for e in d['events']:
            if e['type'] == 'step':
                e['body'] = foot
                e['offset_cm'] = [round(way[0] * cm, 1), round(way[1] * cm, 1), 0]
        d['expect'] = {}
        json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
        count += 1
print(count, 'scenarios ->', OUT)
