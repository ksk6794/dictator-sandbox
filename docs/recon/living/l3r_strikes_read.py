"""The rest of L3, item (4): what each strike at a lying body did. How far the pelvis went from just before the strike (5.0 s) to 7.0 s,
what the effector delivered, the covers, and each hand's palm (contact, least gap).

python -I docs/recon/living/l3r_strikes_read.py Saved/Sweeps/<name> [set]
"""
import json
import math
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
run_set = sys.argv[2] if len(sys.argv) > 2 else '001'


def pelvis_at(checkpoints, t):
    best = min(checkpoints, key=lambda c: abs(c['t'] - t))
    for body in best['bodies']:
        if body['bone'] == 'pelvis':
            return body['p']
    return None


for metrics in sorted((root / 'runs' / run_set).glob('*/metrics.json')):
    d = json.loads(metrics.read_text(encoding='utf-8'))
    trace = json.loads((metrics.parent / 'trace.json').read_text(encoding='utf-8'))['checkpoints']
    a, b = pelvis_at(trace, 5.0), pelvis_at(trace, 7.0)
    moved = math.dist(a[:2], b[:2]) if a and b else float('nan')
    beh = d['control']['behaviour']
    covers = ','.join(str(c.get('place')) for c in beh.get('covers', []))
    print('%-30s pass %-5s moved %5.1f cm  delivered %6.1f N*s  covers %-12s palms %s contact %s gap %s  get-ups %s' % (
        metrics.parent.name, d.get('pass'), moved, d.get('effectors', {}).get('contact_impulse_ns', 0.0), covers,
        beh.get('palm_holds'), [round(x, 2) for x in beh.get('palm_contact_s', [])],
        [None if x is None else round(x, 1) for x in beh.get('palm_gap_min_cm', [])], d['control'].get('get_ups')))
