# The seventh window, L5: every fall of a sweep over the wider set, a line a run: the energy gained and when against the fall's
# start, the head's strike, which body touched first, the hands' times, the trunk's time.
#   python -I docs\recon\w7\wide_runs.py <sweep name> <setting folder, e.g. 002> [<prefix filter>]
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs', sys.argv[2])
prefix = sys.argv[3] if len(sys.argv) > 3 else ''
print('%-36s %6s %7s %6s %6s %-14s %6s %6s %6s %5s' % ('run', 'gain J', 'gain-at', 'head', 'struck', 'first', 'hand s', 'trunk', 'ahead', 'rest'))
for path in sorted(glob.glob(os.path.join(runs, '*', 'metrics.json'))):
    name = os.path.basename(os.path.dirname(path))
    if not name.startswith(prefix):
        continue
    m = json.load(open(path, encoding='utf-8-sig'))
    fall = (m.get('control') or {}).get('fall') or {}
    if fall.get('started_t') is None:
        print('%-36s stood' % name)
        continue
    e = m.get('energy') or {}
    print('%-36s %6.1f %+7.2f %6.2f %6s %-14s %6s %6s %6s %5.2f' % (
        name, e.get('max_gain_j') or 0, (e.get('max_gain_t') or 0) - fall['started_t'], fall.get('head_impact_speed_mps') or 0,
        'yes' if fall.get('head_struck') else '-', str(fall.get('first_touch_bone')),
        '%.2f' % fall['time_to_hand_s'] if fall.get('time_to_hand_s') is not None else '-',
        '%.2f' % fall['time_to_trunk_s'] if fall.get('time_to_trunk_s') is not None else '-',
        '%.0f' % fall['hand_ahead_cm'] if fall.get('hand_ahead_cm') is not None else '-', fall.get('rest_after_s') or 0))
