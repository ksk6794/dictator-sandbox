# The new head (the freelancer's face on the MetaHuman, with hair brows and the wardrobe's hair) as the default: every edit of the
# switch in one place, by the owner's yes on the films of 2 December 2026 (Saved\Films\head_owner_v5).
#   python -I docs\recon\head\switch.py          makes the edits in the working tree
#   then: Tools\build.ps1, Tools\test.ps1, Tools\suite.ps1 -Baseline <before> (every scenario's bodies hash as before, the
#   bones hash of the meshes moved: the face is another mesh), a new baseline.
#   Back: git revert of the switch's commit.
# What it changes:
#   1. Every scenario, Tools\walk_room.json, Tools\batch_keep.json, Tools\surface-friction.ps1 and the finger rig's test name the
#      copy SandboxNPC70W's body, face and clothes in place of SandboxNPC70's.
#   2. Every body that wears the face wears its grooms too (attached_grooms: the brows Eyebrows_M_Fine and the hair
#      Hair_S_HairLoss, each with the material instances its build made and Tools\metahuman-outfit.ps1 -ColorOnly coloured).
#   3. Tools\common.ps1: SANDBOX_NPC takes a scenario's grooms off before it puts its own character's on, and takes either
#      MetaHuman's clothes off.
#   4. Tools\metahuman-outfit.ps1 and Tools\python\metahuman_outfit.py: the copy is the default character (dressed only when asked
#      by name, -DressDefault).
# Not changed: Specs\physics\npc_body.json still makes PA_SandboxNPC on SandboxNPC70's body, whose bones the copy's share (the
# suite on the copy's meshes gave every bodies hash as before).
import os
import re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OLD = 'SandboxNPC70'
NEW = 'SandboxNPC70W'
PAIRS = [
    (f'/Game/MetaHumans/{OLD}/Body/SKM_{OLD}_BodyMesh.SKM_{OLD}_BodyMesh', f'/Game/MetaHumans/{NEW}/Body/SKM_{NEW}_BodyMesh.SKM_{NEW}_BodyMesh'),
    (f'/Game/MetaHumans/{OLD}/Face/SKM_{OLD}_FaceMesh.SKM_{OLD}_FaceMesh', f'/Game/MetaHumans/{NEW}/Face/SKM_{NEW}_FaceMesh.SKM_{NEW}_FaceMesh'),
    (f'/Game/MetaHumans/{OLD}/Clothing/{OLD}_Outfits.{OLD}_Outfits', f'/Game/MetaHumans/{NEW}/Clothing/{NEW}_Outfits.{NEW}_Outfits'),
]
FACE = PAIRS[1][1]


def asset(name):
    return f'/Game/MetaHumans/{NEW}/Grooms/{name}.{name}'


GROOMS = [
    (asset('Eyebrows_M_Fine_Binding'), [asset('MI_WI_Eyebrows_M_Fine_Hair'), asset('MI_WI_Eyebrows_M_Fine_Facial_Hair')]),
    (asset('Hair_S_HairLoss_Binding'), [asset('MI_WI_Hair_S_HairLoss_Hair')]),
]
for binding, materials in GROOMS:
    for path in [binding] + materials:
        package = path.split('.')[0].replace('/Game/', 'Content/') + '.uasset'
        assert os.path.isfile(os.path.join(REPO, package)), package


def read(path):
    raw = open(os.path.join(REPO, path), 'rb').read()
    text = raw.decode('utf-8-sig')
    return raw.startswith(b'\xef\xbb\xbf'), ('\r\n' if '\r\n' in text else '\n'), text.replace('\r\n', '\n')


def write(path, bom, nl, text):
    open(os.path.join(REPO, path), 'wb').write((b'\xef\xbb\xbf' if bom else b'') + text.replace('\n', nl).encode('utf-8'))


def grooms_json(indent):
    inner = indent + '  '
    rows = [f'{inner}{{"binding": "{b}", "materials": [{", ".join(chr(34) + m + chr(34) for m in ms)}]}}' for b, ms in GROOMS]
    return f'{indent}"attached_grooms": [\n' + ',\n'.join(rows) + f'\n{indent}],\n'


# 1 and 2: the JSON files
files = [os.path.join('Scenarios', f) for f in sorted(os.listdir(os.path.join(REPO, 'Scenarios'))) if f.endswith('.json')]
files += ['Tools/walk_room.json']
done = 0
for path in files:
    bom, nl, text = read(path)
    if PAIRS[1][0] not in text:
        continue
    for old, new in PAIRS:
        text = text.replace(old, new)
    assert '"attached_grooms"' not in text, path
    count = 0

    def put(match):
        global count
        count += 1
        return grooms_json(match.group(1)) + match.group(0)

    text = re.sub(r'^([ \t]*)"attached_meshes"\s*:\s*\[[^\]]*' + re.escape(FACE), put, text, flags=re.M)
    assert count == text.count(FACE), (path, count)
    write(path, bom, nl, text)
    done += 1
print(f'{done} JSON files')

bom, nl, text = read('Tools/batch_keep.json')
for old, new in PAIRS:
    assert old in text
    text = text.replace(old, new)
keep = ''.join(f'    "{p}",\n' for p in [b for b, _ in GROOMS])
anchor = f'    "{PAIRS[2][1]}"'
assert anchor in text
text = text.replace(anchor, keep + anchor, 1)
write('Tools/batch_keep.json', bom, nl, text)

# the PowerShell scenario of the friction tool and the finger rig's test
bom, nl, text = read('Tools/surface-friction.ps1')
for old, new in PAIRS:
    assert old in text
    text = text.replace(old, new)
ps_grooms = ', '.join("[ordered]@{ binding = '" + b + "'; materials = @(" + ', '.join(f"'{m}'" for m in ms) + ') }' for b, ms in GROOMS)
anchor = '        attached_meshes = @('
assert text.count(anchor) == 1
text = text.replace(anchor, f'        attached_grooms = @({ps_grooms})\n' + anchor, 1)
write('Tools/surface-friction.ps1', bom, nl, text)

path = 'Source/SandboxBody/Private/Tests/FingerRigTests.cpp'
bom, nl, text = read(path)
assert PAIRS[0][0] in text
write(path, bom, nl, text.replace(PAIRS[0][0], PAIRS[0][1]))

# 3. common.ps1
path = 'Tools/common.ps1'
bom, nl, text = read(path)
a = """            $scenarioText = $scenarioText -creplace ',\\s*"/Game/MetaHumans/SandboxNPC70/Clothing/[^"]*"', ''
"""
b = """            $scenarioText = $scenarioText -creplace ',\\s*"/Game/MetaHumans/SandboxNPC70W?/Clothing/[^"]*"', ''
            # and the default's grooms (the head switch): its own go on below
            $scenarioText = $scenarioText -creplace '"attached_grooms"\\s*:\\s*\\[(?:[^\\[\\]]|\\[[^\\[\\]]*\\])*\\]\\s*,\\s*', ''
"""
assert text.count(a) == 1
text = text.replace(a, b)
a = "    # SANDBOX_NPC=SandboxNPC, SANDBOX_PHYSICS_ASSET=PA_SandboxNPCOld and -Tune of docs/recon/body70/tuning70.py --old.\n"
b = a + "    # The face before the head's switch (docs/recon/head/switch.py): SANDBOX_NPC=SandboxNPC70 SANDBOX_PHYSICS_ASSET=PA_SandboxNPC.\n"
assert text.count(a) == 1
text = text.replace(a, b)
write(path, bom, nl, text)

# 4. the default character for the wardrobe's tool
path = 'Tools/metahuman-outfit.ps1'
bom, nl, text = read(path)
for a, b in [("    [string]$Name = 'SandboxNPC70',", "    [string]$Name = 'SandboxNPC70W',"),
             ("#   ... -Name SandboxNPC70 -ColorOnly ", "#   ... -Name SandboxNPC70W -ColorOnly")]:
    assert text.count(a) == 1, a
    text = text.replace(a, b)
write(path, bom, nl, text)
path = 'Tools/python/metahuman_outfit.py'
bom, nl, text = read(path)
a = 'NAME in ("SandboxNPC", "SandboxNPC70")'
assert text.count(a) == 1
write(path, bom, nl, text.replace(a, 'NAME in ("SandboxNPC", "SandboxNPC70", "SandboxNPC70W")'))
print('switch made')
