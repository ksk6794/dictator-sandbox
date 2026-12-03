"""Head likeness to photos: a wrapped face's shape brought to photos of the person (plain Python: numpy, scipy, Pillow).
  python Tools/python/head_photo_fit.py side  <spec.json> <mesh.npz> <render dir> <out dir>
  python Tools/python/head_photo_fit.py front <spec.json> <mesh.npz> <render dir> <out dir> <base mesh.npz>

mesh.npz     the wrap as head_mesh_io.py dump writes it (cm, Blender's axes: x to the head's left, -y forward, z up)
render dir   head_photo_render.py's pictures of that wrap (front.png, side_r.png, views.json)

side   The profile. The photo's profile, traced by eye in the spec, is put on the model's side view by a similarity that
       carries the spec's anchors (nasion, nose tip, the nose's base, chin) onto the model's; each traced point loses the
       hair's thickness along the outline's inward normal. The model's own outline is read from its side picture; every
       outline point is paired with the closest point of the photo's, and a thin plate spline in the side plane (y, z) made
       from the pairs, held at 0 on the neck below the body's seam, moves every point of the head (all x alike). Then the
       ears: the spec's four ear points of the photo against the model's, one shift (and the change of scale) for the ear,
       whole within it and fading out round it, on the head's sides only.
front  The width. The photo is put on the model's front picture by a similarity over the face finder's (MediaPipe) inner
       landmarks of each (lm.json in the render dir and in the spec's photo landmarks); the outline of each, row by row on the
       person's left (the photo's flag behind it; the hair's thickness above the given heights taken off), gives the change
       of half-width; a spline in (|x|, z) moves x, mirrored, so the head stays symmetric.
Both: the eyes move whole with the skin about them (the field at each eyeball's centre), the skin within
eye_rigid_within_cm of it as the eye, blended out to eye_blend_to_cm; nothing moves below neck_fixed_below_cm and all of
the field from neck_free_above_cm. Writes moved.npz (nodes, eye_l_shift, eye_r_shift) for head_mesh_io.py apply,
fit.json (what was measured) and pictures of the outlines."""

import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw
from scipy.interpolate import RBFInterpolator
from scipy.ndimage import binary_erosion

MODE, SPEC, MESH, RENDER, OUT = sys.argv[1:6]
os.makedirs(OUT, exist_ok=True)
spec = json.load(open(SPEC, encoding="utf-8"))
mesh = np.load(MESH)
nodes = mesh["nodes"].copy()
views = json.load(open(os.path.join(RENDER, "views.json"), encoding="utf-8"))
solve = spec["solve"]
report = {"mode": MODE}


def smoothstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def similarity(src, dst):
    """Scale, turn and shift (no mirror) carrying src onto dst in the least squares; returns f(points), scale, degrees."""
    ms, md = src.mean(0), dst.mean(0)
    s, d = src - ms, dst - md
    u, sig, vt = np.linalg.svd(s.T @ d)
    k = np.eye(2)
    if np.linalg.det(u @ vt) < 0:
        k[1, 1] = -1
    r = (u @ k @ vt).T
    scale = (sig * np.diag(k)).sum() / (s * s).sum()
    return (lambda p: (np.asarray(p, float) - ms) @ r.T * scale + md), scale, float(np.degrees(np.arctan2(r[1, 0], r[0, 0])))


def picture_mask(path):
    """The head in one of head_photo_render.py's pictures: what is not its plain background."""
    im = np.asarray(Image.open(path).convert("RGB")).astype(float)
    bg = im[2, 2]
    return np.abs(im - bg).sum(2) > 12


def outline_points(mask, step_px):
    """The mask's outer boundary pixels (x, y), thinned to about one every step_px."""
    edge = mask & ~binary_erosion(mask)
    ys, xs = np.nonzero(edge)
    pts = np.stack([xs, ys], 1).astype(float)
    keep, taken = [], np.zeros(len(pts), bool)
    order = np.lexsort((pts[:, 0], pts[:, 1]))
    grid = {}
    for i in order:
        key = (int(pts[i, 0] // step_px), int(pts[i, 1] // step_px))
        if key not in grid:
            grid[key] = i
    return pts[list(grid.values())]


def closest_on_polyline(p, line):
    """For each point the closest point of the polyline and the index of its segment."""
    a, b = line[:-1], line[1:]
    ab = b - a
    t = np.clip(((p[:, None, :] - a[None]) * ab[None]).sum(2) / np.maximum((ab * ab).sum(1), 1e-12)[None], 0, 1)
    c = a[None] + t[..., None] * ab[None]
    d = np.linalg.norm(c - p[:, None, :], axis=2)
    j = d.argmin(1)
    return c[np.arange(len(p)), j], j, t[np.arange(len(p)), j]


def apply_field(disp):
    """The neck held, the eyes moved whole with the skin about them; returns the moved nodes and the eyes' shifts."""
    z = nodes[:, 2]
    disp = disp * smoothstep(solve["neck_fixed_below_cm"], solve["neck_free_above_cm"], z)[:, None]
    shifts = {}
    for side in ("eye_l", "eye_r"):
        centre = mesh[side].mean(0)
        near = np.linalg.norm(nodes - centre, axis=1)
        i = near.argmin()
        # the field at the eye's centre: the mean of the skin's within the rigid radius
        inside = near < solve["eye_rigid_within_cm"]
        shift = disp[inside].mean(0) if inside.any() else disp[i]
        w = smoothstep(solve["eye_rigid_within_cm"], solve["eye_blend_to_cm"], near)[:, None]
        disp = w * disp + (1 - w) * shift
        shifts[side] = shift
    return nodes + disp, shifts


def node_normals(points=None):
    points = nodes if points is None else points
    tri = mesh["triangles"]
    f = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    n = np.zeros_like(points)
    for k in range(3):
        np.add.at(n, tri[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def smooth_normals(radius_cm, use):
    """Each node's normal as the mean of the normals of the used nodes within radius_cm: the head's shape, not its folds."""
    from scipy.spatial import cKDTree
    n = node_normals()
    tree = cKDTree(nodes[use])
    nu = n[use]
    out = np.zeros_like(n)
    for i, near in enumerate(tree.query_ball_point(nodes, radius_cm)):
        out[i] = nu[near].sum(0) if near else n[i]
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)


def polygon_inside(p, poly):
    inside = np.zeros(len(p), bool)
    for a, b in zip(poly, np.roll(poly, -1, axis=0)):
        cross = ((a[1] > p[:, 1]) != (b[1] > p[:, 1]))
        x_at = a[0] + (p[:, 1] - a[1]) * (b[0] - a[0]) / (b[1] - a[1] + 1e-12)
        inside ^= cross & (p[:, 0] < x_at)
    return inside


def polygon_distance(p, poly):
    ring = np.vstack([poly, poly[:1]])
    _, _, _ = None, None, None
    c, _, _ = closest_on_polyline(p, ring)
    return np.linalg.norm(c - p, axis=1)


def to_px(view, p3):
    c = np.array(view["centre_cm"]); r = np.array(view["right"]); u = np.array(view["up"])
    k = view["size"] / view["width_cm"]
    d = np.asarray(p3) - c
    return np.stack([view["size"] / 2 + (d @ r) * k, view["size"] / 2 - (d @ u) * k], -1)


def from_px(view, px, depth_axis_value=0.0):
    c = np.array(view["centre_cm"]); r = np.array(view["right"]); u = np.array(view["up"])
    k = view["size"] / view["width_cm"]
    px = np.asarray(px, float)
    return c + np.outer((px[:, 0] - view["size"] / 2) / k, r) + np.outer(-(px[:, 1] - view["size"] / 2) / k, u)


if MODE == "side":
    side = spec["side"]
    view = views["side_r"]
    # the side plane: (f, z) with f = -y, forward
    def plane(yz):
        yz = np.asarray(yz, float)
        return np.stack([-yz[..., 0], yz[..., 1]], -1)
    names = list(side["anchors"])
    photo_a = np.array([side["anchors"][n]["photo"] for n in names], float) * [1, -1]
    model_a = plane([side["anchors"][n]["model"] for n in names])
    to_model, scale, turn = similarity(photo_a, model_a)
    report["side_similarity"] = {"cm_per_px": round(scale, 5), "turn_deg": round(turn, 2),
                                 "anchor_residual_cm": np.linalg.norm(to_model(photo_a) - model_a, axis=1).round(3).tolist()}
    prof = np.array(side["profile"], float)
    line = to_model(prof[:, :2] * [1, -1])
    # the hair's thickness off along the inward normal (toward the outline's centre of mass)
    tang = np.gradient(line, axis=0)
    tang /= np.linalg.norm(tang, axis=1, keepdims=True)
    normal = np.stack([-tang[:, 1], tang[:, 0]], 1)
    centre = line.mean(0)
    flip = ((centre - line) * normal).sum(1) < 0
    normal[flip] *= -1
    line = line + normal * prof[:, 2:3]
    # the model's outline from its side picture
    mask = picture_mask(os.path.join(RENDER, "side_r.png"))
    px = outline_points(mask, 6)
    p3 = from_px(view, px)
    ours = plane(p3[:, [1, 2]])
    low = side["profile_lowest_z_cm"]
    ours = ours[ours[:, 1] > low]
    target, seg, t = closest_on_polyline(ours, line)
    gap = np.linalg.norm(target - ours, axis=1)
    use = (gap < 3.0) & ~((seg == 0) & (t <= 0)) & ~((seg == len(line) - 2) & (t >= 1))
    src, dst = ours[use], target[use]
    report["side_pairs"] = int(use.sum())
    report["side_photo_outline_yz"] = np.stack([-line[:, 0], line[:, 1]], 1).round(3).tolist()
    report["side_photo_ear_yz"] = []
    report["side_gap_cm"] = {"median": round(float(np.median(gap[use])), 3), "p90": round(float(np.percentile(gap[use], 90)), 3),
                             "max": round(float(gap[use].max()), 3)}
    # held: the neck under the seam
    ff, zz = np.meshgrid(np.linspace(-14, 14, 15), np.linspace(128, solve["neck_fixed_below_cm"], 5))
    held = np.stack([ff.ravel(), zz.ravel()], 1)
    rbf = RBFInterpolator(np.vstack([src, held]), np.vstack([dst - src, np.zeros_like(held)]), kernel="thin_plate_spline",
                          smoothing=solve["smoothing"])
    d2 = rbf(plane(nodes[:, [1, 2]]))
    disp = np.zeros_like(nodes)
    disp[:, 1] = -d2[:, 0]
    disp[:, 2] = d2[:, 1]
    # the ears: their four points after the field against the photo's
    ear = side["ear"]
    en = list(ear)
    e_photo = to_model(np.array([ear[n]["photo"] for n in en], float) * [1, -1])
    e_model = plane([ear[n]["model"] for n in en])
    e_after = e_model + rbf(e_model)
    _, ear_scale, ear_turn = similarity(e_after, e_photo)
    # the ear moved whole, its size and turn kept (four points picked by eye say little of them)
    ear_shift = (e_photo.mean(0) - e_after.mean(0)) * side.get("ear_share", 1.0)
    def ear_fit(p):
        return p + ear_shift
    report["side_photo_ear_yz"] = np.stack([-e_photo[:, 0], e_photo[:, 1]], 1).round(3).tolist()
    report["ear"] = {"shift_cm": ear_shift.round(2).tolist(), "field_at_ear_cm": (e_after - e_model).mean(0).round(2).tolist(),
                     "photo_scale_would_be": round(ear_scale, 3), "photo_turn_would_be_deg": round(ear_turn, 1),
                     "photo_points": e_photo.round(2).tolist(), "model_points": e_model.round(2).tolist()}
    moved2 = plane(nodes[:, [1, 2]]) + d2
    # whole within ear_radius_cm of the ear's middle (in space, on its own side of the head), none from ear_fade_to_cm
    ear_mid = e_model.mean(0)
    near_mid = (np.linalg.norm(plane(nodes[:, [1, 2]]) - ear_mid, axis=1) < 1.0) & (np.abs(nodes[:, 0]) > side["ear_x_min_cm"])
    ear_x = float(np.abs(nodes[near_mid, 0]).mean())
    report["ear"]["middle_x_cm"] = round(ear_x, 2)
    # the distance counted ear_face_stretch times over toward the face and down (the face and the jaw keep their place; the
    # scalp behind and above the ear takes the move up)
    rel = plane(nodes[:, [1, 2]]) - ear_mid
    k = side["ear_face_stretch"]
    rel[:, 0] = np.where(rel[:, 0] > 0, rel[:, 0] * k, rel[:, 0])
    rel[:, 1] = np.where(rel[:, 1] < 0, rel[:, 1] * k, rel[:, 1])
    dist = np.sqrt((np.abs(nodes[:, 0]) - ear_x) ** 2 + (rel ** 2).sum(1))
    w = 1 - smoothstep(side["ear_radius_cm"], side["ear_fade_to_cm"], dist)
    ear_d = ear_fit(moved2) - moved2
    ear3 = np.stack([np.zeros(len(nodes)), -ear_d[:, 0], ear_d[:, 1]], 1)
    # the skin slides along the head: the move's part along the head's normal, smoothed over a few centimetres so that the
    # ear's own folds do not count, is taken off (at the ear that normal is sideways and the move is whole; behind it the
    # skin faces backward and would bulge out)
    # the ear itself (inside its outline seen from the side, on the head's side) moves whole, as it is
    outline = plane(side["ear_outline_model"])
    yz = plane(nodes[:, [1, 2]])
    inside = polygon_inside(yz, outline)
    edge = polygon_distance(yz, outline)
    ear_part = np.where(inside, 1.0, 1 - smoothstep(0.0, side["ear_outline_margin_cm"], edge))
    ear_part *= smoothstep(side["ear_x_min_cm"] - 0.5, side["ear_x_min_cm"], np.abs(nodes[:, 0]))
    report["ear"]["ear_nodes"] = int((ear_part > 0.5).sum())
    # round it the skin slides along the head: the move's part along the head's normal (the mean of the normals of
    # the skin within ear_normal_radius_cm, the ear's own left out) is taken off; behind the ear the skin faces backward
    # and would bulge out
    n = smooth_normals(side["ear_normal_radius_cm"], ear_part < 0.5)
    slide = ear3 - (ear3 * n).sum(1, keepdims=True) * n
    # the ear goes out or in as the skin round its root does (the head is wider where it goes), each side its own way
    rigid = ear3.copy()
    ring = (ear_part < 0.05) & (edge < side["ear_outline_margin_cm"] + 1.0) & (np.abs(nodes[:, 0]) > side["ear_x_min_cm"])
    for sign in (1, -1):
        on = np.sign(nodes[:, 0]) == sign
        out_x = float(slide[ring & on, 0].mean()) if (ring & on).any() else 0.0
        rigid[on, 0] = out_x
        report["ear"]["out_cm_" + ("l" if sign > 0 else "r")] = round(out_x, 3)
    ear3 = ear_part[:, None] * rigid + (1 - ear_part[:, None]) * slide
    disp += ear3 * np.maximum(w, ear_part)[:, None]
    moved, shifts = apply_field(disp)
    # a picture: the photo's outline (red), the model's (cyan), the pairs
    pic = Image.open(os.path.join(RENDER, "side_r.png")).convert("RGB")
    dr = ImageDraw.Draw(pic)
    def back(pl):
        return to_px(view, np.stack([np.zeros(len(pl)), -pl[:, 0], pl[:, 1]], 1))
    lp = back(line)
    dr.line([tuple(p) for p in lp], fill=(255, 40, 40), width=2)
    for a, b in zip(back(src), back(dst)):
        dr.line([tuple(a), tuple(b)], fill=(255, 255, 0))
    for p in back(e_photo):
        dr.ellipse((p[0] - 4, p[1] - 4, p[0] + 4, p[1] + 4), outline=(255, 40, 40), width=2)
    for p in back(e_model):
        dr.ellipse((p[0] - 4, p[1] - 4, p[0] + 4, p[1] + 4), outline=(0, 255, 255), width=2)
    pic.save(os.path.join(OUT, "side_pairs.png"))
elif MODE == "front":
    front = spec["front"]
    view = views["front"]
    k = view["size"] / view["width_cm"]
    N = view["size"]
    # the photo on the model's front picture by the face finder's inner landmarks
    def landmarks(path, key_end):
        data = json.load(open(path, encoding="utf-8"))
        return np.array(data[next(k_ for k_ in data if k_.replace("\\", "/").endswith(key_end))]["points"])[:, :2]
    ours_lm = landmarks(os.path.join(RENDER, "lm.json"), "front.png")
    photo_lm = landmarks(front["landmarks"], front["landmarks_key"])
    oval = np.array(front["oval_landmarks"])
    inner = np.setdiff1d(np.arange(468), oval)
    to_ours, scale, turn = similarity(photo_lm[inner], ours_lm[inner])
    report["front_similarity"] = {"render_px_per_photo_px": round(scale, 4), "turn_deg": round(turn, 2),
                                  "inner_residual_cm_median": round(float(np.median(np.linalg.norm(
                                      to_ours(photo_lm[inner]) - ours_lm[inner], axis=1)) / k), 3)}
    # the photo drawn in the picture's frame: a picture pixel q is the photo's at the similarity's inverse
    ph = Image.open(front["photo"]).convert("RGB")
    a0 = to_ours(np.zeros((1, 2)))[0]
    ax = to_ours(np.array([[1.0, 0.0]]))[0] - a0
    ay = to_ours(np.array([[0.0, 1.0]]))[0] - a0
    m = np.linalg.inv(np.stack([ax, ay], 1))
    off = -m @ a0
    warped = ph.transform((N, N), Image.AFFINE, (m[0, 0], m[0, 1], off[0], m[1, 0], m[1, 1], off[1]),
                          resample=Image.BICUBIC, fillcolor=(0, 0, 0))
    wa = np.asarray(warped).astype(int)
    r_, g_, b_ = wa[..., 0], wa[..., 1], wa[..., 2]
    # the photo's background: the flag on the person's left (blue, red), the pale wall on the right
    photo_bg_left_side = ((b_ - r_) > front["bg_blue_over_red"]) | ((r_ - g_) > front["bg_red_over_green"])
    wall = front["bg_wall"]
    photo_bg_right_side = ((g_ - r_) >= wall["green_minus_red_at_least"]) & (r_ > wall["red_above"]) &         ((r_ - b_) < wall["red_minus_blue_below"])
    outside = (r_ + g_ + b_) == 0
    ours_mask = picture_mask(os.path.join(RENDER, "front.png"))
    mid_px = N / 2 + (0.0 - view["centre_cm"][0]) * k
    rows, pairs = [], []
    eye_y = float((mesh["eye_l"][:, 1].mean() + mesh["eye_r"][:, 1].mean()) / 2)
    hair = np.array(front["hair_cm_above_z"])
    for py in range(0, N, 4):
        z = view["centre_cm"][2] - (py - N / 2) / k
        if not (front["rows_z_cm"][0] <= z <= front["rows_z_cm"][1]):
            continue
        if any(lo <= z <= hi for lo, hi in front["skip_rows_z_cm"]):
            continue
        m0 = int(round(mid_px))
        cols = np.nonzero(ours_mask[py])[0]
        if not len(cols):
            continue
        ours_x = ((cols.max() - mid_px) + (mid_px - cols.min())) / 2 / k
        # each side from the middle out to the first background pixel; a row whose either side runs off the photo is left
        right = np.nonzero(photo_bg_left_side[py, m0:] | outside[py, m0:])[0]
        left = np.nonzero((photo_bg_right_side[py, :m0] | outside[py, :m0])[::-1])[0]
        if not len(right) or not len(left) or outside[py, m0 + right[0]] or outside[py, m0 - 1 - left[0]]:
            continue
        half_r = (m0 + right[0] - mid_px) / k
        half_l = (mid_px - (m0 - 1 - left[0])) / k
        # the photo's camera is near: an outline that lies depth cm behind the eyes is drawn smaller by D / (D + depth)
        band = np.abs(nodes[:, 2] - z) < 0.15
        far = nodes[band][np.argmax(np.abs(nodes[band, 0]))] if band.any() else None
        depth = float(far[1] - eye_y) if far is not None else 0.0
        grow = (front["camera_distance_cm"] + depth) / front["camera_distance_cm"]
        photo_x = (half_r + half_l) / 2 * grow - np.interp(z, hair[:, 0], hair[:, 1])
        rows.append([z, ours_x, photo_x, half_l, half_r, depth])
    rows = np.array(rows)
    report["front_rows"] = rows.round(2).tolist()
    src = [np.stack([rows[:, 1], rows[:, 0]], 1)]
    dx = [rows[:, 2] - rows[:, 1]]
    # the inner landmarks: their change of half-width, each side mirrored onto the other and averaged
    pairs_lr = front["inner_pairs"]
    p_ours = (ours_lm - [mid_px, 0]) / k
    p_photo = (to_ours(photo_lm) - [mid_px, 0]) / k
    for l_, r2 in pairs_lr:
        half_ours = (abs(p_ours[l_, 0]) + abs(p_ours[r2, 0])) / 2
        half_photo = (abs(p_photo[l_, 0]) + abs(p_photo[r2, 0])) / 2
        zl = view["centre_cm"][2] - (p_ours[l_, 1] + p_ours[r2, 1]) / 2 * 1.0 + 0.0
        zl = view["centre_cm"][2] - ((ours_lm[l_, 1] + ours_lm[r2, 1]) / 2 - N / 2) / k
        src.append(np.array([[half_ours, zl]]))
        dx.append(np.array([(half_photo - half_ours) * front["inner_share"]]))
    zs = np.linspace(125, 172, 30)
    src.append(np.stack([np.zeros_like(zs), zs], 1))
    dx.append(np.zeros_like(zs))
    held_x, held_z = np.meshgrid(np.linspace(0, 16, 9), np.linspace(125, solve["neck_fixed_below_cm"], 4))
    src.append(np.stack([held_x.ravel(), held_z.ravel()], 1))
    dx.append(np.zeros(held_x.size))
    src = np.vstack(src)
    dx = np.concatenate(dx)
    rbf = RBFInterpolator(src, dx[:, None], kernel="thin_plate_spline", smoothing=front["smoothing"])
    d1 = rbf(np.stack([np.abs(nodes[:, 0]), nodes[:, 2]], 1))[:, 0]
    disp = np.zeros_like(nodes)
    disp[:, 0] = np.sign(nodes[:, 0]) * d1
    report["front_change_cm"] = {"rows_median": round(float(np.median(rows[:, 2] - rows[:, 1])), 3),
                                 "rows_min": round(float((rows[:, 2] - rows[:, 1]).min()), 3),
                                 "rows_max": round(float((rows[:, 2] - rows[:, 1]).max()), 3)}
    moved, shifts = apply_field(disp)
    for side_ in ("eye_l", "eye_r"):
        if side_ + "_shift" in mesh.files:
            shifts[side_] = shifts[side_] + mesh[side_ + "_shift"]
    pic = Image.blend(Image.open(os.path.join(RENDER, "front.png")).convert("RGB"), warped, 0.5)
    dr = ImageDraw.Draw(pic)
    for z, ox, px_, hl, hr, _ in rows:
        py = N / 2 - (z - view["centre_cm"][2]) * k
        for sgn in (1, -1):
            dr.line([(mid_px + sgn * ox * k, py), (mid_px + sgn * px_ * k, py)], fill=(255, 255, 0))
            dr.ellipse((mid_px + sgn * px_ * k - 2, py - 2, mid_px + sgn * px_ * k + 2, py + 2), fill=(255, 40, 40))
        dr.point([(mid_px + hr * k, py), (mid_px - hl * k, py)], fill=(0, 255, 0))
    pic.save(os.path.join(OUT, "front_pairs.png"))

d = np.linalg.norm(moved - nodes, axis=1)
report["moved_cm"] = {"median": round(float(np.median(d)), 3), "p90": round(float(np.percentile(d, 90)), 3),
                      "max": round(float(d.max()), 3)}
report["eye_shift_cm"] = {k: np.round(v, 3).tolist() for k, v in shifts.items()}
report["height_cm"] = {"top_before": round(float(nodes[:, 2].max()), 2), "top_after": round(float(moved[:, 2].max()), 2)}
base_eye = {s_: mesh[s_] - (mesh[s_ + "_shift"] if s_ + "_shift" in mesh.files else 0) for s_ in ("eye_l", "eye_r")}
np.savez(os.path.join(OUT, "moved.npz"), nodes=moved, eye_l_shift=shifts["eye_l"], eye_r_shift=shifts["eye_r"],
         triangles=mesh["triangles"], node_of=mesh["node_of"], eye_l=base_eye["eye_l"] + shifts["eye_l"],
         eye_r=base_eye["eye_r"] + shifts["eye_r"])
json.dump(report, open(os.path.join(OUT, "fit.json"), "w", encoding="utf-8"), indent=1)
print("HEAD PHOTO FIT OK:", json.dumps(report))
