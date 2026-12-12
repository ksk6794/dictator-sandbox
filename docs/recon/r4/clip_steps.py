"""Kept as the record of decision 266: the comments it writes name balance.clip_lead_yield, deleted by decision 592.
R4 after decision 266 (decision 245's third step): steps every way from either foot. A standing body led through the sample's recorded walk
start in a direction, from a foot, joined to the recorded stop in that direction: a step or two and the feet brought together, the lead's values
those the owner took for the walk (decision 248, docs/recon/r4/clip_speeds.py), the yield to a hit the files' (decision 266).
   python -I docs/recon/r4/clip_steps.py probe [--out <dir>]
        one scenario a clip (every start and stop of the directions below), led alone from standing: only for the log line of each clip's
        feet and pelvis ("clip at T s: ..."), written as the lead lays it (Saved/Recon/r4/steps_probe; Tools/sweep.ps1 -Files)
   python -I docs/recon/r4/clip_steps.py join <the probe sweep's runs folder>
        where each start joins its stop (the same foot down, the free foot as far along the way from it and as high, the pelvis as high and
        as far over the standing foot, the pelvis's speed alike: the join's cost), the start and stop chosen with the join for the least
        way in all, a step or two and the stop, and a cost worth 4 cm a unit; writes docs/recon/r4/clip_steps_joins.json
   python -I docs/recon/r4/clip_steps.py expect [<runs folder, Saved/Scenarios by default>]
        each step scenario's expectations from its last run: writes docs/recon/r4/clip_steps_expect.json
   python -I docs/recon/r4/clip_steps.py write [--out <dir>] [--expect <file>] [--today] [--dense]
        the step scenarios (Scenarios/ by default), by the joins file; --today writes instead the same request as today's body answers it:
        the body's own step (a "step" event) of the leading foot to where the clip first sets it down, for the film's left half
The steps: step_clip_<way>_<foot> for the ways left, right, back and the four diagonals, from the left and the right foot; and
step_clip_left_hit, the step to the left from the left foot struck in the chest from the side it goes to."""
import argparse
import copy
import json
import math
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.dirname(os.path.abspath(__file__))
JOINS = os.path.join(HERE, 'clip_steps_joins.json')
ANIMS = '/Game/Characters/UEFN_Mannequin/Animations/Walk/'
# The walk's lead as decision 248 took it (clip_speeds.py's 'walk'), the assist let go by the controller while a clip leads (decision 266).
CARRY = ('getup.carry_n_per_m_per_kg=8000,getup.carry_nm_per_rad_per_kg=80,getup.carry_max_weights=12,getup.carry_max_up_weights=2,'
         'getup.carry_max_nm_per_kg=80,getup.carry_damping_s=0.1')
LEAD = ('balance.clip_lead_scale=0,balance.clip_lead_lay_by_stance=1,balance.clip_lead_feet_own=1,balance.clip_lead_start_blend_s=0.4,'
        'balance.clip_lead_unload_share=0.15,balance.clip_lead_unload_first=1,muscles.legs.pose_velocity_share=1,balance.clip_lead_assist_off=1')
# R4's steps every way: the clip turned by the body's facing (not its pelvis: the neutral stance's is turned 15.6 degrees), laid by its pelvis
# (not a foot: the neutral start stands 43 cm on a diagonal), and the legs above a held foot led with it (r4s_e: the feet's slide over the
# fifteen steps 381 cm in all at none of the three, 227 with them).
STEPS = 'balance.clip_lead_lay_facing=1,balance.clip_lead_lay_pelvis=1,balance.clip_lead_legs_own=1'
UPRIGHT = 0.6
LEAD_AT = 3.0
# way: the sample's (set, direction) to choose among; in a clip's space and the body's the body faces +y, its left is +x. To the side, a step
# with the body facing ahead: the neutral set's LL and RR (its LR and RL, and the relaxed set's LL and RL, turn the hips, and the relaxed
# RL turned the whole body to walk away to the right: a walk, not a step to the side). Back, the relaxed set (its stance is the body's, feet
# side by side, and its forward walk the one the owner took, decision 248) or the neutral (whose start stands with the feet 43 cm apart on a
# diagonal); the diagonals are the neutral set's alone. A step of each way and foot takes the start and the stop, of one set
# and direction, whose join leaves the least way in all (a step or two and the stop) for a join that fits (join()).
WAYS = {
    'left': [('Neutral', 'LL')],
    # (The right: the left's steps as their mirror image, by the clip read mirrored, "|mirror": the sample's own RR from the right foot
    # goes 2.4 m before its stop fits, its LL from the left 76 cm.)
    'right': [('Neutral', 'LL', 'mirror')],
    'back': [('Relaxed', 'B'), ('Neutral', 'B')],
    'fwd_left': [('Neutral', 'FL')],
    'fwd_right': [('Neutral', 'FR')],
    'back_left': [('Neutral', 'BL')],
    'back_right': [('Neutral', 'BR')],
}
# The probe also reads the directions not chosen, to choose among them.
PROBE_DIRECTIONS = ['F', 'FL', 'FR', 'LL', 'LR', 'RL', 'RR', 'B', 'BL', 'BR']
FEET = ['Lfoot', 'Rfoot']


MIRROR = '|mirror'


def clip_name(kind, direction, foot, style='Neutral', mirror=False):
    """A clip of the sample by its kind, direction and foot; mirrored, the clip of the mirror way and the other foot read as its mirror image
    (the left foot's step to the right is the mirror of the right foot's to the left)."""
    if mirror:
        return 'M_%s_Walk_%s_%s_%s%s' % (style, kind, direction, 'Rfoot' if foot == 'Lfoot' else 'Lfoot', MIRROR)
    return 'M_%s_Walk_%s_%s_%s' % (style, kind, direction, foot)


def base():
    return json.load(open(os.path.join(REPO, 'Scenarios', 'step_back.json'), encoding='utf-8-sig'))


def write_file(folder, d):
    with open(os.path.join(folder, d['name'] + '.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(d, f, indent=2)
        f.write('\n')


def probe(args):
    out = args.out or os.path.join(REPO, 'Saved', 'Recon', 'r4', 'steps_probe')
    os.makedirs(out, exist_ok=True)
    n = 0
    for style, directions, mirror in (('Neutral', PROBE_DIRECTIONS, False), ('Relaxed', ['LL', 'RL', 'B'], False), ('Neutral', ['LL'], True)):
        for direction in directions:
            for foot in FEET:
                for kind in ('Start', 'Stop'):
                    d = base()
                    d.pop('tier', None)
                    name = clip_name(kind, direction, foot, style, mirror)
                    d['name'] = 'probe_' + name.replace(MIRROR, '_mirror')
                    d['duration_s'] = LEAD_AT + 0.2
                    d['expect'] = {}
                    d['events'] = [
                        {'t': round(LEAD_AT - 0.1, 3), 'type': 'console', 'command': 'Sandbox.Tune ' + CARRY + ',' + LEAD + ',' + STEPS},
                        {'t': LEAD_AT, 'type': 'clip_pose', 'clip': ANIMS + name, 'time_s': 0.0, 'rate': 1.0, 'lead': 1, 'release_at_end': True}]
                    write_file(out, d)
                    n += 1
    print('%d probes written to %s' % (n, out))


def read_log(path):
    rows = []
    for line in open(path, encoding='utf-8', errors='replace'):
        m = re.search(r'clip at ([\d.]+) s: left foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), right foot \(([-\d.]+), ([-\d.]+), ([-\d.]+)\), '
                      r'pelvis \(([-\d.]+), ([-\d.]+), ([-\d.]+)\)', line)
        if m:
            v = [float(x) for x in m.groups()]
            row = {'t': v[0], 'L': v[1:4], 'R': v[4:7], 'P': v[7:10]}
            if rows and row['t'] <= rows[-1]['t']:
                break
            rows.append(row)
    for a, b in zip(rows, rows[1:]):
        for k in ('L', 'R', 'P'):
            b['v' + k] = [(b[k][i] - a[k][i]) / (b['t'] - a['t']) for i in range(3)]
    return rows[1:]


def find_log(runs, name):
    for root, _dirs, files in os.walk(runs):
        if os.path.basename(root) == 'probe_' + name.replace(MIRROR, '_mirror') and 'run.log' in files:
            return os.path.join(root, 'run.log')
    return None


def describe(rows):
    """What a clip does: the pelvis's way over the floor, each foot's, and which foot moves first (by 2 cm across the floor)."""
    first = {}
    for side in ('L', 'R'):
        for r in rows:
            if math.dist(r[side][:2], rows[0][side][:2]) > 2.0:
                first[side] = r['t']
                break
    # Where each foot first comes down again after it first moved (under 20 cm/s across the floor), from where it stood.
    landed = {}
    for side in first:
        for r in rows:
            if r['t'] > first[side] + 0.1 and math.hypot(*r['v' + side][:2]) < 20.0:
                landed[side] = [round(r[side][i] - rows[0][side][i], 1) for i in range(2)]
                break
    p0, p1 = rows[0]['P'], rows[-1]['P']
    return {'first_step_cm': landed, 'length_s': rows[-1]['t'], 'pelvis_way_cm': [round(p1[0] - p0[0], 1), round(p1[1] - p0[1], 1)],
            'left_way_cm': [round(rows[-1]['L'][i] - rows[0]['L'][i], 1) for i in range(2)],
            'right_way_cm': [round(rows[-1]['R'][i] - rows[0]['R'][i], 1) for i in range(2)],
            'first_moves': min(first, key=first.get) if first else None, 'first_move_s': first}


def join_pair(start, stop):
    """The start's frames against the stop's: both with one foot still (under 20 cm/s across the floor), the other as far from it along the
    start's way and across it, as high; the pelvis as high and as far over the still foot; the pelvis's speed alike."""
    way = [start[-1]['P'][0] - start[0]['P'][0], start[-1]['P'][1] - start[0]['P'][1]]
    size = math.hypot(*way) or 1.0
    way = [way[0] / size, way[1] / size]
    best = []
    for down, free in (('L', 'R'), ('R', 'L')):
        for a in start:
            if math.hypot(*a['v' + down][:2]) > 20:
                continue
            for b in stop:
                if math.hypot(*b['v' + down][:2]) > 20:
                    continue
                gap = [(a[free][i] - a[down][i]) - (b[free][i] - b[down][i]) for i in range(2)]
                up = a[free][2] - b[free][2]
                pelvis = a['P'][2] - b['P'][2]
                over = [(a['P'][i] - a[down][i]) - (b['P'][i] - b[down][i]) for i in range(2)]
                speed = [a['vP'][i] - b['vP'][i] for i in range(2)]
                cost = math.hypot(*gap) + abs(up) + abs(pelvis) + math.hypot(*over) + 0.05 * math.hypot(*speed)
                # The start's own travel by then, along its way (a join right at its first frames is no step).
                along = (a['P'][0] - start[0]['P'][0]) * way[0] + (a['P'][1] - start[0]['P'][1]) * way[1]
                best.append({'cost': round(cost, 1), 'leave_s': a['t'], 'from_s': b['t'], 'down': down, 'along_cm': round(along, 1),
                             'gap_cm': [round(g, 1) for g in gap], 'up_cm': round(up, 1), 'pelvis_cm': round(pelvis, 1)})
    best.sort(key=lambda p: p['cost'])
    return best


def join(args):
    runs = args.runs
    out = {}
    for way, choices in WAYS.items():
        for foot in FEET:
            found = []
            for choice in choices:
                style, direction = choice[0], choice[1]
                mirror = len(choice) > 2
                start_name = clip_name('Start', direction, foot, style, mirror)
                start_log = find_log(runs, start_name)
                if not start_log:
                    sys.exit('no probe of ' + start_name)
                start = read_log(start_log)
                for stop_foot in FEET:
                    stop_name = clip_name('Stop', direction, stop_foot, style, mirror)
                    stop_log = find_log(runs, stop_name)
                    if not stop_log:
                        sys.exit('no probe of ' + stop_name)
                    stop = read_log(stop_log)
                    # A join after the first step is down (the start's pelvis 20 cm on its way at least), before the walk is under way (at
                    # most 120 cm), before the stop's last half second, and one that fits (a cost under 15: the free foot, the pelvis's
                    # height and its place over the standing foot within a few centimetres in all).
                    for p in join_pair(start, stop):
                        if not (args.min_along <= p['along_cm'] <= args.max_along and p['from_s'] <= stop[-1]['t'] - 0.5 and p['cost'] < args.max_cost):
                            continue
                        at = [r for r in stop if abs(r['t'] - p['from_s']) < 1.0e-6][0]
                        p['rest_cm'] = round(math.dist(at['P'][:2], stop[-1]['P'][:2]), 1)
                        p['way_cm'] = round(p['along_cm'] + p['rest_cm'], 1)
                        p['score'] = round(p['way_cm'] + args.cost_cm * p['cost'], 1)
                        p['start'] = start_name
                        p['start_says'] = describe(start)
                        p['stop'] = stop_name
                        p['stop_length_s'] = stop[-1]['t']
                        found.append(p)
            found.sort(key=lambda p: p['score'])
            if not found:
                sys.exit('no join for %s %s' % (way, foot))
            pick = found[0]
            key = way + '_' + ('left' if foot == 'Lfoot' else 'right')
            out[key] = pick
            print('%-16s %s -> %s: leave %.2f, from %.2f, cost %.1f, way %.0f cm (%.0f + %.0f); gap %s, up %+.1f, pelvis %+.1f' % (
                key, pick['start'], pick['stop'], pick['leave_s'], pick['from_s'], pick['cost'], pick['way_cm'], pick['along_cm'],
                pick['rest_cm'], pick['gap_cm'], pick['up_cm'], pick['pelvis_cm']))
    with open(JOINS, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(out, f, indent=1)
        f.write('\n')
    print('written', JOINS)


# The step struck: to the left from the left foot, a blow of 60 N*s into the chest from the left (the side it goes to), BLOW_AFTER into the lead.
HIT_KEY = 'left_left'
HIT_NS = 60
# (1.0 s into the lead: the body is on its way, the pelvis at 1.7 m/s; 0.6 s in, it had gone 7 cm, still shifting its weight off the left foot.)
BLOW_AFTER = 1.0


def step_scenario(key, j, today=False, expect=None):
    way, side = key.rsplit('_', 1)
    d = base()
    d.pop('tier', None)
    d['name'] = 'step_clip_' + key
    length = j['leave_s'] + j['stop_length_s'] - j['from_s']
    end = round(LEAD_AT + length, 3)
    d['duration_s'] = round(end + 2.5, 3)
    lead_set = CARRY + ',' + LEAD + ',' + STEPS + ',balance.clip_lead_trunk_upright=%g' % UPRIGHT
    d['comment'] = ('R4 (decision 245, steps every way from either foot): a standing body led through the sample\'s %s, joined at %.2f s to %s '
                    'from %.2f s: a step or two %s from the %s foot and the feet brought together, led as decision 248 took the walk (the '
                    'lead\'s values set here; nothing of it is on in the files). docs/recon/r4/clip_steps.py.' % (
                        j['start'], j['leave_s'], j['stop'], j['from_s'], way.replace('_', ' '), side))
    d['events'] = [
        {'t': round(LEAD_AT - 0.1, 3), 'type': 'console', 'command': 'Sandbox.Tune ' + lead_set},
        {'t': LEAD_AT, 'type': 'clip_pose', 'clip': ANIMS + j['start'], 'time_s': 0.0, 'rate': 1.0, 'lead': 1,
         'then': {'clip': ANIMS + j['stop'], 'leave_s': j['leave_s'], 'from_s': j['from_s']}, 'release_at_end': True}]
    if today:
        # Today's body asked for the same: its own step (the controller's, L2) of the foot the clip steps first, to where the clip sets it down.
        says = j['start_says']
        # The foot the clip is named by (the neutral starts shuffle both feet first as they come from their wide stance).
        mover = 'L' if side == 'left' else 'R'
        move = says['first_step_cm'][mover]
        d['name'] = 'step_today_' + key
        d['comment'] = 'The film\'s left half for step_clip_%s: the body\'s own step of its %s foot by %s cm (x left, y ahead), today\'s answer.' % (
            key, 'left' if mover == 'L' else 'right', move)
        # The clip's places are in its own space, the body faces +y there as here; the body's step takes the offset in the body's frame of
        # the world (step_back: [0, -25, 0] is 25 cm back), so the clip's way is taken as it is, a step at most 60 cm.
        size = math.hypot(*move)
        scale = min(1.0, 60.0 / size) if size > 0 else 1.0
        d['events'] = [{'t': LEAD_AT, 'type': 'step', 'body': 'foot_l' if mover == 'L' else 'foot_r',
                        'offset_cm': [round(move[0] * scale, 1), round(move[1] * scale, 1), 0]}]
        d['duration_s'] = round(LEAD_AT + 4.0, 3)
        d['expect'] = {}
        return d
    d['expect'] = expect or {}
    return d


def hit_scenario(j, expect=None, today=False):
    d = step_scenario(HIT_KEY, j, today=today)
    blow = {'t': round(LEAD_AT + BLOW_AFTER, 3), 'type': 'impulse', 'body': 'spine_04', 'impulse_ns': HIT_NS, 'direction': [-1, 0, 0]}
    if today:
        d['name'] = 'step_today_left_hit'
        d['comment'] = "The film's left half for step_clip_left_hit: the body's own step to the left, struck as that one is."
        d['events'].append(blow)
        return d
    d['name'] = 'step_clip_left_hit'
    d['comment'] = ('R4 (decision 245): the step to the left from the left foot (step_clip_left_left), struck %.1f s into it by a blow of %d N*s '
                    'into the chest from the left, the side it steps to: the blow ends the lead at once (balance.clip_lead_yield, decision 266) '
                    'and the body answers by its own states. docs/recon/r4/clip_steps.py.' % (BLOW_AFTER, HIT_NS))
    d['events'].append(blow)
    d['expect'] = expect or {}
    return d


def write(args):
    joins = json.load(open(JOINS, encoding='utf-8'))
    expects = json.load(open(args.expect, encoding='utf-8-sig')) if args.expect else {}
    out = args.out or (os.path.join(REPO, 'Saved', 'Recon', 'r4', 'steps_today') if args.today else os.path.join(REPO, 'Scenarios'))
    os.makedirs(out, exist_ok=True)
    made = []
    for key, j in joins.items():
        d = step_scenario(key, j, today=args.today, expect=expects.get('step_clip_' + key))
        made.append(d)
    made.append(hit_scenario(joins[HIT_KEY], expects.get('step_clip_left_hit'), today=args.today))
    for d in made:
        if args.dense:
            d['checkpoint_interval_s'] = 1.0 / 90.0
        write_file(out, d)
    print('%d written to %s' % (len(made), out))


def expect(args):
    """Each step scenario's expectations from a run of it (Saved/Scenarios/<name>/metrics.json): standing, unfallen, the hits it has, the
    joints as walk_hit_chest bounds them, the lead's seconds within 15%, its drops as they were, the pelvis's way within 30% (a step made and
    not a walk), the largest command jump under decision 15's bound."""
    out = {}
    for name in sorted(os.listdir(args.runs)):
        path = os.path.join(args.runs, name, 'metrics.json')
        if not name.startswith('step_clip_') or not os.path.exists(path):
            continue
        m = json.load(open(path, encoding='utf-8-sig'))
        control = m['control']
        led = control['authority']['states'].get('led', {}).get('seconds', 0.0)
        drift = m['metrics']['max_pelvis_drift_cm']
        drops = control.get('clip_lead_drops', 0)
        e = {'fell': False, 'end_state': 'standing', 'hit_events': 1 if drops else 0, 'max_joint_stretch_cm': 2.0, 'max_joint_speed_rads': 45.0,
             'max_joint_limit_violation_deg': 3.0, 'measures': {
                 'control.authority.states.led.seconds': {'min': round(0.85 * led, 2), 'max': round(1.15 * led, 2)},
                 'control.clip_lead_drops': {'min': drops, 'max': drops},
                 'metrics.max_pelvis_drift_cm': {'min': round(0.7 * drift), 'max': round(1.3 * drift)},
                 'control.pose.command_jump_max_nm': {'max': 439.0}}}
        if drops:
            at = control['clip_lead_dropped_s']
            e['measures']['control.clip_lead_dropped_s'] = {'min': round(at - 0.01, 2), 'max': round(at + 0.05, 2)}
        out[name] = e
    path = os.path.join(HERE, 'clip_steps_expect.json')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(out, f, indent=2)
        f.write('\n')
    print('%d written to %s' % (len(out), path))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='what', required=True)
    p = sub.add_parser('probe')
    p.add_argument('--out', default='')
    p = sub.add_parser('join')
    p.add_argument('runs')
    p.add_argument('--min-along', type=float, default=20.0)
    p.add_argument('--max-along', type=float, default=120.0)
    p.add_argument('--max-cost', type=float, default=15.0)
    p.add_argument('--cost-cm', type=float, default=4.0, help='how many centimetres of way a unit of the join cost is worth')
    p = sub.add_parser('write')
    p.add_argument('--out', default='')
    p.add_argument('--expect', default='')
    p.add_argument('--today', action='store_true')
    p.add_argument('--dense', action='store_true')
    p = sub.add_parser('expect')
    p.add_argument('runs', nargs='?', default=os.path.join(REPO, 'Saved', 'Scenarios'))
    args = parser.parse_args()
    {'probe': probe, 'join': join, 'write': write, 'expect': expect}[args.what](args)
