"""What the MetaHuman wardrobe offers a character, for FR-68 (a green uniform): the character's slots and what each holds,
the palette's items, the engine's wardrobe items, and the parameters an item's instance exposes. Read only; nothing is saved.
Run by hand: UnrealEditor.exe <project> -ExecutePythonScript=<this file>, with SANDBOX_MH_NAME and SANDBOX_RESULT set (no tool runs it)."""

import json
import os
import traceback

import unreal

NAME = os.environ.get("SANDBOX_MH_NAME", "SandboxNPC70")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
out = {"name": NAME, "ok": False}


def public(obj):
    return [n for n in dir(obj) if not n.startswith("_")]


def text(value):
    try:
        return str(value)[:300]
    except Exception as error:
        return f"<{error}>"


try:
    character = unreal.load_asset(f"/Game/Characters/MetaHumans/{NAME}.{NAME}")
    collection = character.get_editor_property("internal_collection")
    instance = collection.get_editor_property("default_instance")
    out["collection_methods"] = public(collection)
    out["instance_methods"] = public(instance)
    slots = []
    for data in instance.get_slot_selection_data():
        selection = data.get_editor_property("selection")
        slots.append({"slot": str(selection.get_editor_property("slot_name")), "item": text(selection.get_editor_property("selected_item"))})
    out["selected"] = slots
    # The collection's pipeline names its slots; the palette holds the items.
    try:
        pipeline = collection.get_pipeline()
        out["pipeline"] = text(pipeline)
        spec = pipeline.get_specification()
        out["slots_spec"] = text(spec.get_editor_property("slots"))
    except Exception as error:
        out["pipeline_error"] = text(error)
    try:
        items = collection.get_items()
        out["palette_items"] = [text(i.get_editor_property("slot_name")) + " | " + text(i.get_editor_property("wardrobe_item")) for i in items]
    except Exception as error:
        out["items_error"] = text(error)
    # The engine's wardrobe items.
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = []
    for root in ("/MetaHumanCharacter", "/Game"):
        registry.scan_paths_synchronous([root], True)
        for asset in registry.get_assets_by_path(root, recursive=True):
            cls = str(asset.asset_class_path.asset_name)
            if "Wardrobe" in cls or "Outfit" in cls or "ClothAsset" in cls:
                if "Groom" not in str(asset.package_name):
                    found.append(cls + " " + str(asset.package_name))
    out["wardrobe_assets"] = sorted(found)[:200]
    item = unreal.load_asset("/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment.WI_DefaultGarment")
    if item:
        out["default_garment_methods"] = public(item)
        for prop in ("principal_asset", "slot_name", "pipeline", "thumbnail_image"):
            try:
                out["default_garment_" + prop] = text(item.get_editor_property(prop))
            except Exception as error:
                out["default_garment_" + prop] = f"<{error}>"
    outfit = unreal.load_asset("/MetaHumanCharacter/Optional/Clothing/OA_DefaultGarment.OA_DefaultGarment")
    if outfit:
        out["outfit_class"] = text(outfit.get_class())
        out["outfit_methods"] = public(outfit)
    material = unreal.load_asset("/MetaHumanCharacter/Optional/Clothing/Common/Materials/M_fabric_simpler.M_fabric_simpler")
    if material:
        lib = unreal.MaterialEditingLibrary
        out["fabric_vector_params"] = [str(n) for n in lib.get_vector_parameter_names(material)]
        out["fabric_scalar_params"] = [str(n) for n in lib.get_scalar_parameter_names(material)]
        out["fabric_texture_params"] = [str(n) for n in lib.get_texture_parameter_names(material)]
    mats = []
    for asset in registry.get_assets_by_path("/MetaHumanCharacter/Optional/Clothing", recursive=True):
        if str(asset.asset_class_path.asset_name).startswith("Material"):
            mats.append(str(asset.asset_class_path.asset_name) + " " + str(asset.package_name))
    out["clothing_materials"] = mats
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
