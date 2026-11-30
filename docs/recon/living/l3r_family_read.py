"""The rest of L3 (decision 135): the family of second blows, the palm's hold off against on, run by run of one set.

python -I docs/recon/living/l3r_family_read.py Saved/Sweeps/<name> [set]
"""
import json
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
run_set = sys.argv[2] if len(sys.argv) > 2 else '001'
runs = {}
for metrics in sorted((root / 'runs' / run_set).glob('*/metrics.json')):
    d = json.loads(metrics.read_text(encoding='utf-8'))
    c = d['control']
    name = metrics.parent.name
    base, which = name.rsplit('_', 1)
    runs.setdefault(base, {})[which] = {
        'fell': bool(d['metrics'].get('fell')), 'steps': c.get('step_count', 0), 'crossed': c.get('steps_crossed', 0),
        'cross': c.get('step_cross_max_cm', 0.0), 'jump': c.get('pose', {}).get('command_jump_max_nm', 0.0),
        'tstep': c.get('pose', {}).get('target_step_max_deg', 0.0), 'belly': c.get('behaviour', {}).get('belly_holds', 0)}
tot = {'off': {'fell': 0, 'steps': 0, 'crossed': 0}, 'on': {'fell': 0, 'steps': 0, 'crossed': 0}}
more = fewer = 0
for base, pair in sorted(runs.items()):
    if 'off' not in pair or 'on' not in pair:
        continue
    for which in ('off', 'on'):
        for k in ('fell', 'steps', 'crossed'):
            tot[which][k] += int(pair[which][k])
    a, b = pair['off'], pair['on']
    more += b['steps'] > a['steps']
    fewer += b['steps'] < a['steps']
    flag = ' <' if (b['steps'] > a['steps'] or b['crossed'] > a['crossed'] or b['fell'] > a['fell']) else ''
    print('%-40s off: %d steps, %d crossed (%5.1f)%s | on: %d steps, %d crossed (%5.1f)%s, jump %3.0f, step %4.1f%s' % (
        base, a['steps'], a['crossed'], a['cross'], ' FELL' if a['fell'] else '', b['steps'], b['crossed'], b['cross'],
        ' FELL' if b['fell'] else '', b['jump'], b['tstep'], flag))
print('off:', tot['off'], ' on:', tot['on'], ' more steps with the hold in', more, ', fewer in', fewer)
