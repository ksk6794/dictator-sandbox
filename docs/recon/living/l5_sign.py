# L5, step 1: a sign that the body will fall, before it is called a fall (the pelvis tilted 35 degrees or sunk), read from
# runs that exist: every frame's state, how far the capture point is outside the support, the pelvis's tilt and drop and the
# centre of mass's speed (series.csv; the last five columns since 30 November 2026). For each candidate sign: in how many
# falls from upright it came before the fall was called and by how long, and in how many runs that stood it came at all (a
# false alarm).
#   python -I docs\recon\living\l5_sign.py <folder of runs> [<folder> ...] [late=<sign>] [false=<sign>]
# A folder of runs: Saved\Checks\<label>\matrix\runs, ...\knockdowns, ...\stand, Saved\Scenarios (the suite), a sweep's runs\001.
# The sign is read only while the body is upright (standing, flinch, stagger) and only once it has flinched or staggered, so
# that a run's first frames and a body that has just got up are not read as falling. A fall that begins with the body laid
# down or from a get-up is not a fall from upright and is left out.
import csv, glob, os, sys

UPRIGHT = ('standing', 'flinch', 'stagger')


def number(row, key):
    try:
        return float(row[key])
    except (ValueError, KeyError, TypeError):
        return None


def read(run):
    rows = []
    with open(os.path.join(run, 'series.csv'), encoding='utf-8-sig') as f:
        for row in csv.DictReader(f):
            t = number(row, 't')
            if t is None:
                continue
            rows.append(dict(t=t, state=row.get('state', ''), margin=number(row, 'capture_margin_cm'), tilt=number(row, 'pelvis_tilt_deg'),
                             drop=number(row, 'pelvis_drop_cm'), speed=number(row, 'com_speed_mps'), down=number(row, 'com_down_mps'),
                             feet=number(row, 'feet')))
    # The tilt's rate, degrees a second, over three frames.
    for i, row in enumerate(rows):
        before = rows[i - 3] if i >= 3 else None
        row['rate'] = ((row['tilt'] - before['tilt']) / (row['t'] - before['t'])
                       if before and row['tilt'] is not None and before['tilt'] is not None and row['t'] > before['t'] else None)
    return rows


def outside(cm):
    return lambda r: r['margin'] is not None and r['margin'] <= -cm


def tilted(deg):
    return lambda r: r['tilt'] is not None and r['tilt'] >= deg


def tilting(to_deg, ahead_s):
    return lambda r: r['tilt'] is not None and r['rate'] is not None and r['tilt'] + max(r['rate'], 0.0) * ahead_s >= to_deg


def both(a, b):
    return lambda r: a(r) and b(r)


def either(a, b):
    return lambda r: a(r) or b(r)


SIGNS = [
    ('capture point 50 cm outside', outside(50), 3),
    ('capture point 60 cm outside', outside(60), 3),
    ('capture point 70 cm outside', outside(70), 3),
    ('capture point 80 cm outside', outside(80), 3),
    ('capture point 110 cm outside', outside(110), 3),
    ('tilt 15 deg', tilted(15), 1),
    ('tilt 20 deg', tilted(20), 1),
    ('tilt 25 deg', tilted(25), 1),
    ('tilt in 0.10 s over 35 deg', tilting(35, 0.10), 2),
    ('tilt in 0.15 s over 35 deg', tilting(35, 0.15), 2),
    ('tilt in 0.20 s over 35 deg', tilting(35, 0.20), 2),
    ('tilt in 0.30 s over 35 deg', tilting(35, 0.30), 2),
    ('tilt 12 deg and 40 cm outside', both(tilted(12), outside(40)), 2),
    ('tilt 15 deg and 40 cm outside', both(tilted(15), outside(40)), 2),
    ('tilt 20 deg and 30 cm outside', both(tilted(20), outside(30)), 2),
    ('tilt in 0.20 s over 35 and 30 cm outside', both(tilting(35, 0.20), outside(30)), 2),
    ('tilt in 0.30 s over 35 and 40 cm outside', both(tilting(35, 0.30), outside(40)), 2),
    ('110 cm outside, or tilt in 0.20 s over 35 and 30 cm outside', either(outside(110), both(tilting(35, 0.20), outside(30))), 2),
]


def analyse(rows, sign, hold):
    # (time of the sign or None, time the fall was called or None, whether the run counts)
    started = False
    streak = 0
    at = None
    for row in rows:
        state = row['state']
        if state in ('flinch', 'stagger'):
            started = True
        if state == 'falling':
            return (at, row['t'], True) if started else (None, None, False)
        if state == 'get_up':
            # After a get-up the body is upright again: the next fall from upright counts, the sign starts anew.
            started = False
            streak = 0
            if at is not None:
                # A sign before a get-up without a fall in between cannot be: the body fell or it did not get up.
                at = None
        if started and state in UPRIGHT:
            streak = streak + 1 if sign(row) else 0
            if streak >= hold and at is None:
                at = row['t'] - (hold - 1) * 0.0111
    return (at, None, started)


def main(args):
    folders = [a for a in args if '=' not in a]
    show_late = next((a.split('=', 1)[1] for a in args if a.startswith('late=')), None)
    show_false = next((a.split('=', 1)[1] for a in args if a.startswith('false=')), None)
    runs = []
    for folder in folders:
        for path in sorted(glob.glob(os.path.join(folder, '**', 'series.csv'), recursive=True)):
            rows = read(os.path.dirname(path))
            if rows:
                runs.append((os.path.dirname(path), rows))
    with_tilt = sum(1 for _, rows in runs if any(r['tilt'] is not None for r in rows))
    print('%d runs read, %d with the pelvis\'s tilt in their series' % (len(runs), with_tilt))
    print('%-62s | %-58s | %s' % ('sign', 'falls from upright: sign first; lead median, 10th pct, least', 'runs that stood: false alarms'))
    for name, sign, hold in SIGNS:
        leads, late, false, stood, falls = [], [], [], 0, 0
        for run, rows in runs:
            at, falling, counts = analyse(rows, sign, hold)
            if not counts:
                continue
            if falling is not None:
                falls += 1
                if at is not None and at < falling:
                    leads.append(falling - at)
                else:
                    late.append(os.path.basename(run))
            else:
                stood += 1
                if at is not None:
                    false.append(os.path.basename(run))
        leads.sort()
        pick = lambda share: leads[min(int(len(leads) * share), len(leads) - 1)] if leads else float('nan')
        print('%-62s | %3d of %3d; %.2f s, %.2f, %.2f %s | %3d of %3d' % (name, len(leads), falls, pick(0.5), pick(0.1), pick(0.0), ' ' * 22, len(false), stood))
        if show_late == name:
            print('    falls without it:', ', '.join(late))
        if show_false == name:
            print('    false alarms:', ', '.join(false))


if __name__ == '__main__':
    main(sys.argv[1:])
