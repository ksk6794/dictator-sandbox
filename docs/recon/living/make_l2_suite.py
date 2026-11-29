# L2 (the legs: the step and the stance): the suite's scenarios with what they expect (C45, C46, FR-64, and the step and the
# follow struck, pushed and held: FR-18, C26). Written to a staging folder first (Saved\Recon\living\l2\suite) and run there
# by Tools\sweep.ps1 -Files with L2's switches tuned on and off; with "repo" as an argument, into Scenarios\ (once the
# switches are on in the files). Each scenario that expects the new behaviour fails with the switches at 0.
#   python -I docs\recon\living\make_l2_suite.py [repo]
import json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Scenarios') if 'repo' in sys.argv else os.path.join(REPO, 'Saved', 'Recon', 'living', 'l2', 'suite')
os.makedirs(OUT, exist_ok=True)

BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
JUMP = "control.pose.command_jump_max_nm"
FIRST_FOOT = "control.recovery_steps.0.foot"
CHOSEN, FOLLOW = "control.chosen_step_count", "control.follow_step_count"
names = []


def write(name, duration, events, expect, body=None, extra=None):
    scenario = {"name": name, "duration_s": duration, "body": body or BODY, "events": events}
    scenario.update(extra or {})
    scenario["expect"] = expect
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
        f.write('\n')
    names.append(name)


def impulse(t, bone, direction, ns, push_s=None):
    event = {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}
    if push_s:
        event["duration_s"] = push_s
    return event


def kick(start, strike, reach_s=0.1282):
    path = [{"t": 0.0, "location_cm": start}, {"t": reach_s, "location_cm": strike}, {"t": reach_s + 0.4, "location_cm": start}]
    return {"t": 3.0, "type": "effector", "effector": "foot_right", "path": path}


def stands(**more):
    # What every scenario in which the body keeps its feet holds: it ends standing in its stance, with no command jump
    # over C25's 439 N*m and no energy from its muscles.
    expect = {"fell": False, "end_state": "standing", "max_stance_error_cm": 8.0, "max_feet_apart_error_cm": 6.0, "max_feet_fore_aft_cm": 8.0,
              "max_energy_gain_j": 1.0, "max_joint_stretch_cm": 2.0, "measures": {JUMP: {"max": 439.0}}}
    measures = more.pop("measures", {})
    expect.update(more)
    expect["measures"].update(measures)
    return expect


# C45 and C46, the owner's films. A push of 30 N*s into the chest is stepped off: one chosen step back, the other foot
# follows, and the body stays where it went (it leant and came back: no step, the feet where they stood).
write('legs_chest_30_steps', 8.0, [impulse(3.0, 'spine_04', FRONT, 30)],
      stands(min_recovery_steps=1, max_recovery_steps=1, min_follow_steps=1, min_feet_travel_cm=15.0, max_feet_travel_cm=40.0,
             measures={CHOSEN: {"min": 1}, FIRST_FOOT: {"equals": "foot_r"}}))
# 80 N*s into the chest: a step back that is needed, the other foot follows, and the body does not go back to where it stood
# (the same foot came forward again and the body ended 6 cm from its place). The right foot steps (the owner named it;
# balance.straight_step_foot 2).
write('legs_chest_80_stays', 9.0, [impulse(3.0, 'spine_04', FRONT, 80)],
      stands(min_recovery_steps=1, max_recovery_steps=2, min_follow_steps=1, min_feet_travel_cm=30.0, measures={FIRST_FOOT: {"equals": "foot_r"}}))
# Between the shoulder blades, 40 N*s: a step forward and the other foot after it.
write('legs_back_40_steps', 8.0, [impulse(3.0, 'spine_04', BEHIND, 40)],
      stands(min_recovery_steps=1, max_recovery_steps=1, min_follow_steps=1, min_feet_travel_cm=15.0, max_feet_travel_cm=40.0, measures={CHOSEN: {"min": 1}}))
# The face from the front, 20 N*s: a half-step back (FR-64).
write('legs_face_20_half_step', 8.0, [impulse(3.0, 'head', FRONT, 20)],
      stands(min_recovery_steps=1, max_recovery_steps=1, min_follow_steps=1, min_feet_travel_cm=8.0, max_feet_travel_cm=25.0, measures={CHOSEN: {"min": 1}}))
# The chest from a side and on a diagonal, 30 N*s: stepped off to that side, never across the other foot.
write('legs_chest_side_30_steps', 8.0, [impulse(3.0, 'spine_04', FROM_RIGHT, 30)],
      stands(min_recovery_steps=1, max_recovery_steps=1, min_feet_travel_cm=10.0, measures={CHOSEN: {"min": 1}, "control.recovery_steps.0.cross": {"equals": "none"}}))
# A thigh struck from the front, 60 N*s: the other foot steps back and the struck leg follows it; the body stays back.
write('legs_thigh_front_60_follows', 8.0, [impulse(3.0, 'thigh_l', FRONT, 60, 0.05)],
      stands(min_recovery_steps=1, max_recovery_steps=2, min_follow_steps=1, min_feet_travel_cm=15.0))
# What is not stepped off (decision 96's table): 10 N*s into the chest, 40 N*s into the side and into the small of the back.
for name, bone, way, ns in (('legs_chest_10_stands', 'spine_04', FRONT, 10), ('legs_side_40_stands', 'spine_02', FROM_RIGHT, 40),
                            ('legs_small_back_40_stands', 'spine_02', BEHIND, 40)):
    # (40 N*s into the side slides the feet 7 cm nearer each other, under the 8 cm from which the stance is gathered.)
    write(name, 8.0, [impulse(3.0, bone, way, ns)], stands(max_recovery_steps=0, max_feet_travel_cm=6.0, max_feet_apart_error_cm=8.0, measures={CHOSEN: {"max": 0}}))
# Two blows into the chest 0.4 s apart: the body steps back, takes the second where it stands, and does not fall (the owner,
# 29 November 2026: "without a fall").
write('legs_two_chest_stands', 9.0, [impulse(3.0, 'spine_04', FRONT, 30), impulse(3.4, 'spine_04', FRONT, 30)],
      stands(min_recovery_steps=1, max_recovery_steps=3, min_feet_travel_cm=15.0, measures={CHOSEN: {"min": 1}}))

# C46, the kicks at a leg that it stands: three steps at most, and the feet back in a stance (nine steps after the kick at
# the shin; the feet left 38 cm apart and 37 fore and aft after the kick under the knee).
# The struck leg steps first (balance.leg_step): the other foot's step across is what the nine steps began with.
write('legs_kick_shin_gathers', 10.0, [kick([12, 100, 28], [12, -2, 30])],
      stands(min_recovery_steps=1, max_recovery_steps=3, min_follow_steps=1, measures={FIRST_FOOT: {"equals": "foot_l"}}))
write('legs_kick_ankle_back_gathers', 10.0, [kick([12, -100, 14], [12, 4, 14])], stands(min_recovery_steps=1, max_recovery_steps=3, min_follow_steps=1))
# FR-64, the knee that gives. A kick at the back of the knee: the knee gives, the struck leg steps, the other foot follows.
write('legs_kick_knee_gives', 10.0, [kick([12, -100, 46], [12, 2, 48])],
      stands(min_recovery_steps=1, max_recovery_steps=3, min_follow_steps=1, measures={"control.knee_gives": {"min": 1}, "control.knee_fells": {"max": 0}}))
# A light blow into the thigh from behind: the knee gives and the body keeps its feet where they stand.
write('legs_knee_light_stands', 8.0, [impulse(3.0, 'thigh_l', BEHIND, 40, 0.05)],
      stands(max_recovery_steps=0, max_feet_travel_cm=6.0, measures={"control.knee_gives": {"min": 1}, "control.knee_fells": {"max": 0}}))
# A hard one fells it, and it gets up.
write('legs_knee_hard_falls', 13.0, [impulse(3.0, 'thigh_l', BEHIND, 120, 0.05)],
      {"fell": True, "end_state": "standing", "min_get_ups": 1, "max_energy_gain_j": 40.0, "max_joint_stretch_cm": 2.0,
       "measures": {"control.knee_fells": {"min": 1, "max": 1}, JUMP: {"max": 439.0}}},
      body=dict(BODY, get_up=True))

# The wall (L1's fifth film, decision 109): pushed sideways into a wall 75 cm away with 200 N*s the body leans on it, steps
# off it and gathers its stance (a regrouping step asked of a body that the wall held: seven steps, a fall, 95 J).
ROOM_BODY = dict(BODY, location_cm=[-225, -120, 0], get_up=True)
write('legs_wall_side_stands', 10.0, [impulse(3.0, 'spine_04', FROM_LEFT, 200)],
      {"fell": False, "end_state": "standing", "max_stance_error_cm": 8.0, "max_energy_gain_j": 5.0, "max_joint_stretch_cm": 2.0, "max_recovery_steps": 5,
       "measures": {JUMP: {"max": 439.0}}},
      body=ROOM_BODY, extra={"map": "/Game/Generated/Maps/GetUpRoom"})

# FR-18: a hit, a push and a hold while the chosen step is made (the foot is in the air 3.11 to 3.36 s) and while the other
# foot follows (asked for after the landing, in the air from about 3.7 s).
CHEST = impulse(3.0, 'spine_04', FRONT, 30)
write('legs_phase_step_hit', 9.0, [CHEST, impulse(3.2, 'spine_02', FROM_RIGHT, 30)], stands(min_recovery_steps=1, max_recovery_steps=4, measures={CHOSEN: {"min": 1}}))
write('legs_phase_step_push', 10.0, [CHEST, impulse(3.15, 'spine_04', FRONT, 90, 1.5)], stands(min_recovery_steps=1, max_recovery_steps=4, measures={CHOSEN: {"min": 1}}))
write('legs_phase_follow_hit', 9.0, [CHEST, impulse(3.75, 'spine_02', FROM_RIGHT, 30)], stands(min_recovery_steps=1, max_recovery_steps=4, measures={CHOSEN: {"min": 1}}))
write('legs_phase_follow_push', 10.0, [CHEST, impulse(3.70, 'spine_04', FRONT, 90, 1.5)], stands(min_recovery_steps=1, max_recovery_steps=4, measures={CHOSEN: {"min": 1}}))
# A hand that has taken the left forearm before the blow and holds it where it took it until 7 s: the body steps as far as the
# hand lets it, and gathers its stance when it is let go.
HOLD = {"t": 1.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
    {"t": 0.0, "location_cm": [45, 10, 0], "grip": 0},
    {"t": 0.7, "location_cm": [12, 0, 0], "grip": 0},
    {"t": 1.0, "location_cm": [6, 0, 0], "grip": 0},
    {"t": 1.2, "location_cm": [6, 0, 0], "grip": 1},
    {"t": 6.0, "location_cm": [6, 0, 0], "grip": 1},
    {"t": 6.1, "location_cm": [6, 0, 0], "grip": 0},
    {"t": 6.6, "location_cm": [45, 10, 0], "grip": 0}]}
write('legs_phase_hold', 11.0, [HOLD, CHEST],
      stands(min_recovery_steps=1, max_recovery_steps=4, measures={CHOSEN: {"min": 1}, "control.grab_events": {"min": 1}}))

print('scenarios', len(names), '->', OUT)
