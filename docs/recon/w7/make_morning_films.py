# The seventh window's films for the owner's morning page. What was switched on is filmed as БЫЛО (the files before the window's
# switch, as tuning) and СТАЛО (the files as they are); what stays at 0 as СЕЙЧАС and ПРОБА. Two specs for make_pairs.py:
#   python -I docs\recon\w7\make_morning_films.py      writes Saved\Recon\w7\films\morning_render.json (what is rendered anew) and
#                                                      morning_join.json (every film of the page, joined with its words)
import json, math, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'w7', 'films')
os.makedirs(HERE, exist_ok=True)
BEFORE_L5 = ('fall.catch=0,fall.arm_curve=0,fall.head=0,fall.palms=0,fall.turn=0,fall.turn_side_fall=0,fall.ready=0,fall.plain_falls=0,'
             'fall.turn_head=0,fall.catch_max_torque_scale=1')
BEFORE_L6 = 'getup.start_order=0,getup.ease_s=0.6,getup.start_order_s=0.6,getup.roll_side_deg=50'
render, join = [], []
# L5: the seven falls of 29 November and two falls backward that should look alike.
FALLS = [('hand', 90), ('hand', 45), ('hand', 135), ('blow', 0), ('blow', 180), ('blow', 45), ('blow', 135), ('hand', 270), ('blow', 270)]
for by, angle in FALLS:
    way = (math.cos(math.radians(angle)), math.sin(math.radians(angle)))
    across = (-way[1], way[0]) if way[0] > 0.01 else (way[1], -way[0]) if way[0] < -0.01 else (1.0, 0.0)
    if across[1] < -0.01:
        across = (-across[0], -across[1])
    along, away = (120.0, 270.0) if by == 'blow' else (110.0, 280.0)
    middle = (way[0] * along, way[1] * along)
    camera = '%d,%d,110;%d,%d,45' % (middle[0] + across[0] * away, middle[1] + across[1] * away, middle[0], middle[1])
    pair = {"name": 'm7_l5_%s_%03d' % (by, angle), "file": 'Saved/Recon/w7/falls/%s_%03d.json' % (by, angle), "tune_a": BEFORE_L5,
            "around": 3.1, "span": 1.6, "every": 0.025, "camera": camera, "crop": "720:620:280:60", "label_a": "БЫЛО", "label_b": "СТАЛО"}
    render.append(pair)
    join.append(pair)
# L6: four get-ups (from the back, from the front, laid on the back and its left, laid on the front and its right: the last rolled before).
SPOTS = {'getup_back': ((0, -140), 5.42), 'getup_front': ((0, 170), 5.54), 'getup_laid_back_left': ((0, 90), 2.36), 'getup_laid_front_right': ((0, 90), 3.49)}
for name, ((x, y), t) in SPOTS.items():
    pair = {"name": 'm7_l6_' + name, "file": 'Scenarios/%s.json' % name, "tune_a": BEFORE_L6, "around": t, "span": 3.3, "every": 0.033,
            "camera": '%d,%d,120;%d,%d,45' % (x + 230, y - 120, x, y), "crop": "720:620:280:60", "label_a": "БЫЛО", "label_b": "СТАЛО"}
    render.append(pair)
    join.append(pair)
# Rendered already in the window: the wall brace (on), the guard (on), and the candidates at 0.
join += [
    {"name": "w7_wallside", "left": "w7_wallside_a", "file": "Scenarios/fall_hurt_wall_side.json", "label_a": "БЫЛО", "label_b": "СТАЛО",
     "crop": "640:720:320:0"},
    {"name": "w7_guard", "file": "Saved/Recon/w7/guard_hand.json", "label_a": "БЫЛО", "label_b": "СТАЛО", "crop": "640:720:320:0"},
    {"name": "w7_over03", "file": "Saved/Recon/w7/table03.json", "label_a": "БЫЛО", "label_b": "СТАЛО", "crop": "640:720:320:0"},
    {"name": "w7_ontable", "file": "Saved/Recon/w7/tab48/seed_1_getup_stand_08.json", "label_a": "БЫЛО", "label_b": "СТАЛО", "crop": "640:720:320:0"},
    {"name": "w7_rollC", "file": "Scenarios/getup_roll_right_front.json", "label_a": "СЕЙЧАС", "label_b": "ПРОБА", "crop": "640:720:320:0"},
    {"name": "w7_l4head", "file": "Scenarios/protect_hit_rising_head.json", "label_a": "СЕЙЧАС", "label_b": "ПРОБА", "crop": "640:720:320:0"},
    {"name": "w7_tablething", "file": "Saved/Recon/w7/table_side.json", "label_a": "СЕЙЧАС", "label_b": "ПРОБА", "crop": "640:720:320:0"},
]
with open(os.path.join(HERE, 'morning_render.json'), 'w', encoding='utf-8') as f:
    json.dump({"out": 'Saved/Recon/w7/films/morning', "pairs": render}, f, indent=1, ensure_ascii=False)
with open(os.path.join(HERE, 'morning_join.json'), 'w', encoding='utf-8') as f:
    json.dump({"out": 'Saved/Recon/w7/films/morning', "pairs": join}, f, indent=1, ensure_ascii=False)
print(len(render), 'to render,', len(join), 'on the page')
