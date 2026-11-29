# L2 (the legs: the step and the stance): the films of two halves for the owner. The left half is the film the owner has
# seen (Saved\Films\au_* and l1_*, not rendered again), the right half the same scenario, camera and times with L2's
# switches on. Writes under Saved\Recon\living\l2 (nothing in the repository is written).
#   python -I docs\recon\living\make_l2_films.py
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films Saved\Recon\living\l2\films.json
#   python -I docs\recon\living\make_l2_films.py join
import json, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
OUT = os.path.join(HERE, 'l2')
PAIRS_OUT = os.path.join(OUT, 'pairs')
os.makedirs(PAIRS_OUT, exist_ok=True)
FILMS = os.path.join(REPO, 'Saved', 'Films')
with open(os.path.join(OUT, 'on.txt'), encoding='ascii') as f:
    ON = f.read().strip()

AUDIT = os.path.join(HERE, 'audit_scenarios')
L1 = os.path.join(HERE, 'l1_scenarios')
L2 = os.path.join(OUT, 'scenarios')
SIDE = dict(around=2.8, span=3.5, every=0.033, camera='side')

# name of the pair, the left half's film (None: rendered here too, as <name>_a), the scenario file, the film's settings,
# the crop of each half (w:h:x:y of 1280 by 720)
PAIRS = [
    ('l2_chest_30', 'au_hit_chest_30', os.path.join(AUDIT, 'au_hit_chest_30.json'), SIDE, '560:470:370:130'),
    ('l2_chest_80', 'au_hit_chest_80', os.path.join(AUDIT, 'au_hit_chest_80.json'), SIDE, '560:470:430:130'),
    ('l2_back_40', 'au_hit_back_40', os.path.join(AUDIT, 'au_hit_back_40.json'), SIDE, '560:470:300:130'),
    ('l2_thigh_front', 'au_hit_thigh_front_60', os.path.join(AUDIT, 'au_hit_thigh_front_60.json'), SIDE, '560:470:380:130'),
    ('l2_kick_knee', 'au_kick_knee_back', os.path.join(AUDIT, 'au_kick_knee_back.json'), SIDE, '560:470:270:130'),
    ('l2_kick_ankle_side', 'au_kick_ankle_side', os.path.join(AUDIT, 'au_kick_ankle_side.json'), dict(SIDE, camera='front'), '560:470:360:130'),
    ('l2_kick_ankle_back', 'au_kick_ankle_back', os.path.join(AUDIT, 'au_kick_ankle_back.json'), SIDE, '560:470:280:130'),
    ('l2_kick_shin', 'au_kick_shin_front', os.path.join(AUDIT, 'au_kick_shin_front.json'), SIDE, '560:470:440:130'),
    ('l2_two_chest', 'l1_two_chest', os.path.join(L1, 'l1_two_chest.json'), dict(SIDE, span=4.5), '560:470:440:130'),
    ('l2_face_20', 'au_hit_face_20', os.path.join(AUDIT, 'au_hit_face_20.json'), SIDE, '560:470:360:130'),
    ('l2_wall', 'l1_wall_side', os.path.join(L1, 'l1_wall_side.json'), dict(around=2.8, span=9.5, every=0.05, camera='40,215,150;-235,-40,65'), '640:720:320:0'),
    ('l2_knee_light', 'au_hit_thigh_back_40', os.path.join(AUDIT, 'au_hit_thigh_back_40.json'), SIDE, '560:470:360:130'),
    ('l2_knee_hard', None, os.path.join(L2, 'l2_thigh_back_120.json'), dict(SIDE, span=5.0, every=0.05), '700:470:150:130'),
]

films = []
for name, left, path, settings, crop in PAIRS:
    if left is None:
        films.append(dict(settings, tag=name + '_a', file=path, video=True))
    films.append(dict(settings, tag=name + '_b', file=path, video=True, tune=ON))
with open(os.path.join(OUT, 'films.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2)

if 'join' in sys.argv:
    font = 'C\\:/Windows/Fonts/consola.ttf'
    draw = "drawtext=fontfile='{}':x=14:y=14:fontsize=30:fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6".format(font)
    for name, left, path, settings, crop in PAIRS:
        a = os.path.join(FILMS, left or name + '_a', 'film.mp4')
        b = os.path.join(FILMS, name + '_b', 'film.mp4')
        target = os.path.join(PAIRS_OUT, name + '.mp4')
        graph = "[0:v]crop={c},{d}:text='СЕЙЧАС'[a];[1:v]crop={c},{d}:text='ПРОБА'[b];[a][b]hstack=inputs=2:shortest=1,scale=1120:-2".format(c=crop, d=draw)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', a, '-i', b, '-filter_complex', graph, '-pix_fmt', 'yuv420p', '-crf', '26', target], check=True)
        print(name, round(os.path.getsize(target) / 1024), 'KB')
else:
    print('films', len(films), 'frames', sum(int(e['span'] / e['every']) + 1 for e in films), '->', OUT)
