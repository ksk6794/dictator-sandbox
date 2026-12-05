# Audit 10: writes the scenarios of the map's empty cells (docs/recon/audit10/scenarios) and the list of films of the map
# (films_<label>.json for Tools\film.ps1 -Films). python docs/recon/audit10/make_films.py <label> [tune]
import json, os, sys
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
here = os.path.dirname(os.path.abspath(__file__))
label = sys.argv[1] if len(sys.argv) > 1 else 'before'
tune = sys.argv[2] if len(sys.argv) > 2 else ''
only = sys.argv[3].split(',') if len(sys.argv) > 3 else None

def scenario(name):
    return json.load(open(os.path.join(root, 'Scenarios', name + '.json'), encoding='utf-8-sig'))

base = scenario('hit_chest_10_stands')
laid = scenario('getup_laid_front')
kick = scenario('palm_kick_lying_thigh')
kick_path = [e for e in kick['events'] if e['type'] == 'effector'][0]

def imp(t, body, ns, direction, duration=None):
    e = {'t': t, 'type': 'impulse', 'body': body, 'impulse_ns': ns, 'direction': direction}
    if duration: e['duration_s'] = duration
    return e

def foot(t, bone):
    e = json.loads(json.dumps(kick_path)); e['t'] = t; e['at_bone'] = bone
    return e

def con(t, command):
    return {'t': t, 'type': 'console', 'command': command}

new = {
    # name: (duration, events, body changes)
    'a10_stagger_second_blow': (10, [imp(3.0, 'spine_04', 80, [0, -1, 0]), imp(3.5, 'spine_04', 50, [1, 0, 0])], {}),
    'a10_flinch_then_push': (9, [imp(3.0, 'spine_04', 10, [0, -1, 0]), imp(3.2, 'spine_04', 60, [1, 0, 0], 1.0)], {}),
    'a10_hit_back_80': (9, [imp(3.0, 'spine_04', 80, [0, 1, 0])], {}),
    'a10_hit_chest_120': (12, [imp(3.0, 'spine_04', 120, [0, -1, 0])], {'get_up': True}),
    'a10_hit_forearm_20': (8, [imp(3.0, 'lowerarm_l', 20, [0, -1, 0])], {}),
    'a10_hit_shin_30': (8, [imp(3.0, 'calf_l', 30, [0, -1, 0])], {}),
    'a10_hit_diag_50': (9, [imp(3.0, 'spine_04', 50, [0.707107, -0.707107, 0])], {}),
    'a10_three_blows': (12, [imp(3.0, 'spine_04', 30, [0, -1, 0]), imp(4.0, 'head', 20, [1, 0, 0]), imp(5.2, 'spine_02', 40, [0, -1, 0])], {}),
    'a10_same_blow_twice': (14, [imp(3.0, 'spine_04', 30, [0, -1, 0]), imp(8.0, 'spine_04', 30, [0, -1, 0])], {}),
    'a10_command_standing': (10, [con(3.0, 'Sandbox.Command get_up'), con(5.0, 'Sandbox.Command stop'), con(7.0, 'Sandbox.Command give_hand')], {}),
    'a10_hit_head_back_25': (8, [imp(3.0, 'head', 25, [0, 1, 0])], {}),
    'a10_hit_head_front_25': (8, [imp(3.0, 'head', 25, [0, -1, 0])], {}),
    'a10_push_side_hold': (9, [imp(3.0, 'spine_04', 120, [1, 0, 0], 2.0)], {}),
    'a10_fall_back_second_hit': (12, [imp(3.0, 'spine_04', 200, [0, -1, 0]), imp(3.35, 'spine_04', 40, [1, 0, 0])], {}),
    'a10_fall_back_300': (10, [imp(3.0, 'spine_04', 300, [0, -1, 0])], {}),
    'a10_fall_head_120': (10, [imp(3.0, 'head', 120, [0, -1, 0])], {}),
    'a10_fall_pelvis_side_200': (10, [imp(3.0, 'pelvis', 200, [1, 0, 0])], {}),
    'a10_lying_prone_kick_ribs': (16, [foot(3.0, 'spine_02')], {'laid': 180}),
    'a10_lying_back_kick_head': (16, [foot(3.0, 'head')], {'laid': 0}),
    'a10_getup_kicked_rising': (22, [foot(5.5, 'thigh_l')], {'laid': 0}),
    'a10_getup_hit_light_rise': (20, [imp(6.5, 'spine_04', 30, [1, 0, 0])], {'laid': 0}),
    'a10_getup_twice': (30, [imp(3.0, 'spine_04', 200, [0, -1, 0]), imp(14.0, 'spine_04', 200, [0, -1, 0])], {'get_up': True}),
}
os.makedirs(os.path.join(here, 'scenarios'), exist_ok=True)
for name, (duration, events, change) in new.items():
    s = json.loads(json.dumps(base))
    s['name'] = name; s['duration_s'] = duration; s['events'] = events; s['expect'] = {}
    if 'laid' in change:
        s['body'] = json.loads(json.dumps(laid['body'])); s['body']['laid_deg'] = change['laid']
    if change.get('get_up'): s['body']['get_up'] = True
    json.dump(s, open(os.path.join(here, 'scenarios', name + '.json'), 'w'), indent=2)

BLOW = [-0.1, 0.03, 0.07, 0.12, 0.2, 0.3, 0.4, 0.55, 0.7, 0.9, 1.2, 1.6, 2.2, 3.0, 4.0, 4.9]
FALL = [-0.1, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.2, 1.5, 2.0, 3.0, 4.5]
def at(t0, offsets): return [round(t0 + o, 3) for o in offsets]
def every(a, b, step): 
    out = []; t = a
    while t <= b + 1e-6: out.append(round(t, 3)); t += step
    return out

# (scenario, group, camera, times); a name beginning with a10_ is one of the new files
films = [
    ('measure_stand', 'stand', 'quarter', every(2, 32, 2)),
    ('measure_stand', 'stand', 'front', every(10, 13.75, 0.25), 'stand_dense'),
    ('hit_chest_10_stands', 'stand', 'side', at(3, BLOW)),
    ('hit_head_30_stands', 'stand', 'front', at(3, BLOW)),
    ('a10_hit_head_back_25', 'stand', 'side', at(3, BLOW)),
    ('a10_hit_head_front_25', 'stand', 'side', at(3, BLOW)),
    ('strike_slap_head', 'stand', '', at(3.2, BLOW)),
    ('strike_punch_shoulder', 'stand', '', at(3.2, BLOW)),
    ('strike_punch_head', 'stand', '', at(3.2, BLOW)),
    ('palm_belly_holds', 'stand', 'quarter', at(3, BLOW)),
    ('a10_hit_forearm_20', 'stand', 'quarter', at(3, BLOW)),
    ('a10_hit_shin_30', 'stand', 'side', at(3, BLOW)),
    ('react_two_hits', 'stand', 'side', at(3, BLOW)),
    ('a10_three_blows', 'stand', 'quarter', every(2.9, 8.9, 0.4)),
    ('a10_same_blow_twice', 'stand', 'side', at(3, [0.1, 0.3, 0.5, 0.8, 1.2, 1.8, 2.5, 4.0]) + at(8, [0.1, 0.3, 0.5, 0.8, 1.2, 1.8, 2.5, 4.0])),
    ('a10_command_standing', 'stand', 'quarter', every(2.8, 9.8, 0.5)),
    ('viewer_with_gaze', 'stand', 'quarter', every(0.5, 11.5, 0.75)),
    ('guard_graded_approach', 'stand', 'quarter', every(0.5, 11.5, 0.75)),
    ('effector_hold_chest', 'push', '', every(2.9, 7.4, 0.3)),
    ('push_hold_chest', 'push', 'side', every(2.9, 7.4, 0.3)),
    ('a10_push_side_hold', 'push', 'front', every(2.9, 7.4, 0.3)),
    ('a10_flinch_then_push', 'push', 'front', every(2.9, 7.4, 0.3)),
    ('grab_pull_standing', 'push', '', every(3.0, 9.75, 0.45)),
    ('grab_yank_arm_fast', 'push', 'front', every(3.0, 7.5, 0.3)),
    ('grab_lift_arm', 'push', '', every(3.0, 8.25, 0.35)),
    ('grab_throw_standing', 'push', 'quarter', every(3.0, 7.5, 0.3)),
    ('grab_pull_along_wrist', 'push', '300,300,120;60,0,90;75', every(3.0, 10.5, 0.5)),
    ('legs_chest_30_steps', 'step', 'side', at(3, BLOW)),
    ('legs_back_40_steps', 'step', 'side', at(3, BLOW)),
    ('legs_chest_side_30_steps', 'step', 'front', at(3, BLOW)),
    ('a10_hit_diag_50', 'step', 'quarter', at(3, BLOW)),
    ('push_chest_80_steps', 'step', '', at(3, BLOW)),
    ('a10_hit_back_80', 'step', 'side', at(3, BLOW)),
    ('stagger_rest_off_support', 'step', '', at(3, BLOW)),
    ('a10_stagger_second_blow', 'step', 'quarter', at(3, [-0.1, 0.1, 0.2, 0.35, 0.5, 0.55, 0.65, 0.8, 1.0, 1.25, 1.5, 2.0, 2.5, 3.0, 4.0, 5.5])),
    ('legs_phase_step_hit', 'step', 'quarter', at(3, BLOW)),
    ('strike_punch_torso', 'step', '', at(3.2, BLOW)),
    ('strike_punch_belly_steps', 'step', 'side', at(3.2, BLOW)),
    ('legs_kick_shin_gathers', 'step', 'quarter', at(3.2, BLOW)),
    ('legs_kick_knee_gives', 'step', 'quarter', at(3.2, BLOW)),
    ('strike_kick_calf', 'step', '', at(3.2, BLOW)),
    ('push_thigh_200_stumbles', 'step', 'front', at(3, BLOW)),
    ('hit_chest_200_falls', 'fall', 'fside_back', at(3, FALL)),
    ('hit_chest_200_forward_falls', 'fall', 'fside_fwd', at(3, FALL)),
    ('hit_chest_200_side_falls', 'fall', 'ffront_left', at(3, FALL)),
    ('a10_hit_chest_120', 'fall', 'fside_back', at(3, FALL)),
    ('a10_fall_back_300', 'fall', 'fside_back', at(3, FALL)),
    ('a10_fall_head_120', 'fall', 'fside_back', at(3, FALL)),
    ('a10_fall_pelvis_side_200', 'fall', 'ffront_left', at(3, FALL)),
    ('a10_fall_back_second_hit', 'fall', 'fquarter', at(3, FALL)),
    ('fall_phase_catch_hit', 'fall', 'fquarter', at(3, FALL)),
    ('fall_hurt_wall_side', 'fall', '-20,-238,125;-225,-120,70;75', at(3, FALL)),
    ('effector_shove_knockdown_gets_up', 'fall', 'fside_back', every(3.0, 10.5, 0.5)),
    ('room_movable_fall_gets_up', 'fall', '285,-238,165;31,-83,60;75', at(3, FALL) + every(8, 20, 2)),
    ('breath_lying', 'lying', 'gback', every(4, 13.75, 0.65)),
    ('protect_hit_lying_head', 'lying', 'laid', every(0.9, 8.4, 0.5)),
    ('palm_kick_lying_thigh', 'lying', 'gback', every(5.0, 12.5, 0.5)),
    ('a10_lying_prone_kick_ribs', 'lying', 'laid', every(3.0, 10.5, 0.5)),
    ('a10_lying_back_kick_head', 'lying', 'laid', every(3.0, 10.5, 0.5)),
    ('drag_lying_wrists_struggles', 'lying', 'laid', every(1.0, 8.5, 0.5)),
    ('protect_near_lying', 'lying', 'laid', every(0.9, 15.9, 1.0)),
    ('command_get_up_still', 'lying', 'laid', every(4.5, 12.0, 0.5)),
    ('getup_back', 'getup', 'gback', every(4.5, 15.75, 0.75)),
    ('getup_laid_front', 'getup', 'laid', every(1.0, 12.25, 0.75)),
    ('getup_laid_back', 'getup', 'laid', every(1.0, 12.25, 0.75)),
    ('getup_roll_left_back', 'getup', 'laid', every(1.0, 12.25, 0.75)),
    ('getup_laid_back', 'getup', 'laid', every(6.0, 9.75, 0.25), 'getup_dense'),
    ('getup_phase_crouch_hit', 'getup', 'gback', every(7.5, 22.5, 1.0)),
    ('a10_getup_hit_light_rise', 'getup', 'laid', every(6.0, 13.5, 0.5)),
    ('a10_getup_kicked_rising', 'getup', 'laid', every(5.5, 13.0, 0.5)),
    ('getup_drag_ankles_rise', 'getup', 'laid', every(4.0, 11.5, 0.5)),
    ('getup_pressed', 'getup', 'gback', every(5.0, 20.0, 1.0)),
    ('a10_getup_twice', 'getup', 'gback', every(5.0, 12.5, 1.5) + every(16.0, 23.5, 1.5)),
    ('step_clip_fwd_left_left', 'clip', '', every(3.0, 9.0, 0.4)),
    ('step_clip_back_left', 'clip', '', every(3.0, 6.0, 0.2)),
    ('step_clip_left_hit', 'clip', '', every(3.0, 9.0, 0.4)),
    ('walk_hit_chest', 'clip', '', every(3.0, 9.6, 0.44)),
    ('walk_slow_slap', 'clip', '', every(3.0, 10.5, 0.5)),
    ('run_push_back_stumbles', 'clip', '', every(3.0, 12.0, 0.6)),
    ('run_push_back', 'clip', '', every(3.0, 12.0, 0.6)),
]
out = []
for film in films:
    name, group, camera, times = film[0], film[1], film[2], film[3]
    if only and group not in only and name not in only: continue
    suffix = film[4] if len(film) > 4 else name
    entry = {'tag': 'a10%s_%s_%s' % (label[0], group, suffix.replace('a10_', '')), 'times': ','.join('%g' % t for t in times), 'cols': 4, 'tile_h': 400, 'crop_w': {'clip': 0.85, 'fall': 0.8}.get(group, 0.6), 'duration': round(max(times) + 0.3, 2)}
    if name.startswith('a10_'): entry['file'] = os.path.join(here, 'scenarios', name + '.json'); s = new[name]
    else:
        entry['name'] = name; s = scenario(name)
        if not camera and 'camera' in s:
            c = s['camera']; camera = ','.join('%g' % v for v in c['location_cm']) + ';' + ','.join('%g' % v for v in c['look_at_cm'])
            if 'fov_deg' in c: camera += ';%g' % c['fov_deg']
    views = {'side': '420,0,105;0,0,90;50', 'front': '0,420,105;0,0,90;50', 'quarter': '300,300,120;0,0,90;50',
             'fside_back': '420,0,105;0,-70,60;75', 'fside_fwd': '420,0,105;0,70,60;75', 'ffront_left': '0,420,105;70,0,60;75',
             'fquarter': '300,300,120;0,0,60;80', 'gback': '330,-380,150;0,-110,50;55', 'laid': '300,-250,150;0,90,50;55'}
    camera = views.get(camera or 'quarter', camera)
    if camera.count(';') == 1 and group != 'clip': camera += ';60'
    entry['camera'] = camera
    if tune: entry['tune'] = tune
    out.append(entry)
path = os.path.join(here, 'films_%s.json' % label)
json.dump(out, open(path, 'w'), indent=1)
print(len(out), 'films ->', path)
