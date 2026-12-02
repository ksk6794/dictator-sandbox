# Audit 9, area E: the documents against the code (CLAUDE.md, the three READMEs, the Status of docs/PRD.md)

Written by the area's agent (reading only; saved here by the lead). 48 findings, each confirmed against the code or the tuning
files: 20 doc-code mismatches, 15 stale, 12 missing, 1 duplication. `Tools\check-links.ps1` gives `LINKS OK`; every finding is about
meaning, values, staleness or what is missing, which that check cannot see. Every fix is to a document: no risk to the hashes.

| id | doc file:line (code it contradicts) | kind | what is wrong, with evidence | proposed fix |
| --- | --- | --- | --- | --- |
| E1 | docs/PRD.md:25, R3 (body.json `fall.arm_curve`, `catch`, `head`, `palms`, `turn` all 1) | doc-code mismatch | "R3, the fall: built behind switches at 0 (`fall.arm_curve`, `fall.catch`, `fall.head`, `fall.palms`; ... `fall.turn` built and not proposed)" and "R3's catch is not to be switched on": all five are 1 since L5 (decision 174). | Say they are on since L5; `fall.curl`, `sit`, `blend`, `aim` at 0. |
| E2 | Config/Tuning/README.md:174, 516 (SandboxBodyController.cpp:6362-6366) | doc-code mismatch | "a hit of `carry_yield_ns` or more lets the body go at once (0: never)": the code takes `impulse / carry_yield_ns` of the carry's share and gives no attempt up; 0 is refused. | Reword; remove the hit from :516's endings. |
| E3 | Config/Tuning/README.md:65-67, 71 (`behaviour.palm_hold`, `cover_palms`, `fall_hurt`, `fall_hurt_side`, `knockdown_face` = 1) | doc-code mismatch | "kept at 0 until the owner's yes": all 1 since decisions 170 and 172. | Say on since. |
| E4 | Config/Tuning/README.md:178 (`getup.start_order` = 1) | doc-code mismatch | "0 in the files": 1 since decision 175. | Correct. |
| E5 | Config/Tuning/README.md:184 (`getup.roll_side_deg` 60, `roll_s` 4.5, `roll_way` 2) | doc-code mismatch | Gives 50, 45, 1.5, 0. | The files' values. |
| E6 | Scenarios/README.md:37 | doc-code mismatch | `known_failure`: "none has it now"; `grab_pull_along_wrist` has it. | Name it. |
| E7 | Scenarios/README.md:136-138 | doc-code mismatch | `behaviour.struggle` "0 in the files": 1 since decision 72. | Correct. |
| E8 | CLAUDE.md, rule "Authority is a rule with budgets" (decision 245; `SetClipPose(..., LeadShare)`) | stale | "The budget is 0 for a body that stands": decision 245 gives a standing body led by a clip the lead's share, a hit taking it at once. | Add the exception. |
| E9 | docs/PRD.md:63, "The body and the runs" | stale | `SandboxNPC70`, "280 of 281", baseline `d160_switch`, 68 tests: now `SandboxNPC70W`, 310 of 311, `head_switch`, 69. | Update the four facts. |
| E10 | docs/PRD.md:15 and :60; CLAUDE.md "In short" | missing | Decisions 241 to 248 (R4 by recorded motion) and the head switch are in neither. | A Status paragraph each; a line in CLAUDE.md. |
| E11 | docs/PRD.md:26, 35, 48 | stale | "Next: L8" (done); L7's guard and FR-63's get-up "to be made again" (on: 213, 215); `breath_sit` waits (on: 217). | The current state. |
| E12 | docs/PRD.md:23, M4 part 5 | stale | "not built: the slap key, ... the push key": built since decision 225. | Correct. |
| E13 | docs/PRD.md:30 | stale | "a kick at a leg that fells still R4's (decision 43)": the speed rule is on (231). | Correct. |
| E14 | CLAUDE.md:82-88 | stale | "`SandboxNPC70`, any tool on it with `SANDBOX_NPC=SandboxNPC70`": since the head switch that is the face before it. | Delete the clause. |
| E15 | CLAUDE.md:9-10 | stale | "L1 to L8, which come next": done; R4 under way. | Correct. |
| E16 | CLAUDE.md:21-139, "In short" | duplication | About 120 lines of dated history duplicate the Status ("the one place it is written") and hold states now false ("L3 ... nothing of it is on", "68 unit tests", "Next (decision 159)", "Next: the rest of L3", "L7: the guard with both forearms"). | Replace by a short summary pointing at the Status. |
| E17 | Config/Tuning/README.md:26 (`muscles.joints.*` 0.94 / 0.98) | doc-code mismatch | "all 1 today". | The files' values. |
| E18 | Config/Tuning/README.md:202 | stale | "(45 degrees fully doubled)" from the old 35; with 30 it is 40. | Correct. |
| E19 | Config/Tuning/README.md:138, 140 | doc-code mismatch | "(..., at 0)" then "on since decision 190/191". | Drop "at 0". |
| E20 | Config/Tuning/README.md:511-516, the states table | missing | Standing and flinch also fall by the knockdowns, the knee and the sweep; the get-up row omits five give-ups and lists the removed hit rule. | Add, remove. |
| E21 | Config/Tuning/README.md:170 | doc-code mismatch | `getup.wait_s` "cannot fire": it also bounds a lowering turned back. | Add it. |
| E22 | Config/Tuning/README.md:56, 63, 64, 87, 190, 350-351 | stale | Distances of the 172 cm body (90, 9, 7, 45/70, 15/35, 8 degrees) where the files have 84.6, 8.6, 6.8, 42.3/68.2, 14.1/32.9, 8.9. | The files' values. |
| E23 | Config/Tuning/README.md:13 (SandboxParamStore.cpp:96) | doc-code mismatch | Any name can be set by `-Tune` or the console: only numbers; text values through the files or `-TuningDir`. | Say so. |
| E24 | Config/Tuning/README.md:187, 61 | doc-code mismatch | `poses.roll_*_support.*` in the body.json table; no row for `poses.breath_sit`. | Move; add. |
| E25 | Config/Tuning/README.md:340 | doc-code mismatch | Flat fingers "as the body gets up": the code flattens a hand that carries weight in any state but lying or falling, half-flattens a palm laid, the graded guard half-closes. | Say so. |
| E26 | Config/Tuning/README.md:16, 442, 166, 146, 129 | missing | tools.json is mostly `tools.headset.*`; `getup.rate` has no unit; some names unexplained. | Add. |
| E27 | Scenarios/README.md:62-64 | missing | Only unknown `expect` names and event types are errors; any other misspelt key is ignored. | Say so. |
| E28 | Scenarios/README.md:344 | doc-code mismatch | `"type": "grab"`/`"release"` read as event types; they are `control.events` entries the run writes. | Say so. |
| E29 | Scenarios/README.md:64-175 | missing | `step` and `prop_move` events not listed (z ignored, `ramp_s` 0). | Add. |
| E30 | Scenarios/README.md:209 | doc-code mismatch | Per-hand figures are under `effectors.list.<hand>`. | Correct. |
| E31 | Scenarios/README.md:133-135 | doc-code mismatch | For a pre-R10 recording `viewer_from` is "none: ...", not `none`. | Say so. |
| E32 | Specs/README.md:21-46 | stale | The "excerpt of `npc_body.json`, its values as they are" is the old body's. | Today's values. |
| E33 | Specs/README.md:78 | stale | `npc_body_palm.json` called "the default body": it is the body before FR-66. | Correct. |
| E34 | Specs/README.md:59 | doc-code mismatch | `weighs_as` gives "its mass": the mass is `mass_fraction` x `total_mass_kg`; `weighs_as` only decides which shapes carry it. | Reword. |
| E35 | Specs/README.md:4-5 | doc-code mismatch | "every generated asset matches its spec": only physics assets are tested. | Correct. |
| E36 | Specs/README.md:54, 143-145 | missing | A rigid joint on every non-root bone of the template is required; the physical material is copied from the template body. | Add. |
| E37 | Specs/README.md:211-255 (RoomGenerator.cpp) | missing | The room spec's rules and defaults. | A field table. |
| E38 | Specs/README.md (PhysicsAssetSpec.cpp:279, 327-332) | missing | Unknown keys are ignored. | Say so. |
| E39 | Specs/README.md:9-17 (Tools/python/hair_groom.py) | missing | Hair fields the script reads are not listed. | List them. |
| E40 | CLAUDE.md, clean-saved row | doc-code mismatch | Omits `Saved\Checks`; `Natural\before_track` always kept. | Add. |
| E41 | CLAUDE.md, "Things that have already bitten" | stale | "259 entries on 30 November (280 with the 21 below)": now 287. | Drop the count. |
| E42 | CLAUDE.md, the docs row | stale | "the register, 1 to 114 on 29 November": now to 248. | Drop the range. |
| E43 | CLAUDE.md, Layout, SandboxCore | missing | `SandboxShapes` not listed. | Add. |
| E44 | CLAUDE.md, Layout | missing | `USandboxFaceRigComponent`, `SetClipPose`'s lead and `ChainClipPose` not described. | Add. |
| E45 | CLAUDE.md, play.ps1 row | duplication | "the grab is on" and "`-Grab` switches the grab on". | `-Grab` forces it on; with `-Demo`, the grab demo. |
| E46 | CLAUDE.md, the MetaHuman rows | stale | The outfit example dresses `SandboxNPC70`; `metahuman.ps1`'s defaults build `SandboxNPC`. | Today's calls. |
| E47 | CLAUDE.md, suite and getup-seeds rows | missing | `suite.ps1 -Filter`, `getup-seeds.ps1 -Near`, `-CommandAtS`. | Add. |
| E48 | CLAUDE.md, Tools row of the Layout | missing | `Tools/python` not mentioned. | Add a clause. |

## Checked and fine

- The Commands table: every parameter it names exists; its defaults match each `param()` block (push matrix 160, stand 50, seeds, knockdowns, grab pulls 93, kicks, compliance, pool, clean-saved).
- Outputs and verdict words match the scripts.
- The Layout: every class and function named exists in its module.
- The Status against the files: every switch it calls on is on and every one it calls at 0 is 0, but E1.
- The READMEs: a row for every tuning name; every scenario key the parser reads documented; 73 expectations.
