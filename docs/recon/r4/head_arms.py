"""R4 after decision 267: the head and the arms of a run, read from its trace.json (a scenario copy with checkpoint_interval_s 0.0333).
   python -I docs/recon/r4/head_arms.py <run dir> [from_s] [to_s]
Per checkpoint: the head's turn from the chest (spine_05) in degrees, its tilt back (+) or forward along the body's facing and to a side,
the head's angular speed, and each hand's height above the pelvis and its reach out to the side from the chest, in cm. Read only."""
import json
import math
import os
import sys


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(a):
    return (-a[0], -a[1], -a[2], a[3])


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return p[:3]


def angle(q):
    return math.degrees(2.0 * math.acos(min(1.0, abs(q[3]))))


def sub(a, b):
    return [a[i] - b[i] for i in range(3)]


def dot(a, b):
    return sum(a[i] * b[i] for i in range(3))


def norm(a):
    n = math.sqrt(dot(a, a)) or 1.0
    return [x / n for x in a]


def main():
    run = sys.argv[1]
    t0 = float(sys.argv[2]) if len(sys.argv) > 2 else 0.0
    t1 = float(sys.argv[3]) if len(sys.argv) > 3 else 1e9
    trace = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))
    rows = []
    prev = None
    for c in trace['checkpoints']:
        b = {x['bone']: x for x in c['bodies']}
        chest = b.get('spine_05') or b['spine_04']
        head = b['head']
        rel = qmul(qinv(chest['q']), head['q'])
        # The chest's frame in the world: up from the pelvis to the neck, the facing as the world's horizontal normal of the shoulders.
        up = norm(sub(b['neck_01']['p'], b['pelvis']['p']))
        across = norm(sub(b['upperarm_l']['p'], b['upperarm_r']['p']))
        fwd = norm([up[1] * across[2] - up[2] * across[1], up[2] * across[0] - up[0] * across[2], up[0] * across[1] - up[1] * across[0]])
        # (fwd = up x left: the body's facing.)
        hd = norm(sub(head['p'], b['neck_01']['p']))
        back = -math.degrees(math.asin(max(-1.0, min(1.0, dot(hd, fwd)))))
        side = math.degrees(math.asin(max(-1.0, min(1.0, dot(hd, across)))))
        speed = 0.0
        if prev is not None and c['t'] > prev[0]:
            d = qmul(qinv(prev[1]), head['q'])
            speed = angle(d) / (c['t'] - prev[0])
        prev = (c['t'], head['q'])
        pel = b['pelvis']['p']
        hands = []
        for s in ('l', 'r'):
            h = b.get('hand_' + s)
            if not h:
                hands.append((0.0, 0.0))
                continue
            out = dot(sub(h['p'], chest['p']), across) * (1 if s == 'l' else -1)
            hands.append((h['p'][2] - pel[2], out))
        if t0 <= c['t'] <= t1:
            rows.append((c['t'], angle(rel), back, side, speed, hands))
    print('   t   turn  back  side  deg/s | hand_l up out | hand_r up out')
    for t, turn, back, side, speed, hands in rows:
        print('%5.2f %5.1f %5.1f %5.1f %6.0f | %6.1f %5.1f | %6.1f %5.1f' % (t, turn, back, side, speed, hands[0][0], hands[0][1], hands[1][0],
                                                                       hands[1][1]))


if __name__ == '__main__':
    main()
