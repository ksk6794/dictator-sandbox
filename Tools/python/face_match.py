"""The stand against the photos (docs/face.md, part F8): a reference photo, today's face and a trial side by side, seen
from where the photo was taken (numpy, Pillow; no engine, no Blender). Run by Tools/face-match.ps1:
  python Tools/python/face_match.py plan  <spec.json> <find.json> <films.json> [--photos a,b] [--controls file.json]
                                          [--expression name] [--tune name=value,...]
  python Tools/python/face_match.py sheet <spec.json> <find.json> <shots.json> [--photos a,b]
<find.json> is the face finder's reading of the photos (Tools/python/head_photo_landmarks.py: 478 points, the head's
transform and 52 expression weights a picture), <shots.json> its reading of the rendered pictures.

plan. For each photo: the camera that sees the body's head as the photo's camera saw its head (the head-to-camera
direction of the finder's transform, laid on the spec's "camera": the point looked at, the distance and the field of
view), the trial's controls and a scenario that holds the face at rest and then in the trial, one film an entry of
<films.json> for one call of Tools/film.ps1. The trial is, in this order: --controls (a file of raw controls, or of
controls by photo), --expression (a name of Specs/face/expressions.json), or the first guess: the finder's weights of the
photo less its weights of the spec's "neutral" photo (the same person at rest reads as a frown and a squint to the
finder: only the difference is the expression), times "gain", through the spec's "map" from the finder's names to the
rig's raw controls, those under "floor" left out. A guess is where a person starts, not a result: part F9 makes the
expressions by eye on this stand's sheets.

sheet. For each photo one picture, <out>/<photo>/sheet.png: the photo, today's face at rest and the trial, each scaled and
turned by its own eyes to the photo's (the distance between the pupils, the line through them), and under them what the
finder reads in each as an expression: the photo against the neutral photo, the trial against today's rest, weight by
weight, and how far the trial's camera is from the photo's. The sheet holds the photo: it stays under the spec's "out",
on this disk. Prints FACE MATCH OK and a line a photo."""

import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# The finder's head: x to the person's left, y up, z out of the face. This body stands facing +Y of the world with +Z up,
# and its left is +X (the quarter view's camera at +X sees the left cheek).
LEFT, UP, FRONT = np.array([1.0, 0.0, 0.0]), np.array([0.0, 0.0, 1.0]), np.array([0.0, 1.0, 0.0])
# The corners of the two eyes among the finder's 478 points: an eye is put at the middle of its corners, which a look to
# the side does not move as it moves the pupil.
EYES = ((33, 133), (362, 263))
PANEL = (560, 720)       # a picture of the sheet, px
EYES_AT = (280, 300)     # where the middle between the pupils is put in it
EYES_APART = 150.0       # and how far apart the eyes are drawn, px
REST_S, TRIAL_S = 1.5, 3.0


def full(path):
    return os.path.normpath(path if os.path.isabs(path) else os.path.join(ROOT, path))


def option(args, name, default=None):
    return args[args.index(name) + 1] if name in args else default


def by_name(find):
    """The finder's readings by the picture's file name without its extension."""
    return {os.path.splitext(os.path.basename(path))[0]: entry for path, entry in find.items()}


def view(entry):
    """The direction from the head to the camera in the head's own frame (left, up, front), and it as a turn to the side
    and a rise, degrees."""
    matrix = np.asarray(entry["matrix"], dtype=float)
    turn, shift = matrix[:3, :3], matrix[:3, 3]
    scale = np.linalg.norm(turn[:, 0])
    seen = (turn / scale).T @ (-shift / np.linalg.norm(shift))
    side = math.degrees(math.atan2(seen[0], seen[2]))
    rise = math.degrees(math.atan2(seen[1], math.hypot(seen[0], seen[2])))
    return seen, side, rise


def eyes(entry):
    """The middle between the eyes, their distance and the angle of the line through them (picture's axes, y down)."""
    points = np.asarray(entry["points"], dtype=float)[:, :2]
    a, b = (points[list(pair)].mean(axis=0) for pair in EYES)
    if a[0] > b[0]:
        a, b = b, a
    return (a + b) / 2.0, float(np.linalg.norm(b - a)), math.atan2(b[1] - a[1], b[0] - a[0])


def trial_controls(spec, photo, readings, args):
    given = option(args, "--controls")
    if given:
        data = json.load(open(full(given), encoding="utf-8"))
        if isinstance(data.get(photo), dict):
            data = data[photo]
        elif isinstance(data.get("controls"), dict):
            data = data["controls"]
        return {name: float(value) for name, value in data.items()}, "the file " + os.path.basename(given)
    named = option(args, "--expression")
    if named:
        expressions = json.load(open(os.path.join(ROOT, "Specs", "face", "expressions.json"), encoding="utf-8"))["expressions"]
        if named not in expressions:
            raise SystemExit("FACE MATCH ERROR: no expression '%s' in Specs/face/expressions.json" % named)
        return dict(expressions[named]["controls"]), "the expression " + named
    neutral = readings.get(spec["neutral"])
    if not neutral or not neutral.get("weights"):
        raise SystemExit("FACE MATCH ERROR: the finder read no weights in the neutral photo '%s'" % spec["neutral"])
    controls = {}
    for name, value in readings[photo]["weights"].items():
        more = (value - neutral["weights"].get(name, 0.0)) * float(spec["gain"])
        if more < float(spec["floor"]):
            continue
        for control in spec["map"].get(name, []):
            controls[control] = round(min(1.0, max(controls.get(control, 0.0), more)), 3)
    return controls, "the first guess"


def plan(spec_path, find_path, films_path, args):
    spec = json.load(open(spec_path, encoding="utf-8"))
    readings = by_name(json.load(open(find_path, encoding="utf-8")))
    asked = [p for p in option(args, "--photos", "").split(",") if p] or sorted(readings)
    base = json.load(open(full(spec["body_of"]), encoding="utf-8"))
    camera = spec["camera"]
    films = []
    for photo in asked:
        entry = readings.get(photo)
        if not entry:
            raise SystemExit("FACE MATCH ERROR: the finder found no face in '%s'" % photo)
        _, side, rise = view(entry)
        # the body's head at rest does not read as straight to the finder: that much is taken off
        side_at, rise_at = (math.radians(a - b) for a, b in zip((side, rise), camera.get("head_deg", (0.0, 0.0))))
        seen = (math.sin(side_at) * math.cos(rise_at), math.sin(rise_at), math.cos(side_at) * math.cos(rise_at))
        place = np.asarray(camera["target_cm"], dtype=float) + float(camera["distance_cm"]) * (
            seen[0] * LEFT + seen[1] * UP + seen[2] * FRONT)
        line = "%.2f,%.2f,%.2f;%s;%s" % (place[0], place[1], place[2], ",".join("%g" % v for v in camera["target_cm"]),
                                           "%g" % camera["fov_deg"])
        controls, source = trial_controls(spec, photo, readings, args)
        folder = os.path.join(full(spec["out"]), photo)
        os.makedirs(folder, exist_ok=True)
        scenario = {"name": "match_" + photo,
                    "description": "Tools/face-match.ps1: the face at rest, then held in the trial for the reference '%s'." % photo,
                    "duration_s": TRIAL_S + 0.3, "map": base.get("map"), "body": dict(base["body"])}
        scenario["body"]["face_controls"] = [{"time_s": 0.0, "controls": {}}, {"time_s": REST_S + 0.1, "controls": {}},
                                             {"time_s": REST_S + 0.5, "controls": controls},
                                             {"time_s": TRIAL_S + 0.3, "controls": controls}]
        file = os.path.join(folder, "scenario.json")
        json.dump(scenario, open(file, "w", encoding="utf-8"), indent=1)
        json.dump({"photo": photo, "trial": source, "controls": controls, "camera": line, "side_deg": round(side, 1),
                   "rise_deg": round(rise, 1)}, open(os.path.join(folder, "trial.json"), "w", encoding="utf-8"), indent=1)
        film = {"name": "match_" + photo, "file": file, "tag": "match_" + photo, "camera": line,
                "times": "%g,%g" % (REST_S, TRIAL_S), "cols": 2, "tile_h": 720, "crop_w": 1.0}
        if option(args, "--tune"):
            film["tune"] = option(args, "--tune")
        films.append(film)
        print("  %s: %s, %d control(s); the camera %.0f deg to the side, %.0f deg up" % (photo, source, len(controls), side, rise))
    json.dump(films, open(films_path, "w", encoding="utf-8"), indent=1)
    print("MATCH PLAN OK: %d film(s) in %s" % (len(films), films_path))


def drawn(picture, entry, like):
    """A picture scaled and turned by its own eyes so that they lie where and as the photo's do in a panel."""
    middle, apart, angle = eyes(entry)
    photo_apart, photo_angle = like
    turn = photo_angle - angle
    grow = EYES_APART / apart
    c, s = math.cos(-turn) / grow, math.sin(-turn) / grow
    # a panel's point back to the picture: turned back and made smaller about the eyes' middle
    coefficients = (c, -s, middle[0] - c * EYES_AT[0] + s * EYES_AT[1], s, c, middle[1] - s * EYES_AT[0] - c * EYES_AT[1])
    return picture.transform(PANEL, Image.AFFINE, coefficients, resample=Image.BICUBIC, fillcolor=(0, 0, 0))


def sheet(spec_path, find_path, shots_path, args):
    spec = json.load(open(spec_path, encoding="utf-8"))
    found = json.load(open(find_path, encoding="utf-8"))
    readings = by_name(found)
    paths = {os.path.splitext(os.path.basename(path))[0]: path for path in found}
    same = lambda path: os.path.normcase(os.path.abspath(path))
    shots = {same(path): entry for path, entry in json.load(open(shots_path, encoding="utf-8")).items()}
    asked = [p for p in option(args, "--photos", "").split(",") if p] or sorted(readings)
    neutral = readings[spec["neutral"]]["weights"]
    try:
        font = ImageFont.truetype("consola.ttf", 17)
        head = ImageFont.truetype("arial.ttf", 22)
    except OSError:
        font = head = ImageFont.load_default()
    lines = []
    for photo in asked:
        folder = os.path.join(full(spec["out"]), photo)
        trial = json.load(open(os.path.join(folder, "trial.json"), encoding="utf-8"))
        film = os.path.join(ROOT, "Saved", "Films", "match_" + photo)
        rest_file = os.path.join(film, "shot_%.3f.png" % REST_S)
        trial_file = os.path.join(film, "shot_%.3f.png" % TRIAL_S)
        rest, tried = shots.get(same(rest_file)), shots.get(same(trial_file))
        if not rest or not tried:
            raise SystemExit("FACE MATCH ERROR: the finder found no face in the pictures of '%s' (%s)" % (photo, film))
        entry = readings[photo]
        _, apart, angle = eyes(entry)
        like = (apart, angle)
        panels = [(drawn(Image.open(paths[photo]).convert("RGB"), entry, like), "the photo"),
                  (drawn(Image.open(rest_file).convert("RGB"), rest, like), "today's face at rest"),
                  (drawn(Image.open(trial_file).convert("RGB"), tried, like), "the trial: " + trial["trial"])]
        # what the finder reads as the expression: each face against its own rest
        wanted = {name: value - neutral.get(name, 0.0) for name, value in entry["weights"].items()}
        got = {name: value - rest["weights"].get(name, 0.0) for name, value in tried["weights"].items()}
        order = sorted(wanted, key=lambda name: -max(abs(wanted[name]), abs(got.get(name, 0.0))))[:14]
        apart_all = float(sum(abs(wanted[name] - got.get(name, 0.0)) for name in wanted))
        _, side, rise = view(entry)
        _, side_trial, rise_trial = view(tried)
        text_h = 28 + 21 * (len(order) + 3)
        page = Image.new("RGB", (PANEL[0] * 3 + 16, PANEL[1] + 40 + text_h), (18, 18, 18))
        pen = ImageDraw.Draw(page)
        for index, (panel, label) in enumerate(panels):
            page.paste(panel, (index * (PANEL[0] + 8), 36))
            pen.text((index * (PANEL[0] + 8) + 8, 6), label, fill=(255, 255, 0), font=head)
        y = PANEL[1] + 46
        pen.text((8, y), "%s    what the finder reads as the expression (0 to 1, each face against its own rest):   the photo   the trial" % photo,
                 fill=(220, 220, 220), font=font)
        for name in order:
            y += 21
            pen.text((8, y), "    %-22s %+5.2f   %+5.2f" % (name, wanted[name], got.get(name, 0.0)),
                     fill=(255, 200, 120) if abs(wanted[name] - got.get(name, 0.0)) > 0.2 else (200, 200, 200), font=font)
        y += 26
        pen.text((8, y), "    all 52 weights apart by %.2f in sum; the camera %+.0f deg to the side and %+.0f up in the photo, %+.0f and %+.0f in the trial"
                 % (apart_all, side, rise, side_trial, rise_trial), fill=(220, 220, 220), font=font)
        page.save(os.path.join(folder, "sheet.png"))
        report = {"photo": photo, "trial": trial["trial"], "controls": trial["controls"], "weights_apart": round(apart_all, 3),
                  "photo_reads": {n: round(v, 3) for n, v in wanted.items() if abs(v) >= 0.05},
                  "trial_reads": {n: round(v, 3) for n, v in got.items() if abs(v) >= 0.05},
                  "camera_photo_deg": [round(side, 1), round(rise, 1)], "camera_trial_deg": [round(side_trial, 1), round(rise_trial, 1)]}
        json.dump(report, open(os.path.join(folder, "match.json"), "w", encoding="utf-8"), indent=1)
        lines.append("  %-22s %s, %d control(s); the finder's weights apart by %.2f; the camera %+.0f/%+.0f deg in the photo, %+.0f/%+.0f in the trial; %s"
                     % (photo, trial["trial"], len(trial["controls"]), apart_all, side, rise, side_trial, rise_trial,
                        os.path.join(folder, "sheet.png")))
    print("FACE MATCH OK: %d sheet(s) under %s" % (len(lines), full(spec["out"])))
    for line in lines:
        print(line)


if __name__ == "__main__":
    mode, rest = sys.argv[1], sys.argv[2:]
    if mode == "plan":
        plan(rest[0], rest[1], rest[2], rest[3:])
    elif mode == "sheet":
        sheet(rest[0], rest[1], rest[2], rest[3:])
    else:
        raise SystemExit("FACE MATCH ERROR: plan or sheet, not '%s'" % mode)
