# L6, step 1: the first second of every get-up in a folder of runs (control.get_up.first_seconds of each run), in one table: how
# fast the fastest hand and foot went and how far a hand went in the first 0.3 s, by the clip the get-up began by (for runs with
# one get-up only: a run names its last attempt's clip) and for the attempts that lasted the whole second.
#   python -I docs\recon\living\l6_starts_read.py <folder of runs> [<folder> ...]
import glob, json, os, sys

groups = {}
for root in sys.argv[1:]:
    for path in glob.glob(os.path.join(root, '**', 'metrics.json'), recursive=True):
        try:
            m = json.load(open(path, encoding='utf-8-sig'))
        except Exception:
            continue
        get_up = (m.get('control') or {}).get('get_up') or {}
        clip = os.path.basename(str(get_up.get('clip') or '?')).split('.')[-1].replace('M_ragdoll_getup_stand_', '')
        starts = get_up.get('first_seconds') or []
        for start in starts:
            keys = ['all']
            if start.get('lasted_s', 1.0) >= 0.99:
                keys.append('all, whole second')
                if len(starts) == 1:
                    keys.append(clip)
            for key in keys:
                groups.setdefault(key, []).append(start)


def pick(values, share):
    values = sorted(values)
    return values[min(int(len(values) * share), len(values) - 1)] if values else float('nan')


print('%-18s %5s | %-34s | %-34s | %s' % ('by clip', 'starts', 'fastest hand m/s: median, 90th, max', 'fastest foot m/s: median, 90th, max', 'a hand in 0.3 s, cm: median, 90th | starts with a hand or a foot over 1 m/s'))
for key in sorted(groups, key=lambda k: (not k.startswith('all'), k)):
    starts = groups[key]
    hand = [s['hand_mps'] for s in starts]
    foot = [s['foot_mps'] for s in starts]
    travel = [s['hand_travel_03_cm'] for s in starts]
    over = sum(1 for s in starts if s['hand_mps'] > 1.0 or s['foot_mps'] > 1.0)
    print('%-18s %5d | %.2f, %.2f, %.2f %s | %.2f, %.2f, %.2f %s | %.0f, %.0f %s | %d of %d' % (
        key[:18], len(starts), pick(hand, 0.5), pick(hand, 0.9), max(hand), ' ' * 16, pick(foot, 0.5), pick(foot, 0.9), max(foot), ' ' * 16,
        pick(travel, 0.5), pick(travel, 0.9), ' ' * 12, over, len(starts)))
