"""FR-68: the colour of an assembled MetaHuman's clothing (run by a wrapper; no network). Lists every vector parameter of the
clothing's material instances with its value and, with SANDBOX_MH_COLORS, sets them and saves.
  SANDBOX_MH_NAME     the assembled character, e.g. SandboxNPC70U (its clothing under /Game/MetaHumans/<name>/Clothing)
  SANDBOX_MH_COLORS   JSON {"<parameter>": [r, g, b], ...} in linear colour, set on every clothing material instance that has it
  SANDBOX_MH_GROOM_SCALARS  JSON {"<parameter>": value, ...} set on every material instance of its grooms that has it, or
                      {"<part of the instance's name>": {"<parameter>": value}, ...} by groom (the brows' and the hair's colour:
                      hairMelanin, hairRedness, WhiteAmount, Desat), under /Game/MetaHumans/<name>/Grooms; the build resets them
  SANDBOX_RESULT      the result JSON"""

import json
import os
import traceback

import unreal

NAME = os.environ.get("SANDBOX_MH_NAME", "")
COLORS = os.environ.get("SANDBOX_MH_COLORS", "")
GROOM_SCALARS = os.environ.get("SANDBOX_MH_GROOM_SCALARS", "")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
out = {"name": NAME, "ok": False, "materials": {}}
try:
    if NAME == "":
        raise RuntimeError("give the dressed character's name")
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
        # read only: what else a garment's material lets be set (a bought outfit's pattern is a texture or a switch)
        entry["textures"] = {str(n): str(lib.get_material_instance_texture_parameter_value(mi, n).get_path_name())
                             for n in lib.get_texture_parameter_names(mi)
                             if lib.get_material_instance_texture_parameter_value(mi, n) is not None}
        entry["scalars"] = {str(n): round(lib.get_material_instance_scalar_parameter_value(mi, n), 4)
                            for n in lib.get_scalar_parameter_names(mi)}
        entry["switches"] = {str(n): bool(lib.get_material_instance_static_switch_parameter_value(mi, n))
                             for n in lib.get_static_switch_parameter_names(mi)}
        for name, rgb in wanted.items():
            if name in entry["vectors"]:
                lib.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
                entry["set"].append(name)
        if entry["set"]:
            lib.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        out["materials"][path] = entry
    # a colour's name that no material of the clothes has is an error, a misspelling's sign (audit 9; decision 264)
    nowhere = [name for name in wanted if not any(name in entry["set"] for entry in out["materials"].values())]
    if nowhere:
        raise RuntimeError(f"no material of the clothes has: {', '.join(nowhere)}")
    groom_root = f"/Game/MetaHumans/{NAME}/Grooms"
    registry.scan_paths_synchronous([groom_root], True)
    scalars = json.loads(GROOM_SCALARS) if GROOM_SCALARS else {}
    # Flat ({"hairMelanin": 0.9}) for every groom's instances, or by groom ({"Eyebrows": {...}, "Hair_": {...}}: the key a part of
    # the instance's name). A value goes to every instance that has the parameter (a peach fuzz's has no hairMelanin); a name no
    # instance knows is an error, a misspelling's sign.
    by_groom = scalars if scalars and all(isinstance(v, dict) for v in scalars.values()) else {"": scalars}
    used = set()
    out["grooms"] = {}
    for asset in registry.get_assets_by_path(groom_root, recursive=True):
        if str(asset.asset_class_path.asset_name) != "MaterialInstanceConstant":
            continue
        path = str(asset.package_name)
        mi = unreal.load_asset(path)
        known = {str(n) for n in lib.get_scalar_parameter_names(mi)}
        entry = {"set": {}, "scalars": {n: round(lib.get_material_instance_scalar_parameter_value(mi, n), 4) for n in sorted(known)}}
        for part, values in by_groom.items():
            if part and part not in path.rsplit("/", 1)[-1]:
                continue
            for name, value in values.items():
                if name not in known:
                    continue
                lib.set_material_instance_scalar_parameter_value(mi, name, float(value))
                entry["set"][name] = lib.get_material_instance_scalar_parameter_value(mi, name)
                used.add((part, name))
        if entry["set"]:
            lib.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        out["grooms"][path] = entry
    # a groom the character does not wear is no error (the brows' and the hair's values are given together); a name that none of
    # a worn groom's instances has is
    worn = {part for part in by_groom if any(part in p.rsplit("/", 1)[-1] for p in out["grooms"])}
    unknown = [f"{part or '*'}: {name}" for part, values in by_groom.items() if part in worn or not part
               for name in values if (part, name) not in used]
    if unknown:
        raise RuntimeError(f"no groom instance has: {', '.join(unknown)}")
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
