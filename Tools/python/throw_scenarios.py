"""The scenarios of thrown things (item 4 of the owner's list of 8 December 2026): a light box, the bat and a heavy box, thrown
slowly and fast at the standing body's chest and head, onto the floor and onto the table of the room; and (item 6) things thrown onto
the floor and taken up again where they came to lie (`prop_retake_*`).

Each throw is a hand's path, scripted: the thing taken up as the scenarios that lift it take it up, carried to where the throw
begins, held there a moment, then driven along a straight line with an even acceleration to the point of release at the speed of
the throw, the grip opened there, and the hand slowed to rest past it. The line points where a thing let go at that point with that
speed would fly to the target (a ballistic aim, the lower of the two ways); the thing then flies as the hand gave it, so what it
meets is measured (`props[].thrown_*`, `world_*` in metrics.json), not assumed. `aim_fix_cm` moves a throw's target by what a first
run showed it missed by.

Usage: python Tools/python/throw_scenarios.py [--out Scenarios] [--only name,name] [--fixes aims.json]
"""

import argparse
import json
import math
import os

G_CMS2 = 980.665
FRAME_S = 1.0 / 90.0
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

# Where the standing body's chest and head are faced from the front (spawned at the origin, facing +y; stand_npc's bodies).
CHEST = (0.0, 14.0, 120.0)
HEAD = (3.0, 14.0, 157.0)
# For a thin thing, a point inside: the bat's middle aimed at the surface passed the chest by a hair (its middle 1.6 cm from it).
CHEST_IN = (0.0, 5.0, 120.0)
HEAD_IN = (3.0, 7.0, 157.0)

BAT_ROT = [-62.4, -179.9, -0.1]

# What the boxes are made of (item 5, the bounce and the roll; used with tools.props.surface 1): bounce_scenarios.py's.
CARDBOARD = {"restitution": 0.1}
CRATE_WOOD = {"restitution": 0.0}


def body_block(location=None):
    """The body every prop scenario has (prop_throw_box's), at the origin unless given."""
    with open(os.path.join(REPO, "Scenarios", "prop_throw_box.json"), encoding="utf-8") as f:
        body = json.load(f)["body"]
    if location is not None:
        body["location_cm"] = list(location)
    return body


def aim(release, target, speed_cms):
    """The unit direction a thing let go at `release` with `speed_cms` must leave along to come down on `target` (the lower way)."""
    dx, dy = target[0] - release[0], target[1] - release[1]
    d = math.hypot(dx, dy)
    h = target[2] - release[2]
    a = G_CMS2 * d * d / (2.0 * speed_cms * speed_cms)
    disc = d * d - 4.0 * a * (a + h)
    if disc < 0.0:
        raise ValueError("a throw of %.1f m/s does not reach from %s to %s" % (speed_cms / 100.0, release, target))
    tan = (d - math.sqrt(disc)) / (2.0 * a)
    pitch = math.atan(tan)
    ux, uy = dx / d, dy / d
    return (math.cos(pitch) * ux, math.cos(pitch) * uy, math.sin(pitch))


def r2(v):
    return [round(x, 2) for x in v]


def throw_keys(t0, release, direction, speed_cms, accel_s, offset=(0.0, 0.0, 0.0), rotation=None, hold_s=0.4, aside=None, brake_s=0.0):
    """A hand's keys from t0: at the throw's start, held for hold_s, driven evenly up to `release` at `speed_cms` over accel_s,
    the grip opened there, followed through and away. `offset` puts this hand beside the throw's line (two hands). With brake_s
    the hand, still closed, slows from there to BRAKE_TO of the throw's speed over brake_s before it opens: a long thing held at
    its end goes on ahead of the slowing hand, as a bat leaves a person's hand, and is let go once it does (pushed and let go at
    the top speed, the bat's knob, in front of the fist, was met by the open hand)."""
    reach = speed_cms * accel_s * 0.5
    start = [release[i] - direction[i] * reach + offset[i] for i in range(3)]
    rel = [release[i] + offset[i] for i in range(3)]

    def key(t, p, grip=None):
        k = {"t": round(t, 4), "location_cm": r2(p)}
        if rotation is not None:
            k["rotation_deg"] = rotation
        if grip is not None:
            k["grip"] = grip
        return k

    keys = [key(t0, start), key(t0 + hold_s, start)]
    steps = max(4, int(math.ceil(accel_s / (2.0 * FRAME_S))))
    accel = speed_cms / accel_s
    begin = t0 + hold_s
    for n in range(1, steps + 1):
        t = accel_s * n / steps
        s = 0.5 * accel * t * t
        keys.append(key(begin + t, [start[i] + direction[i] * s for i in range(3)], 1 if n == steps else None))
    t_release = begin + accel_s
    if brake_s > 0.0:
        # Still closed: the last key's grip 1 moves to the brake's end.
        del keys[-1]["grip"]
        steps = max(2, int(math.ceil(brake_s / FRAME_S)))
        slow = speed_cms * (1.0 - BRAKE_TO) / brake_s
        for n in range(1, steps + 1):
            t = brake_s * n / steps
            s_cm = speed_cms * t - 0.5 * slow * t * t
            keys.append(key(t_release + t, [rel[i] + direction[i] * s_cm for i in range(3)], 1 if n == steps else None))
        rel = keys[-1]["location_cm"]
        t_release += brake_s
        speed_cms *= BRAKE_TO
    # The grip opens over one frame at the point of release, the hand going on at its speed; then it follows through
    # over the floor's way of the throw and up, never down (a throw at the floor or the table would put the hand into it),
    # for follow_cm, and draws back.
    keys.append(key(t_release + FRAME_S, [rel[i] + direction[i] * speed_cms * FRAME_S for i in range(3)], 0))
    # Short and rising steeply, two hands parting, out of the thing's way: an open hand left on top of a thing that turns as it
    # leaves is inside it, one that stops in its way slows it in the air (the heavy box's first runs lost half its speed so), and
    # one that goes on at the throw's speed overtakes a turning bat (its middle leaves at 0.75 of the hand's speed) and goes
    # through its knob.
    # A long thing pushed along a line trails its hand (the bat's middle behind it and out to one side), so the hand leaves the
    # line sideways, away from the side the thing stands out to (`aside`, the way from the hand to the thing's middle as it is
    # held), and up, and does not go on along it: going toward that side it struck the bat it had just let go of.
    flat = math.hypot(direction[0], direction[1])
    follow = (0.5 * direction[0] / flat, 0.5 * direction[1] / flat, 1.0) if flat > 1e-6 else (0.0, 0.0, 1.0)
    side = math.hypot(offset[0], offset[1])
    if side > 1e-6:
        follow = (follow[0] + 0.8 * offset[0] / side, follow[1] + 0.8 * offset[1] / side, follow[2])
    elif aside is not None:
        # The thing's side across the throw: away from it.
        along = sum(aside[i] * direction[i] for i in range(3))
        across = [aside[i] - along * direction[i] for i in range(3)]
        size = math.hypot(across[0], across[1])
        follow = (-across[0] / size, -across[1] / size, 0.8) if size > 0.3 else (0.0, 0.0, 1.0)
    norm = math.sqrt(sum(x * x for x in follow))
    follow = tuple(x / norm for x in follow)
    follow_cm = 20.0
    stop_s = 2.0 * follow_cm / speed_cms
    first = keys[-1]["location_cm"]
    steps = 6
    for n in range(1, steps + 1):
        t = stop_s * n / steps
        s = speed_cms * t - 0.5 * (speed_cms / stop_s) * t * t
        keys.append(key(t_release + FRAME_S + t, [first[i] + follow[i] * s for i in range(3)], 0))
    end = keys[-1]["location_cm"]
    keys.append(key(t_release + FRAME_S + stop_s + 0.8, [end[0] - follow[0] * 30.0, end[1] - follow[1] * 30.0, end[2] + 30.0], 0))
    return keys, t_release


# What of the throw's speed a braking hand is down to when it lets go (throw_keys' brake_s).
BRAKE_TO = 0.6


def rotator_to_quat(pyr):
    """Unreal's FRotator::Quaternion: [pitch, yaw, roll] in degrees to (x, y, z, w)."""
    p, y, r = (math.radians(v) * 0.5 for v in pyr)
    sp, cp, sy, cy, sr, cr = math.sin(p), math.cos(p), math.sin(y), math.cos(y), math.sin(r), math.cos(r)
    return (cr * sp * sy - sr * cp * cy, -cr * sp * cy - sr * cp * sy, cr * cp * sy - sr * sp * cy, cr * cp * cy + sr * sp * sy)


def quat_to_rotator(q):
    """Unreal's FQuat::Rotator, away from its poles: (x, y, z, w) to [pitch, yaw, roll] in degrees."""
    x, y, z, w = q
    test = z * x - w * y
    pitch = math.degrees(math.asin(max(-1.0, min(1.0, 2.0 * test))))
    yaw = math.degrees(math.atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z)))
    roll = math.degrees(math.atan2(-2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y)))
    return [round(pitch, 2), round(yaw, 2), round(roll, 2)]


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def turned(rotation, axis, angle):
    """`rotation` ([pitch, yaw, roll]) turned in the world by `angle` (rad) about the unit `axis`."""
    h = 0.5 * angle
    turn = (axis[0] * math.sin(h), axis[1] * math.sin(h), axis[2] * math.sin(h), math.cos(h))
    return quat_to_rotator(quat_mul(turn, rotator_to_quat(rotation)))


def arc_keys(t0, release, direction, speed_cms, arc, rotation=None, hold_s=0.4):
    """A hand's keys of a throw round the shoulder (a long thing held by its end: the bat). The hand goes round a circle of
    arc["radius_cm"] in the plane of the throw's direction and the thrower's right, with an even angular acceleration over
    arc["angle_rad"], to `release`, where it moves along `direction`; the thing, out beyond the hand by arc["out_cm"], then leaves
    at `speed_cms` (the hand at radius / (radius + out) of it). A straight push drags a long thing by its handle: its middle left
    at 0.73 of the hand's speed and ran into the hand as the hand slowed. Past the release the hand goes on round, slowing, and
    rises: off the thing's straight way."""
    r = arc["radius_cm"]
    omega = speed_cms / (r + arc["out_cm"])
    theta = arc["angle_rad"]
    alpha = omega * omega / (2.0 * theta)
    accel_s = omega / alpha
    u0 = right_of(direction)
    pivot = [release[i] - r * u0[i] for i in range(3)]

    # The circle's axis: the hand turns about it with the arm, as a person's does (a hand held to one turn in the world while it
    # goes round leaves the bat pointing where it pointed, and drags it).
    normal = (u0[1] * direction[2] - u0[2] * direction[1], u0[2] * direction[0] - u0[0] * direction[2], u0[0] * direction[1] - u0[1] * direction[0])

    def at(phi, rise=0.0):
        return [pivot[i] + r * (math.cos(phi) * u0[i] + math.sin(phi) * direction[i]) + (rise if i == 2 else 0.0) for i in range(3)]

    def key(t, phi, grip=None, rise=0.0):
        k = {"t": round(t, 4), "location_cm": r2(at(phi, rise))}
        if rotation is not None:
            # The hand as it was carried at the throw's start, turned with the arm since.
            k["rotation_deg"] = turned(rotation, normal, phi + theta)
        if grip is not None:
            k["grip"] = grip
        return k

    keys = [key(t0, -theta), key(t0 + hold_s, -theta)]
    begin = t0 + hold_s
    steps = max(8, int(math.ceil(accel_s / (2.0 * FRAME_S))))
    for n in range(1, steps + 1):
        t = accel_s * n / steps
        keys.append(key(begin + t, -theta + 0.5 * alpha * t * t, 1 if n == steps else None))
    t_release = begin + accel_s
    keys.append(key(t_release + FRAME_S, omega * FRAME_S, 0))
    # On round for follow_rad, slowing evenly, rising follow_rise_cm.
    follow_rad, follow_rise_cm = 1.0, 25.0
    stop_s = 2.0 * follow_rad / omega
    steps = 8
    for n in range(1, steps + 1):
        t = stop_s * n / steps
        phi = omega * FRAME_S + omega * t - 0.5 * (omega / stop_s) * t * t
        keys.append(key(t_release + FRAME_S + t, phi, 0, follow_rise_cm * n / steps))
    last = dict(keys[-1])
    last["t"] = round(t_release + FRAME_S + stop_s + 0.8, 4)
    last["location_cm"] = [last["location_cm"][0], last["location_cm"][1], round(last["location_cm"][2] + 20.0, 2)]
    keys.append(last)
    return keys, t_release


def right_of(direction):
    """The thrower's right, level, for a throw along `direction`."""
    flat = math.hypot(direction[0], direction[1])
    return (direction[1] / flat, -direction[0] / flat, 0.0)


# The things and how a hand takes each up (keys from the scenario's own start, the hand's path).
THINGS = {
    "box_light": {
        "prop": {"name": "box", "size_cm": [20, 20, 20], "mass_kg": 0.5, "location_cm": [150, 60, 10], "surface": CARDBOARD},
        "hands": {"hand_right": [(0.0, [150, 60, 100], 0), (0.6, [150, 60, 22], 0), (0.9, [150, 60, 22], 0), (1.0, [150, 60, 22], 1),
                                 (1.8, [150, 60, 120], None)]},
        "offsets": {"hand_right": (0.0, 0.0, 0.0)},
        "below_hand_cm": 11.0,
        "rotation": None,
        "picked_s": 1.8,
    },
    "bat": {
        "prop": {"name": "bat", "shape": "bat", "location_cm": [157.0, 60, 3.4]},
        "hands": {"hand_right": [(0.0, [180.0, 60.0, 80.0], 0), (0.6, [180.0, 60.0, 6.0], 0), (0.9, [180.0, 60.0, 6.0], 0),
                                 (1.0, [180.0, 60.0, 6.0], 1), (1.8, [185.0, 60.0, 120.0], None)]},
        "offsets": {"hand_right": (0.0, 0.0, 0.0)},
        "below_hand_cm": 0.0,
        "rotation": BAT_ROT,
        "rotation_from_s": 1.8,
        # The way from the fist to the bat's middle as it is held at BAT_ROT (measured at the releases of the first throws: 30 to 50
        # cm out toward -x).
        "aside": (-1.0, 0.0, 0.0),
        "brake_s": 0.04,
        "picked_s": 1.8,
    },
    "box_heavy": {
        "prop": {"name": "crate", "size_cm": [40, 40, 40], "mass_kg": 10, "location_cm": [150, 60, 20], "surface": CRATE_WOOD},
        "hands": {
            "hand_left": [(0.0, [140, 60, 110], 0), (0.6, [140, 60, 42], 0), (0.9, [140, 60, 42], 0), (1.0, [140, 60, 42], 1),
                          (2.2, [140, 60, 120], None)],
            "hand_right": [(0.0, [160, 60, 110], 0), (0.6, [160, 60, 42], 0), (0.9, [160, 60, 42], 0), (1.0, [160, 60, 42], 1),
                           (2.2, [160, 60, 120], None)],
        },
        "offsets": {"hand_left": (-10.0, 0.0, 0.0), "hand_right": (10.0, 0.0, 0.0)},
        "below_hand_cm": 22.0,
        "rotation": None,
        "picked_s": 2.2,
    },
}

THINGS["box_heavier"] = dict(THINGS["box_heavy"], prop=dict(THINGS["box_heavy"]["prop"], mass_kg=20))

# The throws. release_cm is where the throw's line ends (the middle of the hands), the target where the thing is aimed.
THROWS = [
    {"name": "prop_throw_box_light_chest", "thing": "box_light", "speed_mps": 5.0, "accel_s": 0.2, "release_cm": [15, 150, 130],
     "target_cm": CHEST, "aim_fix_cm": [-0.0, -2.8, 4.7],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 1.5, "max_prop_speed_mps": 7},
     "comment": "A light box (0.5 kg, 20 cm) thrown at 5 m/s into the chest: it barely moves the body (item 4 of the owner's list of 8 December 2026)."},
    {"name": "prop_throw_bat_slow_chest", "thing": "bat", "speed_mps": 5.0, "accel_s": 0.25, "release_cm": [15, 120, 115],
     "target_cm": CHEST_IN, "aim_fix_cm": [55.5, -3.2, -18.3],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 1.0, "max_prop_speed_mps": 7.5},
     "comment": "The bat (0.9 kg) tossed, asked for 5 m/s (it leaves at about 4), into the chest from 1 m: a push the body hardly answers."},
    {"name": "prop_throw_bat_fast_chest", "thing": "bat", "speed_mps": 12.0, "accel_s": 0.15, "release_cm": [15, 230, 140],
     "target_cm": CHEST_IN, "aim_fix_cm": [49.8, -35.6, -13.5],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 1.5, "max_prop_speed_mps": 12},
     "comment": "The bat thrown hard, asked for 12 m/s (it leaves at about 8: a bat pushed along a line trails the hand), into the chest from 2.2 m; turning, it meets the forearm hanging before the chest."},
    {"name": "prop_throw_bat_fast_high", "thing": "bat", "speed_mps": 12.0, "accel_s": 0.15, "release_cm": [15, 230, 170],
     "target_cm": HEAD_IN, "aim_fix_cm": [49.5, -33.0, -13.4],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": True, "knockdowns": 1, "max_prop_speed_mps": 12},
     "comment": "The bat thrown hard, asked for 12 m/s, at the head's height from 2.2 m: since the wrist turns a held bat with the hand (decision 536) it leaves along the fist, at about 10.6 m/s, meets the head at about 9 and fells the body (before 536 it trailed the hand, left turning end over end and met the left shoulder)."},
    {"name": "prop_throw_bat_floor", "thing": "bat", "speed_mps": 8.0, "accel_s": 0.15, "release_cm": [90, 230, 130],
     "target_cm": (90.0, 90.0, 0.0), "aim_fix_cm": [-1.1, -19.8, 15.8],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0, "min_prop_travel_cm": 150, "max_prop_speed_mps": 10},
     "comment": "The bat thrown at 8 m/s onto the floor beside the body: it strikes the floor and goes on."},
    {"name": "prop_throw_bat_table", "thing": "bat", "speed_mps": 7.0, "accel_s": 0.15, "release_cm": [205, 60, 130],
     "target_cm": (40.0, 0.0, 75.0), "map": "/Game/Generated/Maps/GetUpRoom", "body_location_cm": [-200, -150, 0], "thing_at_cm": [157.0, 60, 3.4], "aim_fix_cm": [0.6, -70.8, -5.1],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0, "min_prop_travel_cm": 100, "max_prop_speed_mps": 10},
     "comment": "The bat thrown at 7 m/s onto the table of the room (GetUpRoom, the table at the origin, its top at 75 cm), the body standing away from it."},
    {"name": "prop_throw_heavy_slow_chest", "thing": "box_heavy", "speed_mps": 3.0, "accel_s": 0.3, "release_cm": [0, 85, 140],
     "target_cm": CHEST, "aim_fix_cm": [2.8, -8.2, 9.4],
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 5, "max_prop_speed_mps": 6},
     "comment": "A heavy box (10 kg, 40 cm) pushed off two hands at 3 m/s into the chest from close by."},
    {"name": "prop_throw_heavy_fast_chest", "thing": "box_heavy", "speed_mps": 5.0, "accel_s": 0.25, "release_cm": [0, 115, 140],
     "target_cm": CHEST, "aim_fix_cm": [4.0, 1.9, -8.7],
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 15, "max_prop_speed_mps": 7},
     "comment": "The heavy box thrown off two hands as hard as they can, asked for 5 m/s, into the chest."},
    {"name": "prop_throw_heavier_fast_chest", "thing": "box_heavier", "speed_mps": 5.0, "accel_s": 0.25, "release_cm": [0, 115, 140],
     "target_cm": CHEST, "aim_fix_cm": [7.4, -1.1, -0.9],
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "min_felt_impulse_ns": 30, "max_prop_speed_mps": 7},
     "comment": "A heavier box (20 kg, 40 cm) thrown off two hands as hard as they can, asked for 5 m/s, into the chest."},
    {"name": "prop_throw_heavy_floor", "thing": "box_heavy", "speed_mps": 3.0, "accel_s": 0.25, "release_cm": [80, 170, 130],
     "target_cm": (80.0, 90.0, 20.0), "aim_fix_cm": [2.9, -30.6, 12.8],
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0, "min_prop_travel_cm": 100, "max_prop_speed_mps": 6},
     "comment": "The heavy box thrown at 3 m/s onto the floor beside the body: a heavy fall that hardly bounces."},
    # Item 6 of the owner's list: a thing thrown onto the floor taken up again where it came to lie.
    {"name": "prop_retake_bat_floor", "thing": "bat", "speed_mps": 8.0, "accel_s": 0.15, "release_cm": [90, 230, 130],
     "target_cm": (90.0, 90.0, 0.0), "aim_fix_cm": [-1.1, -19.8, 15.8], "retake": {"after_s": 4.5, "reach_s": 0.8, "shift_cm": (8.0, 0.0, 0.0)},
     "expect": {"effector_grabs": 2, "effector_handle_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0},
     "comment": "The bat thrown onto the floor beside the body, as prop_throw_bat_floor, and taken up again by its handle where it came to rest."},
    {"name": "prop_retake_box_floor", "thing": "box_light", "speed_mps": 4.0, "accel_s": 0.2, "release_cm": [100, 170, 120],
     "target_cm": (100.0, 80.0, 10.0), "retake": {"after_s": 3.0, "reach_s": 0.8},
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0},
     "comment": "The light box thrown onto the floor beside the body and taken up again where it came to rest."},
    {"name": "prop_retake_crate_floor", "thing": "box_heavy", "speed_mps": 3.0, "accel_s": 0.25, "release_cm": [80, 170, 130],
     "target_cm": (80.0, 90.0, 20.0), "aim_fix_cm": [2.9, -30.6, 12.8], "retake": {"after_s": 3.0, "reach_s": 0.8},
     "expect": {"effector_grabs": 4, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0},
     "comment": "The heavy crate thrown onto the floor beside the body, as prop_throw_heavy_floor, and taken up again in both hands where it came to rest."},
]

# Decision 501 (the audit of 8 December 2026, the owner's words «брошенные силой предметы делают больно ... в зависимости от силы
# броска предмет летит на разное расстояние ... если сильно бросить предмет - он должен удариться и отскочить от стены»): throws at
# the face, the reach of a throw by the hand's speed, and throws into a wall of the room.
STANDING = {"effector_grab_slips": 0, "effector_grab_overloads": 0}
THROWS += [
    {"name": "prop_throw_bat_face_slow", "thing": "bat", "speed_mps": 6.0, "accel_s": 0.2, "release_cm": [15, 140, 165],
     "target_cm": HEAD_IN, "aim_fix_cm": [62.4, -18.4, -21.5],
     "expect": dict(STANDING, effector_grabs=1, min_felt_impulse_ns=0.5, fell=False, knockdowns=0),
     "comment": "The bat tossed at the face from 1.3 m, asked for 6 m/s: it meets the head at about 3 m/s, a touch that no reaction answers (decision 501)."},
    {"name": "prop_throw_bat_face_fast", "thing": "bat", "speed_mps": 12.0, "accel_s": 0.15, "release_cm": [15, 200, 170],
     "target_cm": HEAD_IN, "aim_fix_cm": [51.5, -52.3, -17.6],
     "expect": {"effector_grabs": 1, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": True, "knockdowns": 1},
     "comment": "The bat thrown hard at the face from 1.9 m, asked for 12 m/s; since the wrist turns a held bat with the hand (decision 536) it leaves at about 10.6 and meets the head at about 9: a blow of the head that fells the body (8 m/s or more at the head). Before 536 it left at about 8 and the body took its face in its palm (decision 501); that hold is prop_throw_bat_face_slow's."},
    {"name": "prop_throw_box_face", "thing": "box_light", "speed_mps": 7.0, "accel_s": 0.2, "release_cm": [15, 150, 165],
     "target_cm": HEAD, "aim_fix_cm": [0.2, -1.2, 4.2],
     "expect": dict(STANDING, effector_grabs=1, min_felt_impulse_ns=0.5, fell=False, knockdowns=0, measures={"control.behaviour.face_holds": {"min": 1}, "control.behaviour.face_hold_gap_min_cm": {"max": 6}}),
     "comment": "The light box (0.5 kg) thrown at the face from 1.4 m at 7 m/s: 3 N*s on the head, felt as a sharp blow; the body takes its face in its palm and bends a little (decision 501)."},
    {"name": "prop_throw_box_face_hard", "thing": "box_light", "speed_mps": 11.0, "accel_s": 0.2, "release_cm": [15, 150, 165],
     "target_cm": HEAD, "aim_fix_cm": [0.2, -1.2, 2.0],
     "expect": dict(STANDING, effector_grabs=1, min_felt_impulse_ns=0.5, fell=False, knockdowns=0, measures={"control.behaviour.face_holds": {"min": 1}, "control.head_comes_upright_mps": {"min": 9}}),
     "comment": "The light box (0.5 kg) thrown hard at the face from 1.4 m at 11 m/s: 5.5 N*s on the head, a sharp blow felt, the palm on the face; it does not fell by its speed, as a fist at 8 m/s does (decision 504, reactions.fell_by_speed_min_kg)."},
    {"name": "prop_throw_box_shin_hard", "thing": "box_light", "speed_mps": 14.0, "accel_s": 0.15, "release_cm": [200, 10, 60],
     "target_cm": (12.0, 6.0, 30.0),
     "expect": dict(STANDING, effector_grabs=1, min_felt_impulse_ns=5, fell=False, measures={"control.leg_comes_left_mps": {"min": 9}}),
     "comment": "The light box (0.5 kg) thrown hard from the body's side at its shins at 14 m/s: 7 N*s on the left calf, a flinch; it does not sweep the leg by its speed, as a foot at 5 m/s does (decision 504)."},
    {"name": "prop_throw_box_upperarm", "thing": "box_light", "speed_mps": 9.0, "accel_s": 0.2, "release_cm": [200, 40, 130],
     "target_cm": (29.0, -3.0, 121.0),
     "expect": dict(STANDING, effector_grabs=1, fell=False, hit_events=1, end_state="standing"),
     "comment": "The light box (0.5 kg) thrown from the body's left at its upper arm at 9 m/s: 4.8 N*s, under a flinch's 5; felt as a sharp blow of 10 N*s, a flinch and a look toward the thrower (decision 519, reactions.sharp_arm_thing_ns)."},
    {"name": "prop_throw_bat_forearm", "thing": "bat", "speed_mps": 10.0, "accel_s": 0.15, "release_cm": [-260, 50, 120],
     "target_cm": (-28.0, -2.0, 100.0), "aim_fix_cm": [5.5, -4.0, -2.1],
     "expect": dict(STANDING, effector_grabs=1, fell=False, hit_events=1, end_state="standing"),
     "comment": "The bat thrown from the body's right at its forearm at 10 m/s, meeting it at 8 m/s with 6.5 N*s: felt as 10 N*s, a flinch and a look toward the thrower (decision 519)."},
    {"name": "prop_throw_box_belly_fast", "thing": "box_light", "speed_mps": 9.0, "accel_s": 0.2, "release_cm": [10, 164, 110],
     "target_cm": (0.0, 14.0, 100.0),
     "expect": dict(STANDING, effector_grabs=1, fell=False, hit_events=1, end_state="standing", measures={"control.behaviour.belly_holds": {"max": 0}}),
     "comment": "The light box (0.5 kg) thrown at the belly at 9 m/s, 5 N*s: felt as 15 N*s, a flinch and a look toward the thrower; it does not double the body over as a fist at that speed does (decision 520, reactions.sharp_trunk_light_ns)."},
    {"name": "prop_throw_box_lying_chest", "thing": "box_light", "speed_mps": 9.0, "accel_s": 0.2, "release_cm": [120, -114, 150],
     "target_cm": (0.0, -114.0, 20.0), "body": {"laid_deg": 0, "get_up": False}, "tail_s": 4.0,
     "expect": dict(STANDING, effector_grabs=1, end_state="lying", measures={"control.behaviour.hurt_trunk_palms": {"min": 1}, "control.behaviour.cover_palm_holds": {"max": 0}}),
     "comment": "The light box (0.5 kg) thrown at the chest of a body lying on its back at 9 m/s, 4.7 N*s: felt as 15 N*s, a hand laid on the place (decision 517), not the cover of a fist's blow (decision 520)."},
]
for _thing in ("bat", "box_light"):
    for _v in (2, 4, 6, 8, 10):
        THROWS.append({"name": "prop_reach_%s_%d" % ("bat" if _thing == "bat" else "box", _v), "thing": _thing, "speed_mps": float(_v),
                       "accel_s": 0.15, "release_cm": [150, 150, 130], "pitch_deg": 20.0, "heading_deg": 90.0, "tail_s": 5.0, "shift_cm": [0, -900, 0],
                       "expect": dict(STANDING, effector_grabs=1, fell=False, end_state="standing", hit_events=0),
                       "comment": "The %s thrown along the floor past the body's side, from 9 m behind it, the hand asked for %d m/s, 20 degrees up from 1.3 m: how far a throw goes by its force (decision 501)." % ("bat" if _thing == "bat" else "light box", _v)})
_ROOM = {"map": "/Game/Generated/Maps/GetUpRoom", "body_location_cm": [-200, -150, 0], "tail_s": 5.0}
THROWS += [
    dict(_ROOM, name="prop_wall_bat_fast", thing="bat", speed_mps=12.0, accel_s=0.15, release_cm=[150, 60, 140], thing_at_cm=[157.0, 60, 3.4],
         target_cm=(150.0, -240.0, 110.0), aim_fix_cm=[-54.1, -32.9, 49.5], expect=dict(STANDING, effector_grabs=1, fell=False, hit_events=0),
         comment="The bat thrown hard, asked for 12 m/s, into a wall of the room (GetUpRoom) from 3 m: it strikes the wall and comes back (decision 501)."),
    dict(_ROOM, name="prop_wall_bat_mid", thing="bat", speed_mps=7.0, accel_s=0.15, release_cm=[150, 60, 140], thing_at_cm=[157.0, 60, 3.4],
         target_cm=(150.0, -240.0, 110.0), aim_fix_cm=[-10.7, -110.1, 107.6], expect=dict(STANDING, effector_grabs=1, fell=False, hit_events=0),
         comment="The bat thrown at 7 m/s into a wall of the room (GetUpRoom) from 3 m (decision 501)."),
    dict(_ROOM, name="prop_wall_box_fast", thing="box_light", speed_mps=9.0, accel_s=0.15, release_cm=[150, 60, 140], thing_at_cm=[150, 60, 10],
         target_cm=(150.0, -240.0, 110.0), aim_fix_cm=[0.2, -1.4, 3.3], expect=dict(STANDING, effector_grabs=1, fell=False, hit_events=0),
         comment="The light box thrown hard, asked for 9 m/s, into a wall of the room (GetUpRoom) from 3 m (decision 501)."),
]


def make(throw):
    thing = THINGS[throw["thing"]]
    if "shift_cm" in throw:
        # The whole throw moved over the floor (decision 501's reach table: room for a long throw on the bare floor, 20 m across):
        # where the hands take the thing up, where it lies and where it is let go.
        sh = throw["shift_cm"]
        thing = json.loads(json.dumps(thing))
        thing["hands"] = {h: [(t, [p[i] + sh[i] for i in range(3)], g) for t, p, g in picks] for h, picks in thing["hands"].items()}
        thing["prop"]["location_cm"] = [thing["prop"]["location_cm"][i] + sh[i] for i in range(3)]
        throw = dict(throw, release_cm=[throw["release_cm"][i] + sh[i] for i in range(3)])
    speed = throw["speed_mps"] * 100.0
    # The thing's middle leaves below the hands by below_hand_cm: aim that, not the hands.
    below = thing["below_hand_cm"]
    release_thing = [throw["release_cm"][0], throw["release_cm"][1], throw["release_cm"][2] - below]
    fix = throw.get("aim_fix_cm", (0.0, 0.0, 0.0))
    target = [throw["target_cm"][i] + fix[i] for i in range(3)] if "target_cm" in throw else None
    arc = thing.get("arc")
    if arc:
        # Thrown round the shoulder, the thing's middle leaves out beyond the hand on the thrower's right.
        u0 = right_of([target[0] - release_thing[0], target[1] - release_thing[1], 0.0])
        release_thing = [release_thing[i] + arc["out_cm"] * u0[i] for i in range(3)]
    if "pitch_deg" in throw:
        # A throw along a set way (decision 501's reach table): level heading heading_deg from +x, pitch_deg up; no target.
        pitch, heading = math.radians(throw["pitch_deg"]), math.radians(throw["heading_deg"])
        direction = (math.cos(pitch) * math.cos(heading), math.cos(pitch) * math.sin(heading), math.sin(pitch))
    else:
        direction = aim(release_thing, target, speed)
    start_s = 3.0
    carry_s = 1.2
    events = [{"t": 0.0, "type": "console", "command": "Sandbox.Tune effectors.hand.grab=1"}]
    end_s = 0.0
    for hand, picks in thing["hands"].items():
        keys = []
        for t, p, grip in picks:
            k = {"t": t, "location_cm": list(p)}
            if grip is not None:
                k["grip"] = grip
            if thing["rotation"] is not None and t >= thing.get("rotation_from_s", 1e9) - 1e-9:
                k["rotation_deg"] = thing["rotation"]
            keys.append(k)
        throw_start = thing["picked_s"] + carry_s
        if arc:
            more, t_release = arc_keys(throw_start, throw["release_cm"], direction, speed, arc, thing["rotation"])
        else:
            more, t_release = throw_keys(throw_start, throw["release_cm"], direction, speed, throw["accel_s"], thing["offsets"][hand],
                                         thing["rotation"], aside=throw.get("aside", thing.get("aside")),
                                         brake_s=thing.get("brake_s", 0.0))
        keys.extend(more)
        events.append({"t": start_s, "type": "effector", "effector": hand, "path": keys})
        end_s = max(end_s, start_s + keys[-1]["t"])
        retake = throw.get("retake")
        if retake:
            # Taken up again where it came to lie (item 6 of the owner's list): the hand from where the throw left it to the same
            # pick-up as the first, written from the thing as the scenario put it and turned with it (at_prop, turn_with_prop).
            origin = thing["prop"]["location_cm"] if "thing_at_cm" not in throw else throw["thing_at_cm"]
            again = [dict(keys[-1], t=0.0)]
            for t, p, grip in picks:
                shift = retake.get("shift_cm", (0.0, 0.0, 0.0))
                k = {"t": round(retake["reach_s"] + t, 4), "location_cm": r2([p[i] - origin[i] + shift[i] for i in range(3)])}
                if grip is not None:
                    k["grip"] = grip
                if thing["rotation"] is not None and t >= thing.get("rotation_from_s", 1e9) - 1e-9:
                    k["rotation_deg"] = thing["rotation"]
                again.append(k)
            at = start_s + t_release + retake["after_s"]
            events.append({"t": round(at, 4), "type": "effector", "effector": hand, "at_prop": thing["prop"]["name"],
                           "turn_with_prop": True, "path": again})
            end_s = max(end_s, at + again[-1]["t"])
    prop = json.loads(json.dumps(thing["prop"]))
    if "thing_at_cm" in throw:
        prop["location_cm"] = throw["thing_at_cm"]
    scenario = {"name": throw["name"], "comment": throw["comment"] + " Made by Tools/python/throw_scenarios.py; hands scripted, the thing flies as it was let go."}
    if "map" in throw:
        scenario["map"] = throw["map"]
    scenario["duration_s"] = round(end_s + throw.get("tail_s", 3.5), 2)
    scenario["body"] = body_block(throw.get("body_location_cm"))
    # A body in another state when the thing comes (decision 520: one lying on its back, "laid_deg" and "get_up").
    scenario["body"].update(throw.get("body", {}))
    scenario["props"] = [prop]
    scenario["camera"] = {"location_cm": [420, 120, 150], "look_at_cm": [0, 60, 90]}
    scenario["events"] = events
    scenario["expect"] = throw.get("expect", {"effector_grabs": len(thing["hands"]), "effector_grab_slips": 0, "effector_grab_overloads": 0})
    return scenario


# Item 6 of the owner's list, a thing taken again in flight: the right hand tosses it, the left waits open, palm up, under the point
# where it comes down, takes it on the palm and closes on it there, giving way along its fall.
CATCHES = [
    {"name": "prop_catch_box", "thing": "box_light", "speed_mps": 2.4, "accel_s": 0.2, "release_cm": [150, 60, 115],
     "target_cm": (100.0, 60.0, 100.0), "leave_share": 0.98, "aside": (0.0, -1.0, 0.0), "catch_fix_cm": [0.0, 0.0, 0.0],
     "palm_below_cm": 11.0, "close_after_s": 0.03, "give_cm": 12.0, "give_s": 0.2, "catch_rotation": [0, 0, 180],
     "expect": {"effector_grabs": 2, "effector_grab_slips": 0, "effector_grab_overloads": 0, "fell": False, "end_state": "standing", "hit_events": 0},
     "comment": "A light box (0.5 kg) tossed from the right hand to the left beside the body, 50 cm over: the left hand waits open, palm up, under where it comes down, takes it on the palm and closes on it, giving way along its fall."},
]


def make_catch(catch):
    """The toss as a throw (the right hand), and the left hand that catches: where and when the thing comes down is worked out from
    the toss's line and speed (the thing leaves at leave_share of the hand's speed), moved by catch_fix_cm from what a run showed."""
    thing = THINGS[catch["thing"]]
    scenario = make(dict(catch, aim_fix_cm=(0.0, 0.0, 0.0)))
    # Where its middle leaves and how fast, and where it is when it reaches the target's height, coming down.
    below = thing["below_hand_cm"]
    rel = [catch["release_cm"][0], catch["release_cm"][1], catch["release_cm"][2] - below]
    speed = catch["speed_mps"] * 100.0
    direction = aim(rel, catch["target_cm"], speed)
    v = [direction[i] * speed * catch["leave_share"] for i in range(3)]
    # t from the release: z(t) = rel z + vz t - g t^2 / 2 = target z, the later root.
    dz = catch["target_cm"][2] - rel[2]
    t_down = (v[2] + math.sqrt(v[2] * v[2] - 2.0 * G_CMS2 * dz)) / G_CMS2
    at = [rel[0] + v[0] * t_down + catch["catch_fix_cm"][0], rel[1] + v[1] * t_down + catch["catch_fix_cm"][1],
          catch["target_cm"][2] + catch["catch_fix_cm"][2]]
    fall = [v[0], v[1], v[2] - G_CMS2 * t_down]
    # The throw's own release time in the scenario (the right hand's event begins at 3 s).
    throw_start = thing["picked_s"] + 1.2
    t_release = 3.0 + throw_start + 0.4 + catch["accel_s"]
    t_catch = t_release + t_down
    palm = [at[0], at[1], at[2] - catch["palm_below_cm"]]
    rot = catch["catch_rotation"]
    keys = [{"t": 0.0, "location_cm": r2([palm[0] - 30.0, palm[1], palm[2] - 20.0]), "grip": 0, "rotation_deg": rot},
            {"t": round(t_catch - 0.8, 4), "location_cm": r2([palm[0] - 30.0, palm[1], palm[2] - 20.0]), "grip": 0, "rotation_deg": rot},
            {"t": round(t_catch - 0.3, 4), "location_cm": r2(palm), "grip": 0, "rotation_deg": rot},
            {"t": round(t_catch + catch["close_after_s"], 4), "location_cm": r2(palm), "grip": 0, "rotation_deg": rot}]
    # Closed over one frame, then giving way along the fall for give_cm, slowing to rest, and holding it there.
    norm = math.sqrt(sum(x * x for x in fall))
    way = [x / norm for x in fall]
    start = keys[-1]["location_cm"]
    steps = 6
    for n in range(1, steps + 1):
        u = n / steps
        s_cm = catch["give_cm"] * (2.0 * u - u * u)
        keys.append({"t": round(t_catch + catch["close_after_s"] + FRAME_S + catch["give_s"] * u, 4),
                     "location_cm": r2([start[i] + way[i] * s_cm for i in range(3)]), "grip": 1, "rotation_deg": rot})
    keys.append(dict(keys[-1], t=round(keys[-1]["t"] + 1.5, 4)))
    scenario["events"].append({"t": 0.0, "type": "effector", "effector": "hand_left", "path": keys})
    scenario["duration_s"] = round(max(scenario["duration_s"], keys[-1]["t"] + 1.5), 2)
    scenario["expect"] = catch["expect"]
    scenario["comment"] = catch["comment"] + " Made by Tools/python/throw_scenarios.py; hands scripted, the thing flies as it was let go."
    return scenario


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.join(REPO, "Scenarios"))
    parser.add_argument("--only", default="")
    parser.add_argument("--fixes", default="", help="JSON of name: aim_fix_cm, over the table's (to try an aim before it is written in)")
    args = parser.parse_args()
    only = [n for n in args.only.split(",") if n]
    fixes = {}
    if args.fixes:
        with open(args.fixes, encoding="utf-8") as f:
            fixes = json.load(f)
    for throw in THROWS + CATCHES:
        if only and throw["name"] not in only:
            continue
        if throw["name"] in fixes:
            throw = dict(throw, aim_fix_cm=fixes[throw["name"]])
        scenario = make_catch(throw) if "palm_below_cm" in throw else make(throw)
        path = os.path.join(args.out, throw["name"] + ".json")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(scenario, f, indent=2)
            f.write("\n")
        print("wrote", path)


if __name__ == "__main__":
    main()
