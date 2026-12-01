# The seventh window, L6 (FR-18, C26): a hit, a push and a hold in the gathering, the first 1.2 s of a get-up (decision 175), as
# scenarios of the suite: the body of getup_back (felled backward at 3 s, its get-up begun at 5.42 s), struck, pushed or held at 5.8 s.
#   python -I docs\recon\w7\make_gather_suite.py          writes Scenarios\getup_gather_{hit,push,hold}.json
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
with open(os.path.join(REPO, 'Scenarios', 'getup_back.json'), encoding='utf-8-sig') as f:
    base = json.load(f)
FALL = base['events'][0]
C25 = {"control.pose.command_jump_max_nm": {"max": 439.0}}
SCENARIOS = {
    'getup_gather_hit': ([FALL, {"t": 5.8, "type": "impulse", "body": "spine_04", "impulse_ns": 40, "direction": [1, 0, 0]}],
                         {"control.blows.1.state": {"equals": "get_up"}}),
    'getup_gather_push': ([FALL, {"t": 5.8, "type": "impulse", "body": "spine_04", "impulse_ns": 40, "duration_s": 0.5, "direction": [1, 0, 0]}],
                          {}),
    'getup_gather_hold': ([FALL, {"t": 5.6, "type": "effector", "effector": "hand_left", "at_bone": "lowerarm_l", "follow_bone_s": 0.4,
                                  "path": [{"t": 0.0, "location_cm": [-40, -60, 60], "grip": 0}, {"t": 0.3, "location_cm": [0, 0, 3], "grip": 0},
                                           {"t": 0.4, "location_cm": [0, 0, 1], "grip": 1}, {"t": 1.6, "location_cm": [0, 0, 1], "grip": 1},
                                           {"t": 1.7, "location_cm": [0, 0, 1], "grip": 0}, {"t": 2.2, "location_cm": [-40, -60, 60], "grip": 0}]}],
                          {"control.get_up.held_s": {"min": 0.2}}),
}
for name, (events, measures) in SCENARIOS.items():
    data = dict(base)
    data['name'] = name
    data['duration_s'] = 24.0
    data['events'] = ([{"t": 0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"}] if name.endswith('hold') else []) + events
    expect = {"fell": True, "end_state": "standing", "min_get_ups": 1, "max_joint_stretch_cm": 3.0, "measures": dict(C25, **measures)}
    if name.endswith('hold'):
        expect["effector_grabs"] = 1
    data['expect'] = expect
    with open(os.path.join(REPO, 'Scenarios', name + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write('\n')
    print(name)
