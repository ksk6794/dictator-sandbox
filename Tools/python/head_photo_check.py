"""Head likeness to photos: the photo's outline in profile (head_photo_fit.py's fit.json) drawn over side pictures of wraps
(head_photo_render.py), side by side, to look at.
  python Tools/python/head_photo_check.py <fit.json> <out.png> <render dir> [<render dir> ...]"""

import json
import sys

import numpy as np
from PIL import Image, ImageDraw

fit = json.load(open(sys.argv[1], encoding="utf-8"))
line = np.array(fit["side_photo_outline_yz"])
ear = np.array(fit.get("side_photo_ear_yz") or np.zeros((0, 2)))
tiles = []
for d in sys.argv[3:]:
    v = json.load(open(d + "/views.json", encoding="utf-8"))["side_r"]
    c = np.array(v["centre_cm"])
    k = v["size"] / v["width_cm"]

    def px(yz):
        return [(v["size"] / 2 - (p[0] - c[1]) * k, v["size"] / 2 - (p[1] - c[2]) * k) for p in yz]
    im = Image.open(d + "/side_r.png").convert("RGB")
    dr = ImageDraw.Draw(im)
    dr.line(px(line), fill=(255, 40, 40), width=2)
    for p in px(ear):
        dr.ellipse((p[0] - 5, p[1] - 5, p[0] + 5, p[1] + 5), outline=(255, 40, 40), width=2)
    tiles.append(im.crop((150, 40, 900, 900)))
out = Image.new("RGB", (750 * len(tiles), 860))
for i, t in enumerate(tiles):
    out.paste(t, (750 * i, 0))
out.save(sys.argv[2])
