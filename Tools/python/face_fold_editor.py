"""The editor's side of Tools\\face-fold.ps1 (docs/face.md, part F3), run with -ExecutePythonScript. SANDBOX_FOLD_STEP:
  export   the wrinkle maps' mask of the blink (Epic's, of the material's first set) written to SANDBOX_FOLD_DIR as a PNG;
  apply    the textures of Tools/python/face_fold.py (SANDBOX_FOLD_TEXTURES) imported under SANDBOX_FOLD_ASSETS and set on
           the skin materials of SANDBOX_FOLD_NAME's face: the material takes whole maps with a difference worked out
           ("Use Delta Maps" off, "Use Delta Calculation" on), the first set's map and the common original are the fold's,
           the second and the third set's maps are the original itself, so they add nothing;
  restore  the skin materials as the build leaves them (the two switches back; the textures stay and are not read).
A build of the face writes the materials again: apply after every build. Writes SANDBOX_RESULT."""

import json
import os
import traceback

import unreal

STEP = os.environ.get("SANDBOX_FOLD_STEP", "")
NAME = os.environ.get("SANDBOX_FOLD_NAME", "")
DIR = os.environ.get("SANDBOX_FOLD_DIR", "")
TEXTURES = os.environ.get("SANDBOX_FOLD_TEXTURES", "")
ASSETS = os.environ.get("SANDBOX_FOLD_ASSETS", "")
RESULT = os.environ.get("SANDBOX_RESULT", "")
MASK = "/Game/MetaHumans/Common/Lookdev_UHM/Skin/Textures/Skin_Animated/T_head_wm1_msk_01"
MEL = unreal.MaterialEditingLibrary
out = {"ok": False, "step": STEP}


def export_mask():
    texture = unreal.load_asset(MASK)
    if not texture:
        raise RuntimeError(f"no {MASK}")
    path = os.path.join(DIR, "T_head_wm1_msk_01.png")
    if os.path.exists(path):
        os.remove(path)
    task = unreal.AssetExportTask()
    task.set_editor_property("object", texture)
    task.set_editor_property("filename", path)
    task.set_editor_property("automated", True)
    task.set_editor_property("prompt", False)
    task.set_editor_property("replace_identical", True)
    if not unreal.Exporter.run_asset_export_task(task) or not os.path.exists(path):
        raise RuntimeError(f"{MASK} was not written to {path}")
    out["mask"] = path


def skin_instances():
    """The face's material instances that take the animated maps, each with the instances it is made from that belong to
    the character (the common presets are Epic's and are left alone), the root first."""
    face = unreal.load_asset(f"/Game/MetaHumans/{NAME}/Face/SKM_{NAME}_FaceMesh")
    if not face:
        raise RuntimeError(f"no face mesh of {NAME}")
    found = {}
    for slot in face.get_editor_property("materials"):
        material = slot.get_editor_property("material_interface")
        chain = []
        while isinstance(material, unreal.MaterialInstanceConstant):
            chain.append(material)
            material = material.get_editor_property("parent")
        for instance in chain:
            path = instance.get_path_name()
            if not path.startswith(f"/Game/MetaHumans/{NAME}/"):
                continue
            if "Use Delta Maps" in [str(n) for n in MEL.get_static_switch_parameter_names(instance)]:
                found[path] = (len(chain) - chain.index(instance), instance)
    return [instance for _, instance in sorted(found.values(), key=lambda pair: pair[0])]


def import_textures():
    textures = {}
    for key, file, normal in (("colour", "T_Fold_C.png", False), ("colour0", "T_Fold_C0.png", False),
                              ("normal", "T_Fold_N.png", True), ("normal0", "T_Fold_N0.png", True)):
        path = os.path.join(TEXTURES, file)
        if not os.path.exists(path):
            raise RuntimeError(f"no {path}")
        task = unreal.AssetImportTask()
        task.filename = path
        task.destination_path = ASSETS
        task.automated = True
        task.replace_existing = True
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        paths = [str(p) for p in task.get_editor_property("imported_object_paths")]
        texture = unreal.load_asset(paths[0]) if paths else None
        if not texture:
            raise RuntimeError(f"{path} was not imported")
        if normal:
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP)
        else:
            texture.set_editor_property("srgb", True)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        textures[key] = texture
    return textures


def apply(whole):
    instances = skin_instances()
    if not instances:
        raise RuntimeError(f"no skin material of {NAME}'s face takes the animated maps")
    textures = import_textures() if whole else {}
    wanted = {"Basecolor Original": "colour0", "Basecolor Animated cm1": "colour", "Basecolor Animated cm2": "colour0",
              "Basecolor Animated cm3": "colour0", "Normal Original": "normal0", "Normal Animated wm1": "normal",
              "Normal Animated wm2": "normal0", "Normal Animated wm3": "normal0"}
    out["instances"] = []
    for instance in instances:
        MEL.set_material_instance_static_switch_parameter_value(instance, "Use Delta Maps", not whole)
        MEL.set_material_instance_static_switch_parameter_value(instance, "Use Delta Calculation", whole)
        if whole:
            for name, key in wanted.items():
                # the call's own answer is false whatever happened: read the value back instead
                MEL.set_material_instance_texture_parameter_value(instance, name, textures[key])
                now = MEL.get_material_instance_texture_parameter_value(instance, name)
                if not now or now.get_path_name() != textures[key].get_path_name():
                    raise RuntimeError(f"{instance.get_name()} takes no texture \"{name}\"")
        MEL.update_material_instance(instance)
        unreal.EditorAssetLibrary.save_loaded_asset(instance, only_if_is_dirty=False)
    for instance in instances:
        out["instances"].append({
            "path": instance.get_path_name(),
            "use_delta_maps": bool(MEL.get_material_instance_static_switch_parameter_value(instance, "Use Delta Maps")),
            "use_delta_calculation": bool(MEL.get_material_instance_static_switch_parameter_value(instance, "Use Delta Calculation")),
            "use_animated_maps": bool(MEL.get_material_instance_static_switch_parameter_value(instance, "Use Animated Maps")),
            "cm1": MEL.get_material_instance_texture_parameter_value(instance, "Basecolor Animated cm1").get_path_name()})


try:
    if STEP == "export":
        os.makedirs(DIR, exist_ok=True)
        export_mask()
    elif STEP == "apply":
        apply(True)
    elif STEP == "restore":
        apply(False)
    else:
        raise RuntimeError(f"unknown step '{STEP}'")
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    with open(RESULT, "w", encoding="utf-8") as handle:
        json.dump(out, handle, indent=1)
    unreal.SystemLibrary.quit_editor()
