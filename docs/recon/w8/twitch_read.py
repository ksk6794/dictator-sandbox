# The first seconds of a get-up by a clip, frame by frame (decision 193's twitch; read only).
# python -X utf8 -I docs/recon/w8/twitch_read.py <scenario dir> [<scenario dir> ...]
# For each run: where the get-up begins (series.csv's state turns to get_up), then over 2.0 s after it
# the kinetic energy, the height of the centre of mass and the fastest joint, every 0.05 s, and a summary:
# the energy's peak in 0..0.3 s and in 0.3..2.0 s, the centre of mass's dip and rise from its start.
import csv
import os
import sys

def read(folder):
    path = os.path.join(folder, 'series.csv')
    with open(path, encoding='utf8') as handle:
        rows = list(csv.DictReader(handle))
    start = None
    for index, row in enumerate(rows):
        if row['state'].lower().replace('_', '') == 'getup':
            start = index
            break
    if start is None:
        return None
    t0 = float(rows[start]['t'])
    com0 = float(rows[start]['com_height_cm'])
    out = []
    for row in rows[start:]:
        t = float(row['t']) - t0
        if t > 2.0:
            break
        out.append((t, float(row['kinetic_j']), float(row['com_height_cm']), row['fastest_joint'], float(row['fastest_joint_rads'])))
    return t0, com0, out

def summary(name, data, verbose):
    t0, com0, out = data
    early = [r for r in out if r[0] <= 0.3]
    late = [r for r in out if r[0] > 0.3]
    ke_early = max(early, key=lambda r: r[1])
    ke_late = max(late, key=lambda r: r[1])
    dip = min(early, key=lambda r: r[2])
    rise = max(late, key=lambda r: r[2])
    fast = max(out, key=lambda r: r[4])
    line = '%s: start %.2f s, com %.1f cm; 0-0.3 s: KE max %.2f J at +%.2f, com min %.1f at +%.2f; 0.3-2 s: KE max %.2f J at +%.2f, com max %.1f at +%.2f; fastest %s %.2f rad/s at +%.2f'
    print(line % (name, t0, com0, ke_early[1], ke_early[0], dip[2], dip[0], ke_late[1], ke_late[0], rise[2], rise[0], fast[3], fast[4], fast[0]))
    if verbose:
        last = -1.0
        for r in out:
            if r[0] - last >= 0.05 - 1e-6:
                print('  +%.2f  KE %6.2f  com %5.1f  %s %.2f' % r)
                last = r[0]

verbose = '-v' in sys.argv
for folder in [a for a in sys.argv[1:] if a != '-v']:
    data = read(folder)
    name = os.path.basename(os.path.normpath(folder))
    if data is None:
        print(name + ': no get-up')
    else:
        summary(name, data, verbose)
