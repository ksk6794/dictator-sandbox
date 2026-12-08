"""The player's hands cut from a MetaHuman's body (decision 494): run by Tools\\player-hands.ps1 in the editor.

Each side: the body mesh duplicated as /Game/PlayerHands/SKM_HumanHand_<side>, its LOD 0 copied into a dynamic mesh, every triangle
deleted but those of the hand (the largest bone weight of each of its corners on the hand or a finger of that side) and of the forearm
within SANDBOX_HANDS_FOREARM_CM of the wrist (the largest weight on the side's forearm), the cut at the forearm closed (the cap's
triangles given one point of the skin's texture, the skin's colour at the cut, and the forearm's direction as their normal: filled, they
took the body's whole texture), and the result written back into the duplicate's LOD 0 alone, with the body's skeleton and skin material. Writes SANDBOX_RESULT (JSON).
"""
import json
import math
import os
import traceback

import unreal

SOURCE = os.environ.get("SANDBOX_HANDS_SOURCE", "/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh")
DEST = os.environ.get("SANDBOX_HANDS_DEST", "/Game/PlayerHands")
FOREARM_CM = float(os.environ.get("SANDBOX_HANDS_FOREARM_CM", "6"))
RESULT = os.environ["SANDBOX_RESULT"]
FINGERS = ("thumb", "index", "middle", "ring", "pinky")
out = {"ok": False, "source": SOURCE, "forearm_cm": FOREARM_CM, "sides": {}}


def rest(result):
    """A Geometry Script call returns the mesh first when it takes one by reference; the rest is what was asked."""
    if isinstance(result, tuple) and result and isinstance(result[0], unreal.DynamicMesh):
        result = result[1:]
        return result[0] if len(result) == 1 else result
    return result


def bone_names(dm):
    infos = rest(dm.get_all_bones_info())
    names = [str(i.get_editor_property("name")) for i in infos]
    places = [i.get_editor_property("world_transform").translation for i in infos]
    return names, places


def is_hand(name, side):
    if name == f"hand_{side}":
        return True
    return any(name.startswith(f + "_") for f in FINGERS) and name.endswith(f"_{side}")


def is_forearm(name, side):
    return name.startswith("lowerarm") and name.endswith(f"_{side}")


def one_side(side):
    report = {}
    path = f"{DEST}/SKM_HumanHand_{side}"
    # A hand made before is written over in place (the editor refuses to delete an asset it has loaded); the geometry is always the body's.
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mesh = unreal.load_asset(path)
    else:
        mesh = unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path)
    body = unreal.load_asset(SOURCE)
    if mesh is None or body is None:
        raise RuntimeError(f"the body {SOURCE} could not be loaded or duplicated to {path}")
    dm = unreal.DynamicMesh()
    options = unreal.GeometryScriptCopyMeshFromAssetOptions()
    lod = unreal.GeometryScriptMeshReadLOD()
    lod.lod_index = 0
    report["copy_from"] = str(rest(unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(body, dm, options, lod)))
    names, places = bone_names(dm)
    report["bones"] = len(names)
    wrist = places[names.index(f"hand_{side}")]
    elbow = places[names.index(f"lowerarm_{side}")]
    axis = unreal.Vector(wrist.x - elbow.x, wrist.y - elbow.y, wrist.z - elbow.z)
    length = math.sqrt(axis.x ** 2 + axis.y ** 2 + axis.z ** 2)
    axis = unreal.Vector(axis.x / length, axis.y / length, axis.z / length)
    report["wrist_cm"] = [wrist.x, wrist.y, wrist.z]
    report["forearm_cm_long"] = length
    count = dm.get_num_vertex_i_ds()
    keep = []
    for vid in range(count):
        if not dm.is_valid_vertex_id(vid):
            keep.append(False)
            continue
        position = rest(dm.get_vertex_position(vid))[0]
        weight, found = rest(dm.get_largest_vertex_bone_weight(vid))
        bone = weight.get_editor_property("bone_index")
        name = names[bone] if found and 0 <= bone < len(names) else ""
        if is_hand(name, side):
            keep.append(True)
        elif is_forearm(name, side):
            along = (position.x - wrist.x) * axis.x + (position.y - wrist.y) * axis.y + (position.z - wrist.z) * axis.z
            keep.append(along >= -FOREARM_CM)
        else:
            keep.append(False)
    report["vertices"] = count
    report["kept_vertices"] = sum(keep)
    ids = []
    for tid in range(dm.get_num_triangle_i_ds()):
        indices, valid = rest(dm.get_triangle_indices(tid))
        if not valid:
            continue
        if not (keep[indices.x] and keep[indices.y] and keep[indices.z]):
            ids.append(tid)
    report["triangles"] = dm.get_triangle_count()
    selection = rest(unreal.GeometryScript_MeshSelection.convert_index_array_to_mesh_selection(dm, ids, unreal.GeometryScriptMeshSelectionType.TRIANGLES))
    deleted = rest(dm.delete_selected_triangles_from_mesh(selection))
    report["deleted_triangles"] = deleted
    report["triangles_left"] = dm.get_triangle_count()
    before = {t for t in range(dm.get_num_triangle_i_ds()) if dm.is_valid_triangle_id(t)}
    # The skin's colour at the cut: the texture's point under the kept triangle nearest to the cut's plane.
    skin_uv = None
    nearest = None
    for tid in before:
        indices = rest(dm.get_triangle_indices(tid))[0]
        corner = rest(dm.get_vertex_position(indices.x))[0]
        along = (corner.x - wrist.x) * axis.x + (corner.y - wrist.y) * axis.y + (corner.z - wrist.z) * axis.z
        if nearest is None or along < nearest:
            uv1, uv2, uv3, valid = dm.get_triangle_u_vs(0, tid)
            if valid:
                nearest, skin_uv = along, uv1
    fill = unreal.GeometryScriptFillHolesOptions()
    fill.fill_method = unreal.GeometryScriptFillHolesMethod.MINIMAL_FILL
    filled, failed = rest(unreal.GeometryScript_MeshRepair.fill_all_mesh_holes(dm, fill))
    report["holes_filled"] = filled
    report["holes_failed"] = failed
    cap = [t for t in range(dm.get_num_triangle_i_ds()) if dm.is_valid_triangle_id(t) and t not in before]
    report["cap_triangles"] = len(cap)
    report["cap_uv"] = [skin_uv.x, skin_uv.y] if skin_uv is not None else None
    back = unreal.Vector(-axis.x, -axis.y, -axis.z)
    normal_errors = 0
    for tid in cap:
        if skin_uv is not None:
            uvs = unreal.GeometryScriptUVTriangle()
            uvs.uv0, uvs.uv1, uvs.uv2 = skin_uv, skin_uv, skin_uv
            dm.set_mesh_triangle_u_vs(0, tid, uvs)
        try:
            normals = unreal.GeometryScriptTriangle()
            normals.vector0, normals.vector1, normals.vector2 = back, back, back
            unreal.GeometryScript_Normals.set_mesh_triangle_normals(dm, tid, normals)
        except Exception as error:  # noqa: BLE001 (the cap keeps the fill's normals, and the report says why)
            normal_errors += 1
            report["cap_normal_error"] = str(error)[:200]
    report["cap_normal_errors"] = normal_errors
    write = unreal.GeometryScriptCopyMeshToAssetOptions()
    target = unreal.GeometryScriptMeshWriteLOD()
    target.lod_index = 0
    report["copy_to"] = str(rest(unreal.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(dm, mesh, write, target)))
    # LOD 0 alone (the body's other LODs are the whole body), no physics asset and no post-process blueprint.
    subsystem = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    lods = subsystem.get_lod_count(mesh) if hasattr(subsystem, "get_lod_count") else unreal.EditorSkeletalMeshLibrary.get_lod_count(mesh)
    report["lods_before"] = lods
    if lods > 1:
        removed = subsystem.remove_lo_ds(mesh, list(range(1, lods))) if hasattr(subsystem, "remove_lo_ds") else \
            unreal.EditorSkeletalMeshLibrary.remove_lo_ds(mesh, list(range(1, lods)))
        report["lods_removed"] = bool(removed)
    for prop, value in (("physics_asset", None), ("post_process_anim_blueprint", None)):
        try:
            mesh.set_editor_property(prop, value)
        except Exception as error:  # noqa: BLE001 (a property this engine names otherwise is reported, not fatal)
            report[f"{prop}_error"] = str(error)[:200]
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    report["asset"] = path
    report["materials"] = [m.material_interface.get_path_name() if m.material_interface else None for m in mesh.materials]
    return report


try:
    for s in ("l", "r"):
        out["sides"][s] = one_side(s)
    out["ok"] = all(v.get("triangles_left", 0) > 0 for v in out["sides"].values())
    if not out["ok"]:
        out["error"] = "a side has no triangles left"
except Exception as error:  # noqa: BLE001
    out["error"] = str(error)
    out["trace"] = traceback.format_exc()
with open(RESULT, "w", encoding="utf-8") as handle:
    json.dump(out, handle, indent=1, default=str)
