# FR-67, step 1: which blow fells the body. Reads a push matrix run over a ladder of impulses (Tools\push-matrix.ps1
# -Impulses "40,...,200" -Out <dir>) and prints, body by body, how many of the eight directions fell at each impulse,
# and the knockdowns run (Tools\knockdowns.ps1 -Impulses ... -Out <dir>) the same by direction.
#   python -I docs\recon\body70\fall_ladder.py <matrix dir> [<knockdowns dir>]
import collections
import json
import os
import sys

matrix = json.load(open(os.path.join(sys.argv[1], 'matrix.json'), encoding='utf-8-sig'))
falls = collections.defaultdict(lambda: collections.defaultdict(int))
impulses = sorted({int(r['impulse_ns']) for r in matrix['results']})
for run in matrix['results']:
    outcome = run.get('outcome') or run.get('result')
    if outcome == 'fell':
        falls[run['body']][int(run['impulse_ns'])] += 1
print('push matrix, falls of 8 directions')
print('%-10s' % 'body' + ''.join('%6d' % i for i in impulses))
for body in matrix['bodies']:
    print('%-10s' % body + ''.join('%6d' % falls[body][i] for i in impulses))
if len(sys.argv) > 2:
    knock = json.load(open(os.path.join(sys.argv[2], 'knockdowns.json'), encoding='utf-8-sig'))
    rows = knock.get('results') or knock.get('runs')
    by = collections.defaultdict(dict)
    for run in rows:
        by[int(run['angle'])][int(run['impulse_ns'])] = 'F' if run.get('fell') else 's'
    kimp = sorted({i for v in by.values() for i in v})
    print('knockdowns (chest), F fell / s stood')
    print('%-6s' % 'angle' + ''.join('%5d' % i for i in kimp))
    for angle in sorted(by):
        print('%-6d' % angle + ''.join('%5s' % by[angle].get(i, '-') for i in kimp))
