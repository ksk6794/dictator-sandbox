"""R4 after decision 267: the film of the struck step to the left made again (balance.clip_lead_drop_ready_s), one video of pairs, the
files as they are (left) and with the value (right), the same camera and times: the struck step, and the run shoved into the back (whose
dive the owner took, decision 266) to show it keeps its catch.
   python -I docs/recon/r4/films_ready.py list     writes Saved/Recon/r4/ready_films.json for Tools/film.ps1 -Films
   python -I docs/recon/r4/films_ready.py join     labels and joins the videos into Saved/Recon/r4/films/r4_ready.mp4 (ffmpeg)"""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import films_steps  # noqa: E402

REPO = films_steps.REPO
OUT = films_steps.OUT
VALUE = 'balance.clip_lead_drop_ready_s=0.3'
# (the key, the scenario, the pair's title, the camera, around, span): the struck step's camera as the steps' film had it.
PAIRS = [
    ('hit', 'step_clip_left_hit', '1  шаг влево, удар в грудь слева 60 Н*с', '131,450,105;65,9,88;55', 3.1, 4.0),
    ('run', 'run_push_back', '2  толчок в спину на бегу, 60 Н*с', '680,360,110;80,360,80;70', 4.75, 3.6),
]
SIDES = [('a', 'как сейчас', 'balance.clip_lead_drop_ready_s=0'), ('b', 'как будет', VALUE)]


def tag(key, side):
    return 'r4_ready_' + key + '_' + side


def write_list():
    films = []
    for key, name, _title, cam, around, span in PAIRS:
        for side, _label, tune in SIDES:
            films.append({'name': name, 'tag': tag(key, side), 'around': around, 'span': span, 'every': 0.033, 'camera': cam, 'video': True,
                          'tune': tune})
    path = os.path.join(OUT, 'ready_films.json')
    json.dump(films, open(path, 'w', encoding='utf-8'), indent=1)
    print(path)


def join():
    films = os.path.join(OUT, 'films')
    os.makedirs(films, exist_ok=True)
    pairs = []
    for key, _name, title, _cam, _around, _span in PAIRS:
        inputs = []
        for side, _label, _tune in SIDES:
            video = os.path.join(REPO, 'Saved', 'Films', tag(key, side), 'film.mp4')
            if not os.path.exists(video):
                sys.exit('no video: ' + video)
            inputs += ['-i', video]
        script = os.path.join(films, 'ready_' + key + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + films_steps.draw(SIDES[0][1], 14, 30) + ',' + films_steps.draw(title, 58, 24) + '[a];[1:v]' +
                         films_steps.draw(SIDES[1][1], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, 'r4_ready_' + key + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair],
                       check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_ready_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace('\\', '/') + "'\n")
    whole = os.path.join(films, 'r4_ready.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    if sys.argv[1] == 'list':
        write_list()
    else:
        join()
