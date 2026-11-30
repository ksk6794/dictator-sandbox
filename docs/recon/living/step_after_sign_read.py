# The steps a body begins after the sign of a fall: what the body was like as each began (the pelvis's tilt and drop, the
# speed of the centre of mass downward, from series.csv), and whether the body then fell or stood. Read only.
#   python -I docs\recon\living\step_after_sign_read.py <folder of runs> [<folder> ...]
import csv, glob, os, re, sys

SIGN = re.compile(r'a sign of a fall at ([0-9.]+) s')
STEP = re.compile(r'step (\d+) with (foot_[lr]) at ([0-9.]+) s')
FALL = re.compile(r'falling at ([0-9.]+) s')
STAND = re.compile(r'standing at ([0-9.]+) s')

rows = []
for root in sys.argv[1:]:
    for log in glob.glob(os.path.join(root, '**', 'run.log'), recursive=True):
        folder = os.path.dirname(log)
        series = os.path.join(folder, 'series.csv')
        if not os.path.exists(series):
            continue
        events = []
        for line in open(log, encoding='utf-8', errors='replace'):
            if 'Body controller:' not in line:
                continue
            for kind, pattern in (('sign', SIGN), ('step', STEP), ('fall', FALL), ('stand', STAND)):
                m = pattern.search(line)
                if m:
                    events.append((float(m.group(m.lastindex)), kind))
        events.sort()
        frames = None
        sign = None
        for index, (t, kind) in enumerate(events):
            if kind == 'sign':
                sign = t
            elif kind in ('fall', 'stand'):
                sign = None
            elif kind == 'step' and sign is not None:
                later = [k for (_, k) in events[index + 1:] if k in ('fall', 'stand')]
                outcome = later[0] if later else 'stand'
                if frames is None:
                    frames = list(csv.DictReader(open(series, encoding='utf-8-sig')))
                frame = min(frames, key=lambda f: abs(float(f['t']) - t))
                rows.append(dict(run=os.path.basename(folder), t=t, after=t - sign, outcome=outcome,
                                 tilt=float(frame['pelvis_tilt_deg']), drop=float(frame['pelvis_drop_cm']),
                                 down=float(frame['com_down_mps']), speed=float(frame['com_speed_mps'])))

for outcome in ('fall', 'stand'):
    part = [r for r in rows if r['outcome'] == outcome]
    print('%s: %d step(s) begun after the sign in %d run(s)' % (outcome, len(part), len(set(r['run'] for r in part))))
    for key in ('tilt', 'drop', 'down', 'speed', 'after'):
        values = sorted(r[key] for r in part)
        if values:
            pick = lambda share: values[min(int(len(values) * share), len(values) - 1)]
            print('   %-6s least %.2f, 10th %.2f, median %.2f, 90th %.2f, most %.2f' % (key, values[0], pick(0.1), pick(0.5), pick(0.9), values[-1]))
if '-rows' in sys.argv:
    for r in sorted(rows, key=lambda r: (r['outcome'], r['run'], r['t'])):
        print('%-5s %-34s t %.3f, %.2f s after the sign: tilt %5.1f deg, drop %5.1f cm, down %5.2f m/s' % (r['outcome'], r['run'], r['t'], r['after'], r['tilt'], r['drop'], r['down']))
