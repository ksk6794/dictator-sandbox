"""Head likeness to photos: pictures of a wrapped face (Blender, background) from the front and from both sides, with an
orthographic camera, so that a point of a picture is a ray straight along an axis of the head.
  blender -b --python Tools/python/head_photo_render.py -- <wrap dir> <face colour png> <out dir> [size]

wrap dir      wrap_head.fbx, wrap_eye_l.fbx, wrap_eye_r.fbx (Tools/python/head_wrap.py, head_lids.py or head_photo_fit.py)
face colour   the face's base colour on its UVs (head_detail.py's T_Face_BC.png), so that a face finder sees a face
Writes front.png, side_r.png (the head's right side: the camera on -X), side_l.png and views.json: for each picture the
head's coordinates (cm, Blender's axes: x to the head's left, -y forward, z up) of its centre and the width it shows."""

import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
WRAP, COLOUR, OUT = [os.path.abspath(a) for a in argv[:3]]
SIZE = int(argv[3]) if len(argv) > 3 else 1024
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


head = import_fbx(os.path.join(WRAP, "wrap_head.fbx"))[0]
eyes = import_fbx(os.path.join(WRAP, "wrap_eye_l.fbx")) + import_fbx(os.path.join(WRAP, "wrap_eye_r.fbx"))


def textured(name, path):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes.get("Principled BSDF")
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(path)
    mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    nodes.active = tex
    return mat


skin = textured("skin", COLOUR)
head.data.materials.clear()
head.data.materials.append(skin)
eye_mat = bpy.data.materials.new("eye")
eye_mat.diffuse_color = (0.75, 0.75, 0.75, 1)
for e in eyes:
    e.data.materials.clear()
    e.data.materials.append(eye_mat)
# the iris and the pupil as a dark disc where each eyeball's front is, so that a face finder sees where the eye looks
co = np.array([head.matrix_world @ v.co for v in head.data.vertices]) * 100.0
top = co[:, 2].max()
above = co[co[:, 2] > top - 30.0]
lo, hi = above.min(0), above.max(0)
centre = (lo + hi) / 2
width = float(max(hi[0] - lo[0], hi[2] - lo[2], hi[1] - lo[1])) * 1.1

scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.light = "STUDIO"
scene.display.shading.color_type = "TEXTURE"
scene.display.shading.show_specular_highlight = False
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.render.image_settings.file_format = "PNG"
scene.world = bpy.data.worlds.new("w")
scene.world.color = (0.55, 0.6, 0.7)
scene.display.shading.background_type = "WORLD"

cam = bpy.data.cameras.new("cam")
cam.type = "ORTHO"
cam.ortho_scale = width / 100.0
cam.clip_start = 0.01
cam.clip_end = 10.0
obj = bpy.data.objects.new("cam", cam)
scene.collection.objects.link(obj)
scene.camera = obj

views = {}
for name, direction in (("front", (0.0, -1.0, 0.0)), ("side_r", (-1.0, 0.0, 0.0)), ("side_l", (1.0, 0.0, 0.0))):
    d = np.array(direction)
    loc = centre + d * 100.0
    obj.location = Vector(loc / 100.0)
    obj.rotation_euler = (Vector(-d)).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    # the picture's axes in the head's coordinates: right and up as seen
    right = np.array(obj.matrix_world.to_3x3() @ Vector((1, 0, 0)))
    up = np.array(obj.matrix_world.to_3x3() @ Vector((0, 1, 0)))
    views[name] = {"centre_cm": centre.tolist(), "width_cm": width, "size": SIZE, "right": right.round(6).tolist(),
                   "up": up.round(6).tolist(), "toward": (-d).tolist()}
with open(os.path.join(OUT, "views.json"), "w", encoding="utf-8") as handle:
    json.dump(views, handle, indent=1)
print("HEAD PHOTO RENDER OK:", OUT)
