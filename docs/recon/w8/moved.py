# Which scenarios of a labelled suite run have other hashes than a baseline's (window 8).
#   python -I docs\recon\w8\moved.py <baseline> <suite label>
import json, os, sys
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
base = json.load(open(os.path.join(REPO, 'Saved', 'Baselines', sys.argv[1], 'suite.json'), encoding='utf-8-sig'))
hashes = {}
for r in base['results']:
    hashes[r['scenario']] = r['hash_bodies']
moved = []
root = os.path.join(REPO, 'Saved', 'Suites', sys.argv[2])
for name in sorted(os.listdir(root)):
    f = os.path.join(root, name, 'metrics.json')
    if not os.path.exists(f):
        continue
    d = json.load(open(f, encoding='utf-8-sig'))
    if hashes.get(name) != d['hashes']['bodies']:
        moved.append(name)
print(len(moved), 'moved of', len(hashes))
print(' '.join(moved))
