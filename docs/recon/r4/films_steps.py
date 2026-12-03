"""R4's steps every way (decision 245): the film, one video of pairs one after the other, each the same request today (left: the body's own
step of the same foot to where the clip first sets it down, docs/recon/r4/clip_steps.py --today) and led through the sample's start and stop
(right: Scenarios/step_clip_*), the same camera and times; the camera near and low, so that the feet are seen, aimed at the middle of the led
body's way.
   python -I docs/recon/r4/films_steps.py list <the led runs' folder, a sweep's runs/001>
        writes Saved/Recon/r4/steps_films.json for Tools/film.ps1 -Films (the cameras from where the led runs' pelvis went)
   python -I docs/recon/r4/films_steps.py join      labels and joins the videos into Saved/Recon/r4/films/r4_steps.mp4 (ffmpeg)"""
import json
import math
import os
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4')
TODAY = os.path.join(OUT, 'steps_today')
LEAD_AT = 3.0
SPAN = 4.0
# (the step's key, the pair's title on the frame)
PAIRS = [
    ('left_left', '1  шаг влево с левой ноги'),
    ('left_right', '2  шаг влево с правой ноги'),
    ('right_right', '3  шаг вправо с правой ноги'),
    ('right_left', '4  шаг вправо с левой ноги'),
    ('back_left', '5  шаг назад с левой ноги'),
    ('back_right', '6  шаг назад с правой ноги'),
    ('fwd_left_left', '7  шаг вперёд-влево с левой ноги'),
    ('back_right_right', '8  шаг назад-вправо с правой ноги'),
    ('left_hit', '9  шаг влево, удар в грудь слева 60 Н*с'),
]
SIDES = [('a', 'как сейчас'), ('b', 'как будет')]
FONT = 'C\\:/Windows/Fonts/arial.ttf'


def tag(key, side):
    return 'r4_steps_' + key + '_' + side


def pelvis_at(trace, t):
    best = min(trace, key=lambda cp: abs(cp['t'] - t))
    return [b for b in best['bodies'] if b['bone'] == 'pelvis'][0]['p']


def camera(run):
    """Near, from ahead of the body and to the side its way does not go, looking at the middle of the way at the hips: the whole body and its feet in the frame."""
    trace = json.load(open(os.path.join(run, 'trace.json'), encoding='utf-8-sig'))['checkpoints']
    a, b = pelvis_at(trace, LEAD_AT), pelvis_at(trace, LEAD_AT + SPAN)
    mid = [(a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0]
    way = [b[0] - a[0], b[1] - a[1]]
    size = math.hypot(*way)
    # The body faces +y. Seen from ahead (+y) when it goes to a side, from ahead and to a side when it goes back or ahead.
    if size < 1.0 or abs(way[0]) >= abs(way[1]):
        look = [0.15, 1.0]
    else:
        look = [0.8 if way[0] <= 0 else -0.8, 1.0]
    n = math.hypot(*look)
    distance = 380.0 + 0.5 * size
    at = [mid[0] + look[0] / n * distance, mid[1] + look[1] / n * distance]
    return '%.0f,%.0f,105;%.0f,%.0f,88;55' % (at[0], at[1], mid[0], mid[1])


def write_list(runs):
    films = []
    for key, _title in PAIRS:
        cam = camera(os.path.join(runs, 'step_clip_' + key))
        files = {'a': os.path.join(TODAY, 'step_today_' + key + '.json'), 'b': os.path.join(REPO, 'Scenarios', 'step_clip_' + key + '.json')}
        for side, _label in SIDES:
            films.append({'file': files[side], 'tag': tag(key, side), 'around': LEAD_AT + 0.1, 'span': SPAN, 'every': 0.033, 'camera': cam,
                          'video': True})
    path = os.path.join(OUT, 'steps_films.json')
    json.dump(films, open(path, 'w', encoding='utf-8'), indent=1)
    print(path)


def draw(text, y, size):
    # (drawtext's text with no colon, quote or backslash.)
    clean = text.replace(':', ' ').replace("'", ' ').replace('\\', ' ')
    return "drawtext=fontfile='" + FONT + "':x=14:y=" + str(y) + ':fontsize=' + str(size) + ":fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6:text='" + clean + "'"


def join():
    films = os.path.join(OUT, 'films')
    os.makedirs(films, exist_ok=True)
    pairs = []
    for key, title in PAIRS:
        inputs = []
        for side, _label in SIDES:
            video = os.path.join(REPO, 'Saved', 'Films', tag(key, side), 'film.mp4')
            if not os.path.exists(video):
                sys.exit('no video: ' + video)
            inputs += ['-i', video]
        script = os.path.join(films, 'steps_' + key + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + draw(SIDES[0][1], 14, 30) + ',' + draw(title, 58, 24) + '[a];[1:v]' + draw(SIDES[1][1], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, 'r4_steps_' + key + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair], check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_steps_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace('\\', '/') + "'\n")
    whole = os.path.join(films, 'r4_steps.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    if sys.argv[1] == 'list':
        write_list(sys.argv[2])
    else:
        join()
