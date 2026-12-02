"""Decision 244's trial: where a walk's start and a stop join best, from two led runs' logs ("clip at T s: left foot ..."): both with the
same foot down, the other at the same place along the way from it and as high, the pelvis as high. Prints the ten best pairs.
   python -I docs/recon/r4/clip_join.py <start's run.log> <stop's run.log> [foot down: L or R] [the start from, s] [the stop until, s]"""
import re
import sys


def read(path):
    rows = []
    for line in open(path, encoding='utf-8', errors='replace'):
        m = re.search(r'clip at ([\d.]+) s: left foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), right foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), pelvis \(([-\d.]+), ([-\d.]+), ([-\d.]+)\)', line)
        if m:
            v = [float(x) for x in m.groups()]
            rows.append({'t': v[0], 'L': v[1:4], 'R': v[4:7], 'P': v[7:10]})
    # The first lead's rows only (a log may hold a second clip's).
    out = []
    for r in rows:
        if out and r['t'] <= out[-1]['t']:
            break
        out.append(r)
    for a, b in zip(out, out[1:]):
        for k in ('L', 'R', 'P'):
            b['v' + k] = [(b[k][i] - a[k][i]) / (b['t'] - a['t']) for i in range(3)]
    return out[1:]


start, stop = read(sys.argv[1]), read(sys.argv[2])
down = sys.argv[3] if len(sys.argv) > 3 else 'L'
free = 'R' if down == 'L' else 'L'
from_s = float(sys.argv[4]) if len(sys.argv) > 4 else 0.0
until_s = float(sys.argv[5]) if len(sys.argv) > 5 else 1.0e9
start = [a for a in start if a['t'] >= from_s]
stop = [b for b in stop if b['t'] <= until_s]
pairs = []
for a in start:
    for b in stop:
        if abs(a['v' + down][1]) > 20 or abs(b['v' + down][1]) > 20:
            continue
        along = (a[free][1] - a[down][1]) - (b[free][1] - b[down][1])
        up = a[free][2] - b[free][2]
        pelvis = (a['P'][2] - b['P'][2])
        over = (a['P'][1] - a[down][1]) - (b['P'][1] - b[down][1])
        speed = a['vP'][1] - b['vP'][1]
        cost = abs(along) + abs(up) + abs(pelvis) + abs(over) + 0.05 * abs(speed)
        pairs.append((cost, a['t'], b['t'], along, up, pelvis, over, speed))
pairs.sort()
for p in pairs[:10]:
    print('cost %5.1f: start %.2f s, stop %.2f s; the free foot %+.1f cm along, %+.1f cm up; the pelvis %+.1f cm up, %+.1f cm along; its speed %+.0f cm/s' % p)
