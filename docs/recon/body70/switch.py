# The new body of FR-66 (decisions 154 to 156) as the default: every edit of the switch in one place (docs/recon/body70_plan.md).
#   python -I docs\recon\body70\switch.py          makes the edits in the working tree
#   then: Tools\gen-assets.ps1, Tools\build.ps1, Tools\test.ps1, Tools\suite.ps1 -Baseline d152_settle, the tables, a new baseline.
#   Back: git revert of the switch's commit, then Tools\gen-assets.ps1 (or before a commit: git checkout Specs Scenarios Tools
#   Config Source, and delete Specs\physics\npc_body_old.json).
# What it changes:
#   1. Specs\physics\npc_body.json becomes the new body's spec (npc_body70.json's bodies, its mesh and template); today's is kept
#      as npc_body_old.json (PA_SandboxNPCOld), with npc_body_neck, _palm and _toes, which stay on today's MetaHuman.
#   2. Every scenario, Tools\batch_keep.json, Tools\walk_room.json, Tools\surface-friction.ps1 and the finger rig's test name the
#      new MetaHuman's meshes (SandboxNPC70) in place of SandboxNPC's.
#   3. Config\Tuning\body.json: the values that stand for a length of the body, each scaled by that length, and every joint's
#      muscle scaled by size (decision 156; the list below, with the old value beside each for a check).
import json
import os
import re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OLD_BODY = '/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh'
OLD_FACE = '/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh'
NEW_BODY = '/Game/MetaHumans/SandboxNPC70/Body/SKM_SandboxNPC70_BodyMesh.SKM_SandboxNPC70_BodyMesh'
NEW_FACE = '/Game/MetaHumans/SandboxNPC70/Face/SKM_SandboxNPC70_FaceMesh.SKM_SandboxNPC70_FaceMesh'

# name: (today's value, the new body's): tuning70.py.
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tuning70 import TUNING


def read(path):
    raw = open(os.path.join(REPO, path), 'rb').read()
    return raw.startswith(b'\xef\xbb\xbf'), raw.decode('utf-8-sig')


def write(path, bom, text):
    open(os.path.join(REPO, path), 'wb').write((b'\xef\xbb\xbf' if bom else b'') + text.encode('utf-8'))


# 1. the specs
bom, old_spec = read('Specs/physics/npc_body.json')
bom70, new_spec = read('Specs/physics/npc_body70.json')
kept = old_spec.replace('"name": "npc_body"', '"name": "npc_body_old"', 1).replace(
    '"output": "/Game/Generated/Physics/PA_SandboxNPC"', '"output": "/Game/Generated/Physics/PA_SandboxNPCOld"', 1)
assert kept.count('npc_body_old') == 1 and kept.count('PA_SandboxNPCOld') == 1
write('Specs/physics/npc_body_old.json', bom, kept)
made = new_spec.replace('"name": "npc_body70"', '"name": "npc_body"', 1).replace(
    '"output": "/Game/Generated/Physics/PA_SandboxNPC70"', '"output": "/Game/Generated/Physics/PA_SandboxNPC"', 1)
assert '"name": "npc_body"' in made and 'PA_SandboxNPC"' in made
write('Specs/physics/npc_body.json', bom, made)
os.remove(os.path.join(REPO, 'Specs', 'physics', 'npc_body70.json'))

# 2. the meshes
files = [os.path.join('Scenarios', f) for f in sorted(os.listdir(os.path.join(REPO, 'Scenarios'))) if f.endswith('.json')]
files += ['Tools/batch_keep.json', 'Tools/walk_room.json', 'Tools/surface-friction.ps1',
          'Source/SandboxBody/Private/Tests/FingerRigTests.cpp']
changed = 0
for path in files:
    bom, text = read(path)
    if OLD_BODY not in text and OLD_FACE not in text:
        continue
    write(path, bom, text.replace(OLD_BODY, NEW_BODY).replace(OLD_FACE, NEW_FACE))
    changed += 1

# 3. the tuning: each name's value replaced where its file has it, as written ("name": value), checked against today's; a name
# that begins with "poses." is in poses.json (whose root object is "poses"), every other in body.json.
texts = {path: read(path) for path in ('Config/Tuning/body.json', 'Config/Tuning/poses.json')}
for name, (before, after) in TUNING.items():
    path = 'Config/Tuning/poses.json' if name.startswith('poses.') else 'Config/Tuning/body.json'
    bom, text = texts[path]
    *groups, key = name.split('.')
    # The key's line under its groups: found by walking the groups' braces in order.
    position = 0
    for group in groups:
        match = re.compile(r'"%s"\s*:\s*\{' % re.escape(group)).search(text, position)
        assert match, name
        position = match.end()
    match = re.compile(r'("%s"\s*:\s*)(-?[0-9.]+)' % re.escape(key)).search(text, position)
    assert match and float(match.group(2)) == before, (name, match and match.group(2))
    texts[path] = (bom, text[:match.start(2)] + ('%g' % after) + text[match.end(2):])
for path, (bom, text) in texts.items():
    write(path, bom, text)
print('specs switched; %d files name the new meshes; %d tuning values' % (changed, len(TUNING)))
