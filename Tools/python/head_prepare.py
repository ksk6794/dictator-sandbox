"""Head replacement, step 1 (Blender, background): the freelancer's head made ready for the MetaHuman conform.
  blender -b --python Tools/python/head_prepare.py -- <Head_Neck.fbx> <Eyes.fbx> <out dir> [ear_drop_cm]

Writes into <out dir>:
  head_render.fbx   the whole head, ears moved down, with the eyes: what the face tracker is shown (UV0 kept)
  head_target.fbx   the same head with the skin caps over the eyeballs cut away: what the conform fits to
  head_source.blend the moved head with its UVs and materials: the source the textures are baked from afterwards
  prepare.json      what was measured and changed
The ears of the delivery sit about 1.5 cm (lobe) and 1.0 cm (top) above the reference MetaHuman's; they are moved down by
ear_drop_cm (1.25 by default) with a smooth falloff, so the skin between ear and skull follows without a step.
Coordinates stay those of the reference: FBX in centimetres, Z up, the face toward -Y in Blender (+Y in Unreal)."""

import json
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
HEAD, EYES, OUT = argv[0], argv[1], argv[2]
EAR_DROP = float(argv[3]) / 100.0 if len(argv) > 3 else 0.0125
report = {"head": HEAD, "eyes": EYES, "ear_drop_cm": EAR_DROP * 100}

bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


head = import_fbx(HEAD)
assert len(head) == 1, f"expected one head mesh, got {[o.name for o in head]}"
head = head[0]
eyes = import_fbx(EYES)
assert head.matrix_world.to_scale()[0] == 1.0
co = np.empty(len(head.data.vertices) * 3)
head.data.vertices.foreach_get("co", co)
co = co.reshape(-1, 3)
report["vertices"] = len(co)

# The ears. The rim is what stands out to the side beyond the skull; an ellipse round it in the side view (y, z) is moved
# down rigidly, and the skin in a band round that ellipse slides down after it (below).
ears = {}
rigid = np.zeros(len(co))
slide = np.zeros(len(co))
for side, sgn in (("left", 1.0), ("right", -1.0)):
    rim = (co[:, 0] * sgn > 0.086) & (co[:, 2] > 1.50) & (co[:, 2] < 1.62) & (co[:, 1] > -0.03)
    pts = co[rim]
    lo, hi = pts.min(0), pts.max(0)
    # The lobe stands out less than the rim: the lowest point still out beyond the neck's width under the rim.
    lobe = (co[:, 0] * sgn > 0.075) & (co[:, 2] > 1.515) & (co[:, 2] < lo[2]) & (co[:, 1] > lo[1]) & (co[:, 1] < hi[1])
    lo[2] = min(lo[2], co[lobe, 2].min()) if lobe.any() else lo[2]
    centre_yz = (lo[1:] + hi[1:]) / 2
    radii_yz = (hi[1:] - lo[1:]) / 2 * 1.15
    ears[side] = {"rim_vertices": int(rim.sum()), "y_cm": [round(lo[1] * 100, 2), round(hi[1] * 100, 2)],
                  "z_cm": [round(lo[2] * 100, 2), round(hi[2] * 100, 2)]}
    lateral = co[:, 0] * sgn > 0.05
    d = np.linalg.norm((co[:, 1:] - centre_yz) / radii_yz, axis=1)
    rigid = np.maximum(rigid, np.where(lateral & (d <= 1.0), 1.0, 0.0))
    t = np.clip((2.2 - d) / 1.2, 0.0, 1.0)
    slide = np.maximum(slide, np.where(lateral & (d > 1.0), t * t * (3 - 2 * t), 0.0))
    # Under the ear and the skin next to it, "along the skin" is taken from a quadric fitted to the ring of skin round
    # the ear (x as a quadratic of y and z): smooth through the ear itself, so the whole ear and its root move as one.
    ring = lateral & (d > 1.0) & (d < 1.6)
    y, z = co[ring, 1], co[ring, 2]
    basis = np.stack([np.ones_like(y), y, z, y * y, y * z, z * z], axis=1)
    coef = np.linalg.lstsq(basis, co[ring, 0] * sgn, rcond=None)[0]
    y, z = co[:, 1], co[:, 2]
    fy = coef[1] + 2 * coef[3] * y + coef[4] * z
    fz = coef[2] + coef[4] * y + 2 * coef[5] * z
    n = np.stack([np.full_like(y, sgn), -fy * 1.0, -fz * 1.0], axis=1)
    ears[side]["_quad_normal"] = n / np.linalg.norm(n, axis=1)[:, None]
    ears[side]["_quad_weight"] = (np.clip((1.4 - d) / 0.4, 0.0, 1.0) * lateral)[:, None]

# The ear and the skin round it slide down "along the skin": the downward vector less its part along the normal of a
# smooth stand-in surface (the head smoothed; under and next to the ears the quadric above), so the skull keeps its
# shape (to about drop^2 / 2R, a millimetre) and the ear moves down whole with the skin it sits on.
head.data.calc_loop_triangles()
polys = np.empty(len(head.data.loop_triangles) * 3, dtype=np.int32)
head.data.loop_triangles.foreach_get("vertices", polys)
polys = polys.reshape(-1, 3)
edges = np.concatenate([polys[:, [0, 1]], polys[:, [1, 2]], polys[:, [2, 0]]])
count = np.bincount(edges.ravel(), minlength=len(co)).astype(float)
smooth = co.copy()
for _ in range(300):
    acc = np.zeros_like(smooth)
    np.add.at(acc, edges[:, 0], smooth[edges[:, 1]])
    np.add.at(acc, edges[:, 1], smooth[edges[:, 0]])
    smooth = 0.5 * smooth + 0.5 * acc / count[:, None]
fn = np.cross(smooth[polys[:, 1]] - smooth[polys[:, 0]], smooth[polys[:, 2]] - smooth[polys[:, 0]])
vn = np.zeros_like(co)
for k in range(3):
    np.add.at(vn, polys[:, k], fn)
vn /= np.linalg.norm(vn, axis=1)[:, None] + 1e-12
for side in ("left", "right"):
    w = ears[side].pop("_quad_weight")
    vn = (1 - w) * vn + w * ears[side].pop("_quad_normal")
vn /= np.linalg.norm(vn, axis=1)[:, None] + 1e-12
down = np.array([0.0, 0.0, -1.0])
along = down - (vn @ down)[:, None] * vn
along /= np.maximum(-along[:, 2:3], 0.3)  # a drop of exactly EAR_DROP in height, along the skin
weight = np.maximum(rigid, slide)
move = EAR_DROP * weight[:, None] * along
co = co + move
report["ears_before"] = ears
report["ear_vertices_rigid"] = int((rigid > 0).sum())
report["ear_vertices_moved"] = int((np.linalg.norm(move, axis=1) > 1e-7).sum())
head.data.vertices.foreach_set("co", co.ravel())
head.data.update()

# The skin caps over the eyeballs: every vertex inside an eyeball's sphere.
eye_info = []
inside = np.zeros(len(co), dtype=bool)
for eye in eyes:
    e = np.array([eye.matrix_world @ v.co for v in eye.data.vertices])
    centre = (e.min(0) + e.max(0)) / 2
    radius = float(((e.max(0) - e.min(0)) / 2).mean())
    hit = np.linalg.norm(co - centre, axis=1) < radius
    inside |= hit
    eye_info.append({"name": eye.name, "centre_cm": (centre * 100).round(2).tolist(), "radius_cm": round(radius * 100, 3),
                     "cap_vertices": int(hit.sum())})
report["eyes"] = eye_info

bpy.ops.wm.save_as_mainfile(filepath=f"{OUT}/head_source.blend")

export = dict(use_selection=True, apply_scale_options="FBX_SCALE_UNITS", object_types={"MESH"}, mesh_smooth_type="FACE",
              use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, path_mode="STRIP")


def select(objs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]


select([head] + eyes)
bpy.ops.export_scene.fbx(filepath=f"{OUT}/head_render.fbx", **export)

# The target: the caps cut away (eyes not exported).
import bmesh
bm = bmesh.new()
bm.from_mesh(head.data)
bm.verts.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(inside)[0]], context="VERTS")
loose = [v for v in bm.verts if not v.link_faces]
bmesh.ops.delete(bm, geom=loose, context="VERTS")
bm.to_mesh(head.data)
bm.free()
head.data.update()
report["target_vertices"] = len(head.data.vertices)
report["target_faces"] = len(head.data.polygons)
select([head])
bpy.ops.export_scene.fbx(filepath=f"{OUT}/head_target.fbx", **export)
with open(f"{OUT}/prepare.json", "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HEAD PREPARE OK")
