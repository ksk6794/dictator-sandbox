# Reads a sweep of L3's trials: a line a run with what the holds did.
#   python -I docs\recon\living\l3_read.py <sweep name> ["label|label|..."]
import json, glob, os, sys
root = os.path.join('Saved', 'Sweeps', sys.argv[1], 'runs')
labels = sys.argv[2].split('|') if len(sys.argv) > 2 else []
rows = {}
for path in sorted(glob.glob(os.path.join(root, '*', '*', 'metrics.json'))):
    parts = os.path.normpath(path).split(os.sep)
    m = json.load(open(path, encoding='utf-8-sig'))
    if 'control' not in m:
        rows.setdefault(parts[-2], []).append((parts[-3], 'ERROR ' + str(m.get('error'))[:80]))
        continue
    c = m['control']; b = c.get('behaviour', {}); pose = c.get('pose', {})
    seq = c['state_sequence'].replace('standing', 'S').replace('flinch', 'fl').replace('stagger', 'st').replace('falling', 'FALL').replace('lying', 'L').replace('get_up', 'up')
    def num(v, f='%.1f'):
        return '-' if v is None else f % v
    gaps = b.get('palm_gap_min_cm') or [None, None]
    line = '%-22s | face %s (%s) belly %s | palm gap L %s R %s | touch L %s R %s | held L %s R %s | contact L %s R %s press %s %s N | steps %d | jump %s Nm step %s deg' % (
        seq[:22], b.get('face_holds'), b.get('face_hold_hand'), b.get('belly_holds'), num(gaps[0]), num(gaps[1]),
        num((b.get('palm_touch_s') or [0, 0])[0], '%.2f'), num((b.get('palm_touch_s') or [0, 0])[1], '%.2f'),
        num((b.get('palm_held_s') or [0, 0])[0], '%.2f'), num((b.get('palm_held_s') or [0, 0])[1], '%.2f'),
        num((b.get('palm_contact_s') or [0, 0])[0], '%.2f'), num((b.get('palm_contact_s') or [0, 0])[1], '%.2f'),
        num((b.get('palm_press_max_n') or [0, 0])[0], '%.0f'), num((b.get('palm_press_max_n') or [0, 0])[1], '%.0f'), len(c.get('recovery_steps', [])),
        num(pose.get('command_jump_max_nm'), '%.0f'), num(pose.get('target_step_max_deg')))
    index = int(parts[-3]) - 1
    rows.setdefault(parts[-2], []).append((labels[index] if index < len(labels) else parts[-3], line))
for name, runs in rows.items():
    print('== ' + name)
    for label, line in runs:
        print('   %-10s %s' % (label, line))
