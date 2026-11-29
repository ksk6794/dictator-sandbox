# Specs\physics\npc_body_palm.json from npc_body.json: the same body with each hand a flat hand of three capsules in place of
# the template's box (6.5 cm thick, 4.7 of them out of the palm: a palm that touches a head with it is seen 3 cm off it).
#   python -I docs\recon\living\make_palm_spec.py      then Tools\gen-assets.ps1 (PA_SandboxNPCPalm)
# The capsules lie in the palm's plane, from the wrist to where each straightened finger ends (the reference pose curls the
# fingers 28 degrees toward the palm): worked out from the reference pose's bones, read from a run's log on 29 November 2026
# (the left hand, cm, the mesh's space; the right is its mirror image).
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
WRIST = (47.10, 14.64, 98.80)
PALM_WAY = (-0.82, 0.22, -0.52)
KNUCKLES = {'index': ((50.24, 21.81, 95.01), (51.04, 25.82, 89.96), 2.5), 'middle': ((51.48, 20.01, 94.12), (52.23, 24.20, 87.96), 2.5),
            'pinky': ((50.74, 16.36, 91.96), (51.17, 17.88, 87.51), 2.0)}
RADIUS_CM = 1.3
SPREAD_CM = 1.8


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def add(a, b): return tuple(x + y for x, y in zip(a, b))
def mul(a, k): return tuple(x * k for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def unit(a): return mul(a, 1.0 / dot(a, a) ** 0.5)


across = unit(sub(KNUCKLES['index'][0], KNUCKLES['pinky'][0]))
lines = []
for name, start in (('index', add(WRIST, mul(across, SPREAD_CM))), ('middle', WRIST), ('pinky', sub(WRIST, mul(across, SPREAD_CM)))):
    first, last, tip = KNUCKLES[name]
    finger = sub(last, first)
    length = dot(finger, finger) ** 0.5 + tip
    flat = unit(sub(unit(finger), mul(PALM_WAY, dot(unit(finger), PALM_WAY))))
    lines.append((start, add(first, mul(flat, length))))


def shapes(sign):
    def point(p): return [round(sign * p[0], 2), round(p[1], 2), round(p[2], 2)]
    return ', '.join('{"type": "capsule", "radius_cm": %s, "from_cm": %s, "to_cm": %s}' % (RADIUS_CM, json.dumps(point(a)), json.dumps(point(b))) for a, b in lines)


text = open(os.path.join(REPO, 'Specs', 'physics', 'npc_body.json'), encoding='utf-8', newline='').read()
for side, sign in (('l', 1.0), ('r', -1.0)):
    old = '{"bone": "hand_%s", "mass_fraction": 0.0061, "inertia_scale": 3, "shapes_from": ["hand_%s"]}' % (side, side)
    assert text.count(old) == 1, old
    # "weighs_as": the template's box stays for the mass, its centre and the inertia and collides with nothing, so the body
    # moves as today's wherever a hand touches nothing (Specs/README.md).
    text = text.replace(old, '{"bone": "hand_%s", "mass_fraction": 0.0061, "inertia_scale": 3, "weighs_as": ["hand_%s"], "shapes": [%s]}' % (side, side, shapes(sign)))
for old, new in (('"name": "npc_body"', '"name": "npc_body_palm"'), ('"output": "/Game/Generated/Physics/PA_SandboxNPC"', '"output": "/Game/Generated/Physics/PA_SandboxNPCPalm"')):
    assert text.count(old) == 1, old
    text = text.replace(old, new)
open(os.path.join(REPO, 'Specs', 'physics', 'npc_body_palm.json'), 'w', encoding='utf-8', newline='').write(text)
print('written; the left hand:', shapes(1.0))
