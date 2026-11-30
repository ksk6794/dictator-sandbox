# The seventh window: C25 over a suite's folder (or several): the largest command jump and the largest step of a target, with the
# scenario, the joint and the time, and the five largest of each.
#   python -I docs\recon\w7\c25_read.py <suite folder> [<suite folder> ...]
import glob, json, os, sys

for folder in sys.argv[1:]:
    rows = []
    for path in glob.glob(os.path.join(folder, '*', 'metrics.json')):
        m = json.load(open(path, encoding='utf-8-sig'))
        pose = (m.get('control') or {}).get('pose')
        if pose:
            rows.append((os.path.basename(os.path.dirname(path)), pose))
    print(folder, len(rows), 'runs')
    for key, joint, t in (('command_jump_max_nm', 'command_jump_joint', 'command_jump_t'), ('target_step_max_deg', 'target_step_joint', 'target_step_t')):
        top = sorted(rows, key=lambda r: -(r[1].get(key) or 0))[:5]
        print('  %-22s %s' % (key, '; '.join('%.0f %s %s %.2f s' % (r[1][key], r[0], r[1].get(joint), r[1].get(t) or 0) for r in top)))
