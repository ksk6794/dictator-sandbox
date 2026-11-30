# The films of FR-66 for the owner (docs/recon/body70_plan.md, step 6): L1's and L2's key scenes, today's body on the left
# (NOW) and the new one on the right (TRIAL), the same blow, camera and times. Written after the switch: the scenario files name
# the new body; the left half is a copy that names today's MetaHuman, its physics asset PA_SandboxNPCOld and today's values of
# the tuning the switch changed (docs/recon/body70/switch.py, TUNING).
#   python -I docs\recon\body70\make_films70.py          writes Saved\Recon\body70\films\pairs.json and the left halves' files
#   python -I docs\recon\living\make_pairs.py Saved\Recon\body70\films\pairs.json
#   powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Films Saved\Recon\body70\films\pairs.films.json
#   python -I docs\recon\living\make_pairs.py Saved\Recon\body70\films\pairs.json join
import json
import os
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'body70', 'films')
NEW_BODY = '/Game/MetaHumans/SandboxNPC70/Body/SKM_SandboxNPC70_BodyMesh.SKM_SandboxNPC70_BodyMesh'
NEW_FACE = '/Game/MetaHumans/SandboxNPC70/Face/SKM_SandboxNPC70_FaceMesh.SKM_SandboxNPC70_FaceMesh'
OLD_BODY = '/Game/MetaHumans/SandboxNPC/Body/SKM_SandboxNPC_BodyMesh.SKM_SandboxNPC_BodyMesh'
OLD_FACE = '/Game/MetaHumans/SandboxNPC/Face/SKM_SandboxNPC_FaceMesh.SKM_SandboxNPC_FaceMesh'
# Cameras from the body's left (+x), aimed where the bodies are at the moment asked about (read from the runs' trace.json):
# pushed bodies go along -y; a body knocked onto its back lies from y -156 (pelvis) to -220 (head), one on its chest about +215.
STAND = '300,-30,115;0,-30,95'
BACK = '240,-185,125;8,-185,15'
CHEST = '240,215,125;10,215,15'
FALL = '340,-90,120;0,-90,60'
RISE = '300,-110,120;-8,-110,70'
# name, scenario, camera, around, span: the moment each question is about.
FILMS = [
    ('f1_breath_back', 'breath_lying', BACK, 9.5, 5.0),
    ('f2_breath_chest', 'breath_lying_front', CHEST, 9.5, 5.0),
    ('f3_chest_30', 'legs_chest_30_steps', STAND, 4.2, 3.0),
    ('f4_chest_80', 'legs_chest_80_stays', STAND, 4.5, 3.6),
    ('f5_back_40', 'legs_back_40_steps', '300,20,115;0,20,95', 4.3, 3.2),
    ('f6_two_blows', 'legs_two_chest_stands', STAND, 4.5, 3.6),
    ('f7_thigh_60', 'legs_thigh_front_60_follows', STAND, 4.3, 3.2),
    ('f8_knockdown', 'hit_chest_200_falls', FALL, 4.5, 3.6),
    ('f9_getup', 'getup_back', RISE, 5.0, 8.0),
]


TUNE_FILE = os.path.join(REPO, 'Saved', 'Recon', 'body70', 'tune_final.txt')
os.makedirs(OUT, exist_ok=True)
pairs = []
# Before the switch (the files name today's body): the right half is a copy that names the new MetaHuman and PA_SandboxNPC70,
# with the new body's values of the tuning (Saved\Reconody70	une_final.txt, the same as tuning70.py).
tune_b = open(TUNE_FILE, encoding='utf-8').read().strip()
for name, scenario, camera, around, span in FILMS:
    raw = open(os.path.join(REPO, 'Scenarios', scenario + '.json'), 'rb').read().decode('utf-8-sig')
    assert OLD_BODY in raw, scenario
    right = raw.replace(OLD_BODY, NEW_BODY).replace(OLD_FACE, NEW_FACE).replace(
        'PA_SandboxNPC.PA_SandboxNPC"', 'PA_SandboxNPC70.PA_SandboxNPC70"')
    right_file = os.path.join(OUT, scenario + '_trial.json')
    open(right_file, 'w', encoding='utf-8').write(right)
    pairs.append({'name': name, 'file': os.path.join('Scenarios', scenario + '.json'), 'file_b': right_file, 'camera': camera,
                  'around': around, 'span': span, 'every': 0.033, 'tune_b': tune_b, 'label_a': 'СЕЙЧАС', 'label_b': 'ПРОБА'})
json.dump({'out': 'Saved/Recon/body70/films/mp4', 'pairs': pairs}, open(os.path.join(OUT, 'pairs.json'), 'w', encoding='utf-8'),
          indent=1, ensure_ascii=False)
print('pairs', len(pairs), '->', os.path.join(OUT, 'pairs.json'))
