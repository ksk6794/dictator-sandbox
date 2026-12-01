"""Film pairs for decision 194: Tools/film-pair.ps1 once per pair (run with python -X utf8 -I)."""
import os
import subprocess
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))

BACK = 'getup.roll_staged=1,getup.roll_s=4.5,getup.roll_way=2'
CAM = '170,-200,200;0,40,10'

PAIRS = {
    'roll': ('getup_roll_right_front', BACK, 'w8_pair_toback', 1.9, 8.0, 'СЕЙЧАС', 'ПРОБА'),
    'rate05': ('getup_laid_front', 'getup.rate=0.5', 'w8_pair_rate05', 3.4, 7.5, 'СЕЙЧАС 0.75', 'ПРОБА 0.5'),
    'rate04': ('getup_laid_front', 'getup.rate=0.4', 'w8_pair_rate04', 3.4, 8.5, 'СЕЙЧАС 0.75', 'ПРОБА 0.4'),
}


def main():
    for key in (sys.argv[1:] or list(PAIRS)):
        name, tune, tag, around, span, la, lb = PAIRS[key]
        cmd = ['powershell', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(REPO, 'Tools', 'film-pair.ps1'), '-Name', name, '-Around', str(around),
               '-Span', str(span), '-TuneB', tune, '-LabelA', la, '-LabelB', lb, '-Camera', CAM, '-Tag', tag]
        out = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True, encoding='utf-8', errors='replace')
        line = [l for l in out.stdout.splitlines() if l.startswith('FILM PAIR')]
        print(key, line[-1] if line else out.stdout[-400:])


if __name__ == '__main__':
    main()
