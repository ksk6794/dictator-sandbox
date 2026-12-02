"""A haircut grown as strands on a face mesh by a spec (Blender, background), written as an Alembic groom for Unreal.
  blender -b --python Tools/python/hair_groom.py -- <face.fbx> <spec.json> <out dir> [preview]
The face is the built MetaHuman face as Tools/metahuman-head.ps1 -Steps texout writes it (its LOD0; the skin is the slot with
the most vertices). The head's frame is measured on it: the top, the ears (skin that stands out of the head's side), the middle
from front to back. Every place on the skin is given a density, a length and a direction by the spec's zones (Specs/hair):
the horseshoe of the sides and the back, the sparse top and crown, the bare forehead and recessions; roots are drawn by that
density, each strand grown along the skin, lifted a little at the root and then lying on it. Writes <out dir>/hair.abc (one
curves object; groom_color in linear colour, three floats a point; per point the radius, as Unreal's widths), <out dir>/hair_report.json
(the head's frame, the strands, the density reached by zone as a share of the spec's full density) and, with "preview",
Cycles pictures of the head with its hair from five sides (preview_<view>.png, preview_sheet.png). Units: the mesh's (m)."""

import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree

argv = sys.argv[sys.argv.index("--") + 1:]
FACE, SPEC, OUT = (os.path.abspath(a) for a in argv[:3])
PREVIEW = "preview" in argv[3:]
os.makedirs(OUT, exist_ok=True)
spec = json.load(open(SPEC, encoding="utf-8"))
rng = np.random.default_rng(spec["seed"])
report = {"face": FACE, "spec": SPEC}

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=FACE)
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
face = next((o for o in meshes if o.name.endswith("_LOD0")), meshes[0])
for o in meshes:
    if o is not face:
        bpy.data.objects.remove(o)
mw = np.array(face.matrix_world)
co = np.empty(len(face.data.vertices) * 3)
face.data.vertices.foreach_get("co", co)
V = co.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3]
face.data.calc_loop_triangles()
tri_all = np.array([tuple(t.vertices) for t in face.data.loop_triangles])
tri_poly = np.array([t.polygon_index for t in face.data.loop_triangles])
mat_index = np.array([p.material_index for p in face.data.polygons])
counts = {}
for p in face.data.polygons:
    counts.setdefault(p.material_index, set()).update(p.vertices)
skin_slot = max(counts, key=lambda k: len(counts[k]))
TRI = tri_all[mat_index[tri_poly] == skin_slot]
skin_v = np.array(sorted(counts[skin_slot]))
S = V[skin_v]
bvh = BVHTree.FromPolygons([Vector(v) for v in V], TRI.tolist())

# --- the head's frame
top = float(S[:, 2].max())
band = S[np.abs(S[:, 2] - (top - 0.075)) < 0.003]
y_front, y_back = float(band[:, 1].min()), float(band[:, 1].max())
yc = (y_front + y_back) / 2
half_depth = (y_back - y_front) / 2
half_width = float(np.abs(band[:, 0]).max())
cand = S[(S[:, 2] > top - 0.17) & (S[:, 2] < top - 0.07) & (S[:, 1] > yc - 0.045)]
ear = cand[np.abs(cand[:, 0]) > half_width + 0.004]
if len(ear) < 50:
    raise SystemExit(f"the ears were not found ({len(ear)} points out of the head's side)")
ear_top, ear_bottom = float(ear[:, 2].max()), float(ear[:, 2].min())
ear_y0, ear_y1 = float(ear[:, 1].min()), float(ear[:, 1].max())
CM_PER_DEG = half_width * 100 * math.pi / 180


def azimuth(x, y):
    return np.degrees(np.arctan2(np.abs(x), -(y - yc)))


phi_ear_front = float(azimuth(np.array([half_width]), np.array([ear_y0]))[0])
phi_ear_back = float(azimuth(np.array([half_width]), np.array([ear_y1]))[0])
crown = np.array([0.0, 0.0, ear_top + spec["top"]["crown_above_ear_cm"] / 100])
hit = bvh.ray_cast(Vector((0.0, y_back + 0.2, crown[2])), Vector((0, -1, 0)), 1.0)
crown = np.array(hit[0]) if hit[0] is not None else crown
report["frame_m"] = {"top": round(top, 4), "y_front": round(y_front, 4), "y_back": round(y_back, 4), "half_width": round(half_width, 4),
                     "ear_top": round(ear_top, 4), "ear_bottom": round(ear_bottom, 4), "ear_y": [round(ear_y0, 4), round(ear_y1, 4)],
                     "ear_deg": [round(phi_ear_front, 1), round(phi_ear_back, 1)], "crown": crown.round(4).tolist()}


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def noise_at(P, scale_cm, offset):
    return np.array([noise.noise(Vector(p * 100 / scale_cm + offset)) for p in P])


H = spec["horseshoe"]
T = spec["top"]
DN = spec["density"]
LEN = spec["length_mm"]


def zones(P):
    """Per point: the horseshoe's weight, the sideburn's, the crown's, the top's front factor, the density, the length range."""
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    phi = azimuth(x, y)
    hz = (z - ear_top) * 100
    edge = noise_at(P, 3.0, (0, 0, 0)) * H["edge_noise_cm"]
    edge2 = noise_at(P, 3.0, (17.3, 5.1, 2.2)) * H["edge_noise_cm"]
    tab = np.array(H["top_above_ear_cm"], float)
    zb = np.interp(phi, tab[:, 0], tab[:, 1]) + edge
    half = H["transition_cm"] / 2

    def s(v):
        return smooth(-half, half, v)

    phif = H["front_deg"] + H["front_recede_deg_per_cm"] * np.maximum(hz, 0)
    zl = np.where(phi > phi_ear_back,
                  np.interp(phi, [phi_ear_back, 180], [-H["below_ear_behind_cm"], -H["nape_below_ear_top_cm"]]),
                  -H["below_ear_behind_cm"]) + edge2
    behind_ear = smooth(-1.0, 1.0, (phi - phi_ear_back) * CM_PER_DEG)
    low_gate = np.maximum(behind_ear, smooth(-0.4, 0.4, hz))
    low = smooth(-H["nape_transition_cm"] / 2, H["nape_transition_cm"] / 2, hz - zl)
    horse = s(zb - hz) * s((phi - phif) * CM_PER_DEG + edge2) * low * low_gate
    sb = (smooth(-0.3, 0.3, (phi - (phi_ear_front - H["sideburn_width_deg"])) * CM_PER_DEG)
          * smooth(-0.3, 0.3, (phi_ear_front + 1.5 - phi) * CM_PER_DEG)
          * smooth(-0.3, 0.3, hz + H["sideburn_below_ear_top_cm"]) * (1 - smooth(-0.4, 0.4, hz - 1.0)))
    horse = np.maximum(horse, sb)
    m = H["ear_margin_cm"] / 100
    on_ear = (np.abs(x) > half_width - 0.012) & (y > ear_y0 - m) & (y < ear_y1 + m) & (z > ear_bottom - m) & (z < ear_top + m)
    horse = np.where(on_ear, 0.0, horse)
    # the top: sparse, thinning to the front, none on the forehead; the recessions; the crown
    f = (y - yc) / half_depth
    ff = smooth(T["front_fade"][0], T["front_fade"][1], f)
    top_d = DN["front_top"] + (DN["top"] - DN["front_top"]) * ff
    top_d *= smooth(T["forehead_end"], T["forehead_end"] + 0.06, f)
    rec = (smooth(T["recession_deg"][0] - 4, T["recession_deg"][0] + 4, phi) * (1 - smooth(T["recession_deg"][1] - 4, T["recession_deg"][1] + 4, phi))
           * smooth(T["recession_above_ear_cm"][0] - 0.5, T["recession_above_ear_cm"][0] + 0.5, hz)
           * (1 - smooth(T["recession_above_ear_cm"][1] - 0.5, T["recession_above_ear_cm"][1] + 0.5, hz)))
    top_d = top_d * (1 - rec) + DN["recessions"] * rec
    dist_crown = np.linalg.norm(P - crown, axis=1) * 100
    cw = 1 - smooth(0.6 * T["crown_radius_cm"], T["crown_radius_cm"], dist_crown)
    top_d = np.maximum(top_d, DN["crown"] * cw)
    top_gate = s(hz - (zb - 2 * half)) * np.where(on_ear, 0.0, 1.0)
    dens_h = np.interp(phi, [70, 100, 150], [DN["temples"], DN["above_ears"], DN["occiput"]])
    density = horse * dens_h + (1 - horse) * top_d * top_gate
    density *= 1 + DN["noise"] * noise_at(P, DN["noise_scale_cm"], (3.7, 9.1, 1.3))
    # the length's range
    lo_h = np.interp(phi, [70, 100, 150], [LEN["temples"][0], LEN["above_ears"][0], LEN["occiput"][0]])
    hi_h = np.interp(phi, [70, 100, 150], [LEN["temples"][1], LEN["above_ears"][1], LEN["occiput"][1]])
    lo_h = lo_h * (1 - sb) + LEN["sideburns"][0] * sb
    hi_h = hi_h * (1 - sb) + LEN["sideburns"][1] * sb
    # shorter toward the lower edge, so that the edge does not hang down as a fringe
    short = H["nape_length_share"] + (1 - H["nape_length_share"]) * low
    lo_h, hi_h = lo_h * short, hi_h * short
    lo_t = LEN["front_top"][0] + (LEN["top"][0] - LEN["front_top"][0]) * ff
    hi_t = LEN["front_top"][1] + (LEN["top"][1] - LEN["front_top"][1]) * ff
    lo_t = lo_t * (1 - cw) + LEN["crown"][0] * cw
    hi_t = hi_t * (1 - cw) + LEN["crown"][1] * cw
    lo = horse * lo_h + (1 - horse) * lo_t
    hi = horse * hi_h + (1 - horse) * hi_t
    return {"phi": phi, "hz": hz, "horse": horse, "sb": sb, "crown": cw, "front": ff, "rec": rec, "on_ear": on_ear,
            "density": np.clip(density, 0, 1), "len": (lo, hi)}


# --- roots: drawn on the skin by area at full density, kept by the density
A, B, C = V[TRI[:, 0]], V[TRI[:, 1]], V[TRI[:, 2]]
area = np.linalg.norm(np.cross(B - A, C - A), axis=1) / 2
centroids = (A + B + C) / 3
near_head = centroids[:, 2] > ear_bottom - 0.08
full = spec["strands_per_cm2_at_full"] * 1e4  # per m2
expected = area * full * near_head
n_tri = rng.poisson(expected)
idx = np.repeat(np.arange(len(TRI)), n_tri)
u, v = rng.random(len(idx)), rng.random(len(idx))
flip = u + v > 1
u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
cand = A[idx] + (B[idx] - A[idx]) * u[:, None] + (C[idx] - A[idx]) * v[:, None]
zc = zones(cand)
keep = rng.random(len(cand)) < zc["density"]
roots = cand[keep]
Z = {k: (val[keep] if isinstance(val, np.ndarray) else (val[0][keep], val[1][keep])) for k, val in zc.items()}
N = len(roots)
report["candidates"] = int(len(cand))
report["strands"] = N

# --- the density reached by zone: strands a cm2 there over the spec's full density
zt = zones(centroids[near_head])
area_n = area[near_head]


def zone_names(z):
    h = z["horse"]
    names = np.full(len(h), "", dtype=object)
    names[(h < 0.3) & (z["front"] < 0.3) & (z["hz"] > 3) & (z["phi"] < 45)] = "frontal"
    names[(h < 0.3) & (z["rec"] > 0.5)] = "recessions"
    names[(h < 0.3) & (z["front"] >= 0.3) & (z["crown"] < 0.5) & (z["hz"] > 5)] = "top"
    names[(h < 0.3) & (z["crown"] >= 0.5)] = "crown"
    names[(h >= 0.3) & (h < 0.7) & (z["hz"] > 0)] = "upper_sides"
    names[(h >= 0.7) & (z["phi"] < 80)] = "temples"
    names[(h >= 0.7) & (z["phi"] >= 80) & (z["phi"] < 130)] = "above_ears"
    names[(h >= 0.7) & (z["phi"] >= 130)] = "occiput"
    names[z["on_ear"]] = ""
    return names


tri_names = zone_names(zt)
root_names = zone_names(Z)
reached = {}
for name in ("frontal", "recessions", "top", "crown", "upper_sides", "temples", "above_ears", "occiput"):
    a_cm2 = float(area_n[tri_names == name].sum() * 1e4)
    n = int((root_names == name).sum())
    reached[name] = {"area_cm2": round(a_cm2, 1), "strands": n,
                     "share": round(n / (a_cm2 * spec["strands_per_cm2_at_full"]), 3) if a_cm2 > 0 else None}
report["reached"] = reached

# --- directions
FL = spec["flow"]
d_top = np.array([-FL["top_to_right"], FL["top_back"], 0.0])  # the character's right is -x, the back +y
d_top /= np.linalg.norm(d_top)
d_side = np.array([0.0, FL["side_back"], -FL["side_down"]])
d_side /= np.linalg.norm(d_side)
normals = np.array([np.array(bvh.find_nearest(Vector(r))[1]) for r in roots])
d = Z["horse"][:, None] * d_side + (1 - Z["horse"][:, None]) * d_top
# above and behind the ear the hair goes back round it
near_ear = (smooth(-0.5, 0.5, Z["phi"] - phi_ear_front + 4) * (1 - smooth(-0.5, 0.5, Z["phi"] - phi_ear_back - 6))
            * (1 - smooth(0.5, 2.5, Z["hz"])))[:, None]
d = d * (1 - near_ear) + near_ear * np.array([0.0, 1.0, -0.25])
rel = roots - crown
whorl = np.cross(normals, rel)
wn = np.linalg.norm(whorl, axis=1, keepdims=True)
whorl = np.where(wn > 1e-9, whorl / np.maximum(wn, 1e-9), d)
out_dir = rel / np.maximum(np.linalg.norm(rel, axis=1, keepdims=True), 1e-9)
d_wh = whorl + FL["whorl_out"] * out_dir
cw = Z["crown"][:, None]
d = d * (1 - cw) + d_wh * cw
spread = np.radians(rng.normal(0, FL["spread_deg"], N))


def tangent(vec, n):
    t = vec - np.dot(vec, n) * n
    l = np.linalg.norm(t)
    return t / l if l > 1e-9 else None


def rotate(vec, axis, ang):
    return vec * math.cos(ang) + np.cross(axis, vec) * math.sin(ang) + axis * np.dot(axis, vec) * (1 - math.cos(ang))


lo, hi = Z["len"]
lengths = (lo + (hi - lo) * rng.random(N)) / 1000
lies = rng.uniform(*spec["lie_mm"], N) / 1000
# a few hairs stand a little higher: lying all at one height, hair seen edge-on draws a clean line round the skull
stray = rng.random(N) < spec["stray_share"]
lies[stray] = rng.uniform(*spec["stray_lie_mm"], int(stray.sum())) / 1000
widths = rng.uniform(*spec["width_mm"], N) / 1000
lift = math.tan(math.radians(spec["lift_deg"]))
seg = spec["segment_mm"] / 1000
stiff = spec["stiffness"]
wave = math.radians(spec["flow"]["wave_deg"])
ear_box = (half_width - 0.012, ear_y0, ear_y1, ear_bottom, ear_top)
points, counts_out, radii, kept = [], [], [], []
for i in range(N):
    q0, n0, _, _ = bvh.find_nearest(Vector(roots[i]))
    q, n = np.array(q0), np.array(n0)
    t = tangent(d[i], n)
    if t is None:
        continue
    t = rotate(t, n, spread[i])
    nseg = max(spec["min_points"] - 1, int(round(lengths[i] / seg)))
    ds = lengths[i] / nseg
    pts = [q + n * 0.0001]
    s = 0.0
    want = d[i]
    for k in range(nseg):
        nxt = q + t * ds
        h = bvh.find_nearest(Vector(nxt))
        q, n = np.array(h[0]), np.array(h[1])
        if (abs(q[0]) > ear_box[0] and ear_box[1] < q[1] < ear_box[2] and ear_box[3] < q[2] < ear_box[4]) and len(pts) >= 3:
            break
        s += ds
        pts.append(q + n * (min(s * lift, lies[i]) + 0.0001))
        tt = tangent(stiff * t + (1 - stiff) * want, n)
        if tt is None:
            break
        t = rotate(tt, n, rng.normal(0, wave))
    if len(pts) < 3:
        continue
    m = len(pts)
    along = np.linspace(0, 1, m)
    points.append(np.array(pts))
    counts_out.append(m)
    radii.append(widths[i] / 2 * (1 - (1 - spec["tip_width_share"]) * along ** 1.5))
    kept.append(i)
kept = np.array(kept)
P = np.concatenate(points).astype(np.float32)
R = np.concatenate(radii).astype(np.float32)
report["strands_grown"] = len(kept)
report["points"] = int(len(P))
report["length_mm_median"] = round(float(np.median(lengths[kept]) * 1000), 1)

# --- colour: the spec's palette by share, each strand a little lighter or darker
def srgb_to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


pal = np.array([[int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)] for h, _ in spec["colors"]])
w = np.array([s for _, s in spec["colors"]], float)
pick = rng.choice(len(pal), size=len(kept), p=w / w.sum())
col = pal[pick] * (1 + rng.normal(0, spec["color_jitter"], (len(kept), 1)))
col = srgb_to_linear(np.clip(col, 0, 1))
report["colour_shares"] = {spec["colors"][k][0]: round(float((pick == k).mean()), 3) for k in range(len(pal))}

hair = bpy.data.hair_curves.new("hair")
hair.add_curves(counts_out)
hair.attributes["position"].data.foreach_set("vector", P.ravel())
hair.attributes.new("radius", "FLOAT", "POINT").data.foreach_set("value", R)
# Per point and in three components: Unreal's groom builder takes the colour of the points only, and its importer reads
# one, two or three components and drops Blender's colour type (RGBA, four).
# The Alembic export turns every vector from Z up to Y up, (x, y, z) to (x, z, -y): the colour is written turned the other
# way, (r, -b, g), to arrive as (r, g, b). The preview reads it through the same turn (preview_color).
point_col = np.repeat(col, counts_out, axis=0).astype(np.float32)
turned = np.stack([point_col[:, 0], -point_col[:, 2], point_col[:, 1]], axis=1)
hair.attributes.new("groom_color", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", turned.ravel())
hair.attributes.new("preview_color", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", point_col.ravel())
hair_obj = bpy.data.objects.new("hair", hair)
bpy.context.scene.collection.objects.link(hair_obj)

if PREVIEW:
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "OPTIX"
    prefs.get_devices()
    for dev in prefs.devices:
        dev.use = True
    scene.cycles.device = "GPU"
    scene.cycles.samples = 64
    scene.cycles.use_denoising = True
    scene.view_settings.view_transform = "AgX"
    scene.render.resolution_x = scene.render.resolution_y = 700
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.05, 0.06, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0
    skin = bpy.data.materials.new("skin")
    skin.use_nodes = True
    bsdf = skin.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (0.62, 0.42, 0.34, 1)
    bsdf.inputs["Roughness"].default_value = 0.5
    face.data.materials.clear()
    face.data.materials.append(skin)
    for p in face.data.polygons:
        p.use_smooth = True
    hm = bpy.data.materials.new("hair")
    hm.use_nodes = True
    nt = hm.node_tree
    for node in list(nt.nodes):
        if node.type != "OUTPUT_MATERIAL":
            nt.nodes.remove(node)
    hb = nt.nodes.new("ShaderNodeBsdfHairPrincipled")
    hb.parametrization = "COLOR"
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_type = "GEOMETRY"
    attr.attribute_name = "preview_color"
    nt.links.new(attr.outputs["Color"], hb.inputs["Color"])
    hb.inputs["Roughness"].default_value = 0.3
    nt.links.new(hb.outputs[0], nt.nodes["Material Output"].inputs["Surface"])
    hair.materials.append(hm)
    centre = Vector((0.0, yc, ear_top + 0.02))
    for name, loc, energy in (("key", (0.6, -1.0, 2.1), 30), ("fill", (-0.9, -0.8, 1.8), 10), ("rim", (0.0, 1.1, 2.0), 18), ("top", (0.0, 0.0, 2.6), 12)):
        ld = bpy.data.lights.new(name, "AREA")
        ld.energy = energy
        ld.size = 0.8
        lo_ = bpy.data.objects.new(name, ld)
        scene.collection.objects.link(lo_)
        lo_.location = loc
        lo_.rotation_euler = (centre - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    cam_data = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam_data.lens = 70
    views = {"front": (0, -0.75, 0.05), "quarter": (-0.53, -0.5, 0.12), "side": (-0.75, 0, 0.05), "back": (0.2, 0.72, 0.15),
             "top": (0.0, -0.25, 0.72)}
    images = []
    for name, off in views.items():
        cam.location = centre + Vector(off)
        cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(OUT, f"preview_{name}.png")
        bpy.ops.render.render(write_still=True)
        images.append(bpy.data.images.load(scene.render.filepath))
    w_, h_ = images[0].size
    sheet = bpy.data.images.new("sheet", w_ * len(images), h_)
    sheet.pixels = np.concatenate([np.array(im.pixels[:]).reshape(h_, w_, 4) for im in images], axis=1).ravel()
    sheet.filepath_raw = os.path.join(OUT, "preview_sheet.png")
    sheet.file_format = "PNG"
    sheet.save()

bpy.data.objects.remove(face)
for o in list(bpy.context.scene.objects):
    o.select_set(o is hair_obj)
abc = os.path.join(OUT, "hair.abc")
bpy.ops.wm.alembic_export(filepath=abc, selected=True, start=1, end=1, export_custom_properties=True, evaluation_mode="RENDER")
report["abc"] = abc
with open(os.path.join(OUT, "hair_report.json"), "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HAIR GROOM OK " + json.dumps({k: report[k] for k in ("strands_grown", "points", "reached")}))
