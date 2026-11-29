# L2 (FR-64): from a sweep's traces, the struck (left) leg's largest knee bend whatever it carries, when, and how far the
# pelvis sank; a line a run.   python docs/recon/living/l2_knee.py <sweep> [scenario substring]
import json, os, sys, glob, math

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
root = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
only = sys.argv[2] if len(sys.argv) > 2 else ''
for path in sorted(glob.glob(os.path.join(root, '*', '*', 'trace.json')), key=lambda p: (os.path.basename(os.path.dirname(p)), p)):
    setting = os.path.basename(os.path.dirname(os.path.dirname(path)))
    scenario = os.path.basename(os.path.dirname(path))
    if only and only not in scenario:
        continue
    with open(path, encoding='utf-8-sig') as f:
        trace = json.load(f)
    with open(os.path.join(os.path.dirname(path), 'metrics.json'), encoding='utf-8-sig') as f:
        metrics = json.load(f)
    best, at, low, z0 = 0.0, 0.0, 1e9, None
    for c in trace['checkpoints']:
        if c['t'] < 2.9:
            continue
        b = {x['bone']: x['p'] for x in c['bodies']}
        if z0 is None:
            z0 = b['pelvis'][2]
        up = [b['calf_l'][i] - b['thigh_l'][i] for i in range(3)]
        lo = [b['foot_l'][i] - b['calf_l'][i] for i in range(3)]
        cos = sum(up[i] * lo[i] for i in range(3)) / (math.sqrt(sum(v * v for v in up)) * math.sqrt(sum(v * v for v in lo)))
        bend = math.degrees(math.acos(max(-1.0, min(1.0, cos))))
        if bend > best and c['t'] < 4.5:
            best, at = bend, c['t']
        if c['t'] < 4.5:
            low = min(low, b['pelvis'][2])
    c = metrics['control']
    print('{:<26} {:<5} knee {:5.1f} deg at {:.2f} s | pelvis sank {:4.1f} cm | {} | steps {} | fell {}'.format(
        scenario, setting, best, at, z0 - low, c.get('state_sequence', ''), c.get('recovery_step_count', 0), metrics['metrics'].get('fell')))
