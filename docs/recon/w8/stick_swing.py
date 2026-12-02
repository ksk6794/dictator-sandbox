"""M4 part 4's stick (window 8), swung as a person swings it: the hand goes round an arc of 50 cm about the player's shoulder and turns
with it, so that the stick points out along the arc and its end goes 2.7 times as fast as the hand. The end's speed is what M4's criterion
names ("with its end at up to 12 m/s"). Writes Saved/Recon/w8/stick_swing/*.json for Tools/sweep.ps1 -Files; "read <sweep>" prints the table.
   python -I docs/recon/w8/stick_swing.py
   python -I docs/recon/w8/stick_swing.py read <sweep name>"""
import glob
import json
import math
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'stick_swing')
HEIGHTS = [95, 120, 140, 152]
END_SPEEDS = [3, 5, 7, 10, 12]
PIVOT = (110.0, 60.0)        # the player's shoulder, to the body's left and ahead of it
HAND_R = 50.0                # the hand's arc
END_R = HAND_R + 85.0        # the stick's end: 85 cm beyond the hand that holds its handle
FROM_DEG, TO_DEG = 150.0, 270.0

if len(sys.argv) > 2 and sys.argv[1] == 'read':
    rows = {}
    for f in glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'runs', '*', 'swing_*', 'metrics.json')):
        d = json.load(open(f, encoding='utf-8-sig'))
        _, h, v = os.path.basename(os.path.dirname(f)).split('_')
        checks = {c['name']: c for c in d['checks']}
        rows[(int(h), int(v))] = (round(d['control'].get('contact_impulse_ns') or 0, 1), d['control'].get('hit_events'),
                                  round(max([p.get('max_speed_mps', 0) for p in d['props']]), 1), d['effectors'].get('tunnel_frames'),
                                  round(d['penetration'].get('max_world_cm', 0), 2), d['metrics'].get('fell'), [c for c in checks if not checks[c]['pass']])
    print('height  end m/s  impulse N*s  hits  stick m/s  tunnel  in body cm  fell  failed')
    for key in sorted(rows):
        r = rows[key]
        print('%5d  %7d  %11s  %4s  %9s  %6s  %10s  %4s  %s' % (key[0], key[1], r[0], r[1], r[2], r[3], r[4], r[5], ','.join(r[6])))
    sys.exit(0)

base = json.load(open(os.path.join(REPO, 'Scenarios', 'prop_stick_blow_torso.json'), encoding='utf-8-sig'))
os.makedirs(OUT, exist_ok=True)
for f in glob.glob(os.path.join(OUT, '*.json')):
    os.remove(f)


def hand_at(deg, h):
    a = math.radians(deg)
    return [round(PIVOT[0] + HAND_R * math.cos(a), 2), round(PIVOT[1] + HAND_R * math.sin(a), 2), float(h)]


for h in HEIGHTS:
    for v in END_SPEEDS:
        d = json.loads(json.dumps(base))
        d['name'] = 'swing_%d_%d' % (h, v)
        path = [p for p in d['events'][1]['path'] if p['t'] <= 1.0]
        omega = v * 100.0 / END_R                       # rad/s
        span = math.radians(TO_DEG - FROM_DEG)
        total = span / omega
        start = 3.6
        path += [{"t": 1.8, "location_cm": [185.0, 60.0, float(h)], "rotation_deg": [0, 0, 0]},
                 {"t": 3.0, "location_cm": hand_at(FROM_DEG, h), "rotation_deg": [0, FROM_DEG - 180.0, 0]},
                 {"t": start, "location_cm": hand_at(FROM_DEG, h), "rotation_deg": [0, FROM_DEG - 180.0, 0]}]
        steps = 24
        for k in range(1, steps + 1):
            deg = FROM_DEG + (TO_DEG - FROM_DEG) * k / steps
            path.append({"t": round(start + total * k / steps, 4), "location_cm": hand_at(deg, h), "rotation_deg": [0, round(deg - 180.0, 2), 0]})
        end_t = start + total
        path += [{"t": round(end_t + 0.6, 4), "location_cm": hand_at(TO_DEG, h), "grip": 1},
                 {"t": round(end_t + 0.7, 4), "location_cm": hand_at(TO_DEG, h), "grip": 0},
                 {"t": round(end_t + 1.2, 4), "location_cm": [150.0, -50.0, 160.0], "grip": 0}]
        d['events'][1]['path'] = path
        d['duration_s'] = round(3 + end_t + 1.2 + 2.0, 2)
        d['expect'] = {"effector_grabs": 1, "max_body_penetration_cm": 2.0, "max_joint_stretch_cm": 2.0}
        json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
print(len(HEIGHTS) * len(END_SPEEDS), 'scenarios ->', OUT)
