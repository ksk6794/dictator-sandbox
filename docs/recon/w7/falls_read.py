# The seventh window, L5: a sweep over Saved\Recon\w7\falls (the scorecard's 24 falls and the wider set's 64), a line a setting,
# the falls grouped by their way: forward (45 to 135 degrees), to a side (0, 23, 158, 180, 203, 338), backward (225 to 315);
# each group: the head struck (0.5 m/s or more) of the falls, the fastest head, a hand or forearm first and ahead of the chest of
# those judged, the most energy gained; then the slowest rest and C25's two figures over all.
#   python -I docs\recon\w7\falls_read.py <sweep name> [<label of setting 1> ...]
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
labels = sys.argv[2:]


def way(name):
    angle = int(name.split('_')[-1] if name.startswith(('hand', 'h3', 'h4', 'h5', 'h6', 'blow')) else name.split('_')[-2])
    if 45 <= angle <= 135:
        return 'forward'
    if 225 <= angle <= 315:
        return 'backward'
    return 'side'


GROUPS = ('forward', 'side', 'backward')
print('%-14s | %s | rest, jump, step' % ('setting', ' | '.join('%-34s' % (g + ': struck, fastest, first, J') for g in GROUPS)))
for index, each in enumerate(sorted(os.listdir(runs))):
    label = labels[index] if index < len(labels) else each
    stats = {g: [0, 0, 0.0, 0, 0, 0.0] for g in GROUPS}
    rest = jump = step = 0.0
    for path in glob.glob(os.path.join(runs, each, '*', 'metrics.json')):
        name = os.path.basename(os.path.dirname(path))
        m = json.load(open(path, encoding='utf-8-sig'))
        if 'control' not in m:
            continue
        pose = m['control']['pose']
        jump = max(jump, pose['command_jump_max_nm'])
        step = max(step, pose['target_step_max_deg'])
        fall = m['control'].get('fall') or {}
        if fall.get('started_t') is None:
            continue
        s = stats[way(name)]
        s[0] += 1
        s[1] += 1 if fall.get('head_struck') else 0
        s[2] = max(s[2], fall.get('head_impact_speed_mps') or 0.0)
        if fall.get('hands_ahead_first') is not None:
            s[4] += 1
            s[3] += 1 if fall.get('hands_ahead_first') else 0
        s[5] = max(s[5], (m.get('energy') or {}).get('max_gain_j') or 0.0)
        rest = max(rest, fall.get('rest_after_s') or 0.0)
    cells = ['%2d/%2d, %.1f m/s, %2d of %2d, %3.0f J' % (s[1], s[0], s[2], s[3], s[4], s[5]) for s in (stats[g] for g in GROUPS)]
    print('%-14s | %s | %.2f s, %3.0f N*m, %3.0f deg' % (label, ' | '.join('%-34s' % c for c in cells), rest, jump, step))
