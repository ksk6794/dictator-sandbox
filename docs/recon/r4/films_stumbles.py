"""R4's stumbles after a shove (decision 245): the film, one video of pairs one after the other, each the same scenario today (left,
balance.clip_stumble 0) and with the body's own stumble (right, 1), the same camera and times, near enough that the feet are seen.
   python -I docs/recon/r4/films_stumbles.py list     writes Saved/Recon/r4/stumble_films.json for Tools/film.ps1 -Films
   python -I docs/recon/r4/films_stumbles.py join     labels and joins the videos into Saved/Recon/r4/films/r4_stumbles.mp4 (ffmpeg)"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import films_steps  # noqa: E402

REPO = films_steps.REPO
OUT = films_steps.OUT
# (the scenario, the pair's title, the camera: from the side of the run's way, its middle at the stumble)
PAIRS = [
    ('run_push_back_stumbles', '1  толчок в спину на бегу, 60 Н*с', '680,360,110;80,360,80;70'),
    ('run_stumble_struck', '2  то же, и через 0,6 с удар в грудь слева 60 Н*с', '680,360,110;80,360,80;70'),
]
# (Each scenario switches the stumble on by its own console event, which a film's tune does not override: the left half is a copy of it
# without the switch, Saved/Recon/r4/stumbles_today.)
SIDES = [('a', 'как сейчас'), ('b', 'как будет')]
TODAY = os.path.join(OUT, 'stumbles_today')
SWITCH = ',balance.clip_stumble=1'
AROUND = 4.75
SPAN = 3.6


def tag(key, side):
    return 'r4_stumbles_' + key + '_' + side


def write_list():
    films = []
    os.makedirs(TODAY, exist_ok=True)
    for key, _title, cam in PAIRS:
        d = json.load(open(os.path.join(REPO, 'Scenarios', key + '.json'), encoding='utf-8-sig'))
        console = next(e for e in d['events'] if e['type'] == 'console')
        if SWITCH not in console['command']:
            sys.exit('no switch in ' + key)
        console['command'] = console['command'].replace(SWITCH, '')
        today = os.path.join(TODAY, key + '.json')
        json.dump(d, open(today, 'w', encoding='utf-8'), indent=2)
        files = {'a': today, 'b': os.path.join(REPO, 'Scenarios', key + '.json')}
        for side, _label in SIDES:
            films.append({'file': files[side], 'tag': tag(key, side), 'around': AROUND, 'span': SPAN, 'every': 0.033, 'camera': cam, 'video': True})
    path = os.path.join(OUT, 'stumble_films.json')
    json.dump(films, open(path, 'w', encoding='utf-8'), indent=1)
    print(path)


def join():
    import subprocess
    films = os.path.join(OUT, 'films')
    os.makedirs(films, exist_ok=True)
    pairs = []
    for key, title, _cam in PAIRS:
        inputs = []
        for side, _label in SIDES:
            video = os.path.join(REPO, 'Saved', 'Films', tag(key, side), 'film.mp4')
            if not os.path.exists(video):
                sys.exit('no video: ' + video)
            inputs += ['-i', video]
        script = os.path.join(films, 'stumbles_' + key + '_filter.txt')
        with open(script, 'w', encoding='utf-8') as handle:
            handle.write('[0:v]' + films_steps.draw(SIDES[0][1], 14, 30) + ',' + films_steps.draw(title, 58, 24) + '[a];[1:v]' +
                         films_steps.draw(SIDES[1][1], 14, 30) + '[b];[a][b]hstack=inputs=2[v]')
        pair = os.path.join(films, 'r4_stumbles_' + key + '.mp4')
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error'] + inputs + ['-filter_complex_script', script, '-map', '[v]', '-pix_fmt', 'yuv420p', pair],
                       check=True)
        pairs.append(pair)
    listing = os.path.join(films, 'r4_stumbles_list.txt')
    with open(listing, 'w', encoding='utf-8') as handle:
        for pair in pairs:
            handle.write("file '" + pair.replace('\\', '/') + "'\n")
    whole = os.path.join(films, 'r4_stumbles.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-f', 'concat', '-safe', '0', '-i', listing, '-c', 'copy', whole], check=True)
    print(whole)


if __name__ == '__main__':
    if sys.argv[1] == 'list':
        write_list()
    else:
        join()
