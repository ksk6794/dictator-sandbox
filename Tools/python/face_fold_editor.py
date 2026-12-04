"""The editor's side of Tools\\face-fold.ps1 (docs/face.md, part F3), run with -ExecutePythonScript. SANDBOX_FOLD_STEP:
  export   the wrinkle maps' mask of the blink (Epic's, of the material's first set) written to SANDBOX_FOLD_DIR as a PNG,
           and the face's six difference textures of the wrinkle maps as the build made them (part F7);
  apply    the textures of Tools/python/face_fold.py (SANDBOX_FOLD_TEXTURES) imported under SANDBOX_FOLD_ASSETS and set on
           the skin materials of SANDBOX_FOLD_NAME's face: the material takes whole maps with a difference worked out
           ("Use Delta Maps" off, "Use Delta Calculation" on), the first set's map and the common original are the fold's,
           the second and the third set's maps are the original itself, so they add nothing, or their own textures
           when the folder has them (T_Fold_C2, T_Fold_C3, T_Fold_N2, T_Fold_N3: part F7's wrinkles); the folder's
           T_Mask_<slice>.tga, the first set's masks brought to 0 over the fold, imported too and put into Epic's array
           of the masks in the slices' places (the array is the one every MetaHuman of the project reads: the only
           thing of Epic's this writes), and without them the array made of Epic's own slices again;
  restore  the skin materials as the build leaves them (the two switches back; the textures stay and are not read),
           and the masks' array made of Epic's own slices again.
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
MASKS = "/Game/MetaHumans/Common/Lookdev_UHM/Skin/Textures/Skin_Animated/"
MASK = MASKS + "T_head_wm1_msk_01"
ARRAY = MASKS + "T_head_wm_msk_Array"
# the array's slices in order, as Epic made it
SLICES = ("T_head_wm1_msk_01", "T_head_wm1_msk_02", "T_head_wm1_msk_03", "T_head_wm1_msk_04a", "T_head_wm2_msk_01",
          "T_head_wm2_msk_02", "T_head_wm2_msk_03a", "T_head_wm3_msk_01", "T_head_wm3_msk_02", "T_head_wm13_msk_01")
MEL = unreal.MaterialEditingLibrary
out = {"ok": False, "step": STEP}


def export_mask():
    # the first set's four slices: the blink's is the first, and part F7 takes the others off the fold
    for name in SLICES[:4]:
        texture = unreal.load_asset(MASKS + name)
        if not texture:
            raise RuntimeError(f"no {MASKS + name}")
        path = os.path.join(DIR, name + ".png")
        if os.path.exists(path):
            os.remove(path)
        task = unreal.AssetExportTask()
        task.set_editor_property("object", texture)
        task.set_editor_property("filename", path)
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        if not unreal.Exporter.run_asset_export_task(task) or not os.path.exists(path):
            raise RuntimeError(f"{MASKS + name} was not written to {path}")
    path = os.path.join(DIR, "T_head_wm1_msk_01.png")
    out["mask"] = path
    # the build's own difference textures of this face: what the material's difference way adds for each set
    out["differences"] = []
    for kind in ("Normal_Animated_WM1", "Normal_Animated_WM2", "Normal_Animated_WM3",
                 "Basecolor_Animated_CM1", "Basecolor_Animated_CM2", "Basecolor_Animated_CM3"):
        asset = f"/Game/MetaHumans/{NAME}/Face/Textures/T_Face_{kind}"
        texture = unreal.load_asset(asset)
        if not texture:
            raise RuntimeError(f"no {asset}")
        path = os.path.join(DIR, f"T_Face_{kind}.png")
        if os.path.exists(path):
            os.remove(path)
        task = unreal.AssetExportTask()
        task.set_editor_property("object", texture)
        task.set_editor_property("filename", path)
        task.set_editor_property("automated", True)
        task.set_editor_property("prompt", False)
        task.set_editor_property("replace_identical", True)
        if not unreal.Exporter.run_asset_export_task(task) or not os.path.exists(path):
            raise RuntimeError(f"{asset} was not written to {path}")
        out["differences"].append(path)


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
    for key, file, normal, needed in (("colour", "T_Fold_C.png", False, True), ("colour0", "T_Fold_C0.png", False, True),
                                      ("normal", "T_Fold_N.png", True, True), ("normal0", "T_Fold_N0.png", True, True),
                                      ("colour2", "T_Fold_C2.png", False, False), ("colour3", "T_Fold_C3.png", False, False),
                                      ("normal2", "T_Fold_N2.png", True, False), ("normal3", "T_Fold_N3.png", True, False)):
        path = os.path.join(TEXTURES, file)
        if not os.path.exists(path):
            if not needed:
                continue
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


def set_masks(whole):
    """The masks' array made of Epic's slices, each replaced by the folder's T_Mask_<slice>.tga when there is one (never
    when the materials go back to the build's). Saved only when its slices change."""
    array = unreal.load_asset(ARRAY)
    if not array:
        raise RuntimeError(f"no {ARRAY}")
    wanted = []
    ours = []
    for name in SLICES:
        file = os.path.join(TEXTURES, "T_Mask_" + name.replace("T_", "", 1) + ".tga")
        if whole and os.path.exists(file):
            task = unreal.AssetImportTask()
            task.filename = file
            task.destination_path = ASSETS
            task.automated = True
            task.replace_existing = True
            task.save = True
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
            paths = [str(p) for p in task.get_editor_property("imported_object_paths")]
            texture = unreal.load_asset(paths[0]) if paths else None
            if not texture:
                raise RuntimeError(f"{file} was not imported")
            epic = unreal.load_asset(MASKS + name)
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", epic.get_editor_property("compression_settings"))
            texture.set_editor_property("lod_group", epic.get_editor_property("lod_group"))
            unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
            ours.append(texture.get_path_name())
        else:
            texture = unreal.load_asset(MASKS + name)
            if not texture:
                raise RuntimeError(f"no {MASKS + name}")
        wanted.append(texture)
    now = [t.get_path_name() if t else "" for t in array.get_editor_property("source_textures")]
    # an imported picture of ours is a new source even under the old name: the array is made again whenever it has any.
    # The change's notice is forced: the array is rebuilt only by that notice, and without it a list equal to the one
    # the array has, the second apply's, gives none (the review of 4 December).
    if now != [t.get_path_name() for t in wanted] or ours:
        array.set_editor_property("source_textures", wanted, unreal.PropertyAccessChangeNotifyMode.ALWAYS)
        after = [t.get_path_name() if t else "" for t in array.get_editor_property("source_textures")]
        if after != [t.get_path_name() for t in wanted]:
            raise RuntimeError(f"the masks' array did not take its slices: {after}")
        unreal.EditorAssetLibrary.save_loaded_asset(array, only_if_is_dirty=False)
        out["masks_array"] = "made again"
    else:
        out["masks_array"] = "as it was"
    out["masks_of_ours"] = ours


def apply(whole):
    instances = skin_instances()
    if not instances:
        raise RuntimeError(f"no skin material of {NAME}'s face takes the animated maps")
    textures = import_textures() if whole else {}
    set_masks(whole)
    own = lambda key, without: key if key in textures else without
    wanted = {"Basecolor Original": "colour0", "Basecolor Animated cm1": "colour", "Basecolor Animated cm2": own("colour2", "colour0"),
              "Basecolor Animated cm3": own("colour3", "colour0"), "Normal Original": "normal0", "Normal Animated wm1": "normal",
              "Normal Animated wm2": own("normal2", "normal0"), "Normal Animated wm3": own("normal3", "normal0")}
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
            "cm1": MEL.get_material_instance_texture_parameter_value(instance, "Basecolor Animated cm1").get_path_name(),
            "cm2": MEL.get_material_instance_texture_parameter_value(instance, "Basecolor Animated cm2").get_path_name(),
            "wm3": MEL.get_material_instance_texture_parameter_value(instance, "Normal Animated wm3").get_path_name()})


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
