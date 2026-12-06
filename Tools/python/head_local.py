"""Head likeness: local changes to the wrapped face, one feature at a time (plain Python: numpy, scipy).
  python Tools/python/head_local.py <spec.json> <mesh.npz> <moved.npz> <report.json>

mesh.npz   the base wrap as head_mesh_io.py dump writes it (cm, Blender's axes: x to the head's left, -y forward, z up)
moved.npz  the nodes after the spec's edits, for head_mesh_io.py apply (the eyes are not moved)

The spec (Specs/face/local_edits.json) lists edits, applied in order. A node no edit reaches keeps its place to the bit;
the report says how many moved, how far, and the box they lie in. Kinds:

ear_lift   The ears up by "cm", the way head_prepare.py put them down (its ear_drop_cm), turned round: an ellipse round
           the ear in the side view ("ear_y_cm", "ear_z_cm": the ear's box today, grown by "ellipse_grow"), on either
           side beyond "lateral_beyond_x_cm", moves whole, the skin in a band round the ellipse slides after it along the
           head (the move less its part along the normal of the head
           without the ear, so the skull keeps its shape), fading to nothing at "band_to" ellipse radii. The weights are
           taken where a node ends up, so that lowering the result by the same amount with head_prepare.py's weights
           gives the mesh back: the skin's maps, baked after that lowering, lose the shear it left in them.
ear_back   The ears toward the back of the head by "cm": an ellipse round the ear as before ("ear_y_cm", "ear_z_cm": its
           box before this edit, the tragus in it) goes whole, and with "with_the_head_sideways" in or out as the head
           under it does between the two places (a quadric of the skin in a ring round the place half way, out to
           "ring_to" ellipse radii; the report's head_sideways_cm either way); the skin
           round it slides along the head (the move less its part along the skin's normal) and fades to nothing over
           "band_cm" beyond the ellipse ("front", "behind", "up", "down"), and toward the head's middle from
           "lateral_full_x_cm" to "lateral_from_x_cm"; between "whole_full" and "whole_to" ellipse radii the two are
           blended. The weights are taken half way between where a point was and where it ends up, so that the skin in
           front is stretched and the skin behind pressed together by the same share.
groove_fill  A shallow groove in the skin raised, on both sides of the face: within an ellipse of the front view
           ("centre_x_cm" from the head's middle, "centre_z_cm", "radius_x_cm", "radius_z_cm"; only skin that faces forward,
           in front of "front_of_y_cm") a quadric is fitted to the skin round every node (Gaussian weights of "sigma_cm"),
           and a node that lies under it is moved out along its normal by "share" of that, "passes" times over, by
           "cap_cm" at most in all; the move fades to nothing over the outer "fade" of the ellipse's radius. Skin that
           stands above its quadric (the bag under an eye, the lid) is not moved: only what is hollow at that size is
           filled, and the socket's own depth, which is broader, stays.
lid_arch   The upper lid's edge brought down, by a different amount along the eye, on both sides alike: the photos' edge
           is an arch, highest over the iris and down to both corners, where the delivery's runs flat. The eye's opening
           as the front sees it (rays straight back into the face: the eyeball's sphere, fitted to the eyeball's mesh,
           before the skin or not) gives the upper edge and the lower over the eye's width. "at_cm" (from the eyeball's
           centre, outward) and "drop_cm" say how far the edge comes down there (a monotone curve through them, nothing
           outside them). At the edge the drop is "open_share" of the opening there at most, so the lids never meet, and
           "corner_slope" cm for a cm from either corner, so the corners stay where they are, and
           what lies between the two edges (the corners) is pressed together in proportion, the lower lid kept. Above the
           edge the skin follows whole up to "above_full_cm" and not at all from "above_to_cm", and near a corner, where
           the edge may not come down as far as the table says, it gains the rest over the height at "above_slope" cm a
           cm: the fold over the outer corner. A point within "slide_full_cm" of the eyeball's surface keeps its distance
           from the eyeball's centre as it comes down (the lid slides on the eyeball), one beyond "slide_to_cm" moves
           straight down. Only skin in front of the eyeball's centre by "front_cm" and more. With "lower_at_cm" and
           "lower_drop_cm" the lower lid's edge comes down as well, by that curve, the skin under it whole down to
           "below_full_cm" under the edge and not at all from "below_to_cm". "side_share" ("left", "right") gives a side
           its own share of both tables, for a face whose eyes are not alike.
vault_raise  The skin above the forehead raised, where the forehead turns into the top of the head: seen from the side,
           about a centre in the head ("centre_forward_cm" in front of the head's middle, "centre_z_cm"), a node at an
           angle from straight ahead (0) toward the top (90) moves away from the centre, in the side's plane, by the
           curve through "at_deg" and "raise_cm" (monotone between its points; its first and last are 0, and the curve
           is flat beyond them, so the raise begins and ends without a crease). Whole within "full_x_cm" of the head's
           middle, fading to nothing at "to_x_cm" to either side.
lid_fold   The skin over the upper lid's fold brought forward, so that it hangs over the fold: each side ("sides":
           "left", "right") has the fold's line in the front view, "x_cm" from the head's middle outward and "z_cm".
           A node above the line by up to "to_cm" (skin in front of "front_of_y_cm" only) moves forward by "forward_cm"
           and down by "down_cm" at most: nothing at the line, whole "rise_cm" above it, nothing again at "to_cm", and
           nothing at the line's ends, whole "ends_cm" in from either. What lies under the line (the lid, its edge, the
           eye's corners) is not moved.
canthus_drop  The eye's corners brought down with the lids round them, on both sides alike: the photos' upper edge is an
           arch that comes down to both corners, and a corner that stays where it is keeps the edge beside it straight.
           "corners" ("inner", "outer"): a corner is the end of the eye's opening as the front sees it; round a point
           "beyond_cm" past that end the skin comes down by "cm" at the point and by less away from it, to nothing at
           "radius_cm" (along the eye, above the point, below it: an ellipse of its own above and below). A point within
           "slide_full_cm" of the eyeball's surface keeps its distance from the eyeball's centre as it comes down (the lid
           slides on the eyeball), one beyond "slide_to_cm" moves straight down. Whole for skin up to "behind_full_cm"
           behind the eyeball's centre, not at all from "behind_to_cm". "side_share" as for lid_arch.
lid_hood   The skin over the upper lid brought down onto it, by a different amount along the eye, on both sides alike:
           on the photos the skin under the brow hangs over the lid's outer half down to the lashes, where the head
           shows a band of lid as tall along the whole eye. The upper edge of the eye's opening as the front sees it
           (lid_arch's) gives each node its height over the edge; beyond the outer corner the edge is carried on at the
           corner's height less "past_slope" cm a cm. "at_cm" (from the eyeball's centre, outward) and "drop_cm" say how
           far the skin comes down there (a monotone curve through them, nothing outside them). Over the height: nothing
           up to "keep_cm" over the edge (the lid's edge and its lashes stay), growing evenly to the whole drop at
           "lip_cm" (the skin that becomes the hood's lower lip), and fading to nothing at "to_cm" (under the brow). The
           drop is "squeeze" of lip_cm less keep_cm at most, so no node comes down past the one under it. With the drop a
           node moves forward by "forward_cm" for the whole drop, in the same share, so the lip stands in front of the lid
           it covers. Only skin in front of the eyeball's centre by "front_cm" and more, and only skin the front sees (within
           "seen_cm" of the first skin on its ray): the lid's wet rim and its inside stay.
nape_fill  The back of the neck brought back, where it is hollow under the back of the head: a node moves straight back
           by the curve through "at_z_cm" and "back_cm" (monotone between its points; its first and last are 0 and the
           curve is flat beyond them, so the fill begins under the back of the head and ends above the shoulders
           without a crease). Whole within "full_x_cm" of the head's middle, fading to nothing at "to_x_cm" to either
           side (the ears lie beyond it), and only skin behind "behind_y_cm": nothing at its first value, whole from its
           second. The neck gets deeper and no wider.
swell      The soft tissue of a place filled out, on both sides of the face alike (or, with "middle": true, once on the
           head's middle): within an ellipsoid ("centre_cm": x from the head's middle outward, y, z; "radius_cm" along
           each axis) a node moves by "cm" along "direction" (x outward from the head's middle, y, z; made a unit
           vector), whole within "full" of the radius from the centre (0 without it) and by a smooth step to nothing at
           the ellipsoid's surface, so the fill begins and ends without a crease. With "only_under": the plane's
           "normal" and "at_cm" (a point of it), a node moves only as far as it lies behind that plane along the
           direction, times its share in the ellipsoid, by "cm" at most: a hollow is filled toward a plane (up to it
           only where the share is whole) and what already reaches it stays. The direction is to point out of the
           plane's front; no edit of the spec uses the key today. A swell on both sides whose ellipsoids meet on the
           head's middle is refused: such a place is one "middle" swell.
smooth     The skin's relief of a place made even: within an ellipsoid (as swell's: "centre_cm", "radius_cm", "full",
           "middle") every node is moved "passes" times toward the mean of the nodes it shares an edge with, by "share"
           of the way times its weight in the ellipsoid, and only along its own normal: the part of the step along
           the surface would slide the skin and its texture (up to 7 mm on the neck as first written). Ridges and
           grooves a few edges wide go (the cords of the neck), the shape they lie on stays: a pass moves a node of a
           round surface by its edge's length squared over four times the radius. A hollow the ellipsoid holds is
           filled as a groove is: keep the ellipsoid off a hollow that is to stay (the pit between the collarbones)."""

import json
import sys

import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.ndimage import gaussian_filter1d
from scipy.spatial import cKDTree

SPEC, MESH, OUT, REPORT = sys.argv[1:5]
spec = json.load(open(SPEC, encoding="utf-8"))
mesh = np.load(MESH)
nodes = mesh["nodes"].astype(float).copy()
tri = mesh["triangles"]
report = {"nodes": int(len(nodes)), "edits": []}


def smoothstep01(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def node_normals(points):
    f = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    n = np.zeros_like(points)
    for k in range(3):
        np.add.at(n, tri[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def ear_lift(points, edit):
    lift = float(edit["cm"])
    lateral_x = edit["lateral_beyond_x_cm"]
    lo, hi = np.array(edit["ear_y_cm"], float), np.array(edit["ear_z_cm"], float)
    lo, hi = np.array([lo[0], hi[0]]), np.array([lo[1], hi[1]])
    grow, band_to = edit["ellipse_grow"], edit["band_to"]
    quad_to, quad_full = edit["quadric_to"], edit["quadric_full"]
    normals = node_normals(points)
    out = points.copy()
    said = {"cm": lift, "sides": {}}
    for name, sgn in (("left", 1.0), ("right", -1.0)):
        x = points[:, 0] * sgn
        centre = (lo + hi) / 2
        radii = (hi - lo) / 2 * grow
        lateral = x > lateral_x

        def ellipse(p, c):
            return np.linalg.norm((p[:, 1:] - c) / radii, axis=1)

        d0 = ellipse(points, centre)
        # the head without the ear: each node's normal as the mean of the skin's within normal_radius_cm, the ear's own
        # (inside the ellipse, on this side) left out; under the ear and next to it a quadric fitted to the ring of skin
        # round it (x as a quadratic of y and z), smooth through the ear, so that the ear and its root move as one
        skin = ~(lateral & (d0 <= 1.0))
        tree = cKDTree(points[skin])
        near = lateral & (d0 < band_to + 0.3)
        smooth = normals.copy()
        for i in np.nonzero(near)[0]:
            j = tree.query_ball_point(points[i], edit["normal_radius_cm"])
            if j:
                smooth[i] = normals[skin][j].sum(0)
        smooth /= np.maximum(np.linalg.norm(smooth, axis=1, keepdims=True), 1e-12)
        after = centre + np.array([0.0, lift])
        d1 = ellipse(points, after)
        ring = lateral & (d1 > 1.0) & (d1 < 1.6)       # round where the ear will be, as head_prepare.py's was
        y, z = points[ring, 1], points[ring, 2]
        coef = np.linalg.lstsq(np.stack([np.ones_like(y), y, z, y * y, y * z, z * z], 1), x[ring], rcond=None)[0]

        def along_up(p, d):
            fy = coef[1] + 2 * coef[3] * p[:, 1] + coef[4] * p[:, 2]
            fz = coef[2] + coef[4] * p[:, 1] + 2 * coef[5] * p[:, 2]
            q = np.stack([np.full(len(p), sgn), -fy, -fz], 1)
            q /= np.linalg.norm(q, axis=1, keepdims=True)
            w = (np.clip((quad_to - d) / (quad_to - quad_full), 0.0, 1.0))[:, None]
            n = (1 - w) * smooth[near] + w * q
            n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
            up = np.array([0.0, 0.0, 1.0])
            a = up - (n @ up)[:, None] * n
            return a / np.maximum(a[:, 2:3], 0.3)      # exactly the lift in height, along the skin

        # where each node ends up: p = p0 + lift * weight(p) * along(p), the ellipse where the ear will be
        p0 = points[near]
        p = p0.copy()
        for _ in range(40):
            d = ellipse(p, after)
            weight = np.where(d <= 1.0, 1.0, smoothstep01((band_to - d) / (band_to - 1.0)))
            step = p0 + lift * weight[:, None] * along_up(p, d)
            change = float(np.abs(step - p).max())
            p = step
            if change < 1e-6:
                break
        moved = np.linalg.norm(p - p0, axis=1) > 1e-9
        index = np.nonzero(near)[0][moved]
        out[index] = p[moved]
        said["sides"][name] = {
            "whole_nodes": int((d <= 1.0).sum()), "moved_nodes": int(moved.sum()), "settled_to_cm": change,
            "ear_out_cm": round(float(((p - p0)[d <= 1.0, 0] * sgn).mean()), 3),
            "ear_back_cm": round(float((p - p0)[d <= 1.0, 1].mean()), 3),
            "ear_up_cm": round(float((p - p0)[d <= 1.0, 2].mean()), 3)}
    return out, said


def ear_back(points, edit):
    back = float(edit["cm"])
    lo, hi = np.array(edit["ear_y_cm"], float), np.array(edit["ear_z_cm"], float)
    lo, hi = np.array([lo[0], hi[0]]), np.array([lo[1], hi[1]])
    band = edit["band_cm"]
    x_from, x_full = edit["lateral_from_x_cm"], edit["lateral_full_x_cm"]
    quad_to, quad_full, ring_to = edit["whole_to"], edit["whole_full"], edit["ring_to"]
    normals = node_normals(points)
    out = points.copy()
    said = {"cm": back, "sides": {}}
    toward = np.array([0.0, 1.0, 0.0])
    for name, sgn in (("left", 1.0), ("right", -1.0)):
        x = points[:, 0] * sgn
        centre = (lo + hi) / 2
        radii = (hi - lo) / 2 * edit["ellipse_grow"]
        after = centre + np.array([back, 0.0])

        def reach(p, c):
            """d: 1 on the ellipse; t: 0 on the ellipse, 1 on the band's outer edge, along the ray from the centre."""
            rel = p[:, 1:] - c
            d = np.maximum(np.linalg.norm(rel / radii, axis=1), 1e-9)
            outer = np.stack([radii[0] + np.where(rel[:, 0] > 0, band["behind"], band["front"]),
                              radii[1] + np.where(rel[:, 1] > 0, band["up"], band["down"])], 1)
            do = np.maximum(np.linalg.norm(rel / outer, axis=1), 1e-9)
            return d, (1 - 1 / d) / np.maximum(1 / do - 1 / d, 1e-9)

        d0, t0 = reach(points, centre)
        d1, t1 = reach(points, after)
        side = smoothstep01((x - x_from) / (x_full - x_from))
        near = (side > 0) & ((t0 < 1.2) | (t1 < 1.2))
        skin = ~((x > x_full) & (d0 <= 1.0))
        tree = cKDTree(points[skin])
        smooth = normals.copy()
        for i in np.nonzero(near)[0]:
            j = tree.query_ball_point(points[i], edit["normal_radius_cm"])
            if j:
                smooth[i] = normals[skin][j].sum(0)
        smooth /= np.maximum(np.linalg.norm(smooth, axis=1, keepdims=True), 1e-12)
        # the ear goes whole: back by the move, and in or out as the head under it does between where it is and where it
        # will be (a quadric of the ring of skin round the place half way: x as a quadratic of y and z)
        half = (centre + after) / 2
        dh = np.linalg.norm((points[:, 1:] - half) / radii, axis=1)
        ring = (x > x_full) & (dh > 1.0) & (dh < ring_to)
        y, z = points[ring, 1], points[ring, 2]
        coef = np.linalg.lstsq(np.stack([np.ones_like(y), y, z, y * y, y * z, z * z], 1), x[ring], rcond=None)[0]

        def head_x(c):
            return coef @ np.array([1.0, c[0], c[1], c[0] * c[0], c[0] * c[1], c[1] * c[1]])

        sideways = head_x(after) - head_x(centre)
        whole = np.array([sgn * sideways if edit["with_the_head_sideways"] else 0.0, back, 0.0])
        # the skin round it slides along the head: the move less its part along the skin's own normal
        own = back * (toward - (smooth[near] @ toward)[:, None] * smooth[near])
        p0 = points[near]
        p = p0.copy()
        for _ in range(80):
            # the weights half way between where a node was and where it ends up: the skin in front is stretched and the
            # skin behind pressed together by the same share
            d, t = reach((p0 + p) / 2, half)
            weight = np.where(d <= 1.0, 1.0, smoothstep01(1 - t)) * side[near]
            u = np.clip((quad_to - d) / (quad_to - quad_full), 0.0, 1.0)[:, None]
            step = p0 + weight[:, None] * ((1 - u) * own + u * whole)
            change = float(np.abs(step - p).max())
            p = step
            if change < 1e-6:
                break
        moved = np.linalg.norm(p - p0, axis=1) > 1e-9
        out[np.nonzero(near)[0][moved]] = p[moved]
        ear = d <= 1.0
        said["sides"][name] = {
            "whole_nodes": int(ear.sum()), "moved_nodes": int(moved.sum()), "settled_to_cm": change,
            "head_sideways_cm": round(float(sideways), 3),
            "ear_out_cm": round(float(((p - p0)[ear, 0] * sgn).mean()), 3),
            "ear_back_cm": round(float((p - p0)[ear, 1].mean()), 3),
            "ear_up_cm": round(float((p - p0)[ear, 2].mean()), 3)}
    return out, said


def groove_fill(points, edit):
    sigma, cap = float(edit["sigma_cm"]), float(edit["cap_cm"])
    out = points.copy()
    said = {"sides": {}}
    for side, sgn in (("left", 1.0), ("right", -1.0)):
        normals = node_normals(points)
        radius = np.sqrt(((points[:, 0] * sgn - edit["centre_x_cm"]) / edit["radius_x_cm"]) ** 2
                         + ((points[:, 2] - edit["centre_z_cm"]) / edit["radius_z_cm"]) ** 2)
        inside = np.where((radius < 1.0) & (points[:, 1] < edit["front_of_y_cm"]) & (normals[:, 1] < -0.3))[0]
        weight = smoothstep01((1.0 - radius[inside]) / edit["fade"])
        raised = np.zeros(len(inside))
        first = None
        for _ in range(int(edit["passes"])):
            normals = node_normals(out)
            tree = cKDTree(out)
            under = np.zeros(len(inside))
            for a, i in enumerate(inside):
                near = np.array(tree.query_ball_point(out[i], 2.5 * sigma))
                near = near[(normals[near] @ normals[i]) > 0.3]
                normal = normals[i]
                t1 = np.cross(normal, [0.0, 0.0, 1.0])
                t1 /= np.linalg.norm(t1)
                t2 = np.cross(normal, t1)
                q = out[near] - out[i]
                u, v, h = q @ t1, q @ t2, q @ normal
                w = np.exp(-(u * u + v * v) / (2 * sigma * sigma))
                fit = np.stack([np.ones_like(u), u, v, u * u, u * v, v * v], 1) * w[:, None]
                under[a] = np.linalg.lstsq(fit, h * w, rcond=None)[0][0]
            if first is None:
                first = under * weight
            step = np.minimum(np.clip(under, 0.0, None) * edit["share"] * weight, cap - raised)
            raised += step
            out[inside] += step[:, None] * normals[inside]
        said["sides"][side] = {"nodes_in_the_ellipse": int(len(inside)), "raised_nodes": int((raised > 0).sum()),
                               "hollow_before_max_cm": round(float(first.max()), 4),
                               "hollow_before_the_last_pass_max_cm": round(float((under * weight).max()), 4),
                               "raised_max_cm": round(float(raised.max()), 4),
                               "raised_over_half_a_mm": int((raised > 0.05).sum())}
    return out, said


# The raster of an eye's opening: 0.1 mm, finer than any drop asked for; 2.4 cm either way holds the eye with its corners.
LID_STEP_CM = 0.01
LID_BOX_CM = (2.4, 1.6)


def eye_sphere(points):
    a = np.c_[2 * points, np.ones(len(points))]
    sol = np.linalg.lstsq(a, (points ** 2).sum(1), rcond=None)[0]
    return sol[:3], float(np.sqrt(sol[3] + sol[:3] @ sol[:3]))


def front_depth(points, centre):
    """The skin the front sees round an eye: the raster's columns and rows (cm) and, in each cell, the y of the first skin
    a ray straight back into the face meets (infinite where there is none in front of the eyeball's centre)."""
    x0, x1 = centre[0] - LID_BOX_CM[0], centre[0] + LID_BOX_CM[0]
    z0, z1 = centre[2] - LID_BOX_CM[1], centre[2] + LID_BOX_CM[1]
    xs = np.arange(x0, x1, LID_STEP_CM)
    zs = np.arange(z0, z1, LID_STEP_CM)
    depth = np.full((len(zs), len(xs)), np.inf)
    p = points[tri]
    keep = ((p[..., 0].max(1) > x0) & (p[..., 0].min(1) < x1) & (p[..., 2].max(1) > z0) & (p[..., 2].min(1) < z1)
            & (p[..., 1].min(1) < centre[1]))
    for a, b, c in p[keep]:
        i0, i1 = np.searchsorted(xs, min(a[0], b[0], c[0])), np.searchsorted(xs, max(a[0], b[0], c[0]))
        j0, j1 = np.searchsorted(zs, min(a[2], b[2], c[2])), np.searchsorted(zs, max(a[2], b[2], c[2]))
        det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2])
        if i0 == i1 or j0 == j1 or abs(det) < 1e-12:
            continue
        gx, gz = np.meshgrid(xs[i0:i1], zs[j0:j1])
        w0 = ((b[2] - c[2]) * (gx - c[0]) + (c[0] - b[0]) * (gz - c[2])) / det
        w1 = ((c[2] - a[2]) * (gx - c[0]) + (a[0] - c[0]) * (gz - c[2])) / det
        w2 = 1 - w0 - w1
        inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
        y = w0 * a[1] + w1 * b[1] + w2 * c[1]
        view = depth[j0:j1, i0:i1]
        view[inside] = np.minimum(view[inside], y[inside])
    return xs, zs, depth


def front_opening(points, centre, radius, sgn):
    """Where the front sees the eyeball: for each column of the raster that does, its place outward of the eyeball's
    centre and the opening's top and bottom over the centre (cm), from the nose outward."""
    xs, zs, depth = front_depth(points, centre)
    gx, gz = np.meshgrid(xs, zs)
    r2 = radius ** 2 - (gx - centre[0]) ** 2 - (gz - centre[2]) ** 2
    seen = (r2 > 0) & (centre[1] - np.sqrt(np.maximum(r2, 0)) < depth)
    cols = np.nonzero(seen.any(0))[0]
    # the longest run of columns: a stray column beyond a corner is no part of the opening
    runs = np.split(cols, np.nonzero(np.diff(cols) > 1)[0] + 1)
    cols = max(runs, key=len)
    top = np.array([zs[np.nonzero(seen[:, c])[0].max()] for c in cols]) - centre[2]
    bottom = np.array([zs[np.nonzero(seen[:, c])[0].min()] for c in cols]) - centre[2]
    out = (xs[cols] - centre[0]) * sgn
    order = np.argsort(out)
    return out[order], top[order], bottom[order]


def edge_at(marks, places, edge):
    """An edge at the marks, in cm rounded; None where the opening does not reach."""
    values = np.interp(marks, places, edge, left=np.nan, right=np.nan)
    return [None if np.isnan(v) else round(float(v), 3) for v in values]


def lid_arch(points, edit):
    out = points.copy()
    said = {"sides": {}}
    at, drop = np.array(edit["at_cm"], float), np.array(edit["drop_cm"], float)
    curve = PchipInterpolator(at, drop)
    low_at = np.array(edit.get("lower_at_cm", [at[0], at[-1]]), float)
    low_curve = PchipInterpolator(low_at, np.array(edit.get("lower_drop_cm", [0.0, 0.0]), float))
    below_full, below_to = edit.get("below_full_cm", 0.1), edit.get("below_to_cm", 1.0)
    first, last = min(at[0], low_at[0]), max(at[-1], low_at[-1])
    marks = np.linspace(at[0], at[-1], 9)[1:-1]
    for side, sgn, eye in (("left", 1.0, mesh["eye_l"]), ("right", -1.0, mesh["eye_r"])):
        centre, radius = eye_sphere(eye.astype(float))
        o_cols, top, bottom = front_opening(points, centre, radius, sgn)
        sigma = edit["edge_smooth_cm"] / LID_STEP_CM
        top, bottom = gaussian_filter1d(top, sigma), gaussian_filter1d(bottom, sigma)
        opening = np.maximum(top - bottom, 0.0)
        # a face's two eyes are not alike: a side may take its own share of both tables (1 without it, the same to the bit)
        share = float(edit.get("side_share", {}).get(side, 1.0))

        def wide(o):
            return np.where((o > at[0]) & (o < at[-1]), curve(np.clip(o, at[0], at[-1])), 0.0) * share

        def wide_low(o):
            return np.where((o > low_at[0]) & (o < low_at[-1]), low_curve(np.clip(o, low_at[0], low_at[-1])), 0.0) * share

        # the corners stay: an edge comes down by "corner_slope" cm a cm from either end of the opening at most
        from_end = edit["corner_slope"] * np.minimum(o_cols - o_cols[0], o_cols[-1] - o_cols)
        low_capped = np.minimum(gaussian_filter1d(np.minimum(wide_low(o_cols), from_end), sigma), from_end)
        limit = np.minimum(edit["open_share"] * opening + low_capped, from_end)
        capped = np.minimum(gaussian_filter1d(np.minimum(wide(o_cols), limit), sigma), limit)

        o = (points[:, 0] - centre[0]) * sgn
        rel = points - centre
        reach = np.linalg.norm(rel, axis=1)
        near = np.where((o > first) & (o < last) & (rel[:, 1] < -edit["front_cm"])
                        & (rel[:, 2] > bottom.min() - below_to - 0.2) & (rel[:, 2] < top.max() + edit["above_to_cm"] + 0.2))[0]
        on, zc = o[near], rel[near, 2]
        in_cols = (on >= o_cols[0]) & (on <= o_cols[-1])
        top_n, bottom_n = np.interp(on, o_cols, top), np.interp(on, o_cols, bottom)
        open_n = np.where(in_cols, np.interp(on, o_cols, opening), 0.0)
        cap_n = np.where(in_cols, np.interp(on, o_cols, capped), 0.0)
        above = zc - top_n
        fade = 1.0 - smoothstep01((above - edit["above_full_cm"]) / (edit["above_to_cm"] - edit["above_full_cm"]))
        over = np.minimum(wide(on) * fade, cap_n + edit["above_slope"] * np.clip(above, 0.0, None))
        low_n = np.where(in_cols, np.interp(on, o_cols, low_capped), 0.0)
        below = bottom_n - zc
        under = np.minimum(wide_low(on) * (1.0 - smoothstep01((below - below_full) / (below_to - below_full))),
                           low_n + edit["above_slope"] * np.clip(below, 0.0, None))
        between = low_n + (cap_n - low_n) * np.clip((zc - bottom_n) / np.maximum(open_n, 1e-9), 0.0, 1.0)
        down = np.where(above >= 0, over, np.where(below >= 0, under, np.where(open_n > 0, between, 0.0)))
        down = down * smoothstep01((-rel[near, 1] - edit["front_cm"]) / edit["front_fade_cm"])
        new_z = zc - down
        slide = 1.0 - smoothstep01((reach[near] - radius - edit["slide_full_cm"]) / (edit["slide_to_cm"] - edit["slide_full_cm"]))
        rho2 = rel[near, 1] ** 2 + zc ** 2
        slid_y = -np.sqrt(np.maximum(rho2 - new_z ** 2, 1e-6))
        new_y = rel[near, 1] + slide * (slid_y - rel[near, 1])
        moved = down > 0
        out[near[moved], 1] = centre[1] + new_y[moved]
        out[near[moved], 2] = centre[2] + new_z[moved]
        o_after, top_after, bottom_after = front_opening(out, centre, radius, sgn)
        said["sides"][side] = {
            "eyeball_centre_cm": centre.round(3).tolist(), "eyeball_radius_cm": round(radius, 3),
            "opening_from_cm": round(float(o_cols[0]), 2), "opening_to_cm": round(float(o_cols[-1]), 2),
            "moved_nodes": int(moved.sum()), "down_max_cm": round(float(down.max()), 3),
            "forward_max_cm": round(float((rel[near, 1] - new_y)[moved].max()), 3) if moved.any() else 0.0,
            "at_cm": marks.round(2).tolist(),
            "asked_cm": wide(marks).round(3).tolist(),
            "asked_lower_cm": wide_low(marks).round(3).tolist(),
            "upper_edge_before_cm": edge_at(marks, o_cols, top), "upper_edge_after_cm": edge_at(marks, o_after, top_after),
            "lower_edge_before_cm": edge_at(marks, o_cols, bottom), "lower_edge_after_cm": edge_at(marks, o_after, bottom_after)}
    return out, said


def vault_raise(points, edit):
    at, cm = np.asarray(edit["at_deg"], float), np.asarray(edit["raise_cm"], float)
    if cm[0] != 0.0 or cm[-1] != 0.0:
        raise ValueError("vault_raise: the first and the last of raise_cm are 0")
    # a point of 0 beyond either end makes the curve's slope 0 at its ends
    curve = PchipInterpolator(np.concatenate([[at[0] - 1.0], at, [at[-1] + 1.0]]), np.concatenate([[0.0], cm, [0.0]]), extrapolate=False)
    side = np.c_[-points[:, 1], points[:, 2]] - np.array([edit["centre_forward_cm"], edit["centre_z_cm"]])
    radius = np.linalg.norm(side, axis=1)
    angle = np.degrees(np.arctan2(side[:, 1], side[:, 0]))
    across = 1.0 - smoothstep01((np.abs(points[:, 0]) - edit["full_x_cm"]) / (edit["to_x_cm"] - edit["full_x_cm"]))
    move = np.nan_to_num(curve(angle)) * across
    hit = move > 0
    out = points.copy()
    out[hit, 1] -= move[hit] * side[hit, 0] / radius[hit]
    out[hit, 2] += move[hit] * side[hit, 1] / radius[hit]
    middle = hit & (np.abs(points[:, 0]) < 0.5)
    by_angle = {"%d" % a: round(float(move[middle & (np.abs(angle - a) < 2.0)].mean()), 3)
                for a in range(int(at[0]), int(at[-1]) + 1, 4) if (middle & (np.abs(angle - a) < 2.0)).any()}
    return out, {"raised_nodes": int(hit.sum()), "raised_max_cm": round(float(move.max()), 4),
                 "raised_at_the_middle_by_angle_cm": by_angle}


def nape_fill(points, edit):
    at, cm = np.asarray(edit["at_z_cm"], float), np.asarray(edit["back_cm"], float)
    if cm[0] != 0.0 or cm[-1] != 0.0:
        raise ValueError("nape_fill: the first and the last of back_cm are 0")
    # a point of 0 beyond either end makes the curve's slope 0 at its ends
    curve = PchipInterpolator(np.concatenate([[at[0] - 1.0], at, [at[-1] + 1.0]]), np.concatenate([[0.0], cm, [0.0]]), extrapolate=False)
    across = 1.0 - smoothstep01((np.abs(points[:, 0]) - edit["full_x_cm"]) / (edit["to_x_cm"] - edit["full_x_cm"]))
    behind = smoothstep01((points[:, 1] - edit["behind_y_cm"][0]) / (edit["behind_y_cm"][1] - edit["behind_y_cm"][0]))
    move = np.nan_to_num(curve(points[:, 2])) * across * behind
    hit = move > 0
    out = points.copy()
    out[hit, 1] += move[hit]
    middle = np.abs(points[:, 0]) < 1.5
    by_height = {}
    for z in range(int(np.ceil(at[0])), int(at[-1]) + 1):
        level = middle & (np.abs(points[:, 2] - z) < 0.5) & (points[:, 1] > edit["behind_y_cm"][1])
        if level.any():
            by_height["%d" % z] = [round(float(points[level, 1].max()), 2), round(float(out[level, 1].max()), 2)]
    return out, {"filled_nodes": int(hit.sum()), "filled_max_cm": round(float(move.max()), 4),
                 "back_of_the_middle_by_height_cm_before_after": by_height}


def swell(points, edit):
    out = points.copy()
    centre, radius = np.asarray(edit["centre_cm"], float), np.asarray(edit["radius_cm"], float)
    way = np.asarray(edit["direction"], float)
    way = way / np.linalg.norm(way)
    full = float(edit.get("full", 0.0))
    said = {"sides": {}}
    sides = (("middle", 1.0),) if edit.get("middle") else (("left", 1.0), ("right", -1.0))
    for side, sgn in sides:
        mirror = np.array([sgn, 1.0, 1.0])
        far = np.linalg.norm((points * mirror - centre) / radius, axis=1)
        share = 1.0 - smoothstep01((far - full) / (1.0 - full))
        move = edit["cm"] * share
        if "only_under" in edit:
            plane = edit["only_under"]
            normal = np.asarray(plane["normal"], float)
            normal = normal / np.linalg.norm(normal)
            # how far along the direction a node is from the plane (positive: it lies behind the plane)
            short = ((np.asarray(plane["at_cm"], float) - points * mirror) @ normal) / max(float(way @ normal), 1e-6)
            move = np.clip(np.minimum(move, short * share), 0.0, None)
        hit = move > 0
        if np.any(np.linalg.norm(out[hit] - points[hit], axis=1) > 0):
            raise SystemExit("HEAD LOCAL FAIL: the swell '%s' reaches the same nodes from both sides; give it \"middle\": true" % edit.get("name", "?"))
        out[hit] += move[hit, None] * (way * mirror)
        said["sides"][side] = {"moved_nodes": int(hit.sum()), "moved_max_cm": round(float(move.max()), 3)}
    return out, said


def smooth(points, edit):
    out = points.copy()
    centre, radius = np.asarray(edit["centre_cm"], float), np.asarray(edit["radius_cm"], float)
    full = float(edit.get("full", 0.0))
    weight = np.zeros(len(points))
    for sgn in ((1.0,) if edit.get("middle") else (1.0, -1.0)):
        far = np.linalg.norm((points * np.array([sgn, 1.0, 1.0]) - centre) / radius, axis=1)
        weight = np.maximum(weight, 1.0 - smoothstep01((far - full) / (1.0 - full)))
    hit = np.nonzero(weight > 0)[0]
    pairs = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
    pairs = np.unique(np.sort(pairs, axis=1), axis=0)
    pairs = np.concatenate([pairs, pairs[:, ::-1]])
    pairs = pairs[np.isin(pairs[:, 0], hit)]
    count = np.bincount(pairs[:, 0], minlength=len(points)).astype(float)
    for _ in range(int(edit["passes"])):
        total = np.zeros_like(out)
        np.add.at(total, pairs[:, 0], out[pairs[:, 1]])
        mean = total[hit] / np.maximum(count[hit], 1.0)[:, None]
        # only the part of the step along the node's normal: the rest would slide the skin, and its texture, along the surface
        normal = node_normals(out)[hit]
        step = normal * np.sum((mean - out[hit]) * normal, axis=1, keepdims=True)
        out[hit] += (edit["share"] * weight[hit])[:, None] * step
    return out, {"smoothed_nodes": int(len(hit))}


def lid_fold(points, edit):
    out = points.copy()
    said = {"sides": {}}
    for side, sgn in (("left", 1.0), ("right", -1.0)):
        line = edit["sides"][side]
        x, z = np.asarray(line["x_cm"], float), np.asarray(line["z_cm"], float)
        curve = PchipInterpolator(x, z)
        o = points[:, 0] * sgn
        near = np.where((o > x[0]) & (o < x[-1]) & (points[:, 1] < edit["front_of_y_cm"]))[0]
        above = points[near, 2] - curve(o[near])
        share = smoothstep01(above / edit["rise_cm"]) * (1.0 - smoothstep01((above - edit["rise_cm"]) / (edit["to_cm"] - edit["rise_cm"])))
        share = np.where(above > 0, share, 0.0) * smoothstep01(np.minimum(o[near] - x[0], x[-1] - o[near]) / edit["ends_cm"])
        moved = share > 0
        out[near[moved], 1] -= edit["forward_cm"] * share[moved]
        out[near[moved], 2] -= edit["down_cm"] * share[moved]
        said["sides"][side] = {"moved_nodes": int(moved.sum()), "whole_nodes": int((share > 0.9).sum()),
                               "forward_max_cm": round(float(edit["forward_cm"] * share.max()), 4) if moved.any() else 0.0,
                               "nodes_within_the_rise": int(((above > 0) & (above < edit["rise_cm"]) & moved).sum())}
    return out, said


def canthus_drop(points, edit):
    out = points.copy()
    said = {"sides": {}}
    marks = np.round(np.linspace(-0.8, 1.0, 7), 2)
    for side, sgn, eye in (("left", 1.0, mesh["eye_l"]), ("right", -1.0, mesh["eye_r"])):
        centre, radius = eye_sphere(eye.astype(float))
        o_cols, top, bottom = front_opening(points, centre, radius, sgn)
        own = float(edit.get("side_share", {}).get(side, 1.0))
        rel = points - centre
        o = rel[:, 0] * sgn
        down = np.zeros(len(points))
        told = {}
        for name, corner in edit["corners"].items():
            end = 0 if name == "inner" else -1
            at_o = float(o_cols[end]) + (corner["beyond_cm"] if name == "outer" else -corner["beyond_cm"])
            at_z = 0.5 * float(top[end] + bottom[end])
            along, above, below = corner["radius_cm"]
            dz = rel[:, 2] - at_z
            far = np.hypot((o - at_o) / along, np.where(dz > 0, dz / above, dz / below))
            down = np.maximum(down, corner["cm"] * own * (1.0 - smoothstep01(far)))
            told[name] = {"opening_end_cm": round(float(o_cols[end]), 3), "at_cm": [round(at_o, 3), round(at_z, 3)]}
        # not the back of the head behind the eye: the ellipse is read from the front
        down *= 1.0 - smoothstep01((rel[:, 1] - edit["behind_full_cm"]) / (edit["behind_to_cm"] - edit["behind_full_cm"]))
        near = np.where(down > 0)[0]
        new = rel[near].copy()
        new[:, 2] -= down[near]
        dist = np.linalg.norm(rel[near], axis=1)
        slide = 1.0 - smoothstep01((dist - radius - edit["slide_full_cm"]) / (edit["slide_to_cm"] - edit["slide_full_cm"]))
        kept = new * (dist / np.maximum(np.linalg.norm(new, axis=1), 1e-9))[:, None]
        out[near] = centre + new + (kept - new) * slide[:, None]
        o_after, top_after, bottom_after = front_opening(out, centre, radius, sgn)
        said["sides"][side] = {"moved_nodes": int(len(near)), "down_max_cm": round(float(down.max()), 3), "corners": told,
                               "at_cm": marks.tolist(),
                               "upper_edge_before_cm": edge_at(marks, o_cols, top),
                               "upper_edge_after_cm": edge_at(marks, o_after, top_after),
                               "lower_edge_before_cm": edge_at(marks, o_cols, bottom),
                               "lower_edge_after_cm": edge_at(marks, o_after, bottom_after),
                               "opening_after_cm": [round(float(o_after[0]), 3), round(float(o_after[-1]), 3)],
                               "ends_z_before_cm": [round(float(0.5 * (top[0] + bottom[0])), 3), round(float(0.5 * (top[-1] + bottom[-1])), 3)],
                               "ends_z_after_cm": [round(float(0.5 * (top_after[0] + bottom_after[0])), 3),
                                                   round(float(0.5 * (top_after[-1] + bottom_after[-1])), 3)]}
    return out, said


def lid_hood(points, edit):
    out = points.copy()
    said = {"sides": {}}
    at, drop = np.array(edit["at_cm"], float), np.array(edit["drop_cm"], float)
    curve = PchipInterpolator(at, drop)
    keep, lip, to = edit["keep_cm"], edit["lip_cm"], edit["to_cm"]
    most = edit["squeeze"] * (lip - keep)
    marks = np.linspace(at[0], at[-1], 9)[1:-1]
    for side, sgn, eye in (("left", 1.0, mesh["eye_l"]), ("right", -1.0, mesh["eye_r"])):
        centre, radius = eye_sphere(eye.astype(float))
        o_cols, top, _ = front_opening(points, centre, radius, sgn)
        top = gaussian_filter1d(top, edit["edge_smooth_cm"] / LID_STEP_CM)
        xs, zs, depth = front_depth(points, centre)
        o = (points[:, 0] - centre[0]) * sgn
        rel = points - centre
        near = np.where((o > at[0]) & (o < at[-1]) & (o > o_cols[0]) & (rel[:, 1] < -edit["front_cm"])
                        & (rel[:, 2] > top.min() - 1.0) & (rel[:, 2] < top.max() + to + 0.2)
                        & (points[:, 0] > xs[1]) & (points[:, 0] < xs[-2]) & (points[:, 2] > zs[1]) & (points[:, 2] < zs[-2]))[0]
        # the first skin on a node's ray: the nearest of the raster's cells round the node (a node is a corner of its triangles)
        i, j = np.searchsorted(xs, points[near, 0]), np.searchsorted(zs, points[near, 2])
        first = np.min([depth[j + dj, i + di] for dj in (-1, 0) for di in (-1, 0)], axis=0)
        near = near[points[near, 1] < first + edit["seen_cm"]]
        on = o[near]
        # past the outer corner the edge goes on down from the corner: the hood runs on past the corner
        edge = np.where(on <= o_cols[-1], np.interp(on, o_cols, top), top[-1] - edit["past_slope"] * (on - o_cols[-1]))
        above = rel[near, 2] - edge
        asked = np.minimum(curve(np.clip(on, at[0], at[-1])), most)
        share = np.clip((above - keep) / (lip - keep), 0.0, 1.0) * (1.0 - smoothstep01((above - lip) / (to - lip)))
        down = asked * share
        moved = down > 0
        out[near[moved], 2] -= down[moved]
        out[near[moved], 1] -= edit["forward_cm"] * share[moved] * (asked[moved] / max(float(drop.max()), 1e-9))
        lips = moved & (np.abs(above - lip) < 0.08)
        said["sides"][side] = {
            "opening_from_cm": round(float(o_cols[0]), 2), "opening_to_cm": round(float(o_cols[-1]), 2),
            "moved_nodes": int(moved.sum()), "down_max_cm": round(float(down.max()), 3) if moved.any() else 0.0,
            "nodes_near_the_lip": int(lips.sum()), "drop_capped_at_cm": round(float(most), 3),
            "at_cm": marks.round(2).tolist(), "asked_cm": np.minimum(curve(marks), most).round(3).tolist(),
            "upper_edge_cm": edge_at(marks, o_cols, top)}
        o_after, top_after, _ = front_opening(out, centre, radius, sgn)
        said["sides"][side]["upper_edge_after_cm"] = edge_at(marks, o_after, top_after)
    return out, said


KINDS = {"canthus_drop": canthus_drop, "lid_hood": lid_hood, "swell": swell, "smooth": smooth, "ear_lift": ear_lift, "ear_back": ear_back, "groove_fill": groove_fill, "lid_arch": lid_arch, "vault_raise": vault_raise,
         "lid_fold": lid_fold, "nape_fill": nape_fill}
start = nodes.copy()
for edit in spec["edits"]:
    if not edit.get("on", True):
        continue
    before = nodes
    nodes, said = KINDS[edit["kind"]](nodes, edit)
    far = np.linalg.norm(nodes - before, axis=1)
    hit = far > 0
    said.update({"kind": edit["kind"], "name": edit.get("name", ""), "moved_nodes": int(hit.sum()),
                 "moved_max_cm": round(float(far.max()), 3),
                 "box_min_cm": before[hit].min(0).round(2).tolist() if hit.any() else None,
                 "box_max_cm": before[hit].max(0).round(2).tolist() if hit.any() else None})
    report["edits"].append(said)

far = np.linalg.norm(nodes - start, axis=1)
report["moved_nodes"] = int((far > 0).sum())
report["kept_to_the_bit_nodes"] = int((far == 0).sum())
report["moved_max_cm"] = round(float(far.max()), 3)
# a triangle turned over by the edits would draw as a hole or a fold
n0 = np.cross(start[tri[:, 1]] - start[tri[:, 0]], start[tri[:, 2]] - start[tri[:, 0]])
n1 = np.cross(nodes[tri[:, 1]] - nodes[tri[:, 0]], nodes[tri[:, 2]] - nodes[tri[:, 0]])
cosine = (n0 * n1).sum(1) / np.maximum(np.linalg.norm(n0, axis=1) * np.linalg.norm(n1, axis=1), 1e-12)
# ... unless it is a sliver: three points nearly on one line (0.1 mm high at most, before and after) have no face to turn,
# the sign of such a normal is rounding. The wrap has them inside the lids. Counted apart, and not refused.
SLIVER_CM = 0.01


def height(points, normal):
    sides = [np.linalg.norm(points[tri[:, i]] - points[tri[:, (i + 1) % 3]], axis=1) for i in range(3)]
    return np.linalg.norm(normal, axis=1) / np.maximum(np.max(sides, axis=0), 1e-12)


sliver = np.maximum(height(start, n0), height(nodes, n1)) < SLIVER_CM
report["triangles_turned_over"] = int(((cosine < 0) & ~sliver).sum())
report["slivers_turned_over"] = int(((cosine < 0) & sliver).sum())
touched = (far[tri] > 0).any(1)
area = np.linalg.norm(n1[touched], axis=1) / np.maximum(np.linalg.norm(n0[touched], axis=1), 1e-12)
report["touched_triangles_area_ratio"] = {"min": round(float(area.min()), 3), "median": round(float(np.median(area)), 3),
                                          "max": round(float(area.max()), 3)} if touched.any() else None
np.savez(OUT, nodes=nodes, eye_l_shift=np.zeros(3), eye_r_shift=np.zeros(3))
json.dump(report, open(REPORT, "w", encoding="utf-8"), indent=1)
print("HEAD LOCAL OK: %d of %d nodes moved, %.2f cm at most, %d triangles turned over" %
      (report["moved_nodes"], len(nodes), report["moved_max_cm"], report["triangles_turned_over"]))
