"""R4, the legs that follow a pull (balance.pull_walk): the list of recorded walks a pulled body is led through, Specs/pull_walks.json.
   python -I docs/recon/r4/pull_walks.py probe [--out <dir>]
        one scenario a clip (the start and the two stops of each way below), led alone from standing: only for the log line of each clip's
        feet and pelvis ("clip at T s: ..."), as clip_steps.py's probe (Saved/Recon/r4/pull_probe; Tools/sweep.ps1 -Files)
   python -I docs/recon/r4/pull_walks.py spec <the probe sweep's runs folder> [--max-cost 20] [--max-gap 0.5] [--max-cost-loose 40] [--max-rest 60] [--min-rest 12] [--min-along 20]
        for each way, where its start may be left for a stop: at each moment of the start, of the stops and the times in them that fit
        (clip_steps.py's join: the same foot down, the free foot as far from it and as high, the pelvis as high and as far over the
        standing foot, the pelvis's speed alike; a cost under --max-cost) the one with the least way left to walk, kept if that is
        --max-rest cm or less; and the start's speed once it walks; writes Specs/pull_walks.json
   python -I docs/recon/r4/pull_walks.py turns
        decision 434 (balance.pull_walk_turn): the turned walks added to Specs/pull_walks.json as it is (no probe): for each side way, the
        forward walk with "turn" true and the side's angle, the walk to the right its mirror image (its first step on the right foot, the
        pull's side); spec writes them as well
A way to the right is the way to the left with every clip read as its mirror image."""
import argparse
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import clip_steps  # noqa: E402

REPO = clip_steps.REPO
SPEC = os.path.join(REPO, 'Specs', 'pull_walks.json')
FOLDER = '/Game/Characters/UEFN_Mannequin/Animations/Walk'
# way: its angle from the body's facing (degrees, positive to the body's left), the sample's set and direction, the foot the start is named by.
# Forward the walk the owner took (decision 248); to the left the relaxed set's walk with the hips turned (a pulled person turns to the hand);
# back the relaxed set's. The foot: the one on the pull's side (C29: people mostly step with the leg the pull loads).
WAYS = [('forward', 0.0, 'Relaxed', 'F', 'Lfoot'), ('left', 90.0, 'Relaxed', 'LL', 'Lfoot'), ('back', 180.0, 'Relaxed', 'B', 'Lfoot')]
MIRRORED = {'left': ('right', -90.0)}


def probe(args):
    out = args.out or os.path.join(REPO, 'Saved', 'Recon', 'r4', 'pull_probe')
    os.makedirs(out, exist_ok=True)
    names = []
    for _way, _angle, style, direction, foot in WAYS:
        names.append(clip_steps.clip_name('Start', direction, foot, style))
        names += [clip_steps.clip_name('Stop', direction, f, style) for f in clip_steps.FEET]
    for name in names:
        d = clip_steps.base()
        d.pop('tier', None)
        # (The grooms are not needed to read a clip, and the face's builds take them away for minutes.)
        d['body'].pop('attached_grooms', None)
        d['name'] = 'probe_' + name
        d['duration_s'] = clip_steps.LEAD_AT + 0.2
        d['expect'] = {}
        d['events'] = [
            {'t': round(clip_steps.LEAD_AT - 0.1, 3), 'type': 'console', 'command': 'Sandbox.Tune ' + clip_steps.CARRY + ',' + clip_steps.LEAD + ',' + clip_steps.STEPS},
            {'t': clip_steps.LEAD_AT, 'type': 'clip_pose', 'clip': FOLDER + '/' + name, 'time_s': 0.0, 'rate': 1.0, 'lead': 1, 'release_at_end': True}]
        clip_steps.write_file(out, d)
    print('%d probes written to %s' % (len(names), out))


def stands(stop):
    """The stop's time from which it only stands: from there to its end the pelvis is within 8 cm of where it ends (it sways a little
    once the feet are down) and both feet go slower than 30 cm/s across the floor."""
    at = stop[-1]['t']
    for row in reversed(stop):
        if math.dist(row['P'][:2], stop[-1]['P'][:2]) > 8.0 or any(math.hypot(*row['v' + side][:2]) > 30 for side in ('L', 'R')):
            break
        at = row['t']
    return at


def spec(args):
    ways = []
    for way, angle, style, direction, foot in WAYS:
        start_name = clip_steps.clip_name('Start', direction, foot, style)
        start = clip_steps.read_log(clip_steps.find_log(args.runs, start_name) or sys.exit('no probe of ' + start_name))
        # At each moment of the start, of the stops that fit (the cost under the limit) the one with the least way left to walk: a body
        # whose pull is over is to stand soon. A stop joined in its standing end (under --min-rest cm left) would freeze a walking body.
        # (A way whose joins at that limit leave a wait of more than --max-gap s between two is given a looser limit, 5 at a time up to
        # --max-cost-loose: the walk back has a join in every second stride only at 20, and a body let go walked 1.6 m on.)
        cost_limit = args.max_cost
        while True:
            joins = way_joins(args, start, direction, style, cost_limit)
            waits = [b['leave_s'] - a['leave_s'] for a, b in zip(joins, joins[1:])]
            if not joins or max(waits or [0.0]) <= args.max_gap or cost_limit + 5.0 > args.max_cost_loose:
                break
            cost_limit += 5.0
        if not joins:
            sys.exit('no join for ' + way)
        for j in joins:
            print('%-8s left at %.2f s (%3.0f cm on its way) for %s from %.2f s: cost %4.1f, %3.0f cm left to walk, it stands from %.2f s' % (
                way, j['leave_s'], j['along_cm'], j['stop'], j['from_s'], j['cost'], j['rest_cm'], j['stands_s']))
        gaps = [b['leave_s'] - a['leave_s'] for a, b in zip(joins, joins[1:])]
        # The start's speed once it walks: the pelvis's over the second half of its travel.
        total = math.dist(start[-1]['P'][:2], start[0]['P'][:2])
        half = next(r for r in start if math.dist(r['P'][:2], start[0]['P'][:2]) >= 0.5 * total)
        speed = (total - math.dist(half['P'][:2], start[0]['P'][:2])) / (start[-1]['t'] - half['t']) / 100.0
        print('%-8s %s: %.2f s, %.0f cm, %.2f m/s once it walks, %d joins from %.2f to %.2f s at a cost under %.0f, the longest wait between two %.2f s' % (
            way, start_name, start[-1]['t'], total, speed, len(joins), joins[0]['leave_s'], joins[-1]['leave_s'], cost_limit, max(gaps) if gaps else 0.0))
        entry = {'name': way, 'angle_deg': angle, 'start': start_name, 'speed_mps': round(speed, 2),
                 'joins': [{'leave_s': j['leave_s'], 'stop': j['stop'], 'from_s': j['from_s'], 'stands_s': max(j['stands_s'], j['from_s'])} for j in joins]}
        ways.append(entry)
        if way in MIRRORED:
            name, mirror_angle = MIRRORED[way]
            ways.append({'name': name, 'angle_deg': mirror_angle, 'start': start_name + clip_steps.MIRROR, 'speed_mps': entry['speed_mps'],
                         'joins': [{'leave_s': j['leave_s'], 'stop': j['stop'] + clip_steps.MIRROR, 'from_s': j['from_s'], 'stands_s': max(j['stands_s'], j['from_s'])} for j in joins]})
    write_spec(with_turns(ways))


# Decision 434: a pull to a side walked facing the hand, by the forward walk turned. The side's foot steps first (C29: the leg the pull
# loads): to the left the forward start as it is (its left foot first), to the right its mirror image.
TURNS = [('turn_left', 90.0, False), ('turn_right', -90.0, True)]


def with_turns(ways):
    ways = [w for w in ways if not w.get('turn')]
    forward = next(w for w in ways if w['name'] == 'forward')
    for name, angle, mirrored in TURNS:
        mark = clip_steps.MIRROR if mirrored else ''
        ways.append({'name': name, 'angle_deg': angle, 'start': forward['start'] + mark, 'speed_mps': forward['speed_mps'],
                     'joins': [dict(j, stop=j['stop'] + mark) for j in forward['joins']], 'turn': True})
    return ways


def write_spec(ways):
    out = {'comment': 'The recorded walks a pulled body is led through (balance.pull_walk), written by docs/recon/r4/pull_walks.py; the format in Specs/README.md.',
           'folder': FOLDER, 'ways': ways}
    with open(SPEC, 'w', encoding='utf-8', newline=chr(10)) as f:
        json.dump(out, f, indent=2)
        f.write(chr(10))
    print('written', SPEC)


def turns(_args):
    with open(SPEC, encoding='utf-8') as f:
        write_spec(with_turns(json.load(f)['ways']))


def way_joins(args, start, direction, style, max_cost):
    if True:
        best = {}
        for stop_foot in clip_steps.FEET:
            stop_name = clip_steps.clip_name('Stop', direction, stop_foot, style)
            stop = clip_steps.read_log(clip_steps.find_log(args.runs, stop_name) or sys.exit('no probe of ' + stop_name))
            for p in clip_steps.join_pair(start, stop):
                if p['from_s'] > stop[-1]['t'] - 0.5 or p['cost'] >= max_cost or p['along_cm'] < args.min_along:
                    continue
                at = min(stop, key=lambda r: abs(r['t'] - p['from_s']))
                p['rest_cm'] = math.dist(at['P'][:2], stop[-1]['P'][:2])
                p['stands_s'] = stands(stop)
                p['stop'] = stop_name
                key = round(p['leave_s'], 3)
                if p['rest_cm'] >= args.min_rest and (key not in best or p['rest_cm'] < best[key]['rest_cm']):
                    best[key] = p
        return [best[k] for k in sorted(best) if best[k]['rest_cm'] <= args.max_rest]


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest='what', required=True)
    p = sub.add_parser('probe')
    p.add_argument('--out')
    p = sub.add_parser('spec')
    p.add_argument('runs')
    p.add_argument('--max-cost', dest='max_cost', type=float, default=20.0)
    p.add_argument('--max-gap', dest='max_gap', type=float, default=0.5)
    p.add_argument('--max-cost-loose', dest='max_cost_loose', type=float, default=40.0)
    p.add_argument('--min-along', dest='min_along', type=float, default=20.0)
    p.add_argument('--min-rest', dest='min_rest', type=float, default=12.0)
    p.add_argument('--max-rest', dest='max_rest', type=float, default=60.0)
    sub.add_parser('turns')
    args = parser.parse_args()
    {'probe': probe, 'spec': spec, 'turns': turns}[args.what](args)


main()
