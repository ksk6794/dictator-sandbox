# L1: the suite's scenarios of a lying body that breathes, with what they expect (C51, C17, and the phase struck, pushed and held:
# FR-18, C26). Written to a staging folder first (Saved\Recon\living\l1_breath\suite) and run there by Tools\sweep.ps1 -Files with
# the breath tuned on and off; with "repo" as an argument, into Scenarios\ (once the switch is on in the files).
#   python -I docs\recon\living\make_l1_suite.py [repo]
import json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Scenarios') if 'repo' in sys.argv else os.path.join(REPO, 'Saved', 'Recon', 'living', 'l1_breath', 'suite')
os.makedirs(OUT, exist_ok=True)

BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
BACKWARD = {"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, -1, 0]}
FORWARD = {"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, 1, 0]}
STILL = "metrics.stillness.longest_still_by_state_s.lying"
STEP = "control.pose.target_step_max_deg"


def write(name, duration, events, expect):
    scenario = {"name": name, "duration_s": duration, "body": BODY, "events": events, "expect": expect}
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
        f.write('\n')


# C51 and C17: knocked down backward and left to lie, the body is never still for a second, and its fall still ends in time.
write('breath_lying', 14.0, [BACKWARD], {
    "fell": True, "end_state": "lying", "max_rest_after_fall_s": 3.0, "max_energy_gain_j": 40.0, "max_joint_stretch_cm": 2.0,
    "measures": {STILL: {"max": 1.0}, "control.behaviour.breath_front_max": {"max": 0.0}, STEP: {"max": 110.0}}})
FRONT = "control.behaviour.breath_front_max"
# On its chest (behaviour.breath_front): knocked down forward by a blow the body lies half on a side, its front to the floor, and
# breathes by the front's pose; it too is never still for a second (1.79 s by poses.breath alone).
write('breath_lying_front', 14.0, [FORWARD], {
    "fell": True, "end_state": "lying", "max_rest_after_fall_s": 3.0, "max_energy_gain_j": 40.0, "max_joint_stretch_cm": 2.0,
    "measures": {STILL: {"max": 1.0}, FRONT: {"min": 0.9}, STEP: {"max": 110.0}}})
# Flat on its chest: pushed forward by two fists through the chest at 4 m/s (the knockdowns' shove forward), left to lie.
SHOVE = [{"t": 3.0, "type": "effector", "effector": hand, "path": [
    {"t": 0.0, "location_cm": [x, -70, 128]}, {"t": 0.8, "location_cm": [x, 250, 128]},
    {"t": 1.8, "location_cm": [x, 250, 158]}, {"t": 2.8, "location_cm": [x, -70, 198]}]} for hand, x in (("hand_left", -12), ("hand_right", 12))]
write('breath_lying_flat', 14.0, SHOVE, {
    "fell": True, "end_state": "lying", "max_rest_after_fall_s": 3.0, "max_energy_gain_j": 40.0, "max_joint_stretch_cm": 2.0,
    "measures": {STILL: {"max": 1.0}, FRONT: {"min": 0.9}, STEP: {"max": 110.0}}})
# Struck while it breathes on its chest (15 N*s into the head from a side): the head is covered as on its back.
write('breath_front_hit', 16.0, [FORWARD, {"t": 9.0, "type": "impulse", "body": "head", "impulse_ns": 15, "direction": [1, 0, 0]}], {
    "fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
    "measures": {"control.behaviour.covers.0.place": {"equals": "head"}, FRONT: {"min": 0.9}, STEP: {"max": 110.0}}})
# Struck while it breathes (15 N*s into the head from a side): it covers its head as a body that does not breathe does.
write('breath_phase_hit', 16.0, [BACKWARD, {"t": 9.0, "type": "impulse", "body": "head", "impulse_ns": 15, "direction": [1, 0, 0]}], {
    "fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
    "measures": {"control.behaviour.covers.0.place": {"equals": "head"}, "control.behaviour.covers.0.both_within_s": {"min": 0, "max": 0.6},
                 STILL: {"max": 1.0}, STEP: {"max": 110.0}}})
# Pushed while it breathes (60 N on the chest from a side for 1.5 s; the floor holds a lying body with about 540 N of friction):
# the chest gives a centimetre, nothing is covered, and the breath goes on.
write('breath_phase_push', 16.0, [BACKWARD, {"t": 9.0, "type": "impulse", "body": "spine_04", "impulse_ns": 90, "direction": [1, 0, 0], "duration_s": 1.5}], {
    "fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
    "measures": {"control.pushes.0.displacement_cm": {"min": 0.5, "max": 5.0}, STILL: {"max": 1.0}, STEP: {"max": 110.0}}})
# Held while it breathes: a hand takes the left forearm, lifts it 43 cm, holds it a second and lets go.
write('breath_phase_hold', 16.0, [
    BACKWARD,
    {"t": 9.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
        {"t": 0.0, "location_cm": [60, -200, 120], "grip": 0},
        {"t": 0.7, "location_cm": [0, 0, 25], "grip": 0},
        {"t": 1.1, "location_cm": [0, 0, 7], "grip": 0},
        {"t": 1.3, "location_cm": [0, 0, 7], "grip": 1},
        {"t": 2.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.4, "location_cm": [0, 0, 50], "grip": 0},
        {"t": 3.9, "location_cm": [0, 0, 90], "grip": 0}]}], {
    "fell": True, "end_state": "lying", "max_joint_stretch_cm": 2.0,
    "effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "grab_events": 1, "max_grab_stretch_cm": 3.0,
    "measures": {STILL: {"max": 1.0}, STEP: {"max": 110.0}}})
print("written 7 scenarios to", OUT)
