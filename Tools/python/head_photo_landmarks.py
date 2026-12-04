"""Head likeness to photos: the face finder's 478 landmarks of each picture (MediaPipe's face landmarker, run locally).
  <venv python> Tools/python/head_photo_landmarks.py <face_landmarker.task> <out.json> <picture> [<picture> ...]

Run by the Python of Saved/Tools/venv_face (mediapipe), which Tools/head-photo-fit.ps1 makes; the model file is Google's
face_landmarker.task. Writes, per picture, its size, the points in pixels (x, y, and MediaPipe's relative depth), the
face's transform and the model's 52 expression weights by name ("weights", 0 to 1: what Tools/face-match.ps1 reads), and
<picture>_lm.png with the points drawn (not with --plain among the pictures); a picture with no face found is null."""
import json
import sys

import mediapipe as mp
import numpy as np
from PIL import Image, ImageDraw

model, out = sys.argv[1], sys.argv[2]
opts = mp.tasks.vision.FaceLandmarkerOptions(base_options=mp.tasks.BaseOptions(model_asset_path=model), num_faces=1,
                                             output_facial_transformation_matrixes=True, output_face_blendshapes=True)
det = mp.tasks.vision.FaceLandmarker.create_from_options(opts)
res = {}
plain = "--plain" in sys.argv[3:]
for path in [p for p in sys.argv[3:] if p != "--plain"]:
    im = Image.open(path).convert("RGB")
    arr = np.asarray(im)
    r = det.detect(mp.Image(image_format=mp.ImageFormat.SRGB, data=arr))
    if not r.face_landmarks:
        res[path] = None
        print(path, "no face")
        continue
    pts = [[p.x * im.width, p.y * im.height, p.z * im.width] for p in r.face_landmarks[0]]
    res[path] = {"size": [im.width, im.height], "points": pts,
                 "matrix": np.array(r.facial_transformation_matrixes[0]).tolist() if r.facial_transformation_matrixes else None,
                 "weights": {c.category_name: float(c.score) for c in r.face_blendshapes[0]} if r.face_blendshapes else None}
    if plain:
        print(path, len(pts))
        continue
    d = ImageDraw.Draw(im)
    for x, y, _ in pts:
        d.ellipse((x - 1, y - 1, x + 1, y + 1), fill=(0, 255, 0))
    im.save(path.rsplit(".", 1)[0] + "_lm.png")
    print(path, len(pts))
json.dump(res, open(out, "w"))
