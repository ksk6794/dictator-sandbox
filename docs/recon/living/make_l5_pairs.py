# L5's films: the seven falls of 29 November (by two hands forward and between, by a blow to a side and between), each a film
# of two halves: today's body and a trial given as tuning. The camera stands across the fall's way, 3 m from the middle of
# where the body goes, on the side of its front.
#   python -I docs\recon\living\make_l5_pairs.py "<tuning of the trial>" [<name of the set>]
#       writes Saved\Recon\living\l5\<set>.json for docs\recon\living\make_pairs.py (then film.ps1 -Films, then join)
import json, math, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l5')
os.makedirs(HERE, exist_ok=True)
tune = sys.argv[1]
name = sys.argv[2] if len(sys.argv) > 2 else 'pairs'
FALLS = (('hand', 90), ('hand', 45), ('hand', 135), ('blow', 0), ('blow', 180), ('blow', 45), ('blow', 135))
pairs = []
for by, angle in FALLS:
    way = (math.cos(math.radians(angle)), math.sin(math.radians(angle)))
    # Across the way, toward the body's front (+y); straight forward, from the body's left.
    across = (-way[1], way[0]) if way[0] > 0.01 else (way[1], -way[0]) if way[0] < -0.01 else (1.0, 0.0)
    if across[1] < -0.01:
        across = (-across[0], -across[1])
    # A blow of 200 N*s throws the body some 2 m, two hands 1.5 m: the picture's middle and the camera's distance go with that.
    along, away = (125.0, 350.0) if by == 'blow' else (95.0, 300.0)
    middle = (way[0] * along, way[1] * along)
    camera = '%d,%d,120;%d,%d,70' % (middle[0] + across[0] * away, middle[1] + across[1] * away, middle[0], middle[1])
    pairs.append({"name": 'l5_%s_%s_%03d' % (name, by, angle), "file": 'Saved/Recon/living/audit_scenarios/au_fall_%s_%03d.json' % (by, angle),
                  "tune_b": tune, "around": 2.9, "span": 2.8, "every": 0.033, "camera": camera, "crop": "640:620:320:40"})
path = os.path.join(HERE, name + '.json')
with open(path, 'w', encoding='utf-8') as f:
    json.dump({"out": 'Saved/Recon/living/l5/' + name, "pairs": pairs}, f, indent=1, ensure_ascii=False)
print(len(pairs), 'pairs ->', path)
