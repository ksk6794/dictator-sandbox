"""The rest of L3 (decisions 164 to 169): the films for the owner, each of two halves. The left half is the files as they are (L3's
switches at 0: the scenario without its console events), the right half the same scenario with the palms on (the scenario's own
console events, or tune_b). Writes the stripped scenarios and the spec for make_pairs.py.

python -I docs/recon/living/make_l3r_films.py
python -I docs/recon/living/make_pairs.py Saved/Recon/living/l3r/pairs.json
powershell -ExecutionPolicy Bypass -File Tools/film.ps1 -Films Saved/Recon/living/l3r/pairs.films.json
python -I docs/recon/living/make_pairs.py Saved/Recon/living/l3r/pairs.json join
"""
import json
import os

HERE = os.path.join('Saved', 'Recon', 'living', 'l3r')
FILES = os.path.join(HERE, 'files')
os.makedirs(FILES, exist_ok=True)

BEHIND = '70,-110,170;0,0,145'
LYING_SIDE = '150,60,90;0,0,15'
KNOCKED = '200,-60,120;0,-50,15'
# name, scenario, around, span, camera, tune of the right half (none: the scenario's own switches)
PAIRS = [
    ('l3r_nape', 'palm_nape_holds', 3.0, 3.3, BEHIND, None),
    ('l3r_thigh', 'palm_cover_leg_lying', 4.9, 3.4, '170,-60,90;5,-100,20', None),
    ('l3r_head_cover', 'palm_cover_head_lying', 0.9, 3.6, LYING_SIDE, None),
    ('l3r_face_belly', 'palm_face_then_belly', 2.9, 4.0, '230,40,125;0,0,100', None),
    ('l3r_kick_belly', 'palm_kick_lying_belly', 4.9, 3.2, KNOCKED, None),
    ('l3r_knock_kick', 'strike_kick_head_knockdown', 3.0, 4.6, KNOCKED, 'behaviour.palm_hold=1,behaviour.knockdown_face=1'),
]
pairs = []
for name, scenario, around, span, camera, tune_b in PAIRS:
    spec = json.load(open(os.path.join('Scenarios', scenario + '.json'), encoding='utf-8'))
    stripped = dict(spec, name=scenario + '_files', events=[e for e in spec['events'] if e.get('type') != 'console'])
    stripped_path = os.path.join(FILES, scenario + '_files.json')
    with open(stripped_path, 'w', encoding='utf-8') as f:
        json.dump(stripped, f, indent=1)
    pair = {'name': name, 'file': stripped_path.replace(os.sep, '/'), 'around': around, 'span': span, 'every': 0.033, 'camera': camera,
            'label_a': 'СЕЙЧАС', 'label_b': 'ПРОБА'}
    if tune_b:
        pair['tune_b'] = tune_b
    else:
        pair['file_b'] = 'Scenarios/' + scenario + '.json'
    pairs.append(pair)
with open(os.path.join(HERE, 'pairs.json'), 'w', encoding='utf-8') as f:
    json.dump({'out': 'Saved/Recon/living/l3r/pairs', 'pairs': pairs}, f, indent=1, ensure_ascii=False)
print(len(pairs), 'pairs')
