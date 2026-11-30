"""The rest of L3, item (4) of decision 140: a foot and a fist at a body that lies, as a person's would land: the trials of 29 November
(make_l3.py, strike_lying: a target 6 cm through the body at about 6.6 m/s, which threw the body a metre) against a foot that stops
at the surface and comes slower. The body is knocked down by its head from the front (it lies on its back, its head toward -y); the
foot or the fist goes to the struck body where the fall has put it (at_bone), from +x (the body's left) or from above. With the palms
over the cover on (palm_hold, cover_palms). Each kind a scenario per variant: '<kind>_<variant>'.

python -I docs/recon/living/make_l3r_strikes.py <out dir>
"""
import json
import os
import sys

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)
BODY = dict(json.load(open('Scenarios/palm_cover_leg_lying.json', encoding='utf-8'))['body'])
ON = [{"t": 0, "type": "console", "command": "Sandbox.Tune behaviour.palm_hold=1"},
      {"t": 0, "type": "console", "command": "Sandbox.Tune behaviour.cover_palms=1"}]
KNOCK = {"t": 3.0, "type": "impulse", "body": "head", "impulse_ns": 50, "direction": [0, -1, 0]}


def strike(effector, bone, from_side, through_cm, in_s, t=5.0):
    start = [80, 0, 4] if from_side else [0, 0, 70]
    through = [-through_cm, 0, 4] if from_side else [0, 0, -through_cm]
    return {"t": t, "type": "effector", "effector": effector, "at_bone": bone,
            "path": [{"t": 0.0, "location_cm": [220, -100, 40]}, {"t": 0.35, "location_cm": start}, {"t": 0.35 + in_s, "location_cm": through},
                     {"t": 0.82 + in_s, "location_cm": start}, {"t": 1.27 + in_s, "location_cm": [220, 0, 60]}]}


KINDS = (('kick_lying_belly', 'foot_right', 'spine_02', True), ('kick_lying_thigh', 'foot_right', 'thigh_l', True),
         ('kick_lying_groin', 'foot_right', 'pelvis', False), ('fist_lying_belly', 'hand_right', 'spine_02', False))
# The variants: how far through the place the target goes (cm, from the bone's line; the trunk's surface is some 10 to 12 cm out of
# it from a side, the thigh's 7) and in how long it covers the way in (s).
VARIANTS = (('trial', 6, 0.13), ('surface', -6, 0.13), ('surface_slow', -6, 0.25), ('mid', 0, 0.2))
for kind, effector, bone, from_side in KINDS:
    for variant, through_cm, in_s in VARIANTS:
        name = '%s_%s' % (kind, variant)
        spec = {"name": name, "duration_s": 16.0, "body": dict(BODY, get_up=True), "events": ON + [KNOCK, strike(effector, bone, from_side, through_cm, in_s)],
                "expect": {"max_joint_stretch_cm": 2.0}}
        with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
            json.dump(spec, f, indent=1)
print('written', len(KINDS) * len(VARIANTS), 'to', OUT)
