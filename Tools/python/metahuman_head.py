"""Head replacement: a MetaHuman's face fitted to a head mesh of any topology (run by Tools/metahuman-head.ps1).

Steps (SANDBOX_MH_STEPS, comma-separated):
  copy      duplicate the character SANDBOX_MH_FROM as SANDBOX_MH_NAME (never touches the source)
  template  the face fitted to the MetaHuman's own skin wrapped onto the head (wrap_head.fbx and the eyes in
            SANDBOX_MH_WRAP_DIR: the base wrap, Specs/face/source, or one Tools/head-local.ps1 made from it), its
            vertices found by their UVs (ImportFromTemplate, no alignment; the head kept apart from the body, so that the neck follows the wrap, unless
            SANDBOX_MH_ISOLATE is 0: then the neck is adapted to the body's)
  unrig     the face rig taken off (it is the old face's until the cloud rigs the new one)
  texout    every texture of the built character (/Game/MetaHumans/<name>) as PNG to SANDBOX_MH_EXPORT_DIR/textures (what
            the new face's textures are made to match), the face mesh's material slots into the result (face_slots), and
            the face mesh as built_<name>_FaceMesh.fbx
  skin      the face's own textures (T_Face_BC.png, T_Face_N.png in SANDBOX_MH_SKIN_DIR: the base bake with
            Tools/python/head_detail.py's detail laid over it)
            imported under /Game/HeadImport/<name>/Skin and set as the character's face texture overrides (the build
            then bakes them as it does the textures it makes itself); and, if T_Body_BC.png is there (a bake in the delivery's
            tone), the body's Basecolor override; otherwise the body's overrides are cleared
  eyes      the character's eye settings (the iris, the pupil, the cornea, the sclera) written into the result; with
            SANDBOX_MH_EYES, a JSON file whose "both" names values by part for both eyes, those set and committed (the
            build then bakes the eyes' textures from them)
  export    the fitted head and body as skeletal meshes (/Game/HeadImport/<name>/Export) and each as an FBX on disk,
            to be held against the target (SANDBOX_MH_EXPORT_DIR)
Inputs: SANDBOX_MH_NAME, SANDBOX_MH_FROM, SANDBOX_MH_WRAP_DIR, SANDBOX_MH_SKIN_DIR, SANDBOX_MH_EYES, SANDBOX_MH_LASHES,
SANDBOX_MH_ISOLATE, SANDBOX_MH_EXPORT_DIR, SANDBOX_RESULT.
(The plugin's own conform to the delivery's head, the steps import, track and conform, went with the delivery, decision 303,
by AQ-32: git keeps them.)"""

import json
import os
import time
import traceback

import unreal

NAME = os.environ.get("SANDBOX_MH_NAME", "SandboxNPC70H")
FROM = os.environ.get("SANDBOX_MH_FROM", "SandboxNPC70")
STEPS = [s.strip() for s in os.environ.get("SANDBOX_MH_STEPS", "copy,template,unrig,export").split(",") if s.strip()]
EXPORT_DIR = os.environ.get("SANDBOX_MH_EXPORT_DIR", "")
WRAP_DIR = os.environ.get("SANDBOX_MH_WRAP_DIR", "")
SKIN_DIR = os.environ.get("SANDBOX_MH_SKIN_DIR", "")
EYES_SPEC = os.environ.get("SANDBOX_MH_EYES", "")
LASHES_SPEC = os.environ.get("SANDBOX_MH_LASHES", "")
# The template step with the head kept apart from the body (the engine's bIsolateHeadFromBody; decision 298): the neck follows
# the wrap. Without it the engine adapts the head's neck to the body's and a change to the wrap's neck arrives by a quarter.
ISOLATE = os.environ.get("SANDBOX_MH_ISOLATE", "1") == "1"
# The eye settings the tool reads and sets, by the engine's names (FMetaHumanCharacterEyeProperties).
EYE_PARTS = {"iris": ["pattern", "rotation", "primary_color_u", "primary_color_v", "secondary_color_u", "secondary_color_v",
                      "color_blend", "color_blend_softness", "blend_method", "shadow_details", "limbal_ring_size",
                      "limbal_ring_softness", "limbal_ring_color", "global_saturation", "global_tint"],
             "pupil": ["dilation", "feather"],
             "cornea": ["size", "limbus_softness", "limbus_color"],
             "sclera": ["rotation", "use_custom_tint", "tint", "transmission_spread", "transmission_color",
                        "vascularity_intensity", "vascularity_coverage"]}
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
CHAR_DIR = "/Game/Characters/MetaHumans"
IMPORT_DIR = f"/Game/HeadImport/{NAME}"
out = {"name": NAME, "from": FROM, "steps": [], "ok": False}


def subsystem():
    return unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)


def character():
    ch = unreal.load_asset(f"{CHAR_DIR}/{NAME}.{NAME}")
    if ch is None:
        raise RuntimeError(f"no character {CHAR_DIR}/{NAME}: run the copy step")
    return ch


def text(value):
    return str(value)[:300]


def import_files(files, destination):
    tasks = []
    for path in files:
        task = unreal.AssetImportTask()
        task.filename = path
        task.destination_path = destination
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return [str(p) for t in tasks for p in t.get_editor_property("imported_object_paths")]


def assets(path, cls):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([path], True)
    return sorted(str(a.package_name) for a in registry.get_assets_by_path(path, recursive=True)
                  if str(a.asset_class_path.asset_name) == cls)


def step_copy():
    if NAME in ("SandboxNPC", "SandboxNPC70") or NAME == FROM:
        raise RuntimeError(f"refusing to conform {NAME}: work on a copy")
    if unreal.EditorAssetLibrary.does_asset_exist(f"{CHAR_DIR}/{NAME}"):
        return "already exists"
    if not unreal.EditorAssetLibrary.duplicate_asset(f"{CHAR_DIR}/{FROM}", f"{CHAR_DIR}/{NAME}"):
        raise RuntimeError("duplicate failed")
    unreal.EditorAssetLibrary.save_asset(f"{CHAR_DIR}/{NAME}", only_if_is_dirty=False)
    return f"copied from {FROM}"


def step_template():
    if not WRAP_DIR:
        raise RuntimeError("SANDBOX_MH_WRAP_DIR is not set")
    folder = f"{IMPORT_DIR}/Template"
    if unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.delete_directory(folder)
    out["imported_template"] = import_files([os.path.join(WRAP_DIR, f) for f in ("wrap_head.fbx", "wrap_eye_l.fbx",
                                                                                 "wrap_eye_r.fbx")], folder)
    meshes = {p.split("/")[-1]: unreal.load_asset(p) for p in assets(folder, "StaticMesh")}
    for name in ("wrap_head", "wrap_eye_l", "wrap_eye_r"):
        if name not in meshes:
            raise RuntimeError(f"{name} was not imported: {sorted(meshes)}")
    params = unreal.ImportFromTemplateParams()
    params.set_editor_property("isolate_head_from_body", ISOLATE)
    params.set_editor_property("match_vertices_by_u_vs", True)  # bMatchVerticesByUVs, as Python spells it
    params.set_editor_property("use_eye_meshes", True)
    params.set_editor_property("use_teeth_mesh", False)
    params.set_editor_property("alignment_options", unreal.MetaHumanAlignmentOptions.NONE)
    ch = character()
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        out["body_before"] = {str(c.name): round(c.target_measurement, 2) for c in subsystem().get_body_constraints(ch)}
        started = time.time()
        code = subsystem().import_from_template(ch, meshes["wrap_head"], meshes["wrap_eye_l"], meshes["wrap_eye_r"], None,
                                                params)
        out["template_seconds"] = round(time.time() - started, 1)
        out["template_code"] = str(code)
        out["body_after"] = {str(c.name): round(c.target_measurement, 2) for c in subsystem().get_body_constraints(ch)}
        if code != unreal.ImportErrorCode.SUCCESS:
            raise RuntimeError(f"import_from_template: {code}")
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    return f"fitted in {out['template_seconds']} s"


def step_unrig():
    """The face rig of the character it was copied from is still on it and is what an export or a build shows; a
    conformed face needs it taken off (and the cloud's rig again, Tools/metahuman.ps1 -Steps rig)."""
    ch = character()
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        subsystem().remove_face_rig(ch)
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    return "face rig removed"


def step_export():
    ch = character()
    folder = f"{IMPORT_DIR}/Export"
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        params = unreal.MetaHumanGeometryExportParams()
        params.set_editor_property("project_path", folder)
        params.set_editor_property("head_skeletal_mesh", True)
        params.set_editor_property("body_skeletal_mesh", True)
        params.set_editor_property("overwrite_existing_assets", True)
        unreal.MetaHumanCharacterExportBlueprintLibrary.export_geometry(ch, params)
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    meshes = assets(folder, "SkeletalMesh")
    out["exported"] = meshes
    if EXPORT_DIR:
        for path in meshes:
            task = unreal.AssetExportTask()
            task.object = unreal.load_asset(path)
            task.filename = os.path.join(EXPORT_DIR, path.split("/")[-1] + ".fbx")
            task.automated = True
            task.replace_identical = True
            task.prompt = False
            if not unreal.Exporter.run_asset_export_task(task):
                raise RuntimeError(f"the export of {path} to {task.filename} failed")
    return f"{len(meshes)} meshes: {meshes}"


def step_texout():
    built = f"/Game/MetaHumans/{NAME}"
    written = []
    os.makedirs(os.path.join(EXPORT_DIR, "textures"), exist_ok=True)
    for path in assets(built, "Texture2D"):
        texture = unreal.load_asset(path)
        task = unreal.AssetExportTask()
        task.object = texture
        task.filename = os.path.join(EXPORT_DIR, "textures", path.split("/")[-1] + ".png")
        task.automated = True
        task.replace_identical = True
        task.prompt = False
        task.exporter = unreal.TextureExporterPNG()
        if unreal.Exporter.run_asset_export_task(task):
            written.append({"texture": path, "size": [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()],
                            "srgb": bool(texture.get_editor_property("srgb"))})
    face = unreal.load_asset(f"{built}/Face/SKM_{NAME}_FaceMesh")
    slots = [{"slot": str(m.material_slot_name), "material": m.material_interface.get_path_name() if m.material_interface else None}
             for m in face.materials]
    lods = []
    for lod in range(face.get_lod_num() if hasattr(face, "get_lod_num") else 0):
        lods.append(lod)
    out["face_slots"] = slots
    out["textures"] = written
    for slot in slots:
        mi = unreal.load_asset(slot["material"]) if slot["material"] else None
        if isinstance(mi, unreal.MaterialInstance):
            slot["parent"] = mi.get_editor_property("parent").get_path_name() if mi.get_editor_property("parent") else None
            slot["textures"] = {str(p.parameter_info.name): (p.parameter_value.get_path_name() if p.parameter_value else None)
                                for p in mi.get_editor_property("texture_parameter_values")}
    # The built face mesh itself, as the game draws it (its normals among it).
    task = unreal.AssetExportTask()
    task.object = face
    task.filename = os.path.join(EXPORT_DIR, f"built_{NAME}_FaceMesh.fbx")
    task.automated = True
    task.replace_identical = True
    task.prompt = False
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError(f"the export of the built face mesh to {task.filename} failed")
    if not written:
        raise RuntimeError(f"no texture of {built} was written")
    return f"{len(written)} textures, {len(slots)} slots, the face mesh"


def face_texture_type(name):
    enum = getattr(unreal, "FaceTextureType", None) or getattr(unreal, "EFaceTextureType")
    for member in dir(enum):
        if member.upper() == name.upper():
            return getattr(enum, member)
    raise RuntimeError(f"no face texture type {name}: {[m for m in dir(enum) if m.isupper()]}")


def body_texture_type(name):
    enum = None
    for candidate in ("BodyTextureType", "EBodyTextureType", "MetaHumanBodyTextureType"):
        enum = getattr(unreal, candidate, None)
        if enum:
            break
    if enum is None:
        raise RuntimeError(f"no body texture type enum: {[n for n in dir(unreal) if 'TextureType' in n]}")
    for member in dir(enum):
        if member.upper() == name.upper():
            return getattr(enum, member)
    raise RuntimeError(f"no body texture type {name}: {[m for m in dir(enum) if m.isupper()]}")


def step_skin():
    if not SKIN_DIR:
        raise RuntimeError("SANDBOX_MH_SKIN_DIR is not set")
    folder = f"{IMPORT_DIR}/Skin"
    for old in assets(folder, "Texture2D"):
        unreal.EditorAssetLibrary.delete_asset(old)
    files = {"Basecolor": os.path.join(SKIN_DIR, "T_Face_BC.png"), "Normal": os.path.join(SKIN_DIR, "T_Face_N.png")}
    textures = {}
    for kind, path in files.items():
        if not os.path.exists(path):
            raise RuntimeError(f"no {path}")
        imported = import_files([path], folder)
        texture = unreal.load_asset(imported[0])
        if kind == "Normal":
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP)
        else:
            texture.set_editor_property("srgb", True)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        textures[kind] = texture
    ch = character()
    settings = ch.get_editor_property("skin_settings")
    overrides = settings.get_editor_property("texture_material_overrides")
    soft = overrides.get_editor_property("texture_overrides")
    face = {face_texture_type(kind): texture for kind, texture in textures.items()}
    soft.set_editor_property("face", face)
    # The body's colour, when head_bake.py wrote one (tone=delivery): the body brought to the face's tone.
    body_path = os.path.join(SKIN_DIR, "T_Body_BC.png")
    body = {}
    if os.path.exists(body_path):
        texture = unreal.load_asset(import_files([body_path], folder)[0])
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
        body = {body_texture_type("Body_Basecolor"): texture}
    soft.set_editor_property("body", body)
    overrides.set_editor_property("texture_overrides", soft)
    overrides.set_editor_property("enable_texture_overrides", True)
    settings.set_editor_property("texture_material_overrides", overrides)
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        subsystem().commit_skin_settings(ch, settings)
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    after = ch.get_editor_property("skin_settings").get_editor_property("texture_material_overrides")
    out["skin_overrides"] = {"enabled": bool(after.get_editor_property("enable_texture_overrides")),
                             "face": {str(k): str(v) for k, v in after.get_editor_property("texture_overrides").get_editor_property("face").items()},
                             "body": {str(k): str(v) for k, v in after.get_editor_property("texture_overrides").get_editor_property("body").items()}}
    return json.dumps(out["skin_overrides"])


def eye_values(eye):
    """An eye's settings as plain values: the iris, the pupil, the cornea and the sclera, each property by its name."""
    said = {}
    for part, names in EYE_PARTS.items():
        struct = eye.get_editor_property(part)
        values = {}
        for name in names:
            value = struct.get_editor_property(name)
            if isinstance(value, unreal.LinearColor):
                value = [round(value.r, 4), round(value.g, 4), round(value.b, 4)]
            elif isinstance(value, (bool, int, float)):
                value = round(value, 4) if isinstance(value, float) else value
            else:
                value = str(value).split(".")[-1].split(":")[0].strip("<> ")
            values[name] = value
        said[part] = values
    return said


def step_eyes():
    ch = character()
    settings = ch.get_editor_property("eyes_settings")
    out["eyes_before"] = {side: eye_values(settings.get_editor_property(side)) for side in ("eye_left", "eye_right")}
    if not EYES_SPEC:
        return json.dumps(out["eyes_before"])
    with open(EYES_SPEC, encoding="utf-8") as handle:
        spec = json.load(handle)
    for side in ("eye_left", "eye_right"):
        eye = settings.get_editor_property(side)
        for part, wanted in spec.get("both", {}).items():
            if part not in EYE_PARTS:
                raise RuntimeError(f"the eyes' spec names a part the tool does not know: {part}")
            struct = eye.get_editor_property(part)
            for name, value in wanted.items():
                if name.startswith("comment"):
                    continue
                if name not in EYE_PARTS[part]:
                    raise RuntimeError(f"the eyes' spec names a value the tool does not know: {part}.{name}")
                now = struct.get_editor_property(name)
                if isinstance(now, unreal.LinearColor):
                    value = unreal.LinearColor(value[0], value[1], value[2], 1.0)
                elif isinstance(now, bool):
                    value = bool(value)
                elif isinstance(now, (int, float)):
                    value = float(value)
                else:
                    value = getattr(type(now), str(value).upper())
                struct.set_editor_property(name, value)
            eye.set_editor_property(part, struct)
        settings.set_editor_property(side, eye)
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        subsystem().commit_eyes_settings(ch, settings)
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    after = ch.get_editor_property("eyes_settings")
    out["eyes_after"] = {side: eye_values(after.get_editor_property(side)) for side in ("eye_left", "eye_right")}
    return json.dumps(out["eyes_after"]["eye_left"])


LASH_NAMES = ("type", "enable_grooms", "dye_color", "melanin", "redness", "roughness", "salt_and_pepper", "lightness")


def lash_values(lashes):
    """The lashes' settings as plain values, each property by its name."""
    said = {}
    for name in LASH_NAMES:
        value = lashes.get_editor_property(name)
        if isinstance(value, unreal.LinearColor):
            value = [round(value.r, 4), round(value.g, 4), round(value.b, 4)]
        elif isinstance(value, (bool, int, float)):
            value = round(value, 4) if isinstance(value, float) else value
        else:
            value = str(value).split(".")[-1].split(":")[0].strip("<> ")
        said[name] = value
    return said


LASH_BUILT = {"melanin": "HairMelanin", "redness": "HairRedness", "roughness": "Roughness"}
LASH_OWN = ("Opacity", "OpacityRT", "Exp", "ExpRT")


def lash_materials():
    """The built face's lash materials, where the character has been built."""
    folder = f"/Game/MetaHumans/{NAME}/Face/Materials"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        return []
    found = []
    for path in sorted(unreal.EditorAssetLibrary.list_assets(folder, recursive=False)):
        if "Eyelashes" in path:
            asset = unreal.load_asset(path.split(".")[0])
            if isinstance(asset, unreal.MaterialInstanceConstant):
                found.append(asset)
    return found


def lash_built(materials):
    mel = unreal.MaterialEditingLibrary
    said = {}
    for material in materials:
        values = {name: round(mel.get_material_instance_scalar_parameter_value(material, parameter), 4) for name, parameter in LASH_BUILT.items()}
        for parameter in LASH_OWN:
            values[parameter] = round(mel.get_material_instance_scalar_parameter_value(material, parameter), 4)
        dye = mel.get_material_instance_vector_parameter_value(material, "DyeColor")
        values["dye_color"] = [round(dye.r, 4), round(dye.g, 4), round(dye.b, 4)]
        texture = mel.get_material_instance_texture_parameter_value(material, "Texture")
        values["mask"] = texture.get_name() if texture else None
        said[material.get_name()] = values
    return said


def step_lashes():
    """The character's own choice of lashes (its head model's settings): read, and with a spec set. A character made by script
    has the type NONE, for which the build gives the lash cards a mask that is black everywhere: no lash is drawn. The colour's
    values (melanin, redness, roughness, the dye) are also set on the built face's lash materials at once, as a build sets
    them: a change of colour needs no build, a change of type does (the cards' shape and their mask). The spec's "built" are
    scalars of the lash materials themselves that the character has no value for (Opacity: how solid a lash is drawn); a
    build sets them back, so the step runs again after every build of the face."""
    ch = character()
    settings = ch.get_editor_property("head_model_settings")
    lashes = settings.get_editor_property("eyelashes")
    out["lashes_before"] = lash_values(lashes)
    if not LASHES_SPEC:
        out["lashes_built"] = lash_built(lash_materials())
        return json.dumps({"character": out["lashes_before"], "built": out["lashes_built"]})
    with open(LASHES_SPEC, encoding="utf-8") as handle:
        spec = json.load(handle)
    for name, value in spec.get("lashes", {}).items():
        if name.startswith("comment"):
            continue
        if name not in LASH_NAMES:
            raise RuntimeError(f"the lashes' spec names a value the tool does not know: {name}")
        now = lashes.get_editor_property(name)
        if isinstance(now, unreal.LinearColor):
            value = unreal.LinearColor(value[0], value[1], value[2], 1.0)
        elif isinstance(now, bool):
            value = bool(value)
        elif isinstance(now, (int, float)):
            value = float(value)
        else:
            value = getattr(type(now), str(value).upper())
        lashes.set_editor_property(name, value)
    settings.set_editor_property("eyelashes", lashes)
    if not subsystem().try_add_object_to_edit(ch):
        raise RuntimeError("cannot open the character for editing")
    try:
        subsystem().commit_head_model_settings(ch, settings)
    finally:
        if subsystem().is_object_added_for_editing(ch):
            subsystem().remove_object_to_edit(ch)
    unreal.EditorAssetLibrary.save_loaded_asset(ch, only_if_is_dirty=False)
    out["lashes_after"] = lash_values(ch.get_editor_property("head_model_settings").get_editor_property("eyelashes"))
    for name, value in spec.get("lashes", {}).items():
        if not name.startswith("comment") and name in ("type", "enable_grooms") and str(out["lashes_after"][name]).upper() != str(value).upper():
            raise RuntimeError(f"the lashes' {name} is {out['lashes_after'][name]} after the commit, not {value}")
    materials = lash_materials()
    out["lashes_built_before"] = lash_built(materials)
    mel = unreal.MaterialEditingLibrary
    after = out["lashes_after"]
    for material in materials:
        for name, parameter in LASH_BUILT.items():
            mel.set_material_instance_scalar_parameter_value(material, parameter, float(after[name]))
        mel.set_material_instance_vector_parameter_value(material, "DyeColor", unreal.LinearColor(*after["dye_color"], 1.0))
        for parameter, value in spec.get("built", {}).items():
            if parameter.startswith("comment"):
                continue
            if parameter not in LASH_OWN:
                raise RuntimeError(f"the lashes' spec names a material value the tool does not know: {parameter}")
            mel.set_material_instance_scalar_parameter_value(material, parameter, float(value))
        mel.update_material_instance(material)
        unreal.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False)
    out["lashes_built_after"] = lash_built(materials)
    for name, values in out["lashes_built_after"].items():
        for key in LASH_BUILT:
            if abs(values[key] - float(after[key])) > 1e-3:
                raise RuntimeError(f"{name} reads {key} {values[key]} after it was set to {after[key]}")
        for parameter, value in spec.get("built", {}).items():
            if not parameter.startswith("comment") and abs(values[parameter] - float(value)) > 1e-3:
                raise RuntimeError(f"{name} reads {parameter} {values[parameter]} after it was set to {value}")
    return json.dumps({"character": after, "built": out["lashes_built_after"]})


HANDLERS = {"copy": step_copy, "template": step_template,
            "unrig": step_unrig, "texout": step_texout, "skin": step_skin, "eyes": step_eyes, "lashes": step_lashes,
            "export": step_export}

try:
    if EXPORT_DIR:
        os.makedirs(EXPORT_DIR, exist_ok=True)
    for name in STEPS:
        entry = {"step": name, "ok": False}
        started = time.time()
        try:
            entry["detail"] = HANDLERS[name]()
            entry["ok"] = True
        except Exception as error:
            entry["error"] = text(error)
            entry["traceback"] = traceback.format_exc()
        entry["seconds"] = round(time.time() - started, 1)
        out["steps"].append(entry)
        unreal.log(f"[metahuman_head] {name}: {'ok' if entry['ok'] else 'FAILED'} {entry.get('detail', entry.get('error', ''))}")
        if not entry["ok"]:
            break
    out["ok"] = all(s["ok"] for s in out["steps"]) and len(out["steps"]) == len(STEPS)
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
