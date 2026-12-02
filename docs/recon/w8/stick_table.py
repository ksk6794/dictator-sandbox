"""M4 part 4's stick (window 8): the stick of `prop_stick_blow_torso` (90 cm, 0.8 kg, taken by its handle) swung level across the body at
four heights and five speeds, for M4's criterion "a stick strikes head, chest, shoulder and forearm at several heights with its end at up to
12 m/s: no tunnelling, and the impulse grows with the speed". Writes Saved/Recon/w8/stick/*.json for Tools/sweep.ps1 -Files, and with
"read" prints the table of a sweep's runs.
   python -I docs/recon/w8/stick_table.py
   python -I docs/recon/w8/stick_table.py read <sweep name>"""
import glob
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'stick')
HEIGHTS = [95, 120, 140, 152]      # the belly, the chest, the shoulder, the head of the 168 cm body
SPEEDS = [3, 5, 7, 10, 12]

if len(sys.argv) > 2 and sys.argv[1] == 'read':
    rows = {}
    for f in glob.glob(os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[2], 'runs', '*', 'stick_*', 'metrics.json')):
        d = json.load(open(f, encoding='utf-8-sig'))
        name = os.path.basename(os.path.dirname(f))
        _, h, v = name.split('_')
        checks = {c['name']: c for c in d['checks']}
        rows[(int(h), int(v))] = (round(d['control'].get('contact_impulse_ns') or 0, 1), d['control'].get('hit_events'),
                                  round(max([p.get('max_speed_mps', 0) for p in d['props']] if isinstance(d.get('props'), list) else [0]), 1),
                                  d['effectors'].get('tunnel_frames'), round(d['penetration'].get('max_world_cm', 0), 2), d['metrics'].get('fell'),
                                  [c for c in checks if not checks[c]['pass']])
    print('height  speed  impulse N*s  hits  stick m/s  tunnel  fell  failed')
    for key in sorted(rows):
        r = rows[key]
        print('%5d  %5d  %11s  %4s  %9s  %6s  %4s  %s' % (key[0], key[1], r[0], r[1], r[2], r[3], r[5], ','.join(r[6])))
    sys.exit(0)

base = json.load(open(os.path.join(REPO, 'Scenarios', 'prop_stick_blow_torso.json'), encoding='utf-8-sig'))
os.makedirs(OUT, exist_ok=True)
for f in glob.glob(os.path.join(OUT, '*.json')):
    os.remove(f)
for h in HEIGHTS:
    for v in SPEEDS:
        d = json.loads(json.dumps(base))
        d['name'] = 'stick_%d_%d' % (h, v)
        path = d['events'][1]['path']
        start = 3.6
        swing = 2.0 / v                      # 200 cm across, from y 150 to y -50
        new = [p for p in path if p['t'] <= 1.0]
        new += [{"t": 1.8, "location_cm": [185.0, 60.0, float(h)]},
                {"t": 3.0, "location_cm": [70.0, 150.0, float(h)]},
                {"t": start, "location_cm": [70.0, 150.0, float(h)]},
                {"t": round(start + swing, 4), "location_cm": [70.0, -50.0, float(h)]},
                {"t": round(start + swing + 0.6, 4), "location_cm": [70.0, -50.0, float(h)], "grip": 1},
                {"t": round(start + swing + 0.7, 4), "location_cm": [70.0, -50.0, float(h)], "grip": 0},
                {"t": round(start + swing + 1.2, 4), "location_cm": [150.0, -50.0, 160.0], "grip": 0}]
        d['events'][1]['path'] = new
        d['duration_s'] = round(3 + start + swing + 1.2 + 2.0, 2)
        d['expect'] = {"effector_grabs": 1, "max_body_penetration_cm": 2.0, "max_joint_stretch_cm": 2.0}
        json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
print(len(HEIGHTS) * len(SPEEDS), 'scenarios ->', OUT)
