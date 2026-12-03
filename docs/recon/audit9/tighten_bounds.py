"""Decision 252: a scenario's own behaviour bound looser than 5 times its measured figure is set to 2 times it (a floor by unit).
python tighten.py [--apply]"""
import json, glob, os, re, sys, math

SANITY = ('max_joint_stretch_cm', 'penetration', 'max_energy_gain_j', 'max_joint_speed_rads', 'max_joint_limit_violation_deg',
          'max_physics_step', 'max_grab_stretch_cm', 'max_grab_force_n')
COUNTS = ('steps', 'get_ups', 'frames', 'attempts')


def is_count(key):
    return any(key.endswith(c) for c in COUNTS)


def floor_of(key):
    if key.endswith('_cm'):
        return 1.0
    if key.endswith('_mps'):
        return 0.2
    if key.endswith('_ns'):
        return 1.0
    if key.endswith('_deg'):
        return 2.0
    if key.endswith('_s'):
        return 0.2
    return 0.0


def round_up(x):
    if x <= 0:
        return 0.0
    e = math.floor(math.log10(x)) - 1
    return math.ceil(x / 10 ** e) * 10 ** e


def round_down(x):
    if x <= 0:
        return 0.0
    e = math.floor(math.log10(x)) - 1
    return math.floor(x / 10 ** e) * 10 ** e


def fmt(x):
    x = round(x, 6)
    return str(int(x)) if x == int(x) else repr(x)


apply = '--apply' in sys.argv
changes = []
for f in sorted(glob.glob('Scenarios/*.json')):
    name = os.path.basename(f)[:-5]
    spec = json.load(open(f, encoding='utf-8-sig'))
    exp = spec.get('expect') or {}
    mp = 'Saved/Scenarios/%s/metrics.json' % name
    if not os.path.exists(mp):
        continue
    checks = {c['name']: c for c in json.load(open(mp, encoding='utf-8-sig')).get('checks', [])}
    raw = open(f, encoding='utf-8-sig', newline='').read()
    bom = open(f, 'rb').read(3) == b'\xef\xbb\xbf'
    edited = raw
    for key, lim in exp.items():
        if isinstance(lim, bool) or not isinstance(lim, (int, float)) or any(s in key for s in SANITY):
            continue
        c = checks.get(key)
        if not c or isinstance(c.get('value'), bool) or not isinstance(c.get('value'), (int, float)) or not c.get('pass'):
            continue
        v = float(c['value'])
        if key.startswith('max_'):
            if lim == 0 or (v > 0 and lim / v < 5):
                continue
            new = (v + 2 if v >= 1 else 2) if is_count(key) else max(round_up(2 * v), floor_of(key))
            if is_count(key):
                new = max(math.ceil(v) + 2, 2)
            if new >= lim:
                continue
        elif key.startswith('min_'):
            if v <= 0 or lim <= 0 or v / lim < 5:
                continue
            new = max(1, math.floor(v / 2)) if is_count(key) else round_down(v / 2)
            if new <= lim:
                continue
        else:
            continue
        pattern = re.compile(r'("%s"\s*:\s*)%s(?=\s*[,\r\n}])' % (re.escape(key), re.escape(fmt(lim)) if lim == int(lim) else re.escape(repr(lim))))
        hits = pattern.findall(edited)
        if len(hits) != 1:
            # Written another way (2.0 for 2): try the float spelling.
            pattern = re.compile(r'("%s"\s*:\s*)%s(?=\s*[,\r\n}])' % (re.escape(key), re.escape(repr(float(lim)))))
            hits = pattern.findall(edited)
        if len(hits) != 1:
            print('SKIP (spelling)', name, key, lim)
            continue
        edited = pattern.sub(lambda m: m.group(1) + fmt(new), edited)
        changes.append((name, key, lim, v, new))
    if apply and edited != raw:
        open(f, 'w', encoding='utf-8-sig' if bom else 'utf-8', newline='').write(edited)
for ch in changes:
    print('%-40s %-32s %-8g -> %-8s (measured %.4g)' % (ch[0], ch[1], ch[2], fmt(ch[4]), ch[3]))
print(len(changes), 'bounds', 'written' if apply else '(dry run)')
