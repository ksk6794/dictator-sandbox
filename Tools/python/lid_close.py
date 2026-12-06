r"""The corrective that makes the shut lids meet (docs/face.md, part F4): translations for the lids' joints of the face rig,
fitted from what a scenario's body.face_probe wrote, as Specs/face/lid_close.json (numpy only).

    python Tools/python/lid_close.py <probe run dir> --out <spec.json> [--crossing-mm 0.8] [--keys "shut"] [--report <json>]

The run is one of the face with face.lid_close at 0 (Tools\lid-close.ps1 makes it): face_probe.bin has every vertex at each
moment, face_probe_skin.bin each vertex's bones and weights and every bone's place at each moment. The face's skinning is
linear in a joint's translation: a joint moved by t (cm, relative to its parent) moves a vertex by its weight on that joint and
on the joints under it, times t turned by the parent's place. So what a set of translations does to the lids' edges is worked
out here, with no engine, and solved for by least squares:

  - the lids' edges are face_probe.py's own: down each of --columns places across the eye, the upper lid's lowest point and
    the lower lid's highest (on a face with a rim strip those are the rims' back edges, by the eyeball);
  - at a key moment (a label of the run, "shut" by default, whose blink control is the key's value) the upper edge is to lie
    --crossing-mm under the lower edge at every column (the MetaHuman's own head, SandboxNPC70, crosses 0.7 to 1.0 mm there
    along the whole eye), both edges are to be smooth lines (their second differences across the columns small), the edges
    are to stay where they are across and in depth, the skin round the eye is to move little (--skin: every vertex near the
    eye, so a joint that carries much skin is held more than one that carries the edge alone), and the translations are to
    be small;
  - the unknowns are the joints named by --upper and --lower for each eye (three numbers each); the edges are found again on
    the moved points and the fit repeated, since the lowest point of a lid can pass to another triangle.

The weights of the smoothness and of the skin, 10 and 3, are the ones of 6 December 2026 (decision 420): with 1 and 1, the first
fit's, the lids of the face whose eye corners had been brought down (decision 417) met along a line that waved 0.53 mm rms on the
left eye and 0.28 on the right, with a kink seen on the close film; with 10 and 3 it is 0.19 and 0.15, the joints move 4.9 and
4.5 mm at most for 8.0 and 4.7, and the lids cross 0.34 to 1.49 and 0.61 to 1.50 mm for 0.44 to 1.07 and 0.57 to 0.85.

Not the aim, tried on 4 December 2026 and worse on the pictures: the rims' front edges brought together so that the lower lid's
wet rim is hidden. The upper lid then comes 1 to 2.5 mm further down, the lids cross 3 to 5 mm inside, the eye is shut at a
blink of 0.75 and the line sags; and the band under the upper lid's edge that it was to hide is there on the MetaHuman's own
head as well, where the lashes cover it (docs/testing.md, the face's F4). The report still says how far apart the rims' front
edges are.

Written: the spec, {"faces": {"<mesh>": [{"control", "keys": [{"at", "joints": {"<joint>": [x, y, z]}}]}]}} (the entry of this
mesh is replaced, other meshes' entries are kept), and with --report what the fit expects of each eye: the crossing and the
waves before and after. Prints LID CLOSE OK. The engine lays the spec on by face.lid_close (USandboxFaceRigComponent); what it
really gives is measured by Tools\face-probe.ps1, not by this file.
"""
import argparse
import json
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import face_probe as probe  # noqa: E402

SKIN_MAGIC = 0x31534653   # "SFS1", FSandboxFaceProbe
UPPER = 'EyelidUpperA1,EyelidUpperA2,EyelidUpperA3,EyeCornerInner1,EyeCornerOuter1'
LOWER = 'EyelidLowerA1,EyelidLowerA2,EyelidLowerA3,EyeCornerInner2,EyeCornerOuter2'
REPORT_COLUMNS = 19


def fail(text):
    print('LID CLOSE ERROR: ' + text)
    sys.exit(2)


def read_skin(run_dir, vertices):
    path = os.path.join(run_dir, 'face_probe_skin.bin')
    if not os.path.exists(path):
        fail('no face_probe_skin.bin in %s (a build before F4 wrote the run)' % run_dir)
    raw = open(path, 'rb').read()
    magic, bones, count, influences, moments = struct.unpack_from('<Iiiii', raw, 0)
    if magic != SKIN_MAGIC or count != vertices:
        fail('%s is not the skin of this probe' % path)
    at = 20
    index = np.frombuffer(raw, '<u2', count * influences, at).reshape(count, influences).astype(np.int64)
    at += count * influences * 2
    weight = np.frombuffer(raw, '<f4', count * influences, at).reshape(count, influences).astype(np.float64)
    at += count * influences * 4
    places = np.frombuffer(raw, '<f4', moments * bones * 16, at).reshape(moments, bones, 4, 4).astype(np.float64)
    weights = np.zeros((count, bones))
    np.add.at(weights, (np.repeat(np.arange(count), influences), index.reshape(-1)), weight.reshape(-1))
    return weights, places


def edge_points(eye, place, triangles, xs, lowest):
    """A lid's edge at each across place as two vertices and a share between them: the lowest (or highest) point where the
    lid's triangles are cut there. None where nothing is cut."""
    corners = eye.local(place[triangles])
    low = corners[:, :, 0].min(1)
    high = corners[:, :, 0].max(1)
    out = []
    for x in xs:
        best = None
        for t in np.nonzero((low <= x) & (high >= x))[0]:
            for i in range(3):
                a, b = corners[t, i], corners[t, (i + 1) % 3]
                if a[0] == b[0] or (a[0] - x) * (b[0] - x) > 0:
                    continue
                share = (x - a[0]) / (b[0] - a[0])
                up = a[1] + share * (b[1] - a[1])
                if best is None or (up < best[0] if lowest else up > best[0]):
                    best = (up, int(triangles[t, i]), int(triangles[t, (i + 1) % 3]), float(share))
        out.append(best)
    return out


def state_of(eye, place):
    columns = np.linspace(0.05, 0.95, REPORT_COLUMNS)
    xs = columns * eye.width
    upper = probe.cut_at(eye.local(place[eye.upper]), xs, True)[:, 0] * 10.0
    lower = probe.cut_at(eye.local(place[eye.lower]), xs, False)[:, 0] * 10.0
    crossing = lower - upper
    middle = (columns >= 0.35) & (columns <= 0.65)
    state = {
        'crossing_mm': [round(float(v), 2) for v in crossing],
        'crossing_inner_mm': round(float(np.nanmean(crossing[columns <= 0.25])), 2),
        'crossing_middle_mm': round(float(np.nanmean(crossing[middle])), 2),
        'crossing_outer_mm': round(float(np.nanmean(crossing[columns >= 0.75])), 2),
        'crossing_least_mm': round(float(np.nanmin(crossing)), 2),
        'crossing_most_mm': round(float(np.nanmax(crossing)), 2),
        'wave_upper_mm': probe.wave_of(columns, upper),
        'wave_lower_mm': probe.wave_of(columns, lower),
    }
    if eye.strip:
        chains = eye.strip['chains']
        gap = (probe.chain_at(eye.local(place[chains['front_upper']]), xs, True)[:, 0]
               - probe.chain_at(eye.local(place[chains['front_lower']]), xs, False)[:, 0]) * 10.0
        state['rims_front_edges_apart_mm'] = [round(float(v), 2) for v in gap]
    return state


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('run')
    parser.add_argument('--out', required=True)
    parser.add_argument('--report', default='')
    parser.add_argument('--keys', default='shut', help='labels of the moments fitted, each a key at its blink control\'s value')
    parser.add_argument('--crossing-mm', type=float, default=0.8, help='how far under the lower lid\'s edge the upper lid\'s is to lie')
    parser.add_argument('--columns', type=int, default=37)
    parser.add_argument('--upper', default=UPPER)
    parser.add_argument('--lower', default=LOWER)
    parser.add_argument('--smooth', type=float, default=10.0, help='the weight of an edge\'s smoothness beside the crossing\'s')
    parser.add_argument('--stay', type=float, default=0.3, help='the weight of an edge point staying where it is across and in depth')
    parser.add_argument('--skin', type=float, default=3.0, help='the weight of the skin round the eye moving little (its rms)')
    parser.add_argument('--small', type=float, default=0.02, help='the weight of a translation being small (per cm)')
    parser.add_argument('--lower-small', type=float, default=0.02, help='the same for the lower lid\'s joints')
    parser.add_argument('--rounds', type=int, default=4)
    args = parser.parse_args()

    info, uv, ref, pos, sections = probe.read_probe(args.run)
    labels = [moment['label'] for moment in info['moments']]
    names = [bone['name'] for bone in info.get('bones', [])]
    parents = [bone['parent'] for bone in info.get('bones', [])]
    if not names:
        fail('the probe names no bones (a build before F4 wrote the run)')
    weights, places = read_skin(args.run, len(ref))
    # a joint's translation carries the joints under it: a parent comes before its children in the list
    carried = weights.copy()
    for bone in range(len(names) - 1, 0, -1):
        if parents[bone] >= 0:
            carried[:, parents[bone]] += carried[:, bone]

    open_place = pos[labels.index('open') if 'open' in labels else 0]
    eyes, skin, strip, strip_off_mm = probe.find_eyes(ref, pos, sections, open_place)

    columns = np.linspace(0.05, 0.95, args.columns)
    entries = []
    report = {'run': os.path.abspath(args.run), 'mesh': info.get('mesh', ''), 'crossing_mm': args.crossing_mm, 'eyes': {}}
    for side, eye in eyes.items():
        letter = 'L' if side == 'left' else 'R'
        control = 'CTRL_expressions_eyeBlink' + letter
        joints = []
        for group, small in ((args.upper, args.small), (args.lower, args.lower_small)):
            for word in [w.strip() for w in group.split(',') if w.strip()]:
                name = 'FACIAL_%s_%s' % (letter, word)
                if name not in names:
                    fail('the face has no joint %s' % name)
                joints.append((names.index(name), small))
        keys = []
        report['eyes'][side] = {}
        for label in [k.strip() for k in args.keys.split(',') if k.strip()]:
            if label not in labels:
                fail('the run has no moment "%s" (it has: %s)' % (label, ', '.join(labels)))
            moment = labels.index(label)
            value = float(info['moments'][moment]['controls'].get(control, 0.0))
            if value <= 0:
                fail('at "%s" the control %s is 0: no key can be made there' % (label, control))
            place = pos[moment]
            xs = columns * eye.width
            # what a unit translation of each joint does to every vertex, in the eye's axes (across, up, forward)
            axes = np.stack([eye.across, eye.up, eye.forward], 1)
            effect = []
            for bone, _ in joints:
                turn = places[moment, parents[bone], :3, :3] if parents[bone] >= 0 else np.eye(3)
                effect.append((turn @ axes, carried[:, bone]))   # row k: what a unit along the parent's axis k gives
            unknowns = len(joints) * 3
            theta = np.zeros(unknowns)
            # the skin round the eye: what the unknowns do to each of its vertices, in the three axes
            round_eye = np.unique(eye.near)
            skin_rows = np.zeros((len(round_eye) * 3, unknowns))
            for index, (turn_axes, weight) in enumerate(effect):
                for k in range(3):
                    skin_rows[:, index * 3 + k] = (weight[round_eye][:, None] * turn_axes[k][None, :]).reshape(-1)
            skin_rows *= args.skin / np.sqrt(len(round_eye))

            def moved(theta_now):
                out = place.copy()
                for index, (turn_axes, weight) in enumerate(effect):
                    world = theta_now[index * 3:index * 3 + 3] @ places[moment, parents[joints[index][0]], :3, :3]
                    out += weight[:, None] * world[None, :]
                return out

            before = state_of(eye, place)
            for _ in range(args.rounds):
                now = moved(theta)
                upper = edge_points(eye, now, eye.upper, xs, True)
                lower = edge_points(eye, now, eye.lower, xs, False)
                local = eye.local(now)

                def row(point, axis):
                    """How one of an edge point's coordinates changes with the unknowns."""
                    out = np.zeros(unknowns)
                    for index, (turn_axes, weight) in enumerate(effect):
                        share = (1 - point[3]) * weight[point[1]] + point[3] * weight[point[2]]
                        out[index * 3:index * 3 + 3] = share * turn_axes[:, axis]
                    return out

                def at(point, axis):
                    return (1 - point[3]) * local[point[1], axis] + point[3] * local[point[2], axis]

                rows, wants = [], []
                both = [(u, l) for u, l in zip(upper, lower) if u is not None and l is not None]
                for u, l in both:
                    # the upper edge the crossing under the lower edge
                    rows.append(row(u, 1) - row(l, 1))
                    wants.append(-(at(u, 1) - at(l, 1)) - args.crossing_mm / 10.0)
                    for point in (u, l):
                        for axis in (0, 2):
                            rows.append(args.stay * row(point, axis))
                            wants.append(0.0)
                for chain in ([u for u, _ in both], [l for _, l in both]):
                    for i in range(1, len(chain) - 1):
                        rows.append(args.smooth * (row(chain[i - 1], 1) - 2 * row(chain[i], 1) + row(chain[i + 1], 1)))
                        wants.append(-args.smooth * (at(chain[i - 1], 1) - 2 * at(chain[i], 1) + at(chain[i + 1], 1)))
                for index, (_, small) in enumerate(joints):
                    for k in range(3):
                        line = np.zeros(unknowns)
                        line[index * 3 + k] = small
                        rows.append(line)
                        wants.append(-small * theta[index * 3 + k])
                matrix = np.concatenate([np.array(rows), skin_rows])
                target = np.concatenate([np.array(wants), -skin_rows @ theta])
                theta = theta + np.linalg.lstsq(matrix, target, rcond=None)[0]
            after_place = moved(theta)
            after = state_of(eye, after_place)
            shift = np.linalg.norm(after_place - place, axis=1) * 10.0
            offsets = {names[bone]: [round(float(v), 4) for v in theta[index * 3:index * 3 + 3]] for index, (bone, _) in enumerate(joints)}
            keys.append({'at': round(value, 4), 'joints': offsets})
            report['eyes'][side][label] = {'at': value, 'before': before, 'expected': after,
                                           'largest_translation_mm': round(float(np.abs(theta).max() * 10.0), 2),
                                           'skin_moved_most_mm': round(float(shift.max()), 2),
                                           'skin_moved_over_half_mm': int((shift > 0.5).sum())}
        entries.append({'control': control, 'keys': keys})

    mesh = info.get('mesh', '').split('.')[-1]
    spec = {}
    if os.path.exists(args.out):
        spec = json.load(open(args.out, encoding='utf-8'))
    spec.setdefault('comment', 'The correctives that make the shut lids meet (docs/face.md, part F4), written by Tools/python/lid_close.py '
                    'through Tools\\lid-close.ps1 and never by hand: for a face mesh by its name, for each blink control keys by the '
                    'control\'s value, each a translation for a joint of the face rig, cm, relative to its parent. Laid on by '
                    'face.lid_close of the body\'s tuning (USandboxFaceRigComponent); a face the spec does not name gets nothing.')
    spec.setdefault('faces', {})[mesh] = entries
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, 'w', encoding='utf-8', newline='\n') as handle:
        json.dump(spec, handle, indent=1)
        handle.write('\n')
    if args.report:
        with open(args.report, 'w', encoding='utf-8') as handle:
            json.dump(report, handle, indent=1)
    said = []
    for side in ('right', 'left'):
        for label, entry in report['eyes'][side].items():
            b, e = entry['before'], entry['expected']
            said.append('%s eye at "%s": crossed %.2f, %.2f, %.2f mm (inner, middle, outer) to %.2f, %.2f, %.2f expected, the upper edge\'s wave '
                        '%.2f to %.2f mm, the largest translation %.2f mm, the skin moved %.2f mm at most'
                        % (side, label, b['crossing_inner_mm'], b['crossing_middle_mm'], b['crossing_outer_mm'],
                           e['crossing_inner_mm'], e['crossing_middle_mm'], e['crossing_outer_mm'],
                           b['wave_upper_mm']['peak_to_peak_mm'], e['wave_upper_mm']['peak_to_peak_mm'],
                           entry['largest_translation_mm'], entry['skin_moved_most_mm']))
    print('LID CLOSE OK: %s; %s; %s' % (mesh, '; '.join(said), os.path.abspath(args.out)))


if __name__ == '__main__':
    main()
