# L3's trial scenarios, the hands at the struck place: the audit's blows made anew with room for a hold of 2.5 s and its release.
#   python -I docs\recon\living\make_l3.py        writes Saved\Recon\living\l3\scenarios\l3_*.json
#   python -I docs\recon\living\make_l3.py palm   the same with the body whose hands are flat (Specs\physics\npc_body_palm.json),
#                                                 into Saved\Recon\living\l3\scenarios_palm
# The body faces +y and its left is +x: a blow from the front pushes toward -y, one from the body's right toward +x.
import json, os, sys

PALM = 'palm' in sys.argv
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l3', 'scenarios_palm' if PALM else 'scenarios')
os.makedirs(OUT, exist_ok=True)
BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPCPalm.PA_SandboxNPCPalm" if PALM else "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]


def write(name, duration, events, body=None):
    spec = {"duration_s": duration, "checkpoint_interval_s": 0.0222, "body": body or BODY, "events": events, "name": name}
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(spec, f, indent=2)


def impulse(t, bone, direction, ns, push_s=None):
    event = {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}
    if push_s:
        event["push_s"] = push_s
    return event


# The head, below the knockdown: the jaw from either side, the face, the back of the head, a diagonal.
write('l3_jaw_right', 9.0, [impulse(3.0, 'head', FROM_RIGHT, 20)])
write('l3_jaw_left', 9.0, [impulse(3.0, 'head', FROM_LEFT, 20)])
write('l3_face_front', 9.0, [impulse(3.0, 'head', FRONT, 20)])
write('l3_nape', 9.0, [impulse(3.0, 'head', BEHIND, 20)])
write('l3_jaw_diagonal', 9.0, [impulse(3.0, 'head', [0.7, -0.7, 0], 20)])
write('l3_jaw_light', 9.0, [impulse(3.0, 'head', FROM_RIGHT, 12)])
# The belly and the groin, doubled over.
write('l3_belly_50', 9.0, [impulse(3.0, 'spine_02', FRONT, 50)])
write('l3_groin_50', 9.0, [impulse(3.0, 'pelvis', FRONT, 50)])
# A blow to the face, then one to the belly (the owner: natural as it is).
write('l3_face_then_belly', 10.0, [impulse(3.0, 'head', FRONT, 20), impulse(4.2, 'spine_02', FRONT, 50)])
# FR-18 while the hand holds: a second blow to the head, a push into the chest, and a blow from the other side.
write('l3_hold_hit_again', 10.0, [impulse(3.0, 'head', FROM_RIGHT, 20), impulse(4.2, 'head', FROM_RIGHT, 15)])
write('l3_hold_push_chest', 10.0, [impulse(3.0, 'head', FROM_RIGHT, 20), impulse(4.2, 'spine_04', FRONT, 80)])
write('l3_hold_other_side', 10.0, [impulse(3.0, 'head', FROM_RIGHT, 20), impulse(4.2, 'head', FROM_LEFT, 15)])
# C44, the face held on the floor after a knockdown by the head (35 N*s or more): from the front, from a side, from behind,
# and one that is hit again while it holds its face. The body gets up.
UP = dict(BODY, get_up=True)
write('l3_knock_front', 14.0, [impulse(3.0, 'head', FRONT, 50)], body=UP)
write('l3_knock_side', 14.0, [impulse(3.0, 'head', FROM_RIGHT, 50)], body=UP)
write('l3_knock_behind', 14.0, [impulse(3.0, 'head', BEHIND, 50)], body=UP)
write('l3_knock_front_kicked', 16.0, [impulse(3.0, 'head', FRONT, 50), impulse(6.0, 'spine_02', FROM_RIGHT, 40)], body=UP)
# C43, the palms on a struck place of a body that lies and covers it (R10's cover): knocked down from the front (it lies on its
# back), then 60 N*s into the belly, into the groin and into a thigh from above; and from a side into the trunk.
DOWN = [0, 0, -1]
for name, bone, way in (('trunk', 'spine_02', DOWN), ('groin', 'pelvis', DOWN), ('leg', 'thigh_l', DOWN), ('trunk_side', 'spine_02', FROM_RIGHT)):
    write('l3_cover_' + name, 16.0, [impulse(3.0, 'head', FRONT, 50), impulse(5.0, bone, way, 60)], body=UP)
# C43, the head's cover (the owner: the elbows as close together as they go): knocked down from the front, then 15 N*s on the
# head from a side while it lies. The pose's variants are tried by tuning poses.protect_head.
write('l3_cover_head', 16.0, [impulse(3.0, 'head', FRONT, 50), impulse(5.0, 'head', FROM_RIGHT, 15)], body=UP)
# FR-18, a command while the face is held on the floor: get_up at 5.0 s (the hold begins near 4.3 s and would last 2.5 s).
write('l3_knock_command', 14.0, [impulse(3.0, 'head', FRONT, 50), {"t": 5.0, "type": "console", "command": "Sandbox.Command get_up"}], body=UP)
# A blow into the back of a body that lies on its front (knocked down from behind): no palms, the place is on the trunk's back.
write('l3_cover_back', 16.0, [impulse(3.0, 'head', BEHIND, 50), impulse(5.5, 'spine_02', [0, 0, -1], 60)], body=UP)
# Step 1 of the plan: a foot and a fist at a body that lies, from a side and from above, in place of impulses (a blow with a
# place of its own on the body). The body is knocked down from the front (it lies on its back, its head toward -y); the foot
# or the fist is sent to the struck body where the fall has put it (at_bone), along the world's axes: from +x, the body's
# left, or from above.
def strike_lying(effector, bone, from_side, t=5.0):
    start = [80, 0, 4] if from_side else [0, 0, 70]
    through = [-6, 0, 4] if from_side else [0, 0, -4]
    return {"t": t, "type": "effector", "effector": effector, "at_bone": bone,
            "path": [{"t": 0.0, "location_cm": [220, -100, 40]}, {"t": 0.35, "location_cm": start}, {"t": 0.48, "location_cm": through},
                     {"t": 0.95, "location_cm": start}, {"t": 1.4, "location_cm": [220, 0, 60]}]}
for name, effector, bone, from_side in (('l3_kick_lying_belly', 'foot_right', 'spine_02', True), ('l3_kick_lying_thigh', 'foot_right', 'thigh_l', True),
                                        ('l3_kick_lying_groin', 'foot_right', 'pelvis', False), ('l3_fist_lying_belly', 'hand_right', 'spine_02', False)):
    write(name, 16.0, [impulse(3.0, 'head', FRONT, 50), strike_lying(effector, bone, from_side)], body=UP)
# FR-62, a head that meets the world hard in a fall: felled by 200 N*s into the chest from the front (it falls on its back),
# from behind (on its front), from the right (on its side); and 300 N*s from the front.
for name, way, ns in (('l3_fall_back', FRONT, 200), ('l3_fall_front', BEHIND, 200), ('l3_fall_side', FROM_RIGHT, 200), ('l3_fall_back_300', FRONT, 300)):
    write(name, 14.0, [impulse(3.0, 'spine_04', way, ns)], body=UP)
# FR-18, a hand from outside on the arm that would hold: the suite's yank of the left forearm (the grip closes at 4.0 s and
# holds 0.75 s), and a blow to the jaw from the left 0.1 s later: the left hand is the one of the blow's side, and it is held.
GRAB = [{"t": 0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"},
        {"t": 3, "type": "effector", "effector": "hand_right", "path": [
            {"t": 0, "location_cm": [78.15, -1.46, 98.97], "grip": 0}, {"t": 0.5, "location_cm": [31.65, -1.46, 98.97], "grip": 0},
            {"t": 0.9, "location_cm": [31.65, -1.46, 98.97], "grip": 0}, {"t": 1, "location_cm": [31.65, -1.46, 98.97], "grip": 1},
            {"t": 1.9, "location_cm": [36.65, -1.46, 98.97], "grip": 1}, {"t": 2.0, "location_cm": [36.65, -1.46, 98.97], "grip": 0},
            {"t": 2.5, "location_cm": [131.65, -1.46, 98.97], "grip": 0}]}]
write('l3_held_arm_blow', 10.0, GRAB + [impulse(4.1, 'head', FROM_LEFT, 20)])
write('l3_held_arm_belly', 10.0, GRAB + [impulse(4.1, 'spine_02', FRONT, 50)])
# A family for what a second blow does while a hand holds the head (one scenario that falls or stands is luck): a blow to the
# face or to the jaw, then one into the belly or the chest, at four moments of the hold and three strengths. Its own folder.
FAMILY = OUT + '_family'
os.makedirs(FAMILY, exist_ok=True)
OUT, MAIN = FAMILY, OUT
for first_name, first in (('face', FRONT), ('jaw', FROM_RIGHT)):
    for second_name, bone in (('belly', 'spine_02'), ('chest', 'spine_04')):
        for at in (3.6, 4.2, 4.8, 5.4):
            for ns in (40, 50, 60):
                write('l3_two_%s_%s_%02d_%d' % (first_name, second_name, round(at * 10), ns), 10.0, [impulse(3.0, 'head', first, 20), impulse(at, bone, FRONT, ns)])
print('scenarios', len(os.listdir(MAIN)), '->', MAIN, 'and', len(os.listdir(FAMILY)), '->', FAMILY)
