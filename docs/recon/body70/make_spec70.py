# Specs\physics\npc_body70.json for the new body of FR-66 (docs/recon/body70_plan.md), made from npc_body.json (today's body, flat
# hands since decision 129) and the two bodies' reference poses and meshes:
#   python -I docs\recon\body70\make_spec70.py [--check]      then Tools\gen-assets.ps1 (PA_SandboxNPC70)
# Reads Saved\Recon\body70\bones_<name>.json (Tools\gen-assets.ps1 -DumpBones) and mesh_<name>.json (dump_meshes.py) of
# SandboxNPC and SandboxNPC70. What it changes, everything else (masses, joints, collision pairs) as today's:
#   the mesh and the template: the new MetaHuman's body mesh and its own physics asset (the shapes taken by "shapes_from"
#     follow the new body by themselves);
#   the flat hands: worked out by make_palm_spec.py's rule from the new hand's bones (the wrist, the first and last joint of the
#     index, middle and little fingers, the palm's normal across x along); --check shows that the rule gives today's capsules
#     from today's bones;
#   the feet's boxes: each box's place moved by what the sole's middle moved and its size scaled by the sole's, the sole measured
#     the same way on both meshes (the foot's vertices under 4 cm, along and across the line from the ankle to the ball);
#   the head's shapes: each point's offset from the head bone scaled axis by axis by the head's size (the face mesh above the
#     head bone less 12 cm), the radii by the mean of the two horizontal scales.
import json
import math
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
DIR = os.path.join(REPO, 'Saved', 'Recon', 'body70')
OLD, NEW = 'SandboxNPC', 'SandboxNPC70'
RADIUS_CM = 1.3
SPREAD_CM = 1.8
TIPS = {'index': 2.5, 'middle': 2.5, 'pinky': 2.0}


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def add(a, b): return tuple(x + y for x, y in zip(a, b))
def mul(a, k): return tuple(x * k for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def unit(a): return mul(a, 1.0 / dot(a, a) ** 0.5)
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def bones_of(name):
    return {b['name']: tuple(b['location_cm']) for b in json.load(open(os.path.join(DIR, 'bones_%s.json' % name)))['bones']}


def palm_lines(bones):
    # make_palm_spec.py's rule, its constants read from the bones they were read from on 29 November 2026.
    wrist = bones['hand_l']
    across = unit(sub(bones['index_01_l'], bones['pinky_01_l']))
    palm_way = unit(cross(sub(bones['index_01_l'], bones['pinky_01_l']), sub(bones['middle_01_l'], bones['hand_l'])))
    lines = []
    for name, start in (('index', add(wrist, mul(across, SPREAD_CM))), ('middle', wrist), ('pinky', sub(wrist, mul(across, SPREAD_CM)))):
        first, last = bones[name + '_01_l'], bones[name + '_03_l']
        finger = sub(last, first)
        length = dot(finger, finger) ** 0.5 + TIPS[name]
        flat = unit(sub(unit(finger), mul(palm_way, dot(unit(finger), palm_way))))
        lines.append((start, add(first, mul(flat, length))))
    return lines


def palm_shapes(bones, sign):
    def point(p): return [round(sign * p[0], 2), round(p[1], 2), round(p[2], 2)]
    return [{'type': 'capsule', 'radius_cm': RADIUS_CM, 'from_cm': point(a), 'to_cm': point(b)} for a, b in palm_lines(bones)]


def sole(name, bones):
    # The left sole: the foot's vertices under 4 cm beside the left ankle, along and across the ankle-to-ball line.
    body = json.load(open(os.path.join(DIR, 'mesh_%s.json' % name)))['body']
    ankle, ball = bones['foot_l'], bones['ball_l']
    axis = unit((ball[0] - ankle[0], ball[1] - ankle[1], 0.0))
    side = (axis[1], -axis[0], 0.0)
    points = [p for p in body if p[2] < 4.0 and p[0] > 0 and abs(p[0] - ankle[0]) < 15]
    along = [dot(sub(p, ankle), axis) for p in points]
    across = [dot(sub(p, ankle), side) for p in points]
    middle = add(ankle, add(mul(axis, (max(along) + min(along)) / 2.0), mul(side, (max(across) + min(across)) / 2.0)))
    return {'middle': (middle[0], middle[1]), 'length': max(along) - min(along), 'width': max(across) - min(across),
            'yaw_deg': -math.degrees(math.atan2(axis[0], axis[1]))}


def head_size(name, bones):
    face = json.load(open(os.path.join(DIR, 'mesh_%s.json' % name)))['face']
    floor = bones['head'][2] - 12.0
    points = [p for p in face if p[2] > floor]
    return tuple(max(p[i] for p in points) - min(p[i] for p in points) for i in range(3))


old_bones = bones_of(OLD)
new_bones = None if '--check' in sys.argv else bones_of(NEW)
spec = json.load(open(os.path.join(REPO, 'Specs', 'physics', 'npc_body.json'), encoding='utf-8'))
bodies = {b['bone']: b for b in spec['bodies']}

if '--check' in sys.argv:
    for side, sign in (('l', 1.0), ('r', -1.0)):
        made = palm_shapes(old_bones, sign)
        today = bodies['hand_' + side]['shapes']
        off = max(abs(a - b) for m, s in zip(made, today) for k in ('from_cm', 'to_cm') for a, b in zip(m[k], s[k]))
        assert off <= 0.05, (made, today)  # the constants of make_palm_spec.py are the bones rounded to 0.01 cm
    print('the rule gives today\'s flat hands from today\'s bones')
    print('the sole, today:', sole(OLD, old_bones), 'the spec\'s box:', bodies['foot_l']['shapes'][0])
    sys.exit(0)

spec['name'] = 'npc_body70'
spec['output'] = '/Game/Generated/Physics/PA_SandboxNPC70'
spec['skeletal_mesh'] = '/Game/MetaHumans/%s/Body/SKM_%s_BodyMesh.SKM_%s_BodyMesh' % (NEW, NEW, NEW)
spec['template'] = '/Game/MetaHumans/%s/Body/PHYS_%s.PHYS_%s' % (NEW, NEW, NEW)
for side, sign in (('l', 1.0), ('r', -1.0)):
    bodies['hand_' + side]['shapes'] = palm_shapes(new_bones, sign)

old_sole, new_sole = sole(OLD, old_bones), sole(NEW, new_bones)
for side, sign in (('l', 1.0), ('r', -1.0)):
    box = bodies['foot_' + side]['shapes'][0]
    centre = box['center_cm']
    moved = (new_sole['middle'][0] - old_sole['middle'][0], new_sole['middle'][1] - old_sole['middle'][1])
    box['center_cm'] = [round(centre[0] + sign * moved[0], 2), round(centre[1] + moved[1], 2), centre[2]]
    box['size_cm'] = [round(box['size_cm'][0] * new_sole['width'] / old_sole['width'], 2),
                      round(box['size_cm'][1] * new_sole['length'] / old_sole['length'], 2), box['size_cm'][2]]
    box['yaw_deg'] = round(box['yaw_deg'] + sign * (new_sole['yaw_deg'] - old_sole['yaw_deg']), 2)

old_head, new_head = head_size(OLD, old_bones), head_size(NEW, new_bones)
scale = tuple(n / o for n, o in zip(new_head, old_head))
radius_scale = (scale[0] + scale[1]) / 2.0


def head_point(p):
    offset = sub(tuple(p), old_bones['head'])
    return [round(new_bones['head'][i] + offset[i] * scale[i], 2) for i in range(3)]


for shape in bodies['head']['shapes']:
    for key in ('from_cm', 'to_cm', 'center_cm'):
        if key in shape:
            shape[key] = head_point(shape[key])
    shape['radius_cm'] = round(shape['radius_cm'] * radius_scale, 2)

# Written as npc_body.json is: a body or a joint a line.
lines = ['{']
for key in ('name', 'output', 'skeletal_mesh', 'template'):
    lines.append('  "%s": %s,' % (key, json.dumps(spec[key])))
lines.append('  "total_mass_kg": %s,' % json.dumps(spec['total_mass_kg']))
lines.append('  "bodies": [')
lines.append(',\n'.join('    ' + json.dumps(b) for b in spec['bodies']))
lines.append('  ],')
lines.append('  "joints": [')
lines.append(',\n'.join('    ' + json.dumps(j) for j in spec['joints']))
lines.append('  ],')
lines.append('  "collision": %s' % json.dumps(spec['collision']))
lines.append('}')
open(os.path.join(REPO, 'Specs', 'physics', 'npc_body70.json'), 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
print('the sole: today', old_sole, 'new', new_sole)
print('the head: today', old_head, 'new', new_head, 'scale', scale)
print('written Specs/physics/npc_body70.json')
