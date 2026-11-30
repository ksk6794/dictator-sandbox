# The checks that failed in a suite run under a label (Saved\Suites\<label>), beside the same scenario's last default run
# (Saved\Scenarios), for FR-66's trials (docs/recon/body70_plan.md).
#   python -I docs\recon\body70\fails.py <label> [<scenario> ...]
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
label = sys.argv[1]
root = os.path.join(REPO, 'Saved', 'Suites', label)
names = sys.argv[2:] or sorted(os.listdir(root))


def short(value):
    if isinstance(value, float):
        return '%.3g' % value
    return json.dumps(value)[:40]


for name in names:
    path = os.path.join(root, name, 'metrics.json')
    if not os.path.exists(path):
        continue
    run = json.load(open(path))
    bad = [c for c in run.get('checks', []) if not c.get('pass', True)]
    if not bad and sys.argv[2:] == []:
        continue
    old_path = os.path.join(REPO, 'Saved', 'Suites', 'body_old', name, 'metrics.json')
    old = {c['name']: c for c in json.load(open(old_path)).get('checks', [])} if os.path.exists(old_path) else {}
    print(name)
    for check in bad:
        before = old.get(check['name'], {}).get('value', '-')
        print('   %-55s %10s  (today %s; limit %s)' % (check['name'][:55], short(check.get('value')), short(before), short(check.get('limit'))))
