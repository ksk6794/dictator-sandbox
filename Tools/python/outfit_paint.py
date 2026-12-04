"""A garment's colour texture painted with a pixel camouflage (FR-68: the owner's photos of 4 December 2026, a field uniform in the
four-colour "digital flora"). Plain Python (numpy, scipy, Pillow), no editor: run by Tools/outfit-style.ps1 between the editor's
export and its apply.

    python outfit_paint.py <spec.json> <work dir>

The spec (Specs/clothes/<name>.json): "pattern" (the cloth: the size of a pixel, the size of a blot, each colour's share and
sRGB value, a seed) and "garments", each with the texture it is painted from ("source", the garment's own plain colour texture as
the editor exported it, <work>/textures/<asset>.png), the mesh its UVs are read from ("mesh", <work>/meshes/<asset>.obj) and
what of the source's shading is kept ("detail", 0 none to 1 all: the seams, the folds' shade and the wear are the source's
brightness over its own local mean). A garment with "tint" and no pattern is the source turned to that colour (the undershirt).
With "other", the outfit's second colouring of the garment, what is not cloth (where the two are alike: a zip, a button) is
kept as the source has it, or with "rest_tint" turned to that colour by its brightness.
A garment's "surface" writes its occlusion, roughness and metal texture anew ("source" to "output"): on the cloth no roughness
under "roughness_floor" and "metal" of the source's metal, so that a seam's stitches are as dull as the cloth; its "relief"
writes the normal map anew the same way, with the threads' ridges taken out (a thread is where the source is smoother than the
cloth about it by "thread_under").
A garment's "gain" makes all of it darker or lighter; its "neck" makes a stand collar a round neck (round_neck below).
A garment's "patches" are sewn on after the cloth: each a flat piece of one colour ("srgb") of "size_cm" on the cloth, a "box"
or an "oval", laid as the garment is seen from "view" (front, back, left, right) at "at" (across and up, the mesh's cm); with
"under_pieces_smaller_than_cm2" it is sewn on the garment's larger pieces alone, and a collar's tip that lies there lies over it;
with "lay": "cloth" it is cut square on the cloth itself, a rectangle in the texture along the length of the piece it lies on (a
sleeve's panel, which laid by the view is skewed on an arm that hangs), or with "length": "up" upright as the view has it, and
turned by "turn_deg" (a tape along the seam of the pocket's flap it lies on).

The cloth is one tile that repeats, drawn at the garment's own scale: the texture's texels a centimetre are measured on the mesh
(the area of its triangles in the texture over their area on the body), so a pixel of the camouflage is as wide on a sleeve as on
the back when the garment's UVs are laid at one scale, which the report says (the spread of texels a centimetre by triangle).

Writes <work>/painted/<output>.png for each garment, <work>/painted/tile.png (the cloth alone) and <work>/paint.json.
"""
import json
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

Image.MAX_IMAGE_PIXELS = None


def srgb_to_linear(c):
    c = np.asarray(c, dtype=np.float64)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def linear_to_srgb(c):
    c = np.clip(np.asarray(c, dtype=np.float64), 0.0, 1.0)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def hex_rgb(text):
    text = text.lstrip("#")
    return np.array([int(text[i:i + 2], 16) for i in (0, 2, 4)], dtype=np.float64) / 255.0


def cloth_tile(pattern):
    """The cloth as a grid of colour indices, one cell a pixel of the camouflage, repeating in both directions.
    Each colour after the first is laid where a smooth random field of its own is highest (blots of "blot_cm"), in the order the
    spec lists them, a later colour over an earlier one; the field carries a share of unsmoothed noise ("ragged"), which is what
    breaks a blot's edge into single pixels and scatters single pixels around it, as the printed cloth has."""
    cells = int(pattern["tile_cells"])
    rng = np.random.default_rng(int(pattern["seed"]))
    index = np.zeros((cells, cells), dtype=np.uint8)
    for number, colour in enumerate(pattern["colours"]):
        if number == 0:
            continue
        blot_cells = float(colour.get("blot_cm", pattern["blot_cm"])) / float(pattern["pixel_cm"])
        smooth = ndimage.gaussian_filter(rng.standard_normal((cells, cells)), blot_cells / 2.0, mode="wrap")
        # blots longer across the cloth than along it, as the print's are
        stretch = float(colour.get("stretch", pattern.get("stretch", 1.0)))
        if stretch != 1.0:
            smooth = ndimage.gaussian_filter(rng.standard_normal((cells, cells)),
                                             (blot_cells / 2.0 / stretch, blot_cells / 2.0 * stretch), mode="wrap")
        smooth /= smooth.std()
        ragged = float(colour.get("ragged", pattern.get("ragged", 0.3)))
        field = smooth + ragged * rng.standard_normal((cells, cells))
        threshold = np.quantile(field, 1.0 - float(colour["share"]))
        index[field > threshold] = number
    return index


def read_obj(obj_path):
    """A mesh as the editor wrote it: its points (x across, y up, z from back to front, cm), its texture coordinates and its
    triangles, each corner a point's and a texture coordinate's number."""
    vertices, uvs, faces = [], [], []
    with open(obj_path, "r", encoding="utf-8", errors="replace") as handle:
        for line in handle:
            if line.startswith("v "):
                vertices.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("vt "):
                uvs.append([float(x) for x in line.split()[1:3]])
            elif line.startswith("f "):
                corners = [part.split("/") for part in line.split()[1:]]
                for k in range(1, len(corners) - 1):
                    tri = (corners[0], corners[k], corners[k + 1])
                    if all(len(c) > 1 and c[1] for c in tri):
                        faces.append([[int(c[0]) - 1, int(c[1]) - 1] for c in tri])
    return np.array(vertices), np.array(uvs), np.array(faces)


# The sides a garment is looked at from: the mesh's axis that runs across the picture, its sign, and the axis toward the viewer
# with its sign. Up is the mesh's y in every one.
VIEWS = {"front": (0, 1.0, 2, 1.0), "back": (0, -1.0, 2, -1.0), "left": (2, -1.0, 0, 1.0), "right": (2, 1.0, 0, -1.0)}


def project(mesh, view, centre, half, step):
    """The garment seen from one side without perspective: for every cell of a grid on the picture's plane ("step" cm a cell,
    "half" cm each way from "centre", across and up) the texture coordinate of the surface nearest the viewer, NaN where there
    is none. What a patch is laid by: sewn on as seen from that side, over whichever pieces of the garment lie there."""
    vertices, uvs, faces = mesh
    across, across_sign, toward, toward_sign = VIEWS[view]
    points = vertices[faces[:, :, 0]]
    a = points[:, :, across] * across_sign - centre[0]
    b = points[:, :, 1] - centre[1]
    depth = points[:, :, toward] * toward_sign
    t = uvs[faces[:, :, 1]]
    columns = int(round(2 * half[0] / step))
    rows = int(round(2 * half[1] / step))
    best = np.full((rows, columns), -np.inf)
    out = np.full((rows, columns, 2), np.nan)
    inside = (a.max(axis=1) > -half[0]) & (a.min(axis=1) < half[0]) & (b.max(axis=1) > -half[1]) & (b.min(axis=1) < half[1])
    for k in np.nonzero(inside)[0]:
        c0 = max(int(np.floor((a[k].min() + half[0]) / step)), 0)
        c1 = min(int(np.ceil((a[k].max() + half[0]) / step)) + 1, columns)
        r0 = max(int(np.floor((b[k].min() + half[1]) / step)), 0)
        r1 = min(int(np.ceil((b[k].max() + half[1]) / step)) + 1, rows)
        if c1 <= c0 or r1 <= r0:
            continue
        ga, gb = np.meshgrid((np.arange(c0, c1) + 0.5) * step - half[0], (np.arange(r0, r1) + 0.5) * step - half[1])
        det = (b[k, 1] - b[k, 2]) * (a[k, 0] - a[k, 2]) + (a[k, 2] - a[k, 1]) * (b[k, 0] - b[k, 2])
        if abs(det) < 1e-12:
            continue
        w0 = ((b[k, 1] - b[k, 2]) * (ga - a[k, 2]) + (a[k, 2] - a[k, 1]) * (gb - b[k, 2])) / det
        w1 = ((b[k, 2] - b[k, 0]) * (ga - a[k, 2]) + (a[k, 0] - a[k, 2]) * (gb - b[k, 2])) / det
        w2 = 1.0 - w0 - w1
        z = w0 * depth[k, 0] + w1 * depth[k, 1] + w2 * depth[k, 2]
        hit = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6) & (z > best[r0:r1, c0:c1])
        best[r0:r1, c0:c1][hit] = z[hit]
        for axis in (0, 1):
            value = w0 * t[k, 0, axis] + w1 * t[k, 1, axis] + w2 * t[k, 2, axis]
            out[r0:r1, c0:c1, axis][hit] = value[hit]
    return out


def paint_patch(painted, shade, mesh, patch, size, density):
    """A patch sewn on the garment (a name tape, a sleeve's panel): a flat piece of one colour with a dark edge and a line of
    stitches inside it, laid as seen from one side ("view", "at" across and up in the mesh's cm) over whichever pieces of the
    garment lie there, of "size_cm" on the cloth itself: where the cloth leans from the view (a sleeve seen from the side) the
    patch is drawn that much shorter in the view. "shade" is what the cloth around it is shaded by, so a fold runs through it."""
    width, height = (float(x) for x in patch["size_cm"])
    if "under_pieces_smaller_than_cm2" in patch:
        # sewn on the garment's large pieces only: a collar's tip or a pocket's flap that lies over the place lies over the patch
        vertices, uvs, faces = mesh
        island = islands_of(mesh)
        corners = vertices[faces[:, :, 0]]
        area = 0.5 * np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]), axis=1)
        large = np.bincount(island, weights=area) >= float(patch["under_pieces_smaller_than_cm2"])
        mesh = (vertices, uvs, faces[large[island]])
    if patch.get("lay", "view") == "cloth":
        return paint_patch_on_cloth(painted, shade, mesh, patch, size)
    reach = 0.5 * float(np.hypot(width, height)) + 0.3
    centre = (float(patch["at"][0]), float(patch["at"][1]))
    # how many cm of cloth a cm of the view is, across and up: the texture's texels a cm of the view over those a cm of cloth
    coarse = project(mesh, patch["view"], centre, (reach, reach), 0.1) * size
    lean = []
    for axis in (1, 0):
        steps = np.linalg.norm(np.diff(coarse, axis=axis), axis=2) / 0.1
        steps = steps[np.isfinite(steps)]
        lean.append(float(np.clip(np.median(steps) / density, 1.0, 4.0)) if steps.size else 1.0)
    step = 0.4 / density / max(lean)
    uv = project(mesh, patch["view"], centre, (reach, reach), step)
    rows, columns = uv.shape[:2]
    a, b = np.meshgrid(((np.arange(columns) + 0.5) * step - reach) * lean[0], ((np.arange(rows) + 0.5) * step - reach) * lean[1])
    turn = np.radians(float(patch.get("turn_deg", 0.0)))
    along = a * np.cos(turn) + b * np.sin(turn)
    up = -a * np.sin(turn) + b * np.cos(turn)
    if patch.get("shape", "box") == "oval":
        inside = (1.0 - np.sqrt((along / (width / 2)) ** 2 + (up / (height / 2)) ** 2)) * min(width, height) / 2
    else:
        corner = float(patch.get("corner_cm", 0.3))
        qa, qb = np.abs(along) - (width / 2 - corner), np.abs(up) - (height / 2 - corner)
        inside = corner - (np.hypot(np.maximum(qa, 0.0), np.maximum(qb, 0.0)) + np.minimum(np.maximum(qa, qb), 0.0))
    hit = (inside > 0.0) & np.isfinite(uv[..., 0])
    gain = patch_gain(patch, inside)
    column = np.clip((uv[..., 0][hit] * size).astype(np.int64), 0, size - 1)
    row = np.clip(((1.0 - uv[..., 1][hit]) * size).astype(np.int64), 0, size - 1)
    painted[row, column] = srgb_to_linear(hex_rgb(patch["srgb"])) * (gain[hit] * shade[row, column])[:, None]
    return {"lean": lean, "texels": int(np.unique(row * size + column).size),
            "cells_off_the_garment": int((inside > 0.0).sum() - hit.sum())}


def patch_gain(patch, inside):
    """What a patch's colour is multiplied by, from how far inside its outline a place is (cm): a dark edge, a line of
    stitches inside it, rings."""
    gain = np.ones_like(inside)
    gain[inside < float(patch.get("edge_cm", 0.1))] = float(patch.get("edge_gain", 0.55))
    stitch = float(patch.get("stitch_cm", 0.3))
    gain[(inside >= stitch) & (inside < stitch + 0.07)] = float(patch.get("stitch_gain", 0.7))
    for ring in patch.get("rings_cm", []):
        gain[(inside >= ring) & (inside < ring + 0.12)] = float(patch.get("ring_gain", 1.25))
    return gain


def paint_patch_on_cloth(painted, shade, mesh, patch, size):
    """A patch cut square on the cloth itself ("lay": "cloth"), as a sewn one is: laid by the view, a panel on a sleeve is a
    rectangle only in the pose the mesh was written in, and a skewed one on an arm that hangs (the owner saw it on 4 December
    2026). The garment's pieces lie in the texture as the cloth's patterns do, nearly without stretch, so the patch is a
    rectangle in the texture: its middle where "view" and "at" point, on the one piece that lies there, its "size_cm" by
    the texels a centimetre of that piece's cloth is along and across the piece's own length (a sleeve's length), "turn_deg"
    from that length. With "length": "up" the patch's height runs along the view's up as it lies on the cloth instead (a tape
    on a pocket's flap, which is wider than it is long; "turn_deg" then lays the tape along the flap's seam, read from the
    report's "width_in_texture_deg" against the seam's line in the texture). The report says how far the cloth under the
    patch is from lying square in the texture."""
    vertices, uvs, faces = mesh
    width, height = (float(x) for x in patch["size_cm"])
    centre = (float(patch["at"][0]), float(patch["at"][1]))
    middle = project(mesh, patch["view"], centre, (0.3, 0.3), 0.1)
    middle = middle[np.isfinite(middle[..., 0])]
    if not len(middle):
        raise RuntimeError(f"patch {patch['name']}: no cloth at {centre} seen from {patch['view']}")
    column0, row0 = float(middle[:, 0].mean()) * size, (1.0 - float(middle[:, 1].mean())) * size
    points = vertices[faces[:, :, 0]]
    t = uvs[faces[:, :, 1]]
    texel = np.stack([t[:, :, 0] * size, (1.0 - t[:, :, 1]) * size], axis=2)
    area = 0.5 * np.linalg.norm(np.cross(points[:, 1] - points[:, 0], points[:, 2] - points[:, 0]), axis=1)
    centres = points.mean(axis=1)

    def weights_in(k, x, y):
        a, b, c = texel[k]
        det = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(det) < 1e-12:
            return None
        w0 = ((b[1] - c[1]) * (x - c[0]) + (c[0] - b[0]) * (y - c[1])) / det
        w1 = ((c[1] - a[1]) * (x - c[0]) + (a[0] - c[0]) * (y - c[1])) / det
        return w0, w1, 1.0 - w0 - w1

    under = None
    for k in range(len(faces)):
        w = weights_in(k, column0, row0)
        if w is not None and min(w) >= -1e-6:
            under = k
            break
    if under is None:
        raise RuntimeError(f"patch {patch['name']}: its middle is on no triangle of the texture")
    island = islands_of(mesh)
    piece = island == island[under]
    w = weights_in(under, column0, row0)
    point = w[0] * points[under, 0] + w[1] * points[under, 1] + w[2] * points[under, 2]
    # the piece's own length: the direction its area is spread along most, pointing up
    spread = centres[piece] - np.average(centres[piece], axis=0, weights=area[piece])
    length = np.linalg.eigh((spread * area[piece][:, None]).T @ spread)[1][:, -1]
    length = length if length[1] > 0 else -length
    if patch.get("length", "piece") == "up":
        length = np.array([0.0, 1.0, 0.0])
    # texels a cm of cloth along that length and across it, over the triangles the patch reaches
    reach = 0.5 * float(np.hypot(width, height)) + 0.5
    near = np.nonzero(piece & (np.linalg.norm(centres - point, axis=1) < reach))[0]
    alongs, acrosses = [], []
    for k in near:
        edges = np.stack([points[k, 1] - points[k, 0], points[k, 2] - points[k, 0]], axis=1)
        in_texture = np.stack([texel[k, 1] - texel[k, 0], texel[k, 2] - texel[k, 0]], axis=1)
        normal = np.cross(edges[:, 0], edges[:, 1])
        normal /= np.linalg.norm(normal)
        up = length - (length @ normal) * normal
        up /= np.linalg.norm(up)
        alongs.append(in_texture @ np.linalg.lstsq(edges, up, rcond=None)[0])
        acrosses.append(in_texture @ np.linalg.lstsq(edges, np.cross(normal, up), rcond=None)[0])
    alongs, acrosses = np.array(alongs), np.array(acrosses)
    along_t = np.average(alongs, axis=0, weights=area[near])
    across_t = np.average(acrosses, axis=0, weights=area[near])
    # square in the texture: across is along turned a quarter, with its own texels a cm
    quarter = np.array([-along_t[1], along_t[0]]) / np.linalg.norm(along_t)
    across_t = quarter * np.linalg.norm(across_t) * (1.0 if quarter @ across_t >= 0 else -1.0)
    angles = np.degrees(np.arctan2(alongs[:, 1], alongs[:, 0]))
    square = np.degrees(np.arccos(np.clip(np.einsum("ij,ij->i", alongs, acrosses)
                                          / np.linalg.norm(alongs, axis=1) / np.linalg.norm(acrosses, axis=1), -1.0, 1.0)))
    # the texels about the middle that lie on the piece, and where each is on the patch, cm
    span = int(np.ceil(reach * max(np.linalg.norm(along_t), np.linalg.norm(across_t)))) + 2
    c0, c1 = max(int(column0) - span, 0), min(int(column0) + span + 1, size)
    r0, r1 = max(int(row0) - span, 0), min(int(row0) + span + 1, size)
    gx, gy = np.meshgrid(np.arange(c0, c1) + 0.5, np.arange(r0, r1) + 0.5)
    on_piece = np.zeros(gx.shape, dtype=bool)
    for k in np.nonzero(piece & (texel[:, :, 0].max(axis=1) >= c0) & (texel[:, :, 0].min(axis=1) <= c1)
                        & (texel[:, :, 1].max(axis=1) >= r0) & (texel[:, :, 1].min(axis=1) <= r1))[0]:
        w = weights_in(k, gx, gy)
        if w is not None:
            on_piece |= (w[0] >= -1e-3) & (w[1] >= -1e-3) & (w[2] >= -1e-3)
    back = np.linalg.inv(np.stack([across_t, along_t], axis=1))
    a = back[0, 0] * (gx - column0) + back[0, 1] * (gy - row0)
    b = back[1, 0] * (gx - column0) + back[1, 1] * (gy - row0)
    turn = np.radians(float(patch.get("turn_deg", 0.0)))
    along = a * np.cos(turn) + b * np.sin(turn)
    up = -a * np.sin(turn) + b * np.cos(turn)
    if patch.get("shape", "box") == "oval":
        inside = (1.0 - np.sqrt((along / (width / 2)) ** 2 + (up / (height / 2)) ** 2)) * min(width, height) / 2
    else:
        corner = float(patch.get("corner_cm", 0.3))
        qa, qb = np.abs(along) - (width / 2 - corner), np.abs(up) - (height / 2 - corner)
        inside = corner - (np.hypot(np.maximum(qa, 0.0), np.maximum(qb, 0.0)) + np.minimum(np.maximum(qa, qb), 0.0))
    hit = (inside > 0.0) & on_piece
    gain = patch_gain(patch, inside)
    row, column = (gy[hit]).astype(np.int64), (gx[hit]).astype(np.int64)
    # the direction of the patch's width in the texture, as a line: degrees from the texture's rows, the right end down
    wide = across_t * np.cos(turn) + along_t * np.sin(turn)
    wide = wide if wide[0] >= 0 else -wide
    painted[row, column] = srgb_to_linear(hex_rgb(patch["srgb"])) * (gain[hit] * shade[row, column])[:, None]
    return {"lay": "cloth", "middle_texel": [round(column0), round(row0)], "middle_cm": [round(float(x), 1) for x in point],
            "length": [round(float(x), 2) for x in length],
            "width_in_texture_deg": round(float(np.degrees(np.arctan2(wide[1], wide[0]))), 2),
            "texels_per_cm": {"along": round(float(np.linalg.norm(along_t)), 1), "across": round(float(np.linalg.norm(across_t)), 1)},
            "cloth_under_it": {"triangles": int(len(near)),
                               "length_in_texture_deg": [round(float(angles.min()), 0), round(float(angles.max()), 0)],
                               "along_to_across_deg": [round(float(square.min()), 0), round(float(square.max()), 0)]},
            "texels": int(hit.sum()), "texels_off_the_piece": int(((inside > 0.0) & ~on_piece).sum())}


def texels_per_cm(obj_path, size):
    """The texture's texels a centimetre of the garment, from the mesh: for each triangle the root of its area in the texture
    over its area on the body. Returns the median over the surface (by area) and the 10th and 90th percentiles."""
    vertices, uvs, faces = read_obj(obj_path)
    p = vertices[faces[:, :, 0]]
    t = uvs[faces[:, :, 1]] * size
    area_body = 0.5 * np.linalg.norm(np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), axis=1)
    e1, e2 = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    area_texture = 0.5 * np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0])
    keep = (area_body > 1e-9) & (area_texture > 1e-9)
    density = np.sqrt(area_texture[keep] / area_body[keep])
    order = np.argsort(density)
    weight = np.cumsum(area_body[keep][order]) / area_body[keep].sum()
    at = lambda q: float(density[order][np.searchsorted(weight, q)])
    return {"median": at(0.5), "p10": at(0.1), "p90": at(0.9), "triangles": int(keep.sum()),
            "area_cm2": float(area_body[keep].sum()), "uv_share": float(area_texture[keep].sum() / size / size)}


def detail_of(source_linear, radius):
    """The source's shading: its brightness over its own mean nearby (the seams, the folds' shade, the wear), 1 on flat cloth."""
    luminance = source_linear @ np.array([0.2126, 0.7152, 0.0722])
    mean = ndimage.gaussian_filter(luminance, radius, mode="nearest")
    return luminance / np.maximum(mean, 1e-4)


def islands_of(mesh):
    """The mesh's pieces in the texture, a number for each triangle: triangles are of one piece where they share a texture
    coordinate (the editor writes every corner apart, so by its value)."""
    uvs, faces = mesh[1], mesh[2]
    parent = list(range(len(faces)))

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    first = {}
    for number, triangle in enumerate(faces):
        for corner in triangle:
            key = (round(float(uvs[corner[1], 0]), 5), round(float(uvs[corner[1], 1]), 5))
            if key in first:
                parent[root(number)] = root(first[key])
            else:
                first[key] = number
    return np.array([root(i) for i in range(len(faces))])


def texels_of(mesh, size):
    """Which triangle of the mesh each texel of the texture lies in (-1 outside every one) and where on the garment it is
    (the mesh's cm)."""
    vertices, uvs, faces = mesh
    owner = np.full((size, size), -1, dtype=np.int32)
    place = np.zeros((size, size, 3), dtype=np.float32)
    t = uvs[faces[:, :, 1]]
    tx, ty = t[:, :, 0] * size, (1.0 - t[:, :, 1]) * size
    points = vertices[faces[:, :, 0]]
    for k in range(len(faces)):
        c0, c1 = max(int(np.floor(tx[k].min())), 0), min(int(np.ceil(tx[k].max())) + 1, size)
        r0, r1 = max(int(np.floor(ty[k].min())), 0), min(int(np.ceil(ty[k].max())) + 1, size)
        det = (ty[k, 1] - ty[k, 2]) * (tx[k, 0] - tx[k, 2]) + (tx[k, 2] - tx[k, 1]) * (ty[k, 0] - ty[k, 2])
        if c1 <= c0 or r1 <= r0 or abs(det) < 1e-12:
            continue
        gx, gy = np.meshgrid(np.arange(c0, c1) + 0.5, np.arange(r0, r1) + 0.5)
        w0 = ((ty[k, 1] - ty[k, 2]) * (gx - tx[k, 2]) + (tx[k, 2] - tx[k, 1]) * (gy - ty[k, 2])) / det
        w1 = ((ty[k, 2] - ty[k, 0]) * (gx - tx[k, 2]) + (tx[k, 0] - tx[k, 2]) * (gy - ty[k, 2])) / det
        w2 = 1.0 - w0 - w1
        hit = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
        owner[r0:r1, c0:c1][hit] = k
        for axis in range(3):
            value = w0 * points[k, 0, axis] + w1 * points[k, 1, axis] + w2 * points[k, 2, axis]
            place[r0:r1, c0:c1, axis][hit] = value[hit]
    return owner, place


def round_neck(painted, garment, mesh, size, density, flat, work, out_dir):
    """A zipped stand collar made a T-shirt's round neck (the owner's word of 4 December 2026: the photos have a T-shirt under
    the jacket). "neck" in the spec: what of the garment lies above a plane through "front_cm" and "back_cm" (each how far
    forward and how high, the mesh's cm) is not drawn, by a mask the garment's material is given ("mask", white where the
    cloth is); so are the pieces smaller than "smaller_than_cm2" (the zip's puller). Under the cut a band of "rib_cm" is the
    neck's rib, a little darker with a seam under it. With "zip_half_cm" the zip under the collar goes too: that far each side
    of the middle of the front (and 0.3 cm more) the colour, the relief and the surface are the cloth's from beside the zip, as
    in a mirror at the strip's edge ("normal" and "orm": each the outfit's texture and the name of the one written). Returns
    what the report says of it."""
    neck = garment["neck"]
    vertices, uvs, faces = mesh
    points = vertices[faces[:, :, 0]]
    island = islands_of(mesh)
    area = 0.5 * np.linalg.norm(np.cross(points[:, 1] - points[:, 0], points[:, 2] - points[:, 0]), axis=1)
    small = np.zeros(len(faces), dtype=bool)
    for number in np.unique(island):
        if area[island == number].sum() < float(neck.get("smaller_than_cm2", 0.0)):
            small[island == number] = True
    owner, place = texels_of(mesh, size)
    on_mesh = owner >= 0
    (front_z, front_y), (back_z, back_y) = neck["front_cm"], neck["back_cm"]
    slope = (front_y - back_y) / (front_z - back_z)
    # how far under the cut a texel is, cm, along the plane's own normal
    under = ((front_y + (place[..., 2] - front_z) * slope) - place[..., 1]) / float(np.hypot(1.0, slope))
    under[on_mesh & small[np.maximum(owner, 0)]] = -1.0
    # a texel outside every triangle is as its nearest one is, so the texture's smaller copies keep the cut where it is
    nearest = ndimage.distance_transform_edt(~on_mesh, return_distances=False, return_indices=True)
    shown = under[nearest[0], nearest[1]] > 0.0
    Image.fromarray(np.repeat((shown * 255).astype(np.uint8)[..., None], 3, axis=2)).save(
        os.path.join(out_dir, neck["mask"] + ".png"))
    kept = on_mesh & (under > 0.0)
    report = {"shown_share_of_the_mesh": float(kept.sum() / max(on_mesh.sum(), 1)), "pieces_too_small": int(small.sum())}
    half = float(neck.get("zip_half_cm", 0.0))
    if half > 0.0:
        soft = 0.3
        edge = half + soft
        x = place[..., 0]
        strip = kept & (place[..., 2] > 0.0) & (np.abs(x) < edge)
        ys = place[..., 1][strip]
        # the piece of the garment the zip is on, seen from the front: where on the texture the cloth beside the zip is
        pieces = np.unique(island[owner[strip]])
        centre = (0.0, float(ys.min() + ys.max()) / 2.0)
        reach = (3.0 * edge, float(ys.max() - ys.min()) / 2.0 + 0.5)
        step = 0.5 / density
        seen = project((vertices, uvs, faces[np.isin(island, pieces)]), "front", centre, reach, step)
        row = np.clip(((ys - centre[1] + reach[1]) / step).astype(int), 0, seen.shape[0] - 1)
        sources = []
        for side in (-1.0, 1.0):
            # as in a mirror that stands at the strip's edge on that side
            across = side * (2.0 * edge - np.abs(x[strip]))
            column = np.clip(((across - centre[0] + reach[0]) / step).astype(int), 0, seen.shape[1] - 1)
            at = seen[row, column]
            found = ~np.isnan(at[:, 0])
            texel_row = np.clip(((1.0 - np.nan_to_num(at[:, 1])) * size).astype(int), 0, size - 1)
            texel_column = np.clip((np.nan_to_num(at[:, 0]) * size).astype(int), 0, size - 1)
            found &= kept[texel_row, texel_column] & ~strip[texel_row, texel_column]
            sources.append((texel_row, texel_column, found))
        # the two sides' cloth meets in the middle over twice "soft"
        right = np.clip(x[strip] / (2.0 * soft) + 0.5, 0.0, 1.0)
        right = np.where(sources[1][2], np.where(sources[0][2], right * right * (3.0 - 2.0 * right), 1.0), 0.0)[:, None]
        either = sources[0][2] | sources[1][2]
        rows, columns = np.nonzero(strip)
        rows, columns = rows[either], columns[either]

        def beside(texture):
            from_left = texture[sources[0][0], sources[0][1]]
            from_right = texture[sources[1][0], sources[1][1]]
            return (from_left * (1.0 - right) + from_right * right)[either]

        painted[rows, columns] = beside(painted.copy())
        for key in ("normal", "orm"):
            if key not in neck:
                continue
            texture = np.asarray(Image.open(os.path.join(work, "textures", neck[key][0] + ".png")).convert("RGB"), dtype=np.float32)
            texture[rows, columns] = beside(texture.copy())
            Image.fromarray((texture + 0.5).astype(np.uint8)).save(os.path.join(out_dir, neck[key][1] + ".png"))
        report["zip_texels"] = int(strip.sum())
        report["zip_texels_left_as_they_were"] = int((~either).sum())
    rib = float(neck.get("rib_cm", 0.0))
    if rib > 0.0:
        painted[kept & (under < rib)] *= float(neck.get("rib_gain", 0.85))
        painted[kept & (under >= rib) & (under < rib + 0.1)] *= float(neck.get("seam_gain", 0.65))
    return report


def main():
    spec_path, work = sys.argv[1], sys.argv[2]
    with open(spec_path, "r", encoding="utf-8") as handle:
        spec = json.load(handle)
    out_dir = os.path.join(work, "painted")
    os.makedirs(out_dir, exist_ok=True)
    pattern = spec["pattern"]
    index = cloth_tile(pattern)
    palette = np.array([srgb_to_linear(hex_rgb(c["srgb"])) for c in pattern["colours"]])
    shares = [float((index == i).mean()) for i in range(len(palette))]
    report = {"tile_cells": int(index.shape[0]), "shares": shares, "garments": {}}
    Image.fromarray((linear_to_srgb(palette[np.kron(index, np.ones((6, 6), dtype=np.uint8))]) * 255 + 0.5).astype(np.uint8)).save(
        os.path.join(out_dir, "tile.png"))
    for garment in spec["garments"]:
        source = np.asarray(Image.open(os.path.join(work, "textures", garment["source"] + ".png")).convert("RGB"),
                            dtype=np.float32) / 255.0
        size = source.shape[0]
        source_linear = srgb_to_linear(source)
        entry = {"size": size}
        if "tint" in garment:
            # the source turned to one colour: its brightness over its mean, times the colour
            luminance = source_linear @ np.array([0.2126, 0.7152, 0.0722])
            flat = srgb_to_linear(hex_rgb(garment["tint"]))
            painted = (luminance / max(float(np.median(luminance)), 1e-4))[..., None] ** float(garment.get("detail", 1.0)) * flat
            if "neck" in garment:
                obj_path = os.path.join(work, "meshes", garment["mesh"] + ".obj")
                density = texels_per_cm(obj_path, size)
                entry["texels_per_cm"] = density
                entry["neck"] = round_neck(painted, garment, read_obj(obj_path), size, density["median"], flat, work, out_dir)
        else:
            density = texels_per_cm(os.path.join(work, "meshes", garment["mesh"] + ".obj"), size)
            entry["texels_per_cm"] = density
            scale = float(garment.get("texels_per_cm", density["median"])) * float(pattern["pixel_cm"])  # texels a cell
            # the cloth's cell under each texel; the tile turned by "turn_deg" so that its grid is not the texture's
            angle = np.radians(float(garment.get("turn_deg", 0.0)))
            y, x = np.mgrid[0:size, 0:size].astype(np.float32)
            u = (x * np.cos(angle) + y * np.sin(angle)) / scale
            v = (-x * np.sin(angle) + y * np.cos(angle)) / scale
            cells = index.shape[0]
            cloth = palette[index[np.floor(v).astype(np.int64) % cells, np.floor(u).astype(np.int64) % cells]]
            entry["texels_per_cell"] = scale
            detail = detail_of(source_linear, float(garment.get("detail_radius_cm", 3.0)) * density["median"])
            strength = float(garment.get("detail", 1.0))
            painted = cloth * np.clip(detail, 0.0, float(garment.get("detail_max", 1.5)))[..., None] ** strength
            # the cloth's weave: the source's finest relief is in its normal map; nothing of it is added here
            if "other" in garment:
                # What is not cloth (a zip's teeth, a button) stays as the source has it: the outfit's own second colouring
                # of the garment ("other") differs from the source over the cloth and equals it there.
                other = np.asarray(Image.open(os.path.join(work, "textures", garment["other"] + ".png")).convert("RGB"),
                                   dtype=np.float32) / 255.0
                differs = ndimage.gaussian_filter(np.abs(source - other).mean(axis=2), float(garment.get("cloth_blur_px", 4.0)))
                low = float(garment.get("cloth_low", 0.006))
                is_cloth = np.clip((differs - low) / low, 0.0, 1.0)
                entry["cloth_share"] = float(is_cloth.mean())
                Image.fromarray((is_cloth * 255).astype(np.uint8)).resize((1024, 1024)).save(
                    os.path.join(out_dir, garment["output"] + "_cloth.png"))
                rest = source_linear
                if "rest_tint" in garment:
                    # and takes one colour for another by its own brightness: a white zip's tape and teeth in the cloth's olive
                    luminance = source_linear @ np.array([0.2126, 0.7152, 0.0722])
                    bright = float(np.quantile(luminance[is_cloth < 0.5], 0.9))
                    rest = srgb_to_linear(hex_rgb(garment["rest_tint"])) * np.clip(luminance / max(bright, 1e-4), 0.0, 1.5)[..., None]
                painted = rest + (painted - rest) * is_cloth[..., None]
            if "surface" in garment:
                # The cloth's surface made the cloth's all over (the outfit's occlusion, roughness, metal texture): its stitches are
                # smoother than the cloth, which in a lit room reads as a light thread. On the cloth no roughness under
                # "roughness_floor" and "metal" of the source's metal; what is not cloth stays as it is.
                surface = garment["surface"]
                orm = np.asarray(Image.open(os.path.join(work, "textures", surface["source"] + ".png")).convert("RGB"),
                                 dtype=np.float32)
                where = np.ones(orm.shape[:2], dtype=np.float32)
                if "other" in garment:
                    where = np.asarray(Image.fromarray((is_cloth * 255).astype(np.uint8)).resize(
                        (orm.shape[1], orm.shape[0]), Image.BILINEAR), dtype=np.float32) / 255.0
                if "relief" in surface:
                    # The threads stand out of the cloth in the normal map as well, and a lamp above draws each stitch as a
                    # light dash. A thread is where the source is smoother than the cloth about it by "thread_under"; there,
                    # and "thread_grow_texels" about it, the relief is the cloth's from beside the thread.
                    relief = surface["relief"]
                    normal = np.asarray(Image.open(os.path.join(work, "textures", relief["source"] + ".png")).convert("RGB"),
                                        dtype=np.float32)
                    if normal.shape != orm.shape:
                        raise RuntimeError(f"{relief['source']} and {surface['source']} are not of one size")
                    rough = orm[..., 1] / 255.0
                    about = ndimage.median_filter(rough[::2, ::2], 21)
                    about = np.repeat(np.repeat(about, 2, axis=0), 2, axis=1)[:rough.shape[0], :rough.shape[1]]
                    thread = ndimage.binary_dilation(rough < about - float(relief.get("thread_under", 0.06)),
                                                     iterations=int(relief.get("thread_grow_texels", 3)))
                    thread &= where > 0.5
                    beside = (~thread).astype(np.float32)
                    spread = float(relief.get("beside_texels", 6.0))
                    weight = np.maximum(ndimage.gaussian_filter(beside, spread), 1e-4)
                    cloths = np.stack([ndimage.gaussian_filter(normal[..., i] * beside, spread) / weight for i in range(3)],
                                      axis=2)
                    soft = np.clip(ndimage.gaussian_filter(thread.astype(np.float32), 1.0) * 1.5, 0.0, 1.0)
                    soft *= float(relief.get("share", 1.0))
                    normal += (cloths - normal) * soft[..., None]
                    Image.fromarray((np.clip(normal, 0.0, 255.0) + 0.5).astype(np.uint8)).save(
                        os.path.join(out_dir, relief["output"] + ".png"))
                    entry["relief"] = {"thread_texels_share": float(thread.mean())}
                dull = orm.copy()
                dull[..., 1] = np.maximum(orm[..., 1], 255.0 * float(surface.get("roughness_floor", 0.0)))
                dull[..., 2] = orm[..., 2] * float(surface.get("metal", 1.0))
                entry["surface"] = {"texels_changed_share": float(((np.abs(dull - orm).max(axis=2) > 1.0) & (where > 0.5)).mean())}
                orm += (dull - orm) * where[..., None]
                Image.fromarray((orm + 0.5).astype(np.uint8)).save(os.path.join(out_dir, surface["output"] + ".png"))
        if garment.get("patches"):
            mesh = read_obj(os.path.join(work, "meshes", garment["mesh"] + ".obj"))
            shade = np.clip(detail, 0.0, float(garment.get("detail_max", 1.5))) ** strength
            entry["patches"] = {patch["name"]: paint_patch(painted, shade, mesh, patch, size, density["median"])
                                for patch in garment["patches"]}
        # the whole garment darker or lighter, cloth, patches and zip alike ("gain", of the light it gives back)
        painted = painted * float(garment.get("gain", 1.0))
        image = (linear_to_srgb(painted) * 255 + 0.5).astype(np.uint8)
        Image.fromarray(image).save(os.path.join(out_dir, garment["output"] + ".png"))
        entry["mean_srgb"] = [int(c) for c in image.reshape(-1, 3).mean(axis=0)]
        report["garments"][garment["output"]] = entry
        print(garment["output"], entry)
    with open(os.path.join(work, "paint.json"), "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=2)


if __name__ == "__main__":
    main()
