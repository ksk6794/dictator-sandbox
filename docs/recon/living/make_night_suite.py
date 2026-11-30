# Scenarios for what the night of 30 November built behind switches at 0 or as measures: each switches its switch on for itself
# (console events at 0 s) and expects the behaviour to happen, or runs without the switch and expects it not to; and two that
# hold the new measures to a figure. So that every suite runs that code while the switches are 0 in the files.
#   python -I docs\recon\living\make_night_suite.py        writes Scenarios\*.json (thirteen files)
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Scenarios')
BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
PALM = dict(BODY, physics_asset="/Game/Generated/Physics/PA_SandboxNPCPalm.PA_SandboxNPCPalm")
LAID = dict(BODY, location_cm=[0, 90, 0], laid_deg=0, get_up=True)
FRONT, FROM_RIGHT = [0, -1, 0], [1, 0, 0]
# L5's first trial: R3's catch with arms four times as stiff under a person's torque cap (docs/testing.md, "L5, a first trial").
CATCH = ['fall.catch=1', 'fall.arm_curve=1', 'fall.head=1', 'fall.palms=1', 'fall.arm_far_stiffness=4', 'fall.arm_brace_stiffness=4',
         'fall.arm_touch_stiffness=3', 'fall.catch_max_torque_scale=0.4', 'fall.catch_reach=0.75', 'fall.catch_blend_s=0.08']


def tune(*settings):
    return [{"t": 0, "type": "console", "command": "Sandbox.Tune " + setting} for setting in settings]


def impulse(t, bone, direction, ns):
    return {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}


def write(name, duration, body, events, expect):
    spec = {"name": name, "duration_s": duration, "body": body, "events": events, "expect": expect}
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(spec, f, indent=2)
        f.write('\n')


# L4 on the floor (reactions.lying_flinch): a lying head struck from a side with 15 N*s gives as a standing one does and goes
# 17 cm in 0.2 s; without the switch 12 cm and no flinch.
write('lying_flinch_head_side', 14.0, LAID, tune('reactions.lying_flinch=1') + [impulse(1.2, 'head', FROM_RIGHT, 15)],
      {"end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.lying_flinches": {"min": 1, "max": 1}, "control.blows.0.travel_cm": {"min": 15.0, "max": 25.0},
                    "control.blows.0.state": {"equals": "lying"}}})
write('lying_flinch_not_without_switch', 14.0, LAID, [impulse(1.2, 'head', FROM_RIGHT, 15)],
      {"end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.lying_flinches": {"max": 0}, "control.blows.0.travel_cm": {"min": 8.0, "max": 14.0}}})
# L5, step 1 (the measure, always on): a blow of 200 N*s from a side has the sign of a fall a quarter of a second or more before
# the fall is called; a blow of 30 N*s into the chest has none.
write('fall_sign_before_side_fall', 10.0, BODY, [impulse(3.0, 'spine_04', FROM_RIGHT, 200)],
      {"fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
       "measures": {"control.fall.sign.signs": {"min": 1, "max": 1}, "control.fall.sign.lead_s.0": {"min": 0.25, "max": 0.6},
                    "control.fall.sign.falls_without": {"max": 0}, "control.fall.sign.stood": {"max": 0}}})
write('fall_sign_none_at_30', 8.0, BODY, [impulse(3.0, 'spine_04', FRONT, 30)],
      {"fell": False, "end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.fall.sign.signs": {"max": 0}, "control.fall.sign.falls_without": {"max": 0}}})
# L5, item 4 (fall.turn_side_fall): with the first trial's catch, a fall to a side turns (R3's turn is for a fall backward or
# forward only: without the switch the side is 0).
write('fall_side_turns', 10.0, BODY, tune(*(CATCH + ['fall.turn=1', 'fall.turn_side_fall=1', 'fall.turn_min_s=0.1'])) + [impulse(3.0, 'spine_04', FROM_RIGHT, 200)],
      {"fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
       "measures": {"control.fall.r3.turn_side": {"min": 1, "max": 1}, "control.fall.r3.arms_caught": {"min": 1},
                    "control.pose.target_step_max_deg": {"max": 94.0}}})
write('fall_side_no_turn_without_switch', 10.0, BODY, tune(*(CATCH + ['fall.turn=1', 'fall.turn_min_s=0.1'])) + [impulse(3.0, 'spine_04', FROM_RIGHT, 200)],
      {"fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
       "measures": {"control.fall.r3.turn_side": {"min": 0, "max": 0}, "control.fall.r3.arms_caught": {"min": 1}}})
# L5, item 1 (fall.ready): the fall's run begins at the sign, while the body still staggers: the trunk is then 0.35 s or more
# from the floor by the fall's own sense (0.25 s when the run begins as the fall is called).
write('fall_ready_begins_at_sign', 10.0, BODY, tune(*(CATCH + ['fall.ready=1'])) + [impulse(3.0, 'spine_04', FROM_RIGHT, 200)],
      {"fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
       "measures": {"control.fall.r3.start_time_to_impact_s": {"min": 0.35}, "control.fall.sign.lead_s.0": {"min": 0.25},
                    "control.pose.target_step_max_deg": {"max": 94.0}}})
# FR-62 (behaviour.fall_hurt), on the flat hands as L3's palm scenarios are: felled on its back by 300 N*s the head meets the
# floor fast, and the body reaches for its face once it lies (the hold itself is given up: the hands arrive late).
write('fall_hurt_back_reaches_for_face', 16.0, dict(PALM, get_up=True), tune('behaviour.palm_hold=1', 'behaviour.knockdown_face=1', 'behaviour.fall_hurt=1') + [impulse(3.0, 'spine_04', FRONT, 300)],
      {"fell": True, "end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.behaviour.fall_hurts": {"min": 1, "max": 1}, "control.behaviour.fall_hurt_max_mps": {"min": 3.0},
                    "control.behaviour.knockdown_face_holds": {"min": 1, "max": 1}}})
# L6, step 1 (the measure, always on): a get-up's first second is listed, whole, with a hand that moves.
write('getup_first_second_measured', 12.0, LAID, [],
      {"end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.get_up.first_seconds.0.lasted_s": {"min": 0.99, "max": 1.01}, "control.get_up.first_seconds.0.hand_mps": {"min": 0.5, "max": 12.0},
                    "control.get_up.first_seconds.0.hand_travel_03_cm": {"min": 5.0}}})
# The suite's largest command jump (balance.step_ease_tilt_deg_per_s): the second step of a body felled from a side begins with
# the pelvis tilted by 21 degrees; eased in over the tilt's time the calf's command no longer jumps by 439 N*m (274 is the
# run's largest then, a thigh before that step). The fall's own course is not held: it changes from rate to rate.
write('step_tilted_eases_in', 10.0, BODY, tune('balance.step_ease_tilt_deg_per_s=250') + [impulse(3.0, 'spine_04', FROM_RIGHT, 200)],
      {"fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
       "measures": {"control.pose.command_jump_max_nm": {"max": 300.0}, "control.fall.sign.signs": {"min": 1, "max": 1}}})
# Row 29 (balance.chosen_step_push): a shove of 30 N*s into the chest spread over a tenth of a second is stepped off as a blow
# of 30 is (without the switch the body stands through it: of such a shove the hit is 6 N*s), and stands.
write('push_chest_30_over_tenth_steps', 8.0, BODY, tune('balance.chosen_step_push=1') + [dict(impulse(3.0, 'spine_04', FRONT, 30), duration_s=0.1)],
      {"fell": False, "end_state": "standing", "max_joint_stretch_cm": 2.0,
       "measures": {"control.chosen_step_count": {"min": 1, "max": 1}, "control.recovery_step_count": {"min": 1, "max": 3}}})
# L6, step 2 (getup.start_order): the start crossed part by part. A body laid on its back gets up at the first attempt in the
# same 3.2 s, and its fastest hand goes 13.5 cm in the first 0.3 s (30.4 cm by one share for the whole pose).
write('getup_start_part_by_part', 12.0, LAID, tune('getup.start_order=1'),
      {"end_state": "standing", "min_get_ups": 1, "max_get_up_attempts": 1, "max_joint_stretch_cm": 2.0,
       "measures": {"control.get_up.first_seconds.0.hand_travel_03_cm": {"min": 5.0, "max": 20.0},
                    "control.get_up.first_seconds.0.lasted_s": {"min": 0.99, "max": 1.01}}})
# L6, step 2, the second trial: the body gathers itself part by part over 1.2 s while the clip's clock waits (getup.start_order
# with ease_s and start_order_s 1.2): one attempt, standing, and in the first 0.6 s no hand goes faster than 1 m/s (0.8 here; 2.0
# today) and none changes its velocity by more than 20 m/s2 from one frame to the next (9 here; 24 today).
write('getup_gathers_over_a_second', 12.0, LAID, tune('getup.start_order=1', 'getup.ease_s=1.2', 'getup.start_order_s=1.2'),
      {"end_state": "standing", "min_get_ups": 1, "max_get_up_attempts": 1, "max_joint_stretch_cm": 2.0,
       "measures": {"control.get_up.first_seconds.0.hand_mps_06": {"min": 0.2, "max": 1.0},
                    "control.get_up.first_seconds.0.hand_accel_06_mps2": {"max": 20.0}}})
print('written thirteen scenarios into', OUT)
