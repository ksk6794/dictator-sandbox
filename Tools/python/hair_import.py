"""A groom grown by Tools/python/hair_groom.py into the project, with its material and its binding to a face (run by
Tools/hair.ps1; no network).
  SANDBOX_HAIR_ABC       the Alembic file (Blender's: Y up, metres)
  SANDBOX_HAIR_DEST      the content folder, e.g. /Game/HeadImport/SandboxNPC70W/Hair
  SANDBOX_HAIR_NAME      the groom's name, e.g. Hair_balding_short; its binding is <name>_Binding, its material M_<name>
  SANDBOX_HAIR_FACE      the face mesh it is bound to, e.g. /Game/MetaHumans/SandboxNPC70W/Face/SKM_SandboxNPC70W_FaceMesh
  SANDBOX_HAIR_MATERIAL  JSON of the material's values: roughness, specular, scatter, tint [r, g, b], strand_color (false: the tint
                         alone, for every strand) (Backlit stays 0: Python has no name for its pin)
  SANDBOX_RESULT         the result JSON
The material: the hair shading model, its colour each strand's own (groom_color, read by the Hair Attributes node) times the
tint. The groom is imported again over the one before; its binding is made again (a binding is made for one groom and one mesh:
after the face's build too, Tools/hair.ps1 -Steps import)."""

import json
import os
import traceback

import unreal

ABC = os.environ.get("SANDBOX_HAIR_ABC", "")
DEST = os.environ.get("SANDBOX_HAIR_DEST", "")
NAME = os.environ.get("SANDBOX_HAIR_NAME", "")
FACE = os.environ.get("SANDBOX_HAIR_FACE", "")
MATERIAL = json.loads(os.environ.get("SANDBOX_HAIR_MATERIAL", "") or "{}")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
out = {"ok": False, "steps": []}
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


def make_material(path):
    if EAL.does_asset_exist(path):
        material = unreal.load_asset(path)
        MEL.delete_all_material_expressions(material)
    else:
        folder, name = path.rsplit("/", 1)
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_HAIR)
    material.set_editor_property("used_with_hair_strands", True)
    attributes = MEL.create_material_expression(material, unreal.MaterialExpressionHairAttributes, -600, 0)
    tint = MEL.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 250)
    tint.set_editor_property("parameter_name", "Tint")
    rgb = MATERIAL.get("tint", [1.0, 1.0, 1.0])
    tint.set_editor_property("default_value", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    if MATERIAL.get("strand_color", True):
        multiply = MEL.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 100)
        MEL.connect_material_expressions(attributes, "BaseColor", multiply, "A")
        MEL.connect_material_expressions(tint, "", multiply, "B")
        MEL.connect_material_property(multiply, "", unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        # one colour for every strand, the tint's (a check that the strands' own colour arrives)
        MEL.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    y = 400
    for name, prop, default in (("Roughness", unreal.MaterialProperty.MP_ROUGHNESS, 0.35),
                                ("Specular", unreal.MaterialProperty.MP_SPECULAR, 0.4),
                                ("Scatter", unreal.MaterialProperty.MP_METALLIC, 0.3)):
        p = MEL.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -300, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", float(MATERIAL.get(name.lower(), default)))
        MEL.connect_material_property(p, "", prop)
        y += 120
    MEL.recompile_material(material)
    EAL.save_loaded_asset(material, only_if_is_dirty=False)
    return material


try:
    for key, value in (("SANDBOX_HAIR_ABC", ABC), ("SANDBOX_HAIR_DEST", DEST), ("SANDBOX_HAIR_NAME", NAME), ("SANDBOX_HAIR_FACE", FACE)):
        if not value:
            raise RuntimeError(f"{key} is not given")
    if not os.path.isfile(ABC):
        raise RuntimeError(f"no groom file {ABC}")
    face = unreal.load_asset(FACE)
    if not isinstance(face, unreal.SkeletalMesh):
        raise RuntimeError(f"{FACE} is not a skeletal mesh")
    material = make_material(f"{DEST}/M_{NAME}")
    out["steps"].append("material")

    # the binding of the groom before goes first: it is made again for the groom imported now
    binding_path = f"{DEST}/{NAME}_Binding"
    if EAL.does_asset_exist(binding_path) and not EAL.delete_asset(binding_path):
        raise RuntimeError(f"cannot remove {binding_path}")
    options = unreal.GroomImportOptions()
    conversion = unreal.GroomConversionSettings()
    # Blender writes Alembic Y up in metres: Unreal's Maya conversion, in centimetres, gives back the face mesh's own space
    conversion.set_editor_property("rotation", unreal.Vector(90.0, 0.0, 0.0))
    conversion.set_editor_property("scale", unreal.Vector(100.0, -100.0, 100.0))
    options.set_editor_property("conversion_settings", conversion)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", ABC)
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", NAME)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    # an .abc goes to the geometry cache's factory unless the hair's is named
    task.set_editor_property("factory", unreal.HairStrandsFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    imported = [str(p) for p in task.get_editor_property("imported_object_paths")]
    groom = unreal.load_asset(f"{DEST}/{NAME}")
    # the import's own answer, not a groom an import before left at the place (audit 9; decision 264)
    if not isinstance(groom, unreal.GroomAsset) or not any(p.split(".")[0] == f"{DEST}/{NAME}" for p in imported):
        raise RuntimeError(f"the import made no groom at {DEST}/{NAME}: {imported}")
    out["steps"].append("import")

    # The import makes no material slot; a group whose slot is not named (its name is not open to Python) draws in slot 0
    # (UGroomComponent, GetMaterialIndexWithFallback): one slot with the material.
    slot = unreal.HairGroupsMaterial()
    slot.set_editor_property("material", material)
    slot.set_editor_property("slot_name", "Hair")
    groom.set_editor_property("hair_groups_materials", [slot])
    EAL.save_loaded_asset(groom, only_if_is_dirty=False)
    info = groom.get_editor_property("hair_groups_info")
    out["groups"] = [{"curves": g.get_editor_property("num_curves"), "points": g.get_editor_property("num_curve_vertices")} for g in info]
    out["steps"].append("material slot")

    binding = unreal.GroomLibrary.create_new_groom_binding_asset_with_path(binding_path, groom, face, 100)
    if not binding:
        raise RuntimeError("the binding was not made")
    EAL.save_loaded_asset(binding, only_if_is_dirty=False)
    out["binding"] = binding.get_path_name()
    out["groom"] = groom.get_path_name()
    out["material"] = material.get_path_name()
    out["steps"].append("binding")
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
