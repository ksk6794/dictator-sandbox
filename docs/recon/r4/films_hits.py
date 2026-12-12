"""Kept as the record of decision 266: balance.clip_lead_yield is deleted (decision 592), so its `list` no longer runs.
R4 after decision 248: the film of the step, one video of three pairs one after the other, each pair the same scenario today (left,
balance.clip_lead_yield 0) and with the switch (right, 1), the same camera and times.
   python -I docs/recon/r4/films_hits.py list      writes Saved/Recon/r4/hits_films.json for Tools/film.ps1 -Films
   python -I docs/recon/r4/films_hits.py join      labels and joins the six videos into Saved/Recon/r4/films/r4_hits.mp4 (ffmpeg)"""
import json
import os
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4')
WALK_CAMERA = '420,90,120;15,90,92;55'
RUN_CAMERA = '700,100,150;60,100,80;70'
# (scenario, camera, from, span, the pair's title on the frame)
PAIRS = [
    ('walk_hit_chest', WALK_CAMERA, 3.0, 6.0, '1  удар в грудь на ходу, 60 Н*с'),
    ('run_push_back', RUN_CAMERA, 3.0, 7.5, '2  толчок в спину на бегу, 60 Н*с за 0,1 с'),
    ('walk_slow_slap', WALK_CAMERA, 3.0, 6.5, '3  лёгкий шлепок по лицу на медленной ходьбе'),
]
SIDES = [('a', 'balance.clip_lead_yield=0', 'как сейчас'), ('b', 'balance.clip_lead_yield=1', 'как будет')]
FONT = 'C\\:/Windows/Fonts/arial.ttf'


def tag(name, side):
    return 'r4_hits_' + name + '_' + side


def write_list():
    films = []
    for name, camera, start, span, _ in PAIRS:
        for side, tune, _label in SIDES:
            films.append({'file': os.path.join(REPO, 'Scenarios', name + '.json'), 'tag': tag(name, side), 'around': start + 0.1, 'span': span,
                          'every': 0.033, 'camera': camera, 'tune': tune, 'video': True})
    path = os.path.join(OUT, 'hits_films.json')
    os.makedirs(OUT, exist_ok=True)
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
    for name, _camera, _start, _span, title in PAIRS:
        inputs = []
        for side, _tune, _label in SIDES:
            video = os.path.join(REPO, 'Saved', 'Films', tag(name, side), 'film.mp4')
            if not os.path.exists(video):
                sys.exit('no video: ' + video)
            inputs += ['-i', video]
        script = os.path.join(films, name + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + draw(SIDES[0][2], 14, 30) + ',' + draw(title, 58, 24) + '[a];[1:v]' + draw(SIDES[1][2], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, 'r4_hits_' + name + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair], check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_hits_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace('\\', '/') + "'\n")
    whole = os.path.join(films, 'r4_hits.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    {'list': write_list, 'join': join}[sys.argv[1]]()
