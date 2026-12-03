"""Creates, rigs and assembles a MetaHuman from the command line (run by Tools/metahuman.ps1).

Steps (create, preset, rig and textures are skipped when their result exists; the others run every time):
  create    make the MetaHumanCharacter asset (no network)
  preset    make it instead as a copy of one of the engine's preset characters (SANDBOX_MH_PRESET; no network)
  skin      set fields of the skin's settings (SANDBOX_MH_SKIN, "BodyTextureIndex=3"; the textures are made again by the
            'textures' step) and write the settings to the result (no network)
  bare      take every wardrobe item off (clothes, hair, brows: every slot but the character's own), as SandboxNPC has
            none; an outfit also cuts the body mesh away under it (no network)
  body      set the parametric body's measurements (SANDBOX_MH_BODY) and commit them (no network); writes what the
            model measures afterwards to the result, every time it runs
  unrig     remove the rig, so that the next 'rig' rigs again: a body changed after its rig is not what the build
            assembles until it is rigged again (no network)
  rig       cloud auto-rig (needs an Epic sign-in; the first run opens a browser)
  textures  download the source textures from the cloud
  build     assemble with the UE Optimized pipeline into /Game/MetaHumans/<name>
  inspect   list what the build produced

Inputs come from environment variables set by the wrapper script:
  SANDBOX_RESULT      path of the result JSON (always written, also on failure)
  SANDBOX_MH_NAME     character name
  SANDBOX_MH_STEPS    comma-separated steps
  SANDBOX_MH_QUALITY  assembly quality level name (see result["quality_levels"])
  SANDBOX_MH_PRESET   the preset for the 'preset' step, e.g. Walter (/MetaHumanCharacter/Optional/Presets/<name>)
  SANDBOX_MH_SKIN     for the 'skin' step: fields of the skin's settings, "BodyTextureIndex=3"
  SANDBOX_MH_BODY     for the 'body' step: the model's measurement names to values, "Height=168,Waist=90" or JSON;
                      a name given is made active with that target, every other is let go (the model fits it)
"""

import json
import os
import time
import traceback

import unreal

NAME = os.environ.get("SANDBOX_MH_NAME", "SandboxNPC")
STEPS = [s.strip() for s in os.environ.get("SANDBOX_MH_STEPS", "create,rig,textures,build,inspect").split(",") if s.strip()]
QUALITY = os.environ.get("SANDBOX_MH_QUALITY", "MEDIUM")
PRESET = os.environ.get("SANDBOX_MH_PRESET", "")
BODY = os.environ.get("SANDBOX_MH_BODY", "")
SKIN = os.environ.get("SANDBOX_MH_SKIN", "")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")

CHARACTER_DIR = "/Game/Characters/MetaHumans"
CHARACTER_PATH = f"{CHARACTER_DIR}/{NAME}"
BUILD_ROOT = "/Game/MetaHumans"
COMMON_PATH = f"{BUILD_ROOT}/Common"

result = {
    "ok": False,
    "name": NAME,
    "character_asset": CHARACTER_PATH,
    "build_path": f"{BUILD_ROOT}/{NAME}",
    "steps": [],
}


def enum_names(enum_type):
    return sorted(n for n in dir(enum_type) if n.isupper())


def subsystem():
    return unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)


def load_character():
    character = unreal.load_asset(f"{CHARACTER_PATH}.{NAME}")
    if character is None:
        raise RuntimeError(f"Character asset {CHARACTER_PATH} does not exist; run the 'create' step first")
    return character


def has_textures(character):
    return bool(character.get_editor_property("has_high_resolution_textures"))


class Editing:
    """Registers the character with the MetaHuman subsystem for the duration of a step."""

    def __init__(self, character):
        self.character = character

    def __enter__(self):
        if not subsystem().try_add_object_to_edit(self.character):
            raise RuntimeError("Unable to open the character for editing (is it open in the editor?)")
        return self.character

    def __exit__(self, *exc):
        if subsystem().is_object_added_for_editing(self.character):
            subsystem().remove_object_to_edit(self.character)
        return False


def save(character):
    unreal.EditorAssetLibrary.save_loaded_asset(character, only_if_is_dirty=False)


def step_create():
    if unreal.EditorAssetLibrary.does_asset_exist(CHARACTER_PATH):
        return "already exists"
    character = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name=NAME,
        package_path=CHARACTER_DIR,
        asset_class=unreal.MetaHumanCharacter,
        factory=unreal.new_object(type=unreal.MetaHumanCharacterFactoryNew),
    )
    if character is None:
        raise RuntimeError("create_asset returned nothing")
    save(character)
    return "created"


def step_preset():
    if unreal.EditorAssetLibrary.does_asset_exist(CHARACTER_PATH):
        return "already exists"
    if not PRESET:
        raise RuntimeError("The 'preset' step needs SANDBOX_MH_PRESET (the wrapper's -Preset)")
    source = f"/MetaHumanCharacter/Optional/Presets/{PRESET}"
    if not unreal.EditorAssetLibrary.does_asset_exist(source):
        raise RuntimeError(f"No preset {source}: the engine's option 'MetaHuman Creator Core Data' brings them")
    character = unreal.EditorAssetLibrary.duplicate_asset(source, CHARACTER_PATH)
    if character is None:
        raise RuntimeError(f"Copying {source} to {CHARACTER_PATH} failed")
    save(character)
    result["preset"] = source
    return f"copied from {source}"


def measurements(character):
    return {str(c.name): round(c.target_measurement, 2) for c in subsystem().get_body_constraints(character)}


def step_body():
    if not BODY:
        raise RuntimeError("The 'body' step needs SANDBOX_MH_BODY (the wrapper's -Body)")
    # "Height=168,Across Shoulder=44" (what survives a command line), or JSON.
    if BODY.strip().startswith("{"):
        wanted = json.loads(BODY)
    else:
        wanted = {k.strip(): float(v) for k, v in (pair.split("=") for pair in BODY.split(",") if pair.strip())}
    character = load_character()
    if character.get_editor_property("fixed_body_type"):
        raise RuntimeError("The character has a fixed body type, which takes no measurements")
    with Editing(character):
        result["body_before"] = measurements(character)
        constraints = subsystem().get_body_constraints(character)
        known = {str(c.name) for c in constraints}
        unknown = sorted(set(wanted) - known)
        if unknown:
            raise RuntimeError(f"Unknown measurements {unknown}. Known: {sorted(known)}")
        # An element of an unreal.Array of structs is a copy: change it and put it back.
        for index in range(len(constraints)):
            constraint = constraints[index]
            name = str(constraint.name)
            constraint.is_active = name in wanted
            if name in wanted:
                constraint.target_measurement = float(wanted[name])
            constraints[index] = constraint
        subsystem().set_body_constraints(character, constraints)
        subsystem().commit_body_state(character)
        result["body_wanted"] = wanted
        result["body_after"] = measurements(character)
    save(character)
    off = {name: round(result["body_after"][name] - float(value), 2) for name, value in wanted.items()}
    result["body_off"] = off
    return "measurements set; off by " + ", ".join(f"{k} {v:+.1f}" for k, v in off.items())


def step_bare():
    character = load_character()
    instance = character.get_editor_property("internal_collection").get_editor_property("default_instance")
    taken = []
    for data in instance.get_slot_selection_data():
        selection = data.get_editor_property("selection")
        slot = str(selection.get_editor_property("slot_name"))
        if slot != "Character":
            instance.set_single_slot_selection(slot, unreal.MetaHumanPaletteItemKey())
            taken.append(slot)
    left = [str(d.get_editor_property("selection").get_editor_property("slot_name")) for d in instance.get_slot_selection_data()]
    if any(slot != "Character" for slot in left):
        raise RuntimeError(f"Slots still selected: {left}")
    save(character)
    return "taken off: " + (", ".join(taken) if taken else "nothing")


def step_unrig():
    character = load_character()
    with Editing(character):
        subsystem().remove_face_rig(character)
        still = subsystem().can_build_meta_human(character, False)
    save(character)
    if still:
        raise RuntimeError("The character can still be built after its rig was removed")
    return "rig removed"


def step_skin():
    character = load_character()
    settings = character.get_editor_property("skin_settings")
    skin = settings.get_editor_property("skin")
    result["skin_before"] = {f: str(skin.get_editor_property(f)) for f in ("u", "v", "body_texture_index", "face_texture_index", "roughness")}
    for pair in (p for p in SKIN.split(",") if p.strip()):
        field, value = (s.strip() for s in pair.split("="))
        name = {"BodyTextureIndex": "body_texture_index", "FaceTextureIndex": "face_texture_index"}.get(field, field)
        current = skin.get_editor_property(name)
        skin.set_editor_property(name, type(current)(float(value)) if not isinstance(current, int) else int(value))
    settings.set_editor_property("skin", skin)
    with Editing(character):
        subsystem().commit_skin_settings(character, settings)
    save(character)
    skin = character.get_editor_property("skin_settings").get_editor_property("skin")
    result["skin_after"] = {f: str(skin.get_editor_property(f)) for f in ("u", "v", "body_texture_index", "face_texture_index", "roughness")}
    return "skin: " + json.dumps(result["skin_after"])


def step_rig():
    # The rig state itself is not exposed to scripting. can_build_meta_human() is true only for a
    # character that is both rigged and textured, so it serves as the "nothing left to do" test here
    # and as the combined verification in the build step.
    character = load_character()
    with Editing(character):
        if subsystem().can_build_meta_human(character, False):
            return "already rigged"
        params = unreal.MetaHumanCharacterAutoRiggingRequestParams()
        params.blocking = True
        params.report_progress = False
        params.rig_type = unreal.MetaHumanRigType.JOINTS_ONLY
        subsystem().request_auto_rigging(character, params)
    save(character)
    return "auto-rig requested (verified in the build step)"


def step_textures():
    character = load_character()
    if has_textures(character):
        return "already downloaded"
    with Editing(character):
        params = unreal.MetaHumanCharacterTextureRequestParams()
        params.blocking = True
        params.report_progress = False
        subsystem().request_texture_sources(character, params)
        downloaded = has_textures(character)
    if not downloaded:
        raise RuntimeError("Texture download did not complete. Most likely the Epic sign-in was not finished or the auto-rig failed (see the log).")
    save(character)
    return "downloaded"


def written_since(package, started):
    """Whether the package's file on disk was written at or after the time.time() given: a step that builds or imports is judged
    by what it wrote, not by an asset an earlier run left (audit 9; decision 264)."""
    path = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir() + package[len("/Game/"):] + ".uasset")
    return os.path.exists(path) and os.path.getmtime(path) >= started - 2.0


def built_assets():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([BUILD_ROOT], True)
    by_class = {}
    for asset in registry.get_assets_by_path(BUILD_ROOT, recursive=True):
        by_class.setdefault(str(asset.asset_class_path.asset_name), []).append(str(asset.package_name))
    return by_class


def clear_grooms():
    """The build writes the grooms it uses (a MetaHuman's brows) under <build>/<name>/Grooms and leaves those of builds before:
    the folder is emptied before every build, which writes again all it uses. What a loaded asset holds (the groom of the build
    before, often) is not removed and stays older than the face: Tools/common.ps1 takes only the grooms written with the face.
    (Removing what nothing refers to, after the build, was tried: the registry's referencers missed some.)"""
    folder = f"{BUILD_ROOT}/{NAME}/Grooms"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        return 0
    count = 0
    for asset in unreal.EditorAssetLibrary.list_assets(folder, recursive=True):
        if unreal.EditorAssetLibrary.delete_asset(asset):
            count += 1
        else:
            # held by a loaded asset: the build writes it again if it is still used
            result.setdefault("warnings", []).append(f"build: {asset} not removed before the build")
    return count


def step_build():
    character = load_character()
    quality = getattr(unreal.MetaHumanQualityLevel, QUALITY, None)
    if quality is None:
        raise RuntimeError(f"Unknown quality '{QUALITY}'. Available: {enum_names(unreal.MetaHumanQualityLevel)}")
    reported = None
    # Asked first, so that a character that cannot be built (a failed cloud rig) leaves the build there as it is, its grooms with it
    # (audit 9; decision 264). The grooms' folder is emptied with the character closed, as before: open, it may hold them.
    with Editing(character):
        if not subsystem().can_build_meta_human(character, True):
            raise RuntimeError("The character cannot be assembled: it is not rigged or its textures are missing (see the log)")
    started = time.time()
    cleared = clear_grooms()
    with Editing(character):
        if not subsystem().can_build_meta_human(character, True):
            raise RuntimeError("The character cannot be assembled: it is not rigged or its textures are missing (see the log)")
        params = unreal.MetaHumanCharacterEditorBuildParameters()
        params.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        params.pipeline_quality = quality
        params.absolute_build_path = BUILD_ROOT
        params.common_folder_path = COMMON_PATH
        params.enable_wardrobe_item_validation = False
        try:
            subsystem().build_meta_human(character=character, params=params)
        except Exception as error:
            # The engine raises script errors for Control Rig graph problems inside its own common
            # assets ("Cannot break link ...") even when the log says the assembly succeeded.
            # So the outcome is judged by what was produced, and the message is kept as a warning.
            reported = str(error).strip().splitlines()[0]
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)

    meshes = [m for m in built_assets().get("SkeletalMesh", []) if f"/{NAME}/" in m]
    fresh = [m for m in meshes if written_since(m, started)]
    if not fresh:
        raise RuntimeError(f"Assembly wrote no skeletal mesh under {BUILD_ROOT}/{NAME} ({len(meshes)} of earlier builds there). "
                           f"Engine message: {reported}")
    if reported:
        result.setdefault("warnings", []).append(f"build: {reported}")
    result["groom_assets_cleared"] = cleared
    return f"built with OPTIMIZED / {QUALITY}, {len(meshes)} skeletal mesh(es)" + (f", the grooms' folder emptied first ({cleared})" if cleared else "")


def step_inspect():
    if unreal.EditorAssetLibrary.does_asset_exist(CHARACTER_PATH):
        result["has_textures"] = has_textures(load_character())
    by_class = built_assets()
    result["built_asset_counts"] = {k: len(v) for k, v in sorted(by_class.items())}
    result["skeletal_meshes"] = sorted(by_class.get("SkeletalMesh", []))
    result["physics_assets"] = sorted(by_class.get("PhysicsAsset", []))
    result["blueprints"] = sorted(by_class.get("Blueprint", []))
    return f"{sum(len(v) for v in by_class.values())} assets under {BUILD_ROOT}"


HANDLERS = {
    "create": step_create,
    "preset": step_preset,
    "body": step_body,
    "bare": step_bare,
    "skin": step_skin,
    "unrig": step_unrig,
    "rig": step_rig,
    "textures": step_textures,
    "build": step_build,
    "inspect": step_inspect,
}


def main():
    result["quality_levels"] = enum_names(unreal.MetaHumanQualityLevel)
    result["engine_version"] = unreal.SystemLibrary.get_engine_version()
    all_ok = True
    for name in STEPS:
        entry = {"step": name, "ok": False}
        started = time.time()
        try:
            if name not in HANDLERS:
                raise RuntimeError(f"Unknown step '{name}'. Known: {sorted(HANDLERS)}")
            entry["detail"] = HANDLERS[name]()
            entry["ok"] = True
        except Exception as error:  # report every failure in the result file
            entry["error"] = str(error)
            entry["traceback"] = traceback.format_exc()
            all_ok = False
        entry["seconds"] = round(time.time() - started, 1)
        result["steps"].append(entry)
        unreal.log(f"[metahuman_build] {name}: {'ok' if entry['ok'] else 'FAILED'} {entry.get('detail', entry.get('error', ''))}")
        if not entry["ok"]:
            break
    result["ok"] = all_ok


try:
    main()
except Exception as error:
    result["error"] = str(error)
    result["traceback"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        os.makedirs(os.path.dirname(RESULT_PATH), exist_ok=True)
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(result, handle, indent=2)
