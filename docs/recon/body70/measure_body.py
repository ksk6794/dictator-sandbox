# The figures of a MetaHuman body for FR-66 (docs/recon/body70_plan.md): height, segments, shoulders, girths, from its meshes'
# vertices (dump_meshes.py) and its bones' reference pose (Tools\gen-assets.ps1 -DumpBones), beside the model's own measurements.
#   python -I docs\recon\body70\measure_body.py SandboxNPC [SandboxNPC70 ...]
# Reads Saved\Recon\body70\mesh_<name>.json and bones_<name>.json, writes Saved\Recon\body70\figures_<name>.json and prints a table.
# A girth is the perimeter of the convex hull of the trunk's slice 1.2 cm thick (as a tape lies over hollows), the arms' vertices
# left out (each vertex goes to its nearest bone segment); the hips' slice keeps the thighs, as a tape round the buttocks does.
import json
import math
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
DIR = os.path.join(REPO, 'Saved', 'Recon', 'body70')

TRUNK = [('pelvis', 'spine_01'), ('spine_01', 'spine_02'), ('spine_02', 'spine_03'), ('spine_03', 'spine_04'),
         ('spine_04', 'spine_05'), ('spine_05', 'neck_01'), ('neck_01', 'neck_02'), ('neck_02', 'head')]
ARM = [('clavicle_%s', 'upperarm_%s'), ('upperarm_%s', 'lowerarm_%s'), ('lowerarm_%s', 'hand_%s'), ('hand_%s', 'middle_01_%s')]
LEG = [('thigh_%s', 'calf_%s'), ('calf_%s', 'foot_%s'), ('foot_%s', 'ball_%s')]


def sub(a, b): return [x - y for x, y in zip(a, b)]
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def dist(a, b): return math.sqrt(dot(sub(a, b), sub(a, b)))


def segment_distance(p, a, b):
    ab = sub(b, a)
    t = max(0.0, min(1.0, dot(sub(p, a), ab) / max(dot(ab, ab), 1e-9)))
    return dist(p, [a[i] + t * ab[i] for i in range(3)])


def hull_perimeter(points):
    points = sorted(set((round(x, 2), round(y, 2)) for x, y in points))
    if len(points) < 3:
        return 0.0

    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lower, upper = [], []
    for p in points:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    for p in reversed(points):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    hull = lower[:-1] + upper[:-1]
    return sum(math.hypot(hull[i][0] - hull[i - 1][0], hull[i][1] - hull[i - 1][1]) for i in range(len(hull)))


def measure(name):
    mesh = json.load(open(os.path.join(DIR, 'mesh_%s.json' % name)))
    bones = {b['name']: b['location_cm'] for b in json.load(open(os.path.join(DIR, 'bones_%s.json' % name)))['bones']}
    segments = []
    for a, b in TRUNK:
        segments.append(('trunk', bones[a], bones[b]))
    for side in ('l', 'r'):
        for a, b in ARM:
            segments.append(('arm', bones[a % side], bones[b % side]))
        for a, b in LEG:
            segments.append(('leg', bones[a % side], bones[b % side]))
    body = mesh['body']
    kind = []
    for p in body:
        kind.append(min(segments, key=lambda s: segment_distance(p, s[1], s[2]))[0])
    floor = min(p[2] for p in body)
    crown = max(p[2] for p in mesh.get('face', body) + body)

    triangles = mesh.get('body_triangles', [])
    triangles = [triangles[i:i + 3] for i in range(0, len(triangles), 3)]

    arm_lines = [(bones[a % s], bones[b % s]) for s in ('l', 'r') for a, b in ARM[1:]]
    leg_lines = [(bones[a % s], bones[b % s]) for s in ('l', 'r') for a, b in LEG[:2]]

    def crossing(line, z):
        a, b = line
        if (a[2] - z) * (b[2] - z) > 0 or a[2] == b[2]:
            return None
        t = (z - a[2]) / (b[2] - a[2])
        return (a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]))

    def inside(point, loop):
        x, y = point
        result = False
        for i in range(len(loop)):
            (x1, y1), (x2, y2) = loop[i - 1], loop[i]
            if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
                result = not result
        return result

    def girth(z, kinds):
        # The plane at height z cuts the mesh into closed loops; a loop an arm's bone line passes through is the arm's and is
        # left out, and so is a leg's when the legs are not asked for; the girth is the hull of the loops that are left.
        cut = {}
        links = {}
        for tri in triangles:
            ends = []
            for a, b in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
                za, zb = body[a][2] - z, body[b][2] - z
                if (za < 0) != (zb < 0):
                    key = (min(a, b), max(a, b))
                    if key not in cut:
                        t = za / (za - zb)
                        cut[key] = (body[a][0] + t * (body[b][0] - body[a][0]), body[a][1] + t * (body[b][1] - body[a][1]))
                    ends.append(key)
            if len(ends) == 2:
                links.setdefault(ends[0], []).append(ends[1])
                links.setdefault(ends[1], []).append(ends[0])
        seen, loops = set(), []
        for start in links:
            if start in seen:
                continue
            loop, stack = [], [start]
            while stack:
                key = stack.pop()
                if key in seen:
                    continue
                seen.add(key)
                loop.append(key)
                stack.extend(links[key])
            loops.append([cut[k] for k in loop])
        left_out = [p for p in (crossing(l, z) for l in arm_lines) if p]
        if 'leg' not in kinds:
            left_out += [p for p in (crossing(l, z) for l in leg_lines) if p]
        points = []
        for loop in loops:
            if len(loop) < 3:
                continue
            ordered = [loop[0]]
            rest = loop[1:]
            while rest:  # the loop's points in order around it, nearest next (enough for a test of inside)
                nxt = min(rest, key=lambda q: (q[0] - ordered[-1][0]) ** 2 + (q[1] - ordered[-1][1]) ** 2)
                ordered.append(nxt)
                rest.remove(nxt)
            if any(inside(p, ordered) for p in left_out):
                continue
            if min(abs(q[0]) for q in loop) > 25.0:  # a hand's or fingers' loop beside the hips, below its bone lines
                continue
            points.extend(loop)
        return hull_perimeter(points)

    def profile(z0, z1, kinds):
        return [(round(z0 + i * 0.5, 1), girth(z0 + i * 0.5, kinds)) for i in range(int((z1 - z0) / 0.5) + 1)]

    pelvis, s3, s5 = bones['pelvis'][2], bones['spine_03'][2], bones['spine_05'][2]
    armpit = min(bones['upperarm_l'][2], bones['upperarm_r'][2]) - 6.0
    chest = max(profile(s3, armpit, ('trunk',)), key=lambda r: r[1])
    waist_natural = min(profile(pelvis + 8.0, s3, ('trunk',)), key=lambda r: r[1])
    # Round the buttocks: below the hip joints' height, where a belly does not reach.
    hip = max(profile(pelvis - 15.0, pelvis - 3.0, ('trunk', 'leg')), key=lambda r: r[1])
    # The shoulders: between the shoulder joints, and over the deltoids (the widest of the arms' and trunk's vertices within
    # 8 cm below the shoulder joints and 3 above).
    shoulder_z = (bones['upperarm_l'][2] + bones['upperarm_r'][2]) / 2.0
    band = [p for p, k in zip(body, kind) if k in ('arm', 'trunk') and shoulder_z - 8.0 <= p[2] <= shoulder_z + 3.0]
    # The deltoid's thickness out from the shoulder joint, across the arm in the body's frontal plane (where it lies with the arm
    # hanging down), over the top third of the upper arm: the breadth over the deltoids of a person standing with the arms down
    # is the joints' spacing and twice this.
    def deltoid(side):
        joint, elbow = bones['upperarm_' + side], bones['lowerarm_' + side]
        axis = sub(elbow, joint)
        length = math.sqrt(dot(axis, axis))
        axis = [c / length for c in axis]
        out = [1.0 if side == 'l' else -1.0, 0.0, 0.0]
        lateral = sub(out, [c * dot(out, axis) for c in axis])
        norm = math.sqrt(dot(lateral, lateral))
        lateral = [c / norm for c in lateral]
        best = 0.0
        for p in body:
            d = sub(p, joint)
            along = dot(d, axis)
            if 0.0 <= along <= length / 3.0:
                best = max(best, dot(d, lateral))
        return best

    # The belly: how far its front stands out ahead of the chest's front (the trunk's vertices between the pelvis and spine_03,
    # within 12 cm of the middle), and how high its most forward point is above the pelvis bone: a belly that hangs is low.
    def front(z0, z1):
        points = [p for p, k in zip(body, kind) if k == 'trunk' and z0 <= p[2] <= z1 and abs(p[0]) < 12]
        return max(points, key=lambda p: p[1]) if points else None

    belly = front(pelvis - 6.0, s3)
    chest_front = front(chest[0] - 3.0, chest[0] + 3.0)

    figures = {
        'belly_ahead_of_chest_cm': round(belly[1] - chest_front[1], 1) if belly and chest_front else None,
        'belly_front_above_pelvis_cm': round(belly[2] - pelvis, 1) if belly else None,
        'deltoid_out_cm': round((deltoid('l') + deltoid('r')) / 2.0, 1),
        'shoulders_arms_down_cm': round(dist(bones['upperarm_l'], bones['upperarm_r']) + deltoid('l') + deltoid('r'), 1),
        'height_cm': round(crown - floor, 1),
        'floor_cm': round(floor, 2),
        'crown_cm': round(crown, 1),
        'pelvis_height_cm': round(pelvis, 1),
        'hip_joints_apart_cm': round(dist(bones['thigh_l'], bones['thigh_r']), 1),
        'knee_height_cm': round((bones['calf_l'][2] + bones['calf_r'][2]) / 2.0, 1),
        'ankle_height_cm': round((bones['foot_l'][2] + bones['foot_r'][2]) / 2.0, 1),
        'thigh_cm': round(dist(bones['thigh_l'], bones['calf_l']), 1),
        'shank_cm': round(dist(bones['calf_l'], bones['foot_l']), 1),
        'foot_to_ball_cm': round(dist(bones['foot_l'], bones['ball_l']), 1),
        'foot_length_cm': round(max(p[1] for p, k in zip(body, kind) if k == 'leg' and p[2] < 10 and p[0] > 0) -
                                min(p[1] for p, k in zip(body, kind) if k == 'leg' and p[2] < 10 and p[0] > 0), 1),
        'trunk_pelvis_to_neck_cm': round(dist(bones['pelvis'], bones['neck_01']), 1),
        'neck_to_head_cm': round(dist(bones['neck_01'], bones['head']), 1),
        'clavicle_cm': round(dist(bones['clavicle_l'], bones['upperarm_l']), 1),
        'upperarm_cm': round(dist(bones['upperarm_l'], bones['lowerarm_l']), 1),
        'forearm_cm': round(dist(bones['lowerarm_l'], bones['hand_l']), 1),
        'hand_to_middle_cm': round(dist(bones['hand_l'], bones['middle_01_l']), 1),
        'shoulder_joints_apart_cm': round(dist(bones['upperarm_l'], bones['upperarm_r']), 1),
        'shoulder_joint_height_cm': round(shoulder_z, 1),
        'shoulders_over_deltoids_cm': round(max(p[0] for p in band) - min(p[0] for p in band), 1),
        # The breadth over the deltoids as a person standing with the arms down shows it: in the A-pose the arm leaves the
        # shoulder outward below the joint, so only the skin within 2 cm of the shoulder joints' height is taken.
        'shoulders_at_joints_cm': round(max(p[0] for p in body if abs(p[2] - shoulder_z) <= 2.0) -
                                        min(p[0] for p in body if abs(p[2] - shoulder_z) <= 2.0), 1),
        'chest_girth_cm': round(chest[1], 1), 'chest_at_cm': chest[0],
        'waist_girth_narrowest_cm': round(waist_natural[1], 1), 'waist_at_cm': waist_natural[0],
        'waist_girth_at_navel_cm': round(girth(pelvis + 8.0, ('trunk',)), 1),
        'hip_girth_cm': round(hip[1], 1), 'hip_at_cm': hip[0],
        'model': mesh.get('constraints', {}),
        'fixed_body_type': mesh.get('fixed_body_type'),
        'vertices': {'body': len(body), 'face': len(mesh.get('face', []))},
    }
    json.dump(figures, open(os.path.join(DIR, 'figures_%s.json' % name), 'w'), indent=1)
    return figures


names = sys.argv[1:] or ['SandboxNPC']
results = {n: measure(n) for n in names}
keys = [k for k in results[names[0]] if k not in ('model', 'vertices', 'fixed_body_type')]
print('%-28s' % 'figure' + ''.join('%14s' % n for n in names))
for k in keys:
    print('%-28s' % k + ''.join('%14s' % results[n][k] for n in names))
print('%-28s' % "the model's own")
for k in ('Height', 'Chest', 'Waist', 'Hip', 'High Hip', 'Across Shoulder', 'Shoulder Height', 'Inseam', 'Upper Arm Length',
          'Lower Arm Length', 'Neck to Waist', 'Fat', 'Masculine/Feminine', 'Muscularity'):
    print('  %-26s' % k + ''.join('%14s' % results[n]['model'].get(k, '-') for n in names))
