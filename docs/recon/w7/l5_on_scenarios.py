# The seventh window: L5 switched on in the files (decision 174). The scenarios that switched R3's and L5's values on for
# themselves now test the files: their console events that set fall.* are taken out, and with them the expectation that the
# console changed something; fall_side_no_turn_without_switch switches the side turn off for itself, as its name says; the fall
# forward into a wall with FR-62's palm is given 30 s (its first get-up at the wall is given up and the second stands).
#   python -I docs\recon\w7\l5_on_scenarios.py
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
STRIP = ('fall_back_r3', 'fall_catch_forward', 'fall_catch_side', 'fall_phase_catch_hit', 'fall_phase_catch_hold',
         'fall_phase_catch_push', 'fall_side_turns', 'fall_ready_begins_at_sign', 'fall_side_no_turn_without_switch')


def load(name):
    path = os.path.join(REPO, 'Scenarios', name + '.json')
    with open(path, encoding='utf-8-sig') as f:
        return path, json.load(f)


def save(path, data):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write('\n')


for name in STRIP:
    path, d = load(name)
    before = len(d['events'])
    d['events'] = [e for e in d['events'] if not (e.get('type') == 'console' and 'Sandbox.Tune fall.' in e.get('command', ''))]
    d.get('expect', {}).pop('tuning_changes', None)
    if name == 'fall_side_no_turn_without_switch':
        d['events'].insert(0, {"t": 0, "type": "console", "command": "Sandbox.Tune fall.turn_side_fall=0"})
    save(path, d)
    print(name, before, '->', len(d['events']), 'events')
path, d = load('fall_hurt_wall_forward')
d['duration_s'] = 30.0
save(path, d)
print('fall_hurt_wall_forward 30 s')
