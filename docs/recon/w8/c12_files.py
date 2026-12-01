# Window 8: C12 (a gesture is not taken for a blow) on the owner's recordings in the headset: each recording's scenario twice, as
# recorded and with the session's perception on (play.ps1 -Perception: perception.gaze, anticipate and guard 1, the body told what it
# sees), the graded guard as the files have it (decision 215). Writes Saved\Recon\w8\c12\<name>_seeing.json and <name>_plain.json.
import json, os, glob
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'c12')
os.makedirs(OUT, exist_ok=True)
names = sorted(os.path.basename(p) for p in glob.glob(os.path.join(REPO, 'Saved', 'Recordings', 'vr_29nov*')) + glob.glob(os.path.join(REPO, 'Saved', 'Recordings', 'l8_1dec*')))
for name in names:
    src = os.path.join(REPO, 'Saved', 'Recordings', name, name + '.json')
    if not os.path.exists(src):
        continue
    d = json.load(open(src, encoding='utf-8-sig'))
    for kind in ('plain', 'seeing'):
        e = json.loads(json.dumps(d))
        e['name'] = name + '_' + kind
        if kind == 'seeing':
            e['body']['perception'] = True
            e['events'] = list(e['events']) + [{"t": 0, "type": "console", "command": "Sandbox.Tune perception.gaze=1,perception.anticipate=1,perception.guard=1"}]
        json.dump(e, open(os.path.join(OUT, e['name'] + '.json'), 'w', encoding='utf-8'), indent=1)
print(len(names), 'recordings ->', OUT)
