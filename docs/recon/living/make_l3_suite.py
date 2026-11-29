# L3's scenarios for the suite, written while its switches are 0 in the files: each switches the palm's hold on for itself (a
# console event at 0 s) and stands on the body with flat hands (Specs\physics\npc_body_palm.json), so that the palm's code, the
# end aim of an arm's placement and that body are run by every suite. When the owner's yes switches L3 on, the console
# events go and the scenarios move to the default body.
#   python -I docs\recon\living\make_l3_suite.py        writes Scenarios\palm_*.json
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Scenarios')
BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPCPalm.PA_SandboxNPCPalm",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
JUMP = "control.pose.command_jump_max_nm"
STEP = "control.pose.target_step_max_deg"
LIFE = "control.behaviour."


def tune(*names):
    return [{"t": 0, "type": "console", "command": "Sandbox.Tune behaviour.%s=1" % name} for name in names]


def impulse(t, bone, direction, ns):
    return {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}


def write(name, duration, events, expect, body=None):
    spec = {"name": name, "duration_s": duration, "body": body or BODY, "events": events, "expect": expect}
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(spec, f, indent=2)
        f.write('\n')


def stands(steps, **measures):
    # It keeps its feet, within C25's bounds (439 N*m of a command's jump; a target's step well under the suite's 94 degrees).
    expect = {"fell": False, "end_state": "standing", "max_recovery_steps": steps, "max_joint_stretch_cm": 2.0,
              "measures": {JUMP: {"max": 439.0}, STEP: {"max": 70.0}}}
    expect["measures"].update(measures)
    return expect


# C41: the jaw from the right is held by the right palm (the left hand before the face today), which comes to the head.
write('palm_jaw_right_holds', 9.0, tune('palm_hold') + [impulse(3.0, 'head', FROM_RIGHT, 20)],
      stands(0, **{LIFE + 'face_holds': {"min": 1, "max": 1}, LIFE + 'face_hold_hand': {"equals": "right"}, LIFE + 'palm_holds': {"min": 1, "max": 1},
                   LIFE + 'palm_gap_min_cm.1': {"max": 1.5}, LIFE + 'palm_touch_s.1': {"min": 0.3}, LIFE + 'palm_held_s.1': {"min": 2.3, "max": 2.7}}))
# And from the left by the left.
write('palm_jaw_left_holds', 9.0, tune('palm_hold') + [impulse(3.0, 'head', FROM_LEFT, 20)],
      stands(0, **{LIFE + 'face_holds': {"min": 1, "max": 1}, LIFE + 'face_hold_hand': {"equals": "left"}, LIFE + 'palm_holds': {"min": 1, "max": 1},
                   LIFE + 'palm_gap_min_cm.0': {"max": 1.5}, LIFE + 'palm_touch_s.0': {"min": 0.3}, LIFE + 'palm_held_s.0': {"min": 2.3, "max": 2.7}}))
# The back of the head, its own switch: a palm on it (nothing without the switch: a blow from behind is not held).
write('palm_nape_holds', 9.0, tune('palm_hold', 'palm_hold_behind') + [impulse(3.0, 'head', BEHIND, 20)],
      stands(0, **{LIFE + 'face_holds': {"min": 1, "max": 1}, LIFE + 'face_hold_gap_min_cm': {"max": 2.5}}))
write('palm_nape_not_without_switch', 8.0, tune('palm_hold') + [impulse(3.0, 'head', BEHIND, 20)],
      stands(0, **{LIFE + 'face_holds': {"max": 0}, LIFE + 'palm_holds': {"max": 0}}))
# C42: both palms across a struck belly, one above the other; the farther of the two within 8 cm of the trunk (17 cm from
# their points today, the elbows out); the lower palm, the right, in contact with the trunk itself for half a second or more.
write('palm_belly_holds', 9.0, tune('palm_hold') + [impulse(3.0, 'spine_02', FRONT, 50)],
      stands(3, **{LIFE + 'belly_holds': {"min": 1, "max": 1}, LIFE + 'palm_holds': {"min": 2, "max": 2}, LIFE + 'belly_hold_gap_min_cm': {"max": 8.0},
                   LIFE + 'palm_contact_s.1': {"min": 0.5}}))
# FR-18: a hand from outside on the arm that would hold means no hold (the suite's yank of the left forearm, then a blow to
# the jaw from the left).
GRAB = [{"t": 0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"},
        {"t": 3, "type": "effector", "effector": "hand_right", "path": [
            {"t": 0, "location_cm": [78.15, -1.46, 98.97], "grip": 0}, {"t": 0.5, "location_cm": [31.65, -1.46, 98.97], "grip": 0},
            {"t": 0.9, "location_cm": [31.65, -1.46, 98.97], "grip": 0}, {"t": 1, "location_cm": [31.65, -1.46, 98.97], "grip": 1},
            {"t": 1.9, "location_cm": [36.65, -1.46, 98.97], "grip": 1}, {"t": 2.0, "location_cm": [36.65, -1.46, 98.97], "grip": 0},
            {"t": 2.5, "location_cm": [131.65, -1.46, 98.97], "grip": 0}]}]
write('palm_held_arm_no_hold', 10.0, tune('palm_hold') + GRAB + [impulse(4.1, 'head', FROM_LEFT, 20)],
      stands(0, **{LIFE + 'face_holds': {"max": 0}, LIFE + 'palm_holds': {"max": 0}}))
# C44: knocked down by a blow to the face, the body that lies takes its face in both palms for 2.5 s, and then gets up.
write('palm_knockdown_face', 14.0, tune('palm_hold', 'knockdown_face') + [impulse(3.0, 'head', FRONT, 50)],
      {"fell": True, "end_state": "standing", "min_get_ups": 1, "max_joint_stretch_cm": 2.0,
       "measures": {JUMP: {"max": 439.0}, STEP: {"max": 94.1}, LIFE + 'knockdown_face_holds': {"min": 1, "max": 1}, LIFE + 'knockdown_face_s': {"min": 2.3, "max": 2.7},
                    LIFE + 'palm_gap_min_cm.0': {"max": 1.5}, LIFE + 'palm_gap_min_cm.1': {"max": 1.5}}},
      body=dict(BODY, get_up=True))
# C43: a body that lies (knocked down from the front) and is struck in the belly, and one struck in the left thigh: over the
# cover's pose both palms at the belly, within 7 cm of the trunk's shape (they lie on each other and do not touch it: the
# drawn-up thighs are in the way); the left palm at the thigh, within 3 cm of it, for two seconds or more.
for name, bone, hands, measures in (
        ('palm_cover_trunk_lying', 'spine_02', 2, {LIFE + 'palm_gap_min_cm.0': {"max": 7.0}, LIFE + 'palm_gap_min_cm.1': {"max": 7.0}, LIFE + 'palm_held_s.0': {"min": 2.0}}),
        ('palm_cover_leg_lying', 'thigh_l', 1, {LIFE + 'palm_gap_min_cm.0': {"max": 3.0}, LIFE + 'palm_held_s.0': {"min": 2.0}})):
    expect = {"fell": True, "end_state": "standing", "min_get_ups": 1, "max_joint_stretch_cm": 2.0,
              "measures": {JUMP: {"max": 439.0}, STEP: {"max": 94.1}, LIFE + 'cover_palm_holds': {"min": 1, "max": 1},
                           LIFE + 'cover_palm_hands': {"min": hands, "max": hands}}}
    expect["measures"].update(measures)
    write(name, 16.0, tune('palm_hold', 'cover_palms') + [impulse(3.0, 'head', FRONT, 50), impulse(5.0, bone, [0, 0, -1], 60)], expect, body=dict(BODY, get_up=True))
print('scenarios 9 ->', OUT)
