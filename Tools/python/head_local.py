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
           gives the mesh back: the skin's maps, baked after that lowering, lose the shear it left in them."""

import json
import sys

import numpy as np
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


KINDS = {"ear_lift": ear_lift}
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
report["triangles_turned_over"] = int((cosine < 0).sum())
touched = (far[tri] > 0).any(1)
area = np.linalg.norm(n1[touched], axis=1) / np.maximum(np.linalg.norm(n0[touched], axis=1), 1e-12)
report["touched_triangles_area_ratio"] = {"min": round(float(area.min()), 3), "median": round(float(np.median(area)), 3),
                                          "max": round(float(area.max()), 3)} if touched.any() else None
np.savez(OUT, nodes=nodes, eye_l_shift=np.zeros(3), eye_r_shift=np.zeros(3))
json.dump(report, open(REPORT, "w", encoding="utf-8"), indent=1)
print("HEAD LOCAL OK: %d of %d nodes moved, %.2f cm at most, %d triangles turned over" %
      (report["moved_nodes"], len(nodes), report["moved_max_cm"], report["triangles_turned_over"]))
