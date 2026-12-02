"""Head replacement: clay pictures of one or more meshes from fixed cameras (Blender, background), for a quick look.
  blender -b --python Tools/python/head_look.py -- <out.png> <view> <mesh.fbx> [<mesh.fbx> ...]
views: front, side, quarter, ear (the left ear), eyes (both eyes close, a little from the left), neck (the throat from the
front and below), mouth (the lips close from the front)
Several meshes are drawn in different colours over each other (the first opaque grey, the rest coloured wireframe-free)."""

import math
import sys

import bpy
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
OUT, VIEW, FILES = argv[0], argv[1], argv[2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
colours = [(0.75, 0.75, 0.75, 1), (0.9, 0.35, 0.3, 1), (0.3, 0.5, 0.9, 1)]
for i, path in enumerate(FILES):
    before = set(bpy.data.objects)
    if path.endswith(".obj"):
        bpy.ops.wm.obj_import(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y")
    else:
        bpy.ops.import_scene.fbx(filepath=path)
    for o in bpy.data.objects:
        if o not in before:
            if o.type != "MESH":
                continue
            if "_LOD" in o.name and not o.name.endswith("_LOD0"):
                o.hide_render = True
            o.color = colours[min(i, 2)]
            # An exported MetaHuman carries the normals of the face it was made from, not of its conformed shape:
            # drawn with them the skin shows patches. Normals from the shape itself.
            if o.data.has_custom_normals:
                bpy.context.view_layer.objects.active = o
                bpy.ops.mesh.customdata_custom_splitnormals_clear()
            o.data.shade_smooth()
scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.color_type = "OBJECT"
scene.display.shading.light = "STUDIO"
scene.render.resolution_x = scene.render.resolution_y = 1400
cam = bpy.data.cameras.new("cam")
cam.lens = 85
obj = bpy.data.objects.new("cam", cam)
scene.collection.objects.link(obj)
scene.camera = obj
target = Vector((0, 0, 1.575))
dirs = {"front": Vector((0, -1, 0)), "side": Vector((1, 0, 0)), "quarter": Vector((0.7, -0.7, 0)), "ear": Vector((1, 0.15, 0)),
        "eyes": Vector((0.35, -1, 0.1)), "neck": Vector((0.3, -1, -0.45)), "mouth": Vector((0.15, -1, 0))}
d = dirs[VIEW].normalized()
dist = {"ear": 0.55, "eyes": 0.32, "neck": 0.6, "mouth": 0.3}.get(VIEW, 1.1)
target = {"eyes": Vector((0, -0.08, 1.58)), "neck": Vector((0, -0.04, 1.42)), "mouth": Vector((0, -0.09, 1.505))}.get(VIEW, target)
obj.location = target + d * dist
obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
