"""The stand against the photos (docs/face.md, part F8): a reference photo, today's face and trials side by side, seen
from where the photo was taken (numpy, Pillow; no engine, no Blender). Run by Tools/face-match.ps1:
  python Tools/python/face_match.py plan  <spec.json> <find.json> <films.json> [--photos a,b] [--controls file.json]
                                          [--expression name] [--tune name=value,...]
  python Tools/python/face_match.py sheet <spec.json> <find.json> <shots.json> [--photos a,b]
<find.json> is the face finder's reading of the photos (Tools/python/head_photo_landmarks.py: 478 points, the head's
transform and 52 expression weights a picture), <shots.json> its reading of the rendered pictures.

plan. For each photo: the camera that sees the body's head as the photo's camera saw its head (the head-to-camera
direction of the finder's transform, laid on the spec's "camera": the point looked at, the distance and the field of
view), the trials' controls and a scenario that holds the face at rest and then in each trial in turn: one film a photo,
an entry of <films.json> for one call of Tools/film.ps1. The trials are, in this order: --controls, a file of raw controls
of the rig by name, or of several trials, {"trials": [{"name": "a", "controls": {...}}, ...]}, either of them for every
photo or under a photo's name; --expression, a name of Specs/face/expressions.json; or the first guess: the finder's
weights of the photo less its weights of the spec's "neutral" photo (the same face at rest reads as a frown and a squint
to the finder: only the difference is the expression), times "gain", through the spec's "map" from the finder's names to
the rig's raw controls, those under "floor" left out. A guess is where a person starts, not a result: part F9 makes the
expressions by eye on this stand's sheets.

sheet. For each photo one picture, <out>/<photo>/sheet.png: the photo, today's face at rest and each trial, every picture
scaled and turned by its own eyes to the photo's, and under them what the finder reads in each as an expression: the
photo against the neutral photo and a trial against today's rest, weight by weight (for the neutral photo itself: what
the finder reads in each as it is), and how far the trial's camera is from the photo's. The sheet holds the photo: it
stays under the spec's "out", on this disk; <out>/<photo>/renders.png is the same without the photo. Prints FACE MATCH OK
and a line a photo."""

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
EYES_AT = (280, 300)     # where the middle between the eyes is put in it
EYES_APART = 150.0       # and how far apart the eyes are drawn, px
REST_S = 3.0             # when the face at rest is taken: the picture's exposure is still settling at 1.5 s
FIRST_S, EVERY_S = 4.5, 1.5   # when the first trial is taken, and each one after it
EASE_S = 0.4             # over how long the face goes from one held pose to the next
ROWS = 14                # the weights a sheet lists


def full(path):
    return os.path.normpath(path if os.path.isabs(path) else os.path.join(ROOT, path))


def option(args, name, default=None):
    return args[args.index(name) + 1] if name in args else default


def by_name(find):
    """The finder's readings by the picture's file name without its extension."""
    return {os.path.splitext(os.path.basename(path))[0]: entry for path, entry in find.items()}


def view(entry):
    """How the camera stands from the head in the head's own frame: to its left and up, degrees."""
    matrix = np.asarray(entry["matrix"], dtype=float)
    turn, shift = matrix[:3, :3], matrix[:3, 3]
    scale = np.linalg.norm(turn[:, 0])
    seen = (turn / scale).T @ (-shift / np.linalg.norm(shift))
    side = math.degrees(math.atan2(seen[0], seen[2]))
    rise = math.degrees(math.atan2(seen[1], math.hypot(seen[0], seen[2])))
    return side, rise


def eyes(entry):
    """The middle between the eyes, their distance and the angle of the line through them (picture's axes, y down)."""
    points = np.asarray(entry["points"], dtype=float)[:, :2]
    a, b = (points[list(pair)].mean(axis=0) for pair in EYES)
    if a[0] > b[0]:
        a, b = b, a
    return (a + b) / 2.0, float(np.linalg.norm(b - a)), math.atan2(b[1] - a[1], b[0] - a[0])


def trials_of(spec, photo, readings, args):
    """The trials of a photo, [(name, controls)], and where they came from."""
    given = option(args, "--controls")
    if given:
        data = json.load(open(full(given), encoding="utf-8"))
        if isinstance(data.get(photo), dict):
            data = data[photo]
        elif data and "trials" not in data and "controls" not in data and all(isinstance(v, dict) for v in data.values()):
            raise SystemExit("FACE MATCH ERROR: the file %s has trials for %s and none for '%s'" % (given, ", ".join(sorted(data)), photo))
        source = "the file " + os.path.basename(given)
        if isinstance(data.get("trials"), list):
            return [(str(t["name"]), {n: float(v) for n, v in t["controls"].items()}) for t in data["trials"]], source
        if isinstance(data.get("controls"), dict):
            data = data["controls"]
        return [("trial", {name: float(value) for name, value in data.items()})], source
    named = option(args, "--expression")
    if named:
        expressions = json.load(open(os.path.join(ROOT, "Specs", "face", "expressions.json"), encoding="utf-8"))["expressions"]
        if named not in expressions:
            raise SystemExit("FACE MATCH ERROR: no expression '%s' in Specs/face/expressions.json" % named)
        return [(named, dict(expressions[named]["controls"]))], "the expression " + named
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
    return [("guess", controls)], "the first guess"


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
        side, rise = view(entry)
        # the body's head at rest may not read as straight to the finder: that much is taken off
        side_at, rise_at = (math.radians(a - b) for a, b in zip((side, rise), camera.get("head_deg", (0.0, 0.0))))
        seen = (math.sin(side_at) * math.cos(rise_at), math.sin(rise_at), math.cos(side_at) * math.cos(rise_at))
        place = np.asarray(camera["target_cm"], dtype=float) + float(camera["distance_cm"]) * (
            seen[0] * LEFT + seen[1] * UP + seen[2] * FRONT)
        line = "%.2f,%.2f,%.2f;%s;%s" % (place[0], place[1], place[2], ",".join("%g" % v for v in camera["target_cm"]),
                                           "%g" % camera["fov_deg"])
        trials, source = trials_of(spec, photo, readings, args)
        if not trials:
            raise SystemExit("FACE MATCH ERROR: no trial for '%s'" % photo)
        folder = os.path.join(full(spec["out"]), photo)
        os.makedirs(folder, exist_ok=True)
        # every key names every control of every trial, so that none is left where an earlier trial put it
        every = sorted({name for _, controls in trials for name in controls})
        keys = [{"time_s": 0.0, "controls": {}}, {"time_s": REST_S + 0.1, "controls": {}}]
        times = []
        for index, (_, controls) in enumerate(trials):
            at = FIRST_S + EVERY_S * index
            pose = {name: controls.get(name, 0.0) for name in every}
            keys += [{"time_s": at - EVERY_S + 0.1 + EASE_S, "controls": pose}, {"time_s": at + 0.1, "controls": pose}]
            times.append(at)
        scenario = {"name": "match_" + photo,
                    "description": "Tools/face-match.ps1: the face at rest, then held in each trial for the reference '%s'." % photo,
                    "duration_s": times[-1] + 0.3, "map": base.get("map"), "body": dict(base["body"])}
        scenario["body"].pop("face_probe", None)
        scenario["body"]["face_controls"] = keys
        file = os.path.join(folder, "scenario.json")
        json.dump(scenario, open(file, "w", encoding="utf-8"), indent=1)
        json.dump({"photo": photo, "source": source, "camera": line, "side_deg": round(side, 1), "rise_deg": round(rise, 1),
                   "trials": [{"name": name, "t": at, "controls": controls} for (name, controls), at in zip(trials, times)]},
                  open(os.path.join(folder, "trial.json"), "w", encoding="utf-8"), indent=1)
        film = {"name": "match_" + photo, "file": file, "tag": "match_" + photo, "camera": line,
                "times": ",".join("%g" % t for t in [REST_S] + times), "cols": len(times) + 1, "tile_h": 720, "crop_w": 1.0}
        # the face's own life (F11) is off, each value unless the call names it: a blink would shut the eyes of whichever
        # trial it fell on, and the eyes' own look is no part of an expression
        tune = option(args, "--tune", "")
        own = ",".join(name + "=0" for name in ("face.blink", "face.gaze", "face.darts", "face.react") if name + "=" not in tune)
        film["tune"] = ",".join(t for t in (own, tune) if t)
        films.append(film)
        print("  %s: %s, %d trial(s); the camera %.0f deg to the side, %.0f deg up" % (photo, source, len(trials), side, rise))
    json.dump(films, open(films_path, "w", encoding="utf-8"), indent=1)
    print("MATCH PLAN OK: %d film(s) in %s" % (len(films), films_path))


def drawn(picture, entry, like):
    """A picture scaled and turned by its own eyes so that they lie where and as the photo's do in a panel."""
    middle, apart, angle = eyes(entry)
    turn = like - angle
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
        planned = json.load(open(os.path.join(folder, "trial.json"), encoding="utf-8"))
        film = os.path.join(ROOT, "Saved", "Films", "match_" + photo)
        shot = lambda t: os.path.join(film, "shot_%.3f.png" % t)
        rest = shots.get(same(shot(REST_S)))
        tried = [(trial, shots.get(same(shot(trial["t"])))) for trial in planned["trials"]]
        lost = [trial["name"] for trial, reading in tried if not reading]
        if not rest or lost:
            raise SystemExit("FACE MATCH ERROR: the finder found no face in a picture of '%s' (%s; %s)"
                             % (photo, film, ", ".join(lost) or "the rest"))
        entry = readings[photo]
        like = eyes(entry)[2]
        panels = [(drawn(Image.open(paths[photo]).convert("RGB"), entry, like), "the photo"),
                  (drawn(Image.open(shot(REST_S)).convert("RGB"), rest, like), "today's face at rest")]
        panels += [(drawn(Image.open(shot(trial["t"])).convert("RGB"), reading, like), "the trial: " + trial["name"])
                   for trial, reading in tried]
        # what the finder reads as the expression: each face against its own rest; the neutral photo and its trials as read
        own = photo == spec["neutral"]
        wanted = {name: value - (0.0 if own else neutral.get(name, 0.0)) for name, value in entry["weights"].items()}
        got = [{name: value - (0.0 if own else rest["weights"].get(name, 0.0)) for name, value in reading["weights"].items()}
               for _, reading in tried]
        if own:
            got.insert(0, dict(rest["weights"]))
        columns = (["rest"] if own else []) + [trial["name"] for trial, _ in tried]
        order = sorted(wanted, key=lambda name: -max([abs(wanted[name])] + [abs(g.get(name, 0.0)) for g in got]))[:ROWS]
        apart = [float(sum(abs(wanted[name] - g.get(name, 0.0)) for name in wanted)) for g in got]
        side, rise = view(entry)
        cameras = [view(reading) for _, reading in tried]
        text_h = 28 + 21 * (len(order) + 4)
        page = Image.new("RGB", ((PANEL[0] + 8) * len(panels) - 8, PANEL[1] + 40 + text_h), (18, 18, 18))
        pen = ImageDraw.Draw(page)
        for index, (panel, label) in enumerate(panels):
            page.paste(panel, (index * (PANEL[0] + 8), 36))
            pen.text((index * (PANEL[0] + 8) + 8, 6), label, fill=(255, 255, 0), font=head)
        y = PANEL[1] + 46
        title = ("%s    what the finder reads in each face as it is (0 to 1):" if own else
                 "%s    what the finder reads as the expression (0 to 1, each face against its own rest):") % photo
        pen.text((8, y), title, fill=(220, 220, 220), font=font)
        y += 21
        pen.text((8, y), "    %-22s %9s" % ("", "the photo") + "".join(" %9s" % c[:9] for c in columns), fill=(220, 220, 220), font=font)
        for name in order:
            y += 21
            pen.text((8, y), "    %-22s %+9.2f" % (name, wanted[name]) + "".join(" %+9.2f" % g.get(name, 0.0) for g in got),
                     fill=(200, 200, 200), font=font)
        y += 21
        pen.text((8, y), "    %-22s %9s" % ("all 52 apart, in sum", "") + "".join(" %9.2f" % a for a in apart),
                 fill=(255, 200, 120), font=font)
        y += 21
        pen.text((8, y), "    the camera to the head's left and up, degrees: %+.0f and %+.0f in the photo; in the trials %s"
                 % (side, rise, ", ".join("%+.0f and %+.0f" % c for c in cameras)), fill=(220, 220, 220), font=font)
        page.save(os.path.join(folder, "sheet.png"))
        # the same without the photo: what may leave this disk
        page.crop((PANEL[0] + 8, 0, page.width, PANEL[1] + 36)).save(os.path.join(folder, "renders.png"))
        report = {"photo": photo, "source": planned["source"], "columns": columns, "weights_apart": [round(a, 3) for a in apart],
                  "photo_reads": {n: round(v, 3) for n, v in wanted.items() if abs(v) >= 0.05},
                  "trials_read": [{n: round(v, 3) for n, v in g.items() if abs(v) >= 0.05} for g in got],
                  "trials": planned["trials"], "camera_photo_deg": [round(side, 1), round(rise, 1)],
                  "camera_trials_deg": [[round(c[0], 1), round(c[1], 1)] for c in cameras]}
        json.dump(report, open(os.path.join(folder, "match.json"), "w", encoding="utf-8"), indent=1)
        lines.append("  %-18s %s; the finder's weights apart by %s; the camera %+.0f/%+.0f deg in the photo, %+.0f/%+.0f in the trial; %s"
                     % (photo, planned["source"], ", ".join("%s %.2f" % pair for pair in zip(columns, apart)), side, rise,
                        cameras[0][0], cameras[0][1], os.path.join(folder, "sheet.png")))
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
