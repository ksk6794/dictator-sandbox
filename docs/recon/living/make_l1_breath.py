# L1, the breath of a lying body: the films of two halves the owner is shown before the switch (the get-up out of a body that
# breathes; the breath under a cover), and the scenarios of the phase "lying and breathing" struck, pushed and held (FR-18).
# Writes under Saved\Recon\living\l1_breath (nothing in the repository is written).
#   python -I docs\recon\living\make_l1_breath.py [after_s]      the delay of the right halves (default 2.5)
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films Saved\Recon\living\l1_breath\films.json
#   python -I docs\recon\living\make_l1_breath.py [after_s] join  the halves side by side with their labels (ffmpeg)
import copy, json, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l1_breath')
PHASES = os.path.join(OUT, 'phases')
os.makedirs(PHASES, exist_ok=True)
FILMS = os.path.join(REPO, 'Saved', 'Films')

AFTER = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != 'join' else '2.5'
BREATH = 'behaviour.breath=1,behaviour.breath_after_s=' + AFTER


def scenario_of(name):
    with open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8-sig') as f:
        return json.load(f)


def write(folder, name, scenario):
    scenario = dict(scenario)
    scenario['name'] = name
    path = os.path.join(folder, name + '.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
    return path


# --- The films --------------------------------------------------------------------------------------------------------------
# 1. The get-up out of a body that breathes: the suite's protect_near_lying as it is (a body laid on its back, the player comes
#    to 70 cm, stands nine seconds and goes; the body watches, and gets up when the player has gone).
near = scenario_of('protect_near_lying')
near.pop('expect', None)
near['checkpoint_interval_s'] = 0.0333
near_file = write(OUT, 'l1_breath_getup', near)

# 2. The breath under a cover: protect_phase_cover_hit (the same scene, struck at 6 s from a side) with the blow as a foot's:
#    the player's kicking foot into the side of the chest, 1 m in 0.128 s and back.
cover = scenario_of('protect_phase_cover_hit')
cover.pop('expect', None)
cover['checkpoint_interval_s'] = 0.0333
cover_impulse_file = write(OUT, 'l1_breath_cover_impulse', cover)
kick = copy.deepcopy(cover)
kick['events'] = [e for e in kick['events'] if not (e['type'] == 'impulse' and e['body'] == 'spine_04')]
kick['events'].append({"t": 6.0, "type": "effector", "effector": "foot_right", "at_bone": "spine_04", "path": [
    {"t": 0.0, "location_cm": [110, -40, 14]},
    {"t": 0.05, "location_cm": [100, 0, 0]},
    {"t": 0.1782, "location_cm": [2, 0, 0]},
    {"t": 0.5782, "location_cm": [100, 0, 0]}]})
cover_kick_file = write(OUT, 'l1_breath_cover_kick', kick)

# 3. The plain get-up (getup_back: knocked down, up after the usual rest), where the breath has only just come in.
plain = scenario_of('getup_back')
plain.pop('expect', None)
plain['checkpoint_interval_s'] = 0.0333
plain_file = write(OUT, 'l1_breath_plain', plain)

# 4. The breath of a body that lies on its chest: knocked down forward and left to lie.
prone_file = write(OUT, 'l1_breath_prone', {"duration_s": 14.0, "checkpoint_interval_s": 0.0333, "body": dict(plain['body'], get_up=False),
                                            "events": [{"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, 1, 0]}]})

# The camera stands 3 m from a body laid at (0, 90) on its back, its head toward -y ('quarter' is 4.3 m away, and the breath
# moves the elbows 3 to 5 cm). Each half is then cut to its middle, where the body is.
CLOSE = '210,220,115;0,10,60'
PRONE = '230,215,90;-10,215,12'
PAIRS = [
    # name, file, around, span, camera
    # From 5 s: six seconds of lying with the player near, the player gone at 12 s, the get-up from 13.5 s, standing by 16.7 s.
    ('l1_breath_getup', near_file, 5.0, 12.5, CLOSE),
    ('l1_breath_cover_impulse', cover_impulse_file, 3.0, 9.0, CLOSE),
    ('l1_breath_cover_kick', cover_kick_file, 3.0, 9.0, CLOSE),
    ('l1_breath_plain', plain_file, 3.0, 8.0, 'side'),
    ('l1_breath_prone', prone_file, 5.5, 8.0, PRONE),
]
films = []
for name, path, around, span, camera in PAIRS:
    for side, tune in (('a', ''), ('b', BREATH)):
        entry = {"tag": name + '_' + side, "file": path, "around": around, "span": span, "every": 0.0444, "camera": camera, "video": True, "duration": around + span + 0.2}
        if tune:
            entry["tune"] = tune
        films.append(entry)
with open(os.path.join(OUT, 'films.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2)

# --- The phase "lying and breathing": a hit, a push and a hold (C26), and the breath itself -------------------------------------
BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FELLED = {"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, -1, 0]}
# The breath alone: knocked down backward, left to lie (C51: never still for a second once it breathes; C17: at rest in time).
write(PHASES, 'breath_lying', {"duration_s": 14.0, "body": BODY, "events": [FELLED]})
# Knocked down forward: the body lies on its chest, which the breath has to lift.
write(PHASES, 'breath_lying_front', {"duration_s": 14.0, "body": BODY, "events": [{"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, 1, 0]}]})
# Struck while it breathes: 15 N*s into the head from a side.
write(PHASES, 'breath_phase_hit', {"duration_s": 16.0, "body": BODY, "events": [FELLED, {"t": 9.0, "type": "impulse", "body": "head", "impulse_ns": 15, "direction": [1, 0, 0]}]})
# Pushed while it breathes: 60 N on the chest from a side for 1.5 s.
write(PHASES, 'breath_phase_push', {"duration_s": 16.0, "body": BODY, "events": [FELLED, {"t": 9.0, "type": "impulse", "body": "spine_04", "impulse_ns": 90, "direction": [1, 0, 0], "duration_s": 1.5}]})
# Held while it breathes: a hand takes the left forearm, lifts it and lets go.
write(PHASES, 'breath_phase_hold', {"duration_s": 16.0, "body": BODY, "events": [
    {"t": 0.0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"}, FELLED,
    {"t": 9.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
        {"t": 0.0, "location_cm": [60, -200, 120], "grip": 0},
        {"t": 0.7, "location_cm": [0, 0, 25], "grip": 0},
        {"t": 1.1, "location_cm": [0, 0, 7], "grip": 0},
        {"t": 1.3, "location_cm": [0, 0, 7], "grip": 1},
        {"t": 2.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.4, "location_cm": [0, 0, 50], "grip": 0},
        {"t": 3.9, "location_cm": [0, 0, 90], "grip": 0}]}]})

if 'join' in sys.argv:
    font = 'C\\:/Windows/Fonts/consola.ttf'
    draw = "drawtext=fontfile='{}':x=14:y=14:fontsize=30:fontcolor=yellow:box=1:boxcolor=black@0.6:boxborderw=6".format(font)
    for name, path, around, span, camera in PAIRS:
        a, b = (os.path.join(FILMS, name + '_' + side, 'film.mp4') for side in ('a', 'b'))
        target = os.path.join(OUT, name + '.mp4')
        cut = '' if camera == 'side' else 'crop=800:720:240:0,'
        graph = "[0:v]{c}{d}:text='СЕЙЧАС'[a];[1:v]{c}{d}:text='ПРОБА'[b];[a][b]hstack=inputs=2".format(c=cut, d=draw)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', a, '-i', b, '-filter_complex', graph, '-pix_fmt', 'yuv420p', target], check=True)
        print(name, round(os.path.getsize(target) / 1024), 'KB')
else:
    print('films', len(films), 'phases', len(os.listdir(PHASES)), 'breath:', BREATH, '->', OUT)
