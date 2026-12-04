"""A bought outfit's look set by a spec (FR-68; run in the editor by Tools/outfit-style.ps1, no network): the editor's two ends of
it, with Tools/python/outfit_paint.py between them.
  SANDBOX_OUTFIT_SPEC    the spec, Specs/clothes/<name>.json
  SANDBOX_OUTFIT_WORK    the work directory, Saved/Tools/outfit_style/<name>
  SANDBOX_MH_NAME        the dressed and built character whose clothes are styled (/Game/MetaHumans/<name>/Clothing)
  SANDBOX_OUTFIT_STEPS   export, apply
  SANDBOX_RESULT         the result JSON
export  every garment's "source" texture and its "other" (and what the spec lists under "also") as PNG to <work>/textures, and its "mesh" (the
        outfit's own static mesh of the garment, whose UVs the built clothes keep) as OBJ to <work>/meshes.
apply   every PNG of <work>/painted that a garment names as its "output" imported as a texture under the spec's "made" folder,
        and each garment's "set" (textures, scalars, vectors by parameter name; a texture given as "@output" is the garment's
        painted one) put on the material instance of the character's clothes whose name holds the garment's "material".
        A build makes those instances again: apply after every build, as the colour of the engine's own garment is set
        (Tools/metahuman-outfit.ps1 -ColorOnly).
A parameter the instance does not have is an error, a misspelling's sign."""

import json
import os
import traceback

import unreal

SPEC_PATH = os.environ.get("SANDBOX_OUTFIT_SPEC", "")
WORK = os.environ.get("SANDBOX_OUTFIT_WORK", "")
NAME = os.environ.get("SANDBOX_MH_NAME", "")
STEPS = [s.strip() for s in os.environ.get("SANDBOX_OUTFIT_STEPS", "").split(",") if s.strip()]
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
out = {"name": NAME, "steps": [], "ok": False}


def find_asset(root, asset_name, class_name):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([root], True)
    for asset in registry.get_assets_by_path(root, recursive=True):
        if str(asset.asset_name) == asset_name and str(asset.asset_class_path.asset_name) == class_name:
            return unreal.load_asset(str(asset.package_name))
    raise RuntimeError(f"no {class_name} {asset_name} under {root}")


def export_asset(asset, filename, exporter):
    task = unreal.AssetExportTask()
    task.object = asset
    task.filename = filename
    task.automated = True
    task.replace_identical = True
    task.prompt = False
    task.exporter = exporter
    if not unreal.Exporter.run_asset_export_task(task) or not os.path.exists(filename):
        raise RuntimeError(f"the export of {asset.get_path_name()} to {filename} failed")


def step_export(spec):
    os.makedirs(os.path.join(WORK, "textures"), exist_ok=True)
    os.makedirs(os.path.join(WORK, "meshes"), exist_ok=True)
    written = {}
    names = set(spec.get("also", []))
    for garment in spec["garments"]:
        names.add(garment["source"])
        if "other" in garment:
            names.add(garment["other"])
        if "mesh" in garment:
            mesh = find_asset(spec["outfit"], garment["mesh"], "StaticMesh")
            filename = os.path.join(WORK, "meshes", garment["mesh"] + ".obj")
            export_asset(mesh, filename, unreal.StaticMeshExporterOBJ())
            written[garment["mesh"]] = os.path.getsize(filename)
    for texture_name in sorted(names):
        texture = find_asset(spec["outfit"], texture_name, "Texture2D")
        filename = os.path.join(WORK, "textures", texture_name + ".png")
        export_asset(texture, filename, unreal.TextureExporterPNG())
        written[texture_name] = {"size": [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()],
                                 "srgb": bool(texture.get_editor_property("srgb"))}
    out["exported"] = written


def step_apply(spec):
    lib = unreal.MaterialEditingLibrary
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    made = spec["made"]
    tasks = []
    for garment in spec["garments"]:
        if "output" not in garment:
            continue
        filename = os.path.join(WORK, "painted", garment["output"] + ".png")
        if not os.path.exists(filename):
            raise RuntimeError(f"no painted texture {filename}: the paint step first")
        task = unreal.AssetImportTask()
        task.filename = filename
        task.destination_path = made
        task.destination_name = garment["output"]
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    out["imported"] = []
    for task in tasks:
        texture = unreal.load_asset(f"{made}/{task.destination_name}")
        if not isinstance(texture, unreal.Texture2D):
            raise RuntimeError(f"the import of {task.filename} made no texture")
        texture.set_editor_property("srgb", True)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        out["imported"].append({"texture": texture.get_path_name(), "size": [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()]})
    root = f"/Game/MetaHumans/{NAME}/Clothing"
    registry.scan_paths_synchronous([root], True)
    instances = [unreal.load_asset(str(a.package_name)) for a in registry.get_assets_by_path(root, recursive=True)
                 if str(a.asset_class_path.asset_name) == "MaterialInstanceConstant"]
    out["set"] = {}
    for garment in spec["garments"]:
        wanted = garment.get("set", {})
        matches = [mi for mi in instances if garment["material"] in mi.get_name()]
        if len(matches) != 1:
            raise RuntimeError(f"{len(matches)} material instances under {root} hold '{garment['material']}' in their name, one wanted")
        mi = matches[0]
        done = []
        for name, value in wanted.get("textures", {}).items():
            if name not in {str(n) for n in lib.get_texture_parameter_names(mi)}:
                raise RuntimeError(f"{mi.get_name()} has no texture parameter {name}")
            path = f"{made}/{garment['output']}" if value == "@output" else value
            texture = unreal.load_asset(path)
            if texture is None:
                raise RuntimeError(f"no texture {path}")
            lib.set_material_instance_texture_parameter_value(mi, name, texture)
            done.append(name)
        for name, value in wanted.get("scalars", {}).items():
            if name not in {str(n) for n in lib.get_scalar_parameter_names(mi)}:
                raise RuntimeError(f"{mi.get_name()} has no scalar parameter {name}")
            lib.set_material_instance_scalar_parameter_value(mi, name, float(value))
            done.append(name)
        for name, value in wanted.get("vectors", {}).items():
            if name not in {str(n) for n in lib.get_vector_parameter_names(mi)}:
                raise RuntimeError(f"{mi.get_name()} has no vector parameter {name}")
            lib.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(value[0], value[1], value[2], 1.0))
            done.append(name)
        if done:
            lib.update_material_instance(mi)
            unreal.EditorAssetLibrary.save_loaded_asset(mi, only_if_is_dirty=False)
        out["set"][mi.get_name()] = done


try:
    with open(SPEC_PATH, "r", encoding="utf-8") as handle:
        SPEC = json.load(handle)
    for step in STEPS:
        {"export": step_export, "apply": step_apply}[step](SPEC)
        out["steps"].append(step)
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
