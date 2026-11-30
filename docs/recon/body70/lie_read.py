# How a lying body lies, from two runs' trace.json (FR-66, docs/recon/body70_plan.md): at each checkpoint the trunk's front
# below the horizontal (TrunkForward's rule: across the hips' line and the trunk's line), the pelvis's and the chest's height.
#   python -I docs\recon\body70\lie_read.py <scenario> [<run folder A> <run folder B>]
# The folders default to today's last run (Saved\Scenarios) and the new body's raw suite (Saved\Suites\body70_raw).
import json
import math
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
name = sys.argv[1]
roots = sys.argv[2:4] or [os.path.join(REPO, 'Saved', 'Scenarios'), os.path.join(REPO, 'Saved', 'Suites', 'body70_raw')]


def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def sub(a, b): return tuple(x - y for x, y in zip(a, b))


for root in roots:
    trace = json.load(open(os.path.join(root, name, 'trace.json')))
    print(root)
    for cp in trace['checkpoints']:
        p = {b['bone']: b['p'] for b in cp['bodies']}
        front = cross(sub(p['thigh_r'], p['thigh_l']), sub(p['neck_01'], p['pelvis']))
        norm = math.sqrt(sum(c * c for c in front)) or 1.0
        down = math.degrees(math.asin(max(-1.0, min(1.0, -front[2] / norm))))
        if cp['t'] >= 2.0 and int(cp['t'] * 2) % 2 == 0:
            print('  t %5.1f  front below horizontal %6.1f deg  pelvis %5.1f  chest %5.1f  head %5.1f cm' %
                  (cp['t'], down, p['pelvis'][2], p['spine_04'][2], p['head'][2]))
