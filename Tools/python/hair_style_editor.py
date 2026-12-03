"""The editor's half of Tools/hair-style.ps1 (decision 277): a groom's strands and its face's surface out to files, or a
styled copy of the groom made from a strands file, with its binding to the face. Run by the editor with
-ExecutePythonScript; USandboxGroomStrands (Source/SandboxEditor) does the work on the strands.
  SANDBOX_STYLE_STEP     export or import
  SANDBOX_STYLE_GROOM    the groom styled, e.g. /Game/MetaHumans/SandboxNPC70W/Grooms/Hair_S_HairLoss (left as it is)
  SANDBOX_STYLE_FACE     the face mesh it lies on and is bound to
  SANDBOX_STYLE_STYLED   the styled copy, e.g. /Game/MetaHumans/SandboxNPC70W/Grooms/Hair_S_HairLoss_Combed; its binding is
                         <styled>_Binding
  SANDBOX_STYLE_DIR      the folder of the files: original.sgs and face.sms written by export, styled.sgs read by import
  SANDBOX_RESULT         the result JSON
The copy and its binding are made at the first import and kept; every import replaces the copy's strands (a strand's donor is
a strand of the groom) and points the binding at it again."""

import json
import os
import traceback

import unreal

STEP = os.environ.get("SANDBOX_STYLE_STEP", "")
GROOM = os.environ.get("SANDBOX_STYLE_GROOM", "")
FACE = os.environ.get("SANDBOX_STYLE_FACE", "")
STYLED = os.environ.get("SANDBOX_STYLE_STYLED", "")
FOLDER = os.environ.get("SANDBOX_STYLE_DIR", "")
RESULT_PATH = os.environ.get("SANDBOX_RESULT", "")
EAL = unreal.EditorAssetLibrary
LIB = unreal.SandboxGroomStrands
out = {"ok": False, "step": STEP}

try:
    groom = unreal.load_asset(GROOM)
    face = unreal.load_asset(FACE)
    if not isinstance(groom, unreal.GroomAsset):
        raise RuntimeError(f"{GROOM} is not a groom")
    if not isinstance(face, unreal.SkeletalMesh):
        raise RuntimeError(f"{FACE} is not a skeletal mesh")
    if STEP == "export":
        for what, error in (("strands", LIB.export_strands(groom, os.path.join(FOLDER, "original.sgs"))),
                            ("surface", LIB.export_mesh_surface(face, 0, os.path.join(FOLDER, "face.sms")))):
            if error:
                raise RuntimeError(f"{what}: {error}")
    elif STEP == "import":
        styled_file = os.path.join(FOLDER, "styled.sgs")
        if not os.path.isfile(styled_file):
            raise RuntimeError(f"no {styled_file}")
        binding_path = f"{STYLED}_Binding"
        # The copy and its binding are made once and kept: an asset the editor deletes stays on the disk (its delete takes the
        # package out of memory only) and keeps its name taken, so that one made again is named <name>1, 2... or not made
        # (3 December 2026). The copy's strands are replaced by the file's every time, their donors the groom's own.
        copy = unreal.load_asset(STYLED) if EAL.does_asset_exist(STYLED) else EAL.duplicate_asset(GROOM, STYLED)
        if not isinstance(copy, unreal.GroomAsset) or copy.get_path_name().split(".")[0] != STYLED:
            raise RuntimeError(f"the copy {STYLED} was not made: {copy.get_path_name() if copy else None}")
        error = LIB.replace_strands(copy, groom, styled_file)
        if error:
            raise RuntimeError(f"replace: {error}")
        if not EAL.save_loaded_asset(copy, only_if_is_dirty=False):
            raise RuntimeError(f"cannot save {STYLED}")
        info = copy.get_editor_property("hair_groups_info")
        out["groups"] = [{"curves": g.get_editor_property("num_curves"), "points": g.get_editor_property("num_curve_vertices")} for g in info]
        # as the groom's own binding: no source mesh (the strands already lie on this face), 100 points
        if EAL.does_asset_exist(binding_path):
            binding = unreal.load_asset(binding_path)
            binding.set_editor_property("groom", copy)
            binding.set_editor_property("target_skeletal_mesh", face)
        else:
            binding = unreal.GroomLibrary.create_new_groom_binding_asset_with_path(binding_path, copy, face, 100)
        if not isinstance(binding, unreal.GroomBindingAsset) or binding.get_path_name().split(".")[0] != binding_path:
            raise RuntimeError(f"the binding was not made at {binding_path}: {binding.get_path_name() if binding else None}")
        if not EAL.save_loaded_asset(binding, only_if_is_dirty=False):
            raise RuntimeError(f"cannot save {binding_path}")
        out["groom"] = copy.get_path_name()
        out["binding"] = binding.get_path_name()
    else:
        raise RuntimeError(f"unknown step '{STEP}'")
    out["ok"] = True
except Exception:
    out["error"] = traceback.format_exc()
finally:
    if RESULT_PATH:
        with open(RESULT_PATH, "w", encoding="utf-8") as handle:
            json.dump(out, handle, indent=2)
    unreal.SystemLibrary.quit_editor()
