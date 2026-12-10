# The face: the lids put right, then expressions (parts F1 to F14)

Written on 4 December 2026 on the owner's request (decision 304). The owner asked for the body's face to make expressions like
those of six photos, saw two defects on today's face on the way, and set the order: the defects first, the expressions after.
This document is the analysis of that day, the requirements and the plan of parts; what a part built is written into its own
section. Where this work stands among the project's other work is
[`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts); the project's status is
[`docs/PRD.md`, Status](PRD.md#status); the head's history is `docs/testing.md`, "Head replacement".

**State of this work (7 December 2026):** F1 is built, the tools to film and to measure the lids. F2 is built, the upper
lids' skin cleaned, and taken by the owner ("Принимаю"). F3 is on (`face.wrinkle_maps` 1), the drawn fold
taken out by the rig as the lid comes down or the brow goes up. F4 is on (`face.lid_close` 1), a corrective on the lids'
joints by the blink's share that makes the shut lids meet as the MetaHuman's own head's do. F5 is in the built character,
the lashes drawn: short, sparse and thin (decision 310). **Stage 1 is done:** the owner said yes to F3, F4 and F5 on the
gate's film and the sheets on 4 December 2026 ("Да"). Stage 2: F6 is built, expressions by name in layers through
`Sandbox.Face` (decision 312); it changes no look. F7 is on: the wrinkle maps of the whole face in the skin's whole maps
(decision 314), the brows', the cheeks', the mouth's and the neck's shares 1 in the files since the owner's yes on the
sheet and the pair film, 4 December 2026 (decision 319). F8 is built: the stand against the photos, `Tools\face-match.ps1` (decision 316); it
changes no look. F9 is begun: `stern`, the expression after e3, is a named expression (decision 317) taken by the owner's yes on
its sheet, 4 December 2026 (decision 322); `scowl`, the expression after e4 (decision 323), is taken by the owner's yes
on its sheet that evening (decision 327); `soft_smile`, the expression after e6 (decision 328), is taken by the owner's
yes on its sheet (decision 329); e5's mouth waits for F10's work on the teeth and the mouth's inside, and
`brows_high`, the expression after e2 (decision 330), is taken by the owner's yes on its sheet (decision 331): four of
F9's five are taken, and e5 is left behind F10.
F10's teeth are measured, and its laugh, `laugh` after e1 (decision 332), is taken by the owner's yes on its sheet
with the teeth as they are (decision 333): the teeth's colour and shape stay. That evening the owner took the laugh
out of the face (decision 338): of the smiles `soft_smile` and `smile` stay, and e1 has no expression. With that, e5 was built as
`sharp_speech` (decision 334) and taken by the owner's yes on its sheet (decision 335): **F9 and F10 are done: five of the six
photos have their expression, e1's laugh taken out by the owner (decision 338)**, F13, the hands of e2 and e5, is put off by the owner's word (decision 336), and F14, this face's own mimic (decision 337), has
its first half on, the face's own lines deepened by the expression, by the owner's yes on its sheet (decision 339),
and its second, a flush of the skin, on by the owner's yes on its sheet (`face.flush` 1, decision 340): **F14 is
done**, and of the face's plan only F13 is left, put off by the owner. F11's first step, the blink, is on: `face.blink` 1 in the files since the owner's yes on its pair
film, 4 December 2026 (decisions 318 and 324); its second, the eyes that look at what the body attends to and make small moves, is on:
`face.gaze` and `face.darts` 1 in the files since the owner's yes on its pair film that evening (decisions 320 and 325).
Since 6 December each eye is turned up by what its pupil points under its joint's look (3.0 and 4.1 degrees, measured on
the face mesh): `face.pupil_aim` 1, decision 418, at rest too, kept by the owner's yes on its pair film (decision 419). Since that evening the lids follow an eye that is turned up over its rest: `face.lid_follow` 1,
decision 428, built by the owner's word on the plan of the look and kept by his yes
on its sheets (decision 431).
F12, the face that answers what happens to the body (pain at a hit by its impulse, the eyes shut at a blow, a wince
before a blow seen coming, fright while it falls, effort while it gets up), is on: `face.react` 1 in the files since
the owner's yes on its film and the sheet of its faces that evening (decisions 321 and 326).
On 7 December 2026 the skin brought forward over the left lid's fold was moved onto the fold's line (decision 452, section
3) and the lids' clean zone of F2 was read again from the lids as they are (decision 454).

## 1. The owner's words

- "Теперь давай займемся мимикой нашего ragdoll. Сделай так, чтобы он мог делать лицом похожие эмоции как на фото."
- "Еще я обратил внимание, что мы нарисовали складки над веками и при некоторых эмоциях эти складки уезжают наверх и меняют
  форму! Это очевидно недочет."
- "Также в мимике нашего ragdoll есть дефект с закрытыми глазами, они выглядят неестественно и криво."
- "Запланируй работу над мимикой. Сначала исправляем текущие недочеты (складки над веками и закрытые/сомкнутые веки), затем
  работаем над мимикой."

## 2. What the face could do on 4 December 2026, before F1

Held against the code and the assets on 4 December, and kept as that day's record. What the parts changed since is in their
own sections: the material's switches (`Use Delta Maps` off, `Use Delta Calculation` on) in F3; the lashes in F5; named
expressions asked in a session through `Sandbox.Face` in F6; the blink, the gaze, the pupils' aim and the lids that follow the
look in F11 (`face.pupil_aim` and `face.lid_follow` are part of the rest since decisions 418 and 428); the face that answers the
body in F12. A headless run poses the face by its rig when its scenario gives `body.face_controls` (F1's probe, `face_alive`,
`face_reacts`).

- **The rig poses the face.** `USandboxFaceRigComponent` (`Source/SandboxCharacter/Private/SandboxFaceRigComponent.cpp`) runs the
  MetaHuman's rig (RigLogic, from the face mesh's DNA) for raw controls by name and gives the bones to a native animation
  instance. It touches no body and nothing a run measures; a headless run makes no face rig.
- **The rig's wrinkle maps reach the skin behind a switch at 0** (F1). The rig has 82 "animated maps", each of 41 twice, for the
  relief and for the colour. The skin's material `M_skin_unified_baked` has one scalar for each of the 41, by the relief's name
  (`head_wm1_normal_head_wm1_blink_L`), and that one drives both. With `face.wrinkle_maps` over 0 the component works the maps out
  and sets the scalars, each by its region's share (`face.wrinkle_lids`, `face.wrinkle_brows`, `face.wrinkle_cheeks`,
  `face.wrinkle_mouth`, `face.wrinkle_neck`). At 0 nothing is worked out and no material is touched (the files' value until
  the owner's yes to F3; 1 since).
- **A map is a difference laid over the skin's own texture, not a texture in its place.** Read in the material's graph on 4
  December (the function `MF_skin_animated`; this face's instances have `Use Animated Maps` and `Use Delta Maps` on). The colour
  is the skin's plus (the map less 0.5) times 0.5, in sRGB; the normal is the skin's plus 2 times (twice the map less 1); each
  through the map's mask times the rig's weight. The masks are the ten slices of `T_head_wm_msk_Array`, 2048 px. This face's
  difference textures are coarse beside its skin's 4096 px: `T_Face_Normal_Animated_WM1` to `WM3` are 1024 px and the three
  colour ones 512 px. The maps are drawn at the material's high and epic quality only.
- **The blink's masks** cover each upper lid from its edge up toward the brow (in the texture u 0.29 to 0.48 and 0.52 to 0.71,
  v 0.31 to 0.39), not the lower lid.
- **An expression is a scenario's keys only.** `body.face_controls` gives keys from the scenario's start, linear between them. A
  session and the headset show the face at rest. The rest is two tuning values, `face.eye_look_up` and `face.eye_widen`.
- **No blink, no gaze, no link to the body's state.** FR-23 (pain, fright, eyes shut, calm, blinking; M5, "Should") is not begun,
  and N5's view of what the body expresses was never built.
- **No corrective shapes.** The face mesh has no morph target (F1's probe reads 0): what the lids do is the joints' alone.
- **No eyelashes are drawn.** The face mesh has its lash cards and a material for them, `MI_Face_Eyelashes`, whose mask is the
  placeholder `T_Flat_Black_M`: fully transparent. No picture of the face, open or shut, shows a lash, on today's head or on
  `SandboxNPC70`. (The cause, found in F5: the character's own lash type is `NONE`.)

Scenario `face_expressions` runs seven expressions (neutral, the jaw open, speech, a smile, pain, a shout, the eyes shut). Its
sheet of 4 December is the look before this work (section 9).

## 3. What was found

### The fold over the upper lid

Decision 295 drew the fold the photos have: a line in the colour and the relief of the skin's texture (`folds` of
`Specs/face/skin_detail.json`) and 2 mm of the wrap brought forward (`lid_fold` of `Specs/face/local_edits.json`). The owner took
its look on an open eye at rest. Since decision 415 (6 December) the skin over the lid's outer half also comes down onto
the lid by 0.19 cm (`lid_hood` of the same spec), the line with it. Since decision 422 the hood ends at the eye's outer corner: run on past it, it made a roll of skin with a groove under it that the photos lack. Since decision 423 the relief map has no slope of the delivery's fold in the last 1.3 cm before the left eye's outer corner, and no crease past either corner: with the shape's own fold there, the two shaded a dark band. Since decision 424 the drawn line is thin, 0.6 mm at half its depth for 1.5 mm, with no shade under it and less brown (`width_tx` 3, `under_shade` 0): over the hood's own shade the band of decision 295 read as a stroke of a make-up pencil (the owner's word). Since decision 426 the left eye's line lies 0.36 of an iris radius lower over the pupil (0.45 at the inner side), on the photo's line: it had been read from the shade under the brow. Since decision 452 (7 December 2026) the skin brought forward over the left fold (`lid_fold`) follows that moved line too, 2.7 mm lower over the pupil: the roll lies just over the dark line. Since decision 416 the lids' edges lie lower against the iris, the
lower by 0.15 cm and the upper by 0.08 cm (a second `lid_arch`): the open eye is 0.7 to 0.9 mm taller. Since decision 417
the eye's corners lie lower, the outer by 0.18 cm and the inner by 0.12 cm (`canthus_drop`): the upper edge is an arch, and
the line the lids shut along waves 0.3 to 0.5 mm rms where it waved 0.15. The line is fixed to the skin's texels, not to where
the skin tucks under:

- **The brows up:** the skin under the brow goes up and takes the line with it, a tall dark arch far over the eye. A person's
  fold rises a little and opens.
- **The eyes shut:** the line stays a sharp arc over the shut lid. A person's fold is all but gone.
- **Pain, half shut:** the line doubles the lid's own edge.

### The shut lids

Filmed close on 4 December: both eyes, each eye, the quarter, the profile and from above, at blink 0, 0.5, 0.75 and 1, on today's
head, on today's head with `face.eye_look_up` at 0, and on `SandboxNPC70` (the MetaHuman's own head, the same rig controls).

1. **The edges do not meet (the shape).** The upper lid's edge comes down in a wave. In the middle of the left eye a dark gap
   with the eyeball in it is left at blink 1, and toward the corners the lids run over each other. The lid's wet rim is turned
   outward and shows as a pale glossy ribbon along the eye. **The cause is not proven.** `SandboxNPC70` shuts in a smooth line
   by the same controls, so it lies in today's head: its lids are the wrap's (`Tools/python/head_lids.py`, the arch of decision
   292, the skin brought forward of 295), and the closing is the rig's own, made by the cloud for that shape. Which of them
   bends the edge only a trial tells (F4).
2. **The lid's skin is rubbish where an open eye hides it (proven).** The delivered head had its eyes open, so nothing was ever
   photographed there. The bake put the delivery's lashes into it, dark combs on the right lid, and smeared streaks on both. It
   is already in the base bake (`Specs/face/source/bake_like_cd`, `T_Face_BC.png`, about u 0.36 to 0.46 and 0.54 to 0.66, v 0.30
   to 0.38). This is the dark dash seen on the right lid.
3. **The open eye's fold and relief stay on the unrolled lid.** The drawn arc of 295 above, and under it a ridge of the normal
   map: a second contour.
4. **No lashes** (section 2). A shut eye is read by its line of lashes; without them the bare seam shows.

**Ruled out:** the rest's raised gaze. With `face.eye_look_up` at 0 the shut eye is the same.

### The expressions

- **The smile is closed and rubbery.** The mouth's corners go, the cheeks and the lids do not, no fold deepens.
- **An open mouth shows mostly the lower teeth,** large and yellow. The photo's laugh shows a row of upper teeth.
- **The brows up leave the forehead smooth,** and the frown does not deepen the lines between the brows: the wrinkle maps again.
- **A picture early in a run could be of smooth skin.** The textures came in by the clock, not by the run's time: on 4 December
  the picture at 1.2 s was of blurred skin in one run of two. Since F1 a rendered run loads its character's textures whole before
  its first picture.

## 4. The references

Six photos the owner gave on 4 December, kept under `Saved\Reference\photos\expressions` beside the head's six. **They stay on
the disk: never committed, published or uploaded** (the owner's rule of 3 December for every photo). An expression is named here
by what the face does.

| Name | The face | What it needs beyond the rig's controls |
| --- | --- | --- |
| e1, the laugh | A wide laugh, a row of upper teeth, the cheeks up, the eyes narrowed, crow's feet | The teeth (F10), wrinkle maps, the lids |
| e2, the brows up | The brows raised, lines across the forehead, the gaze aside, a palm over the mouth | Wrinkle maps, the fold (F3), the gaze (F11); the palm is the body's (F13) |
| e3, stern at rest | The lips closed, the lids heavy, the gaze straight | Little: the nearest to today's rest |
| e4, the frown | The brows down and together, the lips pressed, a look from under the brows | Wrinkle maps between the brows |
| e5, sharp speech | The mouth open, the lower teeth, the eyes narrowed, the gaze aside, a finger raised | The lids, the gaze; the finger is the body's (F13) |
| e6, the soft smile | The mouth almost closed and uneven, the eyes down to slits, the cheeks up, the head tilted | Wrinkle maps, the lids, the fold all but hidden |

## 5. Goals, acceptance and the rules that bind

**The goal.** Stage 1: a blink, a squint and shut eyes that read as a person's from the player's distance and close up, with the
fold of decision 295 behaving as skin does. Stage 2: the six expressions, each recognisably the photo's, shown by name in a
scenario, a session and the headset, and a face that blinks, looks and answers what happens to the body.

**How a part is passed.** By the owner's yes on pictures (decision 104): for a change that a photo shows, three pictures, the
photo, before and after; for the lids, where no photo has shut eyes, before and after from the five views of section 9. Figures
only bound a part. The figures in the parts below are proposals until the owner or a first measurement sets them.

**The rules.**

- The owner's rules for the head (3 December): the look is judged on pictures, never by figures alone; no change of the whole
  head; one feature at a time; what the owner has taken stays as it is. **The look at rest, eyes open, is taken** (decisions 276
  to 301, and since then 396 to 431 but 409, 452 and 454): every part of stage 1 shows that picture unchanged, or says what changed and asks.
- Nothing of the face reaches the body: every suite hash stays, with a face and without (`CLAUDE.md`, "Measuring changes
  nothing").
- Text is the source: an expression, a corrective and a cleaned zone are specs and tuning values, the assets are made from them
  by script.
- A new value is built at 0 where it changes a taken look, and switched on by the owner's yes.
- The cost in the frame is measured for each part that adds work every frame. Nothing was optimised for the headset then
  (decision 302); since decision 390 the headset's runs start with the values of `Config\HeadsetCVars.txt`, while the face's
  look is judged on the desktop's values, and `Tools\frame-budget.ps1` (decision 393) holds the frame after a build of the face.
- A build of the face needs the head import made again (`Content/HeadImport` is absent by decision 303; the chain is about 6
  minutes) and, after it, the uniform's cloth (`Tools\outfit-style.ps1 -Steps apply`, decision 307), the grooms' colours
  (`Tools\metahuman-outfit.ps1 -ColorOnly`), both `Tools\hair-style.ps1` specs and the fold's textures on the skin's
  materials (`Tools\face-fold.ps1 -Force`, F3 and F7: export, textures, apply) and the lashes' materials
  (`Tools\metahuman-head.ps1 -Steps lashes -LashesSpec Specs\face\lashes.json`, F5); the lids' corrective,
  `Specs/face/lid_close.json`, is put back from git (decision 420's fit), and fitted again (`Tools\lid-close.ps1`, F4) only by
  the owner's yes on a sheet (decisions 422 and 451). The import is removed again after the part unless the owner says
  otherwise.
- Read before a part's plan: `docs/pitfalls.md`, "Assets, the MetaHuman, maps and lighting" and "Measuring, runs and tests";
  for F6, F11 and F12 also "The session, recordings and the headset".

## 6. Stage 1: the defects

### F1. The tools to see and to measure the lids

Built on 4 December 2026 (decision 305; the figures in `docs/testing.md`, "The face, F1"). No look changed.

- **The study as one call:** `Tools\face-film.ps1 -Tag <name>` renders scenario `face_lids` from the views of section 9 through
  one queue and writes a sheet a view. The scenario holds the four states of section 9, then the brows up, the squint and the
  frown. `-TuneB` or `-CharacterB` adds a second row to every sheet, before over after, and `-Diff` says how far each picture of
  it is from the first row's. Five views of four states in two rows take 30 s.
- **The posed face as numbers:** a scenario's `body.face_probe` writes the face's points at its moments, by the engine's own
  skinning of the mesh's finest level with the rig's bones (`FSandboxFaceProbe`). `Tools\face-probe.ps1` measures the lids from
  them (`Tools/python/face_probe.py`). Across each eye's width: how much of the eyeball a viewer in front sees, how far the lids
  have run over each other, the edges' wave; then the wet rim's facing and how much of it is seen, and where the drawn fold lies
  over the upper lid's edge. `-Characters` runs other heads beside. It reads, and writes nothing to the face.
- **The rig's maps to the material:** section 2. `face.wrinkle_maps` was built at 0; it is 1 in the files since the owner's
  yes to F3 (decision 308). At 1 the pictures change where a map acts and the frame costs no more that can be measured.

**What the probe says of the shut eye** (blink 1; `SandboxNPC70`, the MetaHuman's own head, beside today's):

| At blink 1 | Today's head, right eye | Left eye | `SandboxNPC70`, right eye | Left eye |
| --- | --- | --- | --- | --- |
| Eyeball seen from the front | none | 0.25 mm at most, over 16% of the width, in the middle | none | none |
| The lids run over each other: toward the nose, in the middle, toward the temple | 2.00, 0.42, 1.70 mm | 2.08, 0.18, 1.60 mm | 1.00, 0.73, 1.56 mm | 0.86, 1.05, 1.45 mm |
| The upper edge's wave, peak to peak | 1.00 mm | 1.32 mm | 0.57 mm | 1.23 mm |
| The lower lid's rim seen from the front | 18 mm2 | 24 mm2 | not measured | not measured |

- **The MetaHuman's own head shuts by laying the upper lid about 1 mm over the lower one along the whole eye.** Today's head lays
  it 2 mm over toward the corners and 0.2 to 0.4 mm in the middle, and there the left eye shows the eyeball. This is what section
  3 saw: the gap in the middle, the lids over each other at the corners. A crossing is no defect by itself; an uneven one is.
- **The lower lid's rim faces the viewer** at 55 degrees from straight up, open or shut. 18 to 24 mm2 of it is seen on the shut
  eye: the pale ribbon. `SandboxNPC70` was built at a lower level of detail and has no strip of the rim to measure it by.
- **The drawn fold does not come down with the lid.** At blink 1 the line has moved 0.5 to 0.8 mm and the lid's edge 8.3 to 8.7
  mm: the line lies 9.5 mm (right) and 12.0 mm (left) over the edge, against 2.5 and 4.9 mm on the open eye. The brows up carry
  it 7.5 and 8.3 mm up. The frown brings it 4.2 and 4.6 mm down, to the lid's edge and past it.

**Done:** the suite's 331 scenarios kept their hashes (`face_lids` is new). The probe's figures say what section 3 saw. With the
switch at 0 the pictures are today's within what two runs of one build differ by; "to the pixel" cannot be held, because two
rendered runs of one build do not give the same picture (section 9).

### F2. The lid's skin cleaned where the open eye hardly shows it

Built on 4 December 2026 (decision 306; the figures in `docs/testing.md`, "The face, F2"). Taken by the owner
that day on the pictures, before over after from the five views, the change on the open right eye among them: "Принимаю".

- **The plan's border was wrong.** It was to be "the texels no camera sees on the open eye". Nearly none is hidden: a viewer
  in front sees all but a few hundred texels of each lid. The open eye does not cover the lid's skin, it gathers it into a
  slit under the fold, and the closing eye spreads it out. So the zone is read as a share: how much of a texel the open eye
  shows against how much a closing one does, from the mesh (`Tools/python/lid_zone.py` on a run of `Tools\face-probe.ps1`,
  written to `Specs/face/lid_shown.png`). To make it again after a change of the lids' shape: `Tools\face-probe.ps1`, then
  `python Tools/python/lid_zone.py Saved\Matrix\face_probe\SandboxNPC70W --out Specs\face\lid_shown.png`, 50 s.
- **The zone:** the share under 0.8, of that the two pieces that hold the lids themselves: 58305 texels, a band on each upper
  lid from over the lashes to under the drawn fold. Spec `lid_clean` of `Specs/face/skin_detail.json`, made by
  `Tools/python/head_detail.py` before anything else is laid on the face.
- **Read again on 7 December 2026 (decision 454)** from the lids as they are after decisions 415 to 422 and 452, by the same
  two steps: 86,934 texels under 0.8 for 72,278; the skin baked again with it. A dark red streak of the bake at the outer
  corner of the closing and shut lid is gone; the open eye and the face are as before.
- **The fill:** the relief is a membrane stretched from the zone's edge. The colour is one stretched from 60 texels farther
  out, faded in over 20 texels inward from the edge, with the MetaHuman's fine detail laid on it as on the rest of the face.
  The first fill took the colour from the zone's own edge, which is the shadow the bake has under the fold: the shut lid was an
  even brown band. No texel outside the zone changes.
- **What changed in the pictures.** Closing and shut: the dark comb on the right lid and the streaks on both are gone, and the
  lid is skin of one tone. The brows up: the comb is gone from the raised lid.
- **The open eye changed in one place, told to the owner and taken.** The right eye's lid showed a part of the comb at
  rest too, a row of dark dashes on the strip of skin over the lashes. It is gone: 1.5% of that view's pixels differ by more
  than 8 of 255, all on that strip. The left eye and the quarter's view are as before (0.03% and 0.12%).
- **Left as it is:** the fold's drawn line and the shade under it, which stay over the shut lid (F3); the lids' edges (F4).


### F3. The fold over the lid follows the expression

- **Measure first:** how far the drawn line goes, by the probe, at blink 0.5 and 1, the brows up, the squint and the frown.
- **The first way:** the rig takes the fold out as the lid comes down or the brow goes up. A map is a difference over the base
  (section 2), so the fold stays in the skin's base texture, as decision 295 drew it, and its opposite goes into the blink's
  difference. What F1 found that this has to deal with:
  - The blink's mask is not whole along the line: 0.29 to 0.84 on the left eye, weakest over the pupil, and 0.49 to 0.81 on the
    right. The difference has to be stronger where the mask is weak.
  - The colour's difference reaches 0.25 in sRGB either way at most, and this face's difference textures are 512 and 1024 px. The
    line is 7.5 texels wide at 4096. The fold needs difference textures of its own at the skin's size; the material takes them as
    parameters.
  - The brows' masks lie on the line too: the outer brow's raise 0.2 to 0.56 on the left eye, the frown's 0.12 to 0.87. That is
    what a raised or a lowered brow can drive.
- **Read after F2, on 4 December, before F3's plan** (the probe's `maps` of scenario `face_lids` and the material's graph;
  nothing built):
  - On the open eye at rest the rig drives no map at all: with the switch on, the rest picture has to stay as it is.
  - The blink's map is at 1 on the shut eye and at 1 with the brows up as well (the rig drives it by the raised brow too),
    so one difference serves both of the owner's cases. The frown drives the lowered and the drawn-together brows' maps, the
    squint the inner squint's and the cheeks'.
  - The masks cannot be put right for this face: the material reads `T_head_wm_msk_Array` by a plain sample in
    `MF_HeadMask_TexArraySample`, not by a parameter, and the array is Epic's and shared.
  - The difference's reach: the relief's is wide, 2 either way, enough at any mask. The colour's is 0.25 in sRGB times the
    mask, 0.07 where the left eye's mask is 0.29, and the drawn line darkens the skin by about 0.2 there: the difference
    takes the line's relief out whole and its colour only by a third over the left pupil, by a half to all elsewhere.
  - The material has a second way to take the maps, whole textures in place of differences (`Use Delta Maps` off: the
    parameters `Basecolor Animated cm1` to `cm3` and `Normal Animated wm1` to `wm3`, placeholders on this face). How it mixes
    them is not read yet. F3's plan begins there: if a whole map is mixed in by the mask, a map brighter than the clean skin
    can make up for a weak mask.
- **Built on 4 December 2026, the first way (decision 308; the figures in `docs/testing.md`, "The face, F3"), and taken by the owner on 4 December 2026 on the gate's film and the sheets ("Да"): `face.wrinkle_maps` is 1 in the files.** (Built at 0; the yes set it to 1.)
  - **The material's second way is what makes it hold.** With `Use Delta Maps` off and `Use Delta Calculation` on, the skin's
    material gives, in the linear colour and for the normal's vector alike, the skin plus (a set's whole map minus one
    original shared by the three sets) times the sum of that set's masks, each times its map's weight
    (`MF_skin_animated`, `MF_AnimatedMaps`). The map and the original are textures of our own at any size, so the difference is
    not held to 0.25 in sRGB: the fold's opposite is divided by the mask and still fits.
  - **The tool:** `Tools\face-fold.ps1` (spec `Specs/face/fold_follow.json`). `Tools/python/face_fold.py` reads the folds of
    `Specs/face/skin_detail.json` through `head_detail.py`'s own `fold_maps`, the skin's colour as built and Epic's mask of
    the blink, and writes four textures at 4096: the colour the fold took away over the mask and black as its original; minus
    the fold's slopes over the mask, half in the map and minus the other half in the original, so the pair reaches twice
    what one normal map holds. `Tools/python/face_fold_editor.py` imports them under `/Game/Face/SandboxNPC70W/Fold` and sets
    them and the two switches on the face's three skin material instances; the second and third sets' maps are the original
    itself and add nothing. `-Steps restore` puts the switches back.
  - **What the textures cancel at a full blink:** the colour whole along both lines; the relief whole on the right eye and
    0.55 at least, 0.93 in the mean, on the left, where the mask falls to 0.28 over the pupil and half a normal map is full.
  - **The pictures** (`Tools\face-film.ps1 -Tag f3_on -States all -Views all -TuneB "face.wrinkle_maps=1"`): with the maps at
    0 the new materials give the pictures of before, to the noise; at 1 the open eye at rest is the same to the noise; the
    dark arc is half gone at blink 0.5 and gone on the shut eye and with the brows up, in every view.
  - **With the brows up nothing of the drawn line is left**, since the rig drives the blink's map to 1 there. The photo of e2
    has a soft crease close over the lid there and no dark arc: the picture is nearer to it than a line carried 8 mm up, and
    the crease itself is the expression's (F9).
  - **What it does not touch:** on the left eye a brown band runs on from the line's outer end down to the outer corner, shut
    or open. The difference picture ends where the drawn line ends: the band is the bake's own shade, not decision 295's line.
    It is told to the owner with the pictures.
  - **What it costs the expressions' parts:** this face's own difference textures (`T_Face_Normal_Animated_WM1` to `3`,
    `T_Face_Basecolor_Animated_CM1` to `3`, Epic's, 1024 and 512 px) are no longer read. A wrinkle an expression needs (F6
    on) goes into the same whole maps, beside the fold's opposite. Until then `face.wrinkle_brows`, `face.wrinkle_cheeks`,
    `face.wrinkle_mouth` and `face.wrinkle_neck` were 0 in the files (1 since F7, decision 319): the first set's other masks lie on the fold's line too
    (the brow's raise 0 to 0.56, the inner squint), and their weight would take the fold out a second time.
  - **After every build of the face** the materials are the build's again: `Tools\face-fold.ps1 -Steps apply` (with
    `textures` before it when the folds or the skin's colour changed). Since F7 the maps are made from the build's own
    difference textures, so it is `Tools\face-fold.ps1 -Force` (export, textures, apply; F7 below).
- **If that does not hold:** a weaker drawing and more of the shape. That changes the taken look at rest (decision 295's C) and
  goes to the owner as its own question.
- **Done when:** at rest the fold is decision 295's to the eye; shut, no dark arc over the lid; the brows up, the fold rises
  with the lid's skin by no more than the photos of e2 show and does not darken; the owner's yes.

### F4. The lids meet

- **The trial that names the cause:** the head built from the base wrap without the edits of 292 and 295 (as a copy of the
  character, never the committed one), shut, and measured by the probe beside today's. If it shuts clean, the edits bend the
  edge; if not, the wrap's lids or the rig made for them do.
- **The trial, run on 4 December 2026** (`docs/testing.md`, "The face, F4: the trial"): three copies built from the base
  wrap with the other edits kept, without the lids' two edits, without the arch of 292 alone and without the fold's shape of
  295 alone, measured beside today's head and `SandboxNPC70`. Both causes are there:
  - The fold's shape (295) does nothing to the lids: with it or without, the figures are the same to 0.02 mm.
  - The arch (292) bends the upper edge: it adds 0.6 to 1.1 mm of crossing toward the corners (2.0 and 1.7 mm against 1.4 and
    0.6 on the right eye) and doubles the upper edge's wave on the shut eye (1.00 and 1.32 mm against 0.51 and 0.65).
  - Without it the lids still do not meet in the middle: crossed 0.26 mm on the right eye and 0.04 on the left, where the
    eyeball is seen 0.25 mm over a fifth of the width, as on today's head. `SandboxNPC70` crosses 0.7 to 1.1 mm there. That is
    the wrap's lids or the rig made for them.
  So the repair cannot be "take 292 back": the middle would stay open, and the open eye's arch is taken. It is the corrective.
- **The repair, by what the trial says.** Preferred, because it leaves the open eye alone: a corrective of our own on the lids'
  joints, by the blink's share, fitted from the probe so that the upper edge lands on the lower one along a smooth line, the
  rims turned to each other (a spec, `Specs/face/lid_close.json`, laid on the rig's joints by the component, behind a
  switch at 0). Otherwise the lid's shape in the wrap, which is the owner's question, since 292 is taken.
- **Proposed bounds at blink 1,** put right by F1's measure of the MetaHuman's own head: no eyeball seen anywhere across the eye;
  the upper lid over the lower by an even amount, within 0.5 mm of its mean across the eye and no more than `SandboxNPC70`'s 1.8
  mm; the upper edge's wave no more than `SandboxNPC70`'s right eye's, 0.6 mm peak to peak; the wet rim not seen from the front,
  the quarter and the player's height. The wave held at 0.5 and 0.75 too. (The first proposal, "no crossing over 0.3 mm", would
  have failed the head that shuts well.)
- **Built on 4 December 2026 (decision 309; `face.lid_close` 1 in the files since the owner's yes of 4 December 2026, "Да"; `docs/testing.md`, "The face, F4:
  the corrective").** `USandboxFaceRigComponent` adds to the rig's pose, for each eye's blink control and by its value, a
  translation of ten of the lids' joints (the upper and the lower lid's three edge joints and the two corners' pairs), read
  from `Specs/face/lid_close.json` for the face mesh by its name. The spec is fitted, never written by hand:
  `Tools\lid-close.ps1` probes the face (the probe now writes each vertex's bones and weights and every bone's place,
  `face_probe_skin.bin`), `Tools/python/lid_close.py` solves by least squares for the translations that put the upper lid's
  edge 0.8 mm under the lower's at every place across the shut eye, both edges smooth, the skin round the eye moved little,
  and the probe measures what the engine then gives. The skinning is linear in a joint's translation, so the fit's figures
  and the engine's agree to 0.01 mm.
  - **What it gives, shut:** no eyeball seen on either eye (the left showed 0.25 mm over 16% of its width); the lids crossed
    0.84, 0.80 and 0.80 mm at the inner corner, the middle and the outer corner on the right eye and 0.81, 0.75 and 0.79 on the
    left (2.00, 0.42, 1.70 and 2.08, 0.18, 1.60 before; `SandboxNPC70` 0.7 to 1.0); the upper edge's wave 0.47 and 0.60 mm
    (1.00 and 1.32). At a blink of 0.5 and 0.75 the wave is 0.43 to 0.56 mm (0.88 to 1.26) and the corners no longer cross
    while the middle is open (0.0 to 0.13 mm at 0.75, 0.48 to 0.74 before). The skin moves 2.2 mm at most.
  - **The open eye is the rig's to the last digit** (no point of the face moves at blink 0, nor with the brows up, in the
    squint or the frown), and so is every other state: the corrective is the blink's alone.
  - **The half blink changes a little:** the corrective is laid on in proportion to the blink, so at 0.5 the corners stand
    0.3 to 0.9 mm more open than before and the middle 0.2 to 0.4 mm less.
  - **One bound was wrong and is taken out: "the wet rim not seen".** On the shut eye a band 1.4 to 2.7 mm high shows under
    the upper lid's edge, the lower lid's wet rim, which faces up and forward (54 degrees) on this head. A fit that brought
    the rims' front edges together hid it and was worse on the pictures: the upper lid comes 1 to 2.5 mm further down, the
    lids cross 3 to 5 mm inside, the eye is shut at 0.75, the upper rim turns out toward the viewer or the line sags. The
    MetaHuman's own head shows the same band on its shut eye (F1's film of both heads); it is where the lashes lie. So the
    aim is that head's own shut, and the band is F5's.
  - **Tools:** `Tools\lid-close.ps1` (`-Steps probe,fit,check`). After a build of the face the committed fit is put back from
    git, and a new one is made only for a sheet the owner chooses on (decisions 422 and 451).
  - **Fitted again on 6 December 2026 (decision 420).** After the eye's corners were brought down (decision 417) the first
    fit's weights left the shut lids meeting along a line that waved 0.53 mm rms (left) and 0.28 (right), with a kink on
    the close film. With the smoothness weighed 10 and the skin 3, the tool's values since, it is 0.19 and 0.15; the
    half-way blink is 0.1 to 0.3 mm more open and the lids cross 0.34 to 1.5 mm. On under the owner's delegation and
    kept by his yes on its sheet (decision 421).
    The suite's hashes do not move (331 the same); the frame costs nothing that can be measured.
- **Done when:** the bounds hold and the owner says yes to before and after from the five views, and to a blink in real time.

### F5. Eyelashes

- First find how the build chooses the lashes and why the mask is the black placeholder (the character's own choice of lashes,
  or the build's quality). Then lashes as the photos have them: sparse and light.
- This changes the open eye, so it is shown at rest too: the photo, before and after.
- **Built on 4 December 2026 (decision 310; taken by the owner on 4 December 2026 on the gate's film and the sheets ("Да"); `docs/testing.md`, "The face, F5: the lashes").**
  - **The cause.** The lashes are the character's own choice (`HeadModelSettings.Eyelashes` of the MetaHuman character), and
    its type is `NONE` on a character made by script: the build then gives the lash cards the mask that is black everywhere.
    Not the build's quality. `SandboxNPC70` reads `NONE` to this day.
  - **The tool.** `Tools\metahuman-head.ps1 -Steps lashes -LashesSpec Specs\face\lashes.json`: the type on the character
    (`SHORT_SPARSE`, the cards and not a groom of strands), then a build of the face; the colour (a muted brown, melanin 0.4,
    redness 0) and how solid a lash is drawn (the materials' opacity 0.6) on the built face's two lash materials at once.
    Without a spec the step only reads.
  - **After every build of the face** the materials are the build's again (opacity 1): the step again.
  - **What it gives.** At rest the eye gains thin lashes under the lower lid and a few over the outer corners; the upper
    lashes are mostly under the fold of the upper lid. Shut, the upper lashes lie over the lower lid. They follow the lids
    through the blink, the squint and F4's corrective. No suite hash moves; the frame costs what it did.
  - **Not put right.** Three or four lashes of the right eye's upper lid come out through the skin of the fold above it,
    seen in the close views of the open eye; the band of the lower lid's wet rim above the lashes on a shut eye is still
    seen, thin lashes do not cover it. The owner's no is one run: the spec's opacity 0 draws none.

### The gate of stage 1

One film for the owner: a standing body close up, blinking, squinting and shutting its eyes in real time, with the five views'
sheets beside it, before and after.

**Filmed on 4 December 2026** (`docs/testing.md`, "The face: the gate of stage 1"): `Saved\Films\f_gate\pair.mp4`, the
switches at 0 beside F3 and F4 on, the lashes in both, and the views' sheets `Saved\Films\f_gate_views`. The gate is
passed by the owner's yes to F3, F4 and F5. **Passed on 4 December 2026 ("Да").**

## 7. Stage 2: expressions

| Part | What is built | What the owner sees |
| --- | --- | --- |
| F6, expressions by name | Named expressions in a spec (`Specs/face/expressions.json`), eased from one to the next over the rest, in layers (the emotion, the blink, the gaze, the mouth); a scenario's event and a console command (`Sandbox.Face`), so a session and the headset show them. **Built (decision 312)** | The face going from one expression to another in a film; the rest unchanged |
| F7, the wrinkle maps on | F1's switch at 1 over the whole face. If the MetaHuman's own maps put its wrinkles in place of this skin's, the maps are made again as this skin plus what the MetaHuman's maps add. **On by the owner's yes (decision 319)** | A film pair, the maps off and on: the brows up, a smile, the frown, pain |
| F8, the stand against the photos | Built (decision 316): `Tools\face-match.ps1`. For a reference: the photo, today's face at rest and the trial, the camera where the photo's stood, each picture turned and scaled by its own eyes. A first guess of the controls from the photo by the face finder already used for the head, whose model does give expression weights | A sheet an expression |
| F9, five expressions | e3, e4, e6, e5, e2, in that order, one at a time. e3 is `stern` (decision 317), taken by the owner (decision 322); e4 is `scowl` (decision 323), taken by the owner (decision 327); e6 is `soft_smile` (decision 328), taken by the owner (decision 329); e2 is `brows_high` (decision 330), taken by the owner (decision 331); e5 is `sharp_speech` (decision 334), taken by the owner (decision 335). **Done, 4 December 2026** | The photo, before and after, each by a yes |
| F10, the teeth, then the laugh | The laugh is `laugh` (decision 332), taken by the owner with the teeth as they are (decision 333): their colour and shape stay. **Taken out of the face by the owner that evening (decision 338): the smiles that stay are `soft_smile` and `smile`.** Measured on 4 December (below): the rig shows the upper row and can place both rows; their colour is a texture of the built face; their shape is the character's and needs a build. Then e1, after F9 | The laugh with its row of upper teeth |
| F11, the eyes alive | Step 1, the blink, on by the owner's yes (decisions 318 and 324); step 2, the gaze and the small moves, on by the owner's yes (decisions 320 and 325); the lids follow the look by the rig itself, about 45% of the way up, and by `face.lid_follow` the rest of it (decision 428). A blink at intervals drawn by `FSandboxChance`, the gaze on the viewer or a threat in a session with `-Perception`, small moves of the eyes, the lids following the gaze | A film of a standing body |
| F12, the face by the body's state | On by the owner's yes (decisions 321 and 326). FR-23: pain by a hit's impulse, fright and shut eyes before a blow that is seen, effort in the get-up, calm at rest. The face listens to the body's events; the body knows nothing of it | Films of hits, falls and get-ups |
| F13, the hands of e2 and e5 | A palm at the mouth (L3's palm on the face is there) and a raised finger (the finger rig). The body's work, not the face's: placed by the owner when it comes. **Put off by the owner, 4 December 2026 (decision 336)**; read for it that evening and changed nothing: `UpdatePalm` lays a palm on a place of the head given in the head's own frame, as the hand that holds a struck cheek does, and the finger rig has four poses, none that points | The expression with its gesture |
| F14, this person's own mimic | Only if the look after F9 and F10 is still a stock one: maps of this face's own lines, corrective shapes, a flush in anger. **Built at 0, 4 December 2026 (decision 337)**: the face's own lines deepened by the expression in the skin's whole maps, and a flush of the skin by the expression; no corrective shape; the mouth's inside tried and left. **The lines are on by the owner's yes (decision 339), the flush by the owner's yes (decision 340): done** | The owner's yes on each of its two sheets |

F6 to F8 are code and tools and change no taken look. F9, F10 and F14 change what is seen and go by the owner's yes.

**F8, built on 4 December 2026 (decision 316; `docs/testing.md`, "The face, F8").**

- **The tool.** `Tools\face-match.ps1` with `Specs/face/match.json`: the face finder (MediaPipe's face landmarker, on
  this machine) reads the photos; `Tools/python/face_match.py` plans a film a photo; one call of `Tools\film.ps1` renders
  them; the finder reads the rendered pictures; a sheet a photo is drawn. Six photos 22 s, one 12 s.
- **The camera.** The finder gives each photo's head a turn and a place before its camera. The direction from the head to
  the camera, in the head's own frame, is laid on the body's head: the camera stands that way from the spec's point of the
  head, 150 cm off, 21 degrees across (a portrait's distance; the photos' own are not known). The finder reads the rendered
  pictures at the photos' directions to within 0 to 4 degrees (e2's rise 6 against 10), so the spec's correction for the
  body's head, `head_deg`, is 0.
- **The sheet** (`Saved\Matrix\face_match\<photo>\sheet.png`): the photo, today's face at rest and the trial, each turned
  and scaled so that its eyes lie where the photo's do (an eye is the middle of its two corners: a look to the side moves
  the pupil, not the corners); under them the finder's weights that differ most, the photo against the neutral photo and
  the trial against today's rest, and the two cameras. It holds the photo and stays on this disk.
- **The trial** is the first guess, a file of raw controls (`-Controls`), or a named expression (`-Expression`); `-Tune`
  for other tuning (the wrinkle maps' shares). A control the rig does not have is refused by the run itself. A file may
  hold several trials by name: one film holds the face in each in turn, and the sheet has them side by side (four trials
  of one photo 14 s). `renders.png` beside a sheet is the same pictures without the photo.
- **The first guess.** The finder's 52 weights, ARKit's names, through the spec's `map` to the rig's raw controls (51 of
  them; the finder's left is the rig's L: checked by a trial of the left side alone). The neutral photo itself reads as a
  frown of 0.42 and a squint of 0.64, so a guess is the photo's weights less the neutral photo's. What it gave: e1 the
  mouth's corners pulled 0.74 and 0.76 and a squint of 0.16; e2 the brows' inner raise 0.84, the outer 0.65 and 0.21; e4
  the brows down 0.26 and 0.20; e5 the inner raise 0.48 and the jaw open 0.25; e6 the corners pulled 0.55. A guess opens
  no mouth to the teeth and draws no cheek: it is where F9 starts, and no result.
- **What the finder does not see.** The outer brow's raise at 1 on our face reads as nothing (under 0.05); a smile on one
  side at 1 reads as 0.37 of a smile and 0.63 of a dimple. The figures under a sheet say which way a trial is off; the
  pictures above them are what a trial is judged by, and by the owner.
- **In the code:** the face probe's file lists every raw control of the rig, `raw_controls` (263 for this face), which
  the spec's map was checked against.

**F9, begun on 4 December 2026 (`docs/testing.md`, "The face, F9").** An expression after a photo is a named expression
of `Specs/face/expressions.json`, made by eye on the stand's sheets, several trials side by side; it shows only when it
is asked for, so it changes no taken look, and it is the photo's by the owner's yes on the sheet. The gaze is no part of
an expression (it is the gaze's layer and F11's): a sheet shows the expression as it is and with the eyes to the camera.

- **e3, `stern` (decision 317), taken by the owner's yes on its sheet, 4 December 2026 (decision 322).** Against today's rest the photo has the brows lower, the
  eyes under them firm and the closed mouth a straighter, fuller line. The brows down 0.4 and together 0.2, the lower
  lids up 0.3 with the upper held up 0.3 (or the low brows shut the eyes to a sleepy look), the mouth's corners up 0.3,
  the upper lip rolled out 0.2 and the lower 0.12. Tried and left: a pressed mouth and a raised chin (the lips thinner,
  further from the photo), the same at one and a half times (a pout). The sheet with the photo:
  `Saved\Matrix\face_match\e3_neutral\sheet.png`; without it, `Saved\Films\f9_show\e3_stern.png`.

- **e4, `scowl` (decision 323), taken by the owner's yes on its sheet, 4 December 2026 (decision 327).** Against today's rest the photo has the brows drawn
  together and slanted down toward the nose, their inner ends low over open eyes, and a straight, firm mouth. The brows
  down 0.8 and together 1 with their outer ends up 0.6 (the slant: down alone lowers a level brow); the upper lids up
  0.6, the eyes widened 0.3 and the lower lids up 0.3 (or the low brows shut the eyes to a sleepy look, as in e3); the
  mouth's corners up 0.15, the lips rolled out 0.2 and 0.12 and pressed 0.1. Tried and left: the brows down and
  together without the outer ends' raise (a level brow over half-shut eyes), the nose wrinkled (little seen), `stern`'s
  mouth whole (its corners read as the start of a smile under these brows). Short of the photo: its brows' inner ends
  lie lower still, almost on the lids, and it has two short furrows between the brows that the rig's maps draw
  faintly. The stock pose `frown` of F6 stays as it is. The sheet with the photo:
  `Saved\Matrix\face_match\e4_frown\sheet.png`; without it, `Saved\Films\f9_show\e4_scowl.png`.

- **e6, `soft_smile` (decision 328), taken by the owner's yes on its sheet, 4 December 2026 (decision 329).** The photo has a smile with the lips a little
  apart and one corner higher, the cheeks up and the eyes narrowed to slits that still show the iris. The mouth's
  corners pulled 0.75 on the left and 0.45 on the right, the left side stretched 0.2, the lower lip rolled out 0.2,
  the jaw open 0.1; the cheeks up 0.75 and the squint 0.35 with the upper lids held up 0.25 (or the eyes shut whole).
  Tried and left: the lids let down as well (shut eyes, from the camera's height above), the corners at 0.9 (a grin),
  and every way of parting the lips (the lower lip down from 0.08, the jaw from 0.15): on this face the lower teeth
  show before a gap does, and the photo shows none. Short of the photo: its lips are apart, its cheeks stand higher
  with deeper lines from the nose and at the eyes' corners, and its head is tilted, which is the body's. The sheet
  with the photo: `Saved\Matrix\face_match\e6_soft_smile\sheet.png`; without it,
  `Saved\Films\f9_show\e6_soft_smile.png`.

- **e5, the sharp speech, put after F10 (decision 330).** Four sheets of trials gave no mouth to show: with the jaw
  open the lower teeth stand as a row of tall, pointed, yellow teeth and the tongue fills the opening, lit as the skin
  is, where the photo has a dark mouth with a low, even row at its floor. The corners stretched read as pain, not
  speech; the nearest was the jaw 0.5 with the lower lip down 0.2, the corners pulled 0.2, dimples 0.3 and the upper
  lip up 0.15, the brows up 0.6 and 0.4 and the squint 0.4. The tongue's controls drawn in and down change the
  picture little (1116 pixels of a panel). The teeth's shape and colour and the mouth's inside are F10's, and the
  owner's to say; e5 is made after them.
- **e5, `sharp_speech` (decision 334), taken by the owner's yes on its sheet, 4 December 2026 (decision 335).** Made once the owner had taken the teeth as they
  are (decision 333), by setting the lower row and the tongue for this expression as the laugh sets the upper row:
  the tongue down, in, bent down and thin, all at 1, takes it off the opening; the lower row 0.1 down (1.25 mm) with
  the lower lip down 0.45 leaves a low, even row along the mouth's floor, where the row at its own height stood as
  tall teeth and the row 0.35 or more down left only the two canines at the sides. The rest as the nearest of the
  first sheets: the jaw 0.5, the corners pulled 0.25, dimples 0.3, the upper lip up 0.15, the brows' inner ends up
  0.6 and the outer 0.4, the squint 0.4. Short of the photo: its mouth is wider and dark inside, ours lit and pink;
  the raised finger is the body's (F13) and the look aside the gaze's. The sheet with the photo:
  `Saved\Matrix\face_match\e5_speech_finger\sheet.png`; without it, `Saved\Films\f9_show\e5_sharp_speech.png`.
- **e2, `brows_high` (decision 330), taken by the owner's yes on its sheet, 4 December 2026 (decision 331).** The photo has both brows high, the left higher,
  lines across the whole forehead and open eyes; the palm over the mouth is the body's (F13) and the look aside the
  gaze's. The brows' inner ends up 1, the outer ends 1 on the left and 0.7 on the right, the upper lids up 0.3. The
  forehead's lines are F7's wrinkle maps at work. Tried and left: the brows at 0.8 (fewer lines than the photo), the
  eyes widened as well (a startled look). The stock pose `brows_up` of F6 stays. The sheet with the photo:
  `Saved\Matrix\face_match\e2_hand_brows_up\sheet.png`; without it, `Saved\Films\f9_show\e2_brows_high.png`.

**F10's measurement, 4 December 2026 (`docs/testing.md`, "The face, F10: the teeth measured").** No look changes.

- **Where the teeth stand.** At rest and in the stock smile no tooth is seen from the front. The jaw opened alone shows
  the lower row and none of the upper, whose edge stays 0.3 mm above the upper lip's; the stock shout shows the lower row
  4.8 cm wide and 5.9 mm high and no upper tooth: this is why the open mouth of F6's stock poses reads as a grimace. The
  upper row comes out when the upper lip is raised with the corners pulled: at a half, 5.0 cm wide and 5.4 mm high in the
  middle; at all of it, 6.5 mm.
- **What can be changed on a built face.** The rows' places: the rig has controls for each row, up, down, forward, back
  and to the sides, 1.25 cm up or down and 0.87 cm forward or back at 1, so a row can be set for an expression as any
  other control. The colour: the teeth's material reads baked textures of this character
  (`/Game/MetaHumans/SandboxNPC70W/Face/Baked/T_Teeth_BC` and three more), which a script can write as it writes the
  skin's. **What cannot:** the teeth's shape, their gaps and the uneven row are the character's and take a build of the
  face.
- **The laugh, first trials** (the wrinkle maps on by the stand's `-Tune`; pictures without the photo:
  `Saved\Films\f10_show\e1_laugh_trials.png`). The corners pulled, the jaw 0.3, the upper lip up a half, the cheeks up
  and the eyes narrowed give a laugh with its row of upper teeth; the upper row a quarter down (3 mm) fills the opening
  as the photo's does and hides the lower row and the tongue. Against the photo: our teeth are yellower and uneven with
  gaps, and the mouth's corners turn up more sharply than the photo's wide, flat crescent. The laugh itself is made
  after F9, by the owner's yes; whether the teeth's colour and shape are touched is the owner's to say then.
- **The laugh, `laugh` (decision 332), taken by the owner's yes on its sheet with the teeth as they are, 4 December 2026 (decision 333).** After the four of F9: the corners pulled 0.8 with
  dimples 0.4 and the sides stretched 0.3 (a flatter crescent than the corners at 1 gave), the jaw 0.3, the upper lip
  up 0.5 and the upper row 0.25 down, which fills the opening and hides the lower row and the tongue; the cheeks up
  0.75 and the squint 0.45 with the upper lids held up 0.25, as in `soft_smile`. Short of the photo: our teeth are
  yellower, with gaps, and the middle pair stands longer than its neighbours; the photo's eyes keep more of the iris.
  The sheet with the photo: `Saved\Matrix\face_match\e1_laugh\sheet.png`; without it,
  `Saved\Films\f10_show\e1_laugh.png`.
  **Taken out by the owner, 4 December 2026 (decision 338):** "Давай уберем смех, пусть останется только легкая
  ухмылка и улыбка". `laugh` is no longer in `Specs/face/expressions.json` (its controls are the ones above; the file
  with it is commit 4b45aa8's); `soft_smile` and `smile` stay as they are.

**F11, step 1: the blink, built on 4 December 2026 (decision 318) and on since the owner's yes that evening (decision 324; `docs/testing.md`, "The face,
F11").**

- **What it is.** The face blinks by itself: both lids come down over `face.blink_close_s` (0.1 s), stay shut
  `face.blink_hold_s` (0.04 s) and go up over `face.blink_open_s` (0.2 s), slow, fast, slow; the pause from one blink's
  end to the next one's start is drawn between `face.blink_min_s` and `face.blink_max_s` (2 and 6 s: about 14 blinks a
  minute, a person's at rest). A blink shuts what the rest, a scenario's keys and the layers leave open, by
  `face.blink`'s share; with the lids' corrective and the fold's map of stage 1 it is the shut eye the owner took.
- **The chance** is the face's own: `FSandboxFaceLife` (arithmetic, a unit test) holds an `FSandboxChance` of its own
  with the purpose `Blink` and the run's seed: a scenario's `"seed"`, a session's seed told to the face as to the body.
  The body's chance draws nothing for it and its list of draws is as before. Seed 0: every pause is the middle, 4 s.
- **Where it shows.** Wherever the face is posed by its rig: every rendered run and session, the headset's too. With
  `face.blink` at 0 (the files' value until decision 324; 1 since) nothing is drawn and no control is touched. A film that needs open eyes at a set
  moment gives `face.blink=0` by `-Tune`; the lids' film, the lids' probe (and the corrective's fit through it) and the
  stand against the photos give it themselves unless the call names `face.blink`. With seed 0, a scenario's without a
  `"seed"`, the face blinks every 4 s from the run's start: at 4.0 and 8.34 s.
- **Measured:** scenario `face_alive` (a standing body, 20 s, seed 11) blinks four times, at 5.96, 10.44, 15.13 and
  18.94 s; its body's hashes are the same with the blinks and without; a run lists its `blinks`, `blink_seed` and
  `blink_starts_s` under `face` of `metrics.json`.
- **On:** the owner's yes on `Saved\Films\f11_blink\pair.mp4` (12 s, today beside the face that blinks), 4 December
  2026: `face.blink` is 1 in the files (decision 324). Not in this step: the gaze on the viewer or a threat, the eyes' small moves, the lids following
  the gaze, a blink at a blow (F12).

**F11, step 2: the eyes look, built on 4 December 2026 (decision 320) and on since the owner's yes that evening (decision 325;
`docs/testing.md`, "The face, F11").**

- **What the eyes look at.** The point the body's attention is on, asked of the body's controller, which is only read
  (`USandboxBodyController::GetLookPoint`): where its neck is turned to a point (a threat, a hold, a thing that moves,
  who struck, the viewer a lying body watches; a body that perceives, a session with `-Perception`), else the viewer
  told whose head is within `face.gaze_viewer_cm` (300 cm) of the body's head: a viewer is told in every session and
  by a scenario's `viewer` event, whether the body perceives or not. With neither the eyes stay where the pose has
  them, the rest's look up. A look asked for by name (the gaze's layer of F6) is the eyes' own while it is asked.
- **The pupils, not the joints (decision 418, 6 December 2026).** A MetaHuman's eyeball sits on its joint with the pupil
  under the way the joint looks and turned away from the nose: on this face 3.0 degrees under and 2.6 out (left), 4.1
  under and 3.6 to 4.1 out (right), the same on the MetaHuman before the head was replaced. The look above aims the
  joints, so the pupils passed 5 to 7 cm under a viewer's eyes at 90 cm. With `face.pupil_aim` the component measures
  each pupil on the face mesh (`FSandboxFaceLife::PupilDownDeg`: the eyeball's points round the middle of its texture
  against the sphere through all of them, in the joint's frame) and turns each eye up by its own measure after
  everything else has set the look: the rest, a key, a named look, the gaze. To a side the eyes stay as they are.
  A run's `pupil_down_deg` under `face` has the two measures; `eyes.error_mean_deg` is then the pupil's by height.
- **How they turn.** At `face.gaze_speed_dps` (400 deg/s: a jump of two or three frames, as a person's), no further
  from straight ahead than `face.gaze_max_yaw_deg` and `face.gaze_max_pitch_deg` (30 and 20: beyond that it is the
  head's to turn), and each eye toward the nose by what a near thing needs (2.3 degrees at 70 cm). The look goes into
  the rig's eight look controls by the rig's own ranges, measured: 30 degrees up, 40 down, 42.6 away from the nose,
  37.5 toward it, each linear.
- **The small moves** (`face.darts`): every `face.dart_min_s` to `face.dart_max_s` (0.8 to 3 s), drawn by the run's
  seed from the face's own chance (the purpose `Dart`), the eyes shift by up to `face.dart_deg` (2 degrees) to a side
  and half of it up or down, on a thing or on nothing. Seed 0: none.
- **The lids follow the look by the rig itself**, measured: with the eyes 40 degrees down the opening is 4.1 mm
  instead of 7.1 and its middle 5.8 mm lower; 30 degrees up, 7.7 mm and 2.5 mm higher. Nothing of ours was added in this step; since decision 428 (kept by 431)
  `face.lid_follow` adds the rest of the way for an eye turned up over its rest (`FSandboxFaceLife::LidFollow`).
- **Measured** on scenario `face_gaze` (a viewer 70 cm before the face, to a side and past it, up, down, far to the
  left): the posed eyes point 0.07 degrees from the viewer in the mean while it is within the bounds, 0.79 with the
  small moves, eight of those in 17 s; with a neck that follows a hand (the scenario of N5 with the face posed), the
  head is 9.4 degrees off the hand in the mean and the eyes 0.12. The body's hashes are the same with the eyes and
  without, in each.
- **On since the owner's yes of 4 December 2026 (decision 325):** `face.gaze` and `face.darts` are 1 in the files. A
  scenario without a viewer and without a seed has nothing to look at and makes no small move: its eyes are the
  pose's. The lids' film, the lids' probe and the stand against the photos switch both off for their own runs unless
  the call names them. What follows is as it was written before the yes.
- **Open then:** the owner's yes on `Saved\Films\f11_gaze\pair.mp4` (17 s: today beside the eyes that look; the camera is
  where the viewer first stands) sets `face.gaze` and `face.darts` to 1. Not in this step: a look away from the viewer
  now and then, the eyes of a body that lies or is afraid (F12's), the brows' part in a look up.

**F12, the face by the body's state: built on 4 December 2026 (decision 321) and on since the owner's yes that evening (decision 326; `docs/testing.md`,
"The face, F12").**

- **What the face answers.** A hit of `face.pain_from_ns` (10 N*s) or more: the named expression `pain`, by the
  impulse, from the share `face.pain_least` (0.4) to all of it at `face.pain_full_ns` (90), on the face within 0.08 s,
  held `face.pain_hold_s` (1.2 s at all of it, half that at the least) and let go over `face.pain_fade_s` (1 s); the
  eyes shut for `face.blow_shut_s` (0.25 s). A blow seen coming (the body's anticipation, a body that perceives): half
  of pain with shut eyes, for `face.wince_s` (1 s) or until the blow lands: pain takes its place, or calm after a light one. Falling with no
  pain on the face: `fright`. Getting up: `effort` by the share `face.effort` (0.7). Else nothing: calm.
- **How.** `FSandboxFaceReact` (arithmetic, a unit test) is told of hits, changes of state and blows seen and says what
  the emotion's layer and the blink's layer are to show; the component hears the body's events (`OnBodyEvent`, which
  the body tells whoever listens), reads its perception's count of anticipations, and asks its own layers, each ask
  with a share (`FSandboxFaceLayers::Ask`). The answers are layers of their own over the asked ones: pain over an
  expression `Sandbox.Face` asked for leaves it where it was. The body knows nothing of its face; no hash moves.
- **Two new named expressions**, first versions of mine, not after a photo: `fright` (the brows up and together, the
  eyes wide, the mouth a little open) and `effort` (the brows down, the eyes narrowed, the lips pressed, the jaw
  clenched), in `Specs/face/expressions.json`; `pain` is F6's.
- **Measured** on scenario `face_reacts` (a hit of 30 N*s on the head, then one of 200 into the chest, a fall, a
  get-up): pain 0.55 at the first hit with the eyes shut 0.24 s, calm 0.74 s after it; pain 1.0 at the second through
  the fall, calm 1.2 s after; effort from the get-up's start to standing, 6.4 s. A guarded blow of a body that sees:
  the wince from the sign to the landing, 0.82 s, the eyes open a quarter of a second later. The body's hashes are the same with the face answering and without, in each.
- **On since the owner's yes of 4 December 2026 (decision 326)** on `Saved\Films\f12_hit\pair.mp4` (the hit on the
  head) and the sheet of the faces (`Saved\Films\f12_show\faces.png`): `face.react` is 1 in the files, with `fright`
  and `effort` as they are on that sheet. Still open: the film of the fall and the get-up has the face too small to
  judge, and a camera that keeps the head is not made yet. Not in this part: pain at the landing of a fall (the floor's blow is not told as a hit), fright shown in a
  fall from a hard hit (pain has the face then), the lying body's face, a sound.

**F6, built on 4 December 2026 (decision 312; `docs/testing.md`, "The face, F6").** `Specs/face/expressions.json`: layers in
order (`emotion`, `blink`, `gaze`, `mouth`) and named expressions, each of one layer, as raw controls of the rig. The first set
is thirteen stock poses of the rig to build the layer by; the expressions after the photos are F9's (the first, `stern`, since decision 317). `FSandboxFaceLayers`,
arithmetic alone: a layer shows one expression at a time, goes to the next from what it shows at that moment, slow, fast,
slow, over `face.blend_s` (0.3 s) or the ask's own seconds, and the layers add over the rest and a scenario's
`body.face_controls`, each control kept within 0 to 1. Asked through the console, `Sandbox.Face <name> [seconds]`,
`Sandbox.Face none [layer] [seconds]`: in a session, in the headset's window, and in a scenario as a `console` event
(`face_named`: nine asks, one of them a word the spec does not have, refused). A run writes the asks, each layer at the end
and the controls then, under `face` of its metrics; the expectations `face_asks_taken` and `face_asks_refused`. Not built:
a session's recording does not keep an ask (F11 and F12 drive the face from the body, which a replay has), and the headset
has no key for it.

**F7, built on 4 December 2026 with the regions' shares at 0 (decision 314; `docs/testing.md`, "The face, F7"), and
switched on that evening by the owner's yes (decision 319).**

- **What stood in the way.** Since F3 the skin's material reads whole maps of ours, so the build's difference textures of
  the wrinkle maps are not read at all, and a share put to 1 laid only the fold's opposite on again. And the material
  gives a set one difference for all its masks: the brows' raise is of the first set like the blink, and its two masks lie
  over the drawn fold at up to three times the blink's (on the left eye 0.29 of the blink against 0.88 of the brows'
  two), so a raised brow would have taken the fold out up to four times over.
- **The maps.** `Tools\face-fold.ps1` with the spec's `wrinkles` (`Specs/face/fold_follow.json`). Each set's whole map is
  the original plus what the build's difference texture of that set adds at a full mask, the fold's opposite on top in
  the first set: the relief as the difference way adds it (4 times the texture less a half, red and green), the colour
  as that way adds it in sRGB, of which only the lighter and darker is kept (`colour_hue` 0). Eight textures at 4096 px
  under `/Game/Face/SandboxNPC70W/Fold` in place of four.
- **The tint left out.** The difference's own colour is the MetaHuman's skin's: on this skin it put a green cast on the
  lower lids in a smile and a squint (F1's "yellowish crease"). With the brightness alone the creases stay and the cast
  is gone.
- **The masks.** The four channels of the brows' raise (inner and outer, left and right: two slices of the first set)
  are written again with nothing where the fold's opposite is anything and Epic's own values 6 texels away, and put into
  Epic's array of the masks, `T_head_wm_msk_Array`, in those slices' places. This is the one thing of Epic's the face's
  track writes: every MetaHuman of the project reads that array, and the other heads lose the brows' raise in two bands
  where this face's folds are. `Tools\face-fold.ps1 -Steps restore` makes the array of Epic's slices again.
- **The pictures** (scenario `face_wrinkles`: the brows up, a smile, the frown, pain, each held a second; front and
  quarter). With the four shares at 0 the new materials give the pictures of before (0.00 to 0.05% of the pixels over 8
  of 255). At 1: the brows up fill the forehead with fine lines between the face's own; the smile draws the crow's feet
  and the creases under the eyes; the frown deepens the lines between the brows; pain has both. With the brows up
  nothing changes from the brows down (the picture's rows 0 to 254 of 620 change, the eyes are at 280 to 330): the fold
  is taken out once, as taken in stage 1. The lids' sheets (`Saved\Films\f7_lids`): open, the blinks and shut are the
  same to the eye; the squint gains a crease under the eye.
- **Not given.** The third part of the difference's normal (its blue): a normal map's third part is worked out from the
  two, so the whole maps cannot hold it. Where the difference way would flatten or steepen the skin's own relief by it,
  the whole maps do not.
- **The cost, measured only:** the GPU's median 2.280 and 2.273 ms with the shares at 0, 2.275 and 2.276 at 1
  (`face_wrinkles`, one process alone); four more textures of 4096 px in memory.
- **After every build of the face:** `Tools\face-fold.ps1 -Force` (the build makes the difference textures and the
  materials again: export, textures, apply).
- **Taken:** the owner's yes on the sheet and `Saved\Films\f7_pair\pair.mp4` (4 December, "Да", after asking what I
  would do and hearing: on, since the rest and the lids stay and the expressions after the photos need the lines; the
  wrinkles are the MetaHuman's stock ones, the squint gains a crease under the eye, Epic's array of masks is changed):
  `face.wrinkle_brows`, `face.wrinkle_cheeks`, `face.wrinkle_mouth` and `face.wrinkle_neck` are 1 in the files.

**F14, this face's own mimic: built at 0 on 4 December 2026 (decision 337; `docs/testing.md`, "The face, F14"); the
lines on by the owner's yes that evening (decision 339), the flush on by the owner's yes after it (decision 340).**

- **What was looked for.** The six taken expressions beside their photos, each seen as its photo's camera saw it
  (`Tools\face-match.ps1` with all six as trials). Where the expressions are short of the photos: the lines. The photo's
  raised brows cut the forehead with the face's own deep lines, the laugh and the smile have deep folds from the nose
  to the mouth's corners and at the eyes' outer corners; ours drew the MetaHuman's fine stock lines between the face's
  own (F7) and left the face's own as shallow as at rest. And the colour: the photo of the sharp speech is of a flushed
  face, ours has the skin of the rest in every expression. No expression lacked a shape the rig's controls could not
  give, so no corrective shape is made.
- **The face's own lines, deepened by the expression.** In the same whole maps as F7 (`Tools\face-fold.ps1`, the
  spec's `wrinkles.own_lines`): the band of the skin's own normal map between 4 and 20 texels (finer than the face's
  forms, coarser than the pores) is added to each set's map times the set's gain, so a full mask shows the line that
  much steeper, and the same band of the skin's brightness, its darker side only, makes the crease darker; both only
  where the band is a line (its size over 0.07, all of it from 0.18), so the pores' grain and a spot of the skin stay
  as they are (the first trial, without that, made the cheeks blotchy: every spot went darker); in the first set
  nothing where the blink's masks are, so the lids shut as they did. The maps deepen a line wherever one of Epic's
  masks is driven by the rig, which is where that expression creases the skin. The trial's gains: the relief 2.0, 1.25
  and 1.75 for the three sets (the brows' raise, the jaw and the lips; the frown, the stretch, the neck and the nose;
  the cheeks and the smile), the colour 1.5, 1.0 and 1.5. Built with the gains at 0 and the
  repository's textures unchanged, then shown.
  **On since the owner's yes, 4 December 2026 (decision 339), with the second set's gains at 0**: asked what I
  recommend, I held the trial against the photos on this disk; the raised brows and the smile came nearer their
  photos, and the scowl went away from its own, whose forehead is nearly smooth. Without the second set (relief 2.0, 0
  and 1.75, colour 1.5, 0 and 1.5) the scowl's forehead is nearly today's (its outer brows are raised, so the first set
  still darkens its lines a little) and the frown of the lids' film is the same to the eye. The owner's yes was on
  the sheet of `brows_high`, `scowl`, `soft_smile` and `smile`: `Saved\Films\f14_show\own_lines4.png`. The gains are in
  `Specs/face/fold_follow.json` and the maps in the repository are made from them; after a build of the face
  `Tools\face-fold.ps1 -Force` makes them again.
  Seen: `brows_high` and `scowl` have the forehead's own three lines deep and dark, the laugh (an expression then, taken out since: decision 338) and `soft_smile` the folds
  by the nose and the mouth and the creases at the eyes. From fixed cameras (`Tools\face-film.ps1 -Before`): open, the
  blinks and shut are the same to the eye; the squint's crease under the eye is darker; the frown's lines deeper.
  The rest does not change (the rig drives no mask there). The sheet: `Saved\Films\f14_show\own_lines.png`.
- **The flush.** A named expression may ask for a flush of the skin (`"flush"`, 0 to 1, in
  `Specs/face/expressions.json`: `sharp_speech` 1, `effort` 0.9, `pain` 0.6, `scowl` 0.5; the laugh had 0.35 until it was taken out, decision 338). It goes
  through the layers as a control does (asked by `Sandbox.Face` or by the face's answers to the body, by the share of
  the ask), and the component follows it with a lag: toward more over `face.flush_rise_s` (1.5 s to 63%), back over
  `face.flush_fall_s` (8 s), so a face struck several times stays red for a while. With `face.flush` over 0 the skin's
  materials are told it as their colour's multiply (`Basecolor Global Multiply Post-Bake`: at a full flush red 1.0,
  green 0.86, blue 0.86, `face.flush_red`, `_green`, `_blue`). Built with `face.flush` at 0, no material touched, and shown;
  **`face.flush` is 1 in the files since the owner's yes, 4 December 2026 (decision 340: "Включай", on the sheet of
  the rest, `sharp_speech`, `scowl` and `soft_smile` five seconds after the scowl, `Saved\Films\f14_show\flush2.png`)**. The flush is of the face's mesh alone, to the base of the neck, which the undershirt's neck covers; the
  hands and a bare chest stay as they are. The sheet: `Saved\Films\f14_show\flush.png`; the film:
  `Saved\Films\f14_flush_pair\pair.mp4` (scenario `face_skin`).
- **The mouth's inside, tried and left.** The teeth's material has `Mouth Occlusion Amount` and `Tongue Basecolor
  Value`; given 0.05 to 20 and 0.2 to 0.6 at run time, the open mouth of `sharp_speech` and of `laugh` hardly changed
  (the material is baked: its colours are in the baked textures). In the room's light the mouth's inside is a dark red
  already; in the stand's pictures, seen from above, the tongue is lit. A darker inside is the baked texture's work
  (`T_Teeth_BC`), with the teeth the owner took as they are (decision 333): not done.
- **Bounds held:** the suite 337 of 338 (the one failure on purpose), 331 hashes the same as `f1_before`, none
  changed, 7 new (`face_skin` the seventh); 73 unit tests; the session's self-test 15 of 15; `face_skin` gives the same
  hashes with the flush and without.
- **Not measured:** the headset's frame cost of the flush (one colour given to three materials when it changes).

## 8. Risks and what is not known

- **The lids' cause** (F4): named by the trial, and the corrective built. Left: the band under the upper lid's edge on the
  shut eye, which the MetaHuman's own head has as well and the lashes cover (F5).
- **The fold by the rig's map** (F3): the material adds a difference (F1), so the way is open. The blink's mask is uneven along
  the line and the stock difference textures are too coarse for it.
- **The MetaHuman's wrinkle maps on a skin that is not its own** (F7): they add to this face's lines and do not replace them
  (F1). What they add is the MetaHuman's own: in F1's film the squint's map put a yellowish crease under the left eye;
  since F7 the difference's tint is left out and its light and dark kept (decision 314).
- **The rig's expressions are a stock set** fitted to this head by the cloud. A trait of a photo may be out of the controls'
  reach; it goes to F14.
- **The teeth** (F10): measured on 4 December 2026, their places are the rig's controls and their colour a baked texture of
  the character; taken by the owner as they are (decision 333).
- **Lashes** (F5): the build left them out because the character's lash type was `NONE`; built. The cards are the
  MetaHuman's, laid on its own lid: where this face's fold hangs lower, a few come through it.
- **The headset.** The scene was over its frame on 4 December 2026 (decision 302). Since decision 390 the headset's runs start
  with the values of `Config\HeadsetCVars.txt`, and on the stand the frame at the face is under its budget (7.85 ms); it is not
  yet measured in the headset (`docs/headset-performance.md`). Each part's cost is measured.
- **A corrective on joints is not a shape.** The lids' edge has edges of about 2.7 mm (decision 295); a wave finer than the
  mesh cannot be taken out by joints.

## 9. The pictures kept, and how to make them again

Kept on the disk, outside git, where `Tools\clean-saved.ps1` never clears: `Saved\Reference\face\baseline_2026-12-04` (131 MB).

- `films`: the pictures and sheets of `face_expressions` and of the fourteen close films of the lids (today's head, the gaze at
  0, `SandboxNPC70`).
- `sheets`: the lids shut, large; today's head over `SandboxNPC70` for each eye and the profile, four stages of the blink; the
  gaze raised and not; the lids' place in the base bake and in today's skin; the drawn fold through the seven expressions.
- `study`: the scenario files, the list of films and the script that wrote them.

The body stands at the origin and faces +y; its left eye is at +x. The eyes are at about 157.7 cm, 3.2 cm to either side, the
lids' surface about 8 cm in front. The cameras, as `Tools\film.ps1 -Camera` takes them (place; aim; field of view):

| View | Camera |
| --- | --- |
| Both eyes | `0,45,159.3;0,8,159.3;18` |
| The left eye | `3.2,38,157.7;3.2,8,157.7;10` |
| The right eye | `-3.2,38,157.7;-3.2,8,157.7;10` |
| The quarter | `24,34,158.5;3.2,8,157.7;10` |
| The profile | `40,10,158;3.2,8.5,157.7;10` |
| From above | `0,36,174;0,8,157.7;14` |
| The whole face (`face_expressions`) | `0,50,156;0,0,154;30` |

The states: `CTRL_expressions_eyeBlinkL` and `R` at 0, 0.5, 0.75 and 1, each held; pictures at 1.2, 2.2, 3.4 and 4.8 s.

**To make them again** (F1): `Tools\face-film.ps1 -Tag <name>` films these views and states of scenario `face_lids`, a sheet a
view under `Saved\Films\<name>`; `-States all` adds the brows up at 6.4 s, the squint at 7.6 and the frown at 8.8. A change that
takes a build of the face is filmed before the build, and after it with `-Before <the first film's tag>`: the first row is
then the earlier film's. A change behind a tuning value needs no `-Before`: `-TuneB` films both rows in one call.

**Two rendered runs of one build do not give the same picture.** Measured on 4 December with `-Diff`, the same values in both
rows: in the right eye's view, the quarter and from above about 80% of the pixels differ, by 1.1 of 255 in the mean and by 25 to
42 at most; in the left eye's view and the profile fewer, down to 0.2% on the shut eye. It is fine noise with no shape in it. A
change is read against that, and by the eye. Part of the noise is one shift of the whole picture, up to 1.5 of 255 in the
right eye's view: a local change is looked for after the median difference is taken out.

## 10. Decisions

The owner's, in `docs/decisions.md`: 304 (this work, and its order: the defects first). Mine within it: 305 (F1's choices), 306 (F2's zone and fill), 308 (F3's way through the material's whole maps), 309 (F4's corrective and what it aims at), 310 (F5's lashes: the type, the cards, the colour and the opacity), 312 (F6's layers, the console command and the first set), 314 (F7's whole maps of three sets, the tint left out, the brows' masks taken off the fold in Epic's array), 316 (F8's stand: the camera from the finder's reading of the photo, the pictures laid by the eyes, the first guess as a difference from the neutral photo), 317 (F9's first expression, `stern` after e3, and the gaze kept out of an expression), 318 (F11's blink: its times, the face's own chance, where it shows), 320 (F11's gaze: what the eyes look at, their speed and bounds, the small moves), 321 (F12: what the face answers the body with, and how it hears it), 323 (F9's `scowl` after e4), 328 (F9's `soft_smile` after e6), 330 (F9's `brows_high` after e2, e5 after F10), 332 (F10's `laugh` after e1), 334 (F9's `sharp_speech` after e5), 337 (F14: the face's own lines, the flush, the mouth's inside left). The owner's: 322 (`stern` taken), 324 to 326 (the blink, the eyes and the answers on), 327 (`scowl` taken), 329 (`soft_smile` taken), 331 (`brows_high` taken), 333 (`laugh` taken, the teeth as they are), 335 (`sharp_speech` taken), 336 (F13 put off, F14 now), 338 (the laugh taken out; `soft_smile` and `smile` stay), 339 (F14's lines on, without the second set), 340 (F14's flush on). The owner's: 319 (F7's wrinkle maps on). Taken before it and binding here: 292
and 295 (the lids' edges and the fold), 276 to 301 (the look at rest), 302 (the headset's frame), 303 (the import), and the
owner's rules for the head of 3 December. Since then, binding here: 415 to 417, 422 to 424 and 426 (the lids' shape and the
fold), 418 and 419 (the pupils' aim), 420 and 421 (the corrective fitted again and kept), 428 and 431 (the lids follow the
look), 390 (the headset's values), 451 (its answer 8: the corrective put back from git after a build), 452 (the left fold's
roll on its line) and 454 (the lids' clean zone read again).

Open: where F13, put off by the owner (decision 336), stands beside R4. F3's first way held (decision 308) and F4's corrective
was taken (decision 309), so neither's other way is open.

<!-- AQ-32 (10 December 2026): the scripts that needed the deleted delivery went; git keeps them. -->
<!-- removed: Tools/python/head_wrap.py Tools/python/head_lids.py Tools/python/head_bake.py Tools/python/head_likeness.py Tools/python/head_prepare.py Tools/python/head_track_render.py -->
