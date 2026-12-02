"""Head replacement: the face tracker's contours drawn over its picture (Blender, background), to look at.
  blender -b --python Tools/python/head_track_overlay.py -- <tracking.png> <tracking.json> <out.png>"""

import json
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
PNG, TRACK, OUT = argv
image = bpy.data.images.load(PNG)
w, h = image.size
px = np.array(image.pixels[:]).reshape(h, w, 4)
tracking = json.load(open(TRACK, encoding="utf-8"))
scale = w / tracking["image"]
colours = [(1, 0.2, 0.2), (0.2, 1, 0.2), (0.3, 0.5, 1), (1, 1, 0.2), (1, 0.3, 1), (0.2, 1, 1)]
for k, (name, points) in enumerate(sorted(tracking["curves"].items())):
    c = colours[k % len(colours)]
    for x, y in points:
        cx, cy = int(round(x * scale)), int(round(h - 1 - y * scale))
        px[max(0, cy - 2):cy + 3, max(0, cx - 2):cx + 3, :3] = c
out = bpy.data.images.new("o", w, h)
out.pixels = px.ravel()
out.filepath_raw = OUT
out.file_format = "PNG"
out.save()
print("OVERLAY OK", sorted(tracking["curves"]))
