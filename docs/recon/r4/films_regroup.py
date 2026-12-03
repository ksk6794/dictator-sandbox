"""R4 after decision 271: the struck step to the left with its stance closed sooner after the lead's drop, one video of pairs, the same
camera and times: on the left the values the owner saw in 270's film (balance.clip_lead_drop_ready_s 0.3, clip_lead_drop_calm_s 1.0,
clip_lead_drop_needed_s 2.0), on the right the same with balance.clip_lead_drop_regroup_wait_s 0.25 and clip_lead_drop_regroup_max_cm 32.
The film's own run, and one of the ten struck steps of Saved/Recon/r4/hitmany (the hit at 3.9 s, 60 N*s) that it changes most.
   python -I docs/recon/r4/films_regroup.py list     writes Saved/Recon/r4/regroup_films.json for Tools/film.ps1 -Films
   python -I docs/recon/r4/films_regroup.py join     labels and joins the videos into Saved/Recon/r4/films/r4_regroup.mp4 (ffmpeg)"""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import films_steps  # noqa: E402

REPO = films_steps.REPO
OUT = films_steps.OUT
BEFORE = 'balance.clip_lead_drop_ready_s=0.3,balance.clip_lead_drop_calm_s=1.0,balance.clip_lead_drop_needed_s=2.0'
AFTER = BEFORE + ',balance.clip_lead_drop_regroup_wait_s=0.25,balance.clip_lead_drop_regroup_max_cm=32'
CAMERA = '131,450,105;65,9,88;55'
# (the key, the scenario's name or file, the pair's title, around, span)
PAIRS = [
    ('hit', 'step_clip_left_hit', '1  шаг влево, удар в грудь слева 60 Н*с (как в прошлом фильме)', 3.1, 4.0),
    ('hit39', os.path.join(REPO, 'Saved', 'Recon', 'r4', 'hitmany', 'hit_39_60.json'), '2  тот же шаг, удар на 0.1 с раньше', 3.0, 4.0),
]
SIDES = [('a', 'как было в прошлом фильме', BEFORE), ('b', 'как будет', AFTER)]
PREFIX = 'r4_regroup_'


def tag(key, side):
    return PREFIX + key + '_' + side


def write_list():
    films = []
    for key, scenario, _title, around, span in PAIRS:
        for side, _label, tune in SIDES:
            film = {'tag': tag(key, side), 'around': around, 'span': span, 'every': 0.033, 'camera': CAMERA, 'video': True, 'tune': tune}
            film['file' if scenario.endswith('.json') else 'name'] = scenario
            films.append(film)
    path = os.path.join(OUT, 'regroup_films.json')
    json.dump(films, open(path, 'w', encoding='utf-8'), indent=1)
    print(path)


def join():
    films = os.path.join(OUT, 'films')
    os.makedirs(films, exist_ok=True)
    pairs = []
    for key, _scenario, title, _around, _span in PAIRS:
        inputs = []
        for side, _label, _tune in SIDES:
            video = os.path.join(REPO, 'Saved', 'Films', tag(key, side), 'film.mp4')
            if not os.path.exists(video):
                sys.exit('no video: ' + video)
            inputs += ['-i', video]
        script = os.path.join(films, 'regroup_' + key + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + films_steps.draw(SIDES[0][1], 14, 30) + ',' + films_steps.draw(title, 58, 24) + '[a];[1:v]' +
                         films_steps.draw(SIDES[1][1], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, PREFIX + key + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair],
                       check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_regroup_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace(chr(92), '/') + "'\n")
    whole = os.path.join(films, 'r4_regroup.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    if sys.argv[1] == 'list':
        write_list()
    else:
        join()
