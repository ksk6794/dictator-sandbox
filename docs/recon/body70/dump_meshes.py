# Writes what a MetaHuman's body is made of, for measure_body.py: the body and face meshes' vertices (LOD 0, the mesh's space,
# the floor at z = 0, facing +y) and the character's own measurements from its parametric body (each constraint's value).
# Run by the editor's Python commandlet (FR-66, docs/recon/body70_plan.md):
#   set SANDBOX_MH_NAME=SandboxNPC
#   UnrealEditor-Cmd.exe <project> -run=pythonscript -script="<this file>" -nohmd -DisablePlugins=OpenXR -unattended
# Writes Saved\Recon\body70\mesh_<name>.json. The bones' reference pose is not readable from Python (the skeleton asset is shared);
# Tools\gen-assets.ps1 -DumpBones writes it.
import json
import os

import unreal

NAME = os.environ.get('SANDBOX_MH_NAME', 'SandboxNPC')
CHARACTER = os.environ.get('SANDBOX_MH_CHARACTER', '/Game/Characters/MetaHumans/%s.%s' % (NAME, NAME))
out = {'name': NAME}
sub_class = unreal.MetaHumanCharacterEditorSubsystem
for part, path in (('body', '/Game/MetaHumans/%s/Body/SKM_%s_BodyMesh' % (NAME, NAME)),
                   ('face', '/Game/MetaHumans/%s/Face/SKM_%s_FaceMesh' % (NAME, NAME))):
    mesh = unreal.load_asset(path)
    if mesh is None:
        out[part + '_error'] = 'cannot load ' + path
        continue
    vertices, triangles = sub_class.get_mesh_data_for_conforming(mesh)
    out[part] = [[round(v.x, 3), round(v.y, 3), round(v.z, 3)] for v in vertices]
    out[part + '_triangles'] = list(triangles)

character = unreal.load_asset(CHARACTER)
if character is None:
    out['constraints_error'] = 'cannot load ' + CHARACTER
else:
    editor = unreal.get_editor_subsystem(sub_class)
    if editor.try_add_object_to_edit(character):
        try:
            out['fixed_body_type'] = bool(character.get_editor_property('fixed_body_type'))
            out['constraints'] = {str(c.name): round(c.target_measurement, 2) for c in editor.get_body_constraints(character)}
        finally:
            editor.remove_object_to_edit(character)
    else:
        out['constraints_error'] = 'cannot open the character for editing'

target = os.path.join(unreal.Paths.project_saved_dir(), 'Recon', 'body70', 'mesh_%s.json' % NAME)
os.makedirs(os.path.dirname(target), exist_ok=True)
with open(target, 'w') as handle:
    json.dump(out, handle)
unreal.log('[dump_meshes] written ' + target)
