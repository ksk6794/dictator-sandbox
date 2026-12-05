"""Head replacement: the skin's fine detail of the MetaHuman laid over the face's own textures (numpy, scipy, Pillow; no Blender).
  python Tools/python/head_detail.py <spec.json>
The face's textures (head_bake.py's T_Face_BC.png and T_Face_N.png) are smooth: the delivery's colour has no pores, spots or
blotches, and its normal no pores. The MetaHuman's own skin (metahuman-head.ps1 -Steps texout of a MetaHuman of the same age,
SandboxNPC70) is on the same UVs, and the wrap laid its features (eyes, nose, lips) where the delivery's are, so its detail is
taken as it is: of its colour, the ratio of each texel to the colour around it (spots, freckles, pores, capillaries finer than
fine_sigma_tx, fine_share of it; blotches and redness finer than mid_sigma_tx, mid_share of it; of each band's hue, apart from
its lightness, the *_chroma_share), multiplied into the face's colour; of its
normal, what is finer than normal_sigma_tx, added to the face's (a whiteout blend), whose own slopes are first made
face_normal_gain times as steep (the photo's wrinkles are deeper). Before that, a piece of relief the delivery has and the
photos do not is taken out of the face's normal (spec "normal_smooth", each a "polygon" of [u, v] corners in the texture's
units, v down): inside it the slopes coarser than keep_finer_tx are replaced by a membrane stretched from the polygon's edge
(Laplace's equation, the edge's values held), and what is finer (pores, the thin ends of wrinkles) stays; every texel outside
the polygon keeps its value to the bit. A part of the face may have its own values (spec "zones", each a "polygon" in the
same units, its edge faded over feather_tx texels): fine_share, mid_share and normal_share for what the MetaHuman's skin
gives there (with normal_pores_share, the share of the MetaHuman's normal finer than pores_tx: its pores kept while
normal_share weakens its lines), face_normal_gain for the face's own slopes coarser than pores_tx with face_pores_gain
for the finer ones, and face_colour_fine, the share kept of the face's own colour finer than fine_sigma_tx (the neck, whose creases the delivery's
maps already have: laid on a second time and made steeper they drew far deeper than the photos'), and crease_shade, which
darkens the colour where the face's own relief has a crease that runs across the face (the forehead's lines, which a soft
light does not draw from the relief): by crease_shade, in the log of the linear colour, for each texel the surface lies
under itself smoothed over crease_tx texels, crease_floor at most; a value a zone does not
name is the spec's own, and outside every zone the result is what it is without zones, to the bit. Where the two do not match (the ears, the
nostrils, the eyes' openings, the lips' edge: spec "keep_out", ellipses in the texture's units, 0 to 1) the face keeps its own.
A fold the photos have and the maps lack is drawn along its line (spec "folds", each a "line" of [u, v] points and what
fold_maps reads: the colour darkened across the line, the relief a crease with a roll over it), after everything else and
inside keep_out as well; without the key the maps are the same to the bit. A line of the skin that stays whatever the face
does (the forehead's lines) is drawn the same way from the spec's "lines": face_fold.py, which takes every fold of "folds"
out under a shut lid, does not read that key.
The upper lids' skin that an open eye hardly shows (spec "lid_clean", optional; docs/face.md, part F2) is made clean before
anything else: the delivered head had its eyes open, and the bake smeared lashes and streaks into the lid's gathered skin,
which a closing eye spreads out. "shown" is lid_zone.py's picture of how much of each texel the open eye shows against a
closing one; the zone is where that share, smoothed over smooth_tx texels, is under shown_under, of that only the pieces
that hold a texel shown under core_under (the lids themselves), their holes filled. Inside it the slopes of the face's
normal are replaced by a membrane stretched from the zone's edge (the values just outside, smoothed over hold_tx texels,
held), and its colour (in the log of the linear colour) by a membrane stretched from reach_tx texels farther out: the
skin right at the zone's edge is the shadow the bake has under the fold, and a lid filled from it is a brown band. Both are
faded in over feather_tx texels inward from the zone's edge, so that no texel outside the zone changes; mh_share of the
MetaHuman's fine detail is then laid there as on the rest of the face, keep_out or not. Without the key the maps are the
same to the bit.
A place whose colour differs from the photos' is put right where it is (spec "tints", optional; decision 403), before
the folds are drawn: each a "polygon" of [u, v] corners, "ellipses" ([u, v, ru, rv] each) or a "line" of [u, v] points
"width_tx" texels wide, the edge faded over the tint's feather_tx texels, and what is done inside by that weight: "even",
the share by which the colour coarser than even_finer_tx (in the log of the linear colour) is brought to a membrane
stretched from reach_tx texels outside the place (the values there, smoothed over hold_tx texels, held): a streak, a
shadow the bake put there or a redness goes, the pores and fine lines over it stay; "gain", a gain for each channel of the
linear colour; "saturation", by which each channel's log is moved from the mean of the three. Without the key the maps
are the same to the bit.
The skin's tone (spec "tone_gain", optional: a gain for each channel of the linear colour) is laid on the face's colour
last and on the body's colour the same, so that the two still meet at the neck.
Written to the spec's out folder: T_Face_BC.png, T_Face_N.png (for metahuman-head.ps1 -Steps skin), T_Body_BC.png copied from
the bake when it has one (with tone_gain: toned), detail.json, and preview crops."""

import json
import os
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage, sparse
from scipy.sparse.linalg import splu

Image.MAX_IMAGE_PIXELS = None


def load_rgb(path, size):
    image = Image.open(path).convert("RGB")
    if image.size != (size, size):
        image = image.resize((size, size), Image.BICUBIC)
    return np.asarray(image, dtype=np.float32) / 255.0


def to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def to_srgb(c):
    c = np.clip(c, 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def blur(a, sigma):
    return np.stack([ndimage.gaussian_filter(a[..., i], sigma, mode="nearest") for i in range(a.shape[-1])], -1)


def keep_out_mask(size, ellipses, feather_tx):
    """1 where the detail goes, 0 inside the ellipses ([u, v, ru, rv] in 0..1), feathered over feather_tx texels."""
    v, u = np.mgrid[0:size, 0:size].astype(np.float32) / size
    inside = np.zeros((size, size), dtype=np.float32)
    for cu, cv, ru, rv in ellipses:
        d = np.sqrt(((u - cu) / ru) ** 2 + ((v - cv) / rv) ** 2)
        inside = np.maximum(inside, (d <= 1.0).astype(np.float32))
    return 1.0 - np.clip(ndimage.gaussian_filter(inside, feather_tx), 0.0, 1.0) if feather_tx > 0 else 1.0 - inside


def polygon_mask(size, polygon):
    """True inside a polygon of [u, v] corners (0 to 1, v down)."""
    image = Image.new("L", (size, size), 0)
    ImageDraw.Draw(image).polygon([(u * size, v * size) for u, v in polygon], fill=255)
    return np.asarray(image) > 0


def smooth_patch(xy, inside, keep_finer_tx):
    """The slopes inside a patch without what is coarser than keep_finer_tx: that part is replaced by a membrane stretched
    from the patch's edge (Laplace's equation, the smoothed slopes just outside held), the finer part stays as it is.
    Returns the new slopes and the root mean square of the coarse part inside, before and after."""
    base = blur(xy, keep_finer_tx)
    ys, xs = np.nonzero(inside)
    if ys.min() < 1 or xs.min() < 1 or ys.max() > inside.shape[0] - 2 or xs.max() > inside.shape[1] - 2:
        raise SystemExit("HEAD DETAIL ERROR: a normal_smooth polygon reaches the texture's border")
    count = len(ys)
    index = np.full(inside.shape, -1, dtype=np.int64)
    index[ys, xs] = np.arange(count)
    own = np.arange(count)
    rows, cols, values = [own], [own], [np.full(count, 4.0)]
    held = np.zeros((count, xy.shape[-1]), dtype=np.float64)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        other = index[ys + dy, xs + dx]
        inner = other >= 0
        rows.append(own[inner])
        cols.append(other[inner])
        values.append(np.full(int(inner.sum()), -1.0))
        held[~inner] += base[ys[~inner] + dy, xs[~inner] + dx]
    solve = splu(sparse.csc_matrix((np.concatenate(values), (np.concatenate(rows), np.concatenate(cols))), shape=(count, count)))
    fill = np.stack([solve.solve(held[:, i]) for i in range(xy.shape[-1])], -1)
    out = xy.copy()
    out[ys, xs] = (fill + (xy - base)[ys, xs]).astype(xy.dtype)
    rms = lambda a: round(float(np.sqrt(((a - a.mean(0)) ** 2).sum(-1).mean())), 4)
    return out, rms(base[ys, xs]), rms(fill)


def membrane(values, inside, hold_tx):
    """The values inside a zone replaced by a membrane stretched from its edge (Laplace's equation; the values just outside,
    smoothed over hold_tx texels, held). Returns the filled copy."""
    ys, xs = np.nonzero(inside)
    if ys.min() < 1 or xs.min() < 1 or ys.max() > inside.shape[0] - 2 or xs.max() > inside.shape[1] - 2:
        raise SystemExit("HEAD DETAIL ERROR: a zone to fill reaches the texture's border")
    r0, r1, c0, c1 = ys.min() - 1, ys.max() + 2, xs.min() - 1, xs.max() + 2
    pad = int(3 * hold_tx) + 1
    p0, p1, q0, q1 = max(r0 - pad, 0), min(r1 + pad, inside.shape[0]), max(c0 - pad, 0), min(c1 + pad, inside.shape[1])
    # the smoothing must not carry the zone's own values out to its edge: a mean of the outside texels alone
    outside = (~inside[p0:p1, q0:q1]).astype(np.float64)
    weight = np.maximum(ndimage.gaussian_filter(outside, hold_tx, mode="nearest"), 1e-6)
    around = np.stack([ndimage.gaussian_filter(values[p0:p1, q0:q1, i].astype(np.float64) * outside, hold_tx, mode="nearest") / weight
                       for i in range(values.shape[-1])], -1)
    count = len(ys)
    index = np.full(inside.shape, -1, dtype=np.int64)
    index[ys, xs] = np.arange(count)
    own = np.arange(count)
    rows, cols, entries = [own], [own], [np.full(count, 4.0)]
    held = np.zeros((count, values.shape[-1]), dtype=np.float64)
    for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        other = index[ys + dy, xs + dx]
        inner = other >= 0
        rows.append(own[inner])
        cols.append(other[inner])
        entries.append(np.full(int(inner.sum()), -1.0))
        held[~inner] += around[ys[~inner] + dy - p0, xs[~inner] + dx - q0]
    solve = splu(sparse.csc_matrix((np.concatenate(entries), (np.concatenate(rows), np.concatenate(cols))), shape=(count, count)))
    out = values.copy()
    out[ys, xs] = np.stack([solve.solve(held[:, i]) for i in range(values.shape[-1])], -1).astype(values.dtype)
    return out


def lid_zone(size, clean, path):
    """The zone of spec "lid_clean" and its weight: 0 at the zone's edge and outside, 1 feather_tx texels inside."""
    shown = np.asarray(Image.open(path(clean["shown"])).convert("L"), dtype=np.float32) / 255.0
    if shown.shape != (size, size):
        raise SystemExit("HEAD DETAIL ERROR: lid_clean's shown picture is not of the spec's size")
    shown = ndimage.gaussian_filter(shown, clean["smooth_tx"], mode="nearest")
    parts, _ = ndimage.label(shown < clean["shown_under"])
    cores = np.unique(parts[shown < clean["core_under"]])
    inside = ndimage.binary_fill_holes(np.isin(parts, cores[cores > 0]))
    weight = np.clip(ndimage.distance_transform_edt(inside) / max(float(clean["feather_tx"]), 1.0), 0.0, 1.0).astype(np.float32)
    return inside, weight


def crease_depth(green, width_tx):
    """How far the surface lies under itself smoothed over width_tx texels along v, in texels (negative in a crease that
    runs along u), from the green of its normal alone, column by column: the normal's green is minus that slope (DirectX, green
    down), so the height's second derivative is minus the green's derivative, and the height less its Gaussian mean is
    that derivative through (1 - exp(-width^2 k^2 / 2)) / k^2 in the column's Fourier transform. A crease that runs up
    the face (a seam of the bake up the forehead's middle) has no slope along v and is not read."""
    rows = green.shape[0]
    k = np.fft.rfftfreq(rows) * 2.0 * np.pi
    kernel = np.where(k > 0, (1.0 - np.exp(-0.5 * width_tx ** 2 * k ** 2)) / np.maximum(k ** 2, 1e-12), 0.5 * width_tx ** 2)
    bent = np.fft.rfft(np.gradient(green.astype(np.float64), axis=0), axis=0) * kernel[:, None]
    return np.fft.irfft(bent, n=rows, axis=0).astype(np.float32)


def fold_maps(size, fold):
    """A fold drawn along a line of [u, v] points (v down): for the box of texels round it, the colour's shade (the log
    of the linear colour, 0 or less) and the slopes to add to the normal (red and green, DirectX). Across the line, d
    texels from it toward the top of the texture: the colour darkened by "shade" at the line (a Gaussian of "width_tx")
    and by "under_shade" under it (a Gaussian of "under_tx", d below 0 only: the shadow of the skin that hangs over), and
    the surface "depth_tx" texels deep at the line (the same width) with a roll of "bulge_tx" texels over it (a Gaussian
    of "bulge_width_tx" centred 1.5 widths above the line). Both fade to nothing over the outer "ends_fade" of the
    line's length at either end. Returns the box (r0, r1, c0, c1), the shade and the slopes."""
    line = np.asarray(fold["line"], np.float64) * size
    if line[-1, 0] < line[0, 0]:
        line = line[::-1]
    widest = max(fold["width_tx"], fold.get("under_tx", 0.0), 2.5 * fold.get("bulge_width_tx", 0.0))
    margin = int(np.ceil(4.0 * widest)) + 2
    c0, r0 = np.floor(line.min(0)).astype(int) - margin
    c1, r1 = np.ceil(line.max(0)).astype(int) + margin + 1
    if r0 < 0 or c0 < 0 or r1 > size or c1 > size:
        raise SystemExit("HEAD DETAIL ERROR: a fold reaches the texture's border")
    rows, cols = np.mgrid[r0:r1, c0:c1]
    p = np.stack([cols + 0.5, rows + 0.5], -1).astype(np.float64)
    step = np.linalg.norm(np.diff(line, axis=0), axis=1)
    along0 = np.concatenate([[0.0], np.cumsum(step)])
    best = np.full(p.shape[:2], np.inf)
    signed = np.zeros(p.shape[:2])
    along = np.zeros(p.shape[:2])
    for a, b, s0, length in zip(line[:-1], line[1:], along0[:-1], step):
        if length <= 0:
            continue
        way = (b - a) / length
        t = np.clip((p - a) @ way, 0.0, length)
        off = p - (a + t[..., None] * way)
        far = np.linalg.norm(off, axis=-1)
        nearer = far < best
        best[nearer] = far[nearer]
        # toward the top of the texture: the way turned a quarter, (dv, -du) for a line that runs with u
        side = off @ np.array([way[1], -way[0]])
        signed[nearer] = np.where(side[nearer] >= 0, far[nearer], -far[nearer])
        along[nearer] = (s0 + t[nearer]) / along0[-1]
    fade = fold["ends_fade"]
    ends = np.clip(np.minimum(along, 1.0 - along) / fade, 0.0, 1.0)
    ends = ends * ends * (3.0 - 2.0 * ends)
    bell = lambda d, width: np.exp(-0.5 * (d / width) ** 2)
    shade = fold["shade"] * bell(signed, fold["width_tx"])
    if fold.get("under_shade", 0.0) > 0:
        shade = shade + fold["under_shade"] * np.where(signed < 0, bell(signed, fold["under_tx"]), bell(signed, fold["width_tx"]))
    height = -fold.get("depth_tx", 0.0) * bell(signed, fold["width_tx"])
    if fold.get("bulge_tx", 0.0) > 0:
        height = height + fold["bulge_tx"] * bell(signed - 1.5 * fold["bulge_width_tx"], fold["bulge_width_tx"])
    down, right = np.gradient(height * ends)
    return (r0, r1, c0, c1), (-shade * ends).astype(np.float32), np.stack([-right, -down], -1).astype(np.float32)


def tint_weight(size, tint):
    """A tint's weight, 0 to 1 (float32): its polygon, its ellipses or the band along its line, the edge faded over the
    tint's feather_tx texels. A band's width_tx is its whole width (a fold's and a line's width_tx is a Gaussian's sigma),
    and the fade is a Gaussian of feather_tx: a band narrower than about four feathers does not reach 1 in its middle
    (width 30 with feather 10: 0.87), so its tint is that much weaker than its values say."""
    image = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(image)
    if "polygon" in tint:
        draw.polygon([(u * size, v * size) for u, v in tint["polygon"]], fill=255)
    elif "ellipses" in tint:
        for cu, cv, ru, rv in tint["ellipses"]:
            draw.ellipse([(cu - ru) * size, (cv - rv) * size, (cu + ru) * size, (cv + rv) * size], fill=255)
    else:
        points = [(u * size, v * size) for u, v in tint["line"]]
        width = max(int(round(tint["width_tx"])), 1)
        draw.line(points, fill=255, width=width, joint="curve")
        for x, y in (points[0], points[-1]):
            draw.ellipse([x - width / 2, y - width / 2, x + width / 2, y + width / 2], fill=255)
    inside = (np.asarray(image) > 0).astype(np.float32)
    return np.clip(ndimage.gaussian_filter(inside, tint["feather_tx"], mode="nearest"), 0.0, 1.0)


def apply_tints(colour, tints, size):
    """The spec's "tints" laid on the linear colour, one after the other, each in the box of texels it reaches; within a
    tint always "even" first, then "gain", then "saturation", whatever the order of its keys. Returns
    what each did: its texels and the mean colour there (sRGB, 0 to 255) before and after."""
    said = []
    for tint in tints:
        weight = tint_weight(size, tint)
        rows, cols = np.nonzero(weight > 1e-3)
        if not len(rows):
            raise SystemExit("HEAD DETAIL FAIL: the tint '%s' covers no texel" % tint.get("name", "?"))
        even = float(tint.get("even", 0.0))
        pad = int(tint.get("reach_tx", 0) + 3 * tint.get("hold_tx", 0) + 4 * tint.get("even_finer_tx", 0)) + 8 if even > 0 else 0
        r0, r1, c0, c1 = rows.min() - pad, rows.max() + 1 + pad, cols.min() - pad, cols.max() + 1 + pad
        if r0 < 0 or c0 < 0 or r1 > size or c1 > size:
            raise SystemExit("HEAD DETAIL ERROR: the tint '%s' reaches the texture's border" % tint["name"])
        w = weight[r0:r1, c0:c1, None]
        log = np.log(np.maximum(colour[r0:r1, c0:c1], 1e-4)).astype(np.float32)
        core = w[..., 0] > 0.5
        before = to_srgb(np.exp(log[core]).mean(0)) * 255.0
        if even > 0:
            coarse = blur(log, tint["even_finer_tx"])
            reach = w[..., 0] > 1e-3
            if tint.get("reach_tx", 0) > 0:
                reach = ndimage.binary_dilation(reach, iterations=int(tint["reach_tx"]))
            log = log + (w * np.float32(even)) * (membrane(coarse, reach, tint["hold_tx"]) - coarse)
        if "gain" in tint:
            log = log + w * np.log(np.asarray(tint["gain"], np.float32))
        if "saturation" in tint:
            mean = log.mean(-1, keepdims=True)
            log = mean + (1.0 + w * np.float32(tint["saturation"] - 1.0)) * (log - mean)
        colour[r0:r1, c0:c1] = np.where(w > 1e-3, np.exp(log), colour[r0:r1, c0:c1])
        after = to_srgb(np.exp(log[core]).mean(0)) * 255.0
        said.append({"name": tint["name"], "texels": int(core.sum()), "srgb_before": [round(float(x), 1) for x in before],
                     "srgb_after": [round(float(x), 1) for x in after]})
    return said


def zone_weights(size, zones):
    """Each zone's weight, 0 to 1 (float32): its polygon, the edge faded over the zone's feather_tx texels."""
    weights = []
    for zone in zones:
        inside = polygon_mask(size, zone["polygon"]).astype(np.float32)
        weights.append(np.clip(ndimage.gaussian_filter(inside, zone["feather_tx"], mode="nearest"), 0.0, 1.0))
    return weights


def zone_value(spec, zones, weights, name):
    """The spec's value of that name, as it is where no zone names it, else a map with each such zone's own value in it."""
    value = np.float32(spec[name])
    for zone, weight in zip(zones, weights):
        if name in zone:
            value = value * (1.0 - weight) + np.float32(zone[name]) * weight
    return value[..., None] if isinstance(value, np.ndarray) and value.ndim == 2 else value


def main(spec_path):
    spec = json.load(open(spec_path, encoding="utf-8"))
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    path = lambda p: p if os.path.isabs(p) else os.path.join(root, p)
    size = int(spec["size"])
    out = path(spec["out"])
    os.makedirs(out, exist_ok=True)
    report = {"spec": spec_path}

    mask = keep_out_mask(size, spec["keep_out"], spec["feather_tx"])
    zones = spec.get("zones", [])
    weights = zone_weights(size, zones)
    report["zones"] = [{"name": zone["name"], "texels": int((weight > 0.5).sum())} for zone, weight in zip(zones, weights)]

    # The colour: the MetaHuman's ratio to its surroundings, in the log of linear colour, clipped, into the face's.
    face = to_linear(load_rgb(path(spec["face_bc"]), size))
    # The lids' skin an open eye hardly shows: clean skin from the zone's edge, before anything is laid on the face.
    clean = spec.get("lid_clean")
    if clean:
        lid_inside, lid_weight = lid_zone(size, clean, path)
        log_face = np.log(np.maximum(face, 1e-4))
        reach = ndimage.binary_dilation(lid_inside, iterations=int(clean["reach_tx"])) if clean["reach_tx"] > 0 else lid_inside
        filled = membrane(log_face, reach, clean["hold_tx"])
        face = np.where(lid_inside[..., None], np.exp(log_face + lid_weight[..., None] * (filled - log_face)), face).astype(np.float32)
        mask = np.where(lid_inside, np.maximum(mask, np.float32(clean["mh_share"]) * lid_weight), mask).astype(np.float32)
        report["lid_clean"] = {"texels": int(lid_inside.sum()), "texels_full": int((lid_weight >= 1.0).sum())}
    # A zone's share of the face's own fine colour (its creases and spots): what is finer than fine_sigma_tx, in the log.
    for zone, weight in zip(zones, weights):
        if "face_colour_fine" in zone:
            log_face = np.log(np.maximum(face, 1e-4))
            own = log_face - blur(log_face, spec["fine_sigma_tx"])
            less = (1.0 - np.float32(zone["face_colour_fine"])) * weight[..., None]
            face = np.where(weight[..., None] > 0, np.exp(log_face - less * own), face).astype(np.float32)
    mh = to_linear(load_rgb(path(spec["mh_bc"]), size))
    log_mh = np.log(np.maximum(mh, 1e-4))
    fine = log_mh - blur(log_mh, spec["fine_sigma_tx"])
    mid = blur(log_mh, spec["fine_sigma_tx"]) - blur(log_mh, spec["mid_sigma_tx"])
    # Each band split into its lightness (the mean of the three channels' logs) and its hue (what is left): the MetaHuman's
    # beard shadow round the mouth is a hue (olive) the photo's face does not have, its spots are lighter than the photo's.
    def split(band, chroma_share):
        light = band.mean(-1, keepdims=True)
        return light + chroma_share * (band - light)
    detail = (zone_value(spec, zones, weights, "fine_share") * split(fine, spec["fine_chroma_share"])
              + zone_value(spec, zones, weights, "mid_share") * split(mid, spec["mid_chroma_share"]))
    lo, hi = spec["clip_log"]
    detail = np.clip(detail, lo, hi) * mask[..., None]
    colour = face * np.exp(detail)
    report["colour_detail_p1_p99"] = [round(float(np.percentile(detail, 1)), 3), round(float(np.percentile(detail, 99)), 3)]

    # The normal (DirectX, green down, both): the MetaHuman's finer than normal_sigma_tx, laid on the face's.
    fn = load_rgb(path(spec["face_n"]), size) * 2.0 - 1.0
    mn = load_rgb(path(spec["mh_n"]), size) * 2.0 - 1.0
    mn_xy = mn[..., :2] - blur(mn[..., :2], spec["normal_sigma_tx"])
    # Relief the delivery has and the photos do not, taken out of the face's own slopes before anything is laid on them.
    face_xy = fn[..., :2]
    if clean:
        filled = membrane(face_xy, lid_inside, clean["hold_tx"])
        face_xy = np.where(lid_inside[..., None], face_xy + lid_weight[..., None] * (filled - face_xy), face_xy).astype(np.float32)
    report["normal_smooth"] = []
    for patch in spec.get("normal_smooth", []):
        inside = polygon_mask(size, patch["polygon"])
        face_xy, before, after = smooth_patch(face_xy, inside, patch["keep_finer_tx"])
        report["normal_smooth"].append({"name": patch["name"], "texels": int(inside.sum()),
                                        "coarse_slope_rms_before": before, "coarse_slope_rms_after": after})
    # A zone's creases drawn in the colour: where the face's own relief has a crease that runs across the face, the colour
    # is darkened by the crease's depth. Under a soft light the relief alone draws little of a line the photos show.
    report["crease_shade"] = []
    for zone, weight in zip(zones, weights):
        if "crease_shade" in zone:
            rows, cols = np.nonzero(weight > 0)
            r0, r1, c0, c1 = rows.min(), rows.max() + 1, cols.min(), cols.max() + 1
            depth = np.minimum(crease_depth(face_xy[r0:r1, c0:c1, 1], zone["crease_tx"]), 0.0)
            shade = np.clip(np.float32(zone["crease_shade"]) * depth, np.float32(zone["crease_floor"]), 0.0) * weight[r0:r1, c0:c1]
            colour[r0:r1, c0:c1] = np.where(shade[..., None] < 0, colour[r0:r1, c0:c1] * np.exp(shade)[..., None],
                                            colour[r0:r1, c0:c1])
            report["crease_shade"].append({"name": zone["name"], "texels_shaded": int((shade < -0.02).sum()),
                                           "deepest_tx": round(float(depth.min()), 3), "darkest": round(float(shade.min()), 3)})
    # A place whose colour differs from the photos', put right where it is, before the folds are drawn over it.
    if "tints" in spec:
        report["tints"] = apply_tints(colour, spec["tints"], size)
    # A fold the photos have and the face's maps lack, drawn along its line: in the colour here, in the relief below.
    folds = [(fold, fold_maps(size, fold)) for fold in spec.get("folds", []) + spec.get("lines", [])]
    report["folds"] = []
    for fold, ((r0, r1, c0, c1), shade, _) in folds:
        colour[r0:r1, c0:c1] = colour[r0:r1, c0:c1] * np.exp(shade[..., None] * np.asarray(fold.get("shade_rgb", [1, 1, 1]), np.float32))
        report["folds"].append({"name": fold["name"], "texels_shaded": int((shade < -0.02).sum()), "darkest": round(float(shade.min()), 3)})
    # The skin's tone: one gain a channel on the linear colour, the face's and the body's alike, so that they still meet.
    tone = np.asarray(spec["tone_gain"], np.float32) if "tone_gain" in spec else None
    if tone is not None:
        colour = colour * tone
        report["tone_gain"] = [float(g) for g in tone]
    Image.fromarray((to_srgb(colour) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "T_Face_BC.png"))

    k = zone_value(spec, zones, weights, "normal_share") * mask[..., None]
    # The face's own relief (its wrinkles and folds) deepened by face_normal_gain, then the MetaHuman's fine detail on it.
    xy = zone_value(spec, zones, weights, "face_normal_gain") * face_xy + k * mn_xy
    # A zone's share of the MetaHuman's pores, apart from its lines: its normal finer than the zone's pores_tx.
    for zone, weight in zip(zones, weights):
        if "normal_pores_share" in zone:
            pores = mn_xy - blur(mn_xy, zone["pores_tx"])
            more = np.float32(zone["normal_pores_share"] - zone.get("normal_share", spec["normal_share"]))
            xy = xy + (weight[..., None] * more * mask[..., None]) * pores
    # A zone's pores keep their own gain: the face's slopes finer than its pores_tx.
    for zone, weight in zip(zones, weights):
        if "face_pores_gain" in zone:
            pores = face_xy - blur(face_xy, zone["pores_tx"])
            more = np.float32(zone["face_pores_gain"] - zone.get("face_normal_gain", spec["face_normal_gain"]))
            xy = xy + (weight[..., None] * more) * pores
    for (fold, ((r0, r1, c0, c1), _, slopes)), said in zip(folds, report["folds"]):
        xy[r0:r1, c0:c1] = xy[r0:r1, c0:c1] + slopes
        said["steepest"] = round(float(np.abs(slopes).max()), 3)
    z = np.sqrt(np.clip(1.0 - np.clip((xy ** 2).sum(-1), 0.0, 0.999), 0.0, 1.0))
    n = np.concatenate([xy, z[..., None]], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    report["normal_detail_rms"] = round(float(np.sqrt((mn_xy ** 2 * mask[..., None] ** 2).sum(-1).mean())), 4)
    Image.fromarray(((n * 0.5 + 0.5) * 255 + 0.5).clip(0, 255).astype(np.uint8)).save(os.path.join(out, "T_Face_N.png"))

    body = os.path.join(os.path.dirname(path(spec["face_bc"])), "T_Body_BC.png")
    if os.path.exists(body) and tone is not None:
        toned = to_linear(np.asarray(Image.open(body).convert("RGB"), np.float32) / 255.0) * tone
        Image.fromarray((to_srgb(toned) * 255 + 0.5).astype(np.uint8)).save(os.path.join(out, "T_Body_BC.png"))
        report["body_bc"] = body
    elif os.path.exists(body):
        shutil.copyfile(body, os.path.join(out, "T_Body_BC.png"))
        report["body_bc"] = body
    # Preview crops (sRGB), the face's before and after: spec "previews", [u0, v0, u1, v1] each.
    before = Image.open(path(spec["face_bc"])).convert("RGB")
    after = Image.open(os.path.join(out, "T_Face_BC.png"))
    for i, (u0, v0, u1, v1) in enumerate(spec.get("previews", [])):
        box = tuple(int(round(x * size)) for x in (u0, v0, u1, v1))
        a, b = before.crop(box), after.crop(box)
        sheet = Image.new("RGB", (a.width * 2 + 8, a.height), (20, 20, 20))
        sheet.paste(a, (0, 0))
        sheet.paste(b, (a.width + 8, 0))
        sheet.save(os.path.join(out, f"preview_{i}.png"))
    Image.fromarray((mask * 255).astype(np.uint8)).resize((1024, 1024)).save(os.path.join(out, "mask_detail.png"))
    with open(os.path.join(out, "detail.json"), "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=1)
    print("HEAD DETAIL OK: " + json.dumps(report))


if __name__ == "__main__":
    main(sys.argv[1])
