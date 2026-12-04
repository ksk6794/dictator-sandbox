"""A garment's colour texture painted with a pixel camouflage (FR-68: the owner's photos of 4 December 2026, a field uniform in the
four-colour "digital flora"). Plain Python (numpy, scipy, Pillow), no editor: run by Tools/outfit-style.ps1 between the editor's
export and its apply.

    python outfit_paint.py <spec.json> <work dir>

The spec (Specs/clothes/<name>.json): "pattern" (the cloth: the size of a pixel, the size of a blot, each colour's share and
sRGB value, a seed) and "garments", each with the texture it is painted from ("source", the garment's own plain colour texture as
the editor exported it, <work>/textures/<asset>.png), the mesh its UVs are read from ("mesh", <work>/meshes/<asset>.obj) and
what of the source's shading is kept ("detail", 0 none to 1 all: the seams, the folds' shade and the wear are the source's
brightness over its own local mean). A garment with "tint" and no pattern is the source turned to that colour (the undershirt).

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


def texels_per_cm(obj_path, size):
    """The texture's texels a centimetre of the garment, from the mesh: for each triangle the root of its area in the texture
    over its area on the body. Returns the median over the surface (by area) and the 10th and 90th percentiles."""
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
    vertices, uvs, faces = np.array(vertices), np.array(uvs), np.array(faces)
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
                painted = source_linear + (painted - source_linear) * is_cloth[..., None]
        image = (linear_to_srgb(painted) * 255 + 0.5).astype(np.uint8)
        Image.fromarray(image).save(os.path.join(out_dir, garment["output"] + ".png"))
        entry["mean_srgb"] = [int(c) for c in image.reshape(-1, 3).mean(axis=0)]
        report["garments"][garment["output"]] = entry
        print(garment["output"], entry)
    with open(os.path.join(work, "paint.json"), "w", encoding="utf-8") as handle:
        json.dump(report, handle, indent=2)


if __name__ == "__main__":
    main()
