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
        A garment's "made_also" are more textures of <work>/painted imported the same way (one with "like" read as that texture
        of the outfit is: a relief, a surface), named in "set" as "@<name>"; its "own_material" puts a material of our own, which
        a mask can cut, on the garment's slot of the clothes' mesh (own_material below).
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


def sampler_of(texture):
    """How a material is to read a texture, by how the texture is kept."""
    compression = texture.get_editor_property("compression_settings")
    if compression == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if compression == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    if compression == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        return (unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE if texture.get_editor_property("srgb")
                else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    return (unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if texture.get_editor_property("srgb")
            else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)


def own_material(spec, garment, textures):
    """A material of our own for a garment that a mask cuts (a stand collar off an undershirt), in place of the outfit's, which
    draws its garment whole: a copy of the outfit's material told to be masked is still drawn whole (tried on 4 December 2026:
    an all-black mask cut nothing of it, a new material's cut everything). Under the spec's "made" folder, made once: two
    sides, masked, for skinned meshes and clothing; the colour "BaseColorTexture", the relief "NormalTexture", the surface
    "ORMTexture" (occlusion, roughness, metal) and the mask "OpacityTexture", white where the cloth is; with "specular" (the
    engine's is 0.5) how much of a lamp the cloth mirrors, which the outfit's materials do not let be set. Its instance takes the
    garment's textures at every apply, and is put on the slot of the character's clothes whose name holds the garment's
    "material": a build makes that mesh again."""
    lib = unreal.MaterialEditingLibrary
    made = spec["made"]
    name = garment["own_material"]["name"]
    material_path, instance_path = f"{made}/{name}", f"{made}/{name}_Inst"
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if not unreal.EditorAssetLibrary.does_asset_exist(material_path):
        material = tools.create_asset(name, made, unreal.Material, unreal.MaterialFactoryNew())
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        material.set_editor_property("two_sided", True)
        material.set_editor_property("used_with_skeletal_mesh", True)
        material.set_editor_property("used_with_clothing", True)
        nodes = {}
        for row, parameter in enumerate(("BaseColorTexture", "NormalTexture", "ORMTexture", "OpacityTexture")):
            node = lib.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -500, 300 * row)
            node.set_editor_property("parameter_name", parameter)
            node.set_editor_property("texture", textures[parameter])
            node.set_editor_property("sampler_type", sampler_of(textures[parameter]))
            nodes[parameter] = node
        for parameter, pin, prop in (("BaseColorTexture", "RGB", unreal.MaterialProperty.MP_BASE_COLOR),
                                     ("NormalTexture", "RGB", unreal.MaterialProperty.MP_NORMAL),
                                     ("ORMTexture", "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION),
                                     ("ORMTexture", "G", unreal.MaterialProperty.MP_ROUGHNESS),
                                     ("ORMTexture", "B", unreal.MaterialProperty.MP_METALLIC),
                                     ("OpacityTexture", "R", unreal.MaterialProperty.MP_OPACITY_MASK)):
            if not lib.connect_material_property(nodes[parameter], pin, prop):
                raise RuntimeError(f"{parameter}.{pin} of {material_path} could not be connected")
        if "specular" in garment["own_material"]:
            node = lib.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -500, 1200)
            node.set_editor_property("parameter_name", "Specular")
            node.set_editor_property("default_value", 0.5)
            if not lib.connect_material_property(node, "", unreal.MaterialProperty.MP_SPECULAR):
                raise RuntimeError(f"Specular of {material_path} could not be connected")
        lib.recompile_material(material)
        unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)
        out.setdefault("made", []).append(material_path)
    material = unreal.load_asset(material_path)
    if not unreal.EditorAssetLibrary.does_asset_exist(instance_path):
        instance = tools.create_asset(name + "_Inst", made, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(instance, material)
        out.setdefault("made", []).append(instance_path)
    instance = unreal.load_asset(instance_path)
    for parameter, texture in textures.items():
        lib.set_material_instance_texture_parameter_value(instance, parameter, texture)
    if "specular" in garment["own_material"]:
        lib.set_material_instance_scalar_parameter_value(instance, "Specular", float(garment["own_material"]["specular"]))
    lib.update_material_instance(instance)
    unreal.EditorAssetLibrary.save_loaded_asset(instance, only_if_is_dirty=False)
    if instance.get_blend_mode() != unreal.BlendMode.BLEND_MASKED:
        raise RuntimeError(f"{instance_path} is not drawn with a mask ({instance.get_blend_mode()}): its cut would not show")
    return instance


def step_apply(spec):
    lib = unreal.MaterialEditingLibrary
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    made = spec["made"]
    tasks = []
    alike = {}
    for garment in spec["garments"]:
        names = [garment["output"]] if "output" in garment else []
        for also in garment.get("made_also", []):
            names.append(also["output"])
            if "like" in also:
                alike[also["output"]] = also["like"]
        for name in names:
            filename = os.path.join(WORK, "painted", name + ".png")
            if not os.path.exists(filename):
                raise RuntimeError(f"no painted texture {filename}: the paint step first")
            task = unreal.AssetImportTask()
            task.filename = filename
            task.destination_path = made
            task.destination_name = name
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
        like = alike.get(task.destination_name)
        if like:
            # a texture written in place of one of the outfit's (a relief, a surface) is read as that one is
            theirs = find_asset(spec["outfit"], like, "Texture2D")
            for prop in ("srgb", "compression_settings", "lod_group", "flip_green_channel"):
                texture.set_editor_property(prop, theirs.get_editor_property(prop))
        else:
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
        if "own_material" in garment:
            textures = {}
            for name, value in garment["own_material"]["textures"].items():
                path = f"{made}/{garment['output']}" if value == "@output" else f"{made}/{value[1:]}" if value.startswith("@") else value
                textures[name] = unreal.load_asset(path)
                if textures[name] is None:
                    raise RuntimeError(f"no texture {path}")
            instance = own_material(spec, garment, textures)
            meshes = [unreal.load_asset(str(a.package_name)) for a in registry.get_assets_by_path(root, recursive=True)
                      if str(a.asset_class_path.asset_name) == "SkeletalMesh"]
            slots = 0
            for mesh in meshes:
                materials = list(mesh.get_editor_property("materials"))
                for entry in materials:
                    if garment["material"] in str(entry.get_editor_property("material_slot_name")):
                        entry.set_editor_property("material_interface", instance)
                        slots += 1
                mesh.set_editor_property("materials", materials)
                unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
            if slots != 1:
                raise RuntimeError(f"{slots} slots of the clothes under {root} hold '{garment['material']}' in their name, one wanted")
            out["set"][instance.get_name()] = sorted(textures)
        for name, value in wanted.get("textures", {}).items():
            if name not in {str(n) for n in lib.get_texture_parameter_names(mi)}:
                raise RuntimeError(f"{mi.get_name()} has no texture parameter {name}")
            path = f"{made}/{garment['output']}" if value == "@output" else f"{made}/{value[1:]}" if value.startswith("@") else value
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
