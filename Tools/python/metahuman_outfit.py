"""FR-68: dress a MetaHuman in the wardrobe's garment, coloured (run by a wrapper; no network): a copy made by the copy step,
or the named character in place; SandboxNPC, SandboxNPC70 or SandboxNPC70W only when SANDBOX_MH_DRESS_DEFAULT names it.
  SANDBOX_MH_FROM       the character to copy (/Game/Characters/MetaHumans/<name>), e.g. SandboxNPC70
  SANDBOX_MH_NAME       the copy's name, e.g. SandboxNPC70U
  SANDBOX_MH_ITEM       the wardrobe item, e.g. /MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment.WI_DefaultGarment
  SANDBOX_MH_SLOT       the wardrobe slot it goes in, Outfits by default (Eyebrows for a groom of
                        /MetaHumanCharacter/Optional/Grooms/Bindings/Eyebrows)
  SANDBOX_MH_PARAMS     instance parameters to set, JSON {"<item path>|<parameter>": [r, g, b, a] or number}; empty: only list them
  SANDBOX_MH_STEPS      comma-separated: copy, dress, params, build (params only by hand: the wrapper never sets SANDBOX_MH_PARAMS)
  SANDBOX_MH_QUALITY    the build's quality level, MEDIUM by default (Tools/metahuman-outfit.ps1 -Quality)
  SANDBOX_RESULT        the result JSON
Reads back every instance parameter the dressed character exposes, with its value, into the result."""

import json
import os
import time
import traceback

import unreal

FROM = os.environ.get("SANDBOX_MH_FROM", "SandboxNPC70")
NAME = os.environ.get("SANDBOX_MH_NAME", "SandboxNPC70U")
ITEM = os.environ.get("SANDBOX_MH_ITEM", "/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment.WI_DefaultGarment")
PARAMS = os.environ.get("SANDBOX_MH_PARAMS", "")
STEPS = [s.strip() for s in os.environ.get("SANDBOX_MH_STEPS", "copy,dress").split(",") if s.strip()]
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
DIR = "/Game/Characters/MetaHumans"
out = {"name": NAME, "from": FROM, "steps": [], "ok": False}


def written_since(package, started):
    """Whether the package's file on disk was written at or after the time.time() given: a step that builds or imports is judged
    by what it wrote, not by an asset an earlier run left (audit 9; decision 264)."""
    path = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir() + package[len("/Game/"):] + ".uasset")
    return os.path.exists(path) and os.path.getmtime(path) >= started - 2.0


def subsystem():
    return unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)


def character():
    return unreal.load_asset(f"{DIR}/{NAME}.{NAME}")


def text(value):
    try:
        return str(value)[:400]
    except Exception as error:
        return f"<{error}>"


def read_params(instance):
    found = []
    try:
        paths = instance.get_instance_parameter_item_paths()
        out["parameter_item_paths"] = [text(p) for p in paths]
        for path in paths:
            try:
                params = instance.get_instance_parameters(path)
                for p in params:
                    entry = {"item": text(path), "param": text(p)}
                    for attr in ("name", "type", "value"):
                        try:
                            entry[attr] = text(getattr(p, attr) if hasattr(p, attr) else p.get_editor_property(attr))
                        except Exception as error:
                            entry[attr] = f"<{error}>"
                    entry["methods"] = [m for m in dir(p) if not m.startswith("_")][:60]
                    found.append(entry)
            except Exception as error:
                found.append({"item": text(path), "error": text(error)})
    except Exception:
        out["params_error"] = traceback.format_exc()
    return found


try:
    # The default character is dressed only when asked by name (SANDBOX_MH_DRESS_DEFAULT=<name>, decision 163); a trial dresses a copy.
    if (NAME == FROM or NAME in ("SandboxNPC", "SandboxNPC70", "SandboxNPC70W")) and os.environ.get("SANDBOX_MH_DRESS_DEFAULT", "") != NAME:
        raise RuntimeError(f"refusing to dress {NAME}: give the copy's name, or SANDBOX_MH_DRESS_DEFAULT={NAME}")
    if "copy" in STEPS and NAME != FROM:
        if not unreal.EditorAssetLibrary.does_asset_exist(f"{DIR}/{NAME}"):
            unreal.EditorAssetLibrary.duplicate_asset(f"{DIR}/{FROM}", f"{DIR}/{NAME}")
            unreal.EditorAssetLibrary.save_asset(f"{DIR}/{NAME}", only_if_is_dirty=False)
        out["steps"].append("copy")
    ch = character()
    collection = ch.get_editor_property("internal_collection")
    instance = collection.get_editor_property("default_instance")
    out["slots"] = [text(s) for s in collection.get_slot_names()]
    if "dress" in STEPS:
        item = unreal.load_asset(ITEM)
        if item is None:
            # (a path from Git Bash without MSYS_NO_PATHCONV=1 arrives as one under Git's folder)
            raise RuntimeError(f"no wardrobe item {ITEM}")
        slot = os.environ.get("SANDBOX_MH_SLOT", "Outfits")
        added = collection.try_add_item_from_wardrobe_item(slot, item)
        out["add_result"] = text(added)
        keys = collection.get_item_keys_for_wardrobe_item(item)
        out["item_keys"] = [text(k) for k in keys]
        out["item_slot"] = slot
        if not keys:
            raise RuntimeError(f"{ITEM} was not added to the slot {slot}")
        instance.set_single_slot_selection(slot, keys[0])
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        out["steps"].append("dress")
    out["selected"] = [text(d.get_editor_property("selection")) for d in instance.get_slot_selection_data()]
    out["params_before"] = read_params(instance)
    if "params" in STEPS and PARAMS:
        wanted = json.loads(PARAMS)
        out["set"] = []
        for key, value in wanted.items():
            item_path_text, name = key.split("|", 1)
            done = False
            for path in instance.get_instance_parameter_item_paths():
                if text(path) != item_path_text:
                    continue
                param = instance.try_get_instance_parameter(path, name) if hasattr(instance, "try_get_instance_parameter") else None
                out["set"].append({"key": key, "param": text(param)})
                if param is None:
                    continue
                if isinstance(value, list):
                    param.set_color(unreal.LinearColor(*value)) if hasattr(param, "set_color") else None
                else:
                    param.set_float(value) if hasattr(param, "set_float") else None
                done = True
            out["set"].append({"key": key, "done": done})
        unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
        out["params_after"] = read_params(instance)
        out["steps"].append("params")
    if "build" in STEPS:
        started = time.time()
        params = unreal.MetaHumanCharacterEditorBuildParameters()
        params.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        params.pipeline_quality = getattr(unreal.MetaHumanQualityLevel, os.environ.get("SANDBOX_MH_QUALITY", "MEDIUM"))
        params.absolute_build_path = "/Game/MetaHumans"
        params.common_folder_path = "/Game/MetaHumans/Common"
        params.enable_wardrobe_item_validation = False
        if not subsystem().try_add_object_to_edit(ch):
            raise RuntimeError("cannot open the character for editing")
        try:
            subsystem().build_meta_human(character=ch, params=params)
        except Exception as error:
            out.setdefault("warnings", []).append(text(error).splitlines()[0])
        finally:
            if subsystem().is_object_added_for_editing(ch):
                subsystem().remove_object_to_edit(ch)
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        registry.scan_paths_synchronous([f"/Game/MetaHumans/{NAME}"], True)
        out["built"] = sorted(str(a.asset_class_path.asset_name) + " " + str(a.package_name)
                              for a in registry.get_assets_by_path(f"/Game/MetaHumans/{NAME}", recursive=True)
                              if "Mesh" in str(a.asset_class_path.asset_name) or "Material" in str(a.asset_class_path.asset_name))
        # judged by a face mesh this build wrote, not by the one an earlier build left (audit 9; decision 264)
        if not written_since(f"/Game/MetaHumans/{NAME}/Face/SKM_{NAME}_FaceMesh", started):
            raise RuntimeError(f"the build wrote no face mesh for {NAME}: {out.get('warnings', [])}")
        out["steps"].append("build")
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
