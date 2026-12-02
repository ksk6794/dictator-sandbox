"""The knockdown by the fist's speed (reactions.knockdown_head_from_mps; the owner's yes of 2 December 2026 after decision 238): punches
at the head from the side (strike_punch_head) and from the front (effector_hit_head) at path speeds of 5 to 11 m/s, the fist as is
and 3 cm lower and higher, so that a threshold is read over many punches. Writes Saved/Recon/w8/punch_speed/*.json; 'read <sweep>'
prints, by setting and by speed, how many were knocked down and the speed the fist came at the head with.
   python -I docs/recon/w8/punch_speed.py
   python -I docs/recon/w8/punch_speed.py read w8_punchspeed"""
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'punch_speed')
# Each base punch with the speed of its path to the head (cm over the first key's time).
BASES = {'strike_punch_head': ('side', 70.0 / 0.0875 / 100.0), 'effector_hit_head': ('front', 60.0 / 0.08 / 100.0)}
SPEEDS = [5, 6, 7, 8, 9, 10, 11]
HEIGHTS = [-3, 0, 3]


def make():
    os.makedirs(OUT, exist_ok=True)
    count = 0
    for name, (way, mps) in BASES.items():
        base = json.load(open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8-sig'))
        for speed in SPEEDS:
            for dz in HEIGHTS:
                d = json.loads(json.dumps(base))
                d['name'] = 'punch_%s_v%02d_z%+d' % (way, speed, dz)
                d['expect'] = {}
                for key in d['events'][0]['path']:
                    key['t'] = round(key['t'] * mps / speed, 5)
                    key['location_cm'][2] += dz
                json.dump(d, open(os.path.join(OUT, d['name'] + '.json'), 'w', encoding='utf-8'), indent=2)
                count += 1
    print('%d files in %s' % (count, OUT))


def read(sweep):
    runs = os.path.join(REPO, 'Saved', 'Sweeps', sweep, 'runs')
    table = {}
    for setting in sorted(os.listdir(runs)):
        for scen in os.listdir(os.path.join(runs, setting)):
            path = os.path.join(runs, setting, scen, 'metrics.json')
            if not os.path.exists(path):
                continue
            c = json.load(open(path, encoding='utf-8-sig')).get('control', {})
            way, v, z = scen.split('_')[1:4]
            row = table.setdefault((setting, way, v), [0, 0, 0, []])
            row[0] += 1
            row[1] += 1 if c.get('knockdowns', 0) else 0
            row[2] += 1 if 'falling' in [s['state'] for s in c.get('states', [])] else 0
            row[3].append(c.get('head_comes_upright_mps', 0) or 0)
    for (setting, way, v), (n, k, f, mps) in sorted(table.items()):
        print('setting %s  %-5s %s: %d punches, %d knocked down, %d fell; the fist at the head %.1f to %.1f m/s' % (
            setting, way, v, n, k, f, min(mps), max(mps)))


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == 'read':
        read(sys.argv[2])
    else:
        make()
