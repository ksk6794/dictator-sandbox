"""Read the rolls of a get-up from runs: python -I docs/recon/w8/roll_read.py <runs dir glob of metrics.json>..."""
import glob
import json
import os
import sys


def rolls_of(path):
    m = json.load(open(path, encoding='utf-8'))
    g = m.get('control', {}).get('get_up', {})
    return g.get('rolls') or [], g


def main():
    pats = sys.argv[1:] or ['Saved/Scenarios/getup_roll*/metrics.json']
    for pat in pats:
        for f in sorted(glob.glob(pat)):
            rolls, g = rolls_of(f)
            name = os.path.basename(os.path.dirname(f))
            if not rolls:
                continue
            print(name, [(round(r.get('s', 0), 2), round(r.get('from_deg', 0)), round(r.get('to_deg', 0)), r.get('ended'),
                          'front' if r.get('to_front') else 'back') for r in rolls])


if __name__ == '__main__':
    main()
