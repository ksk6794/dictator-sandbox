# Films of two halves from a list: for each pair the same scenario, camera and times rendered twice (or the left half taken
# from a film that exists), the words burnt into the picture, the halves cropped close to the body and put side by side.
#   python -I docs\recon\living\make_pairs.py <spec.json>          writes <spec>.films.json for Tools\film.ps1 -Films
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films <spec>.films.json
#   python -I docs\recon\living\make_pairs.py <spec.json> join     joins each pair into <out>\<name>.mp4
# The spec: {"out": "<folder under the repo>", "pairs": [{"name", "file" (a scenario file, under the repo or absolute),
# "file_b" (another scenario file for the right half: the same blow on another body),
# "left" (the tag of a film that exists, in place of rendering the left half), "tune_a", "tune_b", "label_a", "label_b",
# "around", "span", "every", "camera", "crop" (w:h:x:y of 1280 by 720, of each half)}]}.
import json, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS = os.path.join(REPO, 'Saved', 'Films')
spec_path = os.path.abspath(sys.argv[1])
with open(spec_path, encoding='utf-8') as f:
    spec = json.load(f)
out = os.path.join(REPO, spec['out'])
os.makedirs(out, exist_ok=True)


def under_repo(path):
    return path if os.path.isabs(path) else os.path.join(REPO, path)


films = []
for pair in spec['pairs']:
    settings = {key: pair[key] for key in ('around', 'span', 'every', 'camera') if key in pair}
    for side in ('a', 'b'):
        if side == 'a' and pair.get('left'):
            continue
        entry = dict(settings, tag=pair['name'] + '_' + side, file=under_repo(pair.get('file_' + side) or pair['file']), video=True)
        if pair.get('tune_' + side):
            entry['tune'] = pair['tune_' + side]
        films.append(entry)

if 'join' in sys.argv:
    font = 'C\\:/Windows/Fonts/consola.ttf'
    draw = "drawtext=fontfile='{}':x=14:y=14:fontsize=30:fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6".format(font)
    for pair in spec['pairs']:
        a = os.path.join(FILMS, pair.get('left') or pair['name'] + '_a', 'film.mp4')
        b = os.path.join(FILMS, pair['name'] + '_b', 'film.mp4')
        target = os.path.join(out, pair['name'] + '.mp4')
        graph = "[0:v]crop={c},{d}:text='{la}'[a];[1:v]crop={c},{d}:text='{lb}'[b];[a][b]hstack=inputs=2:shortest=1,scale=1120:-2".format(
            c=pair.get('crop', '640:720:320:0'), d=draw, la=pair.get('label_a', 'СЕЙЧАС'), lb=pair.get('label_b', 'ПРОБА'))
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', a, '-i', b, '-filter_complex', graph, '-pix_fmt', 'yuv420p', '-crf', '26', target], check=True)
        print(pair['name'], round(os.path.getsize(target) / 1024), 'KB')
else:
    listing = os.path.splitext(spec_path)[0] + '.films.json'
    with open(listing, 'w', encoding='utf-8') as f:
        json.dump(films, f, indent=2)
    print('films', len(films), 'frames', sum(int(e['span'] / e['every']) + 1 for e in films), '->', listing)
