# Window 8: the largest command jumps (C25) over every run of a set of folders, to sort the jumps over a bound into defects and jumps by design.
#   python -I docs\recon\w8\jumps_all.py <bound N*m> <folder> [<folder> ...]
import json, os, sys
bound = float(sys.argv[1])
rows = []
for root in sys.argv[2:]:
    for dirpath, dirs, files in os.walk(root):
        if 'metrics.json' not in files:
            continue
        try:
            d = json.load(open(os.path.join(dirpath, 'metrics.json'), encoding='utf-8-sig'))
            p = d['control']['pose']
        except Exception:
            continue
        j = p.get('command_jump_max_nm') or 0
        if j >= bound:
            rows.append((round(j), p.get('command_jump_joint'), round(p.get('command_jump_t') or 0, 2), round(p.get('target_jump_max_deg') or 0), p.get('target_jump_joint'),
                         round(p.get('target_jump_t') or 0, 2), os.path.relpath(dirpath, root if len(sys.argv) > 3 else '.')[-60:], d['control'].get('end_state')))
rows.sort(reverse=True)
print(len(rows), 'runs at', bound, 'N*m or more')
for r in rows[:60]:
    print('%5d %-10s %6.2f | %4d %-11s %6.2f | %s %s' % r)
