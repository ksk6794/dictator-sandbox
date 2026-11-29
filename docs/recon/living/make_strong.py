# A try by tuning alone (no code): the built catch with arms eight times as stiff while they reach, the elbows more bent,
# and (second variant) the fall called earlier, so that the reach begins sooner. Same files, camera and times as before.
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

OUT = os.path.join(HERE, 'audit_scenarios')
A = 'fall.catch=1,fall.arm_curve=1,fall.head=1,fall.palms=1'
STRONG = A + ',fall.arm_far_stiffness=8,fall.arm_brace_stiffness=8,fall.arm_touch_stiffness=3,fall.catch_reach=0.75,fall.catch_max_torque_scale=1.5,fall.catch_blend_s=0.08'
EARLY = STRONG + ',thresholds.fall_tilt_deg=20'
films = []
for by, angle in (('hand', 90), ('hand', 45), ('blow', 0)):
    base = 'au_fall_{}_{:03d}'.format(by, angle)
    camera = 'front' if angle in (0, 180) else 'side'
    for key, tune in (('S', STRONG), ('E', EARLY)):
        films.append({"file": os.path.join(OUT, base + '.json'), "tag": 'au_r3{}_{}_{:03d}'.format(key, by, angle), "around": 3.0, "span": 4.0, "every": 0.033, "camera": camera, "video": True, "tune": tune})
with open(os.path.join(OUT, 'films_strong.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2)
print(len(films), 'films')
