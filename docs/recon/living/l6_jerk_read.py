# L6: the start's jerk as figures, read from a stand's runs: for the get-ups that begin by a clip and for those that begin with
# a roll (which no trial orders), the fastest a hand and a foot went and the largest change of their velocity from one frame to
# the next, over the first 0.6 s and over the first 1.2 s (control.get_up.first_seconds). Only get-ups that lasted the 1.2 s.
#   python -I docs\recon\living\l6_jerk_read.py <label under Saved\Matrix\getup_seeds> [<label> ...]
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def rows(label):
    out = []
    for path in glob.glob(os.path.join(REPO, 'Saved', 'Matrix', 'getup_seeds', label, 'seed_*', 'runs', '*', 'metrics.json')):
        m = json.load(open(path, encoding='utf-8-sig'))
        begun = [e for e in m['control'].get('events', []) if e.get('type') == 'state' and e.get('state') == 'get_up']
        for first in m['control']['get_up'].get('first_seconds') or []:
            if first.get('lasted_12_s', 0.0) < 1.19:
                continue
            event = min(begun, key=lambda e: abs(e['t'] - first['t'])) if begun else None
            first = dict(first, rolled=bool(event and 'rolls' in event.get('reason', '')))
            out.append(first)
    return out


def line(name, part):
    def q(key, share):
        values = sorted(r[key] for r in part)
        return values[min(int(len(values) * share), len(values) - 1)] if values else float('nan')
    print('  %-20s %3d | 0.6 s: hand %.2f m/s (%.2f), %3.0f m/s2 (%3.0f); foot %.2f (%.2f), %3.0f (%3.0f) | 1.2 s: hand %.2f (%.2f), %3.0f (%3.0f); foot %.2f (%.2f), %3.0f (%3.0f)' % (
        name, len(part), q('hand_mps_06', 0.5), q('hand_mps_06', 0.9), q('hand_accel_06_mps2', 0.5), q('hand_accel_06_mps2', 0.9),
        q('foot_mps_06', 0.5), q('foot_mps_06', 0.9), q('foot_accel_06_mps2', 0.5), q('foot_accel_06_mps2', 0.9),
        q('hand_mps_12', 0.5), q('hand_mps_12', 0.9), q('hand_accel_12_mps2', 0.5), q('hand_accel_12_mps2', 0.9),
        q('foot_mps_12', 0.5), q('foot_mps_12', 0.9), q('foot_accel_12_mps2', 0.5), q('foot_accel_12_mps2', 0.9)))


print('median (90th percentile); the fastest, and the largest change of velocity between frames')
for label in sys.argv[1:]:
    all_rows = rows(label)
    print(label)
    line('by a clip', [r for r in all_rows if not r['rolled']])
    line('with a roll first', [r for r in all_rows if r['rolled']])
    line('all', all_rows)
