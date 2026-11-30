# The seventh window, L5: the scorecard's falls of one or more reports side by side, a line a fall: the first body to touch,
# the hand's and the trunk's times, the hand ahead of the chest, the head's speed at the floor, the energy gained.
#   python -I docs\recon\w7\nat_falls.py <label> [<label> ...]      (Saved\Natural\<label>\runs)
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))


def row(label, name):
    path = os.path.join(REPO, 'Saved', 'Natural', label, 'runs', name, 'metrics.json')
    if not os.path.exists(path):
        return '-'
    m = json.load(open(path, encoding='utf-8-sig'))
    fall = (m.get('control') or {}).get('fall') or {}
    if fall.get('started_t') is None:
        return 'stood'
    return '%-11s h%s t%s a%s head %.1f%s %2.0fJ' % (
        str(fall.get('first_touch_bone'))[:11],
        '%.2f' % fall['time_to_hand_s'] if fall.get('time_to_hand_s') is not None else ' -  ',
        '%.2f' % fall['time_to_trunk_s'] if fall.get('time_to_trunk_s') is not None else ' -  ',
        '%3.0f' % fall['hand_ahead_cm'] if fall.get('hand_ahead_cm') is not None else '  -',
        fall.get('head_impact_speed_mps') or 0.0, '*' if fall.get('head_struck') else ' ', (m.get('energy') or {}).get('max_gain_j') or 0)


labels = sys.argv[1:]
names = sorted(os.listdir(os.path.join(REPO, 'Saved', 'Natural', labels[0], 'runs')))
print('%-9s | %s' % ('fall', ' | '.join('%-46s' % l for l in labels)))
for name in names:
    if not name.startswith(('blow', 'hand')):
        continue
    print('%-9s | %s' % (name, ' | '.join('%-46s' % row(l, name) for l in labels)))
