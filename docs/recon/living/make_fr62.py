"""FR-62 (decision 141): the falls where pain is to be shown, on the new body. L1's falls at a wall (the owner's two films: backward,
"a pause; it should show that it hurts"; forward, "take hold of the face with the hands, to show pain"), sideways at a wall, and a
fall on the back in the open from 300 N*s, each at 160 and 200 N*s (FR-67's body falls sooner: 200 may fell it before the wall).
The body gets up. With behaviour.fall_hurt on.

python -I docs/recon/living/make_fr62.py <out dir>
"""
import json
import os
import sys

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
BASE = dict(json.load(open('Scenarios/palm_belly_holds.json', encoding='utf-8'))['body'])
ROOM = "/Game/Generated/Maps/GetUpRoom"
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
ON = [{"t": 0, "type": "console", "command": "Sandbox.Tune behaviour.fall_hurt=1"}]

FALLS = [
    # name, where the body stands, the blow's way, the map
    ('fr62_wall_back', (-170, -175), FRONT, ROOM),
    ('fr62_wall_forward', (180, 175), BEHIND, ROOM),
    ('fr62_wall_side', (-225, -120), FROM_LEFT, ROOM),
    ('fr62_open_back', (0, 0), FRONT, None),
]
for name, at, way, room in FALLS:
    for ns in ((160, 200) if room else (300,)):
        body = dict(BASE, location_cm=[at[0], at[1], 0], get_up=True)
        spec = {"name": '%s_%d' % (name, ns), "duration_s": 16.0, "body": body,
                "events": ON + [{"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": ns, "direction": way}],
                "expect": {"max_joint_stretch_cm": 2.0}}
        if room:
            spec["map"] = room
        with open(os.path.join(OUT, spec['name'] + '.json'), 'w', encoding='utf-8') as f:
            json.dump(spec, f, indent=1)
print('written to', OUT)
