"""Decision 247: a slow walk, a walk, a fast walk and a run, each a start joined to a stop of the sample's clips and led to the clip within
about a centimetre (decision 246's way, set o_u15_v1 of docs/recon/r4/clip_firm.py), the trunk made more upright
(balance.clip_lead_trunk_upright).
   python -I docs/recon/r4/clip_speeds.py      writes Saved/Recon/r4/speeds/*.json (Tools/sweep.ps1 -Files)"""
import copy
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'speeds')
ANIMS = '/Game/Characters/UEFN_Mannequin/Animations/'
CARRY = ('getup.carry_n_per_m_per_kg=8000,getup.carry_nm_per_rad_per_kg=80,getup.carry_max_weights=12,getup.carry_max_up_weights=2,'
         'getup.carry_max_nm_per_kg=80,getup.carry_damping_s=0.1')
LEAD = ('balance.clip_lead_scale=0,balance.clip_lead_lay_by_stance=1,balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4,'
        'balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,muscles.legs.pose_velocity_share=1')
ASSIST_OFF = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=0,assist.pelvis.angular_nm_per_rad=0,assist.chest.angular_nm_per_rad=0,'
              'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0')
# (The values of Config/Tuning/body.json on 2 December 2026.)
ASSIST_ON = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=1500,assist.pelvis.angular_nm_per_rad=60,assist.chest.angular_nm_per_rad=60,'
             'assist.feet.horizontal_n_per_m=1500,assist.feet.vertical_n_per_m=1500,assist.feet.angular_nm_per_rad=15')
# name: (the start, left at, the stop, joined at, its length, rate, trunk upright); the joins by docs/recon/r4/clip_join.py.
SPEEDS = {
    'slow': ('Walk/M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'Walk/M_Relaxed_Walk_Stop_F_Rfoot', 1.25, 3.67, 0.7, 0.8),
    'walk': ('Walk/M_Relaxed_Walk_Start_F_Lfoot', 0.85, 'Walk/M_Relaxed_Walk_Stop_F_Rfoot', 1.25, 3.67, 1.0, 0.6),
    'fast': ('Walk/M_Neutral_Walk_Start_F_Lfoot', 0.58, 'Walk/M_Neutral_Walk_Stop_F_Rfoot', 1.22, 3.27, 1.0, 0.5),
    'run': ('Run/M_Relaxed_Run_Start_F_Lfoot', 2.05, 'Run/M_Relaxed_Run_Stop_F_Rfoot', 0.10, 3.80, 1.0, 0.3),
}


def main():
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
    for name, (start, leave, stop, joined, length, rate, upright) in SPEEDS.items():
        end = round(3.0 + (leave + length - joined) / rate, 3)
        d = copy.deepcopy(base)
        d['name'] = 'speed_' + name
        # The run goes 9.5 m: begun 4.5 m back, it stays on the floor and in one camera's view.
        if name == 'run':
            d['body']['location_cm'] = [0, -450, 0]
        d['duration_s'] = round(end + 3.5, 3)
        d['checkpoint_interval_s'] = 1.0 / 90.0
        d['expect'] = {}
        d['events'] = [
            {'t': 2.9, 'type': 'console', 'command': 'Sandbox.Tune ' + CARRY + ',' + LEAD + ',balance.clip_lead_trunk_upright=%g' % upright},
            {'t': 3.0, 'type': 'clip_pose', 'clip': ANIMS + start, 'time_s': 0.0, 'rate': rate, 'lead': 1,
             'then': {'clip': ANIMS + stop, 'leave_s': leave, 'from_s': joined}, 'release_at_end': True},
            {'t': 3.0, 'type': 'console', 'command': ASSIST_OFF},
            # After the chain's own end (a clip that waits for a foot ends later than its length says): turned on while the run still went, the
            # assist's anchors, where the body had stood 9 m back, pulled the pelvis 40 cm.
            {'t': round(end + 0.6, 3), 'type': 'console', 'command': ASSIST_ON}]
        json.dump(d, open(os.path.join(OUT, 'speed_' + name + '.json'), 'w', encoding='utf-8'), indent=1)
    print('written to', OUT)


main()
