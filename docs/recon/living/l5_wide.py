# L5: a sweep over the wider set of falls (shoves by two hands at 3 to 6 m/s, blows of 150 to 300 N*s; Saved\Recon\living\l5\wide),
# a line a setting, in three groups of falls: in how many the head struck the floor, the fastest head, in how many a hand or
# forearm came first and ahead of the chest, the most energy gained, the slowest rest, C25's two figures.
#   python -I docs\recon\living\l5_wide.py <sweep name> [<label of set 1> ...]
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
labels = sys.argv[2:]
GROUPS = (('shoves 3-4 m/s', ('h3_', 'h4_')), ('shoves 5-6 m/s', ('h5_', 'h6_')), ('blows 150-300', ('b_', 'b200_')))
print('%-30s | %s' % ('setting', ' | '.join('%-44s' % (g[0] + ': struck/falls, fastest, first, J') for g in GROUPS)) + ' | rest, jump, step')
for index, each in enumerate(sorted(os.listdir(runs))):
    label = labels[index] if index < len(labels) else 'set ' + each
    cells = []
    rest = jump = step = 0.0
    for _, prefixes in GROUPS:
        falls = struck = ahead = judged = 0
        fastest = gain = 0.0
        for path in glob.glob(os.path.join(runs, each, '*', 'metrics.json')):
            if not os.path.basename(os.path.dirname(path)).startswith(prefixes):
                continue
            m = json.load(open(path, encoding='utf-8-sig'))
            if 'control' not in m:
                continue
            fall = m['control'].get('fall') or {}
            pose = m['control']['pose']
            jump = max(jump, pose['command_jump_max_nm'])
            step = max(step, pose['target_step_max_deg'])
            if fall.get('started_t') is None:
                continue
            falls += 1
            struck += 1 if fall.get('head_struck') else 0
            fastest = max(fastest, fall.get('head_impact_speed_mps') or 0.0)
            if fall.get('hands_ahead_first') is not None:
                judged += 1
                ahead += 1 if fall.get('hands_ahead_first') else 0
            gain = max(gain, (m.get('energy') or {}).get('max_gain_j') or 0.0)
            rest = max(rest, fall.get('rest_after_s') or 0.0)
        cells.append('%2d/%2d, %.1f m/s, %2d of %2d, %3.0f J' % (struck, falls, fastest, ahead, judged, gain))
    print('%-30s | %s | %.2f s, %3.0f N*m, %3.0f deg' % (label, ' | '.join('%-44s' % c for c in cells), rest, jump, step))
