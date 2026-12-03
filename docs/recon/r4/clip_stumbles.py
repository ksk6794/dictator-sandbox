"""R4's stumbles after a shove (decision 245's last step): scenarios of a body shoved while it stands, walks or runs, and the recorded
clips its stumble may be led by.
   python -I docs/recon/r4/clip_stumbles.py probe [--out <dir>]
        one scenario a clip: a standing body led through it from its start, the clip's feet and pelvis over its length in the log
        ("clip at T s"), as clip_steps.py probe does for the walk's starts and stops
   python -I docs/recon/r4/clip_stumbles.py describe <runs>      what each probed clip does: its length, the pelvis's way and speed
   python -I docs/recon/r4/clip_stumbles.py join <runs>          each stumble's landing and the run's stop it joins best after its low steps
                                                                 (docs/recon/r4/clip_stumbles_joins.json)
   python -I docs/recon/r4/clip_stumbles.py trials [--after 0.1 0.2] [--starts 0.95 1.05]
        run_push_back with a stumble led after the shove's drop: Saved/Recon/r4/stumble_trials
   python -I docs/recon/r4/clip_stumbles.py write [--expect]    the suite's run_push_back_stumbles and run_stumble_struck (with
                                                                 docs/recon/r4/clip_stumbles_expect.json)
   python -I docs/recon/r4/clip_stumbles.py expect [<runs>]     their expectations from a run of each (Saved/Scenarios by default)"""
import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import clip_steps  # noqa: E402

REPO = clip_steps.REPO
GAME = '/Game/Characters/UEFN_Mannequin/Animations/'
# The sample's recorded stumbles: the landing of a forward jump that stumbles on by either foot, and the standing body shoved from four ways
# (each stands 0.6 s, is thrown off its feet by 1.0 s and is handed to the ragdoll lying: a fall, not a recovery; clip-film, 3 December).
CLIPS = [GAME + 'Jump/M_Neutral_Jump_F_Land_Stumble_Lfoot', GAME + 'Jump/M_Neutral_Jump_F_Land_Stumble_Rfoot'] + [
    GAME + 'Interactions/Shoves/M_relaxed_ragdoll_shove_stand_%s_V' % way for way in 'FBLR'] + [
    GAME + 'Run/M_%s_Run_Stop_F_%s' % (style, foot) for style in ('Neutral', 'Relaxed') for foot in ('Lfoot', 'Rfoot')]


def probe(args):
    out = args.out or os.path.join(REPO, 'Saved', 'Recon', 'r4', 'stumble_probe')
    os.makedirs(out, exist_ok=True)
    for clip in CLIPS:
        d = clip_steps.base()
        d.pop('tier', None)
        d['name'] = 'probe_' + clip.rsplit('/', 1)[1]
        d['duration_s'] = clip_steps.LEAD_AT + 0.2
        d['expect'] = {}
        d['events'] = [
            {'t': round(clip_steps.LEAD_AT - 0.1, 3), 'type': 'console',
             'command': 'Sandbox.Tune ' + clip_steps.CARRY + ',' + clip_steps.LEAD + ',' + clip_steps.STEPS},
            {'t': clip_steps.LEAD_AT, 'type': 'clip_pose', 'clip': clip, 'time_s': 0.0, 'rate': 1.0, 'lead': 1, 'release_at_end': True}]
        clip_steps.write_file(out, d)
    print('%d probes written to %s' % (len(CLIPS), out))


def describe(args):
    for clip in CLIPS:
        name = clip.rsplit('/', 1)[1]
        log = None
        for root, _dirs, files in os.walk(args.runs):
            if os.path.basename(root) == 'probe_' + name and 'run.log' in files:
                log = os.path.join(root, 'run.log')
        if not log:
            print(name, 'no run')
            continue
        rows = clip_steps.read_log(log)
        print(name, clip_steps.describe(rows))
        # The pelvis's speed along the floor and its height, every 0.1 s; each foot's height (a foot down is under 12 cm).
        for r in rows:
            if abs(r['t'] * 10 - round(r['t'] * 10)) < 1e-6:
                v = math.hypot(*r['vP'][:2]) / 100.0
                print('   %.2f s  pelvis (%.0f, %.0f, %.0f) %.2f m/s along (%+.2f, %+.2f)  feet z %.0f %.0f  L (%.0f, %.0f) R (%.0f, %.0f)' % (
                    r['t'], r['P'][0], r['P'][1], r['P'][2], v, r['vP'][0] / 100.0, r['vP'][1] / 100.0, r['L'][2], r['R'][2],
                    r['L'][0], r['L'][1], r['R'][0], r['R'][1]))


def log_of(runs, clip):
    name = 'probe_' + clip.rsplit('/', 1)[1]
    for root, _dirs, files in os.walk(runs):
        if os.path.basename(root) == name and 'run.log' in files:
            return clip_steps.read_log(os.path.join(root, 'run.log'))
    sys.exit('no probe of ' + clip)


# The stumble's landing: its feet both down under this height (cm) is where the stumble begins; the stumble's run is joined to a stop after
# its low steps, once the pelvis is back over JOIN_PELVIS_CM.
JOIN_PELVIS_CM = 78.0
LEAVE_WITHIN_S = 1.0


def join(args):
    """For each stumble: where it lands (both feet down), and the run's stop it is best joined to after its low steps, by clip_steps.join_pair."""
    out = {}
    for foot in ('Lfoot', 'Rfoot'):
        stumble_clip = GAME + 'Jump/M_Neutral_Jump_F_Land_Stumble_' + foot
        stumble = log_of(args.runs, stumble_clip)
        land = next(r['t'] for r in stumble if r['L'][2] < 15 and r['R'][2] < 15)
        low = min(stumble, key=lambda r: r['P'][2])
        found = []
        for style in ('Neutral', 'Relaxed'):
            for stop_foot in ('Lfoot', 'Rfoot'):
                stop_clip = GAME + 'Run/M_%s_Run_Stop_F_%s' % (style, stop_foot)
                stop = log_of(args.runs, stop_clip)
                after = [r for r in stumble if r['t'] >= low['t'] and r['P'][2] >= JOIN_PELVIS_CM] or stumble
                rest = [r for r in stumble if r['t'] >= after[0]['t']]
                for p in clip_steps.join_pair(rest, stop):
                    # (Joined within LEAVE_WITHIN_S of the lowest frame: the stumble's clip runs on at 4.5 to 5 m/s after its low steps, and a
                    # join chosen by its cost alone ran 1.5 s on, off the end of the floor.)
                    if p['from_s'] > stop[-1]['t'] - 0.4 or p['leave_s'] > low['t'] + LEAVE_WITHIN_S:
                        continue
                    p['stop'] = stop_clip
                    p['stop_length_s'] = stop[-1]['t']
                    found.append(p)
        found.sort(key=lambda p: (p['cost'], p['leave_s']))
        pick = found[0]
        pick.update({'stumble': stumble_clip, 'land_s': land, 'low_s': low['t'], 'low_pelvis_cm': round(low['P'][2], 1)})
        out[foot] = pick
        print('%s: lands %.2f s, lowest %.0f cm at %.2f s; leave %.2f -> %s from %.2f, cost %.1f' % (
            foot, land, low['P'][2], low['t'], pick['leave_s'], pick['stop'].rsplit('/', 1)[1], pick['from_s'], pick['cost']))
    path = os.path.join(clip_steps.HERE, 'clip_stumbles_joins.json')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(out, f, indent=1)
        f.write('\n')
    print('written', path)


def trials(args):
    """run_push_back with the stumble: after the shove's drop, a lead again through the stumble from its landing (from_s), chained to the stop."""
    joins = json.load(open(os.path.join(clip_steps.HERE, 'clip_stumbles_joins.json'), encoding='utf-8'))
    out = args.out or os.path.join(REPO, 'Saved', 'Recon', 'r4', 'stumble_trials')
    os.makedirs(out, exist_ok=True)
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'run_push_back.json'), encoding='utf-8-sig'))
    shove = next(e for e in base['events'] if e['type'] == 'impulse')
    n = 0
    for foot, j in joins.items():
        for after in args.after:
            for start in args.starts:
                d = json.loads(json.dumps(base))
                d['name'] = 'stumble_run_%s_%02d_%03d' % (foot[0], round(after * 100), round(start * 100))
                d['expect'] = {}
                d['events'].append({'t': round(shove['t'] + after, 3), 'type': 'clip_pose', 'clip': j['stumble'], 'time_s': start, 'rate': 1.0,
                                    'lead': 1, 'then': {'clip': j['stop'], 'leave_s': j['leave_s'], 'from_s': j['from_s']}, 'release_at_end': True})
                d['events'].append({'t': shove['t'], 'type': 'console', 'command': 'Sandbox.Tune ' + clip_steps.STEPS})
                d['events'].sort(key=lambda e: e['t'])
                clip_steps.write_file(out, d)
                n += 1
    print('%d trials written to %s' % (n, out))


# The suite's stumbles: run_push_back with the body's own stumble switched on by the scenario (the switch is 0 in the files), and the same
# struck from the side during the stumble (a hit takes the stumble's lead at once, as any lead's: interaction at every moment).
SWITCH = 'balance.clip_stumble=1'
SIDE_HIT = {'type': 'impulse', 'body': 'spine_04', 'impulse_ns': 60, 'direction': [1, 0, 0]}
SIDE_HIT_AFTER = 0.6
EXPECT = os.path.join(clip_steps.HERE, 'clip_stumbles_expect.json')


def stumble_scenarios(expect=None):
    base = json.load(open(os.path.join(REPO, 'Scenarios', 'run_push_back.json'), encoding='utf-8-sig'))
    shove = next(e for e in base['events'] if e['type'] == 'impulse')
    tune = next(e for e in base['events'] if e['type'] == 'console')
    out = []
    for name, hit in (('run_push_back_stumbles', None), ('run_stumble_struck', SIDE_HIT)):
        d = json.loads(json.dumps(base))
        d['name'] = name
        next(e for e in d['events'] if e['type'] == 'console')['command'] = tune['command'] + ',' + SWITCH
        if hit:
            d['events'].append(dict(hit, t=round(shove['t'] + SIDE_HIT_AFTER, 3)))
        d['comment'] = ('R4 (decision 245, stumbles after a shove): run_push_back with the body\'s own stumble (balance.clip_stumble, 0 in the '
                        'files, set here): the shove from behind drops the run\'s lead at once and %.2f s later the body leads itself again, part '
                        'by part, through the sample\'s stumble and the run\'s stop joined to it.%s docs/recon/r4/clip_stumbles.py.' % (
                            0.1, ' Struck from the left 0.6 s after the shove, 60 N*s into the chest: the stumble\'s lead is dropped as any lead\'s.'
                            if hit else ''))
        d['expect'] = (expect or {}).get(name, {})
        out.append(d)
    return out


def write(args):
    expect = json.load(open(EXPECT, encoding='utf-8')) if args.expect else None
    for d in stumble_scenarios(expect):
        clip_steps.write_file(os.path.join(REPO, 'Scenarios'), d)
        print('written Scenarios/%s.json' % d['name'])


def expect(args):
    """Each stumble scenario's expectations from a run of it, as clip_steps.py expect writes the steps', and its stumbles as they were."""
    out = {}
    for d in stumble_scenarios():
        m = json.load(open(os.path.join(args.runs, d['name'], 'metrics.json'), encoding='utf-8-sig'))
        control = m['control']
        led = control['authority']['states'].get('led', {}).get('seconds', 0.0)
        drift = m['metrics']['max_pelvis_drift_cm']
        drops = control.get('clip_lead_drops', 0)
        fell = bool(m['metrics'].get('fell'))
        e = {'fell': fell, 'end_state': control['end_state'], 'hit_events': drops, 'max_joint_stretch_cm': 2.0, 'max_joint_speed_rads': 45.0,
             'max_joint_limit_violation_deg': 4.0, 'measures': {
                 'control.authority.states.led.seconds': {'min': round(0.85 * led, 2), 'max': round(1.15 * led, 2)},
                 'control.clip_lead_drops': {'min': drops, 'max': drops},
                 'control.clip_stumbles': {'min': control['clip_stumbles'], 'max': control['clip_stumbles']},
                 'metrics.max_pelvis_drift_cm': {'min': round(0.7 * drift), 'max': round(1.3 * drift)},
                 'control.pose.command_jump_max_nm': {'max': 439.0}}}
        at = control['clip_lead_dropped_s']
        e['measures']['control.clip_lead_dropped_s'] = {'min': round(at - 0.01, 2), 'max': round(at + 0.05, 2)}
        out[d['name']] = e
    with open(EXPECT, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(out, f, indent=2)
        f.write('\n')
    print('%d written to %s' % (len(out), EXPECT))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='what', required=True)
    p = sub.add_parser('probe')
    p.add_argument('--out')
    p = sub.add_parser('describe')
    p.add_argument('runs')
    p = sub.add_parser('join')
    p.add_argument('runs')
    p = sub.add_parser('trials')
    p.add_argument('--out')
    p.add_argument('--after', type=float, nargs='+', default=[0.1, 0.2])
    p.add_argument('--starts', type=float, nargs='+', default=[0.95, 1.05])
    p = sub.add_parser('write')
    p.add_argument('--expect', action='store_true')
    p = sub.add_parser('expect')
    p.add_argument('runs', nargs='?', default=os.path.join(REPO, 'Saved', 'Scenarios'))
    args = parser.parse_args()
    {'probe': probe, 'describe': describe, 'join': join, 'trials': trials, 'write': write, 'expect': expect}[args.what](args)
