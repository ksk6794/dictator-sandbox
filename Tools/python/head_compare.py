"""Head replacement: two exports of a MetaHuman (same topology) held against each other, and a conformed head against
its target (Blender, background).
  blender -b --python Tools/python/head_compare.py -- <out.json> <before_body.fbx> <after_body.fbx> <before_head.fbx>
          <after_head.fbx> [<target.fbx>]
Reports, in cm: how far the bones moved (every bone, the largest ones named), how far the body's and the head's vertices
moved (by region of height), and for the conformed head the distance from its skin to the target's surface (median,
90th percentile, largest) over the face and over the whole head, plus where the ears' lowest and highest points are."""

import json
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = argv[0]
files = argv[1:]
report = {}


def load(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arm = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    bones = {}
    if arm:
        for b in arm.data.bones:
            bones[b.name] = np.array(arm.matrix_world @ b.head_local) * 100.0
    dg = bpy.context.evaluated_depsgraph_get()
    parts = {}
    for o in meshes:
        ev = o.evaluated_get(dg)
        m = ev.to_mesh()
        parts[o.name] = np.array([o.matrix_world @ v.co for v in m.vertices]) * 100.0
        m.calc_loop_triangles()
        parts[o.name + "#tris"] = np.array([tuple(t.vertices) for t in m.loop_triangles])
        ev.to_mesh_clear()
    return bones, parts


def lod0(parts):
    keys = [k for k in parts if not k.endswith("#tris")]
    k = max(keys, key=lambda k: len(parts[k]))
    return parts[k], parts[k + "#tris"], k


def stats(d):
    return {"median": round(float(np.median(d)), 3), "p90": round(float(np.percentile(d, 90)), 3),
            "max": round(float(d.max()), 3)}


bones_a, parts_a = load(files[0])
bones_b, parts_b = load(files[1])
common = sorted(set(bones_a) & set(bones_b))
moves = {n: float(np.linalg.norm(bones_a[n] - bones_b[n])) for n in common}
top = sorted(moves.items(), key=lambda kv: -kv[1])
report["bones"] = {"count": len(common), "moved_over_0.1cm": sum(1 for v in moves.values() if v > 0.1),
                   "largest": [(n, round(v, 3)) for n, v in top[:25]],
                   "body_core": {n: round(moves[n], 3) for n in common if n in (
                       "pelvis", "spine_01", "spine_03", "spine_05", "neck_01", "neck_02", "head", "clavicle_l", "upperarm_l",
                       "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l", "ball_l")}}
va, _, ka = lod0(parts_a)
vb, _, kb = lod0(parts_b)
report["body_mesh"] = {"a": ka, "b": kb, "vertices": [len(va), len(vb)]}
if len(va) == len(vb):
    d = np.linalg.norm(va - vb, axis=1)
    z = va[:, 2]
    report["body_mesh"]["moved"] = {band: stats(d[(z >= lo) & (z < hi)]) for band, (lo, hi) in {
        "below_120": (0, 120), "120_140": (120, 140), "140_150": (140, 150), "above_150": (150, 300)}.items()
        if ((z >= lo) & (z < hi)).any()}
if len(files) >= 4:
    _, ha = load(files[2])
    _, hb = load(files[3])
    ha0, _, _ = lod0(ha)
    hb0, tb, _ = lod0(hb)
    report["head_mesh"] = {"vertices": [len(ha0), len(hb0)]}
    if len(ha0) == len(hb0):
        d = np.linalg.norm(ha0 - hb0, axis=1)
        report["head_mesh"]["moved"] = stats(d)
        neck = ha0[:, 2] < 145
        report["head_mesh"]["moved_neck_below_145"] = stats(d[neck]) if neck.any() else None
    for name, h in (("before", ha0), ("after", hb0)):
        ears = {}
        for side, sgn in (("left", 1), ("right", -1)):
            band = h[(h[:, 2] > 150) & (h[:, 2] < 162) & (h[:, 1] > -3)]
            # the ear: beyond 8.4 cm out to the side (the skull's half width at the ears is about 8)
            e = band[band[:, 0] * sgn > 8.4]
            ears[side] = {"z_min": round(float(e[:, 2].min()), 2), "z_max": round(float(e[:, 2].max()), 2),
                          "x_out": round(float((e[:, 0] * sgn).max()), 2)} if len(e) else None
        report[f"ears_{name}"] = ears
    if len(files) >= 5:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.fbx(filepath=files[4])
        t = next(o for o in bpy.data.objects if o.type == "MESH")
        tv = [t.matrix_world @ v.co * 100.0 for v in t.data.vertices]
        t.data.calc_loop_triangles()
        tree = BVHTree.FromPolygons(tv, [tuple(x.vertices) for x in t.data.loop_triangles])
        dist = np.array([tree.find_nearest(Vector(p))[3] for p in hb0])
        y, z = hb0[:, 1], hb0[:, 2]
        face = (y < -3) & (z > 145) & (z < 170)  # in front of the ears (the face looks toward -Y in Blender)
        skin = z > 145
        report["to_target"] = {"face": stats(dist[face]), "head_above_145": stats(dist[skin]), "n_face": int(face.sum())}
        tv = np.array(tv)
        ears = {}
        for side, sgn in (("left", 1), ("right", -1)):
            band = tv[(tv[:, 2] > 150) & (tv[:, 2] < 162) & (tv[:, 1] > -3)]
            e = band[band[:, 0] * sgn > 8.4]
            ears[side] = {"z_min": round(float(e[:, 2].min()), 2), "z_max": round(float(e[:, 2].max()), 2),
                          "x_out": round(float((e[:, 0] * sgn).max()), 2)} if len(e) else None
        report["ears_target"] = ears
with open(OUT, "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HEAD COMPARE OK")
