# L2: for the scenarios of the suite whose hashes moved when L2 was switched on, which one switch, put back to 0, gives the
# scenario its old hash again. Reads a sweep made with one set a switch (each set: that switch at 0, the files otherwise) and
# the baseline taken before.
#   python docs/recon/living/l2_which_switch.py <sweep name> <baseline name> <label of set 1> <label of set 2> ...
import json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sweep, baseline, labels = sys.argv[1], sys.argv[2], sys.argv[3:]
with open(os.path.join(REPO, 'Saved', 'Baselines', baseline, 'suite.json'), encoding='utf-8-sig') as f:
    base = json.load(f)
old = {entry['scenario']: entry['hash_bodies'] for entry in base['results']}
root = os.path.join(REPO, 'Saved', 'Sweeps', sweep, 'runs')
by = {}
for index, label in enumerate(labels, 1):
    folder = os.path.join(root, '%03d' % index)
    for scenario in sorted(os.listdir(folder)):
        path = os.path.join(folder, scenario, 'metrics.json')
        if not os.path.exists(path):
            continue
        with open(path, encoding='utf-8-sig') as f:
            now = json.load(f).get('hashes', {}).get('bodies')
        if now == old.get(scenario):
            by.setdefault(scenario, []).append(label)
for scenario in sorted(os.listdir(os.path.join(root, '001'))):
    print('%-34s %s' % (scenario, ', '.join(by.get(scenario, [])) or 'no single switch'))
