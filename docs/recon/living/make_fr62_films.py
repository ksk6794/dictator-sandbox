"""FR-62 (decisions 141, 171): the films for the owner, each of two halves: the files as they are on the left (fall_hurt 0: the
scenario without its console events), the scenario with its switches on the right. Writes the stripped scenarios and the spec for
make_pairs.py.

python -I docs/recon/living/make_fr62_films.py
python -I docs/recon/living/make_pairs.py Saved/Recon/living/fr62/pairs.json
powershell -ExecutionPolicy Bypass -File Tools/film.ps1 -Films Saved/Recon/living/fr62/pairs.films.json
python -I docs/recon/living/make_pairs.py Saved/Recon/living/fr62/pairs.json join
"""
import json
import os

HERE = os.path.join('Saved', 'Recon', 'living', 'fr62')
FILES = os.path.join(HERE, 'files')
os.makedirs(FILES, exist_ok=True)
# name, scenario, around, span, camera (L1's cameras at the wall)
PAIRS = [
    ('fr62_wall_back', 'fall_hurt_wall_back', 2.9, 4.5, '150,-140,130;-170,-205,75'),
    ('fr62_wall_forward', 'fall_hurt_wall_forward', 2.9, 4.5, '-130,150,130;180,205,75'),
    ('fr62_wall_side', 'fall_hurt_wall_side', 2.9, 4.5, '-60,-60,150;-240,-190,20'),
    ('fr62_open_back', 'fall_hurt_open_back', 2.9, 4.5, '190,-120,120;0,-190,15'),
]
pairs = []
for name, scenario, around, span, camera in PAIRS:
    spec = json.load(open(os.path.join('Scenarios', scenario + '.json'), encoding='utf-8-sig'))
    stripped = dict(spec, name=scenario + '_files', events=[e for e in spec['events'] if e.get('type') != 'console'])
    path = os.path.join(FILES, scenario + '_files.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(stripped, f, indent=1)
    pairs.append({'name': name, 'file': path.replace(os.sep, '/'), 'file_b': 'Scenarios/' + scenario + '.json', 'around': around, 'span': span,
                  'every': 0.033, 'camera': camera, 'label_a': 'СЕЙЧАС', 'label_b': 'ПРОБА', 'crop': '960:720:160:0'})
with open(os.path.join(HERE, 'pairs.json'), 'w', encoding='utf-8') as f:
    json.dump({'out': 'Saved/Recon/living/fr62/pairs', 'pairs': pairs}, f, indent=1, ensure_ascii=False)
print(len(pairs), 'pairs')
