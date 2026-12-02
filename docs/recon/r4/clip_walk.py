"""Decision 244's trial: the led walk of decision 243 (a walk's start joined to its stop) with the clip's places not scaled, the carry's
vertical springs at a share, the clip's frame anchored to the foot the clip sets down, the assist holding only the feet the clip has down,
and the clip laid by its standing foot (balance.clip_lead_*), each set by a console event before the lead begins; on the sample's neutral
walk (decision 243's: its start stands with the feet 60 cm apart on a diagonal) and its relaxed walk (the feet nearly side by side, a
slower walk); and each relaxed clip whole, to read its feet (docs/recon/r4/clip_feet.py, clip_join.py on the run's log).
   python -I docs/recon/r4/clip_walk.py      writes Saved/Recon/r4/clipwalk/*.json (run them with Tools/sweep.ps1 -Files)"""
import copy
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'clipwalk')
WALK = '/Game/Characters/UEFN_Mannequin/Animations/Walk/'
ASSIST_OFF = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=0,assist.pelvis.angular_nm_per_rad=0,assist.chest.angular_nm_per_rad=0,'
              'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0')
# (The values of Config/Tuning/body.json on 2 December 2026.)
ASSIST_ON = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=1500,assist.pelvis.angular_nm_per_rad=60,assist.chest.angular_nm_per_rad=60,'
             'assist.feet.horizontal_n_per_m=1500,assist.feet.vertical_n_per_m=1500,assist.feet.angular_nm_per_rad=15')
# The walks: the start, the time it is left at, the stop, the time it is joined at (the left foot down, the right passing it), its length.
WALKS = {
    'neutral': ('M_Neutral_Walk_Start_F_Lfoot', 0.58, 'M_Neutral_Walk_Stop_F_Rfoot', 1.22, 3.27),
    'relaxed': ('M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'M_Relaxed_Walk_Stop_F_Rfoot', 1.25, 3.67),
}
# name: (walk, clip_lead_scale, clip_lead_vertical, clip_lead_anchor_s, rate, clip_lead_feet_held, clip_lead_lay_by_stance); with the
# feet held the assist is the code's, without them the scenario lets every spring of it go by console.
SETS = {
    'w_today': ('neutral', 1, 1, 0, 1.0, 0, 0),
    'l_s0_v03_a15': ('neutral', 0, 0.3, 0.15, 1.0, 1, 1),
    'r_today': ('relaxed', 1, 1, 0, 1.0, 0, 0),
    'r_s0': ('relaxed', 0, 1, 0, 1.0, 0, 0),
    'r_l_v1': ('relaxed', 0, 1, 0, 1.0, 1, 1),
    'r_l_v03': ('relaxed', 0, 0.3, 0, 1.0, 1, 1),
    'r_l_v1_a15': ('relaxed', 0, 1, 0.15, 1.0, 1, 1),
    'r_l_v03_a15': ('relaxed', 0, 0.3, 0.15, 1.0, 1, 1),
    'r_l_v1_r08': ('relaxed', 0, 1, 0, 0.8, 1, 1),
    'r_m_v1': ('relaxed', 0, 1, 0, 1.0, 0, 1),
}
# The carry's own values for some sets on top (getup.carry_*: only the lead carries in these runs).
EXTRA = {
    'r_l_v1_w6': ('r_l_v1', 'getup.carry_max_weights=6,getup.carry_max_up_weights=2'),
    'r_l_v1_w6_k1000': ('r_l_v1', 'getup.carry_max_weights=6,getup.carry_max_up_weights=2,getup.carry_n_per_m_per_kg=1000'),
    'r_l_v1_w6_u6_k1000': ('r_l_v1', 'getup.carry_max_weights=6,getup.carry_max_up_weights=6,getup.carry_n_per_m_per_kg=1000'),
    'r_l_v1_a15_w6_k1000': ('r_l_v1_a15', 'getup.carry_max_weights=6,getup.carry_max_up_weights=2,getup.carry_n_per_m_per_kg=1000'),
    # The clip waits for the foot it lifts to unload (balance.clip_lead_unload_share).
    'r_l_v1_u15': ('r_l_v1', 'balance.clip_lead_unload_share=0.15'),
    'r_l_v1_u30': ('r_l_v1', 'balance.clip_lead_unload_share=0.3'),
    'r_l_v03_u15': ('r_l_v03', 'balance.clip_lead_unload_share=0.15'),
    'r_l_v1_a15_u15': ('r_l_v1_a15', 'balance.clip_lead_unload_share=0.15'),
    'r_l_v1_u15_s40': ('r_l_v1', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_shift_cm_per_s=40,balance.clip_lead_shift_max_cm=12'),
    'l_v1_u15': ('l_s0_v03_a15', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_vertical=1,balance.clip_lead_anchor_s=0'),
    # The legs place the feet where the clip has them (balance.clip_lead_foot_ik).
    'k_a15_u15': ('r_l_v1_a15', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1'),
    'k_a15': ('r_l_v1_a15', 'balance.clip_lead_foot_ik=1'),
    'k_u15': ('r_l_v1', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1'),
    'k_v03_a15_u15': ('r_l_v03_a15', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1'),
    'k_a15_u15_l8': ('r_l_v1_a15', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1,balance.clip_lead_swing_lift_cm=8'),
    'k_a15_u15_r08': ('r_l_v1_r08', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1,balance.clip_lead_anchor_s=0.15'),
    'kn_a15_u15': ('l_s0_v03_a15', 'balance.clip_lead_unload_share=0.15,balance.clip_lead_foot_ik=1,balance.clip_lead_vertical=1'),
}


def write(base, name, events, duration):
    d = copy.deepcopy(base)
    d['name'] = name
    d['duration_s'] = duration
    d['checkpoint_interval_s'] = 1.0 / 90.0
    d['events'] = sorted(events, key=lambda e: e['t'])
    d['expect'] = {}
    json.dump(d, open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8'), indent=1)


def lead_tune(scale, vertical, anchor, held=0, lay=0):
    return ('Sandbox.Tune balance.clip_lead_scale=%g,balance.clip_lead_vertical=%g,balance.clip_lead_anchor_s=%g,balance.clip_lead_feet_held=%g,'
            'balance.clip_lead_lay_by_stance=%g' % (scale, vertical, anchor, held, lay))


def main():
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
    runs = [(name, values, '') for name, values in SETS.items()] + [(name, SETS[of], extra) for name, (of, extra) in EXTRA.items()]
    for name, (walk, scale, vertical, anchor, rate, held, lay), extra in runs:
        start, leave, stop, joined, length = WALKS[walk]
        join = round(3.0 + leave / rate, 3)
        end = round(join + (length - joined) / rate, 3)
        tune = {'t': 2.9, 'type': 'console', 'command': lead_tune(scale, vertical, anchor, held, lay) + (',' + extra if extra else '')}
        if held:
            # With the assist the code's, the stop is chained to the start where the start is left, and the stop let go at its end: a clip
            # that waits for a foot moves both (ChainClipPose).
            write(base, name, [tune, {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + start, 'time_s': 0.0, 'rate': rate, 'lead': 1,
                                      'then': {'clip': WALK + stop, 'leave_s': leave, 'from_s': joined}, 'release_at_end': True}], end + 4.0)
            continue
        events = [
            tune,
            {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + start, 'time_s': 0.0, 'rate': rate, 'lead': 1},
            {'t': join, 'type': 'clip_pose', 'clip': WALK + stop, 'time_s': joined, 'rate': rate, 'lead': 1},
            {'t': end, 'type': 'clip_pose', 'release': True}]
        if not held:
            events += [{'t': 3.0, 'type': 'console', 'command': ASSIST_OFF}, {'t': end, 'type': 'console', 'command': ASSIST_ON}]
        write(base, name, events, end + 3.0)
    for clip in ('M_Relaxed_Walk_Start_F_Lfoot', 'M_Relaxed_Walk_Stop_F_Rfoot', 'M_Relaxed_Walk_Stop_F_Lfoot'):
        write(base, 'read_' + clip, [
            {'t': 2.9, 'type': 'console', 'command': lead_tune(0, 0.3, 0.15, 1, 1)},
            {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + clip, 'time_s': 0.0, 'rate': 1, 'lead': 1},
            {'t': 4.5, 'type': 'clip_pose', 'release': True}], 6.0)
    print('written to', OUT)


main()
