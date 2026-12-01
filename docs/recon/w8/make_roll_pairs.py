"""Two film pairs of the staged roll (decision 193): Tools/film-pair.ps1 once per pair, then the page."""
import os
import subprocess

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
SETS = os.path.join(REPO, 'docs', 'recon', 'w8', 'front_sets.txt')

BACK = 'getup.roll_staged=1,getup.roll_s=4.5'
with open(SETS, encoding='utf-8') as f:
    FRONT = [l for l in f.read().splitlines() if l.strip()][0].lstrip('|')

PAIRS = [
    ('getup_roll_left_back', BACK, 'w8_pair_back'),
    ('getup_roll_right_front', FRONT, 'w8_pair_front'),
]


def main():
    for name, tune, tag in PAIRS:
        cmd = ['powershell', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(REPO, 'Tools', 'film-pair.ps1'), '-Name', name, '-Around', '1.9',
               '-Span', '6.5', '-TuneB', tune, '-LabelA', 'СЕЙЧАС', '-LabelB', 'ПРОБА', '-Camera', '170,-200,200;0,40,10', '-Tag', tag]
        out = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True, encoding='utf-8', errors='replace')
        line = [l for l in out.stdout.splitlines() if l.startswith('FILM PAIR')]
        print(name, line[-1] if line else out.stdout[-400:])


if __name__ == '__main__':
    main()
