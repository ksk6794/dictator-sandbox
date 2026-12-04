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
much of the line's colour and relief the textures cancel at a full blink, and preview.png. Prints FACE FOLD OK.

The spec's "wrinkles" (part F7) adds the MetaHuman's own wrinkles for this face to the same whole maps, since the material
reads either whole maps or the build's difference textures, never both. "normal" and "colour" name the three difference
textures of each kind as pictures (Tools\face-fold.ps1 -Steps export writes them); a set's whole map is then the original
plus what its difference texture adds at a full mask, times the set's gain ("normal_gain", "colour_gain", three numbers
each):
  - the normal: 4 times (the texture less a half), red and green, as the material's own difference way adds it. Its blue,
    the normal's third part, cannot be given: a normal map's third part is worked out from the two;
  - the colour: the skin's colour as built, in sRGB, plus half of (the texture less a half), back in the linear colour,
    less the skin's: what the difference way adds at a full mask. "colour_hue" (0 to 1, 1 when absent) is how much of
    the difference's own tint is kept: the difference was made for the MetaHuman's skin, and its tint (a green cast on
    the lower lid in a squint, where that skin loses its red) is that skin's blood, while its light and dark are the
    creases'. At 0 the skin is only made lighter or darker by what the difference adds to its brightness, its own hue
    kept.
The original of the colour is then, texel by texel, the least that keeps every set's map from going under black, and
T_Fold_C2.png, T_Fold_C3.png, T_Fold_N2.png and T_Fold_N3.png are the second and third sets' maps (without "wrinkles" they
are not written and those sets take the original itself).

The face's own lines (part F14). "wrinkles"."own_lines" deepens, in the same whole maps, the lines this skin already
has, where the build's difference only draws the MetaHuman's stock ones between them: "normal" names the normal map the
face is built from, and what of its red and green lies between the two widths of "band_tx" (texels at the spec's size:
finer than the second, so the face's large forms stay out; coarser than the first, so the pores do) is added to each
set's map times that set's "normal_gain", so that a full mask shows the line (1 + gain) times as steep; the colour's
part is the same band of the skin's brightness (its logarithm), the darker side only, times "colour_gain": a crease
gets darker, nothing gets lighter. Both only where the skin has a line: by the band's own size (its two parts'
length, smoothed over the finer width), nothing under "line_floor" and all of it from "line_full" on, so that the
pores' grain and a spot of the skin, which is dark and has no relief, stay as they are. In the first set nothing is added where the blink's masks are over "blink_floor":
the lids shut as they did. With every gain at 0 the maps are, to the bit, those without "own_lines".

The first set's other masks. The material multiplies a set's one difference by the sum of that set's masks, each times
its map's weight, and the brows' raise is of the first set like the blink: its two masks lie over the drawn fold at up to
three times the blink's, so a raised brow would take the fold out up to four times over. "wrinkles"."masks" therefore
names the first set's mask pictures ("slices", the blink's first; "channels", for each the channels a map reads) and
each channel of them that is not the blink's and is over 0 where the fold's opposite is anything is written again as T_Mask_<slice>.tga with that channel brought to 0
there (to nothing within the fold's texels, back to Epic's over "feather_tx" texels of the mask's own size): the editor
puts those pictures into the masks' array in the slices' places."""

import json
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import head_detail as detail  # noqa: E402

Image.MAX_IMAGE_PIXELS = None


def stock_difference(file, size):
    """One of the build's difference textures as numbers about 0 (the texture less a half), at the size asked."""
    values = np.asarray(Image.open(file).convert("RGB"), dtype=np.float32) / 255.0 - 0.5
    if values.shape[0] != size:
        scale = size / values.shape[0]
        values = np.stack([ndimage.zoom(values[..., i], scale, order=3, mode="nearest", grid_mode=True) for i in range(3)], -1)
    return values.astype(np.float32)


def normal_picture(xy):
    """Two slopes as a normal map's picture (DirectX), each texel's pair no longer than a normal can hold; the share of
    texels that had to be made shorter."""
    length = np.linalg.norm(xy, axis=-1, keepdims=True)
    cut = float((length > 0.98).mean())
    xy = xy * np.minimum(1.0, 0.98 / np.maximum(length, 1e-6))
    z = np.sqrt(np.clip(1.0 - (xy ** 2).sum(-1), 0.0, 1.0))
    n = np.concatenate([xy, z[..., None]], -1)
    return Image.fromarray(((n * 0.5 + 0.5) * 255 + 0.5).clip(0, 255).astype(np.uint8)), cut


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

    wrinkles = spec.get("wrinkles")
    for stale in ("T_Fold_C2.png", "T_Fold_C3.png", "T_Fold_N2.png", "T_Fold_N3.png"):
        if os.path.exists(os.path.join(out, stale)):
            os.remove(os.path.join(out, stale))
    # the masks of an earlier call too, with wrinkles or without: one left behind would keep Epic's array notched
    for stale in [f for f in os.listdir(out) if f.startswith("T_Mask_")]:
        os.remove(os.path.join(out, stale))
    if not wrinkles:
        Image.fromarray((detail.to_srgb(colour) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "T_Fold_C.png"))
        Image.new("RGB", (16, 16), (0, 0, 0)).save(os.path.join(out, "T_Fold_C0.png"))
        for name, sign in (("T_Fold_N.png", 1.0), ("T_Fold_N0.png", -1.0)):
            normal_picture(sign * slopes)[0].save(os.path.join(out, name))
    else:
        # each set's whole map: the original plus what the build's difference texture adds at a full mask; the fold's
        # opposite on top in the first
        report["wrinkles"] = []
        srgb = detail.to_srgb(face)
        added_c = []
        hue = float(wrinkles.get("colour_hue", 1.0))
        luma = np.asarray([0.2126, 0.7152, 0.0722], np.float32)
        # the face's own lines (part F14): the band of the skin's own relief and of its own shade
        own = wrinkles.get("own_lines")
        own_band = own_dark = own_keep = None
        if own and any(float(g) != 0.0 for g in list(own["normal_gain"]) + list(own["colour_gain"])):
            fine, coarse = (float(v) for v in own["band_tx"])
            xy = detail.load_rgb(path(own["normal"]), size)[..., :2] * 2.0 - 1.0
            own_band = (detail.blur(xy, fine) - detail.blur(xy, coarse)).astype(np.float32)
            del xy
            shade = np.log(np.maximum(face @ luma, 1e-4))[..., None].astype(np.float32)
            own_dark = np.minimum(detail.blur(shade, fine) - detail.blur(shade, coarse), 0.0).astype(np.float32)
            del shade
            # only where the skin has a line: the grain of the pores is a band as well, and a spot is dark without relief
            size_of = ndimage.gaussian_filter(np.linalg.norm(own_band, axis=-1), fine, mode="nearest")
            lined = np.clip((size_of - float(own["line_floor"])) / (float(own["line_full"]) - float(own["line_floor"])), 0.0, 1.0)
            lined = (lined * lined * (3.0 - 2.0 * lined))[..., None].astype(np.float32)
            own_band *= lined
            own_dark *= lined
            del size_of
            share = np.clip(np.maximum(masks[..., 0], masks[..., 1]) / float(own.get("blink_floor", 0.05)), 0.0, 1.0)
            own_keep = (1.0 - share * share * (3.0 - 2.0 * share))[..., None].astype(np.float32)
            report["own_lines"] = {"band_tx": [fine, coarse], "relief_rms": round(float(np.sqrt((own_band ** 2).sum(-1).mean())), 4),
                                   "relief_largest": round(float(np.linalg.norm(own_band, axis=-1).max()), 3),
                                   "shade_darkest": round(float(own_dark.min()), 3), "lined_share": round(float(lined.mean()), 4)}
        bright = np.maximum(srgb @ luma, 0.02)[..., None]
        for index in range(3):
            delta = stock_difference(path(wrinkles["colour"][index]), size) * (0.5 * float(wrinkles["colour_gain"][index]))
            lighter = (delta @ luma)[..., None]
            # the brightness as a factor on the skin's own colour, the tint as it is
            posed = srgb * (1.0 + lighter / bright) + hue * (delta - lighter)
            added_c.append((detail.to_linear(np.clip(posed, 0.0, 1.0)) - face).astype(np.float32))
        del bright
        del srgb
        added_c[0] += colour
        if own_dark is not None:
            for index in range(3):
                gain = float(own["colour_gain"][index])
                if gain != 0.0:
                    added_c[index] += (face * (np.exp(gain * own_dark * (own_keep if index == 0 else 1.0)) - 1.0)).astype(np.float32)
        base = np.zeros_like(colour)
        for added in added_c:
            np.maximum(base, -added, out=base)
        Image.fromarray((detail.to_srgb(base) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "T_Fold_C0.png"))
        for index, name in enumerate(("T_Fold_C.png", "T_Fold_C2.png", "T_Fold_C3.png")):
            whole = base + added_c[index]
            Image.fromarray((detail.to_srgb(whole) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, name))
            report["wrinkles"].append({"set": index + 1, "colour_added_largest": round(float(np.abs(added_c[index]).max()), 3),
                                       "colour_over_white": round(float((whole > 1.0).mean()), 5)})
        del added_c, base
        normal_picture(-slopes)[0].save(os.path.join(out, "T_Fold_N0.png"))
        for index, name in enumerate(("T_Fold_N.png", "T_Fold_N2.png", "T_Fold_N3.png")):
            added = stock_difference(path(wrinkles["normal"][index]), size)[..., :2] * (4.0 * float(wrinkles["normal_gain"][index]))
            if own_band is not None and float(own["normal_gain"][index]) != 0.0:
                added = added + float(own["normal_gain"][index]) * own_band * (own_keep if index == 0 else 1.0)
            picture, cut = normal_picture((slopes if index == 0 else -slopes) + added)
            picture.save(os.path.join(out, name))
            report["wrinkles"][index].update({"normal_added_largest": round(float(np.linalg.norm(added, axis=-1).max()), 3),
                                              "normal_made_shorter": round(cut, 5)})
        notch = wrinkles.get("masks")
        if notch:
            report["masks"] = []
            first = Image.open(path(notch["slices"][0]))
            side = first.size[0]
            # where the fold's opposite is anything, at the masks' own size, a texel wider for what lies between texels
            there = (colour.max(-1) > 0.0) | (np.abs(slopes).max(-1) > 1e-4)
            step = size // side
            there = there.reshape(side, step, side, step).any(axis=(1, 3))
            away = ndimage.distance_transform_edt(~there)
            share = np.clip((away - 1.5) / float(notch["feather_tx"]), 0.0, 1.0)
            keep = (share * share * (3.0 - 2.0 * share)).astype(np.float32)
            for number, file in enumerate(notch["slices"]):
                picture = Image.open(path(file)).convert("RGBA")
                bands = [np.asarray(band, dtype=np.float32) for band in picture.split()]
                changed = []
                for channel in range(4):
                    if (number == 0 and channel < 2) or "RGBA"[channel] not in notch["channels"][number]:
                        continue  # the blink's own, or a channel no map reads
                    most = float(bands[channel][there].max()) / 255.0
                    if most > 0.004:
                        bands[channel] = bands[channel] * keep
                        changed.append({"channel": "RGBA"[channel], "was_at_most": round(most, 2)})
                if changed:
                    name = "T_Mask_" + os.path.splitext(os.path.basename(file))[0].replace("T_", "", 1) + ".tga"
                    Image.merge("RGBA", [Image.fromarray((band + 0.5).clip(0, 255).astype(np.uint8)) for band in bands]).save(
                        os.path.join(out, name))
                    report["masks"].append({"slice": os.path.basename(file), "file": name, "channels": changed,
                                            "texels_at_zero": int(there.sum())})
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
    if wrinkles:
        said += "; the wrinkles of three sets in the whole maps, the largest relief added %s, the largest colour %s" % (
            ", ".join("%.2f" % w["normal_added_largest"] for w in report["wrinkles"]),
            ", ".join("%.2f" % w["colour_added_largest"] for w in report["wrinkles"]))
        if report.get("masks"):
            said += "; taken off the fold: " + ", ".join("%s %s (was %.2f at most)" % (
                m["slice"], c["channel"], c["was_at_most"]) for m in report["masks"] for c in m["channels"])
    print("FACE FOLD OK: " + said + "; " + out)


if __name__ == "__main__":
    main(sys.argv[1])
