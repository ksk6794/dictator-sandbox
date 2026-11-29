# Writes the audit's temporary scenario files and the list of films (nothing in the repository is written).
# The body stands at the origin, faces +y, its left is +x. An impulse's direction is the way the blow pushes.
import json, os, copy, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

OUT = os.path.join(HERE, 'audit_scenarios')
os.makedirs(OUT, exist_ok=True)

BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
EVERY_FRAME, EVERY_OTHER, THIRTY = 0.0111, 0.0222, 0.0333

films = []
index = []


def write(name, scenario):
    scenario = dict(scenario)
    scenario["name"] = name
    path = os.path.join(OUT, name + '.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
    return path


def film(tag, group, title, note, file=None, name=None, around=2.8, span=3.5, every=0.033, camera='side', tune=None, duration=None):
    entry = {"tag": tag, "around": around, "span": span, "every": every, "camera": camera, "video": True}
    if file:
        entry["file"] = file
    if name:
        entry["name"] = name
    if tune:
        entry["tune"] = tune
    if duration:
        entry["duration"] = duration
    films.append(entry)
    index.append({"tag": tag, "group": group, "title": title, "note": note, "camera": camera, "from_s": round(around - 0.1, 2), "span_s": span, "tune": tune or ""})


def hit(tag, title, note, bone, direction, ns, camera, push_s=None, interval=EVERY_OTHER, group='hits', span=3.5):
    event = {"t": 3.0, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}
    if push_s:
        event["duration_s"] = push_s
    path = write(tag, {"duration_s": 7.0, "checkpoint_interval_s": interval, "body": BODY, "events": [event]})
    film(tag, group, title, note, file=path, camera=camera, span=span)


# --- 1. The stance -----------------------------------------------------------------------------------------------------
p = write('au_stand', {"duration_s": 13.0, "checkpoint_interval_s": THIRTY, "body": BODY, "events": []})
film('au_stand', 'stand', 'Стойка, 10 секунд', '1.1, 1.2, 1.9, 0.6', file=p, around=2.1, span=10.0, every=0.1, camera='quarter')

# --- 2. Blows by place (calibrated impulses; limbs get theirs over 0.05 s) ---------------------------------------------
hit('au_hit_face_20', 'Лицо спереди, 20 Н·с', 'C37', 'head', FRONT, 20, 'side', interval=EVERY_FRAME)
hit('au_hit_jaw_20', 'Челюсть справа, 20 Н·с', 'место: челюсть', 'head', FROM_RIGHT, 20, 'front')
hit('au_hit_nape_20', 'Затылок, 20 Н·с', 'место: затылок', 'head', BEHIND, 20, 'side')
hit('au_hit_chest_30', 'Грудь спереди, 30 Н·с', '0.3, 0.8', 'spine_04', FRONT, 30, 'side', interval=EVERY_FRAME)
hit('au_hit_chest_80', 'Грудь спереди, 80 Н·с', '0.3, 1.2, 1.6', 'spine_04', FRONT, 80, 'side', interval=EVERY_FRAME)
hit('au_hit_belly_50', 'Живот спереди, 50 Н·с', 'C38', 'spine_02', FRONT, 50, 'side')
hit('au_hit_side_40', 'Бок справа, 40 Н·с', 'место: бок', 'spine_02', FROM_RIGHT, 40, 'front')
hit('au_hit_back_40', 'Спина между лопаток, 40 Н·с', 'место: спина', 'spine_04', BEHIND, 40, 'side')
hit('au_hit_kidney_40', 'Поясница, 40 Н·с', 'место: поясница', 'spine_02', BEHIND, 40, 'side')
hit('au_hit_groin_50', 'Пах спереди, 50 Н·с', 'C38', 'pelvis', FRONT, 50, 'side')
hit('au_hit_shoulder_20', 'Левое плечо спереди, 20 Н·с за 0,05 с', '2.2', 'upperarm_l', FRONT, 20, 'quarter', push_s=0.05, interval=EVERY_FRAME)
hit('au_hit_forearm_10', 'Левое предплечье, 10 Н·с за 0,05 с', 'место: предплечье', 'lowerarm_l', FRONT, 10, 'quarter', push_s=0.05)
hit('au_hit_hand_5', 'Левая кисть, 5 Н·с за 0,05 с', 'место: кисть', 'hand_l', FRONT, 5, 'quarter', push_s=0.05)
hit('au_hit_thigh_front_60', 'Левое бедро спереди, 60 Н·с за 0,05 с', 'место: бедро', 'thigh_l', FRONT, 60, 'side', push_s=0.05)
hit('au_hit_thigh_side_60', 'Левое бедро снаружи, 60 Н·с за 0,05 с', 'место: бедро', 'thigh_l', FROM_LEFT, 60, 'front', push_s=0.05)
hit('au_hit_thigh_back_40', 'Левое бедро сзади (под колено), 40 Н·с за 0,05 с', 'место: колено сзади', 'thigh_l', BEHIND, 40, 'side', push_s=0.05)


def kick(tag, title, note, start, strike, camera):
    # A kicking foot, as strike_kick_calf sends it: 1 m in 0.128 s, then back.
    path_keys = [{"t": 0.0, "location_cm": start}, {"t": 0.1282, "location_cm": strike}, {"t": 0.5282, "location_cm": start}]
    p2 = write(tag, {"duration_s": 7.0, "checkpoint_interval_s": EVERY_OTHER, "body": BODY,
                     "events": [{"t": 3.0, "type": "effector", "effector": "foot_right", "path": path_keys}]})
    film(tag, 'hits', title, note, file=p2, camera=camera)


kick('au_kick_knee_back', 'Удар ногой под левое колено сзади', 'место: колено сзади', [12, -100, 46], [12, 2, 48], 'side')
kick('au_kick_ankle_side', 'Подсечка: удар ногой в левую лодыжку снаружи', 'C30, подсечка', [112, 0, 14], [10, 0, 14], 'front')
kick('au_kick_ankle_back', 'Подсечка: удар ногой в левую лодыжку сзади', 'C30, подсечка', [12, -100, 14], [12, 4, 14], 'side')
kick('au_kick_shin_front', 'Удар ногой в левую голень спереди', 'C30', [12, 100, 28], [12, -2, 30], 'side')

# --- 3. Falls: eight ways by a blow of 200 N*s and by two hands (the knockdowns' own scenario files) ---------------------
for by, folder, prefix, word in (('blow', 'knockdowns', 'knockdown_spine_04_{:03d}_200', 'от удара 200 Н·с'), ('hand', 'knockdowns_by_hand', 'shove_{:03d}', 'от толчка руками')):
    for angle in range(0, 360, 45):
        source = os.path.join(REPO, 'Saved', 'Matrix', folder, 'scenarios', prefix.format(angle) + '.json')
        with open(source, encoding='utf-8-sig') as f:
            scenario = json.load(f)
        scenario.pop('expect', None)
        scenario['duration_s'] = 8.0
        scenario['checkpoint_interval_s'] = EVERY_OTHER
        tag = 'au_fall_{}_{:03d}'.format(by, angle)
        path = write(tag, scenario)
        camera = 'front' if angle in (0, 180) else 'side'
        film(tag, 'falls_' + by, 'Падение {}, направление {}°'.format(word, angle), '3.2–3.5, 3.8, C14–C16, 6.2', file=path, around=3.0, span=4.0, camera=camera)

hit('au_knockdown_head_front', 'Нокдаун: 50 Н·с в лицо', '3.6', 'head', FRONT, 50, 'side', group='falls_head', span=4.0)
hit('au_knockdown_head_side', 'Нокдаун: 50 Н·с в голову справа', '3.6', 'head', FROM_RIGHT, 50, 'front', group='falls_head', span=4.0)

# --- 4. On the floor ----------------------------------------------------------------------------------------------------
p = write('au_lying_long', {"duration_s": 14.0, "checkpoint_interval_s": THIRTY, "body": BODY,
                           "events": [{"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": FRONT}]})
film('au_lying_long', 'lying', 'Лежит 10 секунд после падения назад', '6.2, 6.4, C18', file=p, around=3.0, span=10.5, every=0.1, camera='quarter')

LAID = dict(BODY)
LAID["laid_deg"] = 0
p = write('au_lying_poke', {"duration_s": 11.0, "checkpoint_interval_s": THIRTY, "body": LAID, "events": [
    {"t": 4.0, "type": "impulse", "body": "lowerarm_l", "impulse_ns": 4, "direction": [1, 0, 0.5], "duration_s": 0.05},
    {"t": 6.0, "type": "impulse", "body": "head", "impulse_ns": 6, "direction": [1, 0, 0], "duration_s": 0.05},
    {"t": 8.0, "type": "impulse", "body": "calf_r", "impulse_ns": 15, "direction": [1, 0, 0.3], "duration_s": 0.05}]})
film('au_lying_poke', 'lying', 'Лёжа: слабые касания руки (4 с), головы (6 с), голени (8 с)', '6.7', file=p, around=3.6, span=7.0, every=0.05, camera='quarter')

p = write('au_lying_lift_arm', {"duration_s": 10.0, "checkpoint_interval_s": EVERY_OTHER, "body": LAID, "events": [
    {"t": 3.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
        {"t": 0.0, "location_cm": [60, -80, 120], "grip": 0},
        {"t": 0.7, "location_cm": [0, 0, 25], "grip": 0},
        {"t": 1.1, "location_cm": [0, 0, 7], "grip": 0},
        {"t": 1.3, "location_cm": [0, 0, 7], "grip": 1},
        {"t": 2.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.3, "location_cm": [0, 0, 50], "grip": 1},
        {"t": 3.4, "location_cm": [0, 0, 50], "grip": 0},
        {"t": 3.9, "location_cm": [0, 0, 90], "grip": 0}]}]})
film('au_lying_lift_arm', 'lying', 'Лёжа: руку подняли за предплечье на 43 см и отпустили (6,4 с)', '6.5', file=p, around=3.6, span=5.5, every=0.05, camera='quarter')

film('au_lying_near', 'lying', 'Лежит, игрок подходит и стоит рядом', 'C33, 6.4', name='protect_near_lying', around=0.6, span=14.0, every=0.1, camera='quarter')

# --- 5. Getting up -------------------------------------------------------------------------------------------------------
for tag, source, title in (('au_getup_back', 'getup_back', 'Подъём после падения назад'), ('au_getup_front', 'getup_front', 'Подъём после падения вперёд'), ('au_getup_side', 'getup_left', 'Подъём после падения вбок')):
    with open(os.path.join(REPO, 'Scenarios', source + '.json'), encoding='utf-8-sig') as f:
        scenario = json.load(f)
    scenario.pop('expect', None)
    scenario['duration_s'] = 13.0
    scenario['checkpoint_interval_s'] = THIRTY
    path = write(tag, scenario)
    film(tag, 'getup', title, '4.1, 4.4–4.8, C27', file=path, around=3.0, span=9.5, every=0.05, camera='side' if source != 'getup_left' else 'front')
film('au_getup_hit', 'getup', 'Удар в голову во время подъёма', '4.9, C34', name='protect_hit_rising_head', around=3.0, span=7.0, every=0.05, camera='side')

# --- 6. Protection -------------------------------------------------------------------------------------------------------
film('au_belly_punch', 'protect', 'Удар кулаком в живот: согнулся, руки к животу', 'C38', name='strike_punch_belly_steps', around=2.8, span=5.0, camera='quarter')
film('au_belly_kick', 'protect', 'Удар ногой в живот: падает и сворачивается', 'C38', name='strike_kick_torso', around=2.8, span=6.0, every=0.05, camera='quarter')
for place in ('head', 'trunk', 'groin', 'legs'):
    film('au_cover_' + place, 'protect', 'Лёжа ударили: ' + {'head': 'голова', 'trunk': 'туловище', 'groin': 'пах', 'legs': 'нога'}[place], 'C34', name='protect_hit_lying_' + place, around=0.8, span=5.5, every=0.05, camera='quarter')
SEES = 'perception.gaze=1,perception.anticipate=1,perception.guard=1'
film('au_guard_hover', 'protect', 'Рука зависла у лица (взгляд, предвидение и защита включены)', 'C36, 5.2', name='perceive_hand_hover', around=0.8, span=5.0, camera='quarter', tune=SEES)
film('au_guard_fast', 'protect', 'Быстрая рука к лицу (взгляд, предвидение и защита включены)', 'C11, 5.1', name='perceive_hand_front', around=2.8, span=3.0, camera='quarter', tune=SEES)

with open(os.path.join(OUT, 'films.json'), 'w', encoding='utf-8') as f:
    json.dump(films, f, indent=2, ensure_ascii=False)
with open(os.path.join(OUT, 'index.json'), 'w', encoding='utf-8') as f:
    json.dump(index, f, indent=2, ensure_ascii=False)
frames = sum(int(e['span'] / e['every']) + 1 for e in films)
print('films', len(films), 'frames', frames, '->', OUT)
