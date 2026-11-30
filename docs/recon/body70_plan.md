# The new body, FR-66 (decision 154): plan and journal

Begun 30 November 2026, 14:20, with the owner present for films only (decision 151: every choice between options is mine and
written in `docs/decisions.md`). Start: `0d395ab`, the tree clean, the suite 280 of 281, baseline `d152_settle`, 68 unit tests.

Read before this plan: `CLAUDE.md`; `docs/PRD.md`, Status and FR-65, FR-66; `docs/decisions.md`, 115 to 154; `docs/pitfalls.md`,
areas "Assets, the MetaHuman, maps and lighting", "Solver, Chaos and Physics Control", "Muscles, poses and the standing body",
"Falls and the get-up"; `Specs/README.md`; `Tools/metahuman.ps1` and `Tools/python/metahuman_build.py`;
`Specs/physics/npc_body.json`, `docs/recon/living/make_palm_spec.py`, `flat_hands_switch.py`.

## What the engine offers (found before the plan)

- The MetaHuman character's body is a parametric model that takes **measurements in centimetres**, not only sliders:
  `MetaHumanCharacterEditorSubsystem.get_body_constraints` / `set_body_constraints` (each constraint a name, whether it is
  active, a target, its range) and `commit_body_state`, all callable from Python. The face is refitted to the body by the same call
  (`UpdateFaceFromBodyInternal`).
- The engine's optional content has 29 preset characters (`/MetaHumanCharacter/Optional/Presets/<name>`), each a whole
  `MetaHumanCharacter` with its face, skin and textures. Their embedded face textures show who is old: Walter's has age spots,
  wrinkled neck and lids; Lorenzo's is aged too; the rest of the men are younger. The age of the face comes from a preset, the
  build from the constraints.
- `MetaHumanCharacterEditorSubsystem.get_mesh_data_for_conforming(mesh)` gives a mesh's vertices and triangles to Python: what the
  table of figures is measured on, independently of the model's own measurements.

## Steps

1. **The table "before".** An editor script (commandlet `pythonscript`) reads the body and face meshes and the reference pose of
   today's MetaHuman: height to the crown, the segments' lengths (thigh, shank, foot, trunk, upper arm, forearm, hand), the
   shoulders (between the shoulder joints and over the deltoids), the chest, waist and hip girths as the perimeter of the convex
   hull of the trunk's slice (arm vertices left out by the nearest bone), the knee's height, the hip joints' spacing; and the
   model's own measurements (`get_body_constraints`). The physics asset's bodies and masses from a run's `metrics.json`.
2. **The new MetaHuman** as `SandboxNPC70`, beside `SandboxNPC` (both stay until the part ends): a step `preset` in
   `metahuman_build.py` copies a preset (Walter, chosen on renders of the candidates' faces), a step `body` sets the constraints
   (height 168, chest 100, waist 90, hips 100, shoulders 44 where the model has them) and commits them, then `rig`, `textures`,
   `build` as today. **The `rig` and `textures` steps call Epic's cloud: if the sign-in has expired a browser opens and the owner
   signs in (said to the owner before it runs).** Measured by step 1's script: each figure within 2 units, or the constraint moved
   and the body made again.
3. **The physics body**, `Specs/physics/npc_body70.json` (`PA_SandboxNPC70`) for the new mesh, from today's spec: the shapes from the
   new build's own physics asset (`shapes_from`), the shapes written out (the head, the flat hands, the feet) worked out again from
   the new reference pose by a script (as `make_palm_spec.py` did), the masses on 80 kg by today's fractions, checked against de
   Leva's for a man of that build; the same joints by anatomy (the generator places them on the new bones). The generator's checks:
   no overlap in the reference pose, the joint tests. A tool-wide switch for trials, `SANDBOX_NPC=SandboxNPC70` (the meshes and the
   asset swapped in each queued copy, as `SANDBOX_PHYSICS_ASSET` does), so that nothing is committed as the default until it holds.
4. **What depends on the body's size**, found by search and worked out from the new measurements, not fitted: tuning in
   centimetres that stands for a length of the body (`balance.step_reach_cm`, `step_width_min_cm`, `cross_offset_cm`,
   `reactions.knee_give_reach_cm`, `thresholds.fall_pelvis_drop_cm`, `fall.*` heights and the like, each scaled by the length it
   stands for, or left with a reason); scenarios with world points (fists and feet that come at a height, a viewer, furniture
   places); the poses (joint angles: kept, looked at on the new body); the get-up's clips (`FSandboxClipPose` carries rotations;
   the carry's heights and the matcher's floor fit read again); the pose database rebuilt (`Tools\pose-prior.ps1 -Build`).
5. **The switch**: one script (`docs/recon/body70/switch.py`) makes the new body the default (the mesh paths in scenarios, tools
   and specs, `npc_body.json` becomes the new body's spec, today's kept as `npc_body_old.json` for one edit back), then the suite
   against `d152_settle`, every table (`checks.ps1 -What suite,matrix,knockdowns,seeds,grabs,natural_quick,compliance`; the push
   matrix with `-PushSeconds 0.1` and `0.05`), the largest command jump under decision 15's 439, a new baseline; every changed
   figure explained in `docs/testing.md`.
6. **Films for the owner**: L1 and L2's key scenes (the breath, the step from 30 and 80 N·s, the push into the back caught, two
   blows, the thigh, a knockdown, a get-up) as pairs NOW (today's body) and TRIAL (the new one), one question each, on a page.

## Risks, and the areas of `docs/pitfalls.md` each comes from

- (Assets) The preset may be a fixed body type that the constraints do not reach, or its face rig may need the cloud again after
  the body changes; `can_build_meta_human` says so. A preset may bring clothes or hair (grooms); the actor takes the body and
  face meshes only (`attached_meshes`), so they are not shown, and hair is not part of this part.
- (Assets) The new build's own physics asset is the template: its joints are placed for its body, its motors and feet are wrong as
  ever ("The stock MetaHuman physics asset cannot be simulated as it is"); the generator puts them right, the written shapes must be
  made again for the new bones, and **bodies that collide must not overlap in the reference pose**: a wider waist and hips can make
  pairs overlap that did not (`penetration.spawn_self_cm`, `spawn_pose_clear_of_itself`).
- (Assets) The MetaHuman's post-process blueprint runs on the body; a new build brings its own: the same, read from the bones.
- (Falls and the get-up) "A clip made for another skeleton cannot be copied bone by bone", "A recording's limbs on its floor lie
  under this body's floor", "A reference made for another skeleton lies lower than the floor lets this body lie": the clips were
  fitted to today's proportions; a shorter body changes where the clip's pelvis and hands are. The stand on three seeds is the test.
- (Muscles, poses and the standing body) A shorter body of the same mass with the same muscles is relatively stiffer and its
  gravity torques smaller; the balance's thresholds in centimetres (support, capture point) stand for its feet and legs. "A push
  matrix of 160 of 160 can stand on a threshold", "A threshold that equals the test blow stands on its edge": the step from 30 N·s
  may change by the body's inertia alone.
- (Solver) Shorter, thicker segments change inertia; the hands' `inertia_scale` 3 was set against a forearm's spin; the solver's
  iterations were set for today's body. Measured, not assumed (the forearm strike at heights).
- (Measuring) "A gate's figure is measured at the gate": every written figure the docs rest on is measured again on the new body.
- (CLAUDE.md) "A figure from one seed is luck": the stand on three seeds; "Two runs that differ in two things say nothing of
  either": the body is changed first with every tuning value as it is, and only then the values that stand for lengths, each
  alone.

## Journal

(below, by time; `Get-Date` for every entry)
**14:20 to 15:35, steps 1 and 2.** The table "before" and the new MetaHuman, measured on its mesh:

| Figure (cm) | `SandboxNPC` | `SandboxNPC70` | The owner's |
| --- | --- | --- | --- |
| Height to the crown | 172.0 | 168.1 | 168 |
| Shoulders over the deltoids, arms down | 46.3 | 43.8 | 44 |
| Chest, hull of a level cut (the model's tape) | 106.5 (104.8) | 101.6 (100.0) | 100 |
| Waist, narrowest (the model's) | 90.4 (87.5) | 94.0 (90.0) | 90 |
| Hips round the buttocks (the model's) | 104.5 (103.1) | 101.0 (96.5) | 100 |
| Pelvis (root bone) height | 90.1 | 87.7 | |
| Knee joint height | 47.2 | 47.4 | |
| Hip joints apart | 19.0 | 19.4 | |
| Thigh, shank, foot to ball | 41.8, 39.2, 15.4 | 39.5, 39.1, 15.2 | |
| Foot length | 26.2 | 28.2 | |
| Pelvis to neck | 54.3 | 53.8 | |
| Shoulder joints apart, their height | 35.1, 136.1 | 31.5, 133.9 | |
| Clavicle, upper arm, forearm, hand to the middle knuckle | 16.6, 27.2, 25.9, 8.4 | 14.9, 26.6, 24.2, 8.7 | |
| The head (face mesh above the head bone less 12 cm), x y z | 30.5, 23.0, 29.2 | 32.0, 22.6, 28.1 | |

What was found on the way (decision 155): the parametric body takes measurements in cm from Python
(`get_body_constraints`, `set_body_constraints`, `commit_body_state`), but an element of the returned array is a copy and has
to be put back, or nothing changes (the first run set nothing and said so only by its figures); a body changed after its rig is
not what the build assembles until it is rigged again (`-Steps unrig,rig,build`: the build after "already rigged" was
yesterday's body to the millimetre); the preset came dressed, and the outfit cuts the body mesh away under it (no vertex between
70 and 80 cm nor over 126): `-Steps bare` takes the wardrobe off. The model's own figures and the mesh's differ by 1 to 4 cm and
not by a constant (its height 1.2 cm the other way): the targets were set so that the mesh meets the owner's figures (height
169.2, hip 96.5, the shoulder joints 34.1 in the model). The sign-in to Epic's cloud was still valid: no browser.
On the new body the physics asset generated with no overlap of colliding bodies in the reference pose (`spine_02` and the upper
arms' bounds 0.3 cm, capsules clear: `spawn_pose_clear_of_itself` 0), and `stand_npc` passes on it (hashes 049ce3f7/80a0cefe).

**15:35 to 16:20, steps 3 and 4: the new body under every scenario and table.** The suite on the new body with every tuning value
as it is (`SANDBOX_NPC=SandboxNPC70`, label `body70_raw`): 263 of 281 (17 fail besides `grab_pull_along_wrist`); the stand on three
seeds 149 of 150, the grab's 93 pulls, the scorecard and the compliance table hold; the push matrix fails two cells (200 N·s into the
chest at 45 and 135 degrees: six and seven steps, the table's "fell"; their mirror images fall) and the knockdowns two of eight
(the same two directions). The cause looked for by switching one thing at a time:
- the feet: the mesh's foot is 28.2 cm long (heel 1.3 cm further back, toes 1 cm longer than today's), +2.4 SD for a man of
  168 cm, and it is the preset's (`ProbeMean`, the model's mean body made with the same measurements, has 26.3; `ProbeLorenzo`, the
  other old preset, 28.0). With today's 26 cm boxes on the new body the knockdowns fall 8 of 8, but the push matrix still steps at
  45 and 135 degrees: the feet are not the cause there. The boxes stay as the mesh's feet (the physics follows what is seen).
  The conforming calls that would take another foot onto the mesh (`get_mesh_for_body_conforming_from_template`) refuse a built
  mesh (`INVALID_INPUT_DATA`, by index and by UVs alike).
- the values that stand for a length of the body (16, each scaled by the length it stands for: legs x0.970, the pelvis's height
  x0.973, the hip joints' spacing x1.021, the foot x1.076, the arm x0.957, the knee's height x1.004, the head x1.015, the chest's
  girth x0.954; `Saved\Recon\body70\tune_lengths.txt`): the knockdowns 8 of 8; the matrix still two cells (45 degrees at 200, and
  80 N·s from the side, which fell where its mirror image stepped: the body on a threshold both ways).
- the strength for the size: a body of the same mass whose lengths are s times as long needs s times the torque to do the same
  (gravity's moment is m g L); the muscles are N·m. With every joint's stiffness and cap scaled (`muscles.joints.<kind>.*_scale`:
  the trunk, the collarbones and the legs x0.973, the pelvis's height; the arms x0.957; the neck and head x1, their length the
  same), the matrix 160 of 160 with no mirror pair ending differently. The world's springs (assist, carry) are not the body's
  strength and are left.
- the hands' and feet's paths of 66 scenarios carried from today's body to the new one by the nearest bone line
  (`docs/recon/body70/remap_paths.py`, at most 9.4 cm): put no failure right and made two (the first key of the drags is where a
  hand waits while the body still falls, not a place on it). Taken back; the scenarios keep their paths.
- the breath of a body on its back (C51; three scenarios, `breath_lying`, `breath_lying_flat`, `breath_phase_hold`, still 1.1 to 1.9 s
  for the 1.0 allowed): the breath shows only by the shoulders (`poses.breath`, the collarbones 8 degrees by swing2); today's body
  passed by its right hand, which rode the breath 1.2 to 1.6 cm a second, and the new one's arms lie otherwise. Measured with
  checkpoints every 0.05 s (`Saved\Recon\body70\breath_lying_dense.json`): the upper arm's rise 0.57 cm for today's 0.77; with the
  angle scaled by the collarbones' lengths (8.9 degrees) and further (10.8, 12, 13.5), forward as well (swing1 3 and 6), and with the
  lying trunk stiffer (50, 60) the longest stillness stays 1.0 to 1.9 s, scenario by scenario at random: the shoulder is held by the
  arm's weight and the floor, and the measure sits on its edge either way. Kept: 8.9 degrees (the collarbones' lengths), and the
  breath on the back is a film for the owner.

**16:20 to 17:30, the trial set, the films, the commit.** Four sets were run whole (`body70_size`, `_v2`, `_v3`, `_final`); each tipped a
different dozen of edge scenarios, and two independent readings found every failure on an edge today's body passes by a hair
(`docs/testing.md`, "FR-66, the new body"). Chosen by principle (decision 156): the lengths, the muscles by size, the breath's
collarbones by length. Repaired: `getup_held` (the hands leave by the way they came), `measure_push_neck` (a symmetric window). Not
switched: the films go to the owner first, and eleven scenarios and C25 are the switch's own step.
