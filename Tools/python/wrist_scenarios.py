"""The scenarios of a thing turned with the wrist (item 7 of the owner's list of 8 December 2026, «кистью» by his answer): the bat
taken up as the throws take it up, carried to before the body's right side, and turned there by the hand alone: up, forward, down,
over the shoulder, a turn about its own length, and a flick, then back; slowly (`prop_wrist_bat_slow`) and fast
(`prop_wrist_bat_fast`). The hand's place stays; its turn is each pose's turn about the world's axes laid over the turn it holds the
bat with (`BAT_ROT`, the bat out toward -x). How far the hand lags its target's turn and how far the bat has turned in the hand are
`hands.csv`'s `<hand>_turn_gap_deg` and `<hand>_held_turn_deg`.

Usage: python Tools/python/wrist_scenarios.py [--out Scenarios] [--only name,name]
"""

import argparse
import json
import math
import os

from throw_scenarios import BAT_ROT, THINGS, body_block, r2

HOLD_CM = [70.0, 60.0, 115.0]


def quat_from_rotator(pitch, yaw, roll):
    """FRotator::Quaternion, the engine's formula."""
    p, y, r = (math.radians(a) * 0.5 for a in (pitch, yaw, roll))
    sp, cp, sy, cy, sr, cr = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(r), math.cos(r)
    return (cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy)


def rotator_from_quat(q):
    """FQuat::Rotator, the engine's formula, as [pitch, yaw, roll]."""
    x, y, z, w = q
    test = z * x - w * y
    yaw = math.degrees(math.atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z)))
    if test < -0.4999995:
        pitch, roll = -90.0, -yaw - 2.0 * math.degrees(math.atan2(x, w))
    elif test > 0.4999995:
        pitch, roll = 90.0, yaw - 2.0 * math.degrees(math.atan2(x, w))
    else:
        pitch = math.degrees(math.asin(2.0 * test))
        roll = math.degrees(math.atan2(-2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y)))
    roll = (roll + 180.0) % 360.0 - 180.0
    return [round(pitch, 2), round(yaw, 2), round(roll, 2)]


def mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def about(axis, deg):
    n = math.sqrt(sum(a * a for a in axis))
    s = math.sin(math.radians(deg) * 0.5)
    return (axis[0] / n * s, axis[1] / n * s, axis[2] / n * s, math.cos(math.radians(deg) * 0.5))


BASE = quat_from_rotator(*BAT_ROT)
# Each pose: a turn about the world's axes over BASE (the bat out toward -x), as (axis, degrees) turns applied one after another.
POSES = {
    "level": [],
    "up": [((0, 1, 0), 90)],
    "forward": [((0, 0, 1), -90)],
    "down": [((0, 1, 0), -80)],
    "shoulder": [((0, 1, 0), 90), ((1, 0, 0), 50)],
    "own_length": [((1, 0, 0), 90)],
    "flick": [((0, 1, 0), 40)],
}


def pose(name):
    q = BASE
    for axis, deg in POSES[name]:
        q = mul(about(axis, deg), q)
    return rotator_from_quat(q)


SEQUENCE = ["up", "level", "forward", "level", "down", "level", "shoulder", "level", "own_length", "level"]

SCENARIOS = [
    {"name": "prop_wrist_bat_slow", "move_s": 0.8, "stay_s": 0.7,
     "comment": "The bat held in the right hand before the body's right side and turned with the wrist alone, slowly (0.8 s a turn): up, level, forward, level, down, level, over the shoulder, level, a quarter about its own length, level, and two flicks."},
    {"name": "prop_wrist_bat_fast", "move_s": 0.3, "stay_s": 0.5,
     "comment": "The bat held in the right hand before the body's right side and turned with the wrist alone, fast (0.3 s a turn): up, level, forward, level, down, level, over the shoulder, level, a quarter about its own length, level, and two flicks."},
]


def make(spec):
    thing = THINGS["bat"]
    keys = []
    for t, p, grip in thing["hands"]["hand_right"]:
        k = {"t": t, "location_cm": list(p)}
        if grip is not None:
            k["grip"] = grip
        if t >= thing["rotation_from_s"] - 1e-9:
            k["rotation_deg"] = BAT_ROT
        keys.append(k)
    t = thing["picked_s"] + 1.0
    keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT})
    t += 0.6
    keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT})
    for name in SEQUENCE:
        t += spec["move_s"]
        keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": pose(name)})
        t += spec["stay_s"]
        keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": pose(name)})
    for _ in range(2):
        t += 0.15
        keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": pose("flick")})
        t += 0.15
        keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": pose("level")})
    t += 1.0
    keys.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": pose("level")})
    start_s = 3.0
    return {
        "name": spec["name"],
        "comment": spec["comment"] + " Made by Tools/python/wrist_scenarios.py; the hand scripted, its turns over the turn it holds the bat with.",
        "duration_s": round(start_s + t + 1.0, 2),
        "body": body_block(),
        "props": [json.loads(json.dumps(thing["prop"]))],
        "camera": {"location_cm": [420, 120, 150], "look_at_cm": [0, 60, 90]},
        "events": [{"t": 0.0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"},
                   {"t": start_s, "type": "effector", "effector": "hand_right", "path": keys}],
        "expect": {"effector_grabs": 1, "effector_handle_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False,
                   "end_state": "standing", "hit_events": 0},
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "..", "Scenarios"))
    parser.add_argument("--only", default="")
    args = parser.parse_args()
    only = {n for n in args.only.split(",") if n}
    for spec in SCENARIOS:
        if only and spec["name"] not in only:
            continue
        path = os.path.join(args.out, spec["name"] + ".json")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(make(spec), f, indent=2, ensure_ascii=False)
            f.write("\n")
        print("wrote", path)


if __name__ == "__main__":
    main()
