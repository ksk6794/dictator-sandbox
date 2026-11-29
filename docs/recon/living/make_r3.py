# The falls the owner asked softer landings for, again with the built fall part switched on (R3's variant A, and A with the turn).
# Same scenario files, camera and times as the audit's films of today's body, so that the videos can stand side by side.
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

OUT = os.path.join(HERE, 'audit_scenarios')
A = 'fall.catch=1,fall.arm_curve=1,fall.head=1,fall.palms=1'
FALLS = [('hand', 45), ('hand', 90), ('hand', 135), ('blow', 0), ('blow', 45), ('blow', 135), ('blow', 180)]
films = []
for by, angle in FALLS:
    base = 'au_fall_{}_{:03d}'.format(by, angle)
    camera = 'front' if angle in (0, 180) else 'side'
    variants = [('A', A)]
    if by == 'blow':
        variants.append(('AT', A + ',fall.turn=1'))
    for key, tune in variants:
        films.append({"file": os.path.join(OUT, base + '.json'), "tag": 'au_r3{}_{}_{:03d}'.format(key, by, angle), "around": 3.0, "span": 4.0, "every": 0.033, "camera": camera, "video": True, "tune": tune})
with open(os.path.join(OUT, 'films_r3.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2)
print(len(films), 'films')
