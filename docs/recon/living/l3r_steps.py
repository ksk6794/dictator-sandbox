"""The rest of L3 (decision 135): every run's steps under a sweep, with how far each landed across the other foot.

python -I docs/recon/living/l3r_steps.py Saved/Sweeps/<name>
"""
import json
import pathlib
import sys

for metrics in sorted(pathlib.Path(sys.argv[1]).glob('runs/*/*/metrics.json')):
    d = json.loads(metrics.read_text(encoding='utf-8'))
    c = d['control']
    steps = [(s['foot'][-1], round(s['land_t'], 2), round(s['length_cm']), round(s.get('cross_cm', 0))) for s in c.get('steps', [])]
    b = c.get('behaviour', {})
    print(metrics.parent.parent.name, metrics.parent.name[:24].ljust(24), 'pass', d.get('pass'), 'fell', d['metrics'].get('fell'),
          'steps', c.get('step_count'), 'crossed', c.get('steps_crossed'), round(c.get('step_cross_max_cm', 0), 1),
          'palms', b.get('palm_holds'), 'states', '>'.join(e.get('to', '') for e in c.get('states', [])[:8]) if isinstance(c.get('states'), list) else '',
          steps)
