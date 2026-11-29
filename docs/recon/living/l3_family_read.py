# Reads a sweep over L3's family of second blows: a line a setting with how many fell, the steps and the largest jumps.
#   python -I docs\recon\living\l3_family_read.py <sweep name> "label|label|..."
import json, glob, os, sys
labels = sys.argv[2].split('|')
for index, label in enumerate(labels, 1):
    paths = sorted(glob.glob(os.path.join('Saved', 'Sweeps', sys.argv[1], 'runs', '%03d' % index, '*', 'metrics.json')))
    runs = [(os.path.basename(os.path.dirname(p)), json.load(open(p, encoding='utf-8-sig'))) for p in paths]
    ok = [(n, m) for n, m in runs if 'control' in m]
    fell = [n for n, m in ok if 'falling' in m['control']['state_sequence']]
    belly = sum(1 for n, m in ok if m['control']['behaviour'].get('belly_holds', 0) > 0)
    print('%-10s runs %d, fell %d, steps %d, belly holds %d, largest jump %.0f N*m, target step %.0f deg; fell: %s' % (
        label, len(ok), len(fell), sum(len(m['control']['recovery_steps']) for n, m in ok), belly,
        max(m['control']['pose']['command_jump_max_nm'] for n, m in ok), max(m['control']['pose']['target_step_max_deg'] for n, m in ok),
        ' '.join(n.replace('l3_two_', '') for n in fell)))
