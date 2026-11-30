# The seventh window, L7: the suite's scenarios of the guard with both forearms (perception.guard_both), each with the session's
# perception switched on for itself (gaze, anticipation, guard; 0 in the files, on in a session with -Perception): a hand that comes
# to 32 cm of the face and stays (the guard raised with both arms), the same hand that then strikes through to the face (a hit on the
# guard), and a second hand that takes hold of the second guarding forearm (the guard lets that arm go to the hand).
#   python -I docs\recon\w7\make_l7_suite.py            writes Scenarios\guard_both_*.json
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
with open(os.path.join(REPO, 'Scenarios', 'perceive_hand_front.json'), encoding='utf-8-sig') as f:
    BODY = json.load(f)['body']
ON = [{"t": 0, "type": "console", "command": "Sandbox.Tune perception.gaze=1"},
      {"t": 0, "type": "console", "command": "Sandbox.Tune perception.anticipate=1"},
      {"t": 0, "type": "console", "command": "Sandbox.Tune perception.guard=1"}]
COME = [{"t": 0, "location_cm": [0, 110, 155]}, {"t": 0.5, "location_cm": [0, 110, 155]}, {"t": 0.9, "location_cm": [0, 32, 155]}]
C25 = {"control.pose.command_jump_max_nm": {"max": 439.0}, "control.pose.target_step_max_deg": {"max": 94.1}}
SCENARIOS = {
    'guard_both_raised': {
        "events": ON + [{"t": 2.5, "type": "effector", "effector": "hand_right",
                         "path": COME + [{"t": 2.4, "location_cm": [0, 32, 155]}, {"t": 3.0, "location_cm": [0, 120, 150]}]}],
        "expect": {"end_state": "standing", "max_joint_stretch_cm": 2.0,
                   "measures": dict(C25, **{"control.perception.guards": {"min": 1}, "control.perception.guards_both": {"min": 1}})}},
    'guard_both_hit': {
        "events": ON + [{"t": 2.5, "type": "effector", "effector": "hand_right",
                         "path": COME + [{"t": 1.5, "location_cm": [0, 32, 155]}, {"t": 1.62, "location_cm": [0, -10, 158]},
                                         {"t": 2.2, "location_cm": [0, 120, 150]}]}],
        "expect": {"fell": False, "max_joint_stretch_cm": 2.0,
                   "measures": dict(C25, **{"control.perception.guards_both": {"min": 1}})}},
    'guard_both_held': {
        "events": ON + [{"t": 0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"},
                        {"t": 2.5, "type": "effector", "effector": "hand_right",
                         "path": COME + [{"t": 3.0, "location_cm": [0, 32, 155]}, {"t": 3.6, "location_cm": [0, 120, 150]}]},
                        {"t": 3.25, "type": "effector", "effector": "hand_left", "at_bone": "lowerarm_r", "follow_bone_s": 0.5,
                         "path": [{"t": 0, "location_cm": [-40, 60, 20], "grip": 0}, {"t": 0.4, "location_cm": [0, 0, 3], "grip": 0},
                                  {"t": 0.5, "location_cm": [0, 0, 1], "grip": 1}, {"t": 1.6, "location_cm": [0, 0, 1], "grip": 1},
                                  {"t": 1.7, "location_cm": [0, 0, 1], "grip": 0}, {"t": 2.2, "location_cm": [-40, 60, 20], "grip": 0}]}],
        "expect": {"end_state": "standing", "max_joint_stretch_cm": 2.0,
                   "measures": dict(C25, **{"control.perception.guards_both": {"min": 1}, "control.perception.guard_arms_held": {"min": 1}})}},
}
for name, spec in SCENARIOS.items():
    data = {"name": name, "duration_s": 7.0, "body": BODY, "events": spec["events"], "expect": spec["expect"]}
    with open(os.path.join(REPO, 'Scenarios', name + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write('\n')
    print(name)
