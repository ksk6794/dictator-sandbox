# The seventh window, L6: the scenarios of the suite timed to today's get-up, put right for the gathering over 1.2 s (decision 145's
# second trial: getup.start_order 1, getup.ease_s and getup.start_order_s 1.2), whose get-up reaches each phase 0.6 s later.
#   python -I docs\recon\w7\l6_on_scenarios.py [<out folder>]     (default: Scenarios\, in place; a folder: copies there, to try)
import json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(REPO, 'Scenarios')
os.makedirs(OUT, exist_ok=True)
LATER_S = 0.6
# The scenario, and the time from which its events are moved later (the get-up's start; events before it are the fall's).
SHIFT = {
    'command_give_hand_risen_refused': (4.0, LATER_S),   # the command at 5.063, as the body has risen
    'getup_pull_arm_in_sit': (3.0, LATER_S),             # the hand takes the forearm as the body sits
    'grab_throw_rising': (3.0, LATER_S),                 # the hands take the rising body
    'struggle_phase_hold': (2.0, LATER_S),               # the second hand takes the foot while the body rises
    'protect_hit_rising_legs': (4.0, LATER_S),           # the blow on the legs while rising
    'grab_getup_held': (4.0, LATER_S),                   # the hand takes hold as the get-up begins
}
PATHS = {'struggle_phase_hold': 4.5}                    # the hand on the wrist drags and lets go from 4.8 s: then the second
LONGER = {'palm_cover_trunk_lying': 22.0}                # a step after the get-up, as the other get-ups of 22 s
# Bounds set for today's start: a hand's travel in the first 0.3 s now as small as the gathering makes it.
BOUNDS = {
    'getup_first_second_measured': ('control.get_up.first_seconds.0.hand_travel_03_cm', {"min": 1}),
    'getup_start_part_by_part': ('control.get_up.first_seconds.0.hand_travel_03_cm', {"min": 1, "max": 20}),
}


def load(name):
    with open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8-sig') as f:
        return json.load(f)


def save(name, data):
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write('\n')


for name, (from_s, later_s) in SHIFT.items():
    d = load(name)
    moved = 0
    for e in d['events']:
        if e['t'] >= from_s:
            e['t'] = round(e['t'] + later_s, 4)
            moved += 1
        elif e['type'] == 'effector' and name in PATHS:
            # A hand that took hold before the get-up began lets go later by as much (its path's times are its own).
            for point in e['path']:
                if e['t'] + point['t'] >= PATHS[name]:
                    point['t'] = round(point['t'] + later_s, 4)
            moved += 1
    save(name, d)
    print(name, moved, 'events', later_s, 's later')
for name, seconds in LONGER.items():
    d = load(name)
    d['duration_s'] = seconds
    save(name, d)
    print(name, seconds, 's')
for name, (measure, bound) in BOUNDS.items():
    d = load(name)
    d['expect']['measures'][measure] = bound
    save(name, d)
    print(name, measure, bound)
