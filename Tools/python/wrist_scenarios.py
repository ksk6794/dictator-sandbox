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


# Passing a thing from hand to hand (the seventh item's second half): the left fist put on the bat's handle where prop_bat_two_hands_chest
# closes it beside the right (measured there: 16.5 cm on from the right fist, the same turn), turned to this hold's heading, and kept
# there ("slide" False; that scenario's later move up to the right fist was made for the bat turned end for end by the left hand, which
# effectors.hand.grab_line_sense 1 no longer does).
TWO_HANDS_RIGHT = (49.7, 76.0, 120.0)
TWO_HANDS_LEFT = (40.12, 89.41, 119.99)
TWO_HANDS_LEFT_FROM = (51.47, 83.65, 123.26)
# Where that scenario's left fist goes once closed, 8.5 cm from the right: where the bat in both fists lies as the two hands want it.
TWO_HANDS_LEFT_HELD = (44.76, 82.92, 119.99)
TWO_HANDS_YAW = 150.1


def turned(v, deg):
    c, s_ = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return [v[0] * c - v[1] * s_, v[0] * s_ + v[1] * c, v[2]]


def pass_bat(spec):
    """Right takes the bat and holds it level before the body; the left comes to the handle beside the right fist and closes; both
    hold a moment; the right opens and goes; the left carries it aside and turns it; then the same back to the right."""
    thing = THINGS["bat"]
    yaw = BAT_ROT[1] - TWO_HANDS_YAW
    at = turned([TWO_HANDS_LEFT[i] - TWO_HANDS_RIGHT[i] for i in range(3)], yaw)
    come = turned([TWO_HANDS_LEFT_FROM[i] - TWO_HANDS_LEFT[i] for i in range(3)], yaw)
    left_on = [HOLD_CM[i] + at[i] for i in range(3)]
    held = turned([TWO_HANDS_LEFT_HELD[i] - TWO_HANDS_RIGHT[i] for i in range(3)], yaw)
    left_held = [HOLD_CM[i] + held[i] for i in range(3)] if spec.get("slide", True) else list(left_on)
    left_from = [left_on[i] + come[i] * 2.0 for i in range(3)]
    right = []
    for t, p, grip in thing["hands"]["hand_right"]:
        k = {"t": t, "location_cm": list(p)}
        if grip is not None:
            k["grip"] = grip
        if t >= thing["rotation_from_s"] - 1e-9:
            k["rotation_deg"] = BAT_ROT
        right.append(k)
    t = thing["picked_s"] + 1.0
    right.append({"t": round(t, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT})
    left_wait = [HOLD_CM[0] - 60.0, HOLD_CM[1] + 40.0, 90.0]
    away_right = [HOLD_CM[0] + 30.0, HOLD_CM[1] + 10.0, 95.0]
    left = [{"t": 0.0, "location_cm": left_wait, "grip": 0, "rotation_deg": BAT_ROT},
            {"t": round(t + 0.3, 4), "location_cm": left_wait, "grip": 0, "rotation_deg": BAT_ROT},
            {"t": round(t + 1.0, 4), "location_cm": r2(left_from), "grip": 0, "rotation_deg": BAT_ROT},
            {"t": round(t + 1.5, 4), "location_cm": r2(left_on), "grip": 0, "rotation_deg": BAT_ROT},
            {"t": round(t + 1.6, 4), "location_cm": r2(left_on), "grip": 1, "rotation_deg": BAT_ROT}]
    # Closed, the left goes to where both fists agree on the bat, then both hold for spec's both_s; then the right opens and goes.
    left.append({"t": round(t + 2.4, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT})
    t_open = t + 2.4 + spec["both_s"]
    right.append({"t": round(t_open, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT, "grip": 1})
    right.append({"t": round(t_open + 0.1, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT, "grip": 0})
    right.append({"t": round(t_open + 0.6, 4), "location_cm": away_right, "rotation_deg": BAT_ROT, "grip": 0})
    # The left, alone, carries it 25 cm to its side and turns it up and back to level.
    side = [left_held[0] - 25.0, left_held[1], left_held[2]]
    tl = t_open + 0.4
    left.append({"t": round(tl, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT})
    tl += 0.8
    left.append({"t": round(tl, 4), "location_cm": r2(side), "rotation_deg": BAT_ROT})
    tl += 0.8
    left.append({"t": round(tl, 4), "location_cm": r2(side), "rotation_deg": pose("up")})
    tl += 0.6
    left.append({"t": round(tl, 4), "location_cm": r2(side), "rotation_deg": pose("up")})
    tl += 0.8
    left.append({"t": round(tl, 4), "location_cm": r2(side), "rotation_deg": BAT_ROT})
    tl += 0.6
    left.append({"t": round(tl, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT})
    left.append({"t": round(tl + 0.6, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT})
    # And back: the right comes to its place by the left fist and closes; both; the left opens and goes.
    tr = tl
    right_from = [HOLD_CM[0] + 15.0, HOLD_CM[1] + 15.0, HOLD_CM[2] + 5.0]
    right.append({"t": round(tr, 4), "location_cm": away_right, "rotation_deg": BAT_ROT, "grip": 0})
    right.append({"t": round(tr + 0.6, 4), "location_cm": right_from, "rotation_deg": BAT_ROT, "grip": 0})
    right.append({"t": round(tr + 1.1, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT, "grip": 0})
    right.append({"t": round(tr + 1.2, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT, "grip": 1})
    t_open2 = tr + 1.2 + spec["both_s"]
    left.append({"t": round(t_open2, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT, "grip": 1})
    left.append({"t": round(t_open2 + 0.1, 4), "location_cm": r2(left_held), "rotation_deg": BAT_ROT, "grip": 0})
    left.append({"t": round(t_open2 + 0.7, 4), "location_cm": r2(left_from), "rotation_deg": BAT_ROT, "grip": 0})
    left.append({"t": round(t_open2 + 1.3, 4), "location_cm": left_wait, "rotation_deg": BAT_ROT, "grip": 0})
    end = t_open2 + 2.0
    right.append({"t": round(end, 4), "location_cm": HOLD_CM, "rotation_deg": BAT_ROT})
    start_s = 3.0
    return {
        "name": spec["name"],
        "comment": spec["comment"] + " Made by Tools/python/wrist_scenarios.py; the hands scripted.",
        "duration_s": round(start_s + end + 1.0, 2),
        "body": body_block(),
        "props": [json.loads(json.dumps(thing["prop"]))],
        "camera": {"location_cm": [420, 120, 150], "look_at_cm": [0, 60, 90]},
        "events": [{"t": 0.0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"},
                   {"t": start_s, "type": "effector", "effector": "hand_right", "path": right},
                   {"t": start_s, "type": "effector", "effector": "hand_left", "path": left}],
        "expect": {"effector_grabs": 3, "effector_handle_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False,
                   "end_state": "standing", "hit_events": 0},
    }


PASSES = [
    {"name": "prop_pass_bat", "both_s": 0.5, "slide": False, "make": pass_bat,
     "comment": "The bat passed from hand to hand: the right holds it level before the body's right side, the left takes the handle beside the right fist, both hold it 0.5 s, the right lets go and goes; the left carries it aside, turns it up and back, brings it back; the right takes it again beside the left fist and the left lets go."},
]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "..", "Scenarios"))
    parser.add_argument("--only", default="")
    args = parser.parse_args()
    only = {n for n in args.only.split(",") if n}
    for spec in SCENARIOS + PASSES:
        if only and spec["name"] not in only:
            continue
        path = os.path.join(args.out, spec["name"] + ".json")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(spec.get("make", make)(spec), f, indent=2, ensure_ascii=False)
            f.write("\n")
        print("wrote", path)


if __name__ == "__main__":
    main()
