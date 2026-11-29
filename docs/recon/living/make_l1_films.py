# L1, step 0 (decision 108): the films of the audit's rows that were closed without the owner's look: a fall onto the table and
# onto the chair, a fall at a wall, an awkward lie, two blows one after the other. Writes temporary scenario files and the list
# of films under Saved\Recon\living\l1_scenarios (nothing in the repository is written).
#   python -I docs\recon\living\make_l1_films.py
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films Saved\Recon\living\l1_scenarios\films.json
# The body faces +y and its left is +x. The room (Specs/rooms/getup_room.json) is 600 by 500 cm, the table at the origin (120 by
# 70, its top at 75 cm), the chair at (0, 50) with its back toward +y. An impulse's direction is the way the blow pushes.
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l1_scenarios')
os.makedirs(OUT, exist_ok=True)

ROOM = "/Game/Generated/Maps/GetUpRoom"
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
EVERY_OTHER, THIRTY = 0.0222, 0.0333

films = []
index = []


def body(at=(0, 0), get_up=False, laid=None):
    b = {
        "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
        "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
        "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
        "location_cm": [at[0], at[1], 0],
        "control": "active",
    }
    if get_up:
        b["get_up"] = True
    if laid is not None:
        b["laid_deg"] = laid
    return b


def write(name, scenario):
    scenario = dict(scenario)
    scenario["name"] = name
    path = os.path.join(OUT, name + '.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
    return path


def film(tag, group, title, path, camera, around=2.8, span=4.5, every=0.033):
    films.append({"tag": tag, "file": path, "around": around, "span": span, "every": every, "camera": camera, "video": True})
    index.append({"tag": tag, "group": group, "title": title, "camera": camera, "from_s": round(around - 0.1, 2), "span_s": span})


def blow(bone, direction, ns, t=3.0, push_s=None):
    event = {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}
    if push_s:
        event["duration_s"] = push_s
    return event


def view(eye, at):
    return '{},{},{};{},{},{}'.format(eye[0], eye[1], eye[2], at[0], at[1], at[2])


# --- Falls at the furniture and at a wall: each as it goes in a session (the body gets up) and with the body left where it fell.
FALLS = [
    # tag, title, where the body stands, the blow, the camera
    ('l1_table_forward', 'Падение вперёд на стол', (0, -105), blow('spine_04', BEHIND, 200), view((265, -215, 135), (0, -45, 65))),
    ('l1_table_side', 'Падение вбок на стол', (-130, 0), blow('spine_04', FROM_RIGHT, 200), view((-95, 240, 135), (-90, 0, 65))),
    ('l1_chair_back', 'Падение назад на стул', (0, 150), blow('spine_04', FRONT, 200), view((270, 215, 135), (0, 105, 65))),
    ('l1_chair_side', 'Падение вбок на стул', (95, 62), blow('spine_04', FROM_LEFT, 200), view((80, 240, 135), (55, 60, 60))),
    ('l1_wall_back', 'Падение назад у стены', (-170, -175), blow('spine_04', FRONT, 200), view((150, -140, 130), (-170, -205, 75))),
    ('l1_wall_side', 'Падение вбок у стены', (-225, -120), blow('spine_04', FROM_LEFT, 200), view((40, 215, 150), (-235, -40, 65))),
    ('l1_wall_forward', 'Падение вперёд у стены', (180, 175), blow('spine_04', BEHIND, 200), view((-130, 150, 130), (180, 205, 75))),
]
for tag, title, at, event, camera in FALLS:
    p = write(tag, {"duration_s": 13.0, "checkpoint_interval_s": THIRTY, "map": ROOM, "body": body(at, get_up=True), "events": [event]})
    film(tag, 'furniture', title, p, camera, span=9.5, every=0.05)
    p = write(tag + '_stays', {"duration_s": 10.0, "checkpoint_interval_s": THIRTY, "map": ROOM, "body": body(at), "events": [event]})
    film(tag + '_stays', 'lie', title + ' (тело остаётся лежать)', p, camera, span=7.0, every=0.05)

# --- An awkward lie: candidates, chosen by the look. A laid body lies along -y from the spawn point: the camera stands nearer than
# 'quarter' does, which is 4.2 m from a point at chest height.
LYING = view((230, 120, 120), (0, -80, 10))
# Over a box that stands behind the body (prop_fall_on_box's scene).
p = write('l1_lie_box', {"duration_s": 11.0, "checkpoint_interval_s": THIRTY, "body": body(),
                         "props": [{"name": "box", "size_cm": [40, 40, 45], "mass_kg": 20, "location_cm": [0, -75, 22.5]}],
                         "events": [blow('spine_04', FRONT, 200)]})
film('l1_lie_box', 'lie', 'Упал спиной на ящик и лежит', p, view((330, -330, 150), (0, -80, 40)), span=8.0, every=0.05)

# On its back, a hand takes the left forearm, carries it across the chest to the floor on the other side and lets go.
p = write('l1_lie_arm_across', {"duration_s": 12.0, "checkpoint_interval_s": THIRTY, "body": body(laid=0), "events": [
    {"t": 3.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
        {"t": 0.0, "location_cm": [60, -80, 120], "grip": 0},
        {"t": 0.7, "location_cm": [0, 0, 25], "grip": 0},
        {"t": 1.1, "location_cm": [0, 0, 7], "grip": 0},
        {"t": 1.3, "location_cm": [0, 0, 7], "grip": 1},
        {"t": 2.0, "location_cm": [-35, 0, 35], "grip": 1},
        {"t": 2.7, "location_cm": [-75, 0, 8], "grip": 1},
        {"t": 3.2, "location_cm": [-75, 0, 8], "grip": 1},
        {"t": 3.3, "location_cm": [-75, 0, 8], "grip": 0},
        {"t": 3.8, "location_cm": [-75, -40, 90], "grip": 0}]}]})
film('l1_lie_arm_across', 'lie', 'Лежит на спине: руку перенесли через грудь на другую сторону и отпустили (6,3 с)', p, LYING, around=3.6, span=8.0, every=0.05)

# On its back, a hand takes the left shin, carries the leg across the other and lets go.
p = write('l1_lie_leg_across', {"duration_s": 12.0, "checkpoint_interval_s": THIRTY, "body": body(laid=0), "events": [
    {"t": 3.0, "type": "effector", "effector": "hand_right", "at_bone": "calf_l", "path": [
        {"t": 0.0, "location_cm": [60, 80, 120], "grip": 0},
        {"t": 0.7, "location_cm": [0, 0, 25], "grip": 0},
        {"t": 1.1, "location_cm": [0, 0, 6], "grip": 0},
        {"t": 1.3, "location_cm": [0, 0, 6], "grip": 1},
        {"t": 2.0, "location_cm": [-30, 0, 30], "grip": 1},
        {"t": 2.7, "location_cm": [-65, 0, 12], "grip": 1},
        {"t": 3.2, "location_cm": [-65, 0, 12], "grip": 1},
        {"t": 3.3, "location_cm": [-65, 0, 12], "grip": 0},
        {"t": 3.8, "location_cm": [-65, 40, 90], "grip": 0}]}]})
film('l1_lie_leg_across', 'lie', 'Лежит на спине: ногу перенесли через другую и отпустили (6,3 с)', p, LYING, around=3.6, span=8.0, every=0.05)

# On its side, left where it is put.
for deg, word in ((90, 'правом'), (-90, 'левом')):
    tag = 'l1_lie_side_{}'.format('r' if deg > 0 else 'l')
    p = write(tag, {"duration_s": 9.0, "checkpoint_interval_s": THIRTY, "body": body(laid=deg), "events": []})
    film(tag, 'lie', 'Положили на {} бок'.format(word), p, 'quarter', around=0.1, span=8.0, every=0.05)

# --- Two blows one after the other.
p = write('l1_two_chest', {"duration_s": 8.0, "checkpoint_interval_s": EVERY_OTHER, "body": body(),
                           "events": [blow('spine_04', FRONT, 30, 3.0), blow('spine_04', FRONT, 30, 3.4)]})
film('l1_two_chest', 'two', 'Два удара в грудь по 30 Н·с с промежутком 0,4 с', p, 'side')
p = write('l1_face_belly', {"duration_s": 8.0, "checkpoint_interval_s": EVERY_OTHER, "body": body(),
                            "events": [blow('head', FRONT, 20, 3.0), blow('spine_02', FRONT, 50, 3.6)]})
film('l1_face_belly', 'two', 'Удар в лицо 20 Н·с, через 0,6 с удар в живот 50 Н·с', p, 'side', span=5.0)
p = write('l1_three_head', {"duration_s": 8.0, "checkpoint_interval_s": EVERY_OTHER, "body": body(),
                            "events": [blow('head', FRONT, 15, 3.0), blow('head', FRONT, 15, 3.3), blow('head', FRONT, 15, 3.6)]})
film('l1_three_head', 'two', 'Три удара в лицо по 15 Н·с с промежутком 0,3 с', p, 'side', span=5.0)
p = write('l1_chest_side', {"duration_s": 8.0, "checkpoint_interval_s": EVERY_OTHER, "body": body(),
                            "events": [blow('spine_04', FRONT, 40, 3.0), blow('spine_04', FROM_RIGHT, 40, 3.5)]})
film('l1_chest_side', 'two', 'Удар в грудь спереди 40 Н·с, через 0,5 с удар в грудь справа 40 Н·с', p, 'quarter', span=5.0)

with open(os.path.join(OUT, 'films.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2, ensure_ascii=False)
with open(os.path.join(OUT, 'index.json'), 'w', encoding='utf-8') as f:
    json.dump(index, f, indent=2, ensure_ascii=False)
frames = sum(int(e['span'] / e['every']) + 1 for e in films)
print('films', len(films), 'frames', frames, '->', OUT)
