"""Head replacement: the delivered head and a built MetaHuman face side by side, the same cameras and light (Blender, Cycles,
background), each in clay with its own normal map, so that only the form differs: the features, the wrinkles, the eyes.
  blender -b --python Tools/python/head_likeness.py -- <out dir> <delivery head.obj|fbx> <delivery normal.png> <delivery eyes>
          <built face.fbx> <built normal.png> [<label>]
Both normal maps are taken as DirectX (green down), as Unreal and the delivery have them. In the built face the parts are told
apart by their shape: the skin is the largest, the eyes the two balls of about 2.4 cm round the eyes' places; the rest is
dropped. Writes <out dir>/likeness_<view>.png (the delivery left, the face right) for the views front, quarter, side, eyes,
eyes_quarter, mouth."""

import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
OUT, D_HEAD, D_NORMAL, D_EYES, B_FACE, B_NORMAL = [os.path.abspath(a) for a in argv[:6]]
LABEL = argv[6] if len(argv) > 6 else "face"
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def import_any(path):
    before = set(bpy.data.objects)
    if path.lower().endswith(".obj"):
        bpy.ops.wm.obj_import(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y")
    else:
        bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


def clay(name, normal_path, colour=(0.62, 0.6, 0.58)):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*colour, 1)
    bsdf.inputs["Roughness"].default_value = 0.55
    if normal_path:
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(normal_path)
        tex.image.colorspace_settings.name = "Non-Color"
        sep = nt.nodes.new("ShaderNodeSeparateColor")
        inv = nt.nodes.new("ShaderNodeMath")
        inv.operation = "SUBTRACT"
        inv.inputs[0].default_value = 1.0
        comb = nt.nodes.new("ShaderNodeCombineColor")
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nt.links.new(tex.outputs["Color"], sep.inputs["Color"])
        nt.links.new(sep.outputs["Red"], comb.inputs["Red"])
        nt.links.new(sep.outputs["Green"], inv.inputs[1])
        nt.links.new(inv.outputs[0], comb.inputs["Green"])
        nt.links.new(sep.outputs["Blue"], comb.inputs["Blue"])
        nt.links.new(comb.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    return m


def world_points(o):
    co = np.empty(len(o.data.vertices) * 3)
    o.data.vertices.foreach_get("co", co)
    m = np.array(o.matrix_world)
    return co.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]


eye_mat = clay("eye", None, (0.85, 0.85, 0.85))
# --- the delivery
d_parts = import_any(D_HEAD)
d_mat = clay("delivery", D_NORMAL)
for o in d_parts:
    o.data.materials.clear()
    o.data.materials.append(d_mat)
    for p in o.data.polygons:
        p.use_smooth = True
for o in import_any(D_EYES):
    o.data.materials.clear()
    o.data.materials.append(eye_mat)
d_objects = [o for o in bpy.data.objects if o.type == "MESH"]

# --- the built face: one mesh of parts by material slot
b_parts = [o for o in import_any(B_FACE)]
for o in list(b_parts):
    if "_LOD" in o.name and not o.name.endswith("_LOD0"):
        bpy.data.objects.remove(o)
        b_parts.remove(o)
face = b_parts[0]
pts = world_points(face)
counts = {}
for p in face.data.polygons:
    counts.setdefault(p.material_index, set()).update(p.vertices)
skin_index = max(counts, key=lambda k: len(counts[k]))
eye_indices = []
for k, ids in counts.items():
    P = pts[sorted(ids)]
    ext = P.max(0) - P.min(0)
    if np.all(np.abs(ext - 0.024) < 0.004) and abs(P[:, 2].mean() - 1.58) < 0.03:
        eye_indices.append(k)
if len(eye_indices) != 2:
    raise SystemExit(f"eyes not found by their shape: {eye_indices}")
keep = {skin_index: 0, **{k: 1 for k in eye_indices}}
bm = bmesh.new()
bm.from_mesh(face.data)
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in keep], context="FACES")
for f in bm.faces:
    f.material_index = keep[f.material_index]
    f.smooth = True
bm.to_mesh(face.data)
bm.free()
# the slots replaced only now that the indices are the new ones (clearing them first loses the parts)
b_mat = clay("built", B_NORMAL)
face.data.materials.clear()
face.data.materials.append(b_mat)
face.data.materials.append(eye_mat)
# The built face is drawn 40 cm to the right of the delivery.
SHIFT = 0.40
mw = face.matrix_world.copy()
mw.translation.x += SHIFT
face.matrix_world = mw

# --- light and cameras
scene.render.engine = "CYCLES"
prefs = bpy.context.preferences.addons["cycles"].preferences
prefs.compute_device_type = "OPTIX"
prefs.get_devices()
for d in prefs.devices:
    d.use = True
scene.cycles.device = "GPU"
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.render.resolution_x = 900
scene.render.resolution_y = 900
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.05, 0.06, 1)
for name, loc, energy in (("key", (0.6, -1.2, 2.2), 160), ("fill", (-1.0, -1.0, 1.7), 45), ("rim", (0.0, 1.2, 2.0), 60)):
    ld = bpy.data.lights.new(name, "AREA")
    ld.energy = energy
    ld.size = 0.8
    lo = bpy.data.objects.new(name, ld)
    scene.collection.objects.link(lo)
    lo.location = loc
    lo.rotation_euler = (Vector((0, 0, 1.58)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
views = {"front": ((0, -0.75, 1.585), (0, 0, 1.565), 85),
         "quarter": ((0.53, -0.53, 1.6), (0, 0, 1.565), 85),
         "side": ((0.75, 0, 1.585), (0, 0, 1.565), 85),
         "eyes": ((0, -0.45, 1.585), (0, -0.07, 1.58), 135),
         "eyes_quarter": ((0.28, -0.36, 1.59), (0.02, -0.07, 1.58), 135),
         "mouth": ((0, -0.45, 1.5), (0, -0.07, 1.505), 135)}
light_objects = [o for o in bpy.data.objects if o.type == "LIGHT"]
for view, (loc, look, lens) in views.items():
    images = []
    for side, shift in (("a", 0.0), ("b", SHIFT)):
        for o in d_objects:
            o.hide_render = side == "b"
        face.hide_render = side == "a"
        for lo, base in zip(light_objects, ((0.6, -1.2, 2.2), (-1.0, -1.0, 1.7), (0.0, 1.2, 2.0))):
            lo.location = (base[0] + shift, base[1], base[2])
        cam.location = (loc[0] + shift, loc[1], loc[2])
        cam.rotation_euler = (Vector((look[0] + shift, look[1], look[2])) - cam.location).to_track_quat("-Z", "Y").to_euler()
        cam_data.lens = lens
        path = os.path.join(OUT, f"_{view}_{side}.png")
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
        images.append(bpy.data.images.load(path))
    w, h = images[0].size
    out = bpy.data.images.new(f"pair_{view}", w * 2, h)
    a = np.array(images[0].pixels[:]).reshape(h, w, 4)
    b = np.array(images[1].pixels[:]).reshape(h, w, 4)
    out.pixels = np.concatenate([a, b], axis=1).ravel()
    out.filepath_raw = os.path.join(OUT, f"likeness_{view}.png")
    out.file_format = "PNG"
    out.save()
    for im in images:
        os.remove(bpy.path.abspath(im.filepath))
print("HEAD LIKENESS OK", OUT, LABEL)
