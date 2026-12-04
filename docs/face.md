# The face: the lids put right, then expressions (parts F1 to F14)

<!-- planned: Tools\face-film.ps1 Tools\face-probe.ps1 Tools\face-match.ps1 Specs/face/expressions.json Specs/face/lid_close.json face_lids face_named face.wrinkle_maps face.blend_s face.lid_close Sandbox.Face -->

Written on 4 December 2026 on the owner's request (decision 304). The owner asked for the body's face to make expressions like
those of six photos, saw two defects on today's face on the way, and set the order: the defects first, the expressions after.
This document is the analysis of that day, the requirements and the plan of parts. Nothing of it is built: the head, the code and
the tuning files are as they were. Where this work stands among the project's other work is
[`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts); the project's status is
[`docs/PRD.md`, Status](PRD.md#status); the head's history is `docs/testing.md`, "Head replacement".

**State of this work (4 December 2026):** analysed and planned. Next: F1.

## 1. The owner's words

- "Теперь давай займемся мимикой нашего ragdoll. Сделай так, чтобы он мог делать лицом похожие эмоции как на фото."
- "Еще я обратил внимание, что мы нарисовали складки над веками и при некоторых эмоциях эти складки уезжают наверх и меняют
  форму! Это очевидно недочет."
- "Также в мимике нашего ragdoll есть дефект с закрытыми глазами, они выглядят неестественно и криво."
- "Запланируй работу над мимикой. Сначала исправляем текущие недочеты (складки над веками и закрытые/сомкнутые веки), затем
  работаем над мимикой."

## 2. What the face can do today

Held against the code and the assets on 4 December.

- **The rig poses the face.** `USandboxFaceRigComponent` (`Source/SandboxScenario/Private/SandboxFaceRigComponent.cpp`) runs the
  MetaHuman's rig (RigLogic, from the face mesh's DNA) for raw controls by name and gives the bones to a native animation
  instance. It touches no body and nothing a run measures; a headless run makes no face rig.
- **Only the bones move.** The component calls the rig's joints and nothing else: the rig's 41 wrinkle maps (its "animated maps")
  are never worked out and never reach the skin's material. The textures (`T_Face_Normal_Animated_WM1` to `WM3`, three colour
  maps beside them) and the material's parameters for them are there: the skin's material `M_skin_unified_baked` has a scalar by
  each map's name, the lids' own among them (`head_wm1_normal_head_wm1_blink_L` and `_R`). Seen in the asset files' names; how
  the material mixes them is not read yet.
- **An expression is a scenario's keys only.** `body.face_controls` gives keys from the scenario's start, linear between them. A
  session and the headset show the face at rest. The rest is two tuning values, `face.eye_look_up` and `face.eye_widen`.
- **No blink, no gaze, no link to the body's state.** FR-23 (pain, fright, eyes shut, calm, blinking; M5, "Should") is not begun,
  and N5's view of what the body expresses was never built.
- **No corrective shapes, by the look of it.** The face mesh is 6.5 MB, far too small to carry the rig's blend shapes. Not opened
  in the editor to make sure.
- **No eyelashes are drawn.** The face mesh has its lash cards and a material for them, `MI_Face_Eyelashes`, whose mask is the
  placeholder `T_Flat_Black_M`: fully transparent. No picture of the face, open or shut, shows a lash, on today's head or on
  `SandboxNPC70`.

Scenario `face_expressions` runs seven expressions (neutral, the jaw open, speech, a smile, pain, a shout, the eyes shut). Its
sheet of 4 December is the look before this work (section 9).

## 3. What was found

### The fold over the upper lid

Decision 295 drew the fold the photos have: a line in the colour and the relief of the skin's texture (`folds` of
`Specs/face/skin_detail.json`) and 2 mm of the wrap brought forward (`lid_fold` of `Specs/face/local_edits.json`). The owner took
its look on an open eye at rest. The line is fixed to the skin's texels, not to where the skin tucks under:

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
- **A picture at 0.5 s is soft.** The first half second of a rendered run draws the skin blurred (the textures still loading,
  by the look; not checked). Pictures of the face are taken from 1.2 s on.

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
  to 301): every part of stage 1 shows that picture unchanged, or says what changed and asks.
- Nothing of the face reaches the body: every suite hash stays, with a face and without (`CLAUDE.md`, "Measuring changes
  nothing").
- Text is the source: an expression, a corrective and a cleaned zone are specs and tuning values, the assets are made from them
  by script.
- A new value is built at 0 where it changes a taken look, and switched on by the owner's yes.
- The cost in the frame is measured for each part that adds work every frame. Nothing is optimised for the headset now
  (decision 302).
- A build of the face needs the head import made again (`Content/HeadImport` is absent by decision 303; the chain is about 6
  minutes) and both `Tools\hair-style.ps1` specs and the outfit's colour after it. The import is removed again after the part
  unless the owner says otherwise.
- Read before a part's plan: `docs/pitfalls.md`, "Assets, the MetaHuman, maps and lighting" and "Measuring, runs and tests";
  for F6, F11 and F12 also "The session, recordings and the headset".

## 6. Stage 1: the defects

### F1. The tools to see and to measure the lids

No change of any look.

- **The study as one call** (planned: Tools\face-film.ps1): the views and the states of section 9 through one queue, a sheet a
  view, and the same for a second set of values beside it, before and after.
- **The posed face as numbers** (planned: Tools\face-probe.ps1, a scenario's option): where the drawn face's points are for a set
  of controls. The lids' edges across the eye's width (the gap, the overlap, the wave), the drawn fold's line, the wet rim's
  facing. It reads, and writes nothing to the face.
- **The rig's maps to the material:** the component works out the rig's animated maps and sets the skin's parameters, behind a
  switch at 0 (planned: face.wrinkle_maps), with a share for each region so that F3 can use the lids' alone. First read how
  `M_skin_unified_baked` mixes a map in (the whole texture in place of the skin's, or a difference on top of it) and what the
  blink region covers.
- **Done when:** the suite's hashes are the baseline's; with the switch at 0 the rest picture is today's to the pixel; the probe's
  figures for blink 1 say what section 3 saw (the gap in the middle, the overlap at the corners).

### F2. The lid's skin cleaned where the open eye hides it

- The zone of the upper lid that only a closing eye shows gets clean skin in the colour and a quiet relief in the normal map,
  from the lid's own skin beside it: a new kind of zone in `Specs/face/skin_detail.json`, made by `Tools/python/head_detail.py`.
  The zone's border is found from the probe: the texels no camera of section 9 sees at blink 0.
- **Done when:** with the eyes open the picture differs from before by no more than a rendered run differs from itself; at blink
  0.5 to 1 no comb, no streak, no hard seam; the owner's yes on before and after.

### F3. The fold over the lid follows the expression

- **Measure first:** how far the drawn line goes, by the probe, at blink 0.5 and 1, the brows up, the squint and the frown.
- **The first way:** the fold leaves the skin's base texture for the map the rig already fades by the lid: full on an open eye
  at rest, less as the lid comes down or the brow goes up. It depends on what F1 reads in the material. Not checked: whether
  the blink region covers the whole line, and what a raised brow can drive.
- **If that does not hold:** a weaker drawing and more of the shape. That changes the taken look at rest (decision 295's C) and
  goes to the owner as its own question.
- **Done when:** at rest the fold is decision 295's to the eye; shut, no dark arc over the lid; the brows up, the fold rises
  with the lid's skin by no more than the photos of e2 show and does not darken; the owner's yes.

### F4. The lids meet

- **The trial that names the cause:** the head built from the base wrap without the edits of 292 and 295 (as a copy of the
  character, never the committed one), shut, and measured by the probe beside today's. If it shuts clean, the edits bend the
  edge; if not, the wrap's lids or the rig made for them do.
- **The repair, by what the trial says.** Preferred, because it leaves the open eye alone: a corrective of our own on the lids'
  joints, by the blink's share, fitted from the probe so that the upper edge lands on the lower one along a smooth line, the
  rims turned to each other (a spec, planned: Specs/face/lid_close.json, laid on the rig's joints by the component, behind a
  switch at 0). Otherwise the lid's shape in the wrap, which is the owner's question, since 292 is taken.
- **Proposed bounds at blink 1:** no gap and no crossing over 0.3 mm anywhere across the eye; the edge within 0.3 mm of a
  smooth arc; the wet rim not seen from the front, the quarter and the player's height. The same held at 0.5 and 0.75 for the
  wave.
- **Done when:** the bounds hold and the owner says yes to before and after from the five views, and to a blink in real time.

### F5. Eyelashes

- First find how the build chooses the lashes and why the mask is the black placeholder (the character's own choice of lashes,
  or the build's quality). Then lashes as the photos have them: sparse and light.
- This changes the open eye, so it is shown at rest too: the photo, before and after.

### The gate of stage 1

One film for the owner: a standing body close up, blinking, squinting and shutting its eyes in real time, with the five views'
sheets beside it, before and after.

## 7. Stage 2: expressions

| Part | What is built | What the owner sees |
| --- | --- | --- |
| F6, expressions by name | Named expressions in a spec (planned: Specs/face/expressions.json), eased from one to the next over the rest, in layers (the emotion, the blink, the gaze, the mouth); a scenario's event and a console command (planned: Sandbox.Face), so a session and the headset show them | The face going from one expression to another in a film; the rest unchanged |
| F7, the wrinkle maps on | F1's switch at 1 over the whole face. If the MetaHuman's own maps put its wrinkles in place of this skin's, the maps are made again as this skin plus what the MetaHuman's maps add | A film pair, the maps off and on: the brows up, a smile, the frown, pain |
| F8, the stand against the photos | Planned: Tools\face-match.ps1. For a reference: the photo, today's face and the trial, the camera and the head's tilt set to the photo's. A first guess of the controls from the photo by the face finder already used for the head (`Tools/python/head_photo_landmarks.py`'s environment; whether its model gives expression weights is not checked) | A sheet an expression |
| F9, five expressions | e3, e4, e6, e5, e2, in that order, one at a time | The photo, before and after, each by a yes |
| F10, the teeth, then the laugh | Measured first: where the teeth stand against the lips, and what of them can be changed on a built face (not known). Then e1 | The laugh with its row of upper teeth |
| F11, the eyes alive | A blink at intervals drawn by `FSandboxChance`, the gaze on the viewer or a threat in a session with `-Perception`, small moves of the eyes, the lids following the gaze | A film of a standing body |
| F12, the face by the body's state | FR-23: pain by a hit's impulse, fright and shut eyes before a blow that is seen, effort in the get-up, calm at rest. The face listens to the body's events; the body knows nothing of it | Films of hits, falls and get-ups |
| F13, the hands of e2 and e5 | A palm at the mouth (L3's palm on the face is there) and a raised finger (the finger rig). The body's work, not the face's: placed by the owner when it comes | The expression with its gesture |
| F14, this person's own mimic | Only if the look after F9 and F10 is still a stock one: maps of this face's own lines, corrective shapes, a flush in anger | Decided then |

F6 to F8 are code and tools and change no taken look. F9, F10 and F14 change what is seen and go by the owner's yes.

## 8. Risks and what is not known

- **The lids' cause** (F4): not proven until the trial.
- **The fold by the rig's map** (F3): rests on how the material mixes its maps, not read yet.
- **The MetaHuman's wrinkle maps on a skin that is not its own** (F7): they may replace this face's lines instead of adding to
  them.
- **The rig's expressions are a stock set** fitted to this head by the cloud. A trait of a photo may be out of the controls'
  reach; it goes to F14.
- **The teeth** (F10): nothing is known yet of how to move or recolour them.
- **Lashes** (F5): why the build left them out is not known.
- **The headset.** The scene is already over its frame (decision 302). Each part's cost is measured; none is optimised now.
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

## 10. Decisions

The owner's, in `docs/decisions.md`: 304 (this work, and its order: the defects first). Taken before it and binding here: 292
and 295 (the lids' edges and the fold), 276 to 301 (the look at rest), 302 (the headset's frame), 303 (the import), and the
owner's rules for the head of 3 December.

Open, each put to the owner when its part comes: F3's second way if the first does not hold; F4's repair if it has to change the
lid's shape; lashes (F5); where F13 stands beside R4.
