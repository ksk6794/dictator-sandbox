# L5, step 1, the second table: for one sign (the capture point N cm outside the support for three frames), fall by fall:
# how long after the blow the fall is called today, and how long after the blow the sign comes; grouped by the folder's tool
# and, for the push matrix, by where the blow came from (the run's name: push_<body>_<angle>_<N*s>).
#   python -I docs\recon\living\l5_sign_by.py <cm> <folder of runs> [<folder> ...]
import glob, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import l5_sign


def group_of(run):
    name = os.path.basename(run)
    if name.startswith('push_'):
        parts = name.split('_')
        angle = int(parts[-2])
        way = 'front' if angle in (0,) else 'back' if angle == 180 else 'side' if angle in (90, 270) else 'between'
        return 'matrix %s N*s from the %s' % (parts[-1].lstrip('0'), way)
    if 'knock' in run.lower():
        return 'knockdowns'
    if 'getup' in name or 'stand' in run.lower() or 'seeds' in run.lower():
        return 'the stand'
    return 'the suite'


def main(args):
    cm = float(args[0])
    sign = l5_sign.outside(cm)
    groups = {}
    for folder in args[1:]:
        for path in sorted(glob.glob(os.path.join(folder, '**', 'series.csv'), recursive=True)):
            run = os.path.dirname(path)
            rows = l5_sign.read(run)
            blow = next((r['t'] for r in rows if r['state'] in ('flinch', 'stagger')), None)
            at, falling, counts = l5_sign.analyse(rows, sign, 3)
            if not counts or falling is None or blow is None or falling < blow:
                continue
            groups.setdefault(group_of(run), []).append((falling - blow, None if at is None or at >= falling else at - blow))
    print('%-34s | %5s | %-34s | %-22s | %s' % ('falls', 'count', 'blow to the fall called: median, 10th, 90th', 'with the sign before', 'blow to the sign: median, 90th; time won: median, 10th'))
    for name in sorted(groups):
        falls = groups[name]
        delay = sorted(f[0] for f in falls)
        signed = sorted(f[1] for f in falls if f[1] is not None)
        won = sorted(f[0] - f[1] for f in falls if f[1] is not None)
        pick = lambda values, share: values[min(int(len(values) * share), len(values) - 1)] if values else float('nan')
        print('%-34s | %5d | %.2f s, %.2f, %.2f %s | %3d of %3d %s | %.2f s, %.2f; %.2f s, %.2f' % (
            name, len(falls), pick(delay, 0.5), pick(delay, 0.1), pick(delay, 0.9), ' ' * 16, len(signed), len(falls), ' ' * 9,
            pick(signed, 0.5), pick(signed, 0.9), pick(won, 0.5), pick(won, 0.1)))


if __name__ == '__main__':
    main(sys.argv[1:])
