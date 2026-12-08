"""The scenarios of a thing let fall onto the floor (item 5 of the owner's list of 8 December 2026: a thrown thing bounces and rolls
for a while, where its shape lets it, and is no dead weight). Each thing is put in the air beside the standing body and falls from
the first step; what it does on the floor is measured (`props[].bounce_cm`, `floor_path_cm`, `turned_after_touch_deg`, `settle_s`,
`moving_at_end` in metrics.json). The things' surfaces are their own (`"surface"` in the prop or its Specs/props shape) and are used
with `tools.props.surface` 1. The throws onto the floor and the table are `throw_scenarios.py`'s.

Usage: python Tools/python/bounce_scenarios.py [--out Scenarios] [--only name,name] [--surfaces surfaces.json]
"""

import argparse
import json
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

# What a light box and a wooden crate are made of (the bat's is in Specs/props/bat.json). Each is the thing's own value; a contact
# takes the average of it and the floor's (the engine's 0.7 and 0.3): a cardboard box's 0.2 and 0.5 on the floor, a crate's 0.15
# and 0.5.
CARDBOARD = {"restitution": 0.1}
CRATE_WOOD = {"restitution": 0.0}


def body_block():
    """The body every prop scenario has (prop_throw_box's)."""
    with open(os.path.join(REPO, "Scenarios", "prop_throw_box.json"), encoding="utf-8") as f:
        return json.load(f)["body"]


DROPS = [
    {"name": "prop_bounce_bat_flat",
     "prop": {"name": "bat", "shape": "bat", "location_cm": [150, 60, 100], "rotation_deg": [0, 0, 0]},
     "comment": "The bat let fall level from 1 m onto the floor beside the body: it clatters, bounces and rolls a little."},
    {"name": "prop_bounce_bat_tilted",
     "prop": {"name": "bat", "shape": "bat", "location_cm": [150, 60, 100], "rotation_deg": [40, 20, 0]},
     "comment": "The bat let fall from 1 m, its barrel low (40 degrees): the barrel's end strikes first, the bat bounces, falls flat and rolls."},
    {"name": "prop_bounce_box_light",
     "prop": {"name": "box", "size_cm": [20, 20, 20], "mass_kg": 0.5, "location_cm": [150, 60, 100], "rotation_deg": [20, 30, 15],
              "surface": CARDBOARD},
     "comment": "A light box (0.5 kg, 20 cm, cardboard) let fall from 1 m, turned: it lands on a corner, bounces a little and tumbles."},
    {"name": "prop_bounce_crate",
     "prop": {"name": "crate", "size_cm": [40, 40, 40], "mass_kg": 10, "location_cm": [150, 60, 80], "rotation_deg": [20, 30, 15],
              "surface": CRATE_WOOD},
     "comment": "A heavy crate (10 kg, 40 cm, wood) let fall from 60 cm under its middle, turned: it lands hard on a corner and comes down on a face."},
]


def make(drop, surfaces):
    prop = json.loads(json.dumps(drop["prop"]))
    if drop["name"] in surfaces:
        prop["surface"] = surfaces[drop["name"]]
    return {
        "name": drop["name"],
        "comment": drop["comment"] + " Item 5 of the owner's list of 8 December 2026; made by Tools/python/bounce_scenarios.py.",
        "duration_s": 8.0,
        "body": body_block(),
        "props": [prop],
        "camera": {"location_cm": [420, 120, 150], "look_at_cm": [0, 60, 90]},
        "events": [],
        "expect": {"fell": False, "end_state": "standing", "hit_events": 0, "max_prop_speed_mps": 6},
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.join(REPO, "Scenarios"))
    parser.add_argument("--only", default="")
    parser.add_argument("--surfaces", default="", help="JSON of name: surface, over the things' own (to try values before they are written in)")
    args = parser.parse_args()
    only = [n for n in args.only.split(",") if n]
    surfaces = {}
    if args.surfaces:
        with open(args.surfaces, encoding="utf-8") as f:
            surfaces = json.load(f)
    for drop in DROPS:
        if only and drop["name"] not in only:
            continue
        path = os.path.join(args.out, drop["name"] + ".json")
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(make(drop, surfaces), f, indent=2)
            f.write("\n")
        print("wrote", path)


if __name__ == "__main__":
    main()
