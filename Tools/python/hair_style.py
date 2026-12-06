"""A groom's strands styled by a spec (Specs/hair/hairloss_combed.json; Tools/hair-style.ps1, decision 277): every strand laid
along the skin in the comb's direction as a thin layer, shorter where the spec says, cut at the hairline, and thin places
filled by copies of the strands around them; with the spec's "front", thin hair in front of the top's (decision 293); with
its "reshape", brows whose ends are thinned out and whose roots come down along the skin (decision 296); with the flow's
"far_side", the top's hair turned down where it reaches the far side of the head, with "thicken", more strands on the sides
and the back, and with "tone", a tone for each strand by where its root is, written as the strand's colour (decision 299);
with the flow's "back", the top's hair behind the part turned down as the skin turns from facing up (decision 300); with
the length's "floor_cm", a least length for the strands over the nape (decision 301); with the flow's "sides", the sides' hair
swept back, and with the edge's "nape", a raised and thinned line over the neck (decision 396); with the length's "top_share",
the top's own share of a strand's length, and the tone's "top", a tone of its own for the top's hair (decision 399); with
"temple", the temples' hair brought forward to a line, and with "clear_cm" in "front" or "temple", no root in front of the
line (decision 400); with the edge's "ear", the strands laid on the skull without the ear and cut round it (decision 413);
with "thin", a share of the top's strands taken out, and with "tuft", sparse hair in front of the front's line that grows
longer and denser behind it (decision 425).
Plain Python with numpy and scipy, no editor:

  python hair_style.py <spec.json> <strands in .sgs> <face surface .sms> <strands out .sgs> <report .json>

The strands file and the surface come from USandboxGroomStrands (export_strands, export_mesh_surface); the strands written
go back through replace_strands. A strand keeps its own point count; a copy takes its donor's."""

import json
import math
import os
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hair_scalp  # noqa: E402
import hair_strands  # noqa: E402


# How far over the skin a strand's point other than its root is kept at least: a fixed tolerance of the arithmetic, not a
# look (a strand's height is the spec's "lift").
SKIN_CLEARANCE_CM = 0.02


def unit(v):
    n = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(n, 1e-9)


def on_plane(v, normal):
    return v - np.einsum("ij,ij->i", v, normal)[:, None] * normal


def turn(v, normal, angle_rad):
    """v (on the plane of normal) turned about normal by angle."""
    return v * np.cos(angle_rad)[:, None] + np.cross(normal, v) * np.sin(angle_rad)[:, None]


def length_share(z, spec):
    if "share" in spec:
        return np.full(len(z), float(spec["share"]))
    top, sides = spec["top_from_z"], spec["sides_below_z"]
    # "top_share": the top's own share (1 without it: the strands of the top as long as the groom has them)
    top_share = float(spec.get("top_share", 1.0))
    share = np.where(z >= top, top_share, np.where(z <= sides, spec["sides_share"],
                     spec["sides_share"] + (z - sides) / (top - sides) * (top_share - spec["sides_share"])))
    return np.where(z < spec["nape_below_z"], np.minimum(share, spec["nape_share"]), share)


def floored(wanted, z, spec):
    """With the length's "floor_cm": no strand with a root at "floor_whole_below_z" or lower is asked to be shorter than that
    (the cut at the hairline still shortens it), none of it at "floor_none_above_z" or higher and in proportion between. The
    groom's own strands grow short toward the nape, and with as many roots the hair there covered the skin half as much as
    above it: a light strip over the nape (decision 301)."""
    if "floor_cm" not in spec:
        return wanted
    share = np.clip((spec["floor_none_above_z"] - z) / (spec["floor_none_above_z"] - spec["floor_whole_below_z"]), 0.0, 1.0)
    return np.maximum(wanted, spec["floor_cm"] * share)


def comb_of(roots, flow):
    """The comb's direction for each strand, by where its root is. Above top_from_z, between the far side and the part's
    line (part_x_cm on part_sign's side), the hair goes across the top to the far side ("across", its x turned away from
    part_sign's side), and turns to "behind" over crown_fade_cm before crown_y and is "behind" past it. The part's own side
    and everything below top_from_z (the sides, the back, the nape) go "down". Where the two meet, a strand starts "along"
    the line: within part_soft_cm of it from part_front_y back to part_back_y (the part one sees), within seam_soft_cm
    behind that (where the two flows close over the line and no part is to be seen)."""
    if flow.get("mode") == "own":
        # every strand keeps its own direction (brows): no comb
        return np.zeros_like(roots), np.zeros(len(roots), dtype=bool)
    if flow.get("mode") == "outward":
        # brows: "outward" with its x turned away from the face's middle on each side
        comb = np.broadcast_to(np.asarray(flow["outward"], dtype=np.float64), roots.shape).copy()
        comb[:, 0] *= np.sign(roots[:, 0])
        return comb, np.zeros(len(roots), dtype=bool)
    sign = float(flow["part_sign"])
    across = np.asarray(flow["across"], dtype=np.float64) * np.array([sign, 1.0, 1.0])
    back = np.asarray(flow["behind"], dtype=np.float64)
    along = np.asarray(flow["along"], dtype=np.float64)
    comb = np.broadcast_to(np.asarray(flow["down"], dtype=np.float64), roots.shape).copy()
    if "sides" in flow:
        # the hair that goes down is swept back on the sides: "sweep" for a root up to whole_to_deg from the front, "down"
        # from none_from_deg on (the back of the head), turning from one to the other between them
        sides = flow["sides"]
        angle, _ = hair_scalp.place(roots)
        share = np.clip((sides["none_from_deg"] - angle) / (sides["none_from_deg"] - sides["whole_to_deg"]), 0.0, 1.0)
        share = (share * share * (3.0 - 2.0 * share))[:, None]
        comb = comb * (1.0 - share) + np.asarray(sides["sweep"], dtype=np.float64) * share
    x, y, z = roots[:, 0] * sign, roots[:, 1], roots[:, 2]
    upper = z >= flow["top_from_z"]
    top = upper & (x <= flow["part_x_cm"])
    to_crown = np.clip((y - flow["crown_y"]) / flow["crown_fade_cm"], 0.0, 1.0)[:, None]
    comb[top] = to_crown[top] * across + (1.0 - to_crown[top]) * back
    # where the top's hair meets the part's side, a strand starts along the line: within part_soft_cm of it on the part,
    # within seam_soft_cm behind it, where nothing is to be seen of a part
    width = np.where(y >= flow["part_back_y"], flow["part_soft_cm"], flow["seam_soft_cm"])
    soft = np.clip(np.abs(x - flow["part_x_cm"]) / width, 0.0, 1.0)[:, None]
    seam = upper & (y <= flow["part_front_y"]) & (y >= flow["crown_y"])
    comb[seam] = soft[seam] * comb[seam] + (1.0 - soft[seam]) * along
    return comb, top


def far_side_comb(comb, top, points, normal, flow):
    """With the flow's "far_side": the top's hair, combed across, turns to that side's "down" where it reaches the far side
    of the head, by how much the skin under it faces up: across where the normal's up share is "up_whole" or more, down at
    "up_none" or less. Without it the comb across, laid on a skin that faces sideways, points at that side's widest place
    from all around it and the strands meet there in a fan (the owner's "strange growth" over the right ear, decision 299)."""
    far = flow.get("far_side")
    if far is None:
        return comb
    share = np.clip((far["up_whole"] - normal[:, 2]) / (far["up_whole"] - far["up_none"]), 0.0, 1.0)
    share = share * share * (3.0 - 2.0 * share) * (top & (points[:, 0] * float(flow["part_sign"]) < 0.0))
    return comb * (1.0 - share)[:, None] + np.asarray(far["down"], dtype=np.float64) * share[:, None]


def back_comb(comb, upper, points, normal, flow):
    """With the flow's "back": behind the part one sees, the hair of the top (a root at top_from_z or above, on the part's
    half of the head; the far half is far_side's) turns to "down" as the skin under it turns from facing up to facing back
    or sideways: its own comb where the normal's up share is "up_whole" or more, down at "up_none" or less; nothing of it at
    "from_y" and in front of it, all of it at "whole_y" and behind. Without it the strands that start along the part's line
    run straight back over the rounded back of the head, across the hair of the back that goes down, and end together in a
    point: a dark tuft seen from behind (decision 300)."""
    back = flow.get("back")
    if back is None:
        return comb
    share = np.clip((back["up_whole"] - normal[:, 2]) / (back["up_whole"] - back["up_none"]), 0.0, 1.0)
    share = share * share * (3.0 - 2.0 * share) * (upper & (points[:, 0] * float(flow["part_sign"]) >= 0.0))
    share = share * np.clip((back["from_y"] - points[:, 1]) / (back["from_y"] - back["whole_y"]), 0.0, 1.0)
    return comb * (1.0 - share)[:, None] + np.asarray(back["down"], dtype=np.float64) * share[:, None]


def lay(scalp, roots, own, lengths, counts, flow, lift, rng):
    """Each strand marched along the skin from its root: its first direction its comb's, with some of its own, its height
    over the skin rising at the slope up to its cap; every step laid on the skin again under it and drawn a little toward its
    comb (so a strand that goes over the side of the head turns down with it)."""
    _, normal = scalp.nearest(roots)
    comb, of_top = comb_of(roots, flow)
    of_upper = roots[:, 2] >= flow["top_from_z"] if "back" in flow else None
    combed = on_plane(back_comb(far_side_comb(comb, of_top, roots, normal, flow), of_upper, roots, normal, flow), normal)
    own_flat = unit(on_plane(own, normal))
    direction = combed + flow["keep_own"] * own_flat
    weak = np.linalg.norm(direction, axis=1) < 0.2
    direction[weak] = own_flat[weak]
    direction = unit(direction)
    direction = turn(direction, normal, np.radians(rng.normal(0.0, flow["spread_deg"], len(roots))))
    top = roots[:, 2] >= lift["top_from_z"]
    cap = np.where(top, lift["cap_cm_top"], lift["cap_cm_sides"]) * rng.uniform(*lift["cap_share"], len(roots))
    slope = math.tan(math.radians(lift["slope_deg"]))
    step = lengths / np.maximum(counts - 1, 1)

    most = int(counts.max())
    path = np.zeros((len(roots), most, 3))
    path[:, 0] = roots
    point = roots.copy()
    for k in range(1, most):
        ahead = point + direction * step[:, None]
        under, normal = scalp.nearest(ahead)
        height = np.minimum(k * step * slope, cap)
        nxt = under + normal * height[:, None]
        direction = unit(on_plane(direction, normal) + flow["follow"] * on_plane(back_comb(far_side_comb(comb, of_top, nxt, normal, flow), of_upper, nxt, normal, flow), normal))
        direction = turn(direction, normal, np.radians(rng.normal(0.0, flow["wander_deg"], len(roots))))
        # the step's own length kept: laid on the skin, a step can come out longer or shorter than asked
        nxt = point + unit(nxt - point) * step[:, None]
        path[:, k] = nxt
        point = nxt
    return path


def tone_of(roots, tone, rng, flow=None):
    """The spec's "tone": each strand's share of the material's second colour, by where its root is from the front of the
    head to the back ("y_cm" rising, "share" at each, straight between and flat beyond), with a spread of its own for each
    strand so that the two colours mix where they meet. Written as the strand's colour, which the MetaHuman's hair material
    blends its Ombre colour in by (decision 299)."""
    share = np.interp(roots[:, 1], tone["y_cm"], tone["share"])
    if "top" in tone:
        # the top's hair, between the part and the far side, has a share of its own: all of it for a root at "whole_z" or
        # higher, none at "from_z" or lower. On the photos the hair combed across the top is an ashen band, darker than
        # the temples beside it
        top = tone["top"]
        weight = np.clip((roots[:, 2] - top["from_z"]) / (top["whole_z"] - top["from_z"]), 0.0, 1.0)
        weight = weight * (roots[:, 0] * float(flow["part_sign"]) <= flow["part_x_cm"])
        share = share * (1.0 - weight) + top["share"] * weight
    return np.clip(share + rng.normal(0.0, tone["spread"], len(roots)), 0.0, 1.0)


def hairline(roots, edge):
    """The lowest root's height (the share's quantile) in each bin of the angle about the vertical."""
    angle, z = hair_scalp.place(roots)
    bins = np.arange(0.0, 180.0 + edge["bin_deg"], edge["bin_deg"])
    lowest = np.full(len(bins) - 1, np.nan)
    for i in range(len(bins) - 1):
        inside = (angle >= bins[i]) & (angle < bins[i + 1])
        if inside.sum() >= 20:
            lowest[i] = np.quantile(z[inside], edge["hairline_share"])
    # a bin without roots takes its neighbours'
    known = ~np.isnan(lowest)
    lowest = np.interp(np.arange(len(lowest)), np.flatnonzero(known), lowest[known])
    return bins, lowest


def nape_line(bins, lowest, edge):
    """With the edge's "nape": the line the hair ends at over the neck, where it is higher than the lowest roots. By the
    angle about the vertical ("angle_deg" rising, "line_z" at each, straight between and flat beyond); in front of the first
    angle the hairline is the roots'. The wardrobe's haircut has its lowest roots along one level line round the back of
    the head, 2 cm lower than the photos' hair ends, with a square corner behind each ear."""
    nape = edge.get("nape")
    if nape is None:
        return lowest
    centre = 0.5 * (bins[:-1] + bins[1:])
    line = np.interp(centre, nape["angle_deg"], nape["line_z"])
    return np.where(centre >= nape["angle_deg"][0], np.maximum(lowest, line), lowest)


def nape_fade(roots, bins, line, edge, rng):
    """With the edge's "nape": which strands stay. One whose root is under the line stays by chance, less often the further
    under it, never from "fade_cm" under it on: the hair thins out toward the neck and does not end in a cut line."""
    nape = edge["nape"]
    angle, z = hair_scalp.place(roots)
    depth = line[np.clip(np.searchsorted(bins, angle) - 1, 0, len(line) - 1)] - z
    return (angle < nape["angle_deg"][0]) | (rng.uniform(size=len(roots)) < np.clip(1.0 - depth / nape["fade_cm"], 0.0, 1.0))


def ear_skin(scalp, roots, ear):
    """The edge's "ear": which points of the skin are an ear and the bare skin round it: within the ear's angles about the
    vertical ("deg") and its heights ("z_cm"), further than "bare_cm" from every root of the groom. The strands are laid on
    the skin without them. Laid on the ear as well, a strand that came down to it was pushed back by the ear's own surface
    and went round the ear in an arc, across the hair behind it: a fold of hair over each ear (decision 413)."""
    angle, z = hair_scalp.place(scalp.points)
    distance, _ = cKDTree(roots).query(scalp.points)
    return (angle >= ear["deg"][0]) & (angle <= ear["deg"][1]) & (z >= ear["z_cm"][0]) & (z <= ear["z_cm"][1]) & (distance > ear["bare_cm"])


def below_line(path, counts, bins, lowest, edge, feather=None, grown=None):
    """For each strand, the length it may have before a point goes under the hairline (its full length if none does).
    feather: for each strand, how much further under the line it may go (the nape's uneven edge). grown, with the edge's
    "ear": the skin the strands are laid on and a tree of the groom's roots: a point within the ear's angles and heights
    whose place on that skin is further than "clear_cm" from every root is under the line as well, so that the hair ends
    that far outside the skin it grows from, all round the ear (decision 413)."""
    angle, z = hair_scalp.place(path.reshape(-1, 3))
    angle = angle.reshape(path.shape[:2])
    z = z.reshape(path.shape[:2])
    index = np.clip(np.searchsorted(bins, angle) - 1, 0, len(lowest) - 1)
    margin = np.where((angle >= edge["ear_deg"][0]) & (angle <= edge["ear_deg"][1]), edge["ear_margin_cm"], edge["other_margin_cm"])
    if feather is not None:
        margin = margin + feather[:, None]
    under = z < lowest[index] - margin
    if grown is not None:
        ear = edge["ear"]
        laid_on, rooted = grown
        skin, _ = laid_on.nearest(path.reshape(-1, 3))
        far = (rooted.query(skin)[0] > ear["clear_cm"]).reshape(path.shape[:2])
        under |= far & (angle >= ear["deg"][0]) & (angle <= ear["deg"][1]) & (z >= ear["z_cm"][0]) & (z <= ear["z_cm"][1])
    under &= np.arange(path.shape[1])[None, :] < counts[:, None]
    under[:, 0] = False
    first = np.where(under.any(axis=1), under.argmax(axis=1), -1)
    return first


def thicken(scalp, roots, thick, bins, lowest, rng):
    """The spec's "thicken": the hair of the sides and the back made thicker by copies of its own strands, "times_more" of
    them for each strand on average (drawn) with a root at "whole_below_z" or lower, none at "none_above_z" or higher and in
    proportion between (the top keeps its own thin hair); each copy's root moved along the skin by about "jitter_cm". Thin
    hair stays thinner than thick hair and the hairline stays where it is: a copy whose root comes out under the lowest
    roots at its angle is dropped (decision 299)."""
    share = thick["times_more"] * np.clip((thick["none_above_z"] - roots[:, 2]) / (thick["none_above_z"] - thick["whole_below_z"]), 0.0, 1.0)
    donor = np.repeat(np.arange(len(roots)), rng.poisson(share))
    new_roots, _ = scalp.nearest(roots[donor] + rng.normal(0.0, thick["jitter_cm"], (len(donor), 3)))
    angle, z = hair_scalp.place(new_roots)
    keep = z >= lowest[np.clip(np.searchsorted(bins, angle) - 1, 0, len(lowest) - 1)]
    return new_roots[keep], donor[keep]


def in_band(roots, band):
    """Brows: the roots within half_height_cm of each brow's middle line (each side's median height of the roots in bins of
    bin_cm along x, as wide as the face's middle to the brow's end)."""
    keep = np.zeros(len(roots), dtype=bool)
    for side in (1.0, -1.0):
        mine = roots[:, 0] * side > 0
        x = np.abs(roots[mine, 0])
        z = roots[mine, 2]
        edges = np.arange(x.min(), x.max() + band["bin_cm"], band["bin_cm"])
        centres = []
        middles = []
        for i in range(len(edges) - 1):
            inside = (x >= edges[i]) & (x < edges[i + 1])
            if inside.sum() >= 5:
                centres.append(0.5 * (edges[i] + edges[i + 1]))
                middles.append(np.median(z[inside]))
        middle = np.interp(x, centres, middles)
        keep[np.flatnonzero(mine)] = np.abs(z - middle) <= band["half_height_cm"]
    return keep


def reshape(roots, shape):
    """Brows: which of the roots stay and how far each comes down, by how far it is from the face's middle (|x|, cm). A
    root stays by chance (drawn from the shape's own seed): never nearer the middle than keep_from_cm[0], always from
    keep_from_cm[1] on, always up to keep_to_cm[0], never beyond keep_to_cm[1] (the brow's two ends thin out). It comes
    down by the line through x_cm and down_cm (flat beyond its ends)."""
    x = np.abs(roots[:, 0])
    ramp = lambda t: np.clip(t, 0.0, 1.0) ** 2 * (3.0 - 2.0 * np.clip(t, 0.0, 1.0))
    share = (ramp((x - shape["keep_from_cm"][0]) / (shape["keep_from_cm"][1] - shape["keep_from_cm"][0]))
             * (1.0 - ramp((x - shape["keep_to_cm"][0]) / (shape["keep_to_cm"][1] - shape["keep_to_cm"][0]))))
    keep = np.random.default_rng(shape["seed"]).uniform(size=len(roots)) < share
    return keep, np.interp(x, shape["x_cm"], shape["down_cm"])


def clone(scalp, roots, fill_spec, rng):
    """Copies of the strands, clone_share of them for each strand on average (drawn), each root moved along the skin by about
    jitter_cm: a thicker brow of its own shape."""
    donor = np.repeat(np.arange(len(roots)), rng.poisson(fill_spec["clone_share"], len(roots)))
    moved = roots[donor] + rng.normal(0.0, fill_spec["jitter_cm"], (len(donor), 3))
    new_roots, _ = scalp.nearest(moved)
    return new_roots, donor, 0.0, 0


def fill(scalp, positions, corners, roots, fill_spec, rng):
    """New roots where the roots are thinner than the reference band's density, inside the region; and each one's donor."""
    from scipy.spatial import cKDTree

    tree = cKDTree(roots)
    radius = fill_spec["radius_cm"]
    area = math.pi * radius * radius
    band = (roots[:, 2] >= fill_spec["reference_min_z"]) & (roots[:, 1] >= fill_spec["reference_y"][0]) & (roots[:, 1] <= fill_spec["reference_y"][1])
    target = fill_spec["target_share"] * float(np.median([len(n) for n in tree.query_ball_point(roots[band], radius)])) / area

    a, b, c = (positions[corners[:, i]] for i in range(3))
    centre = (a + b + c) / 3.0
    normal = np.cross(c - a, b - a)
    tri_area = 0.5 * np.linalg.norm(normal, axis=1)
    outward = np.einsum("ij,ij->i", normal, centre - np.array([0.0, 0.0, 158.0])) > 0
    region = outward & (centre[:, 2] >= fill_spec["region_min_z"]) & (centre[:, 1] <= fill_spec["region_max_y"])
    total = tri_area[region].sum()
    wanted = rng.poisson(total * target)
    pick = rng.choice(np.flatnonzero(region), size=wanted, p=tri_area[region] / total)
    u, v = rng.random(wanted), rng.random(wanted)
    flip = u + v > 1.0
    u[flip], v[flip] = 1.0 - u[flip], 1.0 - v[flip]
    candidates = a[pick] + (b[pick] - a[pick]) * u[:, None] + (c[pick] - a[pick]) * v[:, None]
    have = np.array([len(n) for n in tree.query_ball_point(candidates, radius)]) / area
    keep = rng.random(wanted) < np.clip(1.0 - have / target, 0.0, 1.0)
    new_roots, _ = scalp.nearest(candidates[keep])
    _, donor = tree.query(new_roots)
    return new_roots, donor, target, int(region.sum())


def front_fill(scalp, positions, corners, roots, all_roots, fill_spec, front, rng):
    """Thin hair in front of the top's (the spec's "front"): new roots between a front line (its y by the distance from
    the head's middle, or from centre_x_cm; line_x_cm and line_y_cm) and the last of behind_cm behind it, above min_z.
    The density wanted is the fill's reference band's times a share by the distance behind the line (behind_cm, share),
    and roots are added where the roots there (the groom's and the fill's) are thinner than that. A new strand is a copy
    of the groom's strand nearest to it. Its own random stream, so that the strands styled without it stay as they are
    to the bit."""
    from scipy.spatial import cKDTree

    radius = front["radius_cm"]
    area = math.pi * radius * radius
    tree = cKDTree(roots)
    band = (roots[:, 2] >= fill_spec["reference_min_z"]) & (roots[:, 1] >= fill_spec["reference_y"][0]) & (roots[:, 1] <= fill_spec["reference_y"][1])
    reference = float(np.median([len(n) for n in tree.query_ball_point(roots[band], fill_spec["radius_cm"])])) / (math.pi * fill_spec["radius_cm"] ** 2)
    line_x, line_y = np.asarray(front["line_x_cm"], float), np.asarray(front["line_y_cm"], float)
    mid = float(front.get("centre_x_cm", 0.0))
    behind_cm, share = np.asarray(front["behind_cm"], float), np.asarray(front["share"], float)

    a, b, c = (positions[corners[:, i]] for i in range(3))
    centre = (a + b + c) / 3.0
    normal = np.cross(c - a, b - a)
    tri_area = 0.5 * np.linalg.norm(normal, axis=1)
    outward = np.einsum("ij,ij->i", normal, centre - np.array([0.0, 0.0, 158.0])) > 0
    behind = np.interp(np.abs(centre[:, 0] - mid), line_x, line_y) - centre[:, 1]
    region = outward & (centre[:, 2] >= front["min_z"]) & (np.abs(centre[:, 0] - mid) <= line_x[-1]) & (behind >= -0.5) & (behind <= behind_cm[-1] + 0.5)
    total = tri_area[region].sum()
    most = reference * share.max()
    wanted = rng.poisson(total * most)
    pick = rng.choice(np.flatnonzero(region), size=wanted, p=tri_area[region] / total)
    u, v = rng.random(wanted), rng.random(wanted)
    flip = u + v > 1.0
    u[flip], v[flip] = 1.0 - u[flip], 1.0 - v[flip]
    candidates = a[pick] + (b[pick] - a[pick]) * u[:, None] + (c[pick] - a[pick]) * v[:, None]
    behind = np.interp(np.abs(candidates[:, 0] - mid), line_x, line_y) - candidates[:, 1]
    inside = (np.abs(candidates[:, 0] - mid) <= line_x[-1]) & (behind >= 0.0) & (behind <= behind_cm[-1])
    target = reference * np.interp(behind, behind_cm, share)
    have = np.array([len(n) for n in cKDTree(all_roots).query_ball_point(candidates, radius)]) / area
    keep = inside & (rng.random(wanted) < np.clip((target - have) / most, 0.0, 1.0))
    new_roots, _ = scalp.nearest(candidates[keep])
    _, donor = tree.query(new_roots)
    by_cm = {}
    for d0 in np.arange(0.0, behind_cm[-1], 1.0):
        tri = region & (np.interp(np.abs(centre[:, 0] - mid), line_x, line_y) - centre[:, 1] >= d0) & (np.interp(np.abs(centre[:, 0] - mid), line_x, line_y) - centre[:, 1] < d0 + 1.0)
        b_new = np.interp(np.abs(new_roots[:, 0] - mid), line_x, line_y) - new_roots[:, 1]
        b_all = np.interp(np.abs(all_roots[:, 0] - mid), line_x, line_y) - all_roots[:, 1]
        there = (np.abs(all_roots[:, 0] - mid) <= line_x[-1]) & (all_roots[:, 2] >= front["min_z"]) & (b_all >= d0) & (b_all < d0 + 1.0)
        if tri.any():
            by_cm["%g to %g cm behind the line" % (d0, d0 + 1.0)] = {
                "before_per_cm2": round(float(there.sum() / tri_area[tri].sum()), 1),
                "after_per_cm2": round(float((there.sum() + ((b_new >= d0) & (b_new < d0 + 1.0)).sum()) / tri_area[tri].sum()), 1)}
    return new_roots, donor, {"added": int(len(new_roots)), "reference_per_cm2": round(reference, 1), "by_distance": by_cm}


def temple_fill(scalp, positions, corners, roots, all_roots, temple, rng):
    """The hair of the temples brought forward to a line (the spec's "temple"): new roots on the sides of the head, from
    min_abs_x_cm out from the middle, between a front line (its y by the height, level_z and line_y_cm, flat beyond) and
    the last of behind_cm behind it. The density wanted is that of the sides' hair as it is styled (the median round the
    roots of the reference: the sides between reference_z and reference_y) times a share by the distance behind the line
    (behind_cm, share), none of it at from_z or lower and all of it from whole_z up, and roots are added where the roots
    there (the groom's, the fill's, the thickening's) are thinner than that. A new strand is a copy of the groom's strand
    nearest to it. Its own random stream, so that the strands styled without it stay as they are to the bit."""
    from scipy.spatial import cKDTree

    radius = temple["radius_cm"]
    area = math.pi * radius * radius
    every = cKDTree(all_roots)
    side = np.abs(all_roots[:, 0]) >= temple["min_abs_x_cm"]
    band = (side & (all_roots[:, 2] >= temple["reference_z"][0]) & (all_roots[:, 2] <= temple["reference_z"][1])
            & (all_roots[:, 1] >= temple["reference_y"][0]) & (all_roots[:, 1] <= temple["reference_y"][1]))
    reference = float(np.median([len(n) for n in every.query_ball_point(all_roots[band], radius)])) / area
    level_z, line_y = np.asarray(temple["level_z"], float), np.asarray(temple["line_y_cm"], float)
    behind_cm, share = np.asarray(temple["behind_cm"], float), np.asarray(temple["share"], float)

    def behind_of(points):
        return np.interp(points[:, 2], level_z, line_y) - points[:, 1]

    def inside_of(points, margin):
        behind = behind_of(points)
        return ((np.abs(points[:, 0]) >= temple["min_abs_x_cm"]) & (points[:, 2] >= temple["from_z"])
                & (behind >= -margin) & (behind <= behind_cm[-1] + margin))

    a, b, c = (positions[corners[:, i]] for i in range(3))
    centre = (a + b + c) / 3.0
    normal = np.cross(c - a, b - a)
    tri_area = 0.5 * np.linalg.norm(normal, axis=1)
    outward = np.einsum("ij,ij->i", normal, centre - np.array([0.0, 0.0, 158.0])) > 0
    region = outward & inside_of(centre, 0.5)
    total = tri_area[region].sum()
    most = reference * share.max()
    wanted = rng.poisson(total * most)
    pick = rng.choice(np.flatnonzero(region), size=wanted, p=tri_area[region] / total)
    u, v = rng.random(wanted), rng.random(wanted)
    flip = u + v > 1.0
    u[flip], v[flip] = 1.0 - u[flip], 1.0 - v[flip]
    candidates = a[pick] + (b[pick] - a[pick]) * u[:, None] + (c[pick] - a[pick]) * v[:, None]
    whole = np.clip((candidates[:, 2] - temple["from_z"]) / (temple["whole_z"] - temple["from_z"]), 0.0, 1.0)
    target = reference * np.interp(behind_of(candidates), behind_cm, share) * whole
    have = np.array([len(n) for n in every.query_ball_point(candidates, radius)]) / area
    keep = inside_of(candidates, 0.0) & (rng.random(wanted) < np.clip((target - have) / most, 0.0, 1.0))
    new_roots, _ = scalp.nearest(candidates[keep])
    _, donor = cKDTree(roots).query(new_roots)
    return new_roots, donor, {"added": int(len(new_roots)), "reference_per_cm2": round(reference, 1)}


def thin_out(all_roots, thin, flow, rng):
    """The spec's "thin": which strands stay when the top's hair is made thinner. A root at "whole_z" or higher on the
    top (between the part and the far side, as the tone's top) stays with the chance "keep" has at its y ("y_cm" rising,
    straight between and flat beyond); at "from_z" or lower every strand stays, between them in proportion. On the photos
    from the front the scalp shows through the top's hair, the more the nearer the front."""
    keep = np.interp(all_roots[:, 1], thin["y_cm"], thin["keep"])
    weight = np.clip((all_roots[:, 2] - thin["from_z"]) / (thin["whole_z"] - thin["from_z"]), 0.0, 1.0)
    weight = weight * (all_roots[:, 0] * float(flow["part_sign"]) <= flow["part_x_cm"])
    return rng.random(len(all_roots)) < 1.0 - weight * (1.0 - keep)


def hairline_clear(all_roots, spec):
    """With "clear_cm" in the spec's "front" or "temple": no strand whose root is further than that in front of the part's
    line (the front's by the distance from the head's middle, the temple's by the height). The groom's own roots thin out
    over 2 to 3 cm before they end; a hairline that is a line has bare skin in front of it."""
    stays = np.ones(len(all_roots), dtype=bool)
    x, y, z = np.abs(all_roots[:, 0]), all_roots[:, 1], all_roots[:, 2]
    front = spec.get("front", {})
    if "clear_cm" in front:
        line_x = np.asarray(front["line_x_cm"], float)
        before = y - np.interp(x, line_x, front["line_y_cm"])
        stays &= ~((x <= line_x[-1]) & (z >= front["min_z"]) & (before > front["clear_cm"]))
    temple = spec.get("temple", {})
    if "clear_cm" in temple:
        before = y - np.interp(z, temple["level_z"], temple["line_y_cm"])
        stays &= ~((x >= temple["min_abs_x_cm"]) & (z >= temple["whole_z"]) & (before > temple["clear_cm"]))
    return stays


def main(spec_path, strands_in, surface_in, strands_out, report_out):
    with open(spec_path, encoding="utf-8") as handle:
        spec = json.load(handle)
    rng = np.random.default_rng(spec["seed"])
    positions, corners = hair_scalp.read_surface(surface_in)
    scalp = hair_scalp.Scalp(positions, corners, spec["scalp_min_z"])
    source = hair_strands.read(strands_in)
    roots = source.roots().astype(np.float64)
    # the strands styled: all of them, or (brows) those whose roots are in the band; donors are indices of the groom's strands
    base = np.flatnonzero(in_band(roots, spec["band"])) if "band" in spec else np.arange(len(roots))
    roots = roots[base]
    tips = source.tips().astype(np.float64)[base]
    lengths = source.lengths().astype(np.float64)[base]
    reshaped = None
    if "reshape" in spec:
        # brows: the ends thinned out and the roots brought down along the skin; a strand keeps its own direction
        keep, down = reshape(roots, spec["reshape"])
        base, tips, lengths = base[keep], tips[keep], lengths[keep]
        lowered = roots[keep] - np.c_[np.zeros(keep.sum()), np.zeros(keep.sum()), down[keep]]
        lowered, _ = scalp.nearest(lowered)
        tips = tips + (lowered - roots[keep])
        reshaped = {"kept": int(keep.sum()), "of": int(len(keep)), "down_max_cm": round(float(down[keep].max()), 3)}
        roots = lowered

    if "clone_share" in spec["fill"]:
        new_roots, new_donor, target, region_tris = clone(scalp, roots, spec["fill"], rng)
    else:
        new_roots, new_donor, target, region_tris = fill(scalp, positions, corners, roots, spec["fill"], rng)
    local = np.concatenate([np.arange(len(roots)), new_donor])
    donor = base[local].astype(np.int32)
    all_roots = np.concatenate([roots, new_roots])
    own = np.concatenate([tips - roots, (tips - roots)[new_donor]])
    counts = source.counts[donor].astype(np.int64)
    wanted = floored(lengths[local] * length_share(all_roots[:, 2], spec["length"]), all_roots[:, 2], spec["length"])

    # with the edge's "ear": the strands are laid on the skin without the ears and cut round them
    laid_on, grown, ear_said = scalp, None, None
    if "ear" in spec.get("edge", {}):
        of_ear = ear_skin(scalp, roots, spec["edge"]["ear"])
        laid_on = scalp.without(of_ear)
        grown = (laid_on, cKDTree(roots))
        ear_said = {"skin_points_left_out": int(of_ear.sum())}
    path = lay(laid_on, all_roots, own, wanted, counts, spec["flow"], spec["lift"], rng)
    nape_rng = None
    if "edge" in spec:
        bins, lowest = hairline(roots, spec["edge"])
        # the line the strands are cut at: the lowest roots', or the nape's where that is higher; each strand of a nape
        # goes its own little way under it (the nape's own seed: the other strands' draws stay as they are)
        cut_line = nape_line(bins, lowest, spec["edge"])
        feather = None
        if "nape" in spec["edge"]:
            nape_rng = np.random.default_rng(spec["edge"]["nape"]["seed"])
            feather = nape_rng.uniform(0.0, spec["edge"]["nape"]["feather_cm"], len(donor))
        first = below_line(path, counts, bins, cut_line, spec["edge"], feather, grown)
    else:
        first = np.zeros(len(donor), dtype=np.int64)
    cut = first > 0
    step = wanted / np.maximum(counts - 1, 1)
    shortened = wanted.copy()
    shortened[cut] = np.maximum(0.15, (first[cut] - 1) * step[cut])
    if cut.any():
        again = lay(laid_on, all_roots[cut], own[cut], shortened[cut], counts[cut], spec["flow"], spec["lift"], rng)
        path[cut] = again

    pieces = [path[i, :counts[i]] for i in range(len(donor))]
    front_said = None
    if "front" in spec:
        front = spec["front"]
        front_rng = np.random.default_rng(front["seed"])
        f_roots, f_local, front_said = front_fill(scalp, positions, corners, roots, all_roots, spec["fill"], front, front_rng)
        f_donor = base[f_local].astype(np.int32)
        f_counts = source.counts[f_donor].astype(np.int64)
        f_wanted = lengths[f_local] * length_share(f_roots[:, 2], spec["length"]) * front["length_share"]
        f_path = lay(laid_on, f_roots, (tips - roots)[f_local], f_wanted, f_counts, spec["flow"], spec["lift"], front_rng)
        pieces += [f_path[i, :f_counts[i]] for i in range(len(f_donor))]
        donor, counts, local = np.concatenate([donor, f_donor]), np.concatenate([counts, f_counts]), np.concatenate([local, f_local])
        all_roots, shortened = np.concatenate([all_roots, f_roots]), np.concatenate([shortened, f_wanted])
    thick_said = None
    if "thicken" in spec:
        # its own seed and its own march, after everything else: the strands styled without it are kept to the bit
        thick = spec["thicken"]
        t_rng = np.random.default_rng(thick["seed"])
        t_roots, t_local = thicken(scalp, roots, thick, bins, lowest, t_rng)
        t_donor = base[t_local].astype(np.int32)
        t_counts = source.counts[t_donor].astype(np.int64)
        t_wanted = floored(lengths[t_local] * length_share(t_roots[:, 2], spec["length"]), t_roots[:, 2], spec["length"])
        t_own = (tips - roots)[t_local]
        t_path = lay(laid_on, t_roots, t_own, t_wanted, t_counts, spec["flow"], spec["lift"], t_rng)
        t_feather = nape_rng.uniform(0.0, spec["edge"]["nape"]["feather_cm"], len(t_donor)) if nape_rng is not None else None
        t_first = below_line(t_path, t_counts, bins, cut_line, spec["edge"], t_feather, grown)
        t_cut = t_first > 0
        t_step = t_wanted / np.maximum(t_counts - 1, 1)
        t_wanted[t_cut] = np.maximum(0.15, (t_first[t_cut] - 1) * t_step[t_cut])
        if t_cut.any():
            t_path[t_cut] = lay(laid_on, t_roots[t_cut], t_own[t_cut], t_wanted[t_cut], t_counts[t_cut], spec["flow"], spec["lift"], t_rng)
        pieces += [t_path[i, :t_counts[i]] for i in range(len(t_donor))]
        donor, counts, local = np.concatenate([donor, t_donor]), np.concatenate([counts, t_counts]), np.concatenate([local, t_local])
        all_roots, shortened = np.concatenate([all_roots, t_roots]), np.concatenate([shortened, t_wanted])
        thick_said = {"added": int(len(t_donor)), "cut_at_hairline": int(t_cut.sum())}
    temple_said = None
    if "temple" in spec:
        # its own seed and its own march, after the thickening, whose roots it counts
        temple = spec["temple"]
        m_rng = np.random.default_rng(temple["seed"])
        m_roots, m_local, temple_said = temple_fill(scalp, positions, corners, roots, all_roots, temple, m_rng)
        m_donor = base[m_local].astype(np.int32)
        m_counts = source.counts[m_donor].astype(np.int64)
        m_wanted = floored(lengths[m_local] * length_share(m_roots[:, 2], spec["length"]), m_roots[:, 2], spec["length"])
        m_own = (tips - roots)[m_local]
        m_path = lay(laid_on, m_roots, m_own, m_wanted, m_counts, spec["flow"], spec["lift"], m_rng)
        if "edge" in spec:
            # cut at the hairline as every strand of the sides is (round the ear)
            m_feather = np.zeros(len(m_donor)) if nape_rng is not None else None
            m_first = below_line(m_path, m_counts, bins, cut_line, spec["edge"], m_feather, grown)
            m_cut = m_first > 0
            m_step = m_wanted / np.maximum(m_counts - 1, 1)
            m_wanted[m_cut] = np.maximum(0.15, (m_first[m_cut] - 1) * m_step[m_cut])
            if m_cut.any():
                m_path[m_cut] = lay(laid_on, m_roots[m_cut], m_own[m_cut], m_wanted[m_cut], m_counts[m_cut], spec["flow"], spec["lift"], m_rng)
        pieces += [m_path[i, :m_counts[i]] for i in range(len(m_donor))]
        donor, counts, local = np.concatenate([donor, m_donor]), np.concatenate([counts, m_counts]), np.concatenate([local, m_local])
        all_roots, shortened = np.concatenate([all_roots, m_roots]), np.concatenate([shortened, m_wanted])
    nape_said = None
    if nape_rng is not None:
        # after everything else: the strands that stay are as they were laid
        stays = nape_fade(all_roots, bins, cut_line, spec["edge"], nape_rng)
        pieces = [piece for piece, stay in zip(pieces, stays) if stay]
        donor, counts, local, all_roots, shortened = donor[stays], counts[stays], local[stays], all_roots[stays], shortened[stays]
        nape_said = {"taken_out": int((~stays).sum())}
    clear_said = None
    if "clear_cm" in spec.get("front", {}) or "clear_cm" in spec.get("temple", {}):
        stays = hairline_clear(all_roots, spec)
        pieces = [piece for piece, stay in zip(pieces, stays) if stay]
        donor, counts, local, all_roots, shortened = donor[stays], counts[stays], local[stays], all_roots[stays], shortened[stays]
        clear_said = {"taken_out": int((~stays).sum())}
    thin_said = None
    if "thin" in spec:
        # its own seed, after everything else: the strands that stay are as they were laid
        stays = thin_out(all_roots, spec["thin"], spec["flow"], np.random.default_rng(spec["thin"]["seed"]))
        pieces = [piece for piece, stay in zip(pieces, stays) if stay]
        donor, counts, local, all_roots, shortened = donor[stays], counts[stays], local[stays], all_roots[stays], shortened[stays]
        thin_said = {"taken_out": int((~stays).sum())}
    tuft_said, tuft_from = None, None
    if "tuft" in spec:
        # sparse hair in front of the front line, as the front's own fill with a line and shares of its own; after the
        # clearing of the hairline, which would take it out, and after the thinning, whose roots it counts
        tuft = spec["tuft"]
        u_rng = np.random.default_rng(tuft["seed"])
        u_roots, u_local, tuft_said = front_fill(scalp, positions, corners, roots, all_roots, spec["fill"], tuft, u_rng)
        u_donor = base[u_local].astype(np.int32)
        u_counts = source.counts[u_donor].astype(np.int64)
        u_wanted = lengths[u_local] * length_share(u_roots[:, 2], spec["length"]) * tuft["length_share"]
        if "length_cm" in tuft:
            # short at the line and longer behind it (by behind_cm): a strand combed aside from the tuft's point would
            # otherwise lie across the bare skin beside it, and the tuft would have no shape
            u_behind = np.interp(np.abs(u_roots[:, 0] - float(tuft.get("centre_x_cm", 0.0))), tuft["line_x_cm"], tuft["line_y_cm"]) - u_roots[:, 1]
            u_wanted = np.minimum(u_wanted, np.interp(u_behind, tuft["behind_cm"], tuft["length_cm"]))
        u_path = lay(laid_on, u_roots, (tips - roots)[u_local], u_wanted, u_counts, spec["flow"], spec["lift"], u_rng)
        tuft_from = len(donor)
        pieces += [u_path[i, :u_counts[i]] for i in range(len(u_donor))]
        donor, counts, local = np.concatenate([donor, u_donor]), np.concatenate([counts, u_counts]), np.concatenate([local, u_local])
        all_roots, shortened = np.concatenate([all_roots, u_roots]), np.concatenate([shortened, u_wanted])
    points = np.concatenate(pieces)
    # a point the march left under the skin (where the skin's normal turns fast: the ear, the nape) is put just over it
    offsets = np.concatenate([[0], np.cumsum(counts)[:-1]])
    heights, _, normal = scalp.height(points)
    under = heights < SKIN_CLEARANCE_CM
    under[offsets] = False
    points[under] += normal[under] * (SKIN_CLEARANCE_CM - heights[under])[:, None]
    widths = -np.ones(len(points), dtype=np.float32)
    tones = None
    if "tone" in spec:
        # its own seed, so that the strands are the same to the bit with it and without
        by_strand = tone_of(all_roots, spec["tone"], np.random.default_rng(spec["tone"]["seed"]), spec["flow"])
        if tuft_from is not None and "tone" in spec["tuft"]:
            by_strand[tuft_from:] = spec["tuft"]["tone"]
        tones = np.repeat(by_strand, counts).astype(np.float32)
    hair_strands.write(strands_out, hair_strands.Strands(donor, counts, points, widths, tones))

    heights, _, _ = scalp.height(points)
    highest = np.maximum.reduceat(heights, offsets)
    angle, z = hair_scalp.place(all_roots)
    zones = {
        "top": (z >= 166.0),
        "crown": (z >= 161.0) & (z < 166.0) & (angle >= 120.0),
        "above_ear": (z >= 152.0) & (z < 163.0) & (angle >= 80.0) & (angle < 130.0),
        "temple": (z >= 155.0) & (z < 163.0) & (angle >= 30.0) & (angle < 80.0),
        "back": (z >= 155.0) & (z < 161.0) & (angle >= 130.0),
        "nape": (z < 155.0),
    }
    final = shortened
    report = {
        "strands_before": int(len(source.counts)), "strands_kept": int(len(roots)), "strands_after": int(len(donor)), "added": int(len(new_roots)),
        "fill_target_per_cm2": round(target, 1), "fill_region_triangles": region_tris, "cut_at_hairline": int(cut.sum()),
        "by_zone": {name: {"strands": int(m.sum()), "length_before_cm": round(float(np.median(lengths[local][m])), 2),
                           "length_after_cm": round(float(np.median(final[m])), 2),
                           "highest_over_skin_cm": round(float(np.median(highest[m])), 2),
                           "highest_over_skin_p90_cm": round(float(np.percentile(highest[m], 90)), 2)}
                    for name, m in zones.items() if m.any()},
        "length_before_cm": round(float(np.median(lengths[local])), 2), "length_after_cm": round(float(np.median(final)), 2),
        "highest_over_skin_cm": round(float(np.median(highest)), 2),
        "deepest_under_skin_cm": round(float(heights.min()), 3),
    }
    if front_said is not None:
        report["front"] = front_said
    if reshaped is not None:
        report["reshape"] = reshaped
    if thick_said is not None:
        report["thicken"] = thick_said
    if nape_said is not None:
        report["nape"] = nape_said
    if temple_said is not None:
        report["temple"] = temple_said
    if clear_said is not None:
        report["clear"] = clear_said
    if thin_said is not None:
        report["thin"] = thin_said
    if tuft_said is not None:
        report["tuft"] = tuft_said
    if ear_said is not None:
        report["ear"] = ear_said
    with open(report_out, "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=2)
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main(*sys.argv[1:6])
