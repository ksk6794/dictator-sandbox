"""Decision 243's trial: a standing body led through recorded walking clips (a scenario's clip_pose with "lead"): the muscles asked for
the clip's pose and the carry's springs pulling every body toward where the clip, laid at the body's feet, has it. The assist's springs
are let go while the clip leads (console events) and come back as it ends, when the body is stood anew where it is.
   python -I docs/recon/r4/clip_led.py      writes Saved/Recon/r4/clipled/*.json
Each file: led_F_<share>_r<release>: the walk's start forward from the left foot, let go after <release>/100 s (the controller's own
stagger then takes over); walkstop_F_<share>: the same start up to 0.58 s (the left foot down, the right passing it), then the stop on
the right foot from 1.22 s (the same phase, read with docs/recon/r4/clip_feet.py) to its end: two steps and the feet brought together."""
import copy
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'clipled')
WALK = '/Game/Characters/UEFN_Mannequin/Animations/Walk/'
ASSIST_OFF = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=0,assist.pelvis.angular_nm_per_rad=0,assist.chest.angular_nm_per_rad=0,'
              'assist.feet.horizontal_n_per_m=0,assist.feet.vertical_n_per_m=0,assist.feet.angular_nm_per_rad=0')
# (The values of Config/Tuning/body.json on 2 December 2026.)
ASSIST_ON = ('Sandbox.Tune assist.pelvis.horizontal_n_per_m=1500,assist.pelvis.angular_nm_per_rad=60,assist.chest.angular_nm_per_rad=60,'
             'assist.feet.horizontal_n_per_m=1500,assist.feet.vertical_n_per_m=1500,assist.feet.angular_nm_per_rad=15')


def write(base, name, events, duration):
    d = copy.deepcopy(base)
    d['name'] = name
    d['duration_s'] = duration
    d['checkpoint_interval_s'] = 1.0 / 90.0
    d['events'] = sorted(events, key=lambda e: e['t'])
    d['expect'] = {}
    json.dump(d, open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8'), indent=1)


def main():
    os.makedirs(OUT, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))
    for lead in (0.5, 1.0):
        for release in (0.9, 1.3):
            end = 3.0 + release
            write(base, 'led_F_%03d_r%03d' % (round(lead * 100), round(release * 100)), [
                {'t': 3.0, 'type': 'console', 'command': ASSIST_OFF},
                {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + 'M_Neutral_Walk_Start_F_Lfoot', 'time_s': 0.0, 'rate': 1, 'lead': lead},
                {'t': end, 'type': 'clip_pose', 'release': True},
                {'t': end, 'type': 'console', 'command': ASSIST_ON}], 7.0)
        join = 3.0 + 0.58
        end = round(join + (3.27 - 1.22), 3)
        write(base, 'walkstop_F_%03d' % round(lead * 100), [
            {'t': 3.0, 'type': 'console', 'command': ASSIST_OFF},
            {'t': 3.0, 'type': 'clip_pose', 'clip': WALK + 'M_Neutral_Walk_Start_F_Lfoot', 'time_s': 0.0, 'rate': 1, 'lead': lead},
            {'t': join, 'type': 'clip_pose', 'clip': WALK + 'M_Neutral_Walk_Stop_F_Rfoot', 'time_s': 1.22, 'rate': 1, 'lead': lead},
            {'t': end, 'type': 'clip_pose', 'release': True},
            {'t': end, 'type': 'console', 'command': ASSIST_ON}], 9.0)
    print('written to', OUT)


main()
