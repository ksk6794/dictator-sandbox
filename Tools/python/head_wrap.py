"""Head replacement: the MetaHuman's own head skin wrapped onto the freelancer's head (Blender, background), so the face can
be fitted from vertices in MetaHuman topology (ImportFromTemplate, matched by UV) instead of by the conform's ICP.
  blender -b --python Tools/python/head_wrap.py -- <mh_head.fbx> <target.fbx> <render.fbx> <mh_tracking.json>
          <target_tracking.json> <camera.json> <prepare.json> <out dir>

mh_head.fbx         the character's head exported unrigged (Tools/python/metahuman_head.py, steps unrig and export): its
                    LOD0 is one mesh of parts by material, the skin "Head", the eyes "Eyes" (left, +X) and "Eyes_4"
target.fbx          head_target.fbx of Tools/python/head_prepare.py (the eye caps cut away)
render.fbx          head_render.fbx of head_prepare.py (the head with its eyeballs, as the tracker saw it)
*_tracking.json     the face tracker's contours on a picture of each head from the same camera (camera.json), from
                    Tools/python/head_track_render.py and the track step of metahuman_head.py
prepare.json        where the freelancer's eyeballs are (head_prepare.py)

The wrap: 3D landmarks where the camera's ray through each contour point meets each head (eyelids, lips, nasolabial
folds); a smooth (biharmonic) warp of the skin that carries its landmarks onto the target's; then rounds of closest
points on the target (a point is used only if the surfaces face the same way and it is near), each solved as a smooth
displacement with less stiffness every round. The skin that lines the eyeball (within 3 mm of it) is not drawn to the
target, whose eye openings are holes; it slides on the freelancer's eyeball instead, at the depth it had on the MetaHuman's.
The neck below 137 cm keeps its place (the body's neck meets it there; down there the two heads are within 1 mm) and
blends into the fit up to 139 cm. The eyes are moved whole onto the freelancer's eyeballs.
Writes wrap_head.fbx (the skin, UVs as they came), wrap_eye_l.fbx, wrap_eye_r.fbx and wrap.json (what was measured)."""

import json
import math
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

argv = sys.argv[sys.argv.index("--") + 1:]
MH, TARGET, RENDER, MH_TRACK, T_TRACK, CAMERA, PREPARE, OUT = argv[:8]
report = {}
bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


def part(source, keep):
    """A copy of source with only the faces whose material name passes keep()."""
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
    co = co.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]
    return co * 100.0  # cm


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


mh_objects = [o for o in import_fbx(MH) if o.name.endswith("_LOD0")]
assert len(mh_objects) == 1, [o.name for o in mh_objects]
mh = mh_objects[0]
skin = part(mh, lambda n: n.startswith("M_GrayTexture_Head"))
eye_l = part(mh, lambda n: n == "M_GrayTexture_Eyes")
eye_r = part(mh, lambda n: n == "M_GrayTexture_Eyes_4")
bpy.data.objects.remove(mh)
target = import_fbx(TARGET)[0]

# The skin as the FBX brings it is split at UV seams; the wrap works on welded points ("nodes") so the seams move as one.
sv = coords(skin)
key = np.round(sv * 1e4).astype(np.int64)
_, first, node_of = np.unique(key, axis=0, return_index=True, return_inverse=True)
node_of = node_of.ravel()
s0 = sv[first]
n_nodes = len(s0)
tri = node_of[triangles(skin)]
tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]
edges = np.concatenate([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]])
edges = np.unique(np.sort(edges, axis=1), axis=0)
deg = np.bincount(edges.ravel(), minlength=n_nodes).astype(float)
report["skin"] = {"vertices": len(sv), "nodes": n_nodes, "edges": len(edges)}

tv = coords(target)
ttri = triangles(target)
target_tree = BVHTree.FromPolygons([Vector(p) for p in tv], ttri.tolist())
# the target's open edges (the eye openings cut away, the neck's end): a closest point on a triangle that touches one is
# no correspondence, or the skin is pulled onto the rim
t_edges = np.sort(np.concatenate([ttri[:, [0, 1]], ttri[:, [1, 2]], ttri[:, [2, 0]]]), axis=1)
t_unique, t_count = np.unique(t_edges, axis=0, return_counts=True)
t_rim = np.zeros(len(tv), dtype=bool)
t_rim[t_unique[t_count == 1].ravel()] = True
tri_on_rim = t_rim[ttri].any(axis=1)
report["target_rim_vertices"] = int(t_rim.sum())


# The smoothness is measured in the surface's own scale: an edge weighs 1/length^2, so L d (L = D - W) is about -1.5 times
# the Laplacian of the displacement wherever the mesh is fine or coarse, and the bending energy sum a_i |L d|_i^2, a_i the
# square of the node's mean edge, is about the integral of |Laplacian d|^2 over the surface. The data terms are weighed
# by a_i too, so a dense patch (the lids, the lips, the nostrils) is neither stiffer nor softer than the skull. With
# stiffness lam (cm^4) the fit is smooth over about lam^(1/4) cm.
e_len = np.linalg.norm(s0[edges[:, 0]] - s0[edges[:, 1]], axis=1)
e_w = 1.0 / np.maximum(e_len, 1e-3) ** 2
sum_w = np.bincount(edges[:, 0], e_w, n_nodes) + np.bincount(edges[:, 1], e_w, n_nodes)
h = (np.bincount(edges[:, 0], e_len, n_nodes) + np.bincount(edges[:, 1], e_len, n_nodes)) / np.maximum(deg, 1)
area = h * h
report["mean_edge_cm"] = {"p5": round(float(np.percentile(h, 5)), 3), "median": round(float(np.median(h)), 3),
                          "p95": round(float(np.percentile(h, 95)), 3)}


def lap(x):
    out = sum_w[:, None] * x
    np.add.at(out, edges[:, 0], -e_w[:, None] * x[edges[:, 1]])
    np.add.at(out, edges[:, 1], -e_w[:, None] * x[edges[:, 0]])
    return out


bend_diag = area * sum_w ** 2 + np.bincount(edges[:, 0], area[edges[:, 1]] * e_w ** 2, n_nodes) +     np.bincount(edges[:, 1], area[edges[:, 0]] * e_w ** 2, n_nodes)


def solve(weight, wanted, lam, x0, iterations=4000):
    """The displacement d minimising lam * sum a |L d|^2 + sum a * weight * |d - wanted|^2: preconditioned conjugate
    gradients, the three axes at once."""
    wa = weight * area

    def a(x):
        return lam * lap(area[:, None] * lap(x)) + wa[:, None] * x
    pre = 1.0 / (lam * bend_diag + wa)
    b = wa[:, None] * wanted
    x = x0.copy()
    r = b - a(x)
    z_ = pre[:, None] * r
    p = z_.copy()
    rz = (r * z_).sum(0)
    bnorm = max(1e-12, np.sqrt((b * b).sum(0).max()))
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


# --- landmarks: the camera's ray through each contour point onto each head
with open(CAMERA, encoding="utf-8") as handle:
    cam = json.load(handle)
flip = np.array([1.0, -1.0, 1.0])  # Unreal (face toward +Y) to these coordinates (face toward -Y)
eye = np.array(cam["location"]) * flip
look = np.array(cam["head_centre"]) * flip
forward = (look - eye) / np.linalg.norm(look - eye)
right = np.cross(forward, [0.0, 0.0, 1.0])
right /= np.linalg.norm(right)
up = np.cross(right, forward)
half = math.tan(math.radians(cam["fov"]) / 2)


def ray(px, py, size):
    nx = (px + 0.5) / size * 2 - 1
    ny = 1 - (py + 0.5) / size * 2
    d = forward + nx * half * right + ny * half * up
    return d / np.linalg.norm(d)


def surface_point(tree, d):
    """Where the camera's ray meets the head as the tracker saw it (skin and eyeballs)."""
    hit, _, index, _ = tree.ray_cast(Vector(eye), Vector(d))
    if hit is None:
        raise RuntimeError("a contour point's ray misses the head")
    return np.array(hit), index


skin_tree = BVHTree.FromPolygons([Vector(p) for p in s0], tri.tolist())
# the MetaHuman as the tracker saw it: the skin and the eyes; a point on an eye is given to the nearest skin (the lid's edge)
seen = np.concatenate([s0, coords(eye_l), coords(eye_r)])
seen_tri = np.concatenate([tri, triangles(eye_l) + n_nodes, triangles(eye_r) + n_nodes + len(eye_l.data.vertices)])
mh_seen_tree = BVHTree.FromPolygons([Vector(p) for p in seen], seen_tri.tolist())
render_parts = import_fbx(RENDER)
r_points = [coords(o) for o in render_parts]
r_tris, base = [], 0
for o, pts in zip(render_parts, r_points):
    r_tris.append(triangles(o) + base)
    base += len(pts)
target_seen_tree = BVHTree.FromPolygons([Vector(p) for p in np.concatenate(r_points)], np.concatenate(r_tris).tolist())
for o in render_parts:
    bpy.data.objects.remove(o)
mh_track = json.load(open(MH_TRACK, encoding="utf-8"))
t_track = json.load(open(T_TRACK, encoding="utf-8"))
lm_weight = np.zeros(n_nodes)
lm_sum = np.zeros((n_nodes, 3))
lm_report = {}
lm_points = []  # (curve, corners, barycentric weights, the target's point)
for name in sorted(set(mh_track["curves"]) & set(t_track["curves"])):
    a_pts, b_pts = mh_track["curves"][name], t_track["curves"][name]
    if len(a_pts) != len(b_pts):
        continue
    moves = []
    for (ax, ay), (bx, by) in zip(a_pts, b_pts):
        p_mh, face = surface_point(mh_seen_tree, ray(ax, ay, mh_track["image"]))
        if face >= len(tri):
            loc, _, face, _ = skin_tree.find_nearest(Vector(p_mh))
            p_mh = np.array(loc)
        p_t, _ = surface_point(target_seen_tree, ray(bx, by, t_track["image"]))
        # the displacement of that point of the skin, given to its triangle's corners by their barycentric share
        corners = tri[face]
        a_, b_, c_ = s0[corners]
        v0, v1, v2 = b_ - a_, c_ - a_, p_mh - a_
        d00, d01, d11, d20, d21 = v0 @ v0, v0 @ v1, v1 @ v1, v2 @ v0, v2 @ v1
        den = d00 * d11 - d01 * d01
        w1 = (d11 * d20 - d01 * d21) / den
        w2 = (d00 * d21 - d01 * d20) / den
        bary = np.clip([1 - w1 - w2, w1, w2], 0, 1)
        for corner, w in zip(corners, bary):
            lm_weight[corner] += w
            lm_sum[corner] += w * (p_t - p_mh)
        moves.append(float(np.linalg.norm(p_t - p_mh)))
        lm_points.append((name, corners, bary / max(bary.sum(), 1e-9), p_t))
    lm_report[name] = {"points": len(a_pts), "move_cm_median": round(float(np.median(moves)), 2),
                       "move_cm_max": round(float(max(moves)), 2)}
report["landmarks"] = lm_report
has_lm = lm_weight > 0
lm_move = np.zeros((n_nodes, 3))
lm_move[has_lm] = lm_sum[has_lm] / lm_weight[has_lm, None]
lm_w = np.minimum(lm_weight, 1.0)
LM_WEIGHT = 50.0  # 400 brought the lids no closer (their points differ by what the ray meets: lid or eyeball) and folded 23

# --- the neck: kept where the body meets it, blended in above
z = s0[:, 2]
neck_keep = np.clip((139.0 - z) / 2.0, 0.0, 1.0)  # 1 below 137 cm, 0 above 139 cm
neck_w = np.where(neck_keep > 0, 10.0 * neck_keep, 0.0)

# --- the eyes: the MetaHuman's eyeballs, the freelancer's, and the skin that lines the eyeball
prepare = json.load(open(PREPARE, encoding="utf-8"))
eye_to = {("l" if e["centre_cm"][0] > 0 else "r"): (np.array(e["centre_cm"]), e["radius_cm"]) for e in prepare["eyes"]}
eye_from = {}
for side, obj in (("l", eye_l), ("r", eye_r)):
    ev = coords(obj)
    eye_from[side] = ((ev.min(0) + ev.max(0)) / 2, float(((ev.max(0) - ev.min(0)) / 2).mean()))
lining = np.zeros(n_nodes, dtype=bool)
lining_centre = np.zeros((n_nodes, 3))
lining_radius = np.zeros(n_nodes)
for side in ("l", "r"):
    (c_from, r_from), (c_to, r_to) = eye_from[side], eye_to[side]
    rad = np.linalg.norm(s0 - c_from, axis=1)
    sel = rad < r_from + 0.3
    lining |= sel
    lining_centre[sel] = c_to
    lining_radius[sel] = rad[sel]
    lining_shift = c_to - c_from
    lm_move[sel & ~has_lm] = lining_shift  # a first guess: with the eyeball
report["eye_lining_nodes"] = int(lining.sum())

# --- the skin's inner surfaces (the mouth behind the lips, the nostrils' insides, the lids' backs, the ear canal): seen
# from them, nearly the whole sky is the MetaHuman's own skin or eyes within 3 cm. They have nothing to match on the
# target, which is closed there; drawn to its outer skin they fold. They follow the fit by smoothness alone.
own_tree = mh_seen_tree


def node_normals(points):
    fn = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    vn = np.zeros_like(points)
    for k in range(3):
        np.add.at(vn, tri[:, k], fn)
    return vn / (np.linalg.norm(vn, axis=1)[:, None] + 1e-12)


def face_normals(points):
    n = np.cross(points[tri[:, 1]] - points[tri[:, 0]], points[tri[:, 2]] - points[tri[:, 0]])
    return n / (np.linalg.norm(n, axis=1)[:, None] + 1e-12)


n0 = node_normals(s0)
f0 = face_normals(s0)
golden = math.pi * (3 - math.sqrt(5))
sky = np.array([[math.cos(golden * k) * math.sqrt(1 - (1 - (k + 0.5) / 24) ** 2),
                 math.sin(golden * k) * math.sqrt(1 - (1 - (k + 0.5) / 24) ** 2), 1 - (k + 0.5) / 24] for k in range(24)])
inner = np.zeros(n_nodes, dtype=bool)
for i in range(n_nodes):
    n = n0[i]
    t1 = np.cross(n, [0.0, 0.0, 1.0] if abs(n[2]) < 0.9 else [1.0, 0.0, 0.0])
    t1 /= np.linalg.norm(t1)
    t2 = np.cross(n, t1)
    origin = Vector(s0[i] + n * 0.02)
    hits = 0
    for sx, sy, sz in sky:
        if own_tree.ray_cast(origin, Vector(sx * t1 + sy * t2 + sz * n), 3.0)[0] is not None:
            hits += 1
    inner[i] = hits >= 21
inner &= ~lining
report["inner_nodes"] = int(inner.sum())

# --- stage 1: landmarks and the eyeballs' move only, a smooth warp over about 3 cm
weight = LM_WEIGHT * lm_w + neck_w + 1.0 * lining
wanted = np.where((has_lm | lining)[:, None], lm_move, 0.0)
disp, iters = solve(weight, wanted, 81.0, np.zeros((n_nodes, 3)))
report["stage1_cg_iterations"] = iters

# --- stage 2: closest points, the smoothing length coming down from 2 cm to 2.5 mm
rounds = [(16.0, 3.0), (4.0, 2.0), (1.0, 1.5), (0.25, 1.0), (0.06, 0.8), (0.016, 0.6), (0.004, 0.5)]
report["rounds"] = []
blocked = inner | lining
for lam, tol in rounds:
    cur = s0 + disp
    normals = node_normals(cur)
    near = np.zeros((n_nodes, 3))
    ok = np.zeros(n_nodes, dtype=bool)
    for i in range(n_nodes):
        if blocked[i]:
            continue
        loc, nt, face_index, dist = target_tree.find_nearest(Vector(cur[i]), tol)
        if loc is not None and not tri_on_rim[face_index] and np.dot(normals[i], nt) > 0.75:
            near[i] = loc
            ok[i] = True
    # the lining: its point on the freelancer's eyeball, at the depth it had
    radial = cur - lining_centre
    radial /= np.linalg.norm(radial, axis=1)[:, None] + 1e-12
    on_ball = lining_centre + radial * lining_radius[:, None]
    icp_w = ok * (1.0 - neck_keep)
    lining_w = lining * 1.0 * (~has_lm)
    weight = icp_w + LM_WEIGHT * lm_w + neck_w + lining_w
    wanted = (np.where(ok[:, None], near - s0, 0.0) * icp_w[:, None] + LM_WEIGHT * lm_w[:, None] * lm_move
              + lining_w[:, None] * (on_ball - s0))
    wanted = np.where(weight[:, None] > 0, wanted / np.maximum(weight, 1e-12)[:, None], 0.0)
    disp, iters = solve(weight, wanted, lam, disp)
    res = np.linalg.norm((s0 + disp)[ok] - near[ok], axis=1)
    turn = (f0 * face_normals(s0 + disp)).sum(1)
    report["rounds"].append({"lam": lam, "tolerance_cm": tol, "matched": int(ok.sum()), "cg": iters,
                             "residual_cm_median": round(float(np.median(res)), 3),
                             "residual_cm_p90": round(float(np.percentile(res, 90)), 3),
                             "folded": int((turn < 0).sum()), "turned_60": int((turn < 0.5).sum())})
    print("round", report["rounds"][-1], flush=True)

final = s0 + disp
miss = {}
for name, corners, bary, p_t in lm_points:
    miss.setdefault(name, []).append(float(np.linalg.norm(bary @ final[corners] - p_t)))
report["landmark_miss_cm"] = {k: round(float(np.median(v)), 3) for k, v in miss.items()}
report["blocked_nodes"] = int(blocked.sum())
turn = (face_normals(s0) * face_normals(final)).sum(1)
report["folded_triangles"] = int((turn < 0).sum())
np.savez_compressed(f"{OUT}/wrap_debug.npz", s0=s0, disp=disp, tri=tri, lining=lining, has_lm=has_lm, ok=ok, lm_move=lm_move,
                    turn=turn, inner=inner, blocked=blocked)
report["triangles_turned_over_60deg"] = int((turn < 0.5).sum())
dist = np.array([target_tree.find_nearest(Vector(p))[3] for p in final])
face = (final[:, 1] < -3) & (final[:, 2] > 145)
report["to_target_face_cm"] = {"median": round(float(np.median(dist[face])), 3),
                               "p90": round(float(np.percentile(dist[face], 90)), 3), "max": round(float(dist[face].max()), 3)}
report["neck_bottom_move_cm_max"] = round(float(np.linalg.norm(disp[z < 141], axis=1).max()), 4)
set_coords(skin, final[node_of])

# --- the eyes, moved whole onto the freelancer's eyeballs
eyes = {side: eye_to[side][0] for side in eye_to}
report["eyes"] = {}
for side, obj in (("l", eye_l), ("r", eye_r)):
    ev = coords(obj)
    centre = eye_from[side][0]
    shift = eyes[side] - centre
    set_coords(obj, ev + shift)
    report["eyes"][side] = {"from_cm": centre.round(2).tolist(), "to_cm": eyes[side].round(2).tolist(),
                            "shift_cm": shift.round(2).tolist(), "radius_from_cm": round(eye_from[side][1], 3),
                            "radius_to_cm": eye_to[side][1]}

export = dict(use_selection=True, apply_scale_options="FBX_SCALE_UNITS", object_types={"MESH"}, mesh_smooth_type="FACE",
              use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, path_mode="STRIP")
for name, obj in (("wrap_head", skin), ("wrap_eye_l", eye_l), ("wrap_eye_r", eye_r)):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    obj.name = name
    bpy.ops.export_scene.fbx(filepath=f"{OUT}/{name}.fbx", **export)
with open(f"{OUT}/wrap.json", "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HEAD WRAP OK", report["to_target_face_cm"])
