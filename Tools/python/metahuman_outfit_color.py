"""FR-68: the colour of an assembled MetaHuman's clothing (run by a wrapper; no network). Lists every vector parameter of the
clothing's material instances with its value and, with SANDBOX_MH_COLORS, sets them and saves.
  SANDBOX_MH_NAME     the assembled character, e.g. SandboxNPC70U (its clothing under /Game/MetaHumans/<name>/Clothing)
  SANDBOX_MH_COLORS   JSON {"<parameter>": [r, g, b], ...} in linear colour, set on every clothing material instance that has it
  SANDBOX_RESULT      the result JSON"""

import json
import os
import traceback

import unreal

NAME = os.environ.get("SANDBOX_MH_NAME", "")
COLORS = os.environ.get("SANDBOX_MH_COLORS", "")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
out = {"name": NAME, "ok": False, "materials": {}}
try:
    if NAME in ("", "SandboxNPC", "SandboxNPC70"):
        raise RuntimeError("give the dressed copy's name")
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    root = f"/Game/MetaHumans/{NAME}/Clothing"
    registry.scan_paths_synchronous([root], True)
    lib = unreal.MaterialEditingLibrary
    wanted = json.loads(COLORS) if COLORS else {}
    for asset in registry.get_assets_by_path(root, recursive=True):
        if str(asset.asset_class_path.asset_name) != "MaterialInstanceConstant":
            continue
        path = str(asset.package_name)
        mi = unreal.load_asset(path)
        entry = {"parent": str(mi.get_editor_property("parent").get_path_name()), "vectors": {}, "set": []}
        for name in lib.get_vector_parameter_names(mi):
            value = lib.get_material_instance_vector_parameter_value(mi, name)
            entry["vectors"][str(name)] = [round(value.r, 4), round(value.g, 4), round(value.b, 4), round(value.a, 4)]
        for name, rgb in wanted.items():
            if name in entry["vectors"]:
                lib.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
                entry["set"].append(name)
        if entry["set"]:
            lib.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        out["materials"][path] = entry
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
