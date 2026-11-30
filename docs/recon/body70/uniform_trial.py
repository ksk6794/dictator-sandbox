# FR-68's trial: copies of scenarios with the dressed MetaHuman (SandboxNPC70U: its body mesh, cut under the clothes, its face
# and its clothes as a third mesh that follows the body), the physics asset the same. Nothing in the repository changes.
#   python -I docs\recon\body70\uniform_trial.py <out dir> <scenario> [...]
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
BODY = '/Game/MetaHumans/SandboxNPC70/Body/SKM_SandboxNPC70_BodyMesh.SKM_SandboxNPC70_BodyMesh'
FACE = '/Game/MetaHumans/SandboxNPC70/Face/SKM_SandboxNPC70_FaceMesh.SKM_SandboxNPC70_FaceMesh'
U_BODY = '/Game/MetaHumans/SandboxNPC70U/Body/SKM_SandboxNPC70U_BodyMesh.SKM_SandboxNPC70U_BodyMesh'
U_FACE = '/Game/MetaHumans/SandboxNPC70U/Face/SKM_SandboxNPC70U_FaceMesh.SKM_SandboxNPC70U_FaceMesh'
U_CLOTHES = '/Game/MetaHumans/SandboxNPC70U/Clothing/SandboxNPC70U_Outfits.SandboxNPC70U_Outfits'
out = os.path.abspath(sys.argv[1])
os.makedirs(out, exist_ok=True)
for name in sys.argv[2:]:
    text = open(os.path.join(REPO, 'Scenarios', name + '.json'), encoding='utf-8-sig').read()
    assert text.count(BODY) == 1 and text.count(FACE) == 1, name
    text = text.replace(BODY, U_BODY).replace('"' + FACE + '"', '"' + U_FACE + '", "' + U_CLOTHES + '"')
    text = text.replace('"name": "%s"' % name, '"name": "%s_uniform"' % name, 1)
    open(os.path.join(out, name + '_uniform.json'), 'w', encoding='utf-8').write(text)
    print('written', name + '_uniform')
