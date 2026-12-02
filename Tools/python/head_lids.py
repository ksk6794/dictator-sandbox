"""Head replacement: the eyelids of a wrapped face put right (Blender, background). Run after Tools/python/head_wrap.py.
  blender -b --python Tools/python/head_lids.py -- <mh_head.fbx> <target.fbx> <prepare.json> <wrap dir> <out dir>

The wrap gives the lids only what the tracker's contours give them (a ray through a contour point meets the lid or the
eyeball), so their edges came out jagged, thin and narrower than the freelancer's, and the skin that lines the eyeball
came up through the cornea. Here the MetaHuman's own lids, with their thickness and their lining, are carried onto the
freelancer's eyeball: every point of the skin round an eye is written in spherical terms about the eyeball's centre (the
angle from the eye's axis, phi, the turn about it, theta, and the distance from the centre), its distance kept above the
eyeball's surface as the MetaHuman had it, and phi moved so that the opening (for each theta, the least phi at which the
skin covers the eyeball) becomes the freelancer's: the target's skin, whose caps over the eyeballs head_prepare.py cut away,
seen from the eyeball's centre. The move is whole up to just past the lid's edge and fades out toward the back of the
eye. Round it the skin keeps the wrap's shape; a smooth solve joins the two over a few millimetres.
Then the opening as the front sees it (rays straight back into the face, the eyeball's sphere before the skin or not): the
MetaHuman's lid edge is thick and rounded and stands off the eyeball, so the same angles on the eyeball left an opening
taller and blunter at the inner corner than the freelancer's. For each direction in the face's plane the reach of the
opening is made the target's: the lid's points are moved toward or away from the eye's axis, each kept at its distance from
the eyeball's centre, whole up to 1 mm past the edge and none from 5 mm, and solved smoothly again (weight 15, bending
0.012), six rounds; SANDBOX_LIDS_FRONT_WEIGHT, _LAM and _ROUNDS change them.
Writes wrap_head.fbx (the skin), copies wrap_eye_l.fbx and wrap_eye_r.fbx, and lids.json (the openings before and after)."""

import json
import math
import os
import shutil
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

argv = sys.argv[sys.argv.index("--") + 1:]
MH, TARGET, PREPARE, WRAP, OUT = [os.path.abspath(a) for a in argv[:5]]
os.makedirs(OUT, exist_ok=True)
report = {}
bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


def part(source, keep):
    obj = source.copy()
    obj.data = source.data.copy()
    bpy.context.scene.collection.objects.link(obj)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    drop = [f for f in bm.faces if not keep(obj.material_slots[f.material_index].material.name)]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    return obj


def coords(obj):
    co = np.empty(len(obj.data.vertices) * 3)
    obj.data.vertices.foreach_get("co", co)
    m = np.array(obj.matrix_world)
    return (co.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]) * 100.0


def set_coords(obj, co_cm):
    m = np.array(obj.matrix_world)
    local = (co_cm / 100.0 - m[:3, 3]) @ np.linalg.inv(m[:3, :3]).T
    obj.data.vertices.foreach_set("co", local.ravel())
    obj.data.update()


def triangles(obj):
    obj.data.calc_loop_triangles()
    t = np.empty(len(obj.data.loop_triangles) * 3, dtype=np.int32)
    obj.data.loop_triangles.foreach_get("vertices", t)
    return t.reshape(-1, 3)


mh = [o for o in import_fbx(MH) if o.name.endswith("_LOD0")][0]
skin = part(mh, lambda n: n.startswith("M_GrayTexture_Head"))
eye_parts = {"l": part(mh, lambda n: n == "M_GrayTexture_Eyes"), "r": part(mh, lambda n: n == "M_GrayTexture_Eyes_4")}
bpy.data.objects.remove(mh)
sv = coords(skin)
key = np.round(sv * 1e4).astype(np.int64)
_, first, node_of = np.unique(key, axis=0, return_index=True, return_inverse=True)
node_of = node_of.ravel()
s0 = sv[first]
n_nodes = len(s0)
tri = node_of[triangles(skin)]
tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]
edges = np.unique(np.sort(np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), axis=1), axis=0)
deg = np.bincount(edges.ravel(), minlength=n_nodes).astype(float)

wrapped = import_fbx(os.path.join(WRAP, "wrap_head.fbx"))[0]
wv = coords(wrapped)
assert len(wv) == len(sv), (len(wv), len(sv))
cur = wv[first]
bpy.data.objects.remove(wrapped)

target = import_fbx(TARGET)[0]
tv = coords(target)
ttri = triangles(target)
target_tree = BVHTree.FromPolygons([Vector(p) for p in tv], ttri.tolist())
# the target's open edges (the cut eye caps): a closest point on a triangle that touches one is no correspondence
t_edges = np.sort(np.concatenate([ttri[:, [0, 1]], ttri[:, [1, 2]], ttri[:, [2, 0]]]), axis=1)
t_unique, t_count = np.unique(t_edges, axis=0, return_counts=True)
t_rim = np.zeros(len(tv), dtype=bool)
t_rim[t_unique[t_count == 1].ravel()] = True
tri_on_rim = t_rim[ttri].any(axis=1)
bpy.data.objects.remove(target)

prepare = json.load(open(PREPARE, encoding="utf-8"))
eye_to = {("l" if e["centre_cm"][0] > 0 else "r"): (np.array(e["centre_cm"]), e["radius_cm"]) for e in prepare["eyes"]}
eye_from = {}
for side, obj in eye_parts.items():
    ev = coords(obj)
    eye_from[side] = ((ev.min(0) + ev.max(0)) / 2, float(((ev.max(0) - ev.min(0)) / 2).mean()))

# The eye's frame: its axis looks along -Y (the face's forward in these coordinates); theta turns from +X toward +Z.
F = np.array([0.0, -1.0, 0.0])
X = np.array([1.0, 0.0, 0.0])
Z = np.array([0.0, 0.0, 1.0])
BINS = 72
thetas = (np.arange(BINS) + 0.5) / BINS * 2 * math.pi


def direction(theta, phi):
    return np.cos(phi)[..., None] * F + np.sin(phi)[..., None] * (np.cos(theta)[..., None] * X + np.sin(theta)[..., None] * Z)


def spherical(points, centre):
    d = points - centre
    rho = np.linalg.norm(d, axis=1)
    phi = np.arccos(np.clip((d @ F) / np.maximum(rho, 1e-9), -1, 1))
    theta = np.mod(np.arctan2(d @ Z, d @ X), 2 * math.pi)
    return rho, phi, theta


def opening(tree, centre, radius):
    """For each theta, the least phi (radians) at which a ray out of the eyeball's surface meets the skin within 6 mm."""
    out = np.full(BINS, np.nan)
    for k, th in enumerate(thetas):
        for phi_deg in np.arange(2.0, 110.0, 0.5):
            d = direction(np.array(th), np.array(math.radians(phi_deg)))
            hit = tree.ray_cast(Vector(centre + d * (radius - 0.05)), Vector(d), 0.65)
            if hit[0] is not None:
                out[k] = math.radians(phi_deg)
                break
    return out


def smooth_circular(values, half=2):
    v = np.where(np.isnan(values), np.nanmedian(values), values)
    return np.array([np.mean(np.take(v, range(k - half, k + half + 1), mode="wrap")) for k in range(len(v))])


def bin_of(theta):
    return np.minimum((theta / (2 * math.pi) * BINS).astype(int), BINS - 1)


s0_tree = BVHTree.FromPolygons([Vector(p) for p in s0], tri.tolist())
cur_tree = BVHTree.FromPolygons([Vector(p) for p in cur], tri.tolist())
wanted = cur.copy()
lid_w = np.zeros(n_nodes)
for side in ("l", "r"):
    (c_from, r_from), (c_to, r_to) = eye_from[side], eye_to[side]
    phi_mh = smooth_circular(opening(s0_tree, c_from, r_from))
    phi_t = smooth_circular(opening(target_tree, c_to, r_to))
    phi_wrap = opening(cur_tree, c_to, r_to)
    delta = phi_t - phi_mh
    rho, phi, theta = spherical(s0, c_from)
    b = bin_of(theta)
    # the region: round this eye, within 1 cm of the eyeball and not behind it
    region = (rho < r_from + 1.0) & (phi < math.radians(115))
    other = "r" if side == "l" else "l"
    region &= np.linalg.norm(s0 - eye_from[other][0], axis=1) > rho
    edge = phi_mh[b]
    fade = np.clip((math.radians(115) - phi) / np.maximum(math.radians(115) - (edge + math.radians(8)), 1e-3), 0, 1)
    phi_new = phi + delta[b] * fade
    rho_new = rho - r_from + r_to
    place = c_to + direction(theta, phi_new) * rho_new[:, None]
    # how much the MetaHuman's lid holds: whole within 3.5 mm of the eyeball's surface, none beyond 8 mm
    hold = np.clip((0.8 - (rho - r_from)) / 0.45, 0, 1) * region
    take = hold > lid_w
    wanted[take] = place[take]
    lid_w = np.maximum(lid_w, hold)
    report[side] = {"phi_mh_deg": np.degrees(phi_mh).round(1).tolist(), "phi_target_deg": np.degrees(phi_t).round(1).tolist(),
                    "phi_wrap_deg": np.degrees(phi_wrap).round(1).tolist(), "region_nodes": int(region.sum()),
                    "held_nodes": int((hold > 0).sum())}

# --- the solve: the lids where the MetaHuman's go, the rest where the wrap put it, joined smoothly (about 3 mm)
e_len = np.linalg.norm(s0[edges[:, 0]] - s0[edges[:, 1]], axis=1)
e_w = 1.0 / np.maximum(e_len, 1e-3) ** 2
sum_w = np.bincount(edges[:, 0], e_w, n_nodes) + np.bincount(edges[:, 1], e_w, n_nodes)
h = (np.bincount(edges[:, 0], e_len, n_nodes) + np.bincount(edges[:, 1], e_len, n_nodes)) / np.maximum(deg, 1)
area = h * h


def lap(x):
    out = sum_w[:, None] * x
    np.add.at(out, edges[:, 0], -e_w[:, None] * x[edges[:, 1]])
    np.add.at(out, edges[:, 1], -e_w[:, None] * x[edges[:, 0]])
    return out


bend_diag = area * sum_w ** 2 + np.bincount(edges[:, 0], area[edges[:, 1]] * e_w ** 2, n_nodes) + \
    np.bincount(edges[:, 1], area[edges[:, 0]] * e_w ** 2, n_nodes)


def solve(weight, target_disp, lam, x0, iterations=4000):
    wa = weight * area

    def a(x):
        return lam * lap(area[:, None] * lap(x)) + wa[:, None] * x
    pre = 1.0 / (lam * bend_diag + wa)
    b_ = wa[:, None] * target_disp
    x = x0.copy()
    r = b_ - a(x)
    z_ = pre[:, None] * r
    p = z_.copy()
    rz = (r * z_).sum(0)
    bnorm = max(1e-12, np.sqrt((b_ * b_).sum(0).max()))
    for k in range(iterations):
        ap = a(p)
        alpha = rz / np.maximum((p * ap).sum(0), 1e-300)
        x += alpha * p
        r -= alpha * ap
        if np.sqrt((r * r).sum(0).max()) < 1e-7 * bnorm:
            break
        z_ = pre[:, None] * r
        new = (r * z_).sum(0)
        p = z_ + (new / np.maximum(rz, 1e-300)) * p
        rz = new
    return x, k + 1


# Near the lids the wrap's own shape is let go of, so the solve can join the two; elsewhere it is held as it was.
near_lid = np.zeros(n_nodes)
for side in ("l", "r"):
    rho = np.linalg.norm(s0 - eye_from[side][0], axis=1)
    near_lid = np.maximum(near_lid, np.clip((eye_from[side][1] + 1.3 - rho) / 0.5, 0, 1))
weight = 200.0 * lid_w + np.where(lid_w > 0, 0.0, 1.0) * (1.0 - 0.98 * near_lid)
disp, iters = solve(weight, wanted - s0, 0.003, cur - s0)
report["cg_iterations"] = iters


def node_normals(points):
    fn = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    vn = np.zeros_like(points)
    for k in range(3):
        np.add.at(vn, tri[:, k], fn)
    return vn / (np.linalg.norm(vn, axis=1)[:, None] + 1e-12)


# --- the ring round the lids, from 2.5 mm off the eyeball to 2.2 cm, drawn onto the freelancer's skin again: the wrap left
# it rippled where the lids' landmarks pulled. Only the outer skin (its normal away from the eyeball), not the lids' backs.
n_s0 = node_normals(s0)
ring = np.zeros(n_nodes, dtype=bool)
for side in ("l", "r"):
    c_from, r_from = eye_from[side]
    rho, phi, _ = spherical(s0, c_from)
    radial = (s0 - c_from) / np.maximum(rho, 1e-9)[:, None]
    ring |= (rho > r_from + 0.25) & (rho < r_from + 2.2) & (phi < math.radians(100)) & ((n_s0 * radial).sum(1) > 0.2)
ring &= lid_w < 0.999
report["ring_nodes"] = int(ring.sum())
report["ring_rounds"] = []
for lam, tol in [(0.06, 0.6), (0.016, 0.5), (0.004, 0.4), (0.002, 0.3)]:
    cur_pts = s0 + disp
    normals = node_normals(cur_pts)
    near = np.zeros((n_nodes, 3))
    ok = np.zeros(n_nodes, dtype=bool)
    for i in np.where(ring)[0]:
        loc, nt, face_index, dist = target_tree.find_nearest(Vector(cur_pts[i]), tol)
        if loc is not None and not tri_on_rim[face_index] and np.dot(normals[i], nt) > 0.75:
            near[i] = loc
            ok[i] = True
    w_icp = ok * (1.0 - lid_w)
    w_keep = np.where(ring | (lid_w > 0), 0.0, 1.0 - 0.98 * near_lid)
    w_lid = 200.0 * lid_w
    weight = w_icp + w_keep + w_lid
    target_disp = (w_icp[:, None] * (near - s0) + w_keep[:, None] * (cur - s0) + w_lid[:, None] * (wanted - s0))
    target_disp = np.where(weight[:, None] > 0, target_disp / np.maximum(weight, 1e-12)[:, None], 0.0)
    disp, iters = solve(weight, target_disp, lam, disp)
    res = np.linalg.norm((s0 + disp)[ok] - near[ok], axis=1)
    report["ring_rounds"].append({"lam": lam, "matched": int(ok.sum()), "cg": iters,
                                  "residual_cm_median": round(float(np.median(res)), 3),
                                  "residual_cm_p90": round(float(np.percentile(res, 90)), 3)})
    print("ring", report["ring_rounds"][-1], flush=True)
final = s0 + disp
f0 = np.cross(s0[tri[:, 1]] - s0[tri[:, 0]], s0[tri[:, 2]] - s0[tri[:, 0]])
f1 = np.cross(final[tri[:, 1]] - final[tri[:, 0]], final[tri[:, 2]] - final[tri[:, 0]])
turn = (f0 * f1).sum(1) / (np.linalg.norm(f0, axis=1) * np.linalg.norm(f1, axis=1) + 1e-12)
report["folded_triangles"] = int((turn < 0).sum())
report["turned_over_60deg"] = int((turn < 0.5).sum())
report["move_outside_eyes_cm_max"] = round(float(np.linalg.norm(final - cur, axis=1)[(lid_w == 0) & (near_lid == 0)].max()), 4)
final_tree = BVHTree.FromPolygons([Vector(p) for p in final], tri.tolist())
for side in ("l", "r"):
    c_to, r_to = eye_to[side]
    phi_f = opening(final_tree, c_to, r_to)
    report[side]["phi_final_deg"] = np.degrees(phi_f).round(1).tolist()
    pt = np.radians(report[side]["phi_target_deg"])
    pw = np.radians(report[side]["phi_wrap_deg"])
    report[side]["opening_miss_deg"] = {"wrap_median": round(float(np.degrees(np.nanmedian(np.abs(pw - pt)))), 2),
                                        "wrap_max": round(float(np.degrees(np.nanmax(np.abs(pw - pt)))), 2),
                                        "final_median": round(float(np.degrees(np.nanmedian(np.abs(phi_f - pt)))), 2),
                                        "final_max": round(float(np.degrees(np.nanmax(np.abs(phi_f - pt)))), 2)}
    # the skin inside the eyeball in front of it (it shows through the cornea)
    rho, phi, _ = spherical(final, c_to)
    inside = (rho < r_to - 0.02) & (phi < math.radians(60))
    rho_w, phi_w, _ = spherical(cur, c_to)
    inside_w = (rho_w < r_to - 0.02) & (phi_w < math.radians(60))
    c_from, r_from = eye_from[side]
    rho_m, phi_m, _ = spherical(s0, c_from)
    inside_m = (rho_m < r_from - 0.02) & (phi_m < math.radians(60))
    # how deep: the MetaHuman's own lining lies 5 mm and more inside, behind the eye; within 1.5 mm it shows through
    shallow = lambda r_, p_, rr: int(((r_ < rr - 0.02) & (r_ > rr - 0.15) & (p_ < math.radians(60))).sum())
    report[side]["skin_inside_front"] = {"metahuman": int(inside_m.sum()), "wrap": int(inside_w.sum()), "final": int(inside.sum()),
                                         "shallow_metahuman": shallow(rho_m, phi_m, r_from),
                                         "shallow_wrap": shallow(rho_w, phi_w, r_to), "shallow_final": shallow(rho, phi, r_to)}
    print("LIDS", side, report[side]["opening_miss_deg"], report[side]["skin_inside_front"], flush=True)

# --- the opening as the front sees it
FRONT_BINS = 144
f_thetas = (np.arange(FRONT_BINS) + 0.5) / FRONT_BINS * 2 * math.pi
RAY = np.array([0.0, 1.0, 0.0])


def front_reach(tree, centre, radius):
    """For each direction in the face's plane, how far from the eye's axis (cm) a ray straight back still meets the eyeball
    before the skin."""
    out = np.zeros(FRONT_BINS)
    for k, th in enumerate(f_thetas):
        u = np.array([math.cos(th), 0.0, math.sin(th)])
        reach = 0.0
        for s_ in np.arange(0.005, radius, 0.005):
            o = centre + u * s_ - RAY * 5.0
            # the sphere first: distance along the ray to it
            q = o - centre
            bq = (q * RAY).sum()
            disc = bq * bq - ((q * q).sum() - radius * radius)
            if disc < 0:
                break
            t_eye = -bq - math.sqrt(disc)
            hit = tree.ray_cast(Vector(o), Vector(RAY), t_eye)
            if hit[0] is not None:
                break
            reach = s_
        out[k] = reach
    return out


def front_area(reach):
    return float(0.5 * (reach ** 2).sum() * (2 * math.pi / FRONT_BINS)) * 100  # mm^2


FRONT_WEIGHT = float(os.environ.get("SANDBOX_LIDS_FRONT_WEIGHT", "15"))
FRONT_LAM = float(os.environ.get("SANDBOX_LIDS_FRONT_LAM", "0.012"))
FRONT_ROUNDS = int(os.environ.get("SANDBOX_LIDS_FRONT_ROUNDS", "6"))
report["front"] = []
for round_ in range(FRONT_ROUNDS + 1):
    cur_pts = s0 + disp
    tree_f = BVHTree.FromPolygons([Vector(p) for p in cur_pts], tri.tolist())
    wanted_f = cur_pts.copy()
    w_front = np.zeros(n_nodes)
    entry = {"round": round_}
    for side in ("l", "r"):
        c_to, r_to = eye_to[side]
        r_t = front_reach(target_tree, c_to, r_to)
        r_f = front_reach(tree_f, c_to, r_to)
        miss = np.abs(r_f - r_t)
        entry[side] = {"area_target_mm2": round(front_area(r_t), 1), "area_mm2": round(front_area(r_f), 1),
                       "miss_mm_median": round(float(np.median(miss)) * 10, 2), "miss_mm_max": round(float(miss.max()) * 10, 2)}
        if round_ == FRONT_ROUNDS:
            continue
        r_t_s = smooth_circular(r_t, 1)
        r_f_s = smooth_circular(r_f, 1)
        d = cur_pts - c_to
        rho = np.linalg.norm(d, axis=1)
        plane = d[:, [0, 2]]
        s_ = np.linalg.norm(plane, axis=1)
        th = np.mod(np.arctan2(plane[:, 1], plane[:, 0]), 2 * math.pi)
        kb = np.minimum((th / (2 * math.pi) * FRONT_BINS).astype(int), FRONT_BINS - 1)
        edge = r_f_s[kb]
        fade = np.clip((edge + 0.5 - s_) / 0.4, 0, 1)
        lid = (rho < r_to + 0.8) & (d[:, 1] < 0) & (np.linalg.norm(cur_pts - eye_to["r" if side == "l" else "l"][0], axis=1) > rho)
        w = fade * lid
        s_new = s_ + (r_t_s[kb] - edge) * w
        scale = np.where(s_ > 1e-6, s_new / np.maximum(s_, 1e-6), 1.0)
        p_new = plane * scale[:, None]
        y_new = -np.sqrt(np.maximum(rho ** 2 - (p_new ** 2).sum(1), 0.0))
        place = c_to + np.stack([p_new[:, 0], y_new, p_new[:, 1]], 1)
        take = w > w_front
        wanted_f[take] = place[take]
        w_front = np.maximum(w_front, w)
    report["front"].append(entry)
    print("FRONT", entry, flush=True)
    if round_ == FRONT_ROUNDS:
        break
    keep_w = np.where(w_front > 0, 0.0, 1.0 - 0.98 * near_lid) + np.where(ring & (w_front == 0), 1.0, 0.0)
    weight = FRONT_WEIGHT * w_front + keep_w
    target_disp = np.where(w_front[:, None] > 0, wanted_f - s0, cur_pts - s0)
    disp, iters = solve(weight, target_disp, FRONT_LAM, disp)
final = s0 + disp
f1 = np.cross(final[tri[:, 1]] - final[tri[:, 0]], final[tri[:, 2]] - final[tri[:, 0]])
turn = (f0 * f1).sum(1) / (np.linalg.norm(f0, axis=1) * np.linalg.norm(f1, axis=1) + 1e-12)
report["folded_triangles_after_front"] = int((turn < 0).sum())
report["move_outside_eyes_cm_max_after_front"] = round(float(np.linalg.norm(final - cur, axis=1)[(lid_w == 0) & (near_lid == 0)].max()), 4)
folded = np.where(turn < 0)[0]
at = []
for t_ in folded:
    c_ = final[tri[t_]].mean(0)
    side = "l" if c_[0] > 0 else "r"
    d_ = c_ - eye_to[side][0]
    n_ = f1[t_] / (np.linalg.norm(f1[t_]) + 1e-12)
    at.append([side, *np.round(d_ * 10, 1).tolist(), round(float(np.linalg.norm(d_) * 10 - eye_to[side][1] * 10), 1), round(float(-n_[1]), 2)])
report["folded_after_front_at_mm"] = at
print("FRONT folded", report["folded_triangles_after_front"], flush=True)

set_coords(skin, final[node_of])
export = dict(use_selection=True, apply_scale_options="FBX_SCALE_UNITS", object_types={"MESH"}, mesh_smooth_type="FACE",
              use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, path_mode="STRIP")
bpy.ops.object.select_all(action="DESELECT")
skin.select_set(True)
bpy.context.view_layer.objects.active = skin
skin.name = "wrap_head"
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "wrap_head.fbx"), **export)
for name in ("wrap_eye_l.fbx", "wrap_eye_r.fbx"):
    if os.path.abspath(WRAP) != os.path.abspath(OUT):
        shutil.copy(os.path.join(WRAP, name), os.path.join(OUT, name))
with open(os.path.join(OUT, "lids.json"), "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HEAD LIDS OK", report["folded_triangles"], report["move_outside_eyes_cm_max"])
