"""R4, the legs that follow a pull (balance.pull_walk): writes the suite's scenarios of it, Scenarios/pull_walk_*.json, from
grab_pull_along_wrist (the hand takes the left wrist at 4.0 s). The walk is on in the files since decision 432.
   python -I docs/recon/r4/pull_walk_scenarios.py"""
import copy
import json
import math
import os

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
GRIP = [30.97, 4.13, 77.27]
COMMON = {'fell': False, 'end_state': 'standing', 'effector_grabs': 1, 'max_grab_stretch_cm': 3, 'max_joint_stretch_cm': 3, 'max_grab_force_n': 600}


def pull(name, comment, legs, expect, measures, hold_s=0.0, mirror=False, extra=(), after_s=5.5):
    """legs: (degrees to the left of the body's facing, m/s, cm), one after another; then the hand holds on for hold_s and lets go."""
    src = json.load(open(os.path.join(REPO, 'Scenarios', 'grab_pull_along_wrist.json'), encoding='utf-8-sig'))
    d = copy.deepcopy(src)
    d.pop('known_failure', None)
    d.pop('known_failure_checks', None)
    d['name'] = name
    d['comment'] = comment
    side = -1.0 if mirror else 1.0
    path = [{'t': 0, 'location_cm': [GRIP[0] + 46.5, GRIP[1], GRIP[2]], 'grip': 0}, {'t': 0.5, 'location_cm': GRIP, 'grip': 0},
            {'t': 0.9, 'location_cm': GRIP, 'grip': 0}, {'t': 1.0, 'location_cm': GRIP, 'grip': 1}]
    at, t = list(GRIP), 1.0
    for angle, speed, dist in legs:
        a = math.radians(angle)
        at = [at[0] + dist * math.sin(a), at[1] + dist * math.cos(a), at[2]]
        t += dist / (speed * 100.0)
        path.append({'t': round(t, 3), 'location_cm': [round(v, 2) for v in at], 'grip': 1})
    if hold_s > 0:
        t += hold_s
        path.append({'t': round(t, 3), 'location_cm': [round(v, 2) for v in at], 'grip': 1})
    path.append({'t': round(t + 0.1, 3), 'location_cm': [round(v, 2) for v in at], 'grip': 0})
    for p in path:
        p['location_cm'] = [round(side * p['location_cm'][0], 2), p['location_cm'][1], p['location_cm'][2]]
    events = [e for e in d['events'] if e['type'] != 'effector']
    hand = copy.deepcopy([e for e in d['events'] if e['type'] == 'effector'][0])
    hand['path'] = path
    events.append(hand)
    events += list(extra)
    events.sort(key=lambda e: e['t'])
    d['events'] = events
    d['duration_s'] = round(3 + t + after_s, 1)
    d['expect'] = dict(COMMON, **expect)
    d['expect']['measures'] = measures
    ordered = {k: d[k] for k in ('name', 'comment') if k in d}
    ordered.update({k: v for k, v in d.items() if k not in ordered})
    with open(os.path.join(REPO, 'Scenarios', name + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(ordered, f, indent=2)
        f.write('\n')


WALKS = lambda least, most: {'min': least, 'max': most}
pull('pull_walk_left', "R4, the legs that follow a pull (balance.pull_walk): the left wrist pulled 2 m to the body's left at 1 m/s and let go. The body walks beside the hand through the recorded walk to the left and stands by its recorded stop.",
     [(90, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 230.0, 'max': 320.0}})
pull('pull_walk_right', "As pull_walk_left, the right wrist pulled to the body's right: the walk to the left read as its mirror image.",
     [(90, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 230.0, 'max': 330.0}}, mirror=True)
pull('pull_walk_forward', "As pull_walk_left, the left wrist pulled forward.",
     [(0, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 180.0, 'max': 300.0}})
pull('pull_walk_back', "As pull_walk_left, the left wrist pulled back.",
     [(180, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 180.0, 'max': 300.0}})
pull('pull_walk_long', "As pull_walk_left over 4 m: the walk goes on as long as the hand does.",
     [(90, 1.0, 400)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 430.0, 'max': 540.0}})
pull('pull_walk_hold', "As pull_walk_left, but the hand stops after 2 m and holds on for 2.5 s: the lead ends at once and the body stops on its own legs beside the hand.",
     [(90, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'min': 1, 'max': 1}, 'metrics.max_pelvis_drift_cm': {'min': 170.0, 'max': 260.0}}, hold_s=2.5)
pull('pull_walk_tug', "A tug of 30 cm in 0.3 s by the left wrist, then the hand holds on for 2 s: the walk the tug begins ends in its first step, and the body stands by the hand.",
     [(90, 1.0, 30)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'min': 1, 'max': 1}, 'metrics.max_pelvis_drift_cm': {'max': 70.0}}, hold_s=2.0)
pull('pull_walk_turn', "The left wrist pulled 1.2 m to the left, then 2 m forward: the walk to the left is left for a new walk the way the hand has turned.",
     [(90, 1.0, 120), (0, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(2, 2), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 250.0}})
pull('pull_walk_hit', "As pull_walk_left over 2.5 m, with a blow of 60 N*s into the chest from the front at 5.2 s, in the walk: the lead yields to the hit as any lead's (balance.clip_lead_finish) and the walk goes on.",
     [(90, 1.0, 250)], {'effector_grab_slips': 0, 'hit_events': 1},
     {'control.pull_walks': WALKS(1, 2)}, extra=[{'t': 5.2, 'type': 'impulse', 'body': 'spine_04', 'impulse_ns': 60, 'direction': [0, -1, 0]}], after_s=7.0)
pull('pull_walk_slow', "The left wrist pulled 1.5 m to the left at 0.5 m/s: the recorded walk at its slowest pace (balance.pull_walk_rate_min) keeps beside the hand, and its stop is walked at that pace too.",
     [(90, 0.5, 150)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 130.0, 'max': 300.0}}, after_s=7.5)
print('written')
# Decision 434: the walk turned to the hand (balance.pull_walk_turn, at 0 in the files until the owner's yes), switched on by each
# scenario's own console event at 0 s.
TURN = [{'t': 0, 'type': 'console', 'command': 'Sandbox.Tune balance.pull_walk_turn=1'}]
pull('pull_walk_turn_left', "Decision 434 (balance.pull_walk_turn, switched on here): as pull_walk_left, the body turns to the hand as it starts and walks after it facing forward, through the recorded walk forward begun turned and turned the rest of the way over its first steps, and stands by its recorded stop.",
     [(90, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.pull_walk_turns': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 200.0, 'max': 330.0}}, extra=TURN)
pull('pull_walk_turn_right', "As pull_walk_turn_left, the right wrist pulled to the body's right: the turned walk to the right, the forward walk read as its mirror image.",
     [(90, 1.0, 200)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.pull_walk_turns': WALKS(1, 1), 'control.clip_lead_drops': {'max': 0}, 'metrics.max_pelvis_drift_cm': {'min': 200.0, 'max': 330.0}}, mirror=True, extra=TURN)
pull('pull_walk_turn_hold', "Decision 434: the right wrist pulled 3 m to the body's right at 0.8 m/s, then held still for 1.5 s: the turned walk that walks on toward the stopped hand brakes by its recorded stop (balance.pull_walk_turn_stop) and stands; dropped there, the body fell in 3 of 75 such pulls.",
     [(90, 0.8, 300)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.pull_walk_turns': WALKS(1, 1), 'control.pull_walk_held_stops': WALKS(1, 1), 'metrics.max_pelvis_drift_cm': {'min': 250.0, 'max': 400.0}}, hold_s=1.5, mirror=True, extra=TURN)
pull('pull_walk_turn_tug', "Decision 434: the left wrist tugged 30 cm to the body's left and held for 2 s: the turned walk is in its first step as the hand stops, sets the foot it has in the air down, led, and its lead is dropped; the body stands near where it was.",
     [(90, 0.6, 30)], {'effector_grab_slips': 0},
     {'control.pull_walks': WALKS(1, 1), 'control.pull_walk_turns': WALKS(1, 1), 'control.pull_walk_held_stops': WALKS(1, 1), 'metrics.max_pelvis_drift_cm': {'max': 110.0}}, hold_s=2.0, extra=TURN)
print('turned written')
