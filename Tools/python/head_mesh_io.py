"""Head likeness to photos: a wrapped face out of Blender as arrays, and back with its points moved (Blender, background).
  blender -b --python Tools/python/head_mesh_io.py -- dump <wrap dir> <out.npz>
  blender -b --python Tools/python/head_mesh_io.py -- apply <wrap dir> <moved.npz> <out wrap dir>

dump   the skin of wrap_head.fbx welded by position into nodes (the FBX splits it at UV seams), in cm in Blender's axes
       (x to the head's left, -y forward, z up): "nodes", "triangles" (of nodes), "node_of" (a vertex's node), and the
       points of each eye (wrap_eye_l.fbx, wrap_eye_r.fbx): "eye_l", "eye_r"
apply  every node moved to moved.npz's "nodes", each eye moved by its "eye_l_shift" / "eye_r_shift" (cm), written as
       wrap_head.fbx, wrap_eye_l.fbx and wrap_eye_r.fbx in the out dir, the FBX settings as head_wrap.py writes them."""

import os
import sys

import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
MODE, WRAP = argv[0], os.path.abspath(argv[1])
bpy.ops.wm.read_factory_settings(use_empty=True)


def import_fbx(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    return [o for o in bpy.data.objects if o not in before and o.type == "MESH"]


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


head = import_fbx(os.path.join(WRAP, "wrap_head.fbx"))[0]
eye_l = import_fbx(os.path.join(WRAP, "wrap_eye_l.fbx"))[0]
eye_r = import_fbx(os.path.join(WRAP, "wrap_eye_r.fbx"))[0]
sv = coords(head)
key = np.round(sv * 1e4).astype(np.int64)
_, first, node_of = np.unique(key, axis=0, return_index=True, return_inverse=True)
node_of = node_of.ravel()

if MODE == "dump":
    tri = node_of[triangles(head)]
    tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]
    np.savez(argv[2], nodes=sv[first], triangles=tri, node_of=node_of, eye_l=coords(eye_l), eye_r=coords(eye_r))
    print("HEAD MESH DUMP OK:", len(first), "nodes,", len(tri), "triangles")
elif MODE == "apply":
    moved = np.load(argv[2])
    out = os.path.abspath(argv[3])
    os.makedirs(out, exist_ok=True)
    nodes = moved["nodes"]
    if len(nodes) != len(first):
        raise RuntimeError(f"{len(nodes)} nodes given for {len(first)}")
    set_coords(head, nodes[node_of])
    set_coords(eye_l, coords(eye_l) + moved["eye_l_shift"])
    set_coords(eye_r, coords(eye_r) + moved["eye_r_shift"])
    for obj, name in ((head, "wrap_head"), (eye_l, "wrap_eye_l"), (eye_r, "wrap_eye_r")):
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        obj.name = name
        bpy.ops.export_scene.fbx(filepath=os.path.join(out, name + ".fbx"), use_selection=True,
                                 apply_scale_options="FBX_SCALE_UNITS", object_types={"MESH"}, mesh_smooth_type="FACE",
                                 use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False, path_mode="STRIP")
    print("HEAD MESH APPLY OK:", out)
else:
    raise RuntimeError("mode: dump or apply")
