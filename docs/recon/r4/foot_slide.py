"""Decision 245: how far each foot slides on the floor in a led walk. The point of the sole that touches is followed, not the ankle (a heel
that rises turns the ankle forward over a toe that stays): the toe's and the heel's points are fixed on the foot's body as it stands at the
run's start (14 cm ahead of the ankle and 7 down, 5 behind and 7 down, along the body's facing +y), and in every frame the lower of the two,
that is within 1.5 cm of where it stood in two frames running while the floor pushes the foot with more than 150 N adds what it moved
along the floor (the middle of both while the sole is flat; moves under 0.05 cm a frame, a foot's tremble, are left out; the lower of the
two points alone jumped 19 cm as a flat sole tipped from heel to toe).
   python -I docs/recon/r4/foot_slide.py <run dir> <from s> <to s>"""
import csv
import json
import math
import os
import sys


def rotate(q, v):
    x, y, z, w = q
    # v + 2w(q x v) + 2 q x (q x v)
    cx, cy, cz = y * v[2] - z * v[1], z * v[0] - x * v[2], x * v[1] - y * v[0]
    ccx, ccy, ccz = y * cz - z * cy, z * cx - x * cz, x * cy - y * cx
    return (v[0] + 2 * (w * cx + ccx), v[1] + 2 * (w * cy + ccy), v[2] + 2 * (w * cz + ccz))


def inverse(q):
    return (-q[0], -q[1], -q[2], q[3])


run, t0, t1 = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
cps = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))['checkpoints']
rows = list(csv.DictReader(open(os.path.join(run, 'series.csv'), encoding='utf-8-sig')))
force = {round(float(r['t']), 3): (float(r['foot_left_n']), float(r['foot_right_n'])) for r in rows}


def body(cp, name):
    for b in cp['bodies']:
        if b['bone'] == name:
            return b['p'], b['q']


points = {}
floor = {}
for name in ('foot_l', 'foot_r'):
    p, q = body(cps[0], name)
    local = []
    for off in ((0.0, 14.0, -7.0), (0.0, -5.0, -7.0)):
        local.append(rotate(inverse(q), off))
    points[name] = local
    floor[name] = p[2] - 7.0


def soles(cp, name):
    """The toe's and the heel's points of the foot, in the world."""
    p, q = body(cp, name)
    out = []
    for local in points[name]:
        r = rotate(q, local)
        out.append((p[0] + r[0], p[1] + r[1], p[2] + r[2]))
    return out


slid = {'foot_l': 0.0, 'foot_r': 0.0}
stretches = {'foot_l': [], 'foot_r': []}
frames = [cp for cp in cps if t0 - 1e-6 <= cp['t'] <= t1 + 1e-6]
for side, name in enumerate(('foot_l', 'foot_r')):
    run = None
    for a, b in zip(frames, frames[1:]):
        sa, sb = soles(a, name), soles(b, name)
        down = [i for i in (0, 1) if sa[i][2] < floor[name] + 1.5 and sb[i][2] < floor[name] + 1.5]
        loaded = force.get(round(b['t'], 3), (0.0, 0.0))[side] > 150
        if down and loaded:
            # The same point in both frames (the toe or the heel, or the middle of both while the sole is flat).
            moved = sum(math.hypot(sb[i][0] - sa[i][0], sb[i][1] - sa[i][1]) for i in down) / len(down)
            if run is None:
                run = [a['t'], 0.0, b['t']]
            run[1] += moved if moved > 0.05 else 0.0
            run[2] = b['t']
        elif run is not None:
            if run[2] - run[0] >= 0.05:
                slid[name] += run[1]
                stretches[name].append('%.2f+%.2f s %.1f cm' % (run[0], run[2] - run[0], run[1]))
            run = None
    if run is not None and run[2] - run[0] >= 0.05:
        slid[name] += run[1]
        stretches[name].append('%.2f+%.2f s %.1f cm' % (run[0], run[2] - run[0], run[1]))
for name in stretches:
    print('  ' + name + ': ' + '; '.join(stretches[name]))
# What the eye takes for a body that glides: the pelvis's way along the floor while the feet bear less than half the body's weight (the
# weight from the run's first frame, both feet on the floor), and a sole that scrapes the floor under a light load (20 to 150 N).
weight = sum(force.get(round(frames[0]['t'], 3), (0.0, 0.0)))
glide = 0.0
scrape = 0.0
for a, b in zip(frames, frames[1:]):
    n = force.get(round(b['t'], 3), (0.0, 0.0))
    pa, pb = body(a, 'pelvis')[0], body(b, 'pelvis')[0]
    if n[0] + n[1] < 0.5 * weight:
        glide += math.hypot(pb[0] - pa[0], pb[1] - pa[1])
    for side, name in enumerate(('foot_l', 'foot_r')):
        sa, sb = soles(a, name), soles(b, name)
        down = [i for i in (0, 1) if sa[i][2] < floor[name] + 1.5 and sb[i][2] < floor[name] + 1.5]
        if down and 20 < n[side] <= 150:
            scrape += sum(math.hypot(sb[i][0] - sa[i][0], sb[i][1] - sa[i][1]) for i in down) / len(down)
print('glided %.0f cm (the feet under half the weight); scraped %.1f cm (a sole on the floor under 20 to 150 N)' % (glide, scrape))
p0, p1 = body(frames[0], 'pelvis')[0], body(frames[-1], 'pelvis')[0]
print('slid: left %.1f cm, right %.1f cm; the pelvis travelled %.0f cm' % (slid['foot_l'], slid['foot_r'], math.hypot(p1[0] - p0[0], p1[1] - p0[1])))
