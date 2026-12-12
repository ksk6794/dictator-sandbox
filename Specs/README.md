# Specs

Text descriptions that `Tools\gen-assets.ps1` turns into binary assets under `Content/Generated/` (not
committed). Edit the spec, regenerate, run the tests: `DictatorSandbox.Generated.*` checks that every
generated physics asset matches its spec (the rooms have no such test). A key the physics spec's reader does not know is ignored, but for a key under `collision` other than `disable` and a
`limit` object's key other than `stiffness` and `damping`, which are refused.

## hair/*.json: haircuts grown, and wardrobe grooms styled

Two formats. `balding_short.json` is read by `Tools\hair.ps1` (not by `gen-assets.ps1`): a haircut grown as strands on a face mesh by
`Tools\python\hair_groom.py`. Its zones are placed in the head's own frame, measured on the mesh: heights above the
top of the ears, angles about the head's vertical axis from the front (0) to the back (180). `density` is the share
of `strands_per_cm2_at_full` in each zone (the horseshoe of the temples, above the ears and the occiput; the top, the
crown, the front of the top, the recessions), `horseshoe` and `top` place the zones and their soft edges,
`length_mm` a range a zone, `colors` a palette by share (sRGB), `flow` the directions (the top back and to the
character's right, the sides down and back, a whorl at the crown), `lie_mm` how far over the skin the strands lie,
`material` the groom's material in Unreal (`tint`, `roughness`, `specular`, `scatter`, and `strand_color`, false for the tint alone on every strand; its
tint multiplies each strand's own colour; `Tools\hair.ps1` hands it to `Tools\python\hair_import.py`, and its `-Material`
replaces it). `density` also has `noise` and `noise_scale_cm`, a patchiness over the zones. The script also reads `seed`, `width_mm` and `tip_width_share` (a strand's width and how much
of it its tip keeps), `color_jitter`, `lift_deg` (how far a strand rises from the skin at its root), `stray_share` and
`stray_lie_mm` (the strands that stand off), `stiffness`, `segment_mm` (a point every this long) and `min_points` (the fewest
a strand has). `balding_short.json` is the owner's haircut of 2 December 2026, not worn since decision 277.

`hairloss_combed.json` (the hair) and `brows_soft.json` (the brows), the grooms every scenario wears (decision 277), are read
by `Tools\hair-style.ps1` and `Tools/python/hair_style.py`, which style a wardrobe groom's own strands; each section's
`comment` in the file says what its values do. `groom`: the wardrobe's groom; `face`: the face mesh it lies on; `styled`: the
copy written; `scalp_min_z`, `seed`. Then:

| Section | What it does |
| --- | --- |
| `flow` | The comb's directions, laid onto the skin under each strand: the part (`part_*`), the crown, `across`, `along`, `behind`, `down`, how much of a strand's own direction stays (`keep_own`), `follow`, `spread_deg`, `wander_deg`; `far_side` the top turned down on the far side (decision 299), `back` the top behind the part (300); the brows' `mode` `outward` toward the temple |
| `lift` | How high over the skin a strand rises: `slope_deg` at the root, a cap between the shares `cap_share` of `cap_cm_top` or `cap_cm_sides` (399) |
| `length` | A strand's length as a share of its own by the root's height (`top_share` 399, `sides_*`, `nape_*`), no shorter than `floor_cm` over the nape (301); the brows' one `share` |
| `edge` | The hairline: no point under it less a margin (`hairline_share`, `bin_deg`, `ear_margin_cm`, `other_margin_cm`); `ear` the strands laid on the skull without the ear and cut round it (413); `nape` the raised, thinned line over the neck (396) |
| `fill` | Thin places filled by copies of the strands around them up to `target_share` of a reference band; the brows' `clone_share` and `jitter_cm` |
| `front`, `temple` | The front line and the temples' front edges: new roots dense up to a line, none in front of it by `clear_cm` (293, 400) |
| `thicken` | The sides and the back thicker by copies, `times_more` a strand below `whole_below_z` (299) |
| `tone` | Each strand's share of the material's second colour by where its root is, front to back (`y_cm`, `share`, `spread`), with the top's own (`top`; 397, 399, 425) |
| `thin` | A share of the top's strands taken out, `keep` by the root's place (425) |
| `tuft` | A triangle of sparse hair in front of the front line, longer and denser behind it (`length_cm`, `length_share`, `share`, `centre_x_cm`; 425, 427) |
| `band`, `reshape` | The brows only: the roots kept within `half_height_cm` of each brow's middle line, and which stay and how far each comes down (`x_cm`, `down_cm`, `keep_from_cm`, `keep_to_cm`; 296, 402) |

## clothes/*.json: a bought outfit's look

Read by `Tools\outfit-style.ps1` (not by `gen-assets.ps1`): which outfit under `/Game/Outfits` (`outfit`), where what is
made goes (`made`), the cloth and each garment. `pattern`: a pixel camouflage drawn at the garment's own scale, measured
from its mesh: the pixel's size (`pixel_cm`), the blots' (`blot_cm`, a colour's own if it has one), how much longer than
high they are (`stretch`), how ragged (`ragged`), the colours as sRGB with the share of the cloth each takes (the first is
the ground), a `seed`. A garment (`garments[]`): the clothing material it is found by (`material`, a part of the built
instance's name), the outfit's colour texture it is painted over (`source`) and its mesh (`mesh`), the texture written
(`output`); `other`, the outfit's second colour texture, tells cloth from what is not cloth (where the two are alike: a
zip, buttons), which keeps the source's colour or, with `rest_tint`, that tint by its brightness; `detail` is how much of
the source's shading (seams, folds, wear) stays, `gain` the painted cloth's brightness. `tint` in place of the pattern is
one colour. `patches[]` are sewn on as seen from a side (`view`: front, back, left, right; `at` and `size_cm` in the mesh's
cm, across and up; `shape` box or oval, `corner_cm`, `rings_cm`), one colour each; with
`under_pieces_smaller_than_cm2` a patch is sewn on the garment's larger pieces alone, and a collar's tip that lies there
lies over it; with `"lay": "cloth"` it is cut square on the cloth itself, a rectangle in the texture along the length of
the piece it lies on, `turn_deg` from that length (a sleeve's panel: laid by the view it is skewed on an arm that hangs);
with `"length": "up"` as well, its height runs along the view's up as it lies on the cloth, and `turn_deg` lays it along a
seam (a tape on a pocket's flap, along the flap's top stitches; the painter's report has the tape's line in the texture,
`width_in_texture_deg`).
`surface` writes the outfit's occlusion, roughness and metal texture anew (`source`, `output`): on the
cloth no roughness under `roughness_floor` and `metal` of the source's metal; its `relief` the normal map the same way,
with the threads' ridges taken out (a thread is where the source is smoother than the cloth about it by `thread_under`,
0.06; `thread_grow_texels`, `beside_texels`, `share`): a seam's stitches then no longer catch a lamp as light dashes. `neck` cuts a stand collar to a round
neck by a mask: a plane through `front_cm` and `back_cm` (how far forward, how high), the pieces under `smaller_than_cm2`
gone, a rib of `rib_cm`, the zip `zip_half_cm` each side of the middle painted over with the cloth from beside it in the
colour, the relief and the surface (`normal`, `orm`: the outfit's texture and the name written). `made_also` are the other
textures a garment's painting writes. `set` names the built instance's parameters and what each gets (`@output`, `@<a made
texture>`); `own_material` gives the garment a material of our own, which a mask can cut, on its slot of the clothes' mesh; its
`specular` (the engine's is 0.5) is how much of a lamp the cloth mirrors, which the outfit's materials do not let be set
(tried on the jacket and the trousers at 0.15 and not taken by the owner, decision 311).
Also read: `also`, more of the outfit's textures the export writes beside the garments' (`Tools/python/outfit_style.py`);
`pattern.tile_cells`, the repeating tile's side in camouflage pixels, required (`Tools/python/outfit_paint.py`); a `made_also`
entry's `like`, the kind of the outfit's texture it is imported as (a relief, a surface); `own_material`'s `name` and
`textures`, the material's texture parameters (`BaseColorTexture`, `NormalTexture`, `ORMTexture`, `OpacityTexture`) and the
made texture each gets (`outfit_style.py`). `about` is free text.
`uniform_emr.json` is the field uniform of the owner's photos of 4 December 2026 (decisions 307, 311, 313 and 315).

## face/source: the face's base wrap and base bake

Not text, and kept here because nothing else holds them (the owner's decision 303, 4 December 2026): what every change to
the face's shape and skin starts from, since the freelancer's delivery they were made from was deleted. `wrap_lids2`: the
MetaHuman's face mesh wrapped onto the delivered head, its lids put right (`wrap_head.fbx`, the two eyes, `lids.json` what
was moved); `Specs/face/local_edits.json` and `photo_fit.json` name it as `base_wrap`, and `Tools\head-local.ps1` lays the
spec's edits on it. `bake_like_cd`: the delivery's skin baked onto the face's UVs (`T_Face_BC.png`, `T_Face_N.png`, the
body's `T_Body_BC.png`, `bake.json` how); `Specs/face/skin_detail.json` names it, and `Tools\python\head_detail.py` lays
the pores, the tone, the zones and the folds over it. Never edited by hand and never written over: a tool's result goes
under `Saved\Reference\Head_Stage02\work` (`wrap_local`, `bake_detail`). The PNG files go through Git LFS.

<!-- not-names: face_colour face_bc clip_log face_normal_gain -->
`Specs/face/local_edits.json` is read by `Tools\head-local.ps1` (`Tools/python/head_local.py`, whose head describes each
kind's keys): `base_wrap`, `face_colour`, and `edits`, applied in order, each with its `kind`, a `name`, and `on` (optional, true when
left out; false: the edit is skipped). A node no edit reaches keeps its place to the bit. The kinds:

| Kind | What it does |
| --- | --- |
| `ear_lift`, `ear_back` | The ear moved whole, up or toward the back, the skin round it sliding after it (decisions 281, 282) |
| `groove_fill` | A shallow groove raised to a quadric of the skin round it, within an ellipse of the front view (286) |
| `lid_arch` | The lids' edges brought down along the eye, the corners kept; `side_share` a share for each eye (292, 416) |
| `lid_fold` | The skin over the upper lid's drawn fold brought forward along its line, for each side (295, 452) |
| `nape_fill` | The hollow of the nape filled (298) |
| `swell`, `smooth` | An ellipsoid's skin moved out along a direction, or its relief a few edges wide taken out (407, 412) |
| `lid_hood` | The skin over the upper lid's outer half brought down onto the lid, ending at the outer corner (415, 422) |
| `canthus_drop` | The eye's corners brought down, the lids sliding on the eyeball (417) |
| `vault_raise` | The skin above the forehead raised; turned back by the owner, in no spec (294) |

`Specs/face/skin_detail.json` is read by `Tools/python/head_detail.py`, whose head describes every key: the base bake
(`face_bc`, `face_n`) and the MetaHuman's skin (`mh_bc`, `mh_n`) at `size`, written to `out`; the MetaHuman's fine and mid
detail laid on (`fine_*`, `mid_*`, `normal_sigma_tx`, `normal_share`, `clip_log`), the face's own slopes made steeper
(`face_normal_gain`), `feather_tx`; `keep_out`, ellipses where the face keeps its own; `normal_smooth`, polygons where a piece
of the delivery's relief is taken out (decisions 283, 410, 423); `zones`, polygons with values of their own (284, 405);
`lid_clean`, the lids' clean zone (306, 454); `tints`, places whose colour is put right, by polygon, ellipses or line, with
`even`, `gain` or `saturation` (403 to 411, 430); `folds`, the lids' drawn folds (295, 424, 426); `lines`, the forehead's lines,
drawn as folds but not taken out by the rig (405); `tone_gain`, the skin's tone, the face's and the body's (290); `previews`,
the crops written beside.

`Specs/face/photo_fit.json` is read by `Tools\head-photo-fit.ps1` (`Tools/python/head_photo_fit.py`; decision 279, its result
turned back by the owner, kept for measuring): `base_wrap`, `face_colour`; `side`, the profile photo with its traced outline,
anchors and ear points; `front`, the front photo with the face finder's landmarks and the outline's rows; `solve`, where the
neck is held and how far the eyes move whole with the skin about them.

`Specs/face/eyes.json` is read by `Tools\metahuman-head.ps1 -Steps eyes -EyesSpec` (`Tools/python/metahuman_head.py`;
decisions 297 and 403): under `both`, values for both eyes by part (`iris`, `pupil`, `cornea`, `sclera`), by the engine's names
of the eye's settings in snake case; a part or a value the tool does not know is an error, and a value not named stays as
the character has it. The build bakes the eyes' textures from them.

`Specs/face/lid_shown.png` is a tool's result kept as a spec (`Tools/python/lid_zone.py`, `docs/face.md`, F2): how much of
each texel of the lids an open eye shows; `skin_detail.json`'s `lid_clean` names it. `Specs/face/fold_follow.json` is read by
`Tools\face-fold.ps1` (F3): whose face, where the textures go, the folds' spec and the skin's colour they are made from, and
how much of the fold a full blink takes out; its `wrinkles` (F7, decision 314) names the build's six difference textures
of the wrinkle maps as pictures, a gain for each set's relief and colour, `colour_hue` (how much of the colour
difference's tint is kept: 0, its light and dark alone) and `masks`: the first set's mask pictures with the channels a map
reads in each, and over how many texels a mask taken off the fold comes back to Epic's; and `own_lines` (F14, decision 337): the
normal map the face is built from, `band_tx` (the two widths, in texels, between which the skin's relief and shade are
its lines), `line_floor` and `line_full` (the band's size under which nothing is a line and from which all of it is),
a gain for each set's relief and colour (0: the maps are those without it) and `blink_floor` (nothing in the first set
where the blink's masks are over it). `Specs/face/match.json` is read by `Tools\face-match.ps1` (F8, decision 316): where the reference photos are and which
of them is the face at rest, the scenario whose body is filmed, the point of the head the camera looks at with its distance
and field of view (`head_deg`: how the body's head at rest reads to the face finder from straight in front, taken off a
photo's direction), and `map`, 51 of the face finder's 52 expression weights to the rig's raw controls, with `gain` and `floor`
for the first guess. `Specs/face/lid_close.json` is a tool's result kept as a spec as well
(`Tools\lid-close.ps1`, F4; never edited by hand): for a face mesh by its name, for each blink control, keys by the control's
value, each a translation (cm, relative to the joint's parent) for joints of the face rig; the engine reads it when
`face.lid_close` of the body's tuning is over 0, and a name of a control or a joint the rig does not have is an error.
`Specs/face/lashes.json` is read by `Tools\metahuman-head.ps1 -Steps lashes` (F5, decision 310): `lashes`, the character's
own choice (the type, cards or a groom, the colour's melanin and redness; the engine's names in snake case), and `built`,
scalars of the built face's lash materials the character has no value for (`Opacity`, `OpacityRT`: how solid a lash is
drawn). A name the tool does not know is an error.
`Specs/face/expressions.json` is read by the engine when a face is made (F6, decision 312): `layers`, their names in
order, and `expressions`, each a name with its `layer` and its `controls`, raw controls of the face's rig from 0 to 1 by
the names an animation curve has (`CTRL_expressions_browDownL`), and, if it flushes the skin, a `flush` from 0 to 1 (F14,
decision 337; it shows with `face.flush` over 0). `Sandbox.Face` asks for them by name. A layer that is not
listed, a name used twice, a layer's name or `none` as a name, and a control the rig does not have are errors.

## characters/*.json: the characters a scenario's body may be

AQ-25 (10 December 2026): a scenario's `"body": {"character": "<name>"}` reads `characters/<name>.json`: `mesh`, the body's skeletal
mesh; `physics_asset`, the generated asset it simulates on; `face`, the face's mesh; `clothes`, meshes drawn over the body; `grooms`,
each `{"binding": path, "materials": [paths]}`; `about`, a note. `Tools\character-manifest.ps1 -Name <name>` writes it from
`Content\MetaHumans\<name>` (`-Clothes` with its outfit; `-Check` says whether the file is still what the content gives), again after
a build of the character, a hair style or an outfit. A manifest may instead name another character and put fields of its own over
it: `default.json`, `{"character": "SandboxNPC70W", "physics_asset": ".../PA_SandboxNPC.PA_SandboxNPC"}`, is the project's
character (one step only: a manifest whose base names another character is refused). A manifest without `mesh` is refused, and
so is a field other than these seven (`FScenarioSpec`'s reader, `Source/SandboxSession/Private/ScenarioSpec.cpp`).
`SANDBOX_NPC=<name>` puts `<name>` in the place of `default` in every run of a tool (`New-ScenarioJobEntry` in
`Tools\SandboxTools\Queue.ps1`); the manifests of the three MetaHumans name no physics asset a spec makes for their mesh, so such a run needs
`SANDBOX_PHYSICS_ASSET` too ("The physics specs", below). UTF-8 without a byte-order mark.

## props/*.json: turned things a scenario's prop may be

A thing turned about its length, read by the runner when a prop names it (`"shape": "bat"`, decision 495): `profile_cm`, pairs of [distance from the end, diameter] from one end (the knob) to the other, in order; `mass_kg`; `handle_from_knob_cm`, where a hand takes it by its handle; `color`, linear RGB, and `roughness` of its look; `surface`, what it is made of, used with `tools.props.surface` 1 (decision 497): `restitution` and `friction`, its own (a contact takes the average of them and the other's, the body's restitution the smaller), and `roll_resistance`, in g, what slows it as it rolls; a scenario's prop's `surface` wins, value by value. Its collision is a capsule between each two points of the profile, its look a lathe of 32 sides with flat ends in the engine's basic material; its x runs along it, the knob toward +x, its middle halfway along. `bat.json`: a baseball bat, 84 cm, 0.9 kg, its handle 2.5 cm thick, 6.6 cm at the barrel; restitution 0.7, roll resistance 0.05. UTF-8 without a byte-order mark.

## physics/*.json: physics assets

```json
{
  "name": "npc_body",
  "output": "/Game/Generated/Physics/PA_SandboxNPC",
  "skeletal_mesh": "/Game/MetaHumans/SandboxNPC70/Body/SKM_SandboxNPC70_BodyMesh.SKM_SandboxNPC70_BodyMesh",
  "template": "/Game/MetaHumans/SandboxNPC70/Body/PHYS_SandboxNPC70.PHYS_SandboxNPC70",
  "total_mass_kg": 80.0,
  "bodies": [
    {"bone": "pelvis", "mass_fraction": 0.1117, "shapes_from": ["pelvis"]},
    {"bone": "spine_04", "mass_fraction": 0.1436, "shapes_from": ["spine_04"]},
    {"bone": "foot_l", "mass_fraction": 0.0137, "shapes": [
      {"type": "box", "center_cm": [14.39, 7.07, 3.25], "size_cm": [10.04, 27.81, 6.5], "yaw_deg": -7.29}]}
  ],
  "joints": [
    {"child": "spine_04", "along": "neck_01", "swing1_axis": [1, 0, 0],
     "swing1": [-22.5, 12.5], "swing2": [-12.5, 12.5], "twist": [-15, 15], "limit": {"stiffness": 50, "damping": 5}},
    {"child": "calf_l", "mirror": "calf_r", "along": "foot_l", "swing1_axis": [-1, 0, 0],
     "swing1": [-2, 150], "swing2": "locked", "twist": "locked", "limit": {"stiffness": 50, "damping": 5}},
    {"child": "lowerarm_l", "mirror": "lowerarm_r", "along": "hand_l", "swing1_axis": "bend",
     "swing1": [0, 140], "swing2": "locked", "twist": "locked", "limit": {"stiffness": 50, "damping": 5}}
  ],
  "collision": {"disable": [["pelvis", "spine_04"], ["spine_02", "thigh_l"]]}
}
```

An excerpt of `npc_body.json`, its values as they are (some lines wrapped): three of its 19 bodies, three of the
eleven entries of its joints (18 joints with the mirrored ones) and two of the nine pairs it keeps from colliding.

| Field | Meaning |
| --- | --- |
| `name` | The spec's name, by custom its file's without `.json`; the generator's log names the asset by it (the tests name it by its file; the test of which way the NPC's joints open runs on the spec whose `name` is `npc_body` only) |
| `output` | Package path of the generated asset |
| `skeletal_mesh` | The mesh the asset is made for: its bones and reference pose, in which shapes and joint frames are placed. A bone the spec names that the mesh lacks is an error |
| `template` | Existing physics asset that supplies collision shapes, and the projection settings of the joints. It must have a body on every bone a body takes shapes from or weighs as, and a joint whose child is the bone of every body of the spec but the root, its three linear motions locked (its profile is copied; an error otherwise). A body takes the physical material of the first template body it takes shapes from or weighs as (one with written-out shapes only has none) |
| `total_mass_kg` | Body mass; each body gets `mass_fraction` of it. Fractions must sum to 1 |
| `bodies[].bone` | Bone the body is attached to. Bones without a body follow their parent rigidly |
| `bodies[].shapes_from` | Template bodies whose shapes this body takes over. Listing several merges them (`npc_body_neck.json` makes one body of the neck and the head: `["neck_01", "head"]`) |
| `bodies[].inertia_scale` | Optional factor (1 to 20) on the inertia the engine works out from the body's mass and shapes. See "Inertia of the hands" |
| `bodies[].weighs_as` | Optional: template bodies whose shapes carry this body's mass (`mass_fraction` of `total_mass_kg`), and so give its centre of mass and its inertia, and collide with nothing; the body's other shapes (`shapes`, `shapes_from`) then collide and weigh nothing. For another surface on a body that is to move as the template's does wherever it touches nothing (`npc_body_palm.json`: a flat hand that weighs as the template's box; 30 November 2026). Code that reads a body's shapes for its surface reads the ones that collide, through `SandboxShapes` (`Source/SandboxCore`): the engine's `FBodyInstance::GetDistanceToBody`, `OverlapTest` and `GetBodyBounds` count every shape. A template body is weighed as by one body only and gives its shapes to no other; a body with `weighs_as` may not have both tapered capsules and convex shapes (the engine tells a body's shapes apart in two orders that differ for those) |
| `bodies[].ccd` | Optional, `true` or `false` (the default): continuous collision detection for this body. Off for every body of `npc_body.json`, by measurement: see "Limits and continuous collision detection" |
| `bodies[].shapes` | Shapes written out in the spec, in the mesh's reference-pose space, where the floor is z = 0. `"type": "box"`: `center_cm`, `size_cm` along the box's own axes and `yaw_deg` (rotation about the vertical). `"type": "sphere"`: `center_cm`, `radius_cm`. `"type": "capsule"`: `radius_cm` and the two ends of its line, `from_cm` and `to_cm` (a head's cheekbones). Fields a type does not take are not read. A body needs `shapes_from`, `shapes` or both. The generator's log prints every body's shapes in this space, the template's among them: the way to see what a template has |
| `joints[].child` | Child body. Its parent is the nearest ancestor bone that has a body. One joint per non-root body, written out or mirrored |
| `joints[].mirror` | Child body of the same joint on the other side. It is generated as the exact mirror image, with the same ranges, so left and right cannot differ |
| `joints[].along` | Bone the limb runs toward from the joint, or a direction `[x, y, z]` for a limb with no bone beyond it (the head). The twist axis points from the child bone to this bone, or along the direction |
| `joints[].swing1_axis` | The axis the joint's main bending turns about: a direction `[x, y, z]` in the mesh's reference-pose space, `{"from": bone, "to": bone}`, or `"bend"` (see below). It is made perpendicular to the twist axis |
| `joints[].swing1`, `swing2`, `twist` | `[min, max]` in degrees, `"locked"` or `"free"`. A range need not be symmetric |
| `joints[].limit` | What the joint does at the end of its range: `"hard"`, or `{"stiffness": n, "damping": n}` for a soft limit (the engine's figures of a soft limit, the same for the two swings and the twist). Written for every joint; a mirrored joint has its twin's |
| `collision.disable` | `[boneA, boneB]` pairs that do not collide with each other. Jointed bodies never collide; every other pair of bodies does, unless it is listed here. See "Self-collision" |

### The physics specs

| Spec | Asset | What it is |
| --- | --- | --- |
| `npc_body.json` | `PA_SandboxNPC` | The default body: since 30 November 2026 (decision 160) FR-66's, the MetaHuman `SandboxNPC70`, a man of about 70, 168 cm (decisions 154, 155 and 157), 19 bodies and 18 joints with the head a body of its own on the neck (`neck_01` and `head`, below) and flat hands; its bodies, masses and joints as the body before it, its flat hands, feet's boxes and head's shapes worked out from the new bones and meshes by `docs/recon/body70/make_spec70.py`. The run-time asset allows 144 pairs of its bodies to collide. The project's character, SandboxNPC70W, runs on it through `characters/default.json` |
| `npc_body_old.json` | `PA_SandboxNPCOld` | The default body until 30 November 2026 (since the owner's decision of 26 November): the MetaHuman `SandboxNPC`, 172 cm, the same bodies and joints, the flat hands since decision 129. The three specs below are made on it |
| `npc_body_neck.json` | `PA_SandboxNPCNeck` | The body before it: 18 bodies, head and neck one body on one joint (127 pairs) |
| `npc_body_toes.json` | `PA_SandboxNPCToes` | 20 bodies: the one-piece neck's 18 and a toe body on each foot (`ball_l`, `ball_r`, each with `"inertia_scale": 3` as the hands; their muscles are the `toes` group). Decided no on 29 November 2026 (`docs/active-ragdoll.md`, decision 88); a candidate for removal |
| `npc_body_palm.json` | `PA_SandboxNPCPalm` | The body before FR-66 with each hand a flat hand of three capsules in the palm's plane (1.3 cm either side of the bones) in place of the template's box, which is 6.5 cm thick with 4.7 of them out of the palm: a palm that touches a head with that box is seen 3 cm off it and cannot lie on it. Written by `docs/recon/living/make_palm_spec.py` from `npc_body.json`; each hand weighs as the template's box (`weighs_as`, since 30 November 2026: 64 of the suite's 259 scenarios of that day were bit for bit today's on it, those in which no hand touches anything); used by L3's films. **Since 30 November 2026 (decision 129) `npc_body.json` has these flat hands** (`docs/recon/living/flat_hands_switch.py`), and the scenarios that named this asset run on the default body; this file is kept as the source the switch took them from (`npc_body_old.json`, the body before FR-66, has had the same flat hands since; the two files differ only in `name` and `output`) |

Every tool runs on another of these assets without a file changed: `SANDBOX_PHYSICS_ASSET=PA_SandboxNPCNeck` writes, in a copy
of each scenario of the queue (`New-ScenarioJobEntry` in `Tools\SandboxTools\Queue.ps1`), `"physics_asset"` with that asset beside
the body's `"character"`, which wins over the manifest's. A scenario that names no character (`drop_passive`, `impulse_passive`) or
has a `physics_asset` of its own (`drop_metahuman`, `face_metahuman`, `portrait_metahuman`, `""`) is left as it is. For an
asset whose head is part of the neck (`PA_SandboxNPCNeck`, `PA_SandboxNPCToes`)
`SANDBOX_HEAD_BODY=neck_01` makes what a scenario does to `head` act on that bone. `SANDBOX_NPC=<name>` puts `"character": "<name>"`
in the place of `"default"` in the same copy (a name without a manifest is an error), and the run takes that manifest's meshes
and its `physics_asset`. `Tools\character-manifest.ps1` writes `PA_<name>` there, which no physics spec above makes for the three
MetaHumans: `SandboxNPC70W.json` names `PA_SandboxNPC70W` and `SandboxNPC70.json` `PA_SandboxNPC70`, neither generated, and
`SandboxNPC.json` names `PA_SandboxNPC`, made on SandboxNPC70's mesh. A run with `SANDBOX_NPC` therefore needs
`SANDBOX_PHYSICS_ASSET` as well (the queue's own note pairs `SANDBOX_NPC=SandboxNPC70` with `SANDBOX_PHYSICS_ASSET=PA_SandboxNPC`).
The body before FR-66's switch runs as `SANDBOX_NPC=SandboxNPC` with
`SANDBOX_PHYSICS_ASSET=PA_SandboxNPCOld` and its own tuning, `-Tune` of `python -I docs\recon\body70\tuning70.py --old`.

A spec that names the joint field `limits_in` (the wrist limited in the hand's own axes, removed at R2's step 0, decision
29) is refused.

### Joints

A joint is described by its anatomy, and the generator builds the engine's joint frames from that and the
mesh's reference pose:

- **twist** turns about the limb's own length (the direction of `along`);
- **swing1** turns about `swing1_axis`;
- **swing2** turns about the third axis, `swing1_axis` x twist axis.

A positive angle turns the child body about its axis the way `FQuat(Axis, Angle)` does. In the mesh's space
the character faces +y and its left is +x, so for a leg hanging down with `"swing1_axis": [1, 0, 0]` positive
swing1 swings it forward (hip flexion), positive swing2 swings a left leg toward the other one (adduction)
and positive twist turns a left foot outward.

Angles are measured from the reference pose, which must lie inside every range: a body spawned outside its
limits is thrown back by the first physics step, so the generator refuses such a spec. The exception is
`"swing1_axis": "bend"`, for a limb that is already bent in the reference pose (an elbow in an A-pose): the
axis is the normal of the plane of the two segments, swing1 is measured from the straight limb and positive
bends it further, so an elbow is simply `[0, 140]`.

The engine's limits are symmetric around the parent-side frame. An asymmetric range is expressed by turning
that frame to the middle of the range: a knee of -2 to 150 degrees becomes plus or minus 76 around a frame
bent by 74. `metrics.json` therefore shows the knee of a standing character at 74 degrees with a limit of 76
(`spawn_swing1_deg`, `swing1_deg`).

A mirrored joint is the reflection of the written one in the body's midplane. Reflecting a rotation axis also
reverses it, so the three axes of the frame together make half a turn about x, and the same ranges then mean
mirror-image motion. The test `DictatorSandbox.Generated.PhysicsAsset.JointsFollowAnatomy` checks that, and
that the NPC's knee bends backward, its elbow folds, its hip flexes forward.

### Self-collision

Every pair of bodies collides, except the jointed pairs and the pairs under `collision.disable`. That list
is for bodies whose shapes overlap in the reference pose: left on, they push each other apart from the
first step and the character cannot hold the pose it is spawned in. `npc_body.json` lists nine: the two
thighs (1.4 cm into each other), the pelvis and the chest across the lower spine (5.5 cm), the lower
spine with each thigh (0.9 cm), the neck with each collarbone (6.0 cm), the two collarbones where they meet
at the breastbone, and the chest with each upper arm (the shoulder's capsule reaches into the chest's; they
were a jointed pair, and so never collided, until the collarbones came between them). So the legs can
cross at the thighs; shanks and feet do collide with the other leg, and forearms and hands with the chest.

Which pairs overlap is measured, not guessed: a scenario run reports the deepest overlap of colliding
bodies in the spawn pose (`penetration.spawn_self_cm` in `metrics.json`), and a run with active control
fails the check `spawn_pose_clear_of_itself` above 0.1 cm. The generator's log also lists colliding pairs
whose bounding boxes overlap, which overstates capsules: the lower spine and the upper arms are reported
there (2.3 cm) and do not touch.

The template's own collision table is not carried over. It is not the same on the left and on the right
(an upper arm collides with its hand on one side only), and left and right must behave alike.

The test `DictatorSandbox.Generated.PhysicsAsset.MatchesSpec` counts the pairs that can collide (why:
`docs/pitfalls.md`, "`FPhysicsAssetUtils::CreateNewBody` switches collision off").

What comes from the template and what from the spec: shapes (unless written out) and the joints'
projection settings are the template's; the set of bodies, masses, joint axes, joint limits, what a
joint does at its limit and the collision pairs are the spec's. Three things differ from the stock MetaHuman asset on purpose, because its
values break a fully simulated body:

- **Joint positions and axes.** Both anchors of a joint sit on the child bone, so they coincide in the
  reference pose. The stock asset places them for another body's proportions: on SandboxNPC the anchors of
  all 15 joints were 1.5 to 3.6 cm apart, and the solver closed the gaps in the first step, shortening the
  skeleton by 12 cm. Its axes are not mirror images on the two sides either (the left elbow read -40 degrees
  of twist in the reference pose, the right one +33).
- **No motors.** The stock joints carry orientation drives that pull each joint toward the zero of its
  axes, which is not the reference pose: they flex elbows and knees. The generated asset has none; muscles
  are added at run time by `USandboxBodyController`.
- **Feet are boxes with a flat sole on the floor** (written out in `npc_body.json`). The template's foot
  shapes, a tilted box and a toe capsule that sits 1.5 cm below the floor, make the foot rock, and through a
  stiff ankle the whole body leans.

The ranges in `npc_body.json` are the starting limits of `docs/PRD.md`, with these choices where the table
or the engine leaves room:

- **Shoulder: two links since M3.** Each collarbone is a body of its own (its mass taken from the chest's) on a
  sternoclavicular joint, whose range adds to the arm's, as a person's shoulder girdle does. They were added when
  the engine was believed to limit a joint's two swings together, as a cone (it limits each by itself: "Limits and
  continuous collision detection", below); they stay, as anatomy, and the poses are written for them. Its muscle is in
  the `spine` group, not `arms` (`FSandboxBodyTuning::GroupOfBone`): with the arms' soft muscles each collarbone sagged
  10 degrees under its arm.
- **Spine.** The table's totals are split evenly over the two spine joints.
- **Neck.** Two joints since 26 November 2026, the head a body of its own: `neck_01` (swing1 -40 to 50) and `head`
  (-20 to 25), together the range the one joint had (-60 to 75; the swing2 of 35 and 10 make the old 45, the twists of
  35 and 45 the old 80). The one-piece neck, one joint for the whole range and head and neck one body, is
  `npc_body_neck.json`.
- **Forearm rotation** is on the wrist's twist (plus or minus 70), because the forearm is one body.
- **Ankle.** Sideways tilt (plus or minus 15) and turning (plus or minus 10) are not in the table.
- **Knee and elbow** are hinges with nothing else free.
- **Knee: -2 to 150, not 0 to 150.** With the limit at 0 a standing knee sits exactly on it, the limit works
  against the leg muscles in every solver step and the feet rock almost twice as fast (0.13 rad/s against
  0.08). Two degrees of slack remove that; five and ten change nothing further.

### Limits and continuous collision detection

Measured in M3 part 5 (`docs/testing.md`), not assumed:

- **The engine limits each swing by itself.** Its joint solver takes the turn of a joint apart into a twist
  and a swing and holds the twist and the swing's two angles each within its own range: a box, not an ellipse.
- **Every joint has the soft limit of the stock asset, stiffness 50 and damping 5,** now written in the spec
  instead of copied from the template in silence. It is not soft in effect: a joint stays within 1 to 2.5
  degrees of its range in a knockdown and within 6 at the ankle in a hard step. Hard limits hold no better and
  bounce: a fall gained 46 J against 26 and took 4.0 s to rest against 3.6.
- **No body has continuous collision detection.** In 32 knockdowns nothing went deeper than 1.5 cm into the
  floor, under the 2 cm at which the owner's rule switches it on. A passive body dropped from 1.5 m does go
  8.3 cm in, and gains over 100 J on the way out; sweeping the feet, or the feet and the head, changes neither figure. It is the solver not converging in the engine's 8 iterations (3.2 cm with 32, 1.5 cm with 64, which
  is what a body under control has).

### Inertia of the hands

The hands have `"inertia_scale": 3`, a stability measure and not anatomy. Their inertia from shape and mass
(5.5, 15.2 and 12.6 kg*cm2) already matches de Leva's figures for a hand (about 5.9, 14.4 and 9.6), and so do
the forearm and the upper arm. But a fist at 9 m/s on the forearm near the wrist spins the 1.3 kg forearm,
and the 0.49 kg hand behind it snaps round its wrist at 30 to 47 rad/s for one substep before its muscle
catches it. How fast depended on the exact point struck: 2 cm higher or lower switched it on or off, and
the scenario `strike_punch_forearm` of M2 happened to strike where it was off. Three times the inertia keeps
the snap under 24 rad/s at every height it was tried at on the body of M2 (102.6 to 110.6 cm; on today's body
`strike_punch_forearm_heights` strikes at 92.4 to 100.4 cm), and leaves
standing, falls and the push matrix as they were. The engine's own remedy, inertia conditioning of the solver
(`p.Chaos.Solver.InertiaConditioning.Distance`), was tried and not taken: it acts on every body, and a fallen
body then took 3.3 to 6.7 s to come to rest instead of 2.6. The solver's other joint settings changed nothing.

## rooms/*.json: room maps

```json
{
  "name": "test_room",
  "output": "/Game/Generated/Maps/TestRoom",
  "size_cm": [500, 400, 270],
  "wall_thickness_cm": 20,
  "lightmap_resolution": 128,
  "lights": [
    {"location_cm": [-120, -80, 240], "intensity": 1800, "color": [1.0, 0.93, 0.82],
     "attenuation_radius_cm": 900, "source_radius_cm": 12, "mobility": "static"}
  ]
}
```

A box room centred on the origin with the floor's top face at z = 0: floor, ceiling and four walls built
from the engine cube, point lights, one reflection capture and a player start. `mobility` is `static`
(fully baked) or `stationary` (baked bounce light, dynamic shadows on movable objects). `test_room.json` is the
example above with a second light, a stationary one, and since 3 December 2026 four soft static ones a metre from the
walls at 2 m (decision 280: a face is lit from every side, and one lamp still casts the shadows): the test room of M1,
whose lighting is baked, where `room_stand_npc` and a session without `-Name` stand.

| Field | Meaning |
| --- | --- |
| `name` | Required, not empty |
| `output` | Required: the map's package path, `/Game/...` |
| `size_cm` | Required: `[x, y, height]` inside the walls, each above 0 |
| `wall_thickness_cm` | Above 0; 20 when left out |
| `lightmap_resolution` | 4 or more; 128 when left out |
| `lights[]` | At least one: `location_cm` and `intensity` (above 0) required; `color` `[r, g, b]` (meant in 0..1; the range is not checked), white when left out; `attenuation_radius_cm` 1000 and `source_radius_cm` 5 when left out; `mobility` `static` (the default) or `stationary` |
| `furniture[]` | Optional (below): `name` and `location_cm` required, `yaw_deg` 0 when left out, `boxes` at least one, each with `center_cm` and `size_cm` (every size above 0; 1 cm or more in a piece with `mass_kg`, which a run otherwise refuses), `mass_kg` above 0 if given |

A field the reader does not know is not an error: it is passed over.

The generator saves the map unlit. `Tools\bake-lighting.ps1` then builds lightmaps and reflection captures
with CPU Lightmass. A map is regenerated only when its spec file is newer than the map, because regenerating
throws the baked lighting away; `Tools\gen-assets.ps1 -Force` regenerates regardless.

`furniture` is optional: pieces of static boxes, each with a `name`, the point of the floor it stands on
(`location_cm`), a turn about the vertical (`yaw_deg`) and its `boxes` (`center_cm` from that point, `size_cm`).
`getup_room.json` has a table (a top on four legs, its surface 75 cm high) and a chair (seat, back, four legs) for the stand of
falls and get-ups (`Tools\getup-stand.ps1`); it is not baked, its lights are stationary. They stand in the middle
of the room as a table and a chair do: the table at the origin, the chair drawn up to its +y long side at (0, 50),
its back away from the table and the front of its seat 6 cm under the table top. The stand reads where the pieces
named `table` and `chair` stand from this file and places its bodies around them, so the pair can be moved; it
takes the table's -y side and -x end and the chair's +x side and back to be open floor.

```json
"furniture": [
  {"name": "table", "location_cm": [0, 0, 0], "yaw_deg": 0,
   "boxes": [{"center_cm": [0, 0, 73], "size_cm": [120, 70, 4]}, {"center_cm": [-55, -30, 35.5], "size_cm": [5, 5, 71]}]}
]
```

A piece may have `mass_kg`: it is then a thing with mass and no part of the map (a piece with `mass_kg` and no `name` is passed over
by the run in silence, and every edge of its boxes has to be 1 cm or more). A scenario (or a session) that loads the map puts it into the world as a prop of the piece's name (`FScenarioSpec::AddRoomProps`), unless the scenario lists a prop of that name itself; the
pieces' places are read from the spec in the project's folder, so a change needs no new map, only one for a piece that becomes static or movable.
`movable_room.json` is `getup_room.json` with a table of 30 kg and a chair of 5 kg (`Tools\getup-stand.ps1 -FurnitureRoom movable_room`).
`session_room.json` (decision 512) is the room of the headset's session with things to take, `Tools/play_props.json`: the test room's
size and lamps, so that its frame is the test room's (one stationary lamp, the rest baked; `GetUpRoom`, lit by two stationary lamps
and never baked, took 2.6 ms more of the headset's frame), with `getup_room.json`'s table and chair, static, 100 cm toward -x and 60
cm toward -y. `Tools\bootstrap.ps1` bakes it after the test room (its step `bake-session-room`).

Limitations: box shape only, engine grid material, no windows or doors; furniture without `mass_kg` is static boxes.

## pose_prior.json: the clips of the pose database

Not an asset. The list of recorded clips `Tools\pose-prior.ps1 -Build` makes the database of recorded poses from
(`FSandboxPosePrior`, `metrics.pose_prior` in `Scenarios/README.md`): standing, stepping, crouching, sitting, being
pushed and felled, lying and getting up, a part of Epic's sample chosen by the owner on 25 November 2026. Each set
names a folder (`in_project`: below `Content/Characters`; `from_sample`: below the sample's `Animations`, copied by
`Tools\fetch-sample-anims.ps1 -PosePrior`), a regular expression on a clip's file name, and the number of clips it
must give: another number is an error, since figures from two databases are not to be compared (a set is `{ "folder",
"pattern", "clips" }`; the pattern is matched without case, in the folder's subfolders too). `exclude`, one expression for
every set, leaves out montages, additives and the like. The database is not committed.

## motion_library.json: the clips a body gets up by

Not an asset. The list `FSandboxMotionLibrary` reads at a body's first get-up (R2's step 8,
`docs/recon/r2_step8_plan.md`; the tuning value `motion.library` names the file, so a tuning directory can name another).
Each clip is carried to the body as a get-up's clip is (`FSandboxClipPose`) and, with `mirror`, also read as its mirror image
(made on the clip's own skeleton: each bone takes its counterpart's motion seen in the mirror). Nothing of it is written to disk.

| Field | Holds |
| --- | --- |
| `comment` | Free text |
| `folder` | Where the clips are, an asset path (`/Game/...`) |
| `features` | The bones the matcher compares, by group: an object whose keys are `pelvis`, `trunk`, `hands`, `elbows`, `feet`, `knees` (each weighed by `getup.match_<group>`), each a list of bone names with a body in the physics asset; the pelvis's group is required and has to hold the rig's pelvis bone, 32 bones at most |
| `clips` | A list of `{ "name", "kind", "lies", "mirror", "match" }` (`name` and `kind` required, `mirror` and `match` false without them): the clip's asset name in `folder`; `getup` or `roll`; how the recording begins (`back`, `front`, `left`, `right`; not checked; with `getup.roll` on, 1 in the files, the matcher leaves out the clips whose `lies` is `left` or `right`, a body on its side rolls first, and a library with no other clip to choose fails the get-up); whether its mirror image is read too (true or false); whether the matcher may choose it (true or false; only a `getup`; the owner's decision 39: the four stand clips, which end standing in place, where `getup.end_s` is measured) |

An unknown field, an unknown group, a field of the wrong kind, a kind other than `getup` or `roll`, a bone named twice, more than
32 bones, no pelvis group, an empty `clips`, or a roll to be chosen is refused when the list is read; a mirrored clip whose skeleton's reference pose is not its own mirror image within 0.5 cm is refused when it is read. A
clip's key in the controller and in result files is `<folder>/<name>.<name>`, and `|mirror` after it for its mirror image (such
a key also works in a scenario's `clip_pose` event and in `Tools\clip-film.ps1 -Clip`).

## pull_walks.json: the recorded walks a pulled body is led through

Not an asset. The list `FSandboxWalkSpec` reads when a pull first leads a body (R4, the legs that follow a pull:
`balance.pull_walk`; the tuning value `balance.pull_walk_ways` names the file). Written by `docs/recon/r4/pull_walks.py`
from a probe of the sample's clips; nothing of it is written to disk by a run.

| Field | Holds |
| --- | --- |
| `comment` | Free text |
| `folder` | Where the clips are, an asset path (`/Game/...`) |
| `ways` | A list of `{ "name", "angle_deg", "start", "speed_mps", "joins" }`, all required: the way's name for the log; its angle from the body's facing in degrees, positive toward the body's left, within -180..180 (a pull is led by the way nearest to it, the clip laid along the pull itself); the recorded start that leads the body, a clip's asset name in `folder`, with `\|mirror` after it for its mirror image; how fast that start carries the pelvis once it walks, at its own pace, m/s (the clip's pace follows the hand by it); and where the start may be left for a recorded stop. Optional `"turn"`, true or false (decision 434, `balance.pull_walk_turn`): a turned walk, whose start walks straight ahead and is laid turning from the body's facing to the way at `angle_deg`; it is never the nearest way itself and stands, with the value on, for the way of its angle that is not turned (within a degree) |
| `joins` (of a way) | A list of `{ "leave_s", "stop", "from_s", "stands_s" }`, all required, in the order of `leave_s`: the start's own time at which it is left, the stop's clip, the time in the stop it goes on from, and the time in the stop from which it only stands (not before `from_s`): the lead is let go then. A walk whose pull is over is left at the first join at or after the start's time then; the last join is the start's end, whatever the pull does |

An unknown field, a field of the wrong kind (a `turn` that is not true or false), an empty `ways` or `joins`, an angle or a speed out of range, a time below 0,
a `stands_s` before its `from_s` or joins out of order are refused when the list is read.
