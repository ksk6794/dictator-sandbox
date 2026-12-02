"""Head replacement: the picture the MetaHuman face tracker is shown, rendered in Blender (background).
  blender -b --python Tools/python/head_track_render.py -- <head.fbx> <Textures dir | -> <out dir> [size] [camera.json]
With "-" for the textures the head is drawn in one skin colour (a MetaHuman exported without its maps; only the LOD0
meshes are drawn); with a camera file (tracking_camera.json of another render) that camera is used instead of framing
this head, so two heads are seen from the same place.

The camera is framed as the editor's mesh import tool frames a head (UMeshTargetContourMechanic::TrackFaceWithAutoFraming):
the head's bounds above the neck, the camera 1.8 times their half-diagonal in front (+Y in Unreal) and 0.2 of it above,
looking at their centre, the horizontal field of view atan(size / (distance * 2)) * 2, clamped to 35..110 degrees.
Writes tracking.png (to look at), tracking.bgra (the pixels, 8-bit BGRA rows from the top, for Unreal) and
tracking_camera.json (the camera in Unreal's units and axes: location in cm, pitch/yaw/roll in degrees, fov, size)."""

import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
FBX, TEX, OUT = argv[0], argv[1], argv[2]
SIZE = int(argv[3]) if len(argv) > 3 else 1024
CAMERA = argv[4] if len(argv) > 4 else ""
bpy.ops.wm.read_factory_settings(use_empty=True)
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=FBX)
meshes = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
for o in list(meshes):
    if "_LOD" in o.name and not o.name.endswith("_LOD0"):
        bpy.data.objects.remove(o)
        meshes.remove(o)


def material(name, image_file):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes.get("Principled BSDF")
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(os.path.join(TEX, image_file))
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.55
    nodes.active = tex
    return mat


def plain(name, colour):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = colour
    return mat


if TEX == "-":
    # A MetaHuman head: one mesh of several parts by material (skin, teeth, eyes, eyelashes, hidden helpers).
    head = max(meshes, key=lambda o: len(o.data.vertices))
    colours = {"Head": (0.72, 0.53, 0.45, 1), "Eyes": (0.85, 0.85, 0.85, 1), "Teeth": (0.9, 0.88, 0.8, 1)}
    for slot in head.material_slots:
        key = next((k for k in colours if k in slot.material.name), None)
        slot.material = plain(slot.material.name + "_plain", colours[key] if key else (0.05, 0.04, 0.04, 1))
        if "Hide" in slot.material.name:
            slot.material.diffuse_color = (0, 0, 0, 0)
    # the hidden helper parts (saliva, eye shell, edge, cartilage) are left out of the picture
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(head.data)
    hidden = {i for i, s in enumerate(head.material_slots) if "Hide" in s.material.name}
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index in hidden], context="FACES")
    bm.to_mesh(head.data)
    bm.free()
else:
    head_mat = material("head", "T_Head_BaseColor.png")
    eye_mat = material("eye", "T_Eye_BaseColor.png")
    head = None
    for o in meshes:
        o.data.materials.clear()
        o.data.materials.append(eye_mat if "eye" in o.name.lower() else head_mat)
        if "eye" not in o.name.lower():
            head = o
co = np.array([head.matrix_world @ v.co for v in head.data.vertices]) * 100.0  # Blender metres to cm
# Unreal's axes: x the same, y flipped (the face toward +Y in Unreal, -Y here), z up.
ue = co * np.array([1.0, -1.0, 1.0])
top = ue[:, 2].max()
low = top - 26.0
box_min = np.array([ue[:, 0].min(), ue[:, 1].min(), low])
box_max = np.array([ue[:, 0].max(), ue[:, 1].max(), top])
centre = (box_min + box_max) / 2
size = float(np.linalg.norm((box_max - box_min) / 2))
distance = size * 1.8
location = centre + np.array([0.0, distance, size * 0.2])
fov = max(35.0, min(110.0, math.degrees(2.0 * math.atan(size / (distance * 2.0)))))
if CAMERA:
    with open(CAMERA, encoding="utf-8") as handle:
        given = json.load(handle)
    location, centre, fov, size = np.array(given["location"]), np.array(given["head_centre"]), given["fov"], given["head_size"]
look = centre - location
yaw = math.degrees(math.atan2(look[1], look[0]))
pitch = math.degrees(math.atan2(look[2], math.hypot(look[0], look[1])))

scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light = "STUDIO"
scene.display.shading.color_type = "TEXTURE" if TEX != "-" else "MATERIAL"
scene.display.shading.show_specular_highlight = False
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.render.film_transparent = False
scene.world = bpy.data.worlds.new("w")
scene.display.shading.background_type = "VIEWPORT"
scene.render.image_settings.file_format = "PNG"
cam = bpy.data.cameras.new("cam")
cam.sensor_fit = "HORIZONTAL"
cam.angle = math.radians(fov)
cam.clip_start = 0.01
obj = bpy.data.objects.new("cam", cam)
scene.collection.objects.link(obj)
scene.camera = obj
loc_b = Vector((location[0], -location[1], location[2])) / 100.0
centre_b = Vector((centre[0], -centre[1], centre[2])) / 100.0
obj.location = loc_b
obj.rotation_euler = (centre_b - loc_b).to_track_quat("-Z", "Y").to_euler()
png = os.path.join(OUT, "tracking.png")
scene.render.filepath = png
bpy.ops.render.render(write_still=True)
image = bpy.data.images.load(png)
px = np.array(image.pixels[:]).reshape(SIZE, SIZE, 4)[::-1]  # Blender's rows start at the bottom
rgba = np.clip(np.round(px * 255.0), 0, 255).astype(np.uint8)
bgra = rgba[:, :, [2, 1, 0, 3]].copy()
bgra[:, :, 3] = 255
bgra.tofile(os.path.join(OUT, "tracking.bgra"))
with open(os.path.join(OUT, "tracking_camera.json"), "w", encoding="utf-8") as handle:
    json.dump({"location": location.round(4).tolist(), "pitch": pitch, "yaw": yaw, "roll": 0.0, "fov": fov, "size": SIZE,
               "head_centre": centre.round(3).tolist(), "head_size": size}, handle, indent=1)
print("HEAD TRACK RENDER OK", location, pitch, yaw, fov)
