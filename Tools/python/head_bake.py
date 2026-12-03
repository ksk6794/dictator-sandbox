"""Head replacement: the freelancer's skin textures baked onto the MetaHuman face's own UVs (Blender, background).
  blender -b --python Tools/python/head_bake.py -- <head_source.blend> <fitted face.fbx> <T_Head_Normal.png>
      <Head_Neck_Mask.png> <mh BC.png> <mh N.png> <out dir> [size] [name=value ...]
options: normal_texels=32 (of the delivery's normal only what is finer than that many texels at 4096; 0 the whole map),
         tone=metahuman (the face's tone brought to the MetaHuman's) or tone=delivery (the delivery's own tone kept, and the
         MetaHuman's colour where it shows on the face, and the body with body_bc=<T_Body_BC.png>, brought to it instead:
         T_Body_BC.png is written, for metahuman-head.ps1 -Steps skin; its hue is the delivery's, its lightness
         tone_light=0.5 of the way from the MetaHuman's to the delivery's in the log: the delivery's albedo is three times
         the MetaHuman's, white under Unreal's light), brows=out (painted out) or brows=keep, colour_detail=1 (the share
         of the delivery's colour finer than some 3 mm that is kept: its colour has a cell pattern, as of a reptile's
         skin, with light baked in, that no normal map carries; 1 all of it)

head_source.blend  the delivery's head with its ears moved as the wrap's target (Tools/python/head_prepare.py), its UVs and
                   its BaseColor; the normal map (DirectX, green down) is given apart, as the delivery's file, and so is
                   the delivery's mask of the neck it painted from a sample of colour (Sources/Head_Neck_Mask.png, red)
fitted face.fbx    the MetaHuman's face fitted to that head (metahuman-head.ps1 -Steps export): LOD0, its skin (material 0)
mh BC.png, N.png   the built MetaHuman's own skin textures (metahuman-head.ps1 -Steps texout), on the same UVs

Written to <out dir>:
  T_Face_BC.png  sRGB, the delivery's colour projected onto the face's UVs (Cycles, selected to active), its brows painted
                 out, its tone brought to the MetaHuman's own (one gain a channel, the mean of the log over the face's skin,
                 then most of what is left of the difference over areas of a few centimetres, so that it meets the body,
                 whose texture the MetaHuman's matches, while its own pigment, pores and creases stay), and the
                 MetaHuman's own colour where the delivery has no skin (inside the mouth, the eyelids' inner rims), where
                 its neck was painted from a sample, and down the neck to the body's seam
  T_Face_N.png   linear, DirectX (green down) tangent-space normal of the delivery's own map (not the high-poly's, whose
                 28 um noise is no skin), blended the same way
  bake.json      the gains, the masks' coverage, the brows' texels; and pictures of the masks (mask_*.png)
The brows: the delivery painted them in; in a band over each eye (in the face's 3D, not its UVs) a texel darker than the
skin round it (a wide blur of the band with its dark texels left out) is painted with that skin, and its normal flattened."""

import json
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

argv = sys.argv[sys.argv.index("--") + 1:]
SOURCE, FACE, NORMAL, NECK_MASK, MH_BC, MH_N, OUT = [os.path.abspath(a) for a in argv[:7]]
extra = argv[7:]
SIZE = int(extra.pop(0)) if extra and extra[0].isdigit() else 4096
OPTIONS = {"normal_texels": "32", "tone": "metahuman", "brows": "out", "body_bc": "", "tone_light": "0.5", "colour_detail": "1"}
for item in extra:
    name, _, value = item.partition("=")
    if name not in OPTIONS:
        raise SystemExit(f"unknown option {name}: {sorted(OPTIONS)}")
    OPTIONS[name] = value
assert OPTIONS["tone"] in ("metahuman", "delivery") and OPTIONS["brows"] in ("out", "keep"), OPTIONS
os.makedirs(OUT, exist_ok=True)
report = {"source": SOURCE, "face": FACE, "size": SIZE, "options": OPTIONS}

# Where the delivery's skin is taken: within COVER_NEAR of its surface fully, none past COVER_FAR (metres), and only
# where the two surfaces face the same way.
COVER_NEAR, COVER_FAR = 0.0012, 0.003
# Down the neck the MetaHuman's own colour comes back, so that the face meets the body's texture without a seam (z, m).
NECK_LOW, NECK_HIGH = 1.385, 1.425
# The brows' band, in metres (Blender: x to the face's left, -y forward, z up): over each eye.
BROW_X = (0.004, 0.068)
BROW_Z = (1.5875, 1.607)
# The eyelids' inner rims lie on the delivery's eyeballs (the wrap slid them there), where its texture is the eye's:
# no cover within EYE_NEAR of an eye's centre, full past EYE_FAR (metres).
EYES = [((0.0278, -0.077, 1.58), 0.01215), ((-0.0278, -0.0769, 1.58), 0.01213)]
EYE_NEAR, EYE_FAR = 0.0015, 0.0035

bpy.ops.wm.open_mainfile(filepath=SOURCE)
scene = bpy.context.scene
source = bpy.data.objects["Export_Head_Neck"]
for o in list(bpy.data.objects):
    if o is not source:
        bpy.data.objects.remove(o, do_unlink=True)

before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=FACE)
face = None
for o in list(bpy.data.objects):
    if o in before:
        continue
    if o.type == "MESH" and o.name.endswith("_LOD0"):
        face = o
    else:
        bpy.data.objects.remove(o, do_unlink=True)
if face is None:
    raise RuntimeError("no LOD0 mesh in " + FACE)
face.parent = None
face.matrix_world = face.matrix_world  # keep the world placement once the armature is gone
bpy.context.view_layer.objects.active = face
for o in bpy.context.view_layer.objects:
    o.select_set(o is face)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
for modifier in list(face.modifiers):
    face.modifiers.remove(modifier)
# Only the skin (material 0): the teeth, the eyes and the rest have UVs of their own.
mesh = bmesh.new()
mesh.from_mesh(face.data)
bmesh.ops.delete(mesh, geom=[f for f in mesh.faces if f.material_index != 0], context="FACES")
bmesh.ops.delete(mesh, geom=[v for v in mesh.verts if not v.link_faces], context="VERTS")
mesh.to_mesh(face.data)
mesh.free()
# The normals of the shape itself, as the head_look pictures take them (an export carries those of the face it came from).
if face.data.has_custom_normals:
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
face.data.shade_smooth()
source.data.shade_smooth()
report["face_vertices"] = len(face.data.vertices)

# What of the face the delivery covers, and where the neck and the brows are, as vertex attributes baked to the UVs.
depsgraph = bpy.context.evaluated_depsgraph_get()
tree = BVHTree.FromObject(source, depsgraph)
cover = np.zeros(len(face.data.vertices), np.float32)
neck = np.zeros(len(face.data.vertices), np.float32)
brow = np.zeros(len(face.data.vertices), np.float32)
smooth = lambda t: t * t * (3 - 2 * t)
for v in face.data.vertices:
    p = v.co
    hit, normal, _, distance = tree.find_nearest(p)
    if hit is not None and normal.dot(v.normal) > 0.5:
        cover[v.index] = smooth(min(max((COVER_FAR - distance) / (COVER_FAR - COVER_NEAR), 0.0), 1.0))
    for centre, radius in EYES:
        gap = (p - Vector(centre)).length - radius
        cover[v.index] *= smooth(min(max((gap - EYE_NEAR) / (EYE_FAR - EYE_NEAR), 0.0), 1.0))
    neck[v.index] = smooth(min(max((p.z - NECK_LOW) / (NECK_HIGH - NECK_LOW), 0.0), 1.0))
    ax = abs(p.x)
    inside = min(ax - BROW_X[0], BROW_X[1] - ax, p.z - BROW_Z[0], BROW_Z[1] - p.z)
    brow[v.index] = smooth(min(max(inside / 0.004, 0.0), 1.0)) if p.y < 0.0 else 0.0
attribute = face.data.color_attributes.new("masks", "FLOAT_COLOR", "POINT")
attribute.data.foreach_set("color", np.stack([cover, neck, brow, np.ones_like(cover)], 1).ravel())
report["cover_vertices_full"] = int((cover > 0.99).sum())
report["cover_vertices_none"] = int((cover < 0.01).sum())

# Cycles on the graphics card when there is one.
scene.render.engine = "CYCLES"
try:
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA"):
        try:
            prefs.compute_device_type = kind
            prefs.get_devices()
            if any(d.type == kind for d in prefs.devices):
                for d in prefs.devices:
                    d.use = d.type == kind
                scene.cycles.device = "GPU"
                report["device"] = kind
                break
        except TypeError:
            continue
except KeyError:
    pass
scene.cycles.samples = 4
scene.render.bake.margin = 16
scene.render.bake.margin_type = "EXTEND"


def new_image(name, colour):
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=True, float_buffer=True)
    image.colorspace_settings.name = "Linear Rec.709" if colour else "Non-Color"
    image.generated_color = (0, 0, 0, 1)
    return image


def target_material(image):
    material = bpy.data.materials.new("bake_target")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    node = nodes.new("ShaderNodeTexImage")
    node.image = image
    nodes.active = node
    return material


def emission_from(material, socket):
    nodes, links = material.node_tree.nodes, material.node_tree.links
    out = next(n for n in nodes if n.bl_idname == "ShaderNodeOutputMaterial")
    emission = nodes.new("ShaderNodeEmission")
    links.new(socket, emission.inputs["Color"])
    links.new(emission.outputs["Emission"], out.inputs["Surface"])


def bake(kind, image, selected_to_active):
    face.data.materials.clear()
    face.data.materials.append(target_material(image))
    for o in bpy.context.view_layer.objects:
        o.select_set(o is face or (selected_to_active and o is source))
    bpy.context.view_layer.objects.active = face
    scene.render.bake.use_selected_to_active = selected_to_active
    scene.render.bake.cage_extrusion = 0.003
    scene.render.bake.max_ray_distance = 0.012
    if kind == "NORMAL":
        scene.render.bake.normal_space = "TANGENT"
        scene.render.bake.normal_r, scene.render.bake.normal_g, scene.render.bake.normal_b = "POS_X", "NEG_Y", "POS_Z"
    bpy.ops.object.bake(type=kind)
    return np.array(image.pixels[:], np.float32).reshape(SIZE, SIZE, 4)[:, :, :3]


# The source's colour, as emission (no light in it).
colour_image = next(i for i in bpy.data.images if i.name.startswith("T_Head_BaseColor"))
material = bpy.data.materials.new("bake_bc")
material.use_nodes = True
node = material.node_tree.nodes.new("ShaderNodeTexImage")
node.image = colour_image
emission_from(material, node.outputs["Color"])
source.data.materials.clear()
source.data.materials.append(material)
bc = bake("EMIT", new_image("bc", True), True)

# The source's normal: its map (DirectX: green turned back for Blender), on its own UVs.
normal_image = bpy.data.images.load(NORMAL)
normal_image.colorspace_settings.name = "Non-Color"
material = bpy.data.materials.new("bake_n")
material.use_nodes = True
nodes, links = material.node_tree.nodes, material.node_tree.links
principled = next(n for n in nodes if n.bl_idname == "ShaderNodeBsdfPrincipled")
node = nodes.new("ShaderNodeTexImage")
node.image = normal_image
split = nodes.new("ShaderNodeSeparateColor")
flip = nodes.new("ShaderNodeMath")
flip.operation = "SUBTRACT"
flip.inputs[0].default_value = 1.0
join = nodes.new("ShaderNodeCombineColor")
normal_map = nodes.new("ShaderNodeNormalMap")
normal_map.uv_map = source.data.uv_layers[0].name
links.new(node.outputs["Color"], split.inputs["Color"])
links.new(split.outputs[0], join.inputs[0])
links.new(split.outputs[1], flip.inputs[1])
links.new(flip.outputs[0], join.inputs[1])
links.new(split.outputs[2], join.inputs[2])
links.new(join.outputs["Color"], normal_map.inputs["Color"])
links.new(normal_map.outputs["Normal"], principled.inputs["Normal"])
source.data.materials.clear()
source.data.materials.append(material)
nrm = bake("NORMAL", new_image("n", False), True)

# The delivery's own mask of the neck it painted from a sample of colour.
neck_image = bpy.data.images.load(NECK_MASK)
neck_image.colorspace_settings.name = "Non-Color"
material = bpy.data.materials.new("bake_neck")
material.use_nodes = True
node = material.node_tree.nodes.new("ShaderNodeTexImage")
node.image = neck_image
emission_from(material, node.outputs["Color"])
source.data.materials.clear()
source.data.materials.append(material)
painted_neck = bake("EMIT", new_image("neck", False), True)[:, :, 0]

# The masks, from the face's own attribute (with the margin, so that a seam of the UVs does not fade to the
# MetaHuman's colour), and which texels the skin's triangles cover (without it).
def bake_self(socket_of, margin):
    material = bpy.data.materials.new("bake_self")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    emission_from(material, socket_of(nodes))
    image = new_image("self", False)
    image.generated_color = (0, 0, 0, 1)
    target = nodes.new("ShaderNodeTexImage")
    target.image = image
    nodes.active = target
    face.data.materials.clear()
    face.data.materials.append(material)
    for o in bpy.context.view_layer.objects:
        o.select_set(o is face)
    scene.render.bake.use_selected_to_active = False
    scene.render.bake.margin = margin
    bpy.ops.object.bake(type="EMIT")
    scene.render.bake.margin = 16
    return np.array(image.pixels[:], np.float32).reshape(SIZE, SIZE, 4)[:, :, :3]


def attribute_node(nodes):
    node = nodes.new("ShaderNodeAttribute")
    node.attribute_name = "masks"
    return node.outputs["Color"]


def white(nodes):
    node = nodes.new("ShaderNodeRGB")
    node.outputs[0].default_value = (1, 1, 1, 1)
    return node.outputs[0]


masks = bake_self(attribute_node, 16)
inside_uv = bake_self(white, 0)[:, :, 0] > 0.5
cover_tex, neck_tex, brow_tex = masks[:, :, 0], masks[:, :, 1], masks[:, :, 2]
report["uv_texels"] = int(inside_uv.sum())


def load_png(path):
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    if image.size[0] != SIZE:
        image.scale(SIZE, SIZE)
    return np.array(image.pixels[:], np.float32).reshape(SIZE, SIZE, 4)[:, :, :3]


to_linear = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
to_srgb = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.clip(c, 0, None) ** (1 / 2.4) - 0.055)
mh_bc = to_linear(load_png(MH_BC))
mh_n = load_png(MH_N)


def blur(image, radius):
    """A box blur three times over (about a Gaussian), radius in texels, edges clamped."""
    out = image.astype(np.float32)
    for _ in range(3):
        for axis in (0, 1):
            pad = [(0, 0)] * out.ndim
            pad[axis] = (radius + 1, radius)
            c = np.cumsum(np.pad(out, pad, mode="edge"), axis=axis)
            hi = np.take(c, np.arange(2 * radius + 1, c.shape[axis]), axis=axis)
            lo = np.take(c, np.arange(0, c.shape[axis] - 2 * radius - 1), axis=axis)
            out = (hi - lo) / (2 * radius + 1)
    return out


def fill_holes(image, known):
    """What is not known filled from what is, outward from it, coarse to fine (normalized blurs)."""
    known = known.astype(np.float32)
    fill = image * known[:, :, None]
    for radius in (4, 8, 16, 32, 64, 128):
        r = max(int(radius * scale), 1)
        w = blur(known, r)
        guess = blur(fill, r) / np.maximum(w, 1e-6)[:, :, None]
        take = (known < 0.5) & (w > 0.02)
        fill[take] = guess[take]
        known[take] = 1.0
    return fill


# The brows: in the band, the texels darker than the skin round them (the band's blur with the dark texels left out),
# widened a little; painted with the skin round them (a fill from outside inward, coarse to fine) and the grain of the
# delivery's own forehead just above (its pigment and pores, relative to its blur), and the MetaHuman's normal there.
scale = SIZE / 4096
COLOUR_DETAIL = float(OPTIONS["colour_detail"])
if COLOUR_DETAIL < 1:
    valid = (cover_tex > 0.99) & inside_uv
    filled = fill_holes(bc, valid)
    low_c = blur(filled, max(int(32 * scale), 1))
    rel = np.clip(filled / np.maximum(low_c, 1e-4), 0.3, 3.0)
    bc = np.where(valid[:, :, None], low_c * rel ** COLOUR_DETAIL, bc)
    report["colour_detail"] = COLOUR_DETAIL
raw_bc = bc.copy()
lum_w = np.array([0.2126, 0.7152, 0.0722], np.float32)
luminance = bc @ lum_w
band = brow_tex > 0.01
hair = np.zeros(luminance.shape, np.float32)
for _ in range(3):
    keep = (band & (hair < 0.5)).astype(np.float32)
    r = max(int(32 * scale), 2)
    background = blur(bc * keep[:, :, None], r) / (blur(keep, r) + 1e-6)[:, :, None]
    hair = np.clip((0.90 - luminance / np.maximum(background @ lum_w, 1e-4)) / 0.10, 0.0, 1.0) * band
hair = np.clip(blur(hair, max(int(6 * scale), 1)) * 2.5, 0, 1)
hair = np.clip(blur(hair, max(int(4 * scale), 1)) * 1.5, 0, 1) * brow_tex
low = blur(fill_holes(bc, (hair < 0.01) & (cover_tex > 0.99) & inside_uv), max(int(8 * scale), 1))
above = np.roll(bc, -int(220 * scale), axis=0)
grain = np.clip(above / np.maximum(blur(above, max(int(8 * scale), 1)), 1e-4), 0.7, 1.4)
# Not where the forehead above is itself a brow (above an eyelid's crease).
grain = np.where((np.roll(hair, -int(220 * scale), axis=0) < 0.05)[:, :, None], grain, 1.0)
painted = low * grain
if OPTIONS["brows"] == "out":
    bc = bc * (1 - hair[:, :, None]) + painted * hair[:, :, None]
    nrm = nrm * (1 - hair[:, :, None]) + mh_n * hair[:, :, None]
report["brow_texels"] = int((hair > 0.5).sum())

# The normal: of the delivery's map only what is finer than a few millimetres (pores, creases); what is broader is the
# shape, which the mesh has, and the map's broad part (made from the reference picture) draws ridges the head does not
# have (a groove over each temple). Where the delivery's map has little fine detail (the scalp) the MetaHuman's own
# fine detail is added, and its colour's grain with it.
NORMAL_DETAIL_TEXELS = int(OPTIONS["normal_texels"])
r = max(int((NORMAL_DETAIL_TEXELS or 32) * scale), 1)
d_xy = (nrm[:, :, :2] * 2 - 1) - blur(nrm[:, :, :2] * 2 - 1, r)
m_xy = (mh_n[:, :, :2] * 2 - 1) - blur(mh_n[:, :, :2] * 2 - 1, r)
energy = np.sqrt(blur((d_xy ** 2).sum(2), max(int(24 * scale), 1)))
mh_energy = np.sqrt(blur((m_xy ** 2).sum(2), max(int(24 * scale), 1)))
plain = np.clip(1 - energy / np.maximum(0.6 * mh_energy, 1e-4), 0, 1)
plain = blur(plain, max(int(16 * scale), 1))[:, :, None]
report["plain_share"] = round(float(plain[cover_tex > 0.99].mean()), 3)
# With the whole map (normal_texels=0) the delivery's broad part stays and the MetaHuman's fine detail fills in only where
# the delivery has none.
xy = (nrm[:, :, :2] * 2 - 1 if NORMAL_DETAIL_TEXELS == 0 else d_xy) + plain * m_xy
z = np.sqrt(np.clip(1 - (xy ** 2).sum(2, keepdims=True), 0.05, 1))
nrm = np.concatenate([xy, z], 2) * 0.5 + 0.5
mh_rel = mh_bc / np.maximum(blur(mh_bc, max(int(8 * scale), 1)), 1e-4)
bc = bc * (1 + plain * (np.clip(mh_rel, 0.6, 1.6) - 1))

# The tone: one gain a channel so that the mean of the log over the face's skin (fully covered, above the neck's blend,
# outside the brows) is the MetaHuman's.
own_neck = neck_tex * (1 - np.clip(painted_neck, 0, 1))
own = cover_tex * own_neck
skin = inside_uv & (own > 0.99) & (hair < 0.01)
eps = 1e-4
gain = np.exp(np.log(mh_bc[skin] + eps).mean(0) - np.log(bc[skin] + eps).mean(0))
report["gain_rgb"] = [round(float(g), 4) for g in gain]
report["mean_before_srgb"] = [round(float(x), 4) for x in to_srgb(np.exp(np.log(bc[skin] + eps).mean(0)))]
report["mean_mh_srgb"] = [round(float(x), 4) for x in to_srgb(np.exp(np.log(mh_bc[skin] + eps).mean(0)))]
if OPTIONS["tone"] == "delivery":
    # The other way round: the delivery's hue kept, its lightness brought part of the way to the MetaHuman's, and the
    # MetaHuman's colour (where it shows on the face, and the body) brought to that.
    lum = np.array([0.2126, 0.7152, 0.0722])
    mean_d = np.exp(np.log(bc[skin] + eps).mean(0))
    mean_m = np.exp(np.log(mh_bc[skin] + eps).mean(0))
    share = float(OPTIONS["tone_light"])
    k = float(np.exp(share * np.log(lum @ mean_d) + (1 - share) * np.log(lum @ mean_m)) / (lum @ mean_d))
    bc = bc * k
    # the gain from the band where the face's skin ends (the neck, the scalp's edge), where the two colours meet: the
    # MetaHuman's hue there is not its face's mean
    band = skin & (blur(skin.astype(np.float32), max(int(48 * scale), 2)) < 0.85)
    report["band_texels"] = int(band.sum())
    body_gain = np.exp(np.log(bc[band] + eps).mean(0) - np.log(mh_bc[band] + eps).mean(0))
    mh_bc = mh_bc * body_gain
    gain = 1 / body_gain
    report["face_scale"] = round(k, 4)
    report["body_gain_rgb"] = [round(float(g), 4) for g in body_gain]
    report["mean_target_srgb"] = [round(float(x), 4) for x in to_srgb(mean_d * k)]
else:
    bc = bc * gain
# What is left, over areas of a few centimetres (the face's island is some 40 cm across 4096 texels): most of it.
# All of it near where the MetaHuman's own skin takes over (no seam), three quarters inside the face.
TONE_SHARE = 0.75 + 0.25 * (1 - blur(skin.astype(np.float32), max(int(96 * scale), 2)))[:, :, None]
radius = max(int(48 * scale), 2)
w_tone = (skin.astype(np.float32))
local_mh = blur(mh_bc * w_tone[:, :, None], radius)
local_bc = blur(bc * w_tone[:, :, None], radius)
ratio = np.clip((local_mh + 1e-5) / (local_bc + 1e-5), 0.5, 2.0) ** TONE_SHARE
ratio = fill_holes(ratio, blur(w_tone, radius) > 0.3)
report["local_ratio_p5_p95"] = [[round(float(np.percentile(ratio[skin][:, c], q)), 3) for q in (5, 95)] for c in range(3)]
if OPTIONS["tone"] != "delivery":
    # (with tone=delivery the face keeps its own tone and the MetaHuman's colour, already brought to its mean, meets it
    # through the blend below: the local ratio, filled out past the skin, would whiten the neck)
    bc = bc * ratio

# Blend: the delivery where it covers the face above the neck's seam, the MetaHuman's own elsewhere. The weight is
# blurred a little so that the edge is no line.
# Sharp where the delivery has no skin (the mouth's and eyelids' insides), wide down the neck.
weight = blur(cover_tex, max(int(4 * scale), 1)) * blur(own_neck, max(int(32 * scale), 1))
weight = weight[:, :, None]
final_bc = bc * weight + mh_bc * (1 - weight)
n_mix = (nrm * 2 - 1) * weight + (mh_n * 2 - 1) * (1 - weight)
n_mix /= np.maximum(np.linalg.norm(n_mix, axis=2, keepdims=True), 1e-6)
final_n = n_mix * 0.5 + 0.5
report["weight_texels_full"] = int((weight[:, :, 0] > 0.99).sum())


def save(name, rgb, srgb):
    image = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
    image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
    data = np.ones((SIZE, SIZE, 4), np.float32)
    data[:, :, :3] = np.clip(to_srgb(rgb) if srgb else rgb, 0, 1)
    image.pixels.foreach_set(data.ravel())
    image.filepath_raw = os.path.join(OUT, name + ".png")
    image.file_format = "PNG"
    image.save()


save("T_Face_BC", final_bc, True)
if OPTIONS["tone"] == "delivery" and OPTIONS["body_bc"]:
    body = bpy.data.images.load(os.path.abspath(OPTIONS["body_bc"]))
    body.colorspace_settings.name = "sRGB"
    bw, bh = body.size
    raw = np.empty(bw * bh * 4, np.float32)
    body.pixels.foreach_get(raw)
    body_rgb = to_linear(raw.reshape(bh, bw, 4)[:, :, :3])
    del raw
    body_rgb = body_rgb / gain
    report["body_clipped_share"] = round(float((body_rgb > 1).any(2).mean()), 4)
    body_rgb = np.clip(body_rgb, 0, 1)
    out_image = bpy.data.images.new("T_Body_BC", bw, bh, alpha=False)
    out_image.colorspace_settings.name = "sRGB"
    data = np.ones((bh, bw, 4), np.float32)
    data[:, :, :3] = to_srgb(body_rgb)
    out_image.pixels.foreach_set(data.ravel())
    out_image.filepath_raw = os.path.join(OUT, "T_Body_BC.png")
    out_image.file_format = "PNG"
    out_image.save()
    report["body_size"] = [bw, bh]
elif os.path.exists(os.path.join(OUT, "T_Body_BC.png")) and not (
        OPTIONS["body_bc"] and os.path.samefile(os.path.abspath(OPTIONS["body_bc"]), os.path.join(OUT, "T_Body_BC.png"))):
    # an earlier bake's body colour is not this one's: metahuman-head.ps1 -Steps skin sets any it finds (audit 9; decision 264)
    os.remove(os.path.join(OUT, "T_Body_BC.png"))
    report["body_bc_removed"] = True
save("T_Face_N", final_n, False)
save("mask_weight", np.repeat(weight, 3, 2), False)
save("mask_brow", np.stack([hair, brow_tex * 0.5, np.zeros_like(hair)], 2), False)
save("raw_bc", raw_bc, True)
save("mask_plain", np.repeat(plain, 3, 2), False)
save("mask_brow_raw", raw_bc * (1 - 0.6 * brow_tex[:, :, None]) + np.stack([hair, 0 * hair, 0 * hair], 2) * 0.6, True)
save("mask_neck_painted", np.repeat(np.clip(painted_neck, 0, 1)[:, :, None], 3, 2), False)
with open(os.path.join(OUT, "bake.json"), "w", encoding="utf-8") as handle:
    json.dump(report, handle, indent=1)
print("HEAD BAKE OK", json.dumps(report))
