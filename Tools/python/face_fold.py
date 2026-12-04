r"""The drawn fold over each upper lid taken out by the rig as the lid comes down (docs/face.md, part F3): the textures the
skin's material adds through the blink's wrinkle map (numpy, scipy, Pillow; no Blender, no engine).
  python Tools/python/face_fold.py <spec.json>
The fold of decision 295 is a line in the skin's own textures (Specs/face/skin_detail.json, "folds"): fixed to the skin, it
stays a sharp arc over a shut lid and rides up with a raised brow. It is left where it is. The MetaHuman's skin material
adds, on top of the skin, what the rig's wrinkle maps ask for: for the maps of its first set, whose blink the rig drives by
the lid coming down and by the brow going up,
    colour = skin + (animated - original) * mask * weight     (in the linear colour)
    normal = skin + (animated - original) * mask * weight     (the normal's vector)
with the material's switches "Use Delta Maps" off and "Use Delta Calculation" on (Tools\face-fold.ps1 sets them and these
textures on the built face's skin materials). The mask is Epic's and is not whole along the line (0.3 to 0.85), so the
difference is the fold's own opposite divided by the mask:
  - the colour: the skin's colour as built (spec "face_bc", head_detail.py's result, the fold in it) times
    (exp(-shade) - 1), the shade fold_maps drew, over the mask, times colour_gain; "animated" holds it and "original" is
    black. A texel can give no more than white, which is where the cancelling falls short;
  - the normal: minus the slopes fold_maps added, over the mask, times normal_gain; half of it in "animated" and minus
    the other half in "original", so that the two reach twice what one normal map can hold.
Where the mask is under mask_floor nothing is taken out (the line's ends). Written to the spec's "out": T_Fold_C.png (the
colour's "animated", sRGB), T_Fold_C0.png (black), T_Fold_N.png and T_Fold_N0.png (normal maps, DirectX), fold.json with how
much of the line's colour and relief the textures cancel at a full blink, and preview.png. Prints FACE FOLD OK."""

import json
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import head_detail as detail  # noqa: E402

Image.MAX_IMAGE_PIXELS = None


def main(spec_path):
    spec = json.load(open(spec_path, encoding="utf-8"))
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    path = lambda p: p if os.path.isabs(p) else os.path.join(root, p)
    size = int(spec["size"])
    out = path(spec["out"])
    os.makedirs(out, exist_ok=True)
    folds = json.load(open(path(spec["folds_of"]), encoding="utf-8")).get("folds", [])
    if not folds:
        raise SystemExit("FACE FOLD ERROR: %s has no folds" % spec["folds_of"])
    face = detail.to_linear(detail.load_rgb(path(spec["face_bc"]), size))
    # each channel is a mask of its own and is made larger by itself: Pillow resizes an RGBA picture through its alpha,
    # and a mask in the red is nothing where the mask in the alpha is 0. The material reads between texels the same way.
    masks = np.stack([np.asarray(band if band.size == (size, size) else band.resize((size, size), Image.BILINEAR), dtype=np.float32)
                      for band in Image.open(path(spec["mask"])).convert("RGBA").split()], -1) / 255.0

    colour = np.zeros((size, size, 3), dtype=np.float32)
    slopes = np.zeros((size, size, 2), dtype=np.float32)
    report = {"spec": spec_path, "folds": []}
    for fold in folds:
        (r0, r1, c0, c1), shade, added = detail.fold_maps(size, fold)
        # the blink's mask of this eye: the channel that is there along the line
        line = np.asarray(fold["line"]) * size
        at = masks[np.clip(line[:, 1].astype(int), 0, size - 1), np.clip(line[:, 0].astype(int), 0, size - 1)]
        channel = int(np.argmax(at[:, :2].mean(0)))
        mask = masks[r0:r1, c0:c1, channel]
        there = mask >= spec["mask_floor"]
        over = np.where(there, 1.0 / np.maximum(mask, 1e-3), 0.0)[..., None]
        tint = np.asarray(fold.get("shade_rgb", [1, 1, 1]), np.float32)
        # the colour the fold took away, in the linear colour: clean - drawn = drawn * (exp(-shade) - 1)
        lost = face[r0:r1, c0:c1] * (np.exp(-shade[..., None] * tint) - 1.0)
        asked = spec["colour_gain"] * lost * over
        colour[r0:r1, c0:c1] = np.maximum(colour[r0:r1, c0:c1], np.clip(asked, 0.0, 1.0))
        turned = -spec["normal_gain"] * added * over
        # each of the two normal maps holds half; a normal's two slopes cannot be longer than 1 together
        half = turned / 2.0
        length = np.linalg.norm(half, axis=-1, keepdims=True)
        half = half * np.minimum(1.0, 0.98 / np.maximum(length, 1e-6))
        slopes[r0:r1, c0:c1] += half.astype(np.float32)
        # how much of the fold a full blink cancels, along the line
        rows = np.clip(line[:, 1].astype(int) - r0, 0, r1 - r0 - 1)
        cols = np.clip(line[:, 0].astype(int) - c0, 0, c1 - c0 - 1)
        given = (np.clip(asked, 0.0, 1.0) * mask[..., None])[rows, cols].sum(-1)
        wanted = np.maximum(lost[rows, cols].sum(-1), 1e-6)
        steep = np.linalg.norm(added, axis=-1)
        strong = steep > 0.5 * steep.max()
        relief = (np.linalg.norm(2.0 * half, axis=-1) * mask)[strong] / steep[strong]
        report["folds"].append({
            "name": fold["name"], "mask_channel": "RGBA"[channel],
            "mask_along_line": [round(float(v), 2) for v in at[:, channel]],
            "colour_cancelled_along_line": [round(float(v), 2) for v in np.clip(given / wanted, 0.0, 9.0)],
            "relief_cancelled_least": round(float(relief.min()), 2), "relief_cancelled_mean": round(float(relief.mean()), 2),
            "texels": int(there.sum())})

    Image.fromarray((detail.to_srgb(colour) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "T_Fold_C.png"))
    Image.new("RGB", (16, 16), (0, 0, 0)).save(os.path.join(out, "T_Fold_C0.png"))
    for name, sign in (("T_Fold_N.png", 1.0), ("T_Fold_N0.png", -1.0)):
        xy = sign * slopes
        z = np.sqrt(np.clip(1.0 - (xy ** 2).sum(-1), 0.0, 1.0))
        n = np.concatenate([xy, z[..., None]], -1)
        Image.fromarray(((n * 0.5 + 0.5) * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(os.path.join(out, name))
    rows, cols = np.nonzero(colour.max(-1) > 0)
    box = (cols.min() - 30, rows.min() - 30, cols.max() + 30, rows.max() + 30)
    before = detail.to_srgb(face[box[1]:box[3], box[0]:box[2]])
    # what a full blink leaves: the skin plus the difference through the mask of either eye
    both = np.maximum(masks[..., 0], masks[..., 1])[box[1]:box[3], box[0]:box[2], None]
    after = detail.to_srgb(face[box[1]:box[3], box[0]:box[2]] + colour[box[1]:box[3], box[0]:box[2]] * both)
    sheet = np.concatenate([before, np.zeros((6,) + before.shape[1:], np.float32), after], 0)
    Image.fromarray((sheet * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "preview.png"))
    with open(os.path.join(out, "fold.json"), "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=1)
    said = "; ".join("%s: the colour cancelled %.2f at least and %.2f in the mean along the line, the relief %.2f at least" % (
        f["name"], min(f["colour_cancelled_along_line"][2:-2]), float(np.mean(f["colour_cancelled_along_line"][2:-2])),
        f["relief_cancelled_least"]) for f in report["folds"])
    print("FACE FOLD OK: " + said + "; " + out)


if __name__ == "__main__":
    main(sys.argv[1])
