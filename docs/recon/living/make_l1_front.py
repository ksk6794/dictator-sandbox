# L1, the breath of a body on its chest (behaviour.breath_front): two films of two halves, today's breath on the left and the
# breath chosen by how the body lies on the right. One body is knocked down forward by a blow and lies half on a side, the other
# is pushed forward by two fists and lies flat. Writes under Saved\Recon\living\l1_front (nothing in the repository is written).
#   python -I docs\recon\living\make_l1_front.py
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films Saved\Recon\living\l1_front\films.json
#   python -I docs\recon\living\make_l1_front.py join
import json, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l1_front')
os.makedirs(OUT, exist_ok=True)
FILMS = os.path.join(REPO, 'Saved', 'Films')
FRONT = 'behaviour.breath_front=1'

BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}


def write(name, scenario):
    scenario = dict(scenario, name=name)
    path = os.path.join(OUT, name + '.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
    return path


blow = write('l1_front_blow', {"duration_s": 14.0, "checkpoint_interval_s": 0.0333, "body": BODY,
                               "events": [{"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, 1, 0]}]})
# The knockdowns' own shove forward (two fists through the chest at 4 m/s), the body left down.
with open(os.path.join(REPO, 'Saved', 'Matrix', 'knockdowns_by_hand', 'scenarios', 'shove_090.json'), encoding='utf-8-sig') as f:
    shove_scenario = json.load(f)
shove_scenario.pop('expect', None)
shove_scenario['duration_s'] = 14.0
shove_scenario['checkpoint_interval_s'] = 0.0333
shove = write('l1_front_shove', shove_scenario)

PAIRS = [
    # name, file, around, span, the camera: 2.4 m from where the body lies, at the height of a crouching player's eyes
    ('l1_front_blow', blow, 5.5, 8.0, '230,215,90;-10,215,12'),
    ('l1_front_shove', shove, 5.5, 8.0, '240,170,90;5,170,12'),
]
films = []
for name, path, around, span, camera in PAIRS:
    for side, tune in (('a', ''), ('b', FRONT)):
        entry = {"tag": name + '_' + side, "file": path, "around": around, "span": span, "every": 0.0444, "camera": camera, "video": True}
        if tune:
            entry["tune"] = tune
        films.append(entry)
with open(os.path.join(OUT, 'films.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2)

if 'join' in sys.argv:
    font = 'C\\:/Windows/Fonts/consola.ttf'
    draw = "drawtext=fontfile='{}':x=14:y=14:fontsize=30:fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6".format(font)
    for name, path, around, span, camera in PAIRS:
        a, b = (os.path.join(FILMS, name + '_' + side, 'film.mp4') for side in ('a', 'b'))
        target = os.path.join(OUT, name + '.mp4')
        graph = "[0:v]crop=800:720:240:0,{d}:text='СЕЙЧАС'[a];[1:v]crop=800:720:240:0,{d}:text='ПРОБА'[b];[a][b]hstack=inputs=2".format(d=draw)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', a, '-i', b, '-filter_complex', graph, '-pix_fmt', 'yuv420p', target], check=True)
        print(name, round(os.path.getsize(target) / 1024), 'KB')
else:
    print('films', len(films), '->', OUT)
