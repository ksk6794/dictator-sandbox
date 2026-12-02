"""Window 8, R4: a search over today's step and leg values without the stagger's hold, on the push matrix's row of 80 N*s (40 blows).
   python -I docs/recon/w8/row80.py sets <file>     writes the -Sets string for Tools/sweep.ps1 (one set a line in <file>)
   python -I docs/recon/w8/row80.py read <sweep>    prints the falls of each set, fewest first"""
import glob
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HOLD0 = 'states.stagger.assist.pelvis.angular_nm_per_rad=0'

if sys.argv[1] == 'sets':
    lines = [l.strip() for l in open(sys.argv[2], encoding='utf-8') if l.strip() and not l.startswith('#')]
    print('|'.join(HOLD0 + (',' + l if l != '-' else '') for l in lines))
    sys.exit(0)

runs = {}
for f in glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'runs', '*', '*', 'metrics.json')):
    parts = f.replace(os.sep, '/').split('/')
    d = json.load(open(f, encoding='utf-8-sig'))
    if 'metrics' not in d:
        continue
    runs.setdefault(parts[-3], []).append(bool(d['metrics'].get('fell')))
table = json.load(open(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'sweep.json'), encoding='utf-8-sig')) if os.path.exists(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'sweep.json')) else None
names = {}
if table:
    for i, s in enumerate(table.get('sets', [])):
        names['%03d' % (i + 1)] = s if isinstance(s, str) else json.dumps(s)
for key in sorted(runs, key=lambda k: sum(runs[k])):
    print('%s  %2d of %d fell  %s' % (key, sum(runs[key]), len(runs[key]), names.get(key, '')[:150]))
