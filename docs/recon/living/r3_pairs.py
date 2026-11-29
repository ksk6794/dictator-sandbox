# Joins today's fall and the same fall with the built fall part on into one video side by side, and reads what each did.
import json, math, os, subprocess

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

FILMS = os.path.join(REPO, 'Saved', 'Films')
PAIRS = os.path.join(HERE, 'pairs')
os.makedirs(PAIRS, exist_ok=True)
FALLS = [('hand', 45), ('hand', 90), ('hand', 135), ('blow', 0), ('blow', 45), ('blow', 135), ('blow', 180)]


def sub(a, b): return [a[0] - b[0], a[1] - b[1], a[2] - b[2]]


def angle(a, b):
    na = math.sqrt(sum(x * x for x in a)); nb = math.sqrt(sum(x * x for x in b))
    if na < 1e-6 or nb < 1e-6:
        return 0.0
    return math.degrees(math.acos(max(-1.0, min(1.0, sum(x * y for x, y in zip(a, b)) / (na * nb)))))


def read(tag):
    folder = os.path.join(FILMS, tag)
    m = json.load(open(os.path.join(folder, 'metrics.json'), encoding='utf-8-sig'))
    fall = m['control'].get('fall') or {}
    row = {'fell': m['metrics'].get('fell'), 'first_touch': fall.get('first_touch_bone'), 'head_struck': fall.get('head_struck'), 'head_mps': fall.get('head_impact_speed_mps'),
           'hands_ahead_first': fall.get('hands_ahead_first'), 'pelvis_mps': fall.get('pelvis_impact_speed_mps'), 'hand_mps': fall.get('hand_impact_speed_mps'),
           'time_to_hand_s': fall.get('time_to_hand_s'), 'time_to_trunk_s': fall.get('time_to_trunk_s'), 'rest_after_s': fall.get('rest_after_s'), 'gain_j': (m.get('energy') or {}).get('max_gain_j'),
           'jump_nm': m['control']['pose'].get('command_jump_max_nm')}
    t = json.load(open(os.path.join(folder, 'trace.json'), encoding='utf-8-sig'))
    rows = sorted(((c['t'], {b['bone']: b['p'] for b in c['bodies']}) for c in t['checkpoints']), key=lambda r: r[0])
    if fall.get('started_t') is not None and fall.get('time_to_hand_s') is not None:
        when = fall['started_t'] + fall['time_to_hand_s']
        b = min(rows, key=lambda r: abs(r[0] - when))[1]
        row['elbows_at_hand_touch'] = [round(angle(sub(b['lowerarm_' + s], b['upperarm_' + s]), sub(b['hand_' + s], b['lowerarm_' + s]))) for s in ('l', 'r')]
        # How far ahead of the chest each wrist is at that moment, along the way the chest is going over the floor.
    return row


out = {}
for by, a in FALLS:
    base = 'au_fall_{}_{:03d}'.format(by, a)
    tags = [base, 'au_r3A_{}_{:03d}'.format(by, a)] + (['au_r3AT_{}_{:03d}'.format(by, a)] if by == 'blow' else [])
    name = 'r3_{}_{:03d}'.format(by, a)
    target = os.path.join(PAIRS, name + '.mp4')
    command = ['ffmpeg', '-y', '-loglevel', 'error']
    for tag in tags[:2]:
        command += ['-i', os.path.join(FILMS, tag, 'film.mp4')]
    command += ['-filter_complex', 'hstack=inputs=2', '-pix_fmt', 'yuv420p', target]
    subprocess.run(command, check=True)
    out[name] = {'video': target, 'variants': {tag: read(tag) for tag in tags}, 'kb': round(os.path.getsize(target) / 1024)}
with open(os.path.join(HERE, 'r3.json'), 'w', encoding='utf-8') as f:
    json.dump(out, f, indent=1)
for name, item in out.items():
    print(name, item['kb'], 'KB')
    for tag, r in item['variants'].items():
        g = lambda k: r.get(k)
        rnd = lambda v: None if v is None else round(v, 2)
        print('   {:22} fell {} first {} hands_ahead {} head_struck {} {} m/s | pelvis {} | hand {} m/s at {} s, trunk {} s | elbows {} | rest {} gain {} jump {}'.format(
            tag[3:], g('fell'), g('first_touch'), g('hands_ahead_first'), g('head_struck'), rnd(g('head_mps')), rnd(g('pelvis_mps')), rnd(g('hand_mps')), rnd(g('time_to_hand_s')), rnd(g('time_to_trunk_s')), g('elbows_at_hand_touch'), rnd(g('rest_after_s')), rnd(g('gain_j')), rnd(g('jump_nm'))))
