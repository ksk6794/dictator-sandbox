"""Decision 243: where a walking clip's feet are planted over its length, read from a led run's log ("clip at T s: left foot ..."),
to choose the times at which a walk's start and a stop join. A foot is planted while it is within 3 cm of the floor and moves less
than 15 cm/s.
   python -I docs/recon/r4/clip_feet.py <run.log>"""
import re
import sys

rows = []
for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
    m = re.search(r'clip at ([\d.]+) s: left foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), right foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), pelvis \(([-\d.]+), ([-\d.]+), ([-\d.]+)\)', line)
    if m:
        v = [float(x) for x in m.groups()]
        rows.append((v[0], v[1:4], v[4:7], v[7:10]))
floor = min(min(r[1][2], r[2][2]) for r in rows)
prev = None
for t, l, r, p in rows:
    def state(now, before):
        if before is None:
            return '?'
        speed = ((now[0] - before[0]) ** 2 + (now[1] - before[1]) ** 2) ** 0.5 / 0.05
        return 'down' if now[2] - floor < 3 and speed < 15 else 'air '
    ls = state(l, prev[1] if prev else None)
    rs = state(r, prev[2] if prev else None)
    print('%.2f  L %s (%6.1f %6.1f %4.1f)  R %s (%6.1f %6.1f %4.1f)  pelvis (%6.1f %6.1f %5.1f)  L-R along %6.1f' % (
        t, ls, l[0], l[1], l[2], rs, r[0], r[1], r[2], p[0], p[1], p[2], l[1] - r[1]))
    prev = (t, l, r, p)
