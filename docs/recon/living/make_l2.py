# L2 (the legs: the step and the stance): writes the trial scenario files that the part's sweeps and films run
# (nothing in the repository is written; the files go to Saved\Recon\living\l2\scenarios).
# The body stands at the origin, faces +y, its left is +x. An impulse's direction is the way the blow pushes.
#   python docs/recon/living/make_l2.py
import json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l2', 'scenarios')
os.makedirs(OUT, exist_ok=True)

BODY = {
    "mesh": "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_meshes": ["/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh"],
    "location_cm": [0, 0, 0],
    "control": "active",
}
FRONT, BEHIND, FROM_RIGHT, FROM_LEFT = [0, -1, 0], [0, 1, 0], [1, 0, 0], [-1, 0, 0]
EVERY_OTHER = 0.0222
names = []


def write(name, scenario):
    scenario = dict(scenario)
    scenario["name"] = name
    with open(os.path.join(OUT, name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(scenario, f, indent=2)
    names.append(name)


def blows(name, events, duration=9.0, body=None, extra=None):
    scenario = {"duration_s": duration, "checkpoint_interval_s": EVERY_OTHER, "body": body or BODY, "events": events}
    scenario.update(extra or {})
    write(name, scenario)


def impulse(t, bone, direction, ns, push_s=None):
    event = {"t": t, "type": "impulse", "body": bone, "impulse_ns": ns, "direction": direction}
    if push_s:
        event["duration_s"] = push_s
    return event


def kick(name, start, strike, reach_s=0.1282):
    # A kicking foot, as strike_kick_calf sends it: 1 m in 0.128 s, then back (the audit's kicks).
    path = [{"t": 0.0, "location_cm": start}, {"t": reach_s, "location_cm": strike}, {"t": reach_s + 0.4, "location_cm": start}]
    blows(name, [{"t": 3.0, "type": "effector", "effector": "foot_right", "path": path}], duration=10.0)


# The owner's films of the audit, as they were struck (the left halves of the pairs are Saved\Films\au_*).
blows('l2_chest_30', [impulse(3.0, 'spine_04', FRONT, 30)])
blows('l2_chest_80', [impulse(3.0, 'spine_04', FRONT, 80)])
blows('l2_back_40', [impulse(3.0, 'spine_04', BEHIND, 40)])
blows('l2_thigh_front_60', [impulse(3.0, 'thigh_l', FRONT, 60, 0.05)])
blows('l2_thigh_back_40', [impulse(3.0, 'thigh_l', BEHIND, 40, 0.05)])
blows('l2_face_20', [impulse(3.0, 'head', FRONT, 20)])
blows('l2_two_chest', [impulse(3.0, 'spine_04', FRONT, 30), impulse(3.4, 'spine_04', FRONT, 30)])
kick('l2_kick_knee_back', [12, -100, 46], [12, 2, 48])
kick('l2_kick_ankle_side', [112, 0, 14], [10, 0, 14])
kick('l2_kick_ankle_back', [12, -100, 14], [12, 4, 14])
kick('l2_kick_shin_front', [12, 100, 28], [12, -2, 30])
# The knee that gives (FR-64): a light blow from behind, a hard one, and the kick sent faster.
blows('l2_thigh_back_80', [impulse(3.0, 'thigh_l', BEHIND, 80, 0.05)], extra={"body": dict(BODY, get_up=True)}, duration=12.0)
blows('l2_thigh_back_120', [impulse(3.0, 'thigh_l', BEHIND, 120, 0.05)], extra={"body": dict(BODY, get_up=True)}, duration=12.0)
kick('l2_kick_knee_back_fast', [12, -100, 46], [12, 2, 48], reach_s=0.08)
# What must not change: the places the owner called natural as they are, and the push that is not into the upper trunk.
blows('l2_side_40', [impulse(3.0, 'spine_02', FROM_RIGHT, 40)])
blows('l2_kidney_40', [impulse(3.0, 'spine_02', BEHIND, 40)])
blows('l2_chest_10', [impulse(3.0, 'spine_04', FRONT, 10)])
blows('l2_chest_side_30', [impulse(3.0, 'spine_04', FROM_RIGHT, 30)])
blows('l2_chest_45_30', [impulse(3.0, 'spine_04', [0.7071, -0.7071, 0], 30)])

# FR-18: a hit, a push and a hold while the chosen step is made (the weight goes over 3.00 to 3.30 s, the foot is in the
# air to 3.55 s) and while the other foot follows (asked for at 3.66 s, in the air 3.99 to 4.48 s).
CHEST = impulse(3.0, 'spine_04', FRONT, 30)
blows('l2_phase_step_hit', [CHEST, impulse(3.40, 'spine_02', FROM_RIGHT, 30)])
blows('l2_phase_step_push', [CHEST, impulse(3.35, 'spine_04', FRONT, 90, 1.5)])
blows('l2_phase_follow_hit', [CHEST, impulse(3.75, 'spine_04', FROM_RIGHT, 30)])
blows('l2_phase_follow_hit_air', [CHEST, impulse(4.20, 'spine_02', FROM_RIGHT, 30)])
blows('l2_phase_follow_push', [CHEST, impulse(3.70, 'spine_04', FRONT, 90, 1.5)])
# A hand that has taken the left forearm before the blow and holds it where it took it until 7 s.
HOLD = {"t": 1.0, "type": "effector", "effector": "hand_right", "at_bone": "lowerarm_l", "path": [
    {"t": 0.0, "location_cm": [45, 10, 0], "grip": 0},
    {"t": 0.7, "location_cm": [12, 0, 0], "grip": 0},
    {"t": 1.0, "location_cm": [6, 0, 0], "grip": 0},
    {"t": 1.2, "location_cm": [6, 0, 0], "grip": 1},
    {"t": 6.0, "location_cm": [6, 0, 0], "grip": 1},
    {"t": 6.1, "location_cm": [6, 0, 0], "grip": 0},
    {"t": 6.6, "location_cm": [45, 10, 0], "grip": 0}]}
blows('l2_phase_hold', [HOLD, CHEST], duration=10.0)

# The wall (L1's fifth film): pushed sideways into a wall 75 cm away with 200 N*s, in the room of the stand.
ROOM_BODY = dict(BODY)
ROOM_BODY["location_cm"] = [-225, -120, 0]
ROOM_BODY["get_up"] = True
blows('l2_wall_side', [impulse(3.0, 'spine_04', FROM_LEFT, 200)], duration=13.0, body=ROOM_BODY,
      extra={"map": "/Game/Generated/Maps/GetUpRoom", "checkpoint_interval_s": 0.0333})

print('scenarios', len(names), '->', OUT)
