"""Decision 246: whether a led walk stands on its toes. For every frame in which the floor pushes a foot with more than 200 N, the foot's
tilt from how it stood at the run's start (the toe's way, +y, turned about a level axis; - toe down): the share of such frames with the toe
down by more than 15 degrees, the mean tilt and the most. The sample's walk has its loaded foot flat (within 10 degrees) but at the heel's
strike (toe up) and the push off (toe down, the load leaving it).
   python -I docs/recon/r4/foot_pitch.py <run dir> <from s> <to s>"""
import csv
import json
import math
import os
import sys


def rotate(q, v):
    x, y, z, w = q
    cx, cy, cz = y * v[2] - z * v[1], z * v[0] - x * v[2], x * v[1] - y * v[0]
    ccx, ccy, ccz = y * cz - z * cy, z * cx - x * cz, x * cy - y * cx
    return (v[0] + 2 * (w * cx + ccx), v[1] + 2 * (w * cy + ccy), v[2] + 2 * (w * cz + ccz))


run, t0, t1 = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
cps = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))['checkpoints']
force = {round(float(r['t']), 3): (float(r['foot_left_n']), float(r['foot_right_n']))
         for r in csv.DictReader(open(os.path.join(run, 'series.csv'), encoding='utf-8-sig'))}


def body(cp, name):
    for b in cp['bodies']:
        if b['bone'] == name:
            return b['p'], b['q']


local = {}
for name in ('foot_l', 'foot_r'):
    q = body(cps[0], name)[1]
    local[name] = rotate((-q[0], -q[1], -q[2], q[3]), (0.0, 1.0, 0.0))
out = []
for side, name in enumerate(('foot_l', 'foot_r')):
    tilts = []
    for cp in cps:
        if t0 - 1e-6 <= cp['t'] <= t1 + 1e-6 and force.get(round(cp['t'], 3), (0.0, 0.0))[side] > 200:
            f = rotate(body(cp, name)[1], local[name])
            tilts.append(math.degrees(math.asin(max(-1.0, min(1.0, f[2])))))
    if tilts:
        out.append('%s: %d loaded frames, on the toe %.0f%%, tilt mean %+.1f, most toe down %+.1f' % (
            name, len(tilts), 100.0 * sum(1 for t in tilts if t < -15.0) / len(tilts), sum(tilts) / len(tilts), min(tilts)))
print('; '.join(out))
