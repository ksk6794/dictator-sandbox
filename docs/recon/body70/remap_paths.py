# The hands' and feet's paths of the scenarios carried from today's body to the new one of FR-66 (docs/recon/body70_plan.md):
# a key of a path in the world's space (an effector event without "at_bone") that lies within REACH_CM of the body goes with the
# nearest point of the body's bone lines, where the body is when the event begins in a run of today's body and in a run of the
# new one; the key keeps its offset from that point. So a fist that met the left shoulder's top meets the new body's, whose
# shoulder joint is 2 cm lower and 2 cm nearer the middle. Keys farther than REACH_CM, rotations, grips and times are kept.
#   python -I docs\recon\body70\remap_paths.py <old runs> <new runs> [--write]
# The run folders hold <scenario>\trace.json (checkpoints of every body every 0.5 s; the one at or before the event's start is
# taken, the same in both). Without --write it prints what it would move; with it the scenario files are rewritten.
import glob
import json
import math
import os
import re
import sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
REACH_CM = 80.0
LINES = [('pelvis', 'spine_02'), ('spine_02', 'spine_04'), ('spine_04', 'neck_01'), ('neck_01', 'head'),
         ('clavicle_l', 'upperarm_l'), ('upperarm_l', 'lowerarm_l'), ('lowerarm_l', 'hand_l'),
         ('clavicle_r', 'upperarm_r'), ('upperarm_r', 'lowerarm_r'), ('lowerarm_r', 'hand_r'),
         ('thigh_l', 'calf_l'), ('calf_l', 'foot_l'), ('thigh_r', 'calf_r'), ('calf_r', 'foot_r'),
         ('pelvis', 'thigh_l'), ('pelvis', 'thigh_r'), ('spine_04', 'clavicle_l'), ('spine_04', 'clavicle_r')]
# The ends that have no bone beyond them: the line goes on from the bone before by this share of that bone's length.
ENDS = [('lowerarm_l', 'hand_l', 0.35), ('lowerarm_r', 'hand_r', 0.35), ('calf_l', 'foot_l', 0.4), ('calf_r', 'foot_r', 0.4),
        ('neck_01', 'head', 1.4)]


def sub(a, b): return [x - y for x, y in zip(a, b)]
def add(a, b): return [x + y for x, y in zip(a, b)]
def mul(a, k): return [x * k for x in a]
def dot(a, b): return sum(x * y for x, y in zip(a, b))


def lines_at(trace, t):
    best = None
    for cp in trace['checkpoints']:
        if cp['t'] <= t + 1e-6 and (best is None or cp['t'] > best['t']):
            best = cp
    p = {b['bone']: b['p'] for b in best['bodies']}
    lines = [(p[a], p[b]) for a, b in LINES]
    for a, b, share in ENDS:
        lines.append((p[b], add(p[b], mul(sub(p[b], p[a]), share))))
    return lines, best['t']


def nearest(point, lines):
    best = None
    for index, (a, b) in enumerate(lines):
        ab = sub(b, a)
        t = max(0.0, min(1.0, dot(sub(point, a), ab) / max(dot(ab, ab), 1e-9)))
        q = add(a, mul(ab, t))
        d = math.sqrt(dot(sub(point, q), sub(point, q)))
        if best is None or d < best[0]:
            best = (d, index, t)
    return best


def collect(node, arrays):
    # Every "location_cm" array in the order json.loads keeps, which is the order of the text.
    if isinstance(node, dict):
        for key, value in node.items():
            if key == 'location_cm':
                arrays.append(list(value))
            else:
                collect(value, arrays)
    elif isinstance(node, list):
        for value in node:
            collect(value, arrays)


def number(value):
    return str(int(value)) if value == int(value) else ('%.1f' % value)


def main():
    old_root, new_root = sys.argv[1], sys.argv[2]
    write = '--write' in sys.argv
    report = []
    for path in sorted(glob.glob(os.path.join(REPO, 'Scenarios', '*.json'))):
        name = os.path.basename(path)[:-5]
        raw = open(path, 'rb').read()
        bom = raw.startswith(b'\xef\xbb\xbf')
        text = raw.decode('utf-8-sig')
        scenario = json.loads(text)
        events = [e for e in scenario.get('events', []) if e.get('type') == 'effector' and 'at_bone' not in e and e.get('path')]
        if not events:
            continue
        old_trace = os.path.join(old_root, name, 'trace.json')
        new_trace = os.path.join(new_root, name, 'trace.json')
        if not (os.path.exists(old_trace) and os.path.exists(new_trace)):
            report.append((name, None, 'no trace'))
            continue
        old_trace, new_trace = json.load(open(old_trace)), json.load(open(new_trace))
        moves = []
        for event in events:
            old_lines, at = lines_at(old_trace, event['t'])
            new_lines, _ = lines_at(new_trace, event['t'])
            for key in event['path']:
                if 'location_cm' not in key:
                    continue
                point = key['location_cm']
                d, index, t = nearest(point, old_lines)
                if d > REACH_CM:
                    continue
                a0, b0 = old_lines[index]
                a1, b1 = new_lines[index]
                shift = sub(add(a1, mul(sub(b1, a1), t)), add(a0, mul(sub(b0, a0), t)))
                moved = [round(c + s, 1) for c, s in zip(point, shift)]
                moves.append(math.sqrt(dot(shift, shift)))
                key['location_cm'] = moved
        if not moves:
            report.append((name, 0.0, 'nothing within reach'))
            continue
        report.append((name, max(moves), '%d keys moved, the event pose of %.1f s' % (len(moves), at)))
        if write:
            # Only the moved arrays are written back, in place: every "location_cm" array of the file, in the order of the text,
            # is the same one of the parsed file in its order; the file keeps its layout and every other number.
            found = list(re.finditer(r'"location_cm"\s*:\s*\[([^\]]*)\]', text))
            before, after = [], []
            collect(json.loads(text), before)
            collect(scenario, after)
            assert len(found) == len(before) == len(after), name
            out, last = [], 0
            for match, old, new in zip(found, before, after):
                if old != new:
                    out.append(text[last:match.start(1)])
                    out.append(', '.join(number(c) for c in new))
                    last = match.end(1)
            out.append(text[last:])
            open(path, 'wb').write((b'\xef\xbb\xbf' if bom else b'') + ''.join(out).encode('utf-8'))
    for name, most, what in report:
        print('%-44s %s  %s' % (name, '-' if most is None else '%5.1f cm' % most, what))


main()
