# FR-68 put on (decision 163): every scenario and tool that shows the body shows its clothes too, a third mesh after the face
# (Tools/python/metahuman_outfit.py dressed SandboxNPC70 in the wardrobe's garment, metahuman_outfit_color.py made it army olive).
# The clothes follow the body's bones and collide with nothing: every run's hashes stay.
#   python -I docs\recon\body70\uniform_on.py
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FACE = '/Game/MetaHumans/SandboxNPC70/Face/SKM_SandboxNPC70_FaceMesh.SKM_SandboxNPC70_FaceMesh'
CLOTHES = '/Game/MetaHumans/SandboxNPC70/Clothing/SandboxNPC70_Outfits.SandboxNPC70_Outfits'

files = [os.path.join('Scenarios', f) for f in sorted(os.listdir(os.path.join(REPO, 'Scenarios'))) if f.endswith('.json')]
files += ['Tools/walk_room.json', 'Tools/surface-friction.ps1']
changed = 0
for path in files:
    full = os.path.join(REPO, path)
    raw = open(full, 'rb').read()
    bom = raw.startswith(b'\xef\xbb\xbf')
    text = raw.decode('utf-8-sig')
    if FACE not in text or CLOTHES in text:
        continue
    if path.endswith('.ps1'):
        new = text.replace("'%s'" % FACE, "'%s', '%s'" % (FACE, CLOTHES))
    else:
        new = text.replace('"%s"' % FACE, '"%s", "%s"' % (FACE, CLOTHES))
    assert new != text, path
    open(full, 'wb').write((b'\xef\xbb\xbf' if bom else b'') + new.encode('utf-8'))
    changed += 1
# The assets a process keeps between jobs (SP-6): the clothes beside the body and the face.
path = os.path.join(REPO, 'Tools', 'batch_keep.json')
text = open(path, encoding='utf-8-sig').read()
if CLOTHES not in text:
    assert text.count('"%s"' % FACE) == 1
    text = text.replace('"%s"' % FACE, '"%s",\n    "%s"' % (FACE, CLOTHES))
    open(path, 'w', encoding='utf-8').write(text)
    changed += 1
print('the clothes in', changed, 'files')
