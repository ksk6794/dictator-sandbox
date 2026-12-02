"""Decision 245: the relaxed walk (the start joined to the stop, docs/recon/r4/clip_walk.py) led firmly: the carry's springs and caps
(getup.carry_*, which only the lead uses in these runs) raised by console before the lead begins; the clip not scaled again and laid by its
standing foot (balance.clip_lead_scale 0, clip_lead_lay_by_stance 1).
   python -I docs/recon/r4/clip_firm.py      writes Saved/Recon/r4/clipfirm/*.json (run them with Tools/sweep.ps1 -Files)"""
import copy
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'clipfirm')
WALK = '/Game/Characters/UEFN_Mannequin/Animations/Walk/'
START, LEAVE, STOP, JOINED = 'M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'M_Relaxed_Walk_Stop_F_Rfoot', 1.25
ASSIST_OFF = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=0,assist.pelvis.angular_nm_per_rad=0,assist.chest.angular_nm_per_rad=0,'
              'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0')
# (The values of Config/Tuning/body.json on 2 December 2026.)
ASSIST_ON = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=1500,assist.pelvis.angular_nm_per_rad=60,assist.chest.angular_nm_per_rad=60,'
             'assist.feet.horizontal_n_per_m=1500,assist.feet.vertical_n_per_m=1500,assist.feet.angular_nm_per_rad=15')
BASE = 'balance.clip_lead_scale=0,balance.clip_lead_lay_by_stance=1'
# name: (the carry: N/m per kg, N*m/rad per kg, the largest force in weights, upward, N*m per kg, damping s; the assist held to the feet the clip has down)
OWN = 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'
SETS = {
    'f_today': ((400, 4, 2, 2, 4, 0.1), 0, ''),
    'f_k1000': ((1000, 10, 4, 2, 10, 0.1), 0, ''),
    'f_k2000': ((2000, 20, 6, 2, 20, 0.1), 0, ''),
    # The feet the clip has down kept where the body's are, and the start eased in (balance.clip_lead_feet_own, clip_lead_start_blend_s).
    'g_k1000': ((1000, 10, 4, 2, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'g_k1000_b0': ((1000, 10, 4, 2, 10, 0.1), 0, 'balance.clip_lead_feet_own=1'),
    'g_k1000_own0': ((1000, 10, 4, 2, 10, 0.1), 0, 'balance.clip_lead_start_blend_s=0.4'),
    'g_k1000_h': ((1000, 10, 4, 2, 10, 0.1), 1, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'g_k2000': ((2000, 20, 6, 2, 20, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'g_k600': ((600, 6, 3, 2, 6, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    # Firm along the floor, little upward: the legs to bear the weight (the carry's upward cap, getup.carry_max_up_weights, and its
    # vertical springs' share, balance.clip_lead_vertical).
    'h_u05': ((1000, 10, 4, 0.5, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'h_u025': ((1000, 10, 4, 0.25, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'h_u01': ((1000, 10, 4, 0.1, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'h_u05_v03': ((1000, 10, 4, 0.5, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4,balance.clip_lead_vertical=0.3'),
    'h_u025_k2000': ((2000, 20, 6, 0.25, 20, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    'h_u025_h': ((1000, 10, 4, 0.25, 10, 0.1), 1, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4'),
    # And the clip waiting for the foot it lifts to unload (balance.clip_lead_unload_share).
    'i_u15': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15' % OWN),
    'i_u25': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.25' % OWN),
    'i_u15_s40': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15,balance.clip_lead_shift_cm_per_s=40,balance.clip_lead_shift_max_cm=10' % OWN),
    'i_u15_b0': ((1000, 10, 4, 0.5, 10, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_unload_share=0.15'),
    'i_u15_up025': ((1000, 10, 4, 0.25, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15' % OWN),
    # With the assist holding the feet the clip has down (balance.clip_lead_feet_held).
    'j_u15_h': ((1000, 10, 4, 0.5, 10, 0.1), 1, '%s,balance.clip_lead_unload_share=0.15' % OWN),
    'j_u15_h_up025': ((1000, 10, 4, 0.25, 10, 0.1), 1, '%s,balance.clip_lead_unload_share=0.15' % OWN),
    # Waiting for the foot to unload only before the first step (balance.clip_lead_unload_first).
    'k_u15': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    'k_u25': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.25,balance.clip_lead_unload_first=1' % OWN),
    'k_u15_s40': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,balance.clip_lead_shift_cm_per_s=40,balance.clip_lead_shift_max_cm=10' % OWN),
    'k_u15_up035': ((1000, 10, 4, 0.35, 10, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    'k_u15_k1500': ((1500, 15, 5, 0.5, 15, 0.1), 0, '%s,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    # A foot that touches while the clip's slows is held too (balance.clip_lead_touch_mps).
    'l_t05': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_touch_mps=0.5' % OWN),
    'l_t10': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_touch_mps=1.0' % OWN),
    'l_t05_u15': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_touch_mps=0.5,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    'l_t10_u15': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,balance.clip_lead_touch_mps=1.0,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    'l_t10_u15_k1500': ((1500, 15, 5, 0.5, 15, 0.1), 0, '%s,balance.clip_lead_touch_mps=1.0,balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1' % OWN),
    # Decision 246: the legs' muscles under the walk's load (muscles.legs.*): stiffer, a higher cap, following the clip's own velocity.
    'm_k1600': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,muscles.legs.stiffness_nm_per_rad=1600,muscles.legs.max_torque_nm=500' % OWN),
    'm_k3200': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,muscles.legs.stiffness_nm_per_rad=3200,muscles.legs.max_torque_nm=800' % OWN),
    'm_v1': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,muscles.legs.pose_velocity_share=1' % OWN),
    'm_k1600_v1': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,muscles.legs.stiffness_nm_per_rad=1600,muscles.legs.max_torque_nm=500,muscles.legs.pose_velocity_share=1' % OWN),
    'm_k3200_v1': ((1000, 10, 4, 0.5, 10, 0.1), 0, '%s,muscles.legs.stiffness_nm_per_rad=3200,muscles.legs.max_torque_nm=800,muscles.legs.pose_velocity_share=1' % OWN),
    'm_k3200_v1_u1': ((1000, 10, 4, 1.0, 10, 0.1), 0, '%s,muscles.legs.stiffness_nm_per_rad=3200,muscles.legs.max_torque_nm=800,muscles.legs.pose_velocity_share=1' % OWN),
    # Decision 246: led to the clip within a centimetre, so that what is seen is the recording (the start eased in, the feet the clip has down kept).
    'n_k4000': ((4000, 40, 8, 2, 40, 0.1), 0, OWN),
    'n_k8000': ((8000, 80, 12, 2, 80, 0.1), 0, OWN),
    'n_k8000_v1': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',muscles.legs.pose_velocity_share=1'),
    'n_k8000_d05': ((8000, 80, 12, 2, 80, 0.05), 0, OWN),
    'n_k8000_b08': ((8000, 80, 12, 2, 80, 0.1), 0, 'balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.8'),
    'n_k8000_noown': ((8000, 80, 12, 2, 80, 0.1), 0, 'balance.clip_lead_start_blend_s=0.4'),
    # And the weight shifted onto the standing foot before the first step (balance.clip_lead_unload_*).
    'o_u15': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1'),
    'o_u15_s12': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,balance.clip_lead_shift_max_cm=12,balance.clip_lead_shift_cm_per_s=30'),
    'o_u05': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',balance.clip_lead_unload_share=0.05,balance.clip_lead_unload_first=1,balance.clip_lead_shift_max_cm=12,balance.clip_lead_shift_cm_per_s=30'),
    'o_u15_v1': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,muscles.legs.pose_velocity_share=1'),
    'o_u15_all': ((8000, 80, 12, 2, 80, 0.1), 0, OWN + ',balance.clip_lead_unload_share=0.15'),
}
# Decision 247: the walk led to the clip (o_u15_v1) with the trunk more upright (balance.clip_lead_trunk_upright) and slower (the clip's
# rate): name: (upright, rate).
EXACT = OWN + ',balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,muscles.legs.pose_velocity_share=1'
for name, (upright, rate) in {'p_u0': (0, 1.0), 'p_u05': (0.5, 1.0), 'p_u08': (0.8, 1.0), 'p_u05_r07': (0.5, 0.7), 'p_u08_r07': (0.8, 0.7),
                              'p_u08_r06': (0.8, 0.6)}.items():
    SETS[name] = ((8000, 80, 12, 2, 80, 0.1), 0, EXACT + ',balance.clip_lead_trunk_upright=%g' % upright, rate)


def carry(values):
    k, a, w, u, nm, d = values
    return ('getup.carry_n_per_m_per_kg=%g,getup.carry_nm_per_rad_per_kg=%g,getup.carry_max_weights=%g,getup.carry_max_up_weights=%g,'
            'getup.carry_max_nm_per_kg=%g,getup.carry_damping_s=%g' % (k, a, w, u, nm, d))


def main():
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
    for name, entry in SETS.items():
        values, held, extra = entry[:3]
        rate = entry[3] if len(entry) > 3 else 1.0
        end = round(3.0 + (LEAVE + (3.67 - JOINED)) / rate, 3)
        events = [
            {'t': 2.9, 'type': 'console', 'command': 'Sandbox.Tune ' + BASE + ',balance.clip_lead_feet_held=%d,' % held + carry(values) + (',' + extra if extra else '')},
            {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + START, 'time_s': 0.0, 'rate': rate, 'lead': 1,
             'then': {'clip': WALK + STOP, 'leave_s': LEAVE, 'from_s': JOINED}, 'release_at_end': True}]
        if not held:
            events += [{'t': 3.0, 'type': 'console', 'command': ASSIST_OFF}, {'t': end, 'type': 'console', 'command': ASSIST_ON}]
        d = copy.deepcopy(base)
        d['name'] = name
        d['duration_s'] = end + 3.0
        d['checkpoint_interval_s'] = 1.0 / 90.0
        d['events'] = sorted(events, key=lambda e: e['t'])
        d['expect'] = {}
        json.dump(d, open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8'), indent=1)
    print('written to', OUT)


main()
