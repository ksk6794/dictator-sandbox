# The seventh window, L5's films on today's body: the seven falls of 29 November (by two hands forward and between, by a blow
# of 200 N*s to a side and between; the scorecard's own scenario files in Saved\Recon\w7\falls, the blow and the hands at 3 s)
# plus, with "more", a fall backward by hand and by blow (left alone by L5: the left and the right half should look alike);
# each a film of two halves. The camera stands across the fall's way, on the side of the body's front, closer than L5's first
# films (2.2 to 2.6 m).
#   python -I docs\recon\w7\make_l5_films.py <name> "<tune of the right half>" ["<tune of the left half>"] [more]
#       writes Saved\Recon\w7\films\<name>.json for docs\recon\living\make_pairs.py
import json, math, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'w7', 'films')
os.makedirs(HERE, exist_ok=True)
name, tune_b = sys.argv[1], sys.argv[2]
tune_a = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] != 'more' else ''
FALLS = [('hand', 90), ('hand', 45), ('hand', 135), ('blow', 0), ('blow', 180), ('blow', 45), ('blow', 135)]
if 'more' in sys.argv:
    FALLS += [('hand', 270), ('blow', 270)]
pairs = []
for by, angle in FALLS:
    way = (math.cos(math.radians(angle)), math.sin(math.radians(angle)))
    across = (-way[1], way[0]) if way[0] > 0.01 else (way[1], -way[0]) if way[0] < -0.01 else (1.0, 0.0)
    if across[1] < -0.01:
        across = (-across[0], -across[1])
    along, away = (120.0, 270.0) if by == "blow" else (140.0, 280.0)
    middle = (way[0] * along, way[1] * along)
    camera = '%d,%d,110;%d,%d,45' % (middle[0] + across[0] * away, middle[1] + across[1] * away, middle[0], middle[1])
    pair = {"name": 'w7_%s_%s_%03d' % (name, by, angle), "file": 'Saved/Recon/w7/falls/%s_%03d.json' % (by, angle),
            "tune_b": tune_b, "around": 3.1, "span": 1.6, "every": 0.025, "camera": camera, "crop": "720:620:280:60"}
    if tune_a:
        pair["tune_a"] = tune_a
    pairs.append(pair)
path = os.path.join(HERE, name + '.json')
with open(path, 'w', encoding='utf-8') as f:
    json.dump({"out": 'Saved/Recon/w7/films/' + name, "pairs": pairs}, f, indent=1, ensure_ascii=False)
print(len(pairs), 'pairs ->', path)
