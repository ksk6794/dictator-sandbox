"""Kept as the record of decisions 248 and 266: the comments it writes name balance.clip_lead_yield, deleted by decision 592.
R4 after decision 248 (decision 245's next step): a hit or a push during a led walk or run gives the body to physics at once.
Writes the three scenarios of the step, each a speed of docs/recon/r4/clip_speeds.py (the lead the owner took, decision 248) with a blow:
   walk_hit_chest   the walk, a blow of 60 N*s into the chest from the front, 1.0 s into the walk (its two steps go from about 3.3 to 4.6 s)
   run_push_back    the run, a shove of 60 N*s over 0.1 s into the back, 2.0 s into the run (at its full 3.5 m/s)
   walk_slow_slap   the slow walk, a light slap of the open left hand across the face, 1.3 s into the walk
   python -I docs/recon/r4/clip_hits.py [--out <dir>] [--console-assist]
--out: where the files go (default Scenarios/); --console-assist: the assist let go by console events as clip_speeds.py does (today's way,
before balance.clip_lead_assist_off). The lead's values are set by the scenario (nothing of the lead is on in the files); the switch of
this step, balance.clip_lead_yield, is not: it is the files' (1 since decision 266, with clip_lead_assist_off; the film's left half was 0)."""
import argparse
import copy
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
ANIMS = '/Game/Characters/UEFN_Mannequin/Animations/'
CARRY = ('getup.carry_n_per_m_per_kg=8000,getup.carry_nm_per_rad_per_kg=80,getup.carry_max_weights=12,getup.carry_max_up_weights=2,'
         'getup.carry_max_nm_per_kg=80,getup.carry_damping_s=0.1')
LEAD = ('balance.clip_lead_scale=0,balance.clip_lead_lay_by_stance=1,balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4,'
        'balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,muscles.legs.pose_velocity_share=1')
ASSIST_OFF = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=0,assist.pelvis.angular_nm_per_rad=0,assist.chest.angular_nm_per_rad=0,'
              'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0')
ASSIST_ON = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=1500,assist.pelvis.angular_nm_per_rad=60,assist.chest.angular_nm_per_rad=60,'
             'assist.feet.horizontal_n_per_m=1500,assist.feet.vertical_n_per_m=1500,assist.feet.angular_nm_per_rad=15')
# As clip_speeds.py: (the start, left at, the stop, joined at, its length, rate, trunk upright).
SPEEDS = {
    'slow': ('Walk/M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'Walk/M_Relaxed_Walk_Stop_F_Rfoot', 1.25, 3.67, 0.7, 0.8),
    'walk': ('Walk/M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'Walk/M_Relaxed_Walk_Stop_F_Rfoot', 1.25, 3.67, 1.0, 0.6),
    'run': ('Run/M_Relaxed_Run_Start_F_Lfoot', 2.05, 'Run/M_Relaxed_Run_Stop_F_Rfoot', 0.10, 3.80, 1.0, 0.3),
}
LEAD_AT = 3.0


def scenario(name, speed, blow, console_assist, comment, expect):
    start, leave, stop, joined, length, rate, upright = SPEEDS[speed]
    end = round(LEAD_AT + (leave + length - joined) / rate, 3)
    d = copy.deepcopy(BASE)
    d['name'] = name
    d['comment'] = comment
    d.pop('tier', None)
    if speed == 'run':
        d['body']['location_cm'] = [0, -450, 0]
    d['duration_s'] = round(end + 3.5, 3)
    lead_set = CARRY + ',' + LEAD + ',balance.clip_lead_trunk_upright=%g' % upright
    if not console_assist:
        lead_set += ',balance.clip_lead_assist_off=1'
    events = [
        {'t': round(LEAD_AT - 0.1, 3), 'type': 'console', 'command': 'Sandbox.Tune ' + lead_set},
        {'t': LEAD_AT, 'type': 'clip_pose', 'clip': ANIMS + start, 'time_s': 0.0, 'rate': rate, 'lead': 1,
         'then': {'clip': ANIMS + stop, 'leave_s': leave, 'from_s': joined}, 'release_at_end': True}]
    if console_assist:
        events.append({'t': LEAD_AT, 'type': 'console', 'command': ASSIST_OFF})
        events.append({'t': round(end + 0.6, 3), 'type': 'console', 'command': ASSIST_ON})
    events += blow
    d['events'] = sorted(events, key=lambda e: e['t'])
    d['expect'] = expect
    return d


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', default=os.path.join(REPO, 'Scenarios'))
    parser.add_argument('--console-assist', action='store_true')
    parser.add_argument('--expect', default='', help='a JSON file of {name: expect} to write into each scenario')
    parser.add_argument('--dense', action='store_true', help='a trace checkpoint every frame (for measuring)')
    args = parser.parse_args()
    expects = json.load(open(args.expect, encoding='utf-8-sig')) if args.expect else {}
    os.makedirs(args.out, exist_ok=True)
    made = [
        scenario('walk_hit_chest', 'walk',
                 [{'t': 4.0, 'type': 'impulse', 'body': 'spine_04', 'impulse_ns': 60, 'direction': [0, -1, 0]}], args.console_assist,
                 'R4 (decision 245): a blow of 60 N*s into the chest from the front 1.0 s into a walk led by the sample\'s clips as decision 248 '
                 'took it (the lead\'s values set here; nothing of it is on in the files). balance.clip_lead_yield (on since decision 266) gives the '
                 'body to physics at the blow: it flinches, steps back and stands; at 0 the lead only weakened by the blow\'s impulse '
                 '(decision 20) and came back, and the body walked on. docs/recon/r4/clip_hits.py.',
                 expects.get('walk_hit_chest', {})),
        scenario('run_push_back', 'run',
                 [{'t': 5.0, 'type': 'impulse', 'body': 'spine_04', 'impulse_ns': 60, 'duration_s': 0.1, 'direction': [0, 1, 0]}],
                 args.console_assist,
                 'R4 (decision 245): a shove of 60 N*s over 0.1 s into the back 2.0 s into a run led by the sample\'s clips (decision 248). '
                 'balance.clip_lead_yield (on since decision 266) gives the body to physics at the shove: thrown forward, it falls onto its hands. docs/recon/r4/clip_hits.py.',
                 expects.get('run_push_back', {})),
        scenario('walk_slow_slap', 'slow', SLAP, args.console_assist,
                 'R4 (decision 245): a light slap of the open left hand across the face 1.3 s into a slow walk led by the sample\'s clips '
                 '(decision 248): the body is to walk on, not to go down. docs/recon/r4/clip_hits.py.',
                 expects.get('walk_slow_slap', {})),
    ]
    for d in made:
        if args.dense:
            d['checkpoint_interval_s'] = 1.0 / 90.0
        with open(os.path.join(args.out, d['name'] + '.json'), 'w', encoding='utf-8', newline='\n') as f:
            json.dump(d, f, indent=2)
            f.write('\n')
    print('written to', args.out)


BASE = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
# The slap: the open left hand from the body's left (+x; the body faces +y) across the face at 4 m/s, reaching the head's centre at SLAP_AT, where the
# slow walk has it then (read from the run of 3 December at today's values, trace checkpoints of 4.0 and 4.5 s, the head bone 6 cm lower: aimed
# there, the hand met the left collarbone; the walk goes +y at 0.9 m/s).
SLAP_AT = 4.3
SLAP_HEAD = [17.2, 81.3, 151.0]
SLAP_FROM_CM = 60.0
SLAP_MPS = 4.0
_reach = SLAP_FROM_CM / (SLAP_MPS * 100.0)
SLAP = [{'t': round(SLAP_AT - _reach, 3), 'type': 'effector', 'effector': 'hand_left',
         'path': [{'t': 0.0, 'location_cm': [SLAP_HEAD[0] + SLAP_FROM_CM, SLAP_HEAD[1], SLAP_HEAD[2]], 'rotation_deg': [0, -90, 0], 'grip': 0},
                  {'t': round(_reach, 3), 'location_cm': [SLAP_HEAD[0], SLAP_HEAD[1], SLAP_HEAD[2]]},
                  {'t': round(_reach + 0.5, 3), 'location_cm': [SLAP_HEAD[0] + SLAP_FROM_CM, SLAP_HEAD[1], SLAP_HEAD[2]]}]}]

if __name__ == '__main__':
    main()
