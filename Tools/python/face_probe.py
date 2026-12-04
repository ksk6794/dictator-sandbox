"""The lids of a posed face as numbers, from what a scenario's body.face_probe wrote (face_probe.bin and face_probe.json).

    python Tools/python/face_probe.py <run dir> [--folds Specs/face/skin_detail.json] [--out <dir>] [--columns 19] [--label <name>]

The head is taken upright and facing +y, as the face's scenarios have it (a kinematic body in its reference pose). For each eye,
across is from the nose outward, up is up and forward is out of the face. The first moment (or the one labelled "open") is the
open eye: there the eye's opening (where a viewer in front sees the eyeball), its two ends across (the eye's width) and which
skin is which lid are found; every moment is then measured at --columns places from 0.05 to 0.95 of that width (docs/face.md, F1):

  seen       What a viewer straight in front sees first down each column, by rays 0.05 mm apart against the skin that faces him and
             the eyeball: how many mm of eyeball (the gap of a shut eye).
  the lids   The skin round the opening, without the pocket behind the eyeball, is the upper lid where it lies over the middle of
             the open eye's opening and the lower lid under it. Down each column the upper lid's lowest point is its edge and the
             lower lid's highest point its edge:
               opening    the upper edge less the lower, in mm
               crossing   how far the lids have run over each other: the lower edge over the upper, in mm, 0 where it is not
               wave       what is left of an edge's height once a parabola is taken out, in mm (peak to peak, rms in the file)
  the rim    Where the face mesh has the rim of each eye's opening as a strip of its own (the section whose slot begins with
             "cartilage": a face built at HIGH; its points are the skin's own in the reference pose), the strip's outer loop is
             the front edge of the lids (where the lashes grow) and its inner loop the back edge (against the eyeball), each cut
             at the eye's corners into an upper and a lower edge:
               front gap  the upper lid's front edge less the lower lid's, in mm
               lead       how far the upper lid's front edge is in front of the lower lid's, in mm
               rim        the strip between a lid's two edges: its area, the mean way it faces (0 degrees: at the other lid; 90:
                          at the viewer) and how much of it the viewer sees, in mm2
  the fold   The lines of the spec's "folds" (texture coordinates), as points of the skin: how far over the upper lid's edge the
             line lies and how far it has come down since the open eye, beside how far the edge has.

Prints a line a moment and an eye and writes <out>/lids.json and <out>/lids.png (the edges drawn from the front, a row a moment).
Exit code 0 measured, 2 not.
"""
import argparse
import json
import os
import struct
import sys

import numpy as np

MAGIC = 0x31504653   # "SFP1", FSandboxFaceProbe
GAP_MM = 0.1          # an opening, a crossing or an eyeball seen under this is the lids meeting
RAY_MM = 0.05         # the rays of the view from the front, apart
RAY_LOW_MM, RAY_HIGH_MM = -12.0, 14.0   # their heights over the eyeball's middle
NEAR_ACROSS_CM, NEAR_UP_CM, NEAR_BACK_CM = 2.6, 2.6, 0.6   # the skin round an eye: this far from the eyeball's middle
POCKET_CM = 0.03      # skin this far inside the eyeball's sphere on the open eye is the pocket behind it, not a lid


def fail(text):
    print('FACE PROBE ERROR: ' + text)
    sys.exit(2)


def read_probe(run_dir):
    info_file = os.path.join(run_dir, 'face_probe.json')
    data_file = os.path.join(run_dir, 'face_probe.bin')
    if not os.path.exists(info_file) or not os.path.exists(data_file):
        fail('no face_probe.json and face_probe.bin in %s (the scenario needs "body.face_probe")' % run_dir)
    info = json.load(open(info_file, encoding='utf-8'))
    raw = open(data_file, 'rb').read()
    magic, vertices, triangles, moments = struct.unpack_from('<IIII', raw, 0)
    if magic != MAGIC:
        fail('%s is not a face probe' % data_file)
    at = 16
    uv = np.frombuffer(raw, '<f4', vertices * 2, at).reshape(vertices, 2).astype(np.float64)
    at += vertices * 8
    tri = np.frombuffer(raw, '<i4', triangles * 3, at).reshape(triangles, 3).astype(np.int64)
    at += triangles * 12
    ref = np.frombuffer(raw, '<f4', vertices * 3, at).reshape(vertices, 3).astype(np.float64)
    at += vertices * 12
    pos = np.frombuffer(raw, '<f4', vertices * 3 * moments, at).reshape(moments, vertices, 3).astype(np.float64)
    sections = {}
    for section in info['sections']:
        name = section['slot'].split('_shader')[0]
        sections[name] = tri[section['first_triangle']:section['first_triangle'] + section['triangles']]
    return info, uv, ref, pos, sections


def find_section(sections, prefix, needed=True):
    for name, triangles in sections.items():
        if name.lower().startswith(prefix.lower()):
            return triangles
    if needed:
        fail('the face has no section whose slot begins with "%s" (it has: %s)' % (prefix, ', '.join(sections)))
    return None


def sphere_of(points):
    system = np.c_[2 * points, np.ones(len(points))]
    solved = np.linalg.lstsq(system, (points ** 2).sum(1), rcond=None)[0]
    centre = solved[:3]
    return centre, float(np.sqrt(solved[3] + centre @ centre))


def boundary_loops(triangles):
    """The closed loops of edges that one triangle only has, each as a list of vertices in order, by connected part."""
    count = {}
    parent = {}

    def root(a):
        while parent.setdefault(a, a) != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for a, b, c in triangles.tolist():
        for e in ((a, b), (b, c), (c, a)):
            key = (min(e), max(e))
            count[key] = count.get(key, 0) + 1
            parent[root(e[0])] = root(e[1])
    near = {}
    for (a, b), n in count.items():
        if n == 1:
            near.setdefault(a, []).append(b)
            near.setdefault(b, []).append(a)
    parts = {}
    seen = set()
    for start in sorted(near):
        if start in seen:
            continue
        loop = [start]
        seen.add(start)
        now = start
        while True:
            onward = [n for n in near[now] if n not in seen]
            if not onward:
                break
            now = onward[0]
            seen.add(now)
            loop.append(now)
        if len(loop) < 3 or loop[0] not in near[loop[-1]]:
            fail('the rim strip has an edge loop that is not closed')
        parts.setdefault(root(start), {'loops': []})['loops'].append(loop)
    for key, part in parts.items():
        part['triangles'] = np.array([t for t in triangles.tolist() if root(t[0]) == key], dtype=np.int64)
    return list(parts.values())


def length(points):
    closed = np.vstack([points, points[:1]])
    return float(np.linalg.norm(np.diff(closed, axis=0), axis=1).sum())


def split_loop(loop, place):
    """A closed loop cut at its two ends across the face (least and most x): the upper and the lower chain, each from the corner
    nearer the nose to the far one."""
    x = place[loop][:, 0]
    low, high = int(np.argmin(x)), int(np.argmax(x))
    first, second = min(low, high), max(low, high)
    chains = []
    for chain in (loop[first:second + 1], loop[second:] + loop[:first + 1]):
        if abs(place[chain[0]][0]) > abs(place[chain[-1]][0]):
            chain = chain[::-1]
        chains.append(chain)
    if place[chains[0]][:, 2].mean() < place[chains[1]][:, 2].mean():
        chains.reverse()
    return chains[0], chains[1]


def chain_at(points, xs, lowest):
    """A chain of points (across, up, forward) where it crosses each across place: its up and forward there; of several crossings
    the lowest or the highest."""
    out = np.full((len(xs), 2), np.nan)
    for index, x in enumerate(xs):
        best = None
        for j in range(len(points) - 1):
            a, b = points[j], points[j + 1]
            if a[0] == b[0] or (a[0] - x) * (b[0] - x) > 0:
                continue
            value = a[1:] + (x - a[0]) / (b[0] - a[0]) * (b[1:] - a[1:])
            if best is None or (value[0] < best[0] if lowest else value[0] > best[0]):
                best = value
        if best is not None:
            out[index] = best
    return out


def cut_at(corners, xs, lowest):
    """Triangles (T, 3, 3 of across, up, forward) cut at each across place: the lowest or the highest point of the cut, its up and
    forward; nan where nothing is cut."""
    out = np.full((len(xs), 2), np.nan)
    low = corners[:, :, 0].min(1)
    high = corners[:, :, 0].max(1)
    for index, x in enumerate(xs):
        hit = corners[(low <= x) & (high >= x)]
        if len(hit) == 0:
            continue
        points = []
        for i in range(3):
            a, b = hit[:, i], hit[:, (i + 1) % 3]
            crossing = ((a[:, 0] - x) * (b[:, 0] - x) <= 0) & (a[:, 0] != b[:, 0])
            a, b = a[crossing], b[crossing]
            share = ((x - a[:, 0]) / (b[:, 0] - a[:, 0]))[:, None]
            points.append(a[:, 1:] + share * (b[:, 1:] - a[:, 1:]))
        points = np.concatenate(points)
        if len(points):
            out[index] = points[np.argmin(points[:, 0]) if lowest else np.argmax(points[:, 0])]
    return out


def first_hits(groups, xs, heights):
    """What a viewer straight in front sees first at each across place and height: the index of the group of triangles (T, 3, 3
    of across, up, forward; of two at one depth the later group wins), -1 nothing. A group with a facing (1 or -1: which way
    its triangles' fronts turn) is drawn one-sided, as the skin is."""
    corners = []
    kinds = []
    for kind, (local, facing) in enumerate(groups):
        if facing:
            local = local[np.cross(local[:, 1] - local[:, 0], local[:, 2] - local[:, 0])[:, 2] * facing > 0]
        local = local.copy()
        local[:, :, 2] += kind * 1e-5
        corners.append(local)
        kinds.append(np.full(len(local), kind))
    corners = np.concatenate(corners)
    kinds = np.concatenate(kinds)
    low = corners[:, :, 0].min(1)
    high = corners[:, :, 0].max(1)
    seen = np.full((len(xs), len(heights)), -1)
    for index, x in enumerate(xs):
        crossing = (low <= x) & (high >= x)
        if not crossing.any():
            continue
        a, b, c = corners[crossing, 0], corners[crossing, 1], corners[crossing, 2]
        det = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
        flat = np.abs(det) < 1e-12
        det = np.where(flat, 1.0, det)
        px = x - a[:, 0]
        py = heights[:, None] - a[None, :, 1]
        v = (px[None, :] * (c[:, 1] - a[:, 1])[None, :] - py * (c[:, 0] - a[:, 0])[None, :]) / det[None, :]
        w = ((b[:, 0] - a[:, 0])[None, :] * py - (b[:, 1] - a[:, 1])[None, :] * px[None, :]) / det[None, :]
        inside = (v >= 0) & (w >= 0) & (v + w <= 1) & ~flat[None, :]
        depth = np.where(inside, a[None, :, 2] + v * (b[:, 2] - a[:, 2])[None, :] + w * (c[:, 2] - a[:, 2])[None, :], -np.inf)
        first = depth.argmax(1)
        hit = np.isfinite(depth.max(1))
        seen[index, hit] = kinds[crossing][first[hit]]
    return seen


def wave_of(xs, heights):
    good = ~np.isnan(heights)
    if good.sum() < 5:
        return {'rms_mm': None, 'peak_to_peak_mm': None}
    rest = heights[good] - np.polyval(np.polyfit(xs[good], heights[good], 2), xs[good])
    return {'rms_mm': round(float(np.sqrt((rest ** 2).mean())), 3), 'peak_to_peak_mm': round(float(rest.max() - rest.min()), 3)}


def mean_of(values, mask):
    chosen = values[mask & ~np.isnan(values)]
    return None if len(chosen) == 0 else round(float(chosen.mean()), 3)


def listed(values, digits=3):
    return [None if np.isnan(v) else round(float(v), digits) for v in values]


def uv_points(uv, triangles, points):
    """Each texture point as a triangle of the skin and its three weights; None where no triangle has it."""
    a, b, c = uv[triangles[:, 0]], uv[triangles[:, 1]], uv[triangles[:, 2]]
    low = np.minimum(np.minimum(a, b), c)
    high = np.maximum(np.maximum(a, b), c)
    found = []
    for point in points:
        point = np.asarray(point, dtype=np.float64)
        maybe = np.nonzero((low[:, 0] <= point[0]) & (high[:, 0] >= point[0]) & (low[:, 1] <= point[1]) & (high[:, 1] >= point[1]))[0]
        hit = None
        for t in maybe:
            edge1, edge2 = b[t] - a[t], c[t] - a[t]
            det = edge1[0] * edge2[1] - edge1[1] * edge2[0]
            if abs(det) < 1e-14:
                continue
            rel = point - a[t]
            v = (rel[0] * edge2[1] - rel[1] * edge2[0]) / det
            w = (edge1[0] * rel[1] - edge1[1] * rel[0]) / det
            if v >= -1e-6 and w >= -1e-6 and v + w <= 1 + 1e-6:
                hit = (int(t), np.array([1 - v - w, v, w]))
                break
        found.append(hit)
    return found


class Eye:
    """One eye: its axes, its opening and its lids, found on the open eye."""

    def __init__(self, side, place, skin, eyeball_triangles, outward, strip_part, strip_to_skin):
        self.side = side
        self.eyeball_triangles = eyeball_triangles
        self.across = np.array([1.0 if side == 'left' else -1.0, 0.0, 0.0])
        self.up = np.array([0.0, 0.0, 1.0])
        self.forward = np.array([0.0, 1.0, 0.0])
        # a triangle's front in these axes: they are a right hand's on one eye and a left hand's on the other
        self.facing = outward * (1.0 if np.cross(self.across, self.up) @ self.forward > 0 else -1.0)
        centre, radius = sphere_of(place[np.unique(eyeball_triangles)])
        self.origin = centre
        middle = self.local(place[skin].mean(1))
        self.near = skin[(np.abs(middle[:, 0]) < NEAR_ACROSS_CM) & (np.abs(middle[:, 1]) < NEAR_UP_CM) & (middle[:, 2] > -NEAR_BACK_CM)]

        # The opening of the open eye as the viewer sees it: where the eyeball shows, its ends across and its middle line.
        xs = np.arange(-2.2, 2.2, 0.02)
        heights = np.arange(RAY_LOW_MM, RAY_HIGH_MM, RAY_MM) / 10.0
        seen = first_hits([(self.local(place[self.near]), self.facing), (self.local(place[eyeball_triangles]), 0.0)], xs, heights) == 1
        shown = np.nonzero(seen.any(1))[0]
        if len(shown) < 10:
            fail('the %s eye shows no eyeball at the open moment: the lids cannot be found' % side)
        top = np.array([heights[np.nonzero(seen[i])[0].max()] for i in shown])
        bottom = np.array([heights[np.nonzero(seen[i])[0].min()] for i in shown])
        self.middle_xs = xs[shown]
        self.middle_line = (top + bottom) / 2.0
        inner_x, outer_x = xs[shown[0]], xs[shown[-1]]
        inner_up = self.middle_line[0]

        # The lids: the skin round the opening without the pocket behind the eyeball, over the middle line and under it.
        vertices = np.unique(self.near)
        distance = np.linalg.norm(place[vertices] - centre, axis=1)
        at = self.local(place[vertices])
        lid = distance >= radius - POCKET_CM
        over = at[:, 1] > np.interp(at[:, 0], self.middle_xs, self.middle_line)
        kind = np.zeros(len(place), dtype=np.int64)
        kind[vertices[lid & over]] = 1
        kind[vertices[lid & ~over]] = 2
        kinds = kind[self.near]
        self.upper = self.near[(kinds == 1).all(1)]
        self.lower = self.near[(kinds == 2).all(1)]

        # The rim's strip, where the mesh has one: its loops as chains of skin points, its triangles by lid.
        self.strip = None
        if strip_part is not None:
            loops = sorted(strip_part['loops'], key=lambda loop: -length(place[loop]))
            if len(loops) != 2:
                fail('the rim strip of the %s eye has %d edge loops, not a front and a back one' % (side, len(loops)))
            chains = {}
            chains['front_upper'], chains['front_lower'] = ([strip_to_skin[v] for v in chain] for chain in split_loop(loops[0], place))
            chains['back_upper'], chains['back_lower'] = ([strip_to_skin[v] for v in chain] for chain in split_loop(loops[1], place))
            upper = place[chains['front_upper'][1:-1]]
            lower = place[chains['front_lower'][1:-1]]
            rim = {'upper': [], 'lower': []}
            for triangle in strip_part['triangles'].tolist():
                points = [strip_to_skin[v] for v in triangle]
                middle = place[points].mean(0)
                nearer_upper = np.linalg.norm(upper - middle, axis=1).min() <= np.linalg.norm(lower - middle, axis=1).min()
                rim['upper' if nearer_upper else 'lower'].append(points)
            self.strip = {'chains': chains, 'rim': {lid: np.array(triangles, dtype=np.int64).reshape(-1, 3) for lid, triangles in rim.items()}}
        self.middle_xs = self.middle_xs - inner_x
        self.middle_line = self.middle_line - inner_up
        self.origin = centre + self.across * inner_x + self.up * inner_up
        self.width = float(outer_x - inner_x)

    def local(self, points):
        rel = points - self.origin
        return np.stack([rel @ self.across, rel @ self.up, rel @ self.forward], axis=-1)


def measure(eye, place, columns):
    xs = columns * eye.width
    heights = np.arange(RAY_LOW_MM, RAY_HIGH_MM, RAY_MM) / 10.0
    step_mm2 = eye.width * 10.0 * float(columns[1] - columns[0])
    middle = (columns >= 0.35) & (columns <= 0.65)
    inner = columns <= 0.25
    outer = columns >= 0.75

    groups = [(eye.local(place[eye.near]), eye.facing), (eye.local(place[eye.eyeball_triangles]), 0.0)]
    if eye.strip:
        groups += [(eye.local(place[eye.strip['rim']['upper']]), eye.facing), (eye.local(place[eye.strip['rim']['lower']]), eye.facing)]
    hits = first_hits(groups, xs, heights)
    eyeball = (hits == 1).sum(1) * RAY_MM

    upper = cut_at(eye.local(place[eye.upper]), xs, True) * 10.0
    lower = cut_at(eye.local(place[eye.lower]), xs, False) * 10.0
    opening = upper[:, 0] - lower[:, 0]
    crossing = np.fmax(-opening, 0.0)
    measured = ~np.isnan(opening)
    state = {
        'eyeball_seen_mm': listed(eyeball, 2),
        'opening_mm': listed(opening),
        'crossing_mm': listed(crossing),
        'upper_edge_mm': listed(upper[:, 0]),
        'lower_edge_mm': listed(lower[:, 0]),
        'eyeball_seen_inner_mm': mean_of(eyeball, inner),
        'eyeball_seen_middle_mm': mean_of(eyeball, middle),
        'eyeball_seen_outer_mm': mean_of(eyeball, outer),
        'eyeball_seen_most_mm': round(float(eyeball.max()), 2),
        'eyeball_seen_share': round(float((eyeball > GAP_MM).mean()), 3),
        'eyeball_seen_mm2': round(float(eyeball.sum() * step_mm2), 2),
        'opening_middle_mm': mean_of(opening, middle),
        'crossing_inner_mm': mean_of(crossing, inner),
        'crossing_middle_mm': mean_of(crossing, middle),
        'crossing_outer_mm': mean_of(crossing, outer),
        'crossing_most_mm': round(float(np.nanmax(crossing)), 3),
        'crossing_share': round(float((crossing[measured] > GAP_MM).mean()), 3),
        'wave_upper': wave_of(columns, upper[:, 0]),
        'wave_lower': wave_of(columns, lower[:, 0]),
    }
    drawn = {'xs': xs * 10.0, 'upper': upper[:, 0], 'lower': lower[:, 0], 'eyeball_seen': eyeball}
    edge = upper[:, 0]
    if eye.strip:
        at = {name: eye.local(place[chain]) for name, chain in eye.strip['chains'].items()}
        front_upper = chain_at(at['front_upper'], xs, True) * 10.0
        front_lower = chain_at(at['front_lower'], xs, False) * 10.0
        back_upper = chain_at(at['back_upper'], xs, True) * 10.0
        back_lower = chain_at(at['back_lower'], xs, False) * 10.0
        gap = front_upper[:, 0] - front_lower[:, 0]
        lead = front_upper[:, 1] - front_lower[:, 1]
        strip_crossing = np.fmax(np.fmax(front_lower[:, 0], back_lower[:, 0]) - np.fmin(front_upper[:, 0], back_upper[:, 0]), 0.0)
        state['rim'] = {
            'front_gap_mm': listed(gap),
            'lead_mm': listed(lead),
            'crossing_mm': listed(strip_crossing),
            'front_gap_middle_mm': mean_of(gap, middle),
            'front_gap_least_mm': round(float(np.nanmin(gap)), 3),
            'lead_middle_mm': mean_of(lead, middle),
            'crossing_most_mm': round(float(np.nanmax(strip_crossing)), 3),
            'wave_front_upper': wave_of(columns, front_upper[:, 0]),
            'wave_front_lower': wave_of(columns, front_lower[:, 0]),
        }
        for index, lid in enumerate(('upper', 'lower')):
            corners = eye.local(place[eye.strip['rim'][lid]])
            cross = np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]) * eye.facing
            area = np.linalg.norm(cross, axis=1) / 2.0
            along = corners[:, :, 0].mean(1) / eye.width
            keep = (along > 0.1) & (along < 0.9) & (area > 0)
            mean = cross[keep].sum(0)
            mean /= max(float(np.linalg.norm(mean)), 1e-12)
            state['rim'][lid] = {
                'area_mm2': round(float(area[keep].sum() * 100.0), 2),
                'faces_deg': round(float(np.degrees(np.arctan2(mean[2], -mean[1] if lid == 'upper' else mean[1]))), 1),
                'seen_mm2': round(float((hits == 2 + index).sum() * RAY_MM * step_mm2), 2),
            }
        for name, points in at.items():
            drawn[name] = points[:, :2] * 10.0
        edge = front_upper[:, 0]
    return state, drawn, edge


def draw(path, labels, drawn_all, widths):
    from PIL import Image, ImageDraw
    scale = 22.0   # pixels a mm
    tile_w, tile_h = int(36 * scale), int(22 * scale)
    sides = ['right', 'left']   # the viewer's view: the body's right eye is on the picture's left
    sheet = Image.new('RGB', (tile_w * len(sides), tile_h * len(labels)), 'white')
    for row, label in enumerate(labels):
        for column, side in enumerate(sides):
            drawn = drawn_all[side][row]
            tile = Image.new('RGB', (tile_w, tile_h), 'white')
            pen = ImageDraw.Draw(tile)
            sign = 1.0 if side == 'left' else -1.0
            start = 8.0 * scale if sign > 0 else tile_w - 8.0 * scale

            def at(point):
                # across runs from the inner corner outward: toward the picture's outside for both eyes
                return (start + sign * point[0] * scale, tile_h * 0.62 - point[1] * scale)
            for mm in range(-12, 14, 2):
                y = tile_h * 0.62 - mm * scale
                pen.line([(0, y), (tile_w, y)], fill=(236, 236, 236))
            # the eyeball the viewer sees, as a bar of its height at each column, set on the lower lid's edge
            for x, tall, low in zip(drawn['xs'], drawn['eyeball_seen'], drawn['lower']):
                if tall > 0 and not np.isnan(low):
                    foot, head = at((x, low)), at((x, low + tall))
                    pen.rectangle([foot[0] - 4, head[1], foot[0] + 4, foot[1]], fill=(70, 120, 230))
            for name, colour in (('back_upper', (170, 170, 170)), ('back_lower', (150, 200, 150)), ('front_lower', (60, 150, 60)), ('front_upper', (90, 90, 90))):
                if name in drawn:
                    pen.line([at(p) for p in drawn[name]], fill=colour, width=1)
            for name, colour in (('lower', (0, 120, 0)), ('upper', (0, 0, 0))):
                points = [at((x, h)) for x, h in zip(drawn['xs'], drawn[name]) if not np.isnan(h)]
                if len(points) > 1:
                    pen.line(points, fill=colour, width=3)
            if 'fold' in drawn:
                pen.line([at(p) for p in drawn['fold']], fill=(170, 90, 20), width=3)
            pen.text((6, 4), '%s eye, %s: black the upper lid\'s edge, green the lower lid\'s, blue the eyeball seen, brown the drawn fold; thin the rim\'s front and back edges; lines 2 mm'
                     % (side, label), fill=(0, 0, 0))
            pen.rectangle([0, 0, tile_w - 1, tile_h - 1], outline=(170, 170, 170))
            sheet.paste(tile, (column * tile_w, row * tile_h))
    sheet.save(path)


def find_eyes(ref, pos, sections, open_place):
    """The face's two eyes with their lids and rims, found on the open eye: the eyes by side, the skin's triangles, the rim
    strip's triangles (None on a mesh without one) and how far the strip's points leave the skin's at most, mm."""
    skin = find_section(sections, 'head')
    strip = find_section(sections, 'cartilage', needed=False)

    # Which way the skin's triangles face: by the sign of the volume they close.
    a, b, c = ref[skin[:, 0]], ref[skin[:, 1]], ref[skin[:, 2]]
    centre = ref[np.unique(skin)].mean(0)
    outward = 1.0 if float(np.einsum('ij,ij->i', a - centre, np.cross(b - centre, c - centre)).sum()) > 0 else -1.0

    # The strip's points are the skin's own in the reference pose: each strip vertex is the skin vertex at its place.
    strip_parts = {}
    strip_to_skin = {}
    strip_off_mm = None
    if strip is not None:
        skin_at = {}
        for vertex in np.unique(skin).tolist():
            skin_at.setdefault(tuple(np.round(ref[vertex] * 2000).astype(np.int64)), vertex)
        for vertex in np.unique(strip).tolist():
            key = tuple(np.round(ref[vertex] * 2000).astype(np.int64))
            if key not in skin_at:
                fail('a point of the rim strip is not a point of the skin in the reference pose: the rim cannot be found on this mesh')
            strip_to_skin[vertex] = skin_at[key]
        strip_off_mm = max(float(np.linalg.norm(place[list(strip_to_skin)] - place[list(strip_to_skin.values())], axis=1).max()) for place in pos) * 10.0
        parts = boundary_loops(strip)
        if len(parts) != 2:
            fail('the rim strip has %d parts, not one an eye' % len(parts))
        for part in parts:
            strip_parts['left' if open_place[part['loops'][0]][:, 0].mean() > 0 else 'right'] = part

    eyes = {}
    for name, triangles in sections.items():
        if name.lower().startswith('eyeleft') or name.lower().startswith('eyeright'):
            side = 'left' if open_place[np.unique(triangles)][:, 0].mean() > 0 else 'right'
            eyes[side] = Eye(side, open_place, skin, triangles, outward, strip_parts.get(side), strip_to_skin)
    if set(eyes) != {'left', 'right'}:
        fail('the face does not have a left and a right eyeball (sections "eyeLeft" and "eyeRight")')
    return eyes, skin, strip, strip_off_mm


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('run')
    parser.add_argument('--folds', default='')
    parser.add_argument('--out', default='')
    parser.add_argument('--columns', type=int, default=19)
    parser.add_argument('--label', default='')
    args = parser.parse_args()
    out_dir = args.out or args.run
    os.makedirs(out_dir, exist_ok=True)

    info, uv, ref, pos, sections = read_probe(args.run)
    labels = [moment['label'] or ('%g s' % moment['t']) for moment in info['moments']]
    if not labels:
        fail('the probe has no moment')
    open_index = labels.index('open') if 'open' in labels else 0
    open_place = pos[open_index]
    eyes, skin, strip, strip_off_mm = find_eyes(ref, pos, sections, open_place)

    fold_points = {}
    fold_note = ''
    if args.folds:
        spec = json.load(open(args.folds, encoding='utf-8'))
        for fold in spec.get('folds', []):
            found = uv_points(uv, skin, fold['line'])
            if any(hit is None for hit in found):
                fold_note = 'a point of "%s" lies on no triangle of the skin' % fold['name']
                continue
            where = np.array([(open_place[skin[t]] * weights[:, None]).sum(0) for t, weights in found])
            fold_points['left' if where[:, 0].mean() > 0 else 'right'] = found

    columns = np.linspace(0.05, 0.95, args.columns)
    middle = (columns >= 0.35) & (columns <= 0.65)
    result = {'ok': True, 'mesh': info.get('mesh', ''), 'label': args.label, 'run': os.path.abspath(args.run), 'vertices': int(len(ref)),
              'morph_targets': info.get('morph_targets', 0), 'columns': [round(float(c), 4) for c in columns], 'moments': labels,
              'open': labels[open_index], 'rim_strip': strip is not None,
              'strip_off_skin_mm': None if strip_off_mm is None else round(strip_off_mm, 4), 'folds': args.folds, 'eyes': {}}
    if fold_note:
        result['folds_note'] = fold_note
    drawn_all = {}
    lines = []
    for side in ('right', 'left'):
        eye = eyes[side]
        kept = []
        drawn_all[side] = []
        for index in range(len(labels)):
            place = pos[index]
            state, drawn, edge = measure(eye, place, columns)
            state = dict({'label': labels[index], 't': info['moments'][index]['t']}, **state)
            fold = None
            if side in fold_points:
                where = eye.local(np.array([(place[skin[t]] * weights[:, None]).sum(0) for t, weights in fold_points[side]])) * 10.0
                good = ~np.isnan(edge)
                over = where[:, 1] - np.interp(where[:, 0], columns[good] * eye.width * 10.0, edge[good])
                inside = (where[:, 0] >= columns[0] * eye.width * 10.0) & (where[:, 0] <= columns[-1] * eye.width * 10.0)
                fold = (where, over, inside)
                drawn['fold'] = where[:, :2]
            kept.append((state, fold, edge))
            drawn_all[side].append(drawn)
        open_state, open_fold, open_edge = kept[open_index]
        for state, fold, edge in kept:
            state['upper_edge_down_mm'] = round(float(np.nanmean((open_edge - edge)[middle])), 3)
            if fold is not None:
                where, over, inside = fold
                state['fold'] = {
                    'over_edge_mm': round(float(over[inside].mean()), 3),
                    'over_edge_least_mm': round(float(over[inside].min()), 3),
                    'moved_mm': round(float(np.linalg.norm(where - open_fold[0], axis=1).mean()), 3),
                    'down_mm': round(float((open_fold[0][:, 1] - where[:, 1]).mean()), 3),
                }
        result['eyes'][side] = {'width_mm': round(eye.width * 10.0, 2), 'states': [state for state, fold, edge in kept]}
        for state, fold, edge in kept:
            text = '  %-5s %-11s eyeball seen: inner %4.2f, middle %4.2f, outer %4.2f mm (most %4.2f, over %3.0f%% of the width)' % (
                side, state['label'], state['eyeball_seen_inner_mm'], state['eyeball_seen_middle_mm'], state['eyeball_seen_outer_mm'],
                state['eyeball_seen_most_mm'], state['eyeball_seen_share'] * 100)
            text += '; lids crossed: inner %4.2f, middle %4.2f, outer %4.2f mm (most %4.2f, over %3.0f%%)' % (
                state['crossing_inner_mm'], state['crossing_middle_mm'], state['crossing_outer_mm'], state['crossing_most_mm'], state['crossing_share'] * 100)
            text += '; edges\' wave %4.2f / %4.2f mm' % (state['wave_upper']['peak_to_peak_mm'] or 0, state['wave_lower']['peak_to_peak_mm'] or 0)
            text += '; upper edge down %5.2f mm' % state['upper_edge_down_mm']
            if 'rim' in state:
                rim = state['rim']
                text += '; rim: front edges %+5.2f mm apart in the middle, wave %4.2f / %4.2f, faces %+4.0f / %+4.0f deg, %4.1f / %4.1f mm2 seen' % (
                    rim['front_gap_middle_mm'], rim['wave_front_upper']['peak_to_peak_mm'] or 0, rim['wave_front_lower']['peak_to_peak_mm'] or 0,
                    rim['upper']['faces_deg'], rim['lower']['faces_deg'], rim['upper']['seen_mm2'], rim['lower']['seen_mm2'])
            if 'fold' in state:
                text += '; fold %5.2f mm over the edge, down %5.2f' % (state['fold']['over_edge_mm'], state['fold']['down_mm'])
            lines.append(text)

    json.dump(result, open(os.path.join(out_dir, 'lids.json'), 'w', encoding='utf-8'), indent=1)
    try:
        draw(os.path.join(out_dir, 'lids.png'), labels, drawn_all, {side: eyes[side].width for side in eyes})
        picture = os.path.join(out_dir, 'lids.png')
    except ImportError:
        picture = '(no picture: PIL is not installed)'

    shut = labels.index('shut') if 'shut' in labels else len(labels) - 1
    verdict = []
    for side in ('right', 'left'):
        state = result['eyes'][side]['states'][shut]
        verdict.append('%s eye the eyeball seen %.2f mm at most (over %.0f%% of the width), the lids crossed %.2f and %.2f mm toward the corners, %.2f in the middle' % (
            side, state['eyeball_seen_most_mm'], state['eyeball_seen_share'] * 100, state['crossing_inner_mm'], state['crossing_outer_mm'], state['crossing_middle_mm']))
    print('FACE PROBE OK: %s%s, %d moments; at "%s": %s' % (
        os.path.basename(result['mesh']).split('.')[0], (' (' + args.label + ')') if args.label else '', len(labels), labels[shut], '; '.join(verdict)))
    print('  wave: upper / lower edge, peak to peak without its parabola; rim (a face with the rim\'s strip): upper / lower lid, 0 deg faces the other lid, 90 the viewer')
    for line in lines:
        print(line)
    if strip is None:
        print('  the face has no rim strip (a section "cartilage"): its front and back edges and the rim are not measured')
    if fold_note:
        print('  folds: ' + fold_note)
    print('  %s' % os.path.join(out_dir, 'lids.json'))
    print('  %s' % picture)


if __name__ == '__main__':
    main()
