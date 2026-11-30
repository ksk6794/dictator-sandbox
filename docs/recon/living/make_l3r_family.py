"""The rest of L3 (decision 135): the family of 48 second blows of 29 November (a blow to the face or the jaw, then 40, 50 or 60 N*s
into the belly or the chest at 3.6, 4.2, 4.8 or 5.4 s), on the default body, with the palm's hold off and on (one folder, the names say which).

python -I docs/recon/living/make_l3r_family.py <out dir>
"""
import json
import os
import sys

OUT = sys.argv[1]
BASE = json.load(open('Scenarios/palm_belly_holds.json', encoding='utf-8'))['body']
FRONT = [0, -1, 0]
FROM_RIGHT = [1, 0, 0]


def impulse(t, body, way, ns):
    return {'t': t, 'type': 'impulse', 'body': body, 'impulse_ns': ns, 'direction': way}


for on in (0, 1):
    folder = OUT
    os.makedirs(folder, exist_ok=True)
    for first_name, first in (('face', FRONT), ('jaw', FROM_RIGHT)):
        for second_name, bone in (('belly', 'spine_02'), ('chest', 'spine_04')):
            for at in (3.6, 4.2, 4.8, 5.4):
                for ns in (40, 50, 60):
                    name = 'l3r_two_%s_%s_%02d_%d_%s' % (first_name, second_name, round(at * 10), ns, 'on' if on else 'off')
                    events = ([{'t': 0, 'type': 'console', 'command': 'Sandbox.Tune behaviour.palm_hold=1'}] if on else []) + \
                        [impulse(3.0, 'head', first, 20), impulse(at, bone, FRONT, ns)]
                    scenario = {'name': name, 'duration_s': 10.0, 'body': BASE, 'events': events,
                                'expect': {'max_joint_stretch_cm': 2.0}}
                    with open(os.path.join(folder, name + '.json'), 'w', encoding='utf-8') as f:
                        json.dump(scenario, f, indent=1)
print('written', OUT)
