"""R4, decision 274: the step a hit breaks off finished by the lead, weakened by the hit, through the recorded stop. One video of pairs, the
same camera and times: on the left the five values the owner saw in 272's film (balance.clip_lead_drop_ready_s 0.3, clip_lead_drop_calm_s
1.0, clip_lead_drop_needed_s 2.0, clip_lead_drop_regroup_wait_s 0.25, clip_lead_drop_regroup_max_cm 32), on the right the same with
balance.clip_lead_finish 1 and clip_lead_finish_to_stop 1. The struck step to the left, one of the ten struck steps of Saved/Recon/r4/hitmany
(the hit 0.1 s sooner), and the walk struck in the chest.
   python -I docs/recon/r4/films_finish.py list     writes Saved/Recon/r4/finish_films.json for Tools/film.ps1 -Films
   python -I docs/recon/r4/films_finish.py join     labels and joins the videos into Saved/Recon/r4/films/r4_finish.mp4 (ffmpeg)"""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import films_steps  # noqa: E402

REPO = films_steps.REPO
OUT = films_steps.OUT
BEFORE = 'balance.clip_lead_drop_ready_s=0.3,balance.clip_lead_drop_calm_s=1.0,balance.clip_lead_drop_needed_s=2.0'
BEFORE = BEFORE + ',balance.clip_lead_drop_regroup_wait_s=0.25,balance.clip_lead_drop_regroup_max_cm=32'
AFTER = BEFORE + ',balance.clip_lead_finish=1,balance.clip_lead_finish_to_stop=1'
CAMERA = '131,450,105;65,9,88;55'
# The walk's camera as decision 266's film had it.
CAMERAS = {'walk': '420,90,120;15,90,92;55'}
# (the key, the scenario's name or file, the pair's title, around, span)
PAIRS = [
    ('hit', 'step_clip_left_hit', '1  шаг влево, удар в грудь слева 60 Н*с (как в прошлом фильме)', 3.1, 4.0),
    ('hit39', os.path.join(REPO, 'Saved', 'Recon', 'r4', 'hitmany', 'hit_39_60.json'), '2  тот же шаг, удар на 0.1 с раньше', 3.0, 4.0),
    ('walk', 'walk_hit_chest', '3  ходьба вперёд, удар в грудь 60 Н*с', 3.0, 6.0),
]
SIDES = [('a', 'как было в прошлом фильме', BEFORE), ('b', 'как будет', AFTER)]
PREFIX = 'r4_finish_'


def tag(key, side):
    return PREFIX + key + '_' + side


def write_list():
    films = []
    for key, scenario, _title, around, span in PAIRS:
        for side, _label, tune in SIDES:
            film = {'tag': tag(key, side), 'around': around, 'span': span, 'every': 0.033, 'camera': CAMERAS.get(key, CAMERA), 'video': True, 'tune': tune}
            film['file' if scenario.endswith('.json') else 'name'] = scenario
            films.append(film)
    path = os.path.join(OUT, 'finish_films.json')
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
        script = os.path.join(films, 'finish_' + key + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + films_steps.draw(SIDES[0][1], 14, 30) + ',' + films_steps.draw(title, 58, 24) + '[a];[1:v]' +
                         films_steps.draw(SIDES[1][1], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, PREFIX + key + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair],
                       check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_finish_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace(chr(92), '/') + "'\n")
    whole = os.path.join(films, 'r4_finish.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    if sys.argv[1] == 'list':
        write_list()
    else:
        join()
