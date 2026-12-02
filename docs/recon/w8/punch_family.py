"""Decision 238: the three punches that flip on their edges with any change to the standing body, as families of nearby punches
(the fist's path made quicker or slower and moved up or down a little), so that what a switch does to their outcome is read over
many punches and not one. Writes Saved/Recon/w8/punch_family/*.json; 'read <sweep>' prints the falls and knockdowns by setting.
   python -I docs/recon/w8/punch_family.py
   python -I docs/recon/w8/punch_family.py read w8_punchfam"""
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'punch_family')
NAMES = ['strike_punch_head', 'strike_punch_belly_steps', 'strike_punch_torso']
PACES = [0.9, 0.95, 1.0, 1.05, 1.1]
HEIGHTS = [-3, 0, 3]


def make():
    os.makedirs(OUT, exist_ok=True)
    count = 0
    for name in NAMES:
        base = json.load(open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8-sig'))
        for pace in PACES:
            for dz in HEIGHTS:
                d = json.loads(json.dumps(base))
                d['name'] = '%s_p%03d_z%+d' % (name, round(pace * 100), dz)
                d['expect'] = {}
                path = d['events'][0]['path']
                for key in path:
                    key['t'] = round(key['t'] * pace, 5)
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
            m = json.load(open(path, encoding='utf-8-sig'))
            family = scen.rsplit('_p', 1)[0]
            c = m.get('control', {})
            states = [s['state'] for s in c.get('states', [])]
            fell = 'falling' in states
            knock = c.get('knockdowns', 0) or 0
            row = table.setdefault((setting, family), [0, 0, 0])
            row[0] += 1
            row[1] += 1 if fell else 0
            row[2] += 1 if knock else 0
    for (setting, family), (n, f, k) in sorted(table.items(), key=lambda x: (x[0][1], x[0][0])):
        print('%-26s setting %s: %2d punches, %2d fell, %2d knocked down' % (family, setting, n, f, k))


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == 'read':
        read(sys.argv[2])
    else:
        make()
