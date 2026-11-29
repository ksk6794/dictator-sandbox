# L2: reads the runs of a sweep (Saved\Sweeps\<name>\runs\<setting>\<scenario>\metrics.json) and prints, a line a run, what
# C45 and C46 ask of the legs: the states, the controller's steps (c chosen, f follow, r regroup), where the feet ended,
# the stance at the end, the knee that carried, the largest command jump and the muscles' energy.
#   python docs/recon/living/l2_read.py <sweep name> [scenario substring]
import json, os, sys, glob

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
name = sys.argv[1]
only = sys.argv[2] if len(sys.argv) > 2 else ''
root = os.path.join(REPO, 'Saved', 'Sweeps', name, 'runs')
rows = []
for path in sorted(glob.glob(os.path.join(root, '*', '*', 'metrics.json'))):
    setting = os.path.basename(os.path.dirname(os.path.dirname(path)))
    scenario = os.path.basename(os.path.dirname(path))
    if only and only not in scenario:
        continue
    with open(path, encoding='utf-8-sig') as f:
        m = json.load(f)
    c = m.get('control', {})
    steps = []
    for s in c.get('recovery_steps', []):
        kind = 'f' if s.get('follow') else 'r' if s.get('regroup') else 'c' if s.get('chosen') else ''
        steps.append('{}{}{:.0f}@{:.2f}'.format(s['foot'][-1], kind, s['landed_length_cm'], s['start_t']))
    st = c.get('stance', {})
    travel = st.get('feet_travel_xy_cm', [0, 0])
    pelvis = st.get('pelvis_travel_xy_cm', [0, 0])
    rows.append((scenario, setting, c.get('state_sequence', '').replace('standing', 'S').replace('stagger', 'st').replace('flinch', 'fl').replace('falling', 'FALL').replace('lying', 'L').replace('get_up', 'up'),
                 ' '.join(steps), 'feet ({:.0f},{:.0f}) pelvis ({:.0f},{:.0f})'.format(travel[0], travel[1], pelvis[0], pelvis[1]),
                 'apart {:+.1f} fore {:+.1f}'.format(st.get('feet_apart_cm', 0) - st.get('feet_apart_stance_cm', 0), st.get('feet_fore_aft_cm', 0)),
                 'knee {:.0f}'.format(st.get('support_knee_max_deg', 0)),
                 'jump {:.0f}'.format(c.get('pose', {}).get('command_jump_max_nm', 0)),
                 'gain {:.1f}'.format(m.get('energy', {}).get('max_gain_j', 0) or 0),
                 'hash ' + m.get('hashes', {}).get('bodies', '')[:8]))
rows.sort()
last = None
for row in rows:
    if row[0] != last:
        print('== ' + row[0])
        last = row[0]
    print('   {:<10} {}'.format(row[1][:10], ' | '.join(row[2:])))
