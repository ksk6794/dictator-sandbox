# The seventh window, L4: every blow of a sweep's runs with the struck body's travel in the 0.2 s after it (control.blows), a line a
# run, setting beside setting; and whether the run passed.
#   python -I docs\recon\w7\blows_read.py <sweep name>
import glob, json, os, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
runs = os.path.join(REPO, 'Saved', 'Sweeps', sys.argv[1], 'runs')
sets = sorted(os.listdir(runs))
names = sorted({os.path.basename(os.path.dirname(p)) for p in glob.glob(os.path.join(runs, '*', '*', 'metrics.json'))})
for name in names:
    cells = []
    for each in sets:
        path = os.path.join(runs, each, name, 'metrics.json')
        if not os.path.exists(path):
            cells.append('-')
            continue
        m = json.load(open(path, encoding='utf-8-sig'))
        blows = [b for b in (m.get('control') or {}).get('blows') or [] if b.get('state') == 'get_up']
        text = ', '.join('%s %.0f %.1f cm' % (b['body'], b['impulse_ns'], b['travel_cm']) for b in blows[:3]) or 'no blow rising'
        cells.append(('' if m.get('pass') else 'FAIL ') + text)
    print('%-34s | %s' % (name, ' | '.join('%-40s' % c for c in cells)))
