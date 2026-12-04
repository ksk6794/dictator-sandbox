r"""How much of each texel of the skin round the eyes the open eye shows, against a closing one (docs/face.md, part F2).
  python Tools/python/lid_zone.py <run dir with face_probe.bin> --out <shown.png> [--size 4096] [--picture <png>] [--under <texture>]
The run is one of a scenario with "body.face_probe" whose moment "open" is the open eye and whose moments named by --later
(default "blink 0.5,blink 0.75,shut") are the closing one (Tools\face-probe.ps1 leaves such runs under
Saved\Matrix\face_probe). The delivered head had its eyes open: the upper lid's skin lay gathered in a slit under the
fold, was hardly photographed, and its texels hold what the bake smeared into them. They show when the lid comes down and its
skin spreads. Which texels those are is read from the mesh, not drawn by hand: every texel of the skin near an eye is a point
of the posed face, looked at from a fan of directions in front of the face (FAN_YAW by FAN_PITCH degrees). A viewer sees it
when its triangle faces him and nothing nearer covers it (the skin is drawn one-sided, as the renderer draws it; the eyeball
covers what is behind it), and it then gives him its triangle's area for a texel times the cosine of the facing. A texel's
share is the most it gives on the open eye over the most it gives in the later moments.
Written: the share as a picture of the texture's size (8 bit: 0 the open eye shows nothing of the texel, 255 as much as the
closing one or more, and 255 wherever there is no skin near an eye), and with --picture the eyes' part of --under with the
share under 1 drawn red over it. Prints LID ZONE OK with the texels under a half by eye. Reads only."""

import argparse
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import face_probe as probe  # noqa: E402

Image.MAX_IMAGE_PIXELS = None

FAN_YAW = np.arange(-60, 61, 15)      # degrees to either side of straight in front
FAN_PITCH = np.arange(-45, 46, 15)    # degrees from below to above
NEAR_ACROSS_CM = 3.2                  # the skin looked at: this far to either side of the eyeball's centre,
NEAR_UP_CM = 3.0                      # this far over and under it,
NEAR_BACK_CM = 1.2                    # and no farther behind it
PIXEL_CM = 0.008                      # the depth picture's pixel: under a texel of the 4096 map (about 0.01 cm)
FACING = 0.12                         # a triangle turned less than this toward the viewer (the cosine) is not seen
BIAS_CM = 0.003                       # a point this far behind what the depth picture has is still the same surface


def fail(text):
    print('LID ZONE ERROR: ' + text)
    sys.exit(2)


def texels_of(uv, triangles, size):
    """Every texel centre a triangle covers in the texture: the texel's row and column, the triangle and its three weights."""
    a, b, c = (uv[triangles[:, k]] * size - 0.5 for k in range(3))
    x0 = np.floor(np.minimum(np.minimum(a[:, 0], b[:, 0]), c[:, 0])).astype(np.int64)
    x1 = np.ceil(np.maximum(np.maximum(a[:, 0], b[:, 0]), c[:, 0])).astype(np.int64)
    y0 = np.floor(np.minimum(np.minimum(a[:, 1], b[:, 1]), c[:, 1])).astype(np.int64)
    y1 = np.ceil(np.maximum(np.maximum(a[:, 1], b[:, 1]), c[:, 1])).astype(np.int64)
    wide, tall = x1 - x0 + 1, y1 - y0 + 1
    count = wide * tall
    tri = np.repeat(np.arange(len(triangles)), count)
    within = np.arange(count.sum()) - np.repeat(np.cumsum(count) - count, count)
    px = x0[tri] + within % wide[tri]
    py = y0[tri] + within // wide[tri]
    e1, e2 = (b - a)[tri], (c - a)[tri]
    det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]
    ok = np.abs(det) > 1e-12
    det = np.where(ok, det, 1.0)
    rx, ry = px - a[tri, 0], py - a[tri, 1]
    v = (rx * e2[:, 1] - ry * e2[:, 0]) / det
    w = (e1[:, 0] * ry - e1[:, 1] * rx) / det
    inside = ok & (v >= -1e-6) & (w >= -1e-6) & (v + w <= 1 + 1e-6) & (px >= 0) & (py >= 0) & (px < size) & (py < size)
    weights = np.stack([1 - v - w, v, w], -1)[inside]
    return py[inside], px[inside], tri[inside], weights


def depth_picture(corners, low, shape):
    """The nearest depth at each pixel centre of triangles given as (T, 3, 3) of right, up, toward the viewer; -inf nothing."""
    a, b, c = corners[:, 0], corners[:, 1], corners[:, 2]
    x0 = np.clip(np.ceil((corners[:, :, 0].min(1) - low[0]) / PIXEL_CM).astype(np.int64), 0, shape[1])
    x1 = np.clip(np.floor((corners[:, :, 0].max(1) - low[0]) / PIXEL_CM).astype(np.int64) + 1, 0, shape[1])
    y0 = np.clip(np.ceil((corners[:, :, 1].min(1) - low[1]) / PIXEL_CM).astype(np.int64), 0, shape[0])
    y1 = np.clip(np.floor((corners[:, :, 1].max(1) - low[1]) / PIXEL_CM).astype(np.int64) + 1, 0, shape[0])
    wide, tall = np.maximum(x1 - x0, 0), np.maximum(y1 - y0, 0)
    count = wide * tall
    tri = np.repeat(np.arange(len(corners)), count)
    within = np.arange(count.sum()) - np.repeat(np.cumsum(count) - count, count)
    px = x0[tri] + within % np.maximum(wide[tri], 1)
    py = y0[tri] + within // np.maximum(wide[tri], 1)
    e1, e2 = (b - a)[tri], (c - a)[tri]
    det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]
    ok = np.abs(det) > 1e-14
    det = np.where(ok, det, 1.0)
    rx = low[0] + px * PIXEL_CM - a[tri, 0]
    ry = low[1] + py * PIXEL_CM - a[tri, 1]
    v = (rx * e2[:, 1] - ry * e2[:, 0]) / det
    w = (e1[:, 0] * ry - e1[:, 1] * rx) / det
    inside = ok & (v >= 0) & (w >= 0) & (v + w <= 1)
    depth = a[tri, 2] + v * e1[:, 2] + w * e2[:, 2]
    picture = np.full(shape[0] * shape[1], -np.inf)
    np.maximum.at(picture, (py * shape[1] + px)[inside], depth[inside])
    return picture.reshape(shape)


def seen_from(points, normals, skin_corners, skin_normals, ball_corners, yaws, pitches):
    """How squarely a viewer sees each point from the best of the directions (degrees from straight in front: +y, x to the
    side, z up): the cosine between its triangle's front and the way to the viewer, 0 where no direction sees it."""
    seen = np.zeros(len(points))
    for yaw in np.radians(yaws):
        for pitch in np.radians(pitches):
            toward = np.array([np.sin(yaw) * np.cos(pitch), np.cos(yaw) * np.cos(pitch), np.sin(pitch)])
            right = np.cross(toward, [0.0, 0.0, 1.0])
            right /= np.linalg.norm(right)
            up = np.cross(right, toward)
            axes = np.stack([right, up, toward], -1)
            front = skin_normals @ toward > 0
            corners = np.concatenate([skin_corners[front] @ axes, ball_corners @ axes])
            low = corners[:, :, :2].reshape(-1, 2).min(0) - PIXEL_CM
            high = corners[:, :, :2].reshape(-1, 2).max(0) + PIXEL_CM
            shape = (int((high[1] - low[1]) / PIXEL_CM) + 2, int((high[0] - low[0]) / PIXEL_CM) + 2)
            picture = depth_picture(corners, low, shape)
            at = points @ axes
            fx = np.clip(np.floor((at[:, 0] - low[0]) / PIXEL_CM).astype(np.int64), 0, shape[1] - 2)
            fy = np.clip(np.floor((at[:, 1] - low[1]) / PIXEL_CM).astype(np.int64), 0, shape[0] - 2)
            # the four pixel centres round the point: it is covered only where all four have something nearer
            nearest = np.minimum(np.minimum(picture[fy, fx], picture[fy, fx + 1]), np.minimum(picture[fy + 1, fx], picture[fy + 1, fx + 1]))
            facing = normals @ toward
            seen = np.maximum(seen, np.where((facing > FACING) & (at[:, 2] >= nearest - BIAS_CM), facing, 0.0))
    return seen


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('run')
    parser.add_argument('--out', required=True)
    parser.add_argument('--size', type=int, default=4096)
    parser.add_argument('--later', default='blink 0.5,blink 0.75,shut')
    parser.add_argument('--picture', default='')
    parser.add_argument('--under', default='')
    args = parser.parse_args()

    info, uv, ref, pos, sections = probe.read_probe(args.run)
    labels = [moment['label'] or ('%g s' % moment['t']) for moment in info['moments']]
    later = [label.strip() for label in args.later.split(',') if label.strip()]
    for label in ['open'] + later:
        if label not in labels:
            fail('the run has no moment "%s" (it has: %s)' % (label, ', '.join(labels)))
    skin = probe.find_section(sections, 'head')
    a, b, c = ref[skin[:, 0]], ref[skin[:, 1]], ref[skin[:, 2]]
    centre = ref[np.unique(skin)].mean(0)
    outward = 1.0 if float(np.einsum('ij,ij->i', a - centre, np.cross(b - centre, c - centre)).sum()) > 0 else -1.0

    size = args.size
    given_open = np.zeros((size, size))
    given_later = np.zeros((size, size))
    said = []
    for name, ball in sections.items():
        if not (name.lower().startswith('eyeleft') or name.lower().startswith('eyeright')):
            continue
        place = pos[labels.index('open')]
        side = 'left' if place[np.unique(ball)][:, 0].mean() > 0 else 'right'
        eye_centre, _ = probe.sphere_of(place[np.unique(ball)])
        middle = place[skin].mean(1) - eye_centre
        near = skin[(np.abs(middle[:, 0]) < NEAR_ACROSS_CM) & (np.abs(middle[:, 2]) < NEAR_UP_CM) & (middle[:, 1] > -NEAR_BACK_CM)]
        rows, cols, tri, weights = texels_of(uv, near, size)
        ua, ub, uc = (uv[near[:, k]] * size for k in range(3))
        texels = np.abs((ub - ua)[:, 0] * (uc - ua)[:, 1] - (ub - ua)[:, 1] * (uc - ua)[:, 0]) / 2.0
        for label in ['open'] + later:
            place = pos[labels.index(label)]
            corners = place[near]
            cross = outward * np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0])
            area = np.linalg.norm(cross, axis=1) / 2.0
            normals = cross / np.maximum(2.0 * area[:, None], 1e-12)
            points = (corners[tri] * weights[:, :, None]).sum(1)
            facing = seen_from(points, normals[tri], corners, normals, place[ball], FAN_YAW, FAN_PITCH)
            # a texel two triangles share along their edge gives what the better of the two does
            np.maximum.at(given_open if label == 'open' else given_later, (rows, cols), facing * (area / np.maximum(texels, 1e-9))[tri])
        mine = np.zeros((size, size), dtype=bool)
        mine[rows, cols] = True
        half = mine & (given_later > 0) & (given_open < 0.5 * given_later)
        said.append('%s eye %d texels of skin, %d of them shown under a half' % (side, int(mine.sum()), int(half.sum())))
    if not said:
        fail('the face has no eyeball (sections "eyeLeft" and "eyeRight")')
    share = np.where(given_later > 0, np.clip(given_open / np.maximum(given_later, 1e-12), 0.0, 1.0), 1.0)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    Image.fromarray((share * 255.0 + 0.5).astype(np.uint8)).save(args.out, optimize=True)

    if args.picture:
        rows, cols = np.nonzero(share < 1.0)
        box = (max(cols.min() - 20, 0), max(rows.min() - 20, 0), min(cols.max() + 20, size), min(rows.max() + 20, size))
        under = Image.open(args.under).convert('RGB').resize((size, size)) if args.under else Image.new('RGB', (size, size), (60, 60, 60))
        under = np.asarray(under.crop(box), dtype=np.float32)
        hidden = (1.0 - share[box[1]:box[3], box[0]:box[2]])[..., None] * 0.7
        drawn = Image.fromarray((under * (1 - hidden) + np.array([255.0, 30.0, 30.0]) * hidden).astype(np.uint8))
        sheet = Image.new('RGB', (drawn.width, drawn.height * 2 + 6), (0, 0, 0))
        sheet.paste(Image.fromarray(under.astype(np.uint8)), (0, 0))
        sheet.paste(drawn, (0, drawn.height + 6))
        sheet.save(args.picture)
    print('LID ZONE OK: %s, the open eye against %s; %s; %s' % (info.get('mesh', ''), ', '.join(later), '; '.join(said), args.out))


if __name__ == '__main__':
    main()
