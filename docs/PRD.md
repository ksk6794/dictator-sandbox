# Physics Sandbox PRD & Technical Plan

Nov 22, 2026 · @Sviat K

The prototype is feasible on Unreal Engine 5.8 with stock Chaos physics, provided three expectations are set now.

- **"Physically accurate" means physically plausible.** The body is a simulated ragdoll with real masses and joint limits that tracks animation through capped muscle drives. Staying upright needs a small non-physical assist, as it does in every shipped game of this kind. Biomechanical balance from first principles is a research problem and is out of scope.
- **Photoreal at 90 FPS in VR means baked lighting.** Lumen and Nanite in stereo remain experimental and unsupported by Epic. A static room loses nothing by baking, and the frame goes to the character.
- **AI-first means roughly nine-tenths CLI.** Building, asset generation, tuning and testing run headless. Account sign-ins, asset claiming, and judging feel in a headset stay with a person.

Three unknowns decide the schedule and are measured first: the MetaHuman's stereo rendering cost, Chaos joint stiffness under grab loads, and whether the physics asset and room can be generated from text.

## Status

**The headset's frame, 5 December 2026 (decision 390; [`docs/headset-performance.md`](headset-performance.md)):** 12.25 ms of GPU time a frame in the headset on 4 December, 45 frames a second for 90. Audited on a desktop stand; by the owner's word the values that leave the picture as it is to the eye are on for the headset's runs (`Config\HeadsetCVars.txt`: the hair's occlusion of the skin off, the occlusion in one pass, subsurface at half size, one shadow for the whole character): 13.3 ms at the face become 7.85 on the stand, about 7.5 expected in the headset. **Not yet measured in the headset; the owner's look there is next**, with the hair's voxels and the target at 80% in reserve.

**Audit 10, the night of 4 to 5 December 2026** (an independent audit of the body's naturalness under the owner's delegation, decisions 341 to 368; `docs/recon/audit10`: the map of 80 films read by fresh readers before and after, the findings, the report): twenty-one fixes are on in the files, each a named value and each waiting for the owner's "keep it?" on its film pair of the report (`life.stir`, `idle_look`, `idle_shift`, `hold_look`, `command_look`, `vary`, `cover_tire`, `lie_rest`, `neck_reflex`, `regroup_soon`, `rise_hit`, `press_look`, `hold_hand`, `hurt_leg`, `arm_pull`, `stagger_hands`, `hurt_trunk`, `regroup_shift_min_s`, `neck_reflex_forward_mps`, `hurt_palm_tilt_deg`, `lead_fall`; `balance.clip_lead_cross_s`, `clip_lead_end_bend` and `getup.carry_step_mps`), four are built and at 0 with why (`life.head_level`, `arm_swing`, `fall_step`, `rise_pace`); none goes past the authority's budgets. The readers' mean grade of a film, of 5: 2.56 before, 2.67 after. Open and written in the report: the head thrown by a blow on the head itself, falls like a plank, one rise for every way of lying, nothing that goes on after a recovery, the legs that follow a pull (R4). **The owner's answers, 5 December (decision 369):** fourteen fixes kept by his yes (1, 3 to 7, 12, 14, 17 to 20, 22, 25), six to be made again (8, 9, 11, 16, 21, and 2 at 0), `life.arm_swing` stays at 0, `life.fall_step` and `life.rise_pace` to be switched on. Made again or switched on so far, each waiting for the owner's look at its film: the legs that spread apart on the films of 8 and 9 (decision 370; **its bound on the feet taken out by the owner's word on its film, "a dance", decision 376: `life.straddle_side_cm` and `straddle_fore_cm` 0**; the follow's foot that has left the floor, `life.follow_lifted_s`, stays on, made again after his word on its film ("he strangely drags the right leg"): it bends its knee, `life.follow_lifted_lift_cm` 18, decision 377, in which he saw no change, and from a wide stance it begins before its foot slides along the floor, `life.follow_lifted_below_n` 250 and `follow_lifted_wide_cm` 40, decision 378, **kept by his yes on `Saved\Films\a10_o9_second`, decision 379**; the wide stance itself is as before the audit), the hand on a hurt thigh that lies on it, the trunk leaning to it (16; decision 371: `life.hurt_leg_reach_share`, `hurt_leg_bend`, `hurt_leg_turn`, `poses.hurt_thigh`; **kept by his yes on `a10_o2_thigh`, decision 380**), the hand on a struck chest that lies on it (21; decision 372: `life.hurt_trunk_elbow_out`, `hurt_palm_tilt_deg` 10; **kept by his yes on `a10_o3_chest_near`, decision 381**), the rise at a man's pace on (15; decision 373: `life.rise_pace` 1), made again by his words on its films ("as if in slow mode", then "the rise onto the feet at the end faster") and **kept by his yes on `a10_o14_front`, decision 382**: no limit on the feet, the pelvis's rise held to 0.6 m/s, the clip's last second twice as fast (`life.rise_end_s`, `rise_end_rate`), the step that fails on with milder poses, because as built the thrown body's head struck the floor (13; decision 374: `life.fall_step` 1; **kept as it is by his word on `a10_o5_back`, decision 383**, though the film shows almost no difference). The head held level made again in part and still at 0 (2; decision 375: off under a guard and at a wall; a body struck sideways beside a wall still falls; `a10_o6_level`; **it stays at 0 by his word on that film, "«До» выглядит более естественно", and is not made again, decision 391**). Left and put to the owner: the get-up's look (11): the clip from the back is a gymnast's roll onto the feet, the clip from the front a person's way up, so a body on its back would have to turn onto its front first, which turns decision 195 round (`a10_o6_front`): **the owner's yes, decision 384: the turn from the back onto the front is to be built, a part of its own**; built at 0 (`getup.turn_front`, decision 385: four stages of written poses by the body's own muscles, then the clip from the front; it stands 8.2 s after its first move for 5.6 s; with the switch 31 scenarios timed to the rise from the back fail), made again after his word on `d384_back` ("he grabs his head": the settled arms, decision 386) and after his second (the far arm "must be a support at once": the hand that comes over is laid on the floor and the body rises from it, `getup.turn_palm` 1, decision 387: it stands 5.6 s after its first move, as today), **on by his yes on `d384_back`, decision 388** (`getup.turn_front` 1: a body a hand holds as its get-up begins does not turn; the hand's place measured from the lying shoulder, `getup.turn_palm_out_cm` 24; an upright body that has waited `getup.stall_s` at its clip's end on one foot has stood; 39 scenarios timed again, three keep the rise from the back by `getup.turn_front=0`; open: the cover of a struck thigh from the knees, on its limit's edge), and the side-lying body's turn made again before his look (decision 389: the far arm of `poses.turn_over` swings the hand past the face in 0.2 s where it stayed by the head half a second; a laid hand whose place is lost is let go at once, which takes away two of three steps of an arm's target; the third, a dragged body's held arm, by a held arm's bend carried with its reach, decision 392: the suite's largest step of a target is 106 degrees again), **kept by his yes on `d384_side`, decision 390**. **R4's stumble, 5 December (decision 394):** a stumble within the lead built at 0 (`balance.clip_stumble_led`: a shove from behind on a led run takes the lead's share for 0.3 s at most and gives it back, the body thrown forward over its strides and upright again; a harder shove or a trunk 50 degrees over ends the lead for a fall), **turned back by the owner on its film, "Падение в «сейчас» выглядит гораздо более естественно", decision 395: it stays 0, as decision 268's, and a stumble after a shove into a runner's back is not offered again**. The suite 357 of 358, 73 unit tests, baseline `r4_stumble_led`.

**As of 3 December 2026, morning** (R4's hit during a led walk that gives the body to physics, on by the owner's yes, decision 266; before it audit 9 and its rows for the owner, decided under the owner's delegation, decisions 249 to 265, behaviour as before; before it R4 by recorded motion, decisions 241 to 248: a walk and a run led by the sample's clips, their look taken by the owner's yes, nothing switched on; the new head switched on by the owner's yes; before them the eighth window under the owner's delegation, decisions 219 to 229: R4 worked through, the knee's hinge on, the rest of the soft body at 0 with why; before it, L8's session in the headset and its get-ups, decisions 193 to 196: every roll onto the back by a staged roll, the get-up 1.5 times slower; before it the owner's answers to the seventh window's films, decisions 183 to 191: L5 and L6 taken, L7's guard and FR-63's get-up from the table turned back; before them the seventh window, under the owner's delegation, `docs/recon/window7_plan.md`; before it, on 30 November, L3, FR-62 and the new body by the owner's yes; before them L2, L1, the owner's review of the films and the plan of the living body of 29 November). This section is the one place the project's status is written (the owner's decision of 26 November): the state now, not its history. The order of work is [`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts), the criteria are in [`docs/natural-body.md`](natural-body.md), the measurements in [`docs/testing.md`](testing.md), and what each milestone and part built, by date, in its section below. Since 29 November the owner's decisions are in [`docs/decisions.md`](decisions.md) and the records of M2, M3 and of R2, R3 and R10 in [`docs/history/milestones.md`](history/milestones.md), both moved whole. The goal, in the owner's words of 26 November: the ragdoll looks and moves naturally, as a living person, and can be interacted with at every moment; both halves bind every part.

| Milestone or track | State |
| --- | --- |
| M0, toolchain and agent loop | Done (22 November) |
| M1, feasibility spikes | Done: the MetaHuman by script, the physics asset and the room from specs, baked lighting, the headset at 7.1 ms of GPU time a stereo frame |
| M2, active ragdoll core | Done (23 November), its six criteria met; the owner's hand check of a desktop session is deferred ([the list at the end of M2](#m2-active-ragdoll-core-about-3-weeks)) and does not hold up later milestones |
| M3, balance and recovery | Done (24 November), its five criteria met (the fifth by a review of the clips the owner handed to the agent); the owner's own look in a session is deferred with M2's |
| M4, full interaction and VR | In progress; none of its six criteria ticked. Part 1, the hands in the headset: done. Part 2, the hand (the fist and the open hand as bodies, the blow, the vibration): in use; its step 4, the fist's mass, cap and stiffness tuned on the recordings, not done. Part 3, grab and drag: closed. Part 4, things: in progress. Part 5: the kick on the desktop and the headset's movement built (decisions 24 to 28; the owner's look in the headset to come), the kick in the headset by the left controller's Y, `tools.headset.kick`, on in the files since 28 November (night; decision 84); a new take in the headset puts the player back where the session put them (decision 86); the yank, the pull along and the throws standing, lying and rising in the suite (29 November; the pull along fails on purpose until R4); the headset's movement checked without a person in the room with the table too (`play.ps1 -Demo -Walk -Room`); on the desktop the verbs the hands tool makes (a click sends a hand to the crosshair, G holds the hands open, a hand that closes on the body holds it and the camera's move drags or yanks with it; `play.ps1 -Demo -Grab`), the slap (Z) and the push (X) on the desktop since decision 225; not built: the punch's wind-up and walking on the desktop. The pull table made a tool (`Tools\grab-pulls.ps1`'s `PULL TABLE` line, decision 85). Part 6, the review in the headset: open. Its rest comes after the audit, the player's hands and, since 29 November, the living body (decision 105) and the soft body (decision 106, to confirm after L8; [the order](active-ragdoll.md#8-order-of-work-and-plan-of-parts)); [the record](#m4-full-interaction-and-vr-2-to-3-weeks) |
| The natural-body track ([`docs/natural-body.md`](natural-body.md)) | N1 and the reconnaissance done; N8 A, the head as a body, the default body; four of N2's jump repairs on; the rest behind switches at 0. Since 26 November its parts belong to the R parts ([where each went](active-ragdoll.md#where-each-part-of-the-natural-body-track-went)). Since 29 November it also holds the audit of the body against a fuller list of what a living body does (71 rows, each with what was measured, the owner's word and where it went) and the owner's criteria C41 to C51 |
| The second architecture, R1 to R10 ([`docs/active-ragdoll.md`](active-ragdoll.md)) | **R1**, the led get-up, is the only get-up. **R2** met its gate on 27 November with everything on: the hold by one hand, the hit by its impulse, the start blended, the matcher, the roll from a side, the fits to the surface and the floor, the drag, the held arm, the fingers (decisions 32, 35, 36, 49 to 53); the clip-following path is taken out. **R3**, the fall: `fall.arm_curve`, `fall.catch`, `fall.head`, `fall.palms` and `fall.turn` on since L5 (decision 174); `fall.curl` and `fall.sit` built and at 0; `fall.blend` 0 (decision 37) and `fall.aim` (N6) 0; the fall from a crouch after an attempt given up to cover a struck place, R3's pieces by the muscles alone, `fall.crouch`, on since 29 November (decision 83, with 79). **R10** to the automatic part of its gate (28 November): fear, staying down, the covers and the commands on (decision 67); the controllers' face buttons (69), the arbiter of limbs (70), `give_hand` (71), a held leg not covered (73) and the cover let go a reaction after a command (74), on under the owner's delegation; the struggle on since 29 November (72 (e), under the delegation). **R4** begun on 29 November: its step 1, the fall decided by a pose (decision 11, `thresholds.fall_tilt_by_pose`), on: a punch into the belly doubles over and steps, a kick there fells; C28's arm lead measured; a person's springs and an assist a hold takes away measured and not taken (they wait for the weight's feed-forward). Since 2 December R4 works by recorded motion (decisions 237 and 243): a walk and a run led by the sample's clips, their look taken (248), a hit or a shove during them giving the body to physics on (266; the paragraph below the eighth window's). **R5**'s hand to the face after a moderate blow (C37, FR-55) and both hands to the struck belly or groin while doubled over, and the curl covering it after a strong one (C38, FR-54), on (decisions 89 to 91), their jumps of C25 put right; a look at who struck, the player's head in a session, on (decision 92); **R6**'s fallen body that watches the player standing over it, on (decision 93); R4's step 2, a person's relaxed tone while upright (`tone.upright_only`), built and measured at 0; **R6**'s breath built at 0, chosen by the owner from a film on 29 November (decision 102) and switched on in L1. R7 to R9 not begun. Since 29 November what was open of R3 to R9 is placed by the plan of the living body (the next row): R3's catch went on in L5, R4's delays and push table, R5's holds and guard and R6's breath went to its parts, and the soft body, the authority down and variation are put off. [The record](#r2-r3-and-r10-as-built-26-to-28-november-2026) |
| The living body, L1 to L8 ([`docs/active-ragdoll.md`](active-ragdoll.md#the-living-body-l1-to-l8)) | **Planned on 29 November, next in the order, before the rest of M4** (decision 105). That day the body was audited against a fuller list of what a living body does (71 rows: 24 met, 22 in part, 18 not, 4 built and off, 3 unmeasured), the owner looked at 57 films of it and at five trials, and said what reads as alive and what does not (FR-56 to FR-61, and FR-62 to FR-64 from L1's films; decisions 95 to 105 and 109 to 111; criteria C41 to C51). The parts: **L1** the breath of a lying body; **L2** the legs (a step from 30 N·s into the chest, the other foot follows, the body stays where it went and gathers its stance; a new baseline and the owner's push table); **L3** the hand of the blow's side takes hold of the struck place with its palm for 2 to 3 s, standing and on the floor; **L4** a struck part moves with the blow in every state; **L5** the fall onto both hands, turned to the floor; **L6** a get-up that starts without a jerk; **L7** a guard of the face that reads as one; **L8** the gate in the headset. **L1 done (29 November):** its films of what the owner had not yet seen shown and answered (decision 109: the falls at furniture and a wall and the awkward lies natural as they are; pain shown after a hard fall, hands on the tabletop and the knee that gives, FR-62 to FR-64, placed in L2, L3, L5 and L6); the breath on (decision 110: `behaviour.breath` 1 after 2.5 s, the owner's yes on two films of two halves; baseline `l1_breath`); the breath of a body on its chest by a pose of its own (decision 111: `behaviour.breath_front` 1, the middle of the back rises; "now it shows and looks natural"; baseline `l1_front`). Open from it: a body that sits slumped against furniture shows almost no breath. **L2 built and on (29 November, night; decisions 112 to 114):** a blow of 30 N·s into the chest or the upper back is stepped off, the foot off the floor 0.11 s after it, the other foot follows and the body stays where it went (the owner's yes on the films of 30 and 80 N·s into the chest and of the face; of the step after a push into the back: "it should catch its balance with its feet", accepted as it is and left to the soft legs by the owner's choice); the stance is gathered after any stumble, a kick at the shin is two steps for nine, pushed into a wall the body stands; a knee struck from behind gives, and 70 N·s there fells the body (FR-64). Switched on under the owner's delegation, each piece one switch; films 6 to 13 (the thigh, the kicks, the knee, the wall) wait for the owner's look, and the sweep from a side is as it was. The push matrix is judged by decision 96's table from now on; baseline `l2_legs`. **L3 begun (29 November, night), nothing on:** the palm on the struck place built behind `behaviour.palm_hold` for the head, the back of the head, the belly and the groin of a body that stays up; six films wait for the owner (the page of L3); it needs flat hands, `Specs/physics/npc_body_palm.json`, with which six scenarios of 254 fail and C25's bound is broken: the owner's decision. Built the same night behind their own switches at 0: the face held on the floor after a knockdown (`behaviour.knockdown_face`) and the palms over a cover of a struck trunk, groin or leg (`behaviour.cover_palms`); ten films wait for the owner. Not built: the head's cover with the elbows together, fists and kicks at a lying body with L4's half, FR-62. L3 on since 30 November (decision 170) and FR-62 (172); L5 and L6 on (the seventh window, taken by the owner on 1 December, decisions 183 and 186), L4's half while getting up on (190); L7's guard and FR-63's get-up from the table turned back by the owner's no (187, 185) and made again: the get-up from the tabletop with a palm on it on (213), the guard graded by the fist's distance on in a session with `-Perception` (215), the breath of a body that sits slumped on (217); L8, the owner's session in the headset, done (193 to 196). **L1 to L8 are done; R4 is next (decision 237).** Each part is passed by the owner's yes on a film of two halves, not by its figures (decision 104). [The record](#the-living-body-the-owners-review-of-29-november-2026-and-the-plan-l1-to-l8) |
| The face, F1 to F14 ([`docs/face.md`](face.md)) | **Planned on 4 December 2026 (decision 304); F1, the tools, built that day (decision 305), no look changed; F2, the upper lids' skin cleaned, built and taken by the owner that day (decision 306); F3, the drawn fold taken out by the rig as the lid comes down or the brow goes up, built that day and on (`face.wrinkle_maps` 1, decision 308); F4, the shut lids made to meet by a corrective on the lids' joints, built that day and on (`face.lid_close` 1, decision 309); F5, the lashes, built that day, the character's lash type set and the cards drawn thin (decision 310); stage 1 done: the owner's yes to F3, F4 and F5 on the gate's film that day; stage 2's F6, expressions by name in layers through `Sandbox.Face`, built that day, no look changed (decision 312); F7, the wrinkle maps of the whole face in the skin's whole maps, built that day (decision 314) and on by the owner's yes that evening (decision 319); F8, the stand against the photos, `Tools\face-match.ps1`, built that day (decision 316); F9 begun: `stern`, the expression after e3 (decision 317), taken by the owner (decision 322), `scowl` after e4 (decision 323) taken by the owner (decision 327), `soft_smile` after e6 (decision 328) taken by the owner (decision 329), `brows_high` after e2 (decision 330) taken by the owner (decision 331), e5 put after F10's teeth (decision 330) and then built as `sharp_speech` (decision 334) and taken by the owner (decision 335): F9 and F10 done, each photo but e1 has its named expression (the laugh after e1 taken out of the face by the owner, decision 338); F13 put off by the owner (decision 336); F14 (decision 337): the face's own lines deepened by the expression on by the owner's yes (decision 339), a flush of the skin on by the owner's yes (`face.flush` 1, decision 340): F14 done; F10's teeth measured and its `laugh` after e1 (decision 332) taken by the owner with the teeth as they are (decision 333); F11's first step, the blink, on by the owner's yes (`face.blink` 1; decisions 318 and 324), and its second, the eyes that look at what the body attends to, on by the owner's yes (`face.gaze` and `face.darts` 1; decisions 320 and 325); F12, the face that answers what happens to the body, on by the owner's yes (`face.react` 1; decisions 321 and 326).** The owner asked for expressions after six photos and set the order: first the two defects seen on today's face, the fold over the upper lids that rides up with the skin and the shut lids that do not meet, then the expressions. Stage 1, F1 to F5: the tools to film and measure the lids, the lid's skin cleaned where an open eye hides it, the fold of decision 295 made to follow the expression, the lids made to meet, eyelashes. Stage 2, F6 to F14: expressions by name at run time, the rig's wrinkle maps, a stand against the photos, the expressions one by one, the teeth, the eyes, the face by the body's state (FR-23), the hands' gestures. Each part by the owner's yes on pictures; the look at rest stays the taken one. F1: `Tools\face-film.ps1` (the lids from five views, before over after), `Tools\face-probe.ps1` (the lids as numbers: today's shut lids lie 2 mm over each other at the corners and 0.2 to 0.4 mm in the middle, where the left eye shows the eyeball; the MetaHuman's own head 1 mm along the whole eye), the rig's wrinkle maps to the skin's material behind `face.wrinkle_maps` at 0. F2: the band of each upper lid that the open eye gathers under the fold, found from the mesh (`Tools/python/lid_zone.py`), filled with clean skin by `lid_clean` of `Specs/face/skin_detail.json`: the bake's comb and streaks are gone from the closing lid, and from the strip of the right lid that showed a part of the comb at rest. Next: F3 |
| The audit (placed by the owner on 28 November, after R10 and before the rest of M4) | Done on 28 November (commits `0ad1441` and `4a4b873`), every hash kept: the documents held against each other and the code, a register of the switches at 0 with candidates for the owner, dead code, `Tools\check-links.ps1` ([section 8, item 3](active-ragdoll.md#8-order-of-work-and-plan-of-parts)). Its two breaches of the authority rule built behind `getup.strict_release` the same evening and measured; level 1 on since 29 November (decision 79, under the owner's delegation) |
| The player's hands (placed by the owner on 28 November, after the audit and before the rest of M4) | Built on 28 November (evening) behind switches at 0, every hash kept: the visible hands, the engine's XR mannequin's, laid on each hand by their bones and their fingers posed by our C++ from the grip (`effectors.hand.mesh`; every hash the same at 1), fingers that close around what a grab holds (`mesh_wrap`), the hand's bodies fitted to the mesh (`mesh_fit`, measured and kept at 0); decisions 80 to 82; the mesh and the wrap on in the files since 29 November, for the owner's session in the headset ([section 8, item 4](active-ragdoll.md#8-order-of-work-and-plan-of-parts); M4, part 2; [`docs/testing.md`](testing.md#the-players-visible-hands-28-november-evening-the-owner-away)) |
| Faster checks and runs ([`docs/fast-checks.md`](fast-checks.md)) | Stage 1 (SP-0 to SP-3) built and accepted on 27 November (its decision 10). Stage 2: SP-6, the assets kept between jobs, on by default (its decision 12), and SP-4, the pool, started by hand (`Tools\pool.ps1 -Start`; its decision 13), both confirmed on 28 November; the rest of stage 2 and stage 3 not begun, not before the audit ([sections 11 and 12](fast-checks.md#11-stage-1-as-built-27-november)) |
| The owner's requirements of 27 November (FR-44 to FR-55) | Placed by decision 40 ([the order](active-ragdoll.md#8-order-of-work-and-plan-of-parts)). Built in R10: FR-48 and FR-49 (staying down and covered while the player is near, a rise given up and lowered, the struck place covered), FR-51's rule and FR-52's `get_up`, `stop` and `give_hand`, on; FR-50's struggle, on since 29 November (decision 72 (e)). Built in the fifth window (29 November), on: FR-55's hand to the face after a moderate blow (decision 89), FR-54's hands at a struck belly while doubled over and the curl after a strong blow (90, 91), and FR-54's moderate blow stepped, not felled (R4's step 1, decision 11); FR-44 to FR-47 as scenarios of the suite (the yank, the pull along failing on purpose until R4, three throws), FR-46's kick in the headset by Y on (decision 84), and a kick at a loaded lower leg from a side fells it at 5 m/s or more (decision 231, `reactions.sweep_fell_from_mps`). Not begun: FR-53 and jumping (M4b); left to set from measurements: the two hands' lift (decision 46: 300 N a hand stays) |
| M4b, the NPC's own actions | Not begun ([its place in the order](active-ragdoll.md#8-order-of-work-and-plan-of-parts)) |
| M5, photoreal at 90 FPS | Not begun; DLSS deferred to it |

**Taken under the owner's delegation of 28 November (night)** (`docs/active-ragdoll.md`, section 10; [the figures](testing.md#the-session-in-the-headset-made-ready-28-to-29-november-night-the-owner-away-the-fifth-window)): decisions 79 (a) and 83 (a), on together; 80 and 81 on (the visible hands), 82 kept at 0, 84 on (the kick by Y); 86 (a take in the headset puts the player back); 72 (e), the struggle on; 46 (b), 300 N a hand stays; 85, the pull table a measure until R4 and C28 judged on every direction; 58 "not yet" and 37 at 0 confirmed; 30, 31, 33 and 34 confirmed; 87, three of the audit's candidates taken out, the rest kept with reasons; 88, no toes; 89, the hand to the face after a moderate blow, on; 90, both hands to the struck belly while doubled over, on; 91, felled by a strong blow into the belly it curls covering it, on; 92, a look at who struck, on; 93, a fallen body watches the player, on. **Decided by the owner on 29 November (midday)** (`docs/active-ragdoll.md`, decisions 95 to 105; [the figures](testing.md#the-audit-against-a-fuller-list-of-criteria-and-the-owners-review-29-november-midday); the films, https://claude.ai/artifact/XoDrurLogQPQ85ynAz8KPf): what of the fuller list is work (only what does not read as a living body, 95); a step from 30 N·s into the upper trunk (96) and a body that stays where it stepped, its feet gathered (97); the palm on the struck place, by the hand of the blow's side, 2 to 3 s (98); the knockdown as it is, the face held on the floor, the head's cover with its elbows together (99); the fall onto both hands and R3's catch not switched on (100, which closes 58 and 37); the get-up without its starting jerk and a struck part that moves in every state (101); the breath of a lying body (102); a person's delays tried at L2's end as a switch of their own (the owner's choice of the same afternoon: the step first; the plan had them as L2's base), and the soft body, the authority down and variation put off (103; the soft body's place, all of it after L8, chosen by the owner of three options the same afternoon, after an independent reading of the plan); a part passed by the owner's yes on a film (104); the living body before the rest of M4 (105). The same afternoon, after an independent reading of the plan: L4 built in two halves, on the floor with L3 and while getting up with L6 (105 as amended); after L8 the soft body first (the arms and the neck, then the legs), then the rest of M4 with one gate in the headset, then M4b and M5, an order to confirm or change after L8's session (106); history and the register of decisions moved out of the three plan files (107); the rows of the audit closed without the owner's look filmed as one set at the start of L1 (108). In L1 (the films, https://claude.ai/artifact/8mDC6BXRsdcDTuTHomATbC): what the owner's eye made of those twelve films (109); the breath on with a delay of 2.5 s, and the breath of a body on its chest a step of its own (110); the breath on the chest by a pose of its own (111). **Waiting for the owner:** the fifth window's videos, https://claude.ai/artifact/A5ebTM1Xr9n8bAJvg6xzgN; whether a body that sits slumped against furniture should show its breath (open from L1); the headset at L8's gate and at M4's; the hand checks deferred from M2 and M3; the earlier windows' pages https://claude.ai/artifact/TJ2vJpkxX91SnU5azFpEtH; any of the delegated decisions to turn back. Closed since, and kept here only until this section is next cut down: the session in the headset on the fifth window's set (three sessions on the morning of 29 November); decision 46, the two hands' lift, now measured (300 N a hand recommended: 400 N hangs a standing body from the hands); decision 72 (the struggle, at 0; option (e) recommended); decision 58, "not yet", and `fall.blend` at 0 (37), both closed by decision 100; decisions 30, 31, 33 and 34, confirmed under the delegation; `fall.aim` (N6), which goes with L5 (decision 100); the window's videos, https://claude.ai/artifact/Ht7A6SiqFvMbtuLc6wcda2, and R3's, https://claude.ai/artifact/Qj8WVh7f3SWzgDeHuWavSZ; the audit's candidates for removal, taken or kept by decision 87 ([`docs/recon/audit_switches.md`](recon/audit_switches.md#what-the-audit-did-with-it-28-november-2026-decision-78)).

**Taken under the owner's delegation of 29 November (evening)** (`docs/decisions.md`, decision 114; [the figures](testing.md#l2-switched-on-under-the-owners-delegation-29-november-1950-to-2010-decision-114); what waits for the owner's look: `docs/recon/window6_plan.md`): L2's six switches on (`balance.chosen_step`, `balance.straight_step_foot` 2, `balance.follow_step`, `balance.regroup_always`, `balance.leg_step`, `reactions.knee_give` with the fall from 70 N·s), each turned back by one edit.

**Decided by the owner on 30 November (morning), row by row over the sixth window's list** (`docs/decisions.md`, decisions 115 to 146; [the figures](testing.md#the-owners-look-at-the-sixth-windows-rows-30-november-from-the-morning)): **switched on**: row 30's rule, a step of a tilted body eased in (`balance.step_ease_tilt_deg_per_s` 250, decision 130: the suite's largest command jump 352 N·m for 439); the flat hands as the body (129: 407 N·m, under decision 15's bound with no exception); a shove spread over time counted whole for the step (`balance.chosen_step_push`, 144); baseline `d144_push`, the suite 280 of 281. **Accepted as they are:** L2's thigh, shin, sweeps, knee and fall (115, 117 to 121), the stance's bounds (125), the step at once (126); L3's jaw, face and belly palms (131, 132, 134), the knockdown's held face (137), the belly and groin of a lying body (138); L5's first trial and its turn to a side, its start (143); L6's second trial, its direction (145). **Not as they are, and next:** the push into the back caught by quick feet, with two blows that are both seen and the steps at 80 N·s bounded to one or two (123, 124, 127, 128): a step of L2 of its own, **before the rest of L3**; the kick under the knee that throws the leg (116), the pose against the wall (122), the half-crouch after a step (115); in L3 a palm held on its place by contact (the back of the head, the lying thigh, a struck lying body: 133, 138, 142), the head's cover tighter (139), no crossed legs while the palms come on (135), in the order of decision 140; FR-62 by a palm on the reachable side of the head (141); the body over the table with L5's hands on a tabletop (146). New: FR-65, a living hand with finger gestures (129). Rows with no film are decided by me (128).

**L2's step of its own, 30 November (midday), decisions 147 to 153** ([the figures](testing.md#l2s-step-of-its-own-a-body-the-push-carries-and-feet-that-catch-it-decision-123-30-november-0950-to-1050)): switched on by the owner's yes on films: the push into the back caught by the feet, the planted legs yielding during a chosen step and the second foot lifted 0.04 s after the first lands, the catch ending with the feet even (148); two blows both seen, the second a step of the other foot past the first (149); the body upright soon after a step, the anchors gliding over the new support in 0.25 s (152); baseline `d152_settle`, the suite 280 of 281. Left to the soft legs after L8: the steps at 80 N·s (150), the kick under the knee and the lean from the ankles in the stagger (151, 153); the pose against the wall goes with FR-63's hands on surfaces in L5 (153). From decision 151 on every choice of options is mine and written in the register; films go to the owner as yes or no. Next: the rest of L3 (decision 140).

**FR-66, the new body, the default since 30 November (evening), decisions 155 to 158 and 160** ([the figures](testing.md#fr-66-the-switch-decision-160-30-november-1649-onward)): the MetaHuman `SandboxNPC70` made by script from the preset Walter, measured on its mesh at 168.3 cm, shoulders 43.9, chest 101.7, waist 93.7 and hips 98.0 (hulls; a tape 1.5 to 3 cm less), 80 kg, its belly drawn in by the owner's word (decision 157); its physics spec `Specs/physics/npc_body.json` (`PA_SandboxNPC`; the body before it is kept as `npc_body_old.json`, `PA_SandboxNPCOld`); the tuning that follows its size (decision 156 and seven lengths of the holds, decision 160). The owner said yes to all ten films (decision 158); switched by `docs/recon/body70/switch.py` after the suite's edge scenarios were put right one by one, by what each shows (decision 160: among them a step's re-aim in the air bounded, `balance.reaim_max_cm_per_s`, which takes C25 from 493 N·m to 347, and the rest after a fall that no longer counts a lying body's breath). On it: the suite 280 of 281, the push matrix 160 of 160 for blows and for pushes of 0.1 and 0.05 s, the stand on three seeds 150 of 150 (138 at the first attempt), the pulls 93 of 93, compliance and the scorecard as before but C21 (a get-up 2.5 s in the median, under a person's 2.6: FR-67's), **the knockdowns 7 of 8**: from 200 N·s at 135 degrees the pelvis tilts to 33.4 degrees for the 35 that calls a fall, and on the diagonals the body falls at 12 of 20 moments (the body before it at 20): the fall's threshold is FR-67's, on the owner's yes, so the bootstrap is 15 of 16 until then. Baseline `d160_switch`; back to the body before it: `git revert` of the switch's commit and `Tools\gen-assets.ps1`. **FR-67 and FR-68 on by the owner's yes, 30 November (evening), decision 163** ([the figures](testing.md#fr-67-switched-on-decision-163-30-november-1827-to-1855)): the old man falls from a pelvis tilt of 30 degrees (the chest from about 140 N·s for 160; the knockdowns 8 of 8 again), gets up at 0.75 of the clip's pace (3.6 s in the median, C21 in), the quick catch with the feet as it was; he wears army olive clothes, the MetaHuman wardrobe's T-shirt and shorts (`Tools\metahuman-outfit.ps1`; no physics changed), and since 4 December a bought field uniform in the pixel camouflage of the owner's photos (decision 307, `Tools\outfit-style.ps1`; every hash kept). C14 out since (a hand ahead of the chest in 40% of falls forward and sideways): L5's. Baseline `d163_fr67`, the bootstrap 16 of 16.

**The rest of L3 on the new body, 30 November (evening), decisions 164 to 169, all of decision 140's order** ([the figures](testing.md#the-rest-of-l3-the-palm-held-by-contact-decision-164-30-november-1904-to-1926)), built behind L3's switches, which stay 0 until the owner's yes on its six films (https://claude.ai/artifact/Cyqmh8f9TrLRzAdWK9EQvz): (1) a palm held on its place by contact, the hand's own press the way into the surface (164): the back of the head with the elbow out and a little back, the forearm off the head, in contact 1.8 s of 2.5 (0.4), the jaws 1.7 (0.4 to 0.5), the lying thigh 1.1 (0.2); the head's cover on the floor with both palms on the back of the head and the elbows up before the face (165, `behaviour.cover_head_palms`); (2) the legs while the palms come on measured over 48 second blows: no fall, fewer steps with the hold, none across the other foot (166, a new measure `control.steps_crossed`); (3) the palms a user of the arbiter of their own, above the cover and the guard (167); (4) a foot and a fist at a lying body in the suite, the foot stopping at the surface (168: the body goes 20 cm, not a metre); (5) the rest after a fall judged by the trunk and the legs while palms hold, and the arm that lays its palm given the standing arm's damping time, so that a lying body's hands reach its face (169). Read by someone who did not write it: three defects in the new paths put right. The suite 286 of 287 (six scenarios added), baseline `l3r_read`. **L3 on by the owner's yes the same evening (decision 170):** `behaviour.palm_hold`, `palm_hold_behind`, `knockdown_face`, `cover_palms`, `cover_head_palms` 1; the suite 286 of 287, every table holds (the push matrix 160 of 160, the knockdowns 8 of 8, the stand on three seeds 150 of 150, the pulls 93 of 93), baseline `l3_on`. **FR-62 built (decision 171) and on by the owner's yes (decision 172, baseline `fr62_on`):** after a hard fall a palm on the side of the head that can be reached (`behaviour.fall_hurt`, `fall_hurt_side`, `palm_arm_strength_lying` 5; films https://claude.ai/artifact/EpMDXfxv7qKYxrbWjmCfKP); the suite 290 of 291, the stand on three seeds 149 of 150.

**The seventh window, 30 November to 1 December (night), under the owner's delegation** (`docs/recon/window7_plan.md`; decisions 173 to 182; the films for the owner's look: https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX). **On:** L5, the fall onto the hands, turned to the floor (decision 174, [the figures](testing.md#l5-on-the-new-body-decision-143s-trials-measured-again-the-falls-backward-left-alone-the-head-raised-in-a-turned-fall-30-november-2117-to-2155-the-seventh-window-docsreconwindow7_planmd)): decision 143's second trial with the falls backward, the knockdown and the fall forward from a blow left as they are (`fall.plain_falls`, decision 179's `fall.plain_blow_ns`), the head raised in a fall that turns (`fall.turn_head`), the hands further ahead (`fall.catch_ahead` 2), the arms 3 times as stiff while they travel with their cap at 0.35, and the ninth reading's findings on `fall.ready` put right: on the scorecard a hand first in 100% of the falls by hand (40% before) and 71% by blows (43%), the head striking in none (30% and 25%), at 0.15 and 0.36 m/s (4.28 and 0.79), 26 J; struck toward a wall the body braces on it with its arm (`fall_wall_side_braces`); the second hand to a side is on the floor with the trunk, not before it (C48 not met to a side). L6, the get-up's start (decisions 175 and 177): decision 145's gathering over 1.2 s, and a body nearly on its back or front gets up without a roll (`getup.roll_side_deg` 60): a hand's largest change of velocity in a get-up's first 1.2 s 38 to 47 m/s² in the median for 78 to 93; C21 4.7 s for 4.1, over the 4.2 written for people of 20 to 50. L7, the guard of the face with both forearms (decision 176), acting only in a session with `-Perception`. FR-63, a body bent over the tabletop straightens up from it, and one lying on it brings its legs down and stands beside the table (decisions 178 and 180, `getup.over_surface`, `over_feet_cm` 95): of 48 falls at the table all stand, 45 at their first attempt for 32. An upright body at its clip's end with one foot off the floor (over a chair's rail) has stood, and its own step sets the foot down, where it gave the attempt up and fell (decision 181, `getup.stood_one_foot_s`): on the stand's 150 falls 150 stand, 142 at the first attempt for 141, 13 attempts given up for 17; and a rising body that its carry lifts clear of the floor for a moment is no longer taken for one held up (decision 182, `getup.held_up_carry`): 146 at the first attempt, 8 given up. **Built at 0, measured:** the carry eased while it holds the body in the air (`getup.lift_cap_share`: at 0.9 lifts in 8 get-ups of 150 for 30, the stand the same; a film for the owner, R7's question), the roll's pose made smaller (a film for the owner), L4's half while getting up (`getup.hit_frees_part`: a head struck rising goes 8 to 9 cm for 3, a standing one's 18; the suite passes with it, on the film the give is hard to see), `reactions.rising_flinch`, `fall.catch_thing` (a hand on the tabletop), `fall.catch_surface` and `getup.start_order_roll` (not reached or no gain), `fall.far_arm_forward` (worse). **Not done:** the carry still lifts the whole body clear of the floor for a moment in 30 of 150 get-ups, out of the crouch (R7's budget, the owner's question); both hands before the trunk to a side at 200 N·s; the elbows of the shove forward straighter than the owner's 80 to 120 degrees. The suite 301 of 302, every table holds (the push matrix 160 of 160, the knockdowns 8 of 8, the stand on three seeds 150 of 150 and 147 at the first attempt, on six seeds 294 of 300 at the first attempt for 279 before the window, the pulls 93 of 93; the pressed and the held stands no worse than without the window; the stand with a viewer 113 at the first attempt for 117, the gathering's longer start), C25 402 N·m; baseline `w7_final`. The window's code read four times by someone who did not write it, and decisions 181 and 182 once more. With the perception on, the owner's 29 headset recordings give 127 false alarms of 341 threats (C12): the perception stays session-only.

**The owner's answers to the seventh window's films, 1 December 2026 (decisions 183 to 191; https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX)**, each change a commit and a baseline of its own. **Taken:** L5 (films 1 to 10: the falls onto the hands, the falls backward as they were, the body that braces on a wall), L6 (13 to 16: the gathering, no roll near the back or the front), decisions 181 and 182 (17 to 20), and three things that were at 0, now on: the carry eased while it holds the whole body in the air (`getup.lift_cap_share` 0.9, decision 188), a part struck while the body gets up freed of the carry's pull (`getup.hit_frees_part` 1, 190: L4's half while getting up), a catching hand aimed at the tabletop or the wall (`fall.catch_thing` 1, 191). **Not taken, turned back:** FR-63's get-up from the table, both ways (decisions 178 and 180; 185: "as if it pushed off the table with its body"; it has to lean on the tabletop with its hands), and L7's guard with both forearms (176; 187: "it reaches its fingers forward"; a guard graded by the threat's distance is wanted, ready near the chest at about 50 cm, the forearms before the face with loose half-closed hands when near); the code of both stays at 0 and the scenarios that reach it switch it on for themselves. **Not switched on:** the roll's smaller pose (189: the roll's first seconds, the left leg and arm stretched forward and a jerk, read as a doll's). **Open from the answers:** a quick swing of an arm while the body regains its balance after a blow toward a wall (184); a sway after standing by the chair, and knees and a foot that move in a body only to stand after a get-up (186); the table's get-up with the hands on the tabletop (185); the graded guard (187); the roll's start (189). The suite 301 of 302, every table holds (the push matrix 160 of 160, the knockdowns 8 of 8, the stand on three seeds 148 of 150 and 141 at the first attempt, on seeds 4 to 6 150 of 150 and 140, the pulls 93 of 93; held by one hand 149 of 150, pressed by 300 N 148 of 150), C25 400 N·m; baseline `d191_thing`. R7's own question, the get-up's budget of authority, is put to the owner apart. Next was L8, the owner's session in the headset (decisions 193 to 196).

**L8, the owner's session in the headset, 1 December 2026, and what it asked (decisions 193 to 196)**: seven takes at 89.9 frames a second, the table not in the scene; "on the whole all is ok but the get-ups": 12 of the session's 16 get-ups began with a roll that jerked. **On since then:** every roll onto the back by a staged roll (`getup.roll_staged` 1, `roll_way` 2, `roll_s` 4.5; decision 195): the target first where the body lies, the limbs to their supports with the trunk held, then the trunk over them, 2.5 s for 0.6 to 0.8 and without the jerk at its start (the roll onto the front the owner did not take stays in the code at 0); the get-up 1.5 times slower (`getup.rate` 0.5, decision 196). The suite 301 of 302, every table passes (the stand 149 of 150, 142 at the first attempt), C25 388 N·m, C21 6.4 s; baseline `d196_rate`. **Worse, for the owner:** held by one hand 134 of 150 end standing for 149, pressed 122 stood while pressed for 138 (the head runs into the stand's still hand during the slower rise, taken for a hit). **Open, in the owner's order (decisions 198 to 204):** the staged roll's knocked head (198), a slow get-up's head run into a still hand (199), the arm's swing at a wall (184, 200), the sway and moving knees after standing (186, 201), the table's get-up with the hands (185, 202), the graded guard (187, 203), the breath of a body slumped sitting (204).

**The get-up's first second (decision 197, 1 December 2026)**: the twitch of decision 193 was two things, each found by switching one thing at a time (`docs/testing.md`, "L8: the get-up's first-second twitch"): the gathering itself, whose thigh turned 94 degrees about its length with the knee bent and swung both legs up and back (the centre of mass 13.1, 14.3, 12.7 cm), and muscles that came up from nothing and let the body go limp for a fifth of a second. **On since the owner's yes:** the knees before the thighs (`getup.start_knees_first`) and the trunk and legs damped from the first frame (`getup.ease_damping_floor`): 13.1 to 13.4 cm, 0.2 J for 1.3 in the first 0.3 s. The suite 301 of 302, every table passes, C25 388 N·m; held by one hand 136 (134), pressed 121 stood while pressed (122); baseline `d197_twitch`. **Open from it:** a staged roll that knocks the head on the floor (`room_movable_fall_gets_up`: six rolls given up so, 10 to 14 N·s).

**The head knocked as it rolls, and a hit judged by speed (decisions 198, 199, 205 and 206, 1 December 2026)**: measured, the staged roll's knock was no floor (the static world never counts as a hit): in `room_movable_fall_gets_up` the upturned table rests on the head, and on the stands no roll is given up by the head (0 of 144); decision 198 closed with no code and its case taken into 199 (decision 205). On since the owner's yes to two film pairs: a hit is judged by the speed of what comes at the body (`reactions.hit_by_speed` 1; none at 0.5 m/s or slower, all from 1.0; one contact keeps the share it began with for the flinch's window, so a fist that lands is still a hit): a body that runs into a still hand or a thing that rests on it is pressed and does not cover itself or give its attempt up. Held by one hand 147 of 150 end standing (136), no attempt given up to cover (22); `room_movable_fall_gets_up` stands at 13.7 s (44.7). The suite 301 of 302, every table passes, C25 388 N·m; pressed by 300 N as before (121 stood while pressed: the press is a scripted force, and decision 196's cost there is the slower rate's). Baseline `d199_on`.

**The arm's swing after a blow toward a wall (decisions 184, 200 and 207, 1 December 2026)**: measured frame by frame, the swing was the far arm's catch begun after the step had caught the body (the run's way turned as the near arm braced on the wall; up and back down at 15 rad/s). On since the owner's yes to two film pairs: while the body still stands on its legs, a catch begins only while the sign of the fall holds (`fall.ready_catch_sign` 1); the brace on the wall is as it was. Two scenarios moved, every table passes with the same outcomes, C25 388 N·m; baseline `d200_on`.

**After standing (decisions 186, 201 and 208, 1 December 2026)**: looked into, the two things were a gathering step after nearly every get-up (the clips end some 28 cm from the body's stance) and, by the chair, a glide over a foot still in the air; each was given a switch (`getup.keep_risen_stance_cm`, `balance.glide_loaded_soles`) and turned down by the owner on its film: the gathering step looks better than a body left standing with its legs apart, and the one-foot film showed a get-up of settings already turned down ("a wooden body"). Both at 0; nothing changed. **Decision 202 done, on by the owner's yes (decision 213, 1 December 2026, evening; baseline `d213_on`; `docs/testing.md`, "Decision 202" to "Decision 213"):** a body bent over the tabletop gets up leaning on it: a palm laid flat on the tabletop ahead of the shoulder (a hand that hung below the edge brought out to its side and over), the push by the arms in parts from the bottom up, the back foot stepped under the body and set down flat, the clip's crouching part at its own pace (`getup.table_palms`, `table_legs`, `table_step` 1). On the 48 table falls 47 stand at the first attempt for 38, all nine bodies over the edge, each with a palm flat on the tabletop. On the way the owner turned down the palms alone (209: it fell off the table, wrists on the corner), wrists instead of palms and knees bent too long (210), a rise "like a missile raised on its launcher" (211) and wooden legs (212). Every table holds; held by one hand 147 of 150, pressed 148 and 121, C25 388 N·m; the suite 302 of 303. **Decision 203 on by the owner's yes to its two films (decisions 214, 215; baseline `d215_on`), 1 December 2026, evening; `docs/testing.md`, "Decision 203"):** a guard graded by the nearest fist's distance, both hands ready before the chest from 80 to 50 cm and before the face from 35 to 18 cm, the fingers loosely half closed (`perception.guard_graded`, in a session with `-Perception`); three scenarios of its own; every table as before. Left: the owner's look in the headset and whether the perception goes on there by default. **Decision 204 on by the owner's yes (217)** (the breath of a body that sits slumped against the chair or a wall: `behaviour.breath_sit`, the shoulders and the head carry it; still 2.0 s for 6.9; `docs/testing.md`, "Decision 204"); baseline `d217_on`; pressed by 300 N on seeds 1 to 3 146 of 150 for 148, one fall by the table.

**The eighth window, 1 to 2 December 2026 (night), under the owner's delegation (decision 219; `docs/recon/window8_plan.md`; [the figures](testing.md#the-eighth-window-r4-the-soft-body-1-to-2-december-from-2140-the-owner-away-decision-219-docsreconwindow8_planmd); the films: https://claude.ai/artifact/QMwwDRYSPpfTc1JzwHA264)**: R4, the soft body, worked through piece by piece. **On:** a kick at the leg from outside no longer turns the stance thigh's target over (`balance.leg_anatomic_hinge` 1, decision 222, amended after the independent reading: 586 to 636 N·m and 168 to 171 degrees in a frame for at most 354 N·m; every table the baseline's, figure for figure); the desktop's slap (Z) and push (X) (decision 225). Baseline `w8_review`. **Built and at 0, with why:** a person's relaxed arms, wrist and neck while upright (`tone.relaxed_joints.*`, decision 220: no film shows it, twelve edge scenarios flip); with a real braced level as one `-Tune` for the owner's hand in the headset, the forearm giving 10.4 cm to 20 N relaxed and 4.8 braced (decision 227, C6 for the forearm); a body led by a pull (`balance.led_*`, C29, decision 221: the step drops the world's hold and it still falls); the upright assist from the legs (`assist.internal_share`, `assist.internal_hips`, decision 226: half of it keeps the push table and the knockdowns with 13 edges flipped; all of it fells the body, because a sole answers some 90 N·m where the stagger's hold gives up to 150 and today's steps are placed for a body held upright: the next part of R4, steps that catch a body nobody holds up); the sweep of a loaded lower leg (FR-46): by the kick's sum (`reactions.sweep_fell_from_ns`, decision 224: the sum does not tell weak from strong) and by the kick's speed (`reactions.sweep_fell_from_mps`, decision 228: at 5 m/s the kicks from a side at 2 and 4 m/s stand or step and those at 7 and 10 m/s fell; a threshold is what decision 43 turned down, so the owner chooses on the film); near hands not anticipated as blows (`perception.anticipate_near`, decision 223: C12 on the owner's takes, 42 of 53 anticipations false). **New tool:** the sweep table of C30 (`Tools\kick-table.ps1`): of 32 kicks at the shin and the knee at 2 to 10 m/s 6 fell (from behind; the shin from outside at 7 m/s), none from the front or inside; at the ankle one fall, which gains 65.6 J (40 allowed: the catching arms thrown up after a deep lunge, for the falls' part). **What the stagger's hold is for, measured after that** (at 0, every hash of `w8_final`): without it 6 blows of 30 N·s and 31 of 80 fall in the push matrix (0 and 14 with it; at 75 N·m every outcome at 30 and 80 N·s as at 150, at 200 N·s 2 step it off for 7), while the stand of 150 falls ends standing without it as with it; the trunk swings back over the hips and the feet go wide (the page's last film). Nothing tried stands in for it: legs stiffer or damped, quicker and longer steps, the pelvis righted and damped by the standing hips (`balance.upright_*`), the follow held back (`balance.follow_wait_tilt_deg_per_s`), the hips' parallelogram (`balance.lean_hips_level`), the capture point of a turning body (`balance.capture_spin_per_s`), the hold only after a hit (`assist.stagger_hold_after_hit_s`, worse than none); together they take 4 of the 6 falls at 30 N·s and 2 of the 31 at 80. And underneath it: without the hold the body cannot take its own step of half a metre with no blow at all (the lunge table, `docs/recon/w8/lunges.py`: 7 and 6 of 8 fall at 50 and 58 cm, none with it; steps of 20 cm stand), so R4's next piece begins with the long step (`docs/active-ragdoll.md`, R4, "The next piece"). Also measured: M4 part 4's stick swung by a turning hand to 12 m/s at its end (no tunnelling; the sum does not grow with the speed), the pull table on R4's kit (C28's lead as today's). **The owner's:** which kicks at a leg fell (decision 43), the softness felt by hand, the perception in the headset by default, and R4's next part (the long step, then steps that catch a blow of 80 N·s with no hold, then the hold taken away; decision 229; a step's foot lifted only once the centre of mass is over the stance foot, `balance.lift_by_com`, at 0, catches no more long steps). **On 2 December 2026 (morning) the owner went through the page** (decisions 230 to 237): the knee's hinge kept; the sweep by the kick's speed **on** (`reactions.sweep_fell_from_mps` 5, decision 231: a kick from a side at a loaded lower leg at 5 m/s or faster fells, slower ones stumble; decision 43 replaced for it; baseline `d231_sweep`); the relaxed arms and neck and the body led by a pull said yes to, to go on once the scenarios they flip are put right (232, 233); the head wobbles in today's step (234: built at 0, `reactions.head_steady_damping`); and **R4's way changed (237): the hold stays**, a lasting part of the body, and R4 works on what the eye sees (the swing that lands where it was aimed, the head, the soft arms and neck, the led body), then on steps from recorded motion. **The head held steady, on by the owner's yes** (decision 238: the neck damped four times more while upright, calm and not struck within a second, `reactions.head_steady_damping` 4; the side step's head path 90 to 50 degrees; three punch scenarios moved off their edges first); the suite 309 of 310, baseline `d238_on`. **A punch at the head knocks down by the fist's speed, on by the owner's yes** (decisions 239 and 240: `reactions.knockdown_head_from_mps` 8, the fist at the head at 8 m/s or faster; the rule by the sum stays; two moderate punches at the face moved to 7 m/s first); the suite 309 of 310, baseline `d240_on`.

**R4 by recorded motion, 2 and 3 December 2026 (decisions 241 to 248 and 266)**: the asked long step with the pelvis carried after the foot was built at 0 and turned down by the owner (241, 242: "the step is very crooked and unnatural"; `balance.asked_step_carry` stays 0). The owner then chose steps from recorded motion (243): a standing body led through the sample's walking clips by the get-up's carry (a scenario's `clip_pose` event with `"lead"`), the body simulated throughout; a firm lead, with a standing body's own budget of authority for it and a contact taking it away (245); after two noes on the look (244, 246) the near-exact lead (247), and a slow, a normal and a fast walk and a run led to the sample's clips with the trunk more upright were said yes to (248: "it looks natural"; `docs/recon/r4/clip_speeds.py`). Nothing of it is on in the files: each scenario sets the lead by its own console events. **A hit or a shove during a walk gives the body to physics at once (3 December): on by the owner's yes, decision 266** (`balance.clip_lead_yield` 1 with `balance.clip_lead_assist_off` 1, baseline `r4_yield_on`: a hit of 20 N·s or more in one contact ends the lead in that tick, a lighter one is answered within the walk; `balance.clip_lead_assist_off`; the world's help while led its own row of every run's authority; three scenarios, `walk_hit_chest`, `run_push_back`, `walk_slow_slap`; [the figures](testing.md#r4-a-hit-or-a-shove-during-a-led-walk-gives-the-body-to-physics-3-december-2026-from-0932); the film, https://claude.ai/artifact/AuyjusE85nJVuuKy424qUZ). **Steps every way from either foot (3 December), their look taken by the owner but the struck one (decision 267; nothing on in the files, each scenario sets its lead)**: a standing body led through the sample's starts and stops left, right, back and on the four diagonals from either foot, and a step struck during it (15 scenarios, `step_clip_*`; `docs/recon/r4/clip_steps.py`); a clip turned by the body's facing, laid by its pelvis and the legs above a held foot led with it, three values at 0 that the scenarios set (`balance.clip_lead_lay_facing`, `clip_lead_lay_pelvis`, `clip_lead_legs_own`); [the figures](testing.md#r4-steps-every-way-from-either-foot-led-through-the-samples-starts-and-stops-3-december-2026-from-1035); the film, https://claude.ai/artifact/QMm1wy7dGWdWxPt2yMLFZ8. **A stumble after a shove (3 December), built at 0 and turned back by the owner (decision 268: "as if he breaks off the fall and runs on")**: a run shoved from behind leads itself again, 0.1 s after the shove drops its lead, through the sample's recorded stumble (the landing of a forward jump) and the run's stop, part by part, and stands where today it dives onto its hands (`balance.clip_stumble`; `run_push_back_stumbles`, `run_stumble_struck`; [the figures](testing.md#r4-a-stumble-after-a-shove-led-again-by-the-body-itself-through-a-recorded-stumble-3-december-2026-from-1115)); the sample has no recorded stumble from the front or a side, nor at a walk's pace; the film, https://claude.ai/artifact/2j6N3Hq6xTfpb9Vy4jDP3v. The struck step made again after 267, at 0 and turned back by the owner (decision 269: unsteady, the head tipping over; the steps after a hit mid-step chase the body's own speed, [the figures](testing.md#r4-after-decision-269-the-struck-step-unsteady-3-december-2026-from-1210)): for 0.3 s after a lead's drop the capture point outside the support is no sign of a fall (`balance.clip_lead_drop_ready_s`), so the arm does not reach for a floor it never meets ([the figures](testing.md#r4-after-the-owners-answers-267-and-268-the-struck-step-made-again-3-december-2026-from-1152); the film, https://claude.ai/artifact/QjSHsPtkedh38evEr59B6Z). Steps for a moving body (decision 270), at 0 and waiting for the owner's look: for 2 s after a lead's drop only the steps balance needs (`balance.clip_lead_drop_needed_s`), with the calm (`clip_lead_drop_calm_s`) and no fall's sign (`clip_lead_drop_ready_s`): over ten struck steps 2.3 steps a run instead of 4.8, no fall ([the figures](testing.md#r4-decision-270-steps-for-a-moving-body-3-december-2026-from-1230); the film, https://claude.ai/artifact/L7c6YhoYnv6h9uoSBUxUoh). The owner's look (decision 271): the walk and the run taken, the struck step still a little unsteady, the far film bald (the haircut now drawn at every distance). The stance closed sooner after a drop (`balance.clip_lead_drop_regroup_wait_s` 0.25 and `clip_lead_drop_regroup_max_cm` 32), at 0 and waiting for the owner's look: no fall over the ten, four of them standing sooner ([the figures](testing.md#r4-after-decision-271-the-hair-at-every-distance-and-the-struck-steps-last-unsteadiness-3-december-2026-from-1245); the film, https://claude.ai/artifact/GnpR2hzFtwS9Zs1EZ4To1a). The owner: still pulled back (decision 272); the broken step finished on the muscles alone fell, tried and taken back (273). **The broken step finished by the lead's pull weakened by the hit, through the recorded stop chained after it: on by the owner's yes, decision 275** (274: `balance.clip_lead_finish`, `clip_lead_finish_to_stop`, with the five values of 269 to 271; baseline `r4_finish_on`; decision 266's one exception, a hit in the middle of a led step): over the ten struck steps the trunk leans back 4.4 degrees against 13.5, 1.0 step a run, no fall ([the figures](testing.md#r4-decision-274-the-broken-step-finished-by-the-lead-weakened-by-the-hit-3-december-2026-from-1350); the film, https://claude.ai/artifact/Y9cx3GSVoXtW2A9XLfogCC).

**The new head, 2 December 2026 (evening)**: the freelancer's face on the MetaHuman, the copy `SandboxNPC70W` with hair brows and the wardrobe's silver hair (`Hair_S_HairLoss`), in every scenario by the owner's yes on its films (`docs/recon/head/switch.py`; `docs/testing.md`, "Head replacement"): every scenario's bodies hash as before, the bones hash moved with the face's mesh; the suite 310 of 311, baseline `head_switch`. `SANDBOX_NPC=SandboxNPC70 SANDBOX_PHYSICS_ASSET=PA_SandboxNPC` shows the face before. **The head against four photos of the person, 5 December 2026**: the skull, the profile, the ears and the face's proportions measured and found to agree; a list of nineteen differences given to the owner (the hair, the brows, the eyes' redness, the soft tissue of the lower face, the skin's tone), and by his word the hair first, one change at a time on sheets of photo, before and after: the sides and the back are taken (decision 396: the sides about 4 cm and combed back and down, the hair to the top of the ear, a raised, rounded, thinned edge over the neck), and the colour (decision 397: an ashen sand at the back, nearly white strands mixed with darker ones at the temples), and the part (decision 398: a straight line 6.3 cm from the middle, the strands straight across), and the top's cover (decision 399: the top's strands twice as long, close to the skin, darker than the temples), and the front line with the temples (decision 400: dense up to the photos' lines): the hair's five steps are done. Since 21:47 that day the rest of the list is worked on under the owner's delegation for eight hours (decision 401), each change a row of `docs/decisions.md` that waits for his look: the brows thicker downward and looser (402), the eyes' colour (403), the skin's colour by place (404), the forehead's lines as the photos have them (405), the lower face's skin and the lips' colour (406), the hollows under the jaw filled and the neck's cords made even (407), the ears' colour (408).

**Audit 9, 3 December 2026 (night)**: the architecture, the code and the documents audited and put right under the owner's delegation with not one bit of behaviour changed: every run's bodies and bones hashes, every tool's verdict and the tables' figures as at `18a241d` (`Tools\bench.ps1 -Hashes -Against audit_before`; the one rendered run whose bones hash moves with the build and between runs (the renderer's level of detail) is in `docs/pitfalls.md`, measuring). Copies in the controller written once, latent bugs (one that R4's chained leads reach: a pointer into the map of clips kept across a read of a clip, with every hash the same), the tools' error paths and traps of Windows PowerShell 5.1, and the documents held against the code; at its close every run of every tool gave the same hashes, 1951 of 1951 (`audit_final`), and the bootstrap 16 of 16; after it every other document held against the code, five unit tests and three scenarios that could pass over a defect made able to fail, and two tools' verdicts that passed over a failure put right, the same hashes again (`audit_final4`); what waits for the owner is in [the report](recon/audit9/report.md), section 4.

**Audit 9's rows for the owner, decided by Claude under the owner's delegation, 3 December 2026 (morning; decisions 249 to 265,
each a row of `docs/decisions.md`, every row of [the report's section 4](recon/audit9/report.md) naming its decision)**. Behaviour
as before: every run's hashes as at `18a241d` but the one rendered run's bones hash, which a rendered run now gives the same every
time (its body's level of detail forced, decision 249; `bench.ps1 -Hashes -Against dec255`). **Changed in the tools:** a
`known_failure` excused only for the checks its file names (`known_failure_checks`), a whole-set limit that measured nothing a
failure, a baseline's or a bench's name in use refused without `-Force` (250, 251); 70 bounds of 41 scenarios brought to twice
what is measured (252); the scorecard's C3 with its joint's scale, 2.51 (253); the friction tool on `stand_npc.json`'s body (260);
**the suite's smoke tier, `suite.ps1 -Tier smoke`**, 27 scenarios in 7 s on a warm pool, the inner loop's check (SP-11, 262); a
session opened on a scenario lays the body down and perceives as its run does (259); the MetaHuman pipeline asks before it clears
and fails when a step made nothing (264). **In the code, every hash kept:** A42's table push set outside the blend (254), B14's
kick settle kept at a take (255), A41's landed sole shifted with its support (258), the bare constants named (261). **Kept as
they are, or left to the work they belong to:** decision 238's damping, with the kick table's `kick_28_back_40` and the pull
table's pull of the left upper arm forward at 1 m/s failing as known, R4's and the falls' (257); F3, A5, the event guard and the rest (256);
A47 (b) (265); SP-10 not done, SP-5's rest, SP-7, SP-8 and SP-12 after R4 (263).

**The body and the runs:** the MetaHuman `SandboxNPC70W`, a man of about 70, 168 cm (FR-66's body since 30 November, decision 160; the freelancer's face since 2 December); 19 bodies and 18 joints (the head its own body), 80 kg; muscles through Physics Control; capture-point balance with recovery steps, a step chosen by a blow into the upper trunk and the other foot's follow (L2); the led get-up, chosen by the matcher, a roll first from a side, fitted to the floor; R10's fear, staying down, covers and commands. The player's side has two hands, a kicking foot on the desktop, and in the headset a body (the effector `body`) that moves by the sticks, the visible hands of the XR mannequin and a kicking foot sent by Y. The suite is 314 scenarios, 313 of 314 with `grab_pull_along_wrist` failing on purpose until R4 (315 files: `stand_npc_10min` runs only with `-Long`); the latest baseline `r4_yield_on` (each earlier baseline, with what moved in it, is in `docs/testing.md` beside the change that made it); 69 unit tests; the bootstrap 16 of 16 steps in 171 s on 29 November and in 201 s on 3 December (the documents' check, `Tools\check-links.ps1`, the sixteenth since the audit). The owner's three sessions in the headset on the fifth window's set, 29 November morning ([the figures](testing.md#the-session-in-the-headset-of-29-november-morning-1002-to-1009-seven-recordings-in-savedrecordingsvr_29nov-_2-to-_7)): both controllers tracked throughout at 89.9 frames a second; X refused by a standing body, then by a body getting up: a refused command is now felt as two pulses, and decision 94 takes `give_hand` from the floor at any moment.

## Key decisions

| Area | Choice | Why | Rejected |
| --- | --- | --- | --- |
| Engine | UE 5.8.4, Launcher build | Latest stable; Physics Control is production-ready in it; described as the last planned UE5 major | 5.9 Preview (lightly tested, final in 2027); source build (160 GB or more, not needed) |
| Physics | Chaos world simulation with `UPhysicsControlComponent` | Two-way collision with room, props and hands; Chaos Visual Debugger; Epic's maintained path | Rigid Body anim node (one-way world collision); Jolt, MuJoCo and Box3D plugins (a second physics world with no skeletal or VR story) |
| Body control | Joint drives, weak world-space assist, capture-point state machine. Since 26 November 2026 also a capped, measured authority of a whole-body reference, with budgets (`docs/active-ragdoll.md`) | What shipped games converge on; buildable and tunable by a small team | Learned controllers (no training path inside UE, days of training; R8 measures this again as a spike); full procedural walking balance |
| Timing | Synchronous physics, fixed 90 Hz with 2 substeps | No interpolation latency between hands and picture | Async physics (kept as fallback) |
| Rendering | Deferred, baked lighting, TAA at 85% headset render scale; DLSS to be evaluated in M5 | Best fidelity per millisecond for a static room | Lumen in VR (desktop tier only); forward renderer (kept as fallback) |
| Character | MetaHuman, Optimized assembly, hair cards | Highest fidelity; scriptable assembly; free at this scale | Character Creator 5 (kept as fallback) |
| XR | Built-in OpenXR plugin, no vendor SDK | One code path for every PCVR headset | Meta XR plugin (not needed on PC); SteamVR plugin (removed from the engine) |
| Player contact | Force-capped dynamic effectors | Correct momentum transfer; same model in desktop, VR and tests | Kinematic hands (infinite mass) |
| Authoring | Text specs plus a generator commandlet; native animation instance | Agents edit text and regenerate; nothing depends on editor clicks | Blueprint and Animation Blueprint logic; third-party MCP servers |
| Testing | JSON scenarios, headless, fixed step, JSON metrics | Fast, repeatable, readable by agents | Functional tests placed in binary maps; Gauntlet (built for device farms) |

## Product requirements

The product is one room, one NPC and one player; it succeeds when the NPC's body reacts to contact the way a person's would, in both desktop and VR, and when an AI agent can prove that from the command line.

### Goals

- **Believable body.** Every reaction comes from simulation: contact forces, joint limits, muscle-like drives and balance. Canned hit animations are not the mechanism.
- **One simulation, two front ends.** Desktop and VR drive the same physical hands and the same NPC code. Only the source of the hand targets differs.
- **Agent-operable.** Build, asset generation, tuning, testing and packaging all run from CLI with machine-readable results.
- **Measurable.** Physical behaviour is covered by reproducible scenarios with numeric pass criteria, so tuning is a search rather than a judgement call.
- **Photoreal at 90 FPS.** High-fidelity character, materials and lighting inside an 11.1 ms stereo frame.

### Non-goals for the prototype

- Combat design, health, scoring, progression or NPC behaviour beyond standing, reacting, recovering, the actions of FR-19 to FR-21, the protection and the commands of FR-48 to FR-55 (since 27 November 2026), and the living reactions of FR-56 to FR-64 (since 29 November 2026).
- NPC locomotion beyond balance-recovery steps and what FR-19 to FR-21 need (until 24 November 2026: balance-recovery steps only).
- Wounds, blood, dismemberment or bone breakage.
- Multiplayer, save games, menus beyond a debug panel.
- Standalone headset builds (Quest native) or consoles.

### Interaction verbs

| Verb | Desktop input | VR input | Expected physical outcome |
| --- | --- | --- | --- |
| Slap | Aim, tap light-strike key | Open hand swung into the body | Head or limb deflects, torso sways, NPC stays standing |
| Punch | Aim, click; hold to wind up | Fist swung into the body | Local recoil propagates to torso; stagger or step above a threshold |
| Kick | Aim, kick key | Scripted leg strike aimed by gaze or controller | Large impulse low on the body; leg buckles or NPC falls |
| Push | Hold push key with hand on body | Hands pressed against the body | Sustained force; lean, recovery step, then fall |
| Grab | Hold grab on a body part | Grip on a body part | Constraint at contact point; part follows hand up to a force cap |
| Drag | Move while grabbing | Move or pull while gripping | Body follows; standing NPC stumbles, fallen NPC slides with friction |
| Knock down | Any of the above at high energy | Same | Loss of balance, protective fall, rest, get-up |
| Hold an object | Hold grab on an object; the strike and push keys then use it; release to drop or throw | Grip on an object with one or two hands; release to drop or throw | The object follows the hand up to a force and torque cap; a strike, push or throw with it acts by its own mass and speed |
| Yank an arm (FR-44) | Grab a forearm or a wrist and move fast | Grip a forearm and jerk the controller | The arm gives toward the pull and the body follows it; fast or hard enough, it goes down |
| Pull along (FR-45) | Grab an arm and move | Grip an arm and pull or walk | The body leans toward the pull and its feet catch up in steps |
| Kick a leg (FR-46) | Aim at a leg, kick key | A button (no foot is tracked) | A weak kick: it stumbles and stays up; a medium or strong one fells it |
| Lift and throw (FR-47) | Grab with both hands, raise, swing, let go | Both grips, raise, swing, open the grips | It rises slowly, the effort shown by the hands' lag and the controllers' vibration; it flies, staggers or falls the way of the swing |
| Stand over (FR-48 to FR-50) | Bring the hands and the camera to a fallen body | Walk up to it | While it is afraid of the player (decision 41), it stays down and covers itself, or gives its get-up up; it gets up once the player has stepped away or its fear has faded |
| Command (FR-51, FR-52) | A key (listed on the screen), or `Sandbox.Command <name>` | The controllers' face buttons (decision 42) | Get up, give a hand, stop; jump, sit down, stand up, come here (M4b); done, or refused with its reason |
| Press the head down, kick the chair, push the table (FR-53) | Grab and push; kick; grab the table and push | The same | A seated body's head held on the table while it struggles; the body falls on its backside or back; it goes over with its chair |

### Functional requirements

| ID | Requirement | Priority |
| --- | --- | --- |
| FR-1 | NPC stands under full simulation, tracking an idle animation, with no drift or jitter for 10 minutes | Must |
| FR-2 | Contact anywhere on the body produces a reaction scaled by impulse that propagates through the joints | Must |
| FR-3 | Balance: small pushes absorbed by sway, medium pushes by a recovery step, large pushes cause a fall | Must |
| FR-4 | Falls show protective reflexes (arms brace, head tucks), no self-penetration, and come to rest | Must |
| FR-5 | NPC gets up from prone, supine or side rest poses and returns to idle; a body that is hit, pushed or held while it gets up answers as at any other time (FR-18) | Must |
| FR-6 | Any body part can be grabbed with one or two hands, pulled, lifted within a force cap, and dragged | Must |
| FR-7 | NPC collides with walls, floor, furniture and loose props | Must |
| FR-8 | Desktop and VR share one pawn, one hand model and one NPC; the build runs flat with no headset attached | Must |
| FR-9 | Desktop test tools: free camera, pause, single-step, slow motion, NPC reset, calibrated impulse tool, drag handle | Must |
| FR-10 | VR: OpenXR tracked controllers drive physical hands; smooth locomotion and snap turn | Must |
| FR-11 | All physical parameters live in a text file, hot-reload at runtime and can be overridden from console or CLI | Must |
| FR-12 | Text-defined scenarios run headless from CLI and write JSON metrics plus an exit code | Must |
| FR-13 | Debug overlays: centre of mass, support polygon, joint drive targets, contacts, controller state | Must |
| FR-14 | Physics recording and screenshot or video capture can be triggered from CLI | Must |
| FR-15 | Impact audio and VR haptics scaled by impulse | Should |
| FR-16 | Soft-tissue secondary motion on face and torso under impact | Should |
| FR-17 | Skin flush at impact sites driven by a material mask | Could |
| FR-18 | The body can be interacted with at every moment and in every state, getting up included: it is always a simulated body that feels a hit, a push and a grab and answers them. No state makes it kinematic or deaf to contact (owner, 24 November 2026) | Must |
| FR-19 | The NPC gets up from the floor, walks to a chair around the furniture and sits down on it (owner, 24 November 2026) | Must |
| FR-20 | The NPC picks a fallen chair up, sets it on its legs and sits down on it (owner, 24 November 2026) | Must |
| FR-21 | An NPC that ends up under the table gets out: it crawls out or overturns the table (owner, 24 November 2026) | Must |
| FR-22 | The player takes a blunt object with one or two hands, holds it, strikes and pushes the NPC with it, throws it and puts it down (owner, 24 November 2026) | Must |
| FR-23 | Simple facial expressions by impulse and body state: eyes shut, pain, fright, calm, and blinking (owner, 24 November 2026). Widened on 4 December 2026 (decision 304) to the face's own track, [`docs/face.md`](face.md): the lids put right first, then six expressions after the owner's photos, the eyes and the face by the body's state | Should |
| FR-24 to FR-32 | The natural body: measured naturalness, joints that carry the weight, tone, timing, perception, the fall, the floor, the head and fingers, variation (25 November 2026; `docs/natural-body.md`) | Must and Should, there |
| FR-33 to FR-41 | The second architecture: authority, the get-up at the recording's pace, motion picked by the body's state, the fall as the references drive it, a soft upright body, reactions, authority down, behaviours as classes, a video for every part (26 November 2026; `docs/active-ragdoll.md`) | Must and Should, there |
| FR-42 | In VR the player moves around the room with the stick of the RIGHT controller (owner, 26 November 2026, in these words). It makes FR-10's "smooth locomotion" concrete. Decided the same day (`docs/active-ragdoll.md`, decision 24): the right stick moves smoothly in every direction relative to the head, up to 1.4 m/s by its tilt; the left stick turns by snaps of 30 degrees; no darkening of the view's edges (a tuning value); the player's body a capsule with a capped force that does not pass through the NPC or the furniture; built now, before R2. **Built on 26 November 2026** (decisions 25 to 28: the head may go in and the view darkens; the snap turns about the head; the desktop keeps its free camera; the body is 10 kg) | Must |
| FR-43 | It must also be possible to pull the ragdoll by its arms, and the arms must respond and reach toward the pull; there must also be an option in which the ragdoll pulls them toward itself; in short, full interaction (owner, 26 November 2026, in these words, after "dragged by the ankles while it gets up"). Decided the same day (`docs/active-ragdoll.md`, decision 19): two answers of a held arm, yielding (it reaches after the hand) and pulling it in (the body draws it toward itself), chosen by the body's state, with a tuning value that forces either; built in R2 for a body getting up, R5 standing, R6 lying | Must |
| FR-44 | The ragdoll stands. It must be possible to take it by the arm and jerk the arm (done fast or hard, it can be thrown to the ground), and the arm is not wooden but stretches in the right direction, and the body after it (owner, 27 November 2026, in these words). The grab exists; the arm's give is R4's soft arm and R5's answer to a hold (decision 19, which this narrows for a standing body: decision 48); C28 and the pull table (`docs/active-ragdoll.md`, section 8) | Must |
| FR-45 | It must be possible to take it by the arm and pull, and its body must stretch toward where it is pulled, and the legs must follow the body naturally (usually the legs quickly catch up with the body so as not to lose balance) (owner, 27 November 2026, in these words). Today a pull is felt as a held push (`reactions.hold_felt`) and 57 of the grab's 93 pulls step; the lean and the steps at a person's delays are R4's and R5's (decision 48); C29 | Must |
| FR-46 | It must be possible to strike its leg with one's own foot and knock it off its feet (at a weak kick it loses balance but recovers without falling, at a medium or strong kick it falls) (owner, 27 November 2026, in these words). The kick exists on the desktop (the F key) and in the headset by the left controller's Y (M4's part 5, decision 84); the outcome is the mechanics', laid beside a table the owner sets (decision 43); C30 | Must |
| FR-47 | It must be possible to take it with two hands (works already), lift it a little (it must be felt as an effort) and throw the ragdoll by a motion of the hands (let go of the grab and a sharp motion of the hands toward the throw); and the same with a ragdoll that has fallen and is getting up (owner, 27 November 2026, in these words). With no force in the headset the effort shows as the hands' lag behind the controllers and the vibration (FR-15); two hands of 300 N do not lift its 785 N, so what two hands may lift is measured first and set after a pair of videos (decision 46); M4's rest; C31, C32 | Must |
| FR-48 | The ragdoll has fallen and tries to get up. When we come right up to it, it must not try to get up, but lie and cover the places of blows with its arms (a protective pose). If the ragdoll has begun an attempt to get up and we come up to it, it stops the attempt and takes the protective pose (owner, 27 November 2026, in these words). R10 (decision 40); C33, C34 | Must |
| FR-49 | If, while it lies or as it tries to get up, it is hit on the head, in the belly or in the chest, it covers the head, the belly or the chest. If it is hit, the attempt to get up is interrupted and the ragdoll falls again; and by the place of the hit (head, trunk, groin, legs) it takes the matching protective position (it bends and covers the places of the hit with its arms) (owner, 27 November 2026, in these words). R10; a get-up is given up from 10 N·s on the head and from 40 on the trunk, the groin and the legs, by what the struck part sums of one contact; a push of 30 N·s does not end it (decision 45); C34 | Must |
| FR-50 | If we begin to drag it by the arms or the legs, it does not try to get up; if it was trying to get up, it falls again. It may begin to push with its legs (a chance of 50%) to break free (each attempt to break free must have a chance of 50%). If the ragdoll manages to break free, it begins to get up; but if we stand close to it, it takes the protective pose and begins to get up only when we move away from it (owner, 27 November 2026, in these words). Two hands drag a lying body (one does not move it, M4's part 3). The chances are drawn from a seed that a scenario and a session set and a recording keeps, so that a run repeats; whether an attempt frees it is decided by the mechanics, the grip's own rules (decision 44); R10; C35 | Must |
| FR-51 | It is possible to hinder it from getting up with one hand. Resolve the conflict between when it can be hindered from getting up and when it takes the protective pose: most likely both behaviours are needed, for example one of them by default, but in the future, if we give it the command "get up", it begins to get up; this is important to take into account, and there may be other similar cases (owner, 27 November 2026, in these words). The hold by one hand is R2's (on since 27 November); the rule between the two is R10's choice by priority, with a default (decision 41) and the command `get_up`; the other cases and their rules are listed in `docs/active-ragdoll.md`, R10 | Must |
| FR-52 | Other commands: jump; give a hand; possibly some others (owner, 27 November 2026, in these words). A command is told to the body by the session or the run and kept in a recording, and the body answers it (done, refused and why, interrupted); `get_up`, `give_hand` and `stop` in R10; jumping and the commands that are actions (sit down, stand up from the chair, come here, step back, turn round) in M4b; a command is given by a key on the desktop, by the controllers' face buttons in the headset and by the console in any session (decision 42); C39 | Must (`give_hand`; `get_up` is FR-51's); Should (the rest) |
| FR-53 | The ragdoll sits on a chair at the table. Come up from behind and strike its head on the table, or press its head to the table and hold it; knock the chair out, and the ragdoll falls on its backside or its back; take the table and move it forward, so that the ragdoll falls together with the chair (owner, 27 November 2026, in these words). M4b, as its first step: the NPC begins seated, the seat as support (FR-19's sitting); C40 | Must |
| FR-54 | At a moderate blow to the groin or the solar plexus it bends over and covers the groin or the solar plexus with its hands. At a strong blow to the groin or the solar plexus it falls and curls into the foetal position, covering the groin or the solar plexus with its hands (owner, 27 November 2026, in these words). Doubling over exists (40 N·s into the belly, `poses.double_over`), a punch there doubles the body over and it steps (since R4's step 1, 29 November; until then it fell by the pelvis's tilt: `docs/active-ragdoll.md`, decision 11), and the groin is told apart from the belly (a pelvis struck from the front: the groin's pose and palms); moderate from 40 to 100 N·s by the body's own sum, strong from 100 (decision 43); R4, R5, R10; C38 | Must |
| FR-55 | At a moderate blow to the face (when there is no fall) it briefly takes hold of its face. If our hands or palms are close to its face, it begins to cover its face with its hands (it protects the face from a possible next blow) (owner, 27 November 2026, in these words). The guard exists behind `perception.guard` (one forearm before a fist held at the face; with `perception.guard_graded` 1 in the files the session with `-Perception` shows the graded guard of both arms instead, decision 215); R5 makes it two-handed and adds the hand to the face (since: the hand to the face after a moderate blow on, decision 89; a guard of both arms graded by the fist's distance, in that session, decision 215); a moderate blow to the face is 10 to 35 N·s by the head's sum, the knockdown from 35 (decision 43); C36, C37 | Must |
| FR-56 | The hand takes hold of the struck place. After a blow to the jaw from the right it raises its left hand, which looks unnatural: it would be more natural if it took hold of the struck place with its right palm for 2 to 3 seconds. After a blow to the back of the head it would be more natural if it took hold of the back of its head with a left or right palm. At the belly and the groin the arms cover unnaturally: it turns its elbows out and pushes them forward away from its body; it should simply bend over and take hold of the belly (the groin) with its palms, and not turn the elbows out. On the floor the hands must hold on to the body, not just be in the area of the blow at a distance from it (the trunk, the groin, the leg). After a fast hand to the face it holds its hand at a distance and does not touch the struck place: it would be far more natural if it took hold of the struck place with its palm (owner, 29 November 2026, on the films, in these words). It sharpens FR-49, FR-54 and FR-55: the palm touches, where C34, C37 and C38 asked for 10 cm; found with it, the hand is chosen after the head has swung away, so the far hand goes. Decision 98; C41 to C43; L3 | Must |
| FR-57 | It steps and gathers its stance. After a push of 30 N·s into the chest the body only leans back and recovers: it would be more natural if it made a quick step back, as if trying to keep its balance. After 80 N·s it would be more natural if it made a step back with its right foot: after such a push the body would rather step back than try to return to the position before the blow. Of a trial of the step at 30 N·s: almost, but instead of restoring the position the body had before the blow, the right foot too can make a half-step back after the left. After a push into the back a small half-step forward; after a blow to the thigh from the front a half-step back with that leg rather than standing back in the same place. After a kick under the knee the ragdoll did not restore its stance, the legs are apart: let it restore its stance with its feet. A sweep: a leg that jerks up and down, a knee that gives. A kick at the shin: a dance of the legs, and the legs left apart (owner, 29 November 2026, on the films, in these words). It changes M3's table for FR-3: a step from 30 N·s into the upper trunk (decision 96). Decisions 96, 97 and 103; C45, C46; L2 | Must |
| FR-58 | It softens a fall with its arms. Falling to a side, a real body would try to soften the fall with its arms: try to turn so as to fall on its front and on both arms. Falling forward: the palms forward to the place of the fall, the elbows at about 80 to 120 degrees. The elbows must not bend the way they did in the trial: in life one could break one's arms so. Falls backward and the fall forward from a blow are good as they are (owner, 29 November 2026, on the films, in these words). It sharpens FR-4 and FR-29; R3's catch, shown beside today's body, made no difference the owner could see, and was not switched on (L5's landing on the hands switched its catch on since, decision 174). Decision 100; C48 with C14 to C17; L5 | Must |
| FR-59 | A struck part moves, and a get-up does not start with a jerk. Struck on the head while it gets up or lies covered, the head seems not to move: it would be more natural if the head behaved as it does when the ragdoll stands; the trunk on the floor should react to a blow too. Each get-up is good, but at its start the arms bend to a right angle at chest level very abruptly, the arms and legs are spread with a jerk, as if the body were fitted to the get-up's animation, as if an animation is switched on (owner, 29 November 2026, on the films, in these words). The first is FR-18 part by part: a hit frees the struck part of the world's pull at once. Decision 101; C47, C49; L4, L6 | Must |
| FR-60 | Its protection reads as protection. The cover of the head on the floor, both hands behind the head, looks odd, as if it were doing sit-ups: in life a person does much the same, but brings the elbows as close together as possible, to protect the head as much as possible. A hand that hovers at the face: it does not look like guarding with the arm, rather as if the ragdoll reaches out its hand to greet. Knocked down by a blow to the head, it should take hold of its face with its palms and keep them there (owner, 29 November 2026, on the films, in these words). It sharpens FR-49 and FR-55. Decision 99; C43, C44, C50; L3, L7 | Must |
| FR-61 | A body that lies is not motionless: it lies well, but motionless; the breath, as on the film (owner, 29 November 2026, in these words and by the choice of one of four). It sharpens FR-30; small stirrings, settling and an answer to a light touch were not chosen. On since 29 November (decision 110); on its chest "better that the breath be more visible" (owner, 29 November, on a film), and of the pose built for it "now it shows and looks natural" (decision 111). Decisions 102, 110 and 111; C51; L1 | Must |
| FR-62 | A hard fall or a hard knock hurts, and it shows. Between "fell" and "began to get up" there is a pause: for more naturalness it should show that it hurts, or get up without that pause. After the face against a wall the more natural reaction is to take hold of the face with the hands, to show pain; after hard falls, too, pain is worth showing; sitting where it fell it looks down, and it would be more natural to look at who pushed it (owner, 29 November 2026, on the films of decision 108, in these words). It sharpens FR-56: the place the hands take hold of is also one the world struck. Decision 109; L3 for the hands, L6 for the pause | Must |
| FR-63 | It leans on furniture with its hands. Pushed sideways into the table it would be more natural if it touched the tabletop with both hands: now it is like a flexible spring that sprang back from the sideways blow against the table. Getting up by the chair, the bottom rose first and it somehow rose without the help of its hands: it would be more natural to help itself with its hands as it gets up. The chair and the table should have moved under such a blow (owner, 29 November 2026, on the films of decision 108, in these words). It sharpens FR-58: the hands go to the surface the body is falling toward, the floor or not. Decision 109; L5, L6 | Must |
| FR-64 | The knee gives. Struck hard right under the knee, a living person's leg can buckle, and one can lose one's balance and fall; struck lightly it can buckle too, with a slight loss of balance and no fall. After two blows into the chest one after the other: a step back with one foot after the first, and after the second it may fall (better decided by the blow's strength). After 20 N·s into the face a half-step back can be made (owner, 29 November 2026, on the films of decision 108, in these words). It sharpens FR-46 and FR-57. Decision 109; L2 | Must |
| FR-65 | A living, mobile hand. "I want the hand in our plan to be alive and mobile, so that the ragdoll can show gestures with its fingers and gesture while talking" (owner, 30 November 2026, in these words, when the flat hand for collisions was accepted). The flat hand of decision 129 is the hand's shape for collisions; the fingers are posed on the mesh (`FSandboxFingerRig`, N8 B) and are what moves. Placed by decision 129: finger gestures and a hand that moves while it stands (a hand placed at a point of the world, M4b's own actions) in M4b; gestures that go with speech with talking to the NPC (after M5). Decision 129 | Should |
| FR-66 | The ragdoll is a man of about 70: 168 cm tall, about 80 kg, shoulders about 44 cm wide, chest about 100 cm round, waist about 90 cm, hips about 100 cm, each within a couple of units (owner, 30 November 2026, in these words' sense). The MetaHuman, the physics asset (lengths, masses, joints, the flat hands), the poses, the clips and the tuning follow it; every figure a written claim rests on is measured again. Moving as a man of that age is not part of it yet. Decision 154 | Must |
| FR-67 | Moving as a man of about 70 in normal physical shape, not a tired one barely moving: the actions that take effort are slowed (a get-up from the floor among them), while the quick catch of balance after a push stays as it is ("even old men try to catch it fast"); the blow that fells the body is lower than today's: which blow fells it is measured first, then lowered (owner, 30 November 2026, in these words' sense). Decision 159 | Must |
| FR-68 | The ragdoll wears a green military uniform, no headwear; simple clothes without simulated cloth for now (simulated cloth in M5) (owner, 30 November 2026). Decision 159. Since 4 December 2026 the field uniform of the owner's photos: a bought outfit, its cloth painted in a four-colour pixel camouflage, blank patches, an olive T-shirt under the jacket (decision 307); the tapes on the pockets' flaps and the round patch over the pocket as in the photos, the seams' light stitches taken out (decision 311); each tape cut on its flap's cloth along the flap's seam and centred on it, the round patch over the right pocket's middle, the sleeves' panels cut square on the cloth (decisions 313 and 315) | Must |

### Non-functional requirements

| ID | Requirement | Target |
| --- | --- | --- |
| NFR-1 | PCVR frame rate on the reference machine (RTX 5080, Ryzen 7 9800X3D, 32 GB) | 90 FPS, 99th-percentile frame time at or under 11.1 ms, no reprojection during the standard interaction scenario |
| NFR-2 | Desktop frame rate at 2560×1440 | 120 FPS or better |
| NFR-3 | Reproducibility | Same build, machine and scenario give metrics within stated tolerances on every run |
| NFR-4 | Blueprint dependency | No gameplay logic in Blueprint; binary assets are imported or generated from text |
| NFR-5 | Setup | One script takes a clean clone to a running build |
| NFR-6 | Agent loop time | Incremental compile plus headless scenario suite under 5 minutes |

## Hardest problems

Balance that looks alive, and joints that stay rigid when the player hauls on them, are the two problems most likely to decide whether the prototype convinces. The list is ranked by risk to that outcome.

| # | Problem | Why it is hard | Approach | Fallback |
| --- | --- | --- | --- | --- |
| 1 | Stagger and balance without a marionette look | Enough assist to stand reads as strings; too little and the NPC topples at a touch | Three balance levels; assist confined to pelvis, chest and head; assist share tracked as a metric and driven down (since 26 November 2026 the get-up's pull from the world acts on every body, under a budget: `docs/active-ragdoll.md`) | Animated stumble steps with higher assist; accept earlier falls |
| 2 | Joint stability under grab and drag loads | Chaos joints soften and stretch under load at low step rates; a capped-force hand pulling 80 kg is the worst case | 180 Hz simulation, mass ratios under 10, capped drives, non-linear joint solver, stretch metric as a gate | Async physics at a higher rate; release the grab when stretch crosses a limit |
| 3 | Tuning a large parameter space | Strength and damping interact across joints and states; the Half Sword developers call this their hardest problem | One parameter file, per-state groups, automated sweeps against the scenario suite | Fewer joint groups; fixed ratios between stiffness and damping |
| 4 | Get-up from arbitrary poses | Limbs tangled, body against a wall or over furniture; a blend from any pose can pop or clip | Prone and supine animations selected by pelvis orientation; roll to a clear pose first; clearance check; ramped strength | Longer blend with stronger assist; nudge the body into open floor before rising |
| 5 | Photoreal character in stereo at 90 FPS | No published stereo cost for a MetaHuman; strand hair and the face rig are expensive | Measure at Milestone 1 before the room is built; hair cards, lower face LOD, DLSS | Forward renderer with MSAA; Character Creator 5 character |
| 6 | Binary assets from text | Physics assets, maps and animation logic are normally made in the editor | Generator commandlet in an editor module; native animation instance; each route proven at Milestone 0 or 1 | Epic's MCP physics-asset toolset; a few minutes of human editor work per asset |
| 7 | Fast strikes | A fist moving 8 m/s travels 4 cm per 180 Hz step and can tunnel or spike impulses | Continuous collision on hands, feet and head; swept query; impulse clamp | Thicker collision shapes on limbs |
| 8 | Repeatable tests on a solver without a determinism guarantee | Parallel solving can reorder work between runs | Fixed timestep, fixed spawn order, measured deviation at Milestone 0 | Tolerance bands and repeated runs |
| 9 | Stereo bugs in the 5.8 deferred path | Open reports of right-eye errors with instanced stereo | Avoid the affected features; validate on a headset at Milestone 1 | Forward renderer; UE 5.7.4 |
| 10 | Walking under full simulation (M4b) | Balance has to hold while the body moves, and a push on the way must be answered as it is from a stance | A recorded walk as the muscles' target, as in the get-up, with steps placed by the capture point; a stand of many walks | Slow single steps; a stronger assist while walking |
| 11 | Setting a fallen chair on its legs (M4b) | Bending over with a load, hands without fingers, a wrist whose model is weak, a chair that lies any way | The capped grab of M4 for the NPC's own hands; the simple ways it lies first; a bounded number of tries | Another chair, or stay standing |
| 12 | Choosing what the body does without a robotic switch (R10, 27 November 2026) | Protection, getting up, struggling and commands want the same limbs; a choice by threshold reads as a machine (`docs/active-ragdoll.md`, cause 4), and one that flips back and forth reads worse | Behaviours that own limbs by priority and let them go over a blend; fear with its own clock; a margin on every line (near and far); every choice recorded and the tables with a draw on three seeds | Fewer behaviours; one at a time by state |
| 13 | Breaking free by the mechanics (FR-50) | The body may not open the player's grip, and a hand that holds passes through simulated bodies, so a kick at it does nothing | The held limb pulled in and the body pushing away until the grip's own rules (45 cm, 450 N) let it go; measured on a stand of drags on three seeds | The strong attempt made stronger; the rule put to the owner again (decision 44) |

## Architecture

The player side and the NPC side never call each other; they meet only as rigid bodies in the Chaos world. That keeps each module small and lets a test replace the player entirely.

```mermaid
flowchart TD
    D["<b>Desktop input</b><br/>mouse and keyboard verbs"]
    X["<b>OpenXR input</b><br/>tracked controller grip poses"]
    S["<b>Scenario runner</b><br/>scripted paths and impulses"]
    E["<b>Effectors: physical hands and kicking foot</b><br/>dynamic bodies pulled to their targets by force-capped drives;<br/>grab creates a constraint"]
    W["<b>Chaos physics world</b><br/>one simulation at 180 Hz for the room, props,<br/>effectors and all NPC bodies (19 since 26 November 2026)"]
    D -->|target poses| E
    X -->|target poses| E
    S -->|target poses| E
    E -->|contact and grab forces| W
    W <-->|forces and body states| NPC
    subgraph NPC["NPC body"]
        P["<b>Target pose</b><br/>native C++ animation<br/>plus flinch offsets"]
        M["<b>Muscles</b><br/>Physics Control joint drives,<br/>force-capped"]
        A["<b>Balance assist</b><br/>world-space controls:<br/>pelvis, chest, head;<br/>get-up: all 19 bodies"]
        C["<b>Balance controller</b><br/>capture point and<br/>state machine"]
    end
    subgraph SHARED["Shared by every module"]
        PA["<b>Parameters</b><br/>JSON file, console overrides"]
        SC["<b>Scenarios and metrics</b><br/>headless runs, JSON results"]
        G["<b>Asset generator</b><br/>commandlet: text to assets"]
    end
    NPC --- SHARED
```

*Architecture: desktop, VR and tests drive the same effectors in one physics world.*

Read top down: three interchangeable sources produce target poses, effectors turn them into forces, and the NPC body answers through the same solver.

### Modules

| Module | Kind | Responsibility |
| --- | --- | --- |
| `SandboxCore` | Runtime | Parameter store with JSON loading, hot reload, console and command-line overrides; metric types; logging |
| `SandboxBody` | Runtime | NPC actor, Physics Control setup, muscles, balance assist, balance controller, state machine, reactions, native animation instance |
| `SandboxInteraction` | Runtime | Effector component, grab constraints, strike verbs, target-source interface; player pawn with desktop and OpenXR sources, cameras, locomotion |
| `SandboxScenario` | Runtime | Scenario loader and runner, metrics recorder, the interactive session that puts character and player into one world, session recorder, debug overlays and console commands |
| `SandboxEditor` | Editor only | `GenerateAssets` commandlet: physics asset, room map, art import |

### Rules that keep it simple

- `SandboxBody` and `SandboxInteraction` do not depend on each other. The body learns about hits from its own contact events; a grab is a constraint on whatever body the hand touched. The two test tools that need the character itself, the calibrated impulse and the reset, are requests the pawn raises and `SandboxScenario` carries out.
- Both depend only on `SandboxCore`. `SandboxScenario` depends on all three and nothing depends on it.
- One interface carries the desktop and VR split: a target source returns a pose and a grip value per effector each tick.
- No Blueprint classes. Actors, components, input and the game mode are C++; the map contains only static geometry and lighting.
- Engine plugins used: Physics Control, OpenXR, MetaHuman Character, Hair Strands and the Alembic hair importer, Python scripting (DLSS waits for M5). No third-party gameplay plugins.
- What decides what the NPC does (the actions of M4b; later a language model or a health system) only asks the body's controller and writes nothing to the body. In a scenario its answers are recorded ones, so that a run repeats (owner, 24 November 2026). The player's commands (FR-51, FR-52; 27 November 2026) are such a request: the session or the run tells the body a command as it tells a hold, the body's own choice of what to do (R10) answers it, and a recording keeps every command with its frame. A chance in that choice (FR-50) is drawn from a seed the run or the session sets and the recording keeps, never from the clock.

### Repository layout

```
Source/              C++ modules
Config/Tuning/       parameter JSON
Specs/               physics asset and room specs
Scenarios/           scenarios and metric baselines
Tools/               CLI scripts
Content/Imported/    art, tracked in Git LFS (not made: the MetaHuman is made by script and committed under Content/MetaHumans; the XR hands are copied by Tools\fetch-stock-content.ps1, not committed)
Content/Generated/   generator output
```

## Active ragdoll design

The NPC is a fully simulated skeletal mesh in the Chaos world at all times. Joint drives make it track an animation pose, a weak world-space assist keeps it upright, and a small state machine changes drive strengths as balance is lost and regained.

### Control stack

1. **Target pose.** Idle, stumble, protective and get-up animations evaluated in native C++ produce the pose the body tries to reach.
2. **Muscles.** Parent-space spring-damper controls on every joint, created through `UPhysicsControlComponent`, pull each body toward the target pose. Each has a force cap.
3. **Balance assist.** World-space controls on pelvis, chest and head, plus foot-planting controls. This is the one non-physical force in the system and the main dial between "marionette" and "falls over". **Since 26 November 2026** a second one, named and budgeted, joins it: the authority of a whole-body reference (`FSandboxCarry`: a capped spring from the world on every body toward where the get-up's clip has it, never downward). Its budget is 0 for a body that stands, flinches, staggers, falls or lies, and the get-up's comes down part by part; the balance assist on an upright body is the one recorded exception, a lasting part of the body since decision 237, and a standing body led through a clip the second (decision 245; `docs/active-ragdoll.md`, section 5).
4. **Balance controller.** Custom C++ computes centre of mass, its velocity, the support polygon from foot contacts and the capture point. It chooses sway, a recovery step or a fall.
5. **Reactions.** Impacts weaken muscles in the hit region for a fraction of a second and add a flinch offset to the target pose. Falling switches to a protective pose.

Physics Control is [marked production-ready in UE 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) and its API is fully callable from C++. It only tracks poses; layers 4 and 5 and the state machine are ours to write. Epic's Game Animation Sample for 5.8 is reported to include a powered-ragdoll character built on the same component. It is the first reference to study, and M0 confirms what it contains.

All bodies stay dynamic in every state and the NPC has no character capsule. Epic staff report joint stretching when kinematic and simulated bodies are mixed on one mesh under async physics, which is our fallback timing mode. A single regime also keeps the states continuous.

### States

```mermaid
stateDiagram-v2
    GetUp: Get-up
    [*] --> Standing
    Standing --> Flinch: impulse above threshold
    Flinch --> Standing: timer ends
    Standing --> Stagger: capture point leaves support
    Stagger --> Standing: balance recovered
    Stagger --> Falling: pelvis sinks or tilts, or a head hit (from Standing and Flinch too)
    Falling --> Lying: at rest 0.2 s, or 0.5 s after impact
    Lying --> GetUp: at rest 1.5 s, not held up
    GetUp --> Standing: clip ends upright on both feet
    GetUp --> Falling: a hit of 60 N·s, the pelvis 40 cm off its clip, or 3 s held down or not upright at the clip's end
```

*NPC state machine: losing balance walks the NPC through six states and back to Standing.*

| State | Balance assist | Muscle strength | Target pose | Leaves when |
| --- | --- | --- | --- | --- |
| Standing | Normal; feet planted | High | Idle | Impulse above flinch threshold; capture point leaves the support polygon |
| Flinch | Normal | Hit region weakened for 0.2 to 0.5 s | Idle plus flinch offset | Timer ends |
| Stagger | Reduced | High in legs, normal elsewhere | Stumble step toward the capture point | Centre of mass back over support for 0.3 s; or pelvis error or capture point beyond step reach |
| Falling | Zero | Low stiffness, high damping | Protective: arms toward the fall, chin tucked | Body speed below threshold for 0.5 s |
| Lying | Zero | Very low | None | At rest, not held, after a delay |
| Get-up | Ramps from zero to normal | Ramps to high | Get-up animation matched to prone or supine | Animation completes; or a large disturbance returns it to Falling |

Being grabbed is not a state. A grab constraint is an external force like any other, and the balance controller responds to its effect.

As built in M2: Standing, Flinch, Falling and Lying exist; Stagger and Get-up are M3. Without the capture point, Standing and Flinch end in Falling when the pelvis leaves its place by more than a threshold (distance, height or tilt), and Lying is where the body stays. The values of every state and the thresholds between them are in `Config/Tuning/body.json`.

As built in M3 part 6: Get-up exists. A body that has lain still for a while takes the recorded get-up whose first pose lies most like it does and follows it under simulation, the recording waiting for the body; a large disturbance (the pelvis thrown 30 cm off the recording, the body lifted, or 3 s without progress) returns it to Falling, and it tries again.

As built on 26 November 2026 (R1, `docs/active-ragdoll.md`): the get-up is led. The clip runs at its own pace and waits only for a press that holds the body down; the world pulls every body toward where the clip has it, a press or a hold takes that pull away in proportion, and a hit of 60 N·s or more lets the body go at once; the old pelvis and feet assist of the get-up is off. A get-up takes 3.2 s; the world gives 1.16 of the body's weight on average. One hand that holds the body no longer slows it (open; R2).

As built in M3 part 3: the capture point decides. Inside the support, or outside by no more than the ankles and hips bring back, the body stands; further out it needs a step, and until Stagger exists (part 4) the assist holds it and the run says so; when the capture point would be beyond a step's reach by the time a step lands, the body falls at once. The pelvis's distance from its anchor no longer decides anything; a pelvis that sinks or tilts too far still ends standing as a lost posture.

Balance is built in three levels so each milestone has a working character. Level 0 is the assist alone. Level 1 adds capture-point fall detection and animated stumble steps. Level 2, a stretch goal, places the stepping foot procedurally.

### Physics asset

Sixteen bodies and fifteen joints: pelvis, two spine segments, head, and per side upper arm, forearm, hand, thigh, shank and foot. (As built since 26 November 2026: 19 bodies and 18 joints, with a collarbone on each side, M3 part 2, and the head a body of its own on the neck, N8 A; `Specs/physics/npc_body.json` gives each body its mass, and the split of head and neck is an open check.) Capsules everywhere, boxes for feet and chest, no fingers, no convex hulls. Collision is off between adjacent bodies and on between arms and torso and between the legs.

As built in M2: shapes come from the stock MetaHuman asset except the feet, which are boxes written out in the spec with a flat sole on the floor (the chest is still capsules). Joints are the generator's own, built from an anatomical description in the spec (limb direction, bending axis, a range per axis), with the right side as the mirror image of the left; the stock asset's joint positions, axes and motors all break a fully simulated body. The format is in `Specs/README.md`.

Corrected in M3: until then the generated asset had no collision between any two of its bodies (see the M3 section). Now every pair collides except the jointed ones and nine pairs whose shapes overlap in the reference pose, which the spec names: the two thighs, the pelvis and the chest, the lower spine and each thigh, the neck and each collarbone, the two collarbones, the chest and each upper arm.

Masses follow de Leva's 1996 segment fractions, here for an 80 kg male (the table is the design's sixteen bodies; the spec takes 0.8% for each collarbone from the chest and 1.39% for the neck from the head). The design kept every parent-to-child mass ratio under 10, which the joint solver needs; the collarbones of M3 part 2 break it (the chest is 18 times each).

| Body | Share of body mass (%) | Mass (kg) |
| --- | --- | --- |
| Pelvis | 11.17 | 8.9 |
| Lower spine | 16.33 | 13.1 |
| Chest | 15.96 | 12.8 |
| Head and neck | 6.94 | 5.6 |
| Upper arm, each | 2.71 | 2.2 |
| Forearm, each | 1.62 | 1.3 |
| Hand, each | 0.61 | 0.5 |
| Thigh, each | 14.16 | 11.3 |
| Shank, each | 4.33 | 3.5 |
| Foot, each | 1.37 | 1.1 |

Leg values were checked against [a paper reproducing de Leva's table](https://pmc.ncbi.nlm.nih.gov/articles/PMC9602786/table/healthcare-10-02054-t005). Trunk, head and arm values were not confirmed against the original and need a check before they are locked.

Joint limits start about 10% inside clinical range of motion ([WikEM table](<https://wikem.org/wiki/Joint_ROM_(Table)>)). Knees and elbows are hinges. As built in M2 the table is in force, except the shoulder, which the engine's single limit cone can only approximate, and the knee, which has 2 degrees of slack past straight; the choices made where the table leaves room are listed in `Specs/README.md`.

| Joint | Starting limits (degrees) |
| --- | --- |
| Knee | Flexion 0 to 150 |
| Elbow | Flexion 0 to 140 |
| Hip | Flexion 100, extension 30, abduction 40, adduction 20, rotation 40 in and 50 out |
| Shoulder | Flexion 180, extension 50, abduction 180, rotation 90 each way |
| Ankle | Plantar flexion 20, dorsiflexion 30 |
| Neck | Flexion 60, extension 75, lateral 45, rotation 80 |
| Spine, total | Flexion 45, extension 25, lateral 25, rotation 30 |
| Wrist | Flexion 60, extension 60 |

### Solver and timing

- **Synchronous physics, fixed 90 Hz step, two substeps.** The simulation runs at 180 Hz with no interpolation latency between hands and render. Async physics adds about two fixed steps of delay and leaves game-thread control targets stale.
- **Fixed engine timestep in tests.** Headless runs force a constant frame delta so results do not depend on wall-clock time.
- **Joint solver.** The default linear solver, with 64 position iterations on the NPC's own bodies (decided in M2: at the engine default of 8 a standing body does not converge and its feet creep; the cost is 0.40 ms per frame against 0.26). Switch the NPC's joints to the non-linear solver if limbs stretch under load: it is a flag of each joint (`bUseLinearJointSolver` on the physics asset's constraints, which the generator would write from the spec), and no console variable switches it for the world solver (read in the 5.8 source on 26 November 2026; `docs/testing.md`). The engine describes it as slower and more convergent.
- **Stability rules.** Soft limits, capped drive forces, projection off for bodies in contact, inertia conditioning on, continuous collision only on hands, feet and head.
- **Fallback.** If frame drops destabilise the body, move to async physics at 180 Hz and run control logic in simulation callbacks.

### Tunable parameters

Every number above is a parameter in one text file, grouped as follows.

| Group | Parameters |
| --- | --- |
| Muscles | Stiffness in N·m/rad, damping time and torque cap per joint group (spine, neck, arms, legs), per state |
| Balance assist | Horizontal and vertical stiffness in N/m, angular stiffness in N·m/rad and damping time for pelvis, chest, head and feet, per state |
| Thresholds | Flinch impulse, stagger and fall conditions, rest speed and time |
| Reactions | Weakening factor, spread to neighbouring chains, recovery time |
| Get-up | Delay, ramp duration, pose-match tolerance |
| Body | Total mass, segment fractions, joint limits, friction, restitution |
| Solver | Substeps, iteration counts, joint solver type |
| Effectors | Mass, spring, damper, force cap, strike speeds, grab break force |

As built in M2: the files are the JSON files of `Config/Tuning`: `body.json` (the muscles, the balance assist, the solver counts, thresholds, reactions and the names of the bones the assist holds), `effectors.json` (the player's hands) and `tools.json` (the desktop tools). A value's name is its path in the file, `muscles.legs.stiffness_nm_per_rad`, and the same name is used in overrides and in result files. Per-state values go under a `states` section (`states.falling.muscles.legs.stiffness_nm_per_rad`) and replace the base value while the body is in that state. The code holds no defaults: a missing value or an unknown name is an error. `Config/Tuning/README.md` is the reference.

## Interaction: one effector model for desktop and VR

The player touches the NPC only through effectors: dynamic rigid bodies pulled toward a target pose by a force-capped spring. Desktop, VR and automated tests differ only in where the target pose comes from.

### The effector

- Each hand, and one foot for kicks, is a dynamic body with real mass. A kinematic hand behaves as infinite mass and launches whatever it touches, so it is ruled out.
- A spring-damper drive pulls the body to its target. The force cap is the player's strength; spring and damper set responsiveness.
- The visible hand follows the physics body, not the controller. The gap between them is what conveys weight and resistance.
- Grab creates a constraint between the effector and the touched NPC body at the contact point. Two hands create two constraints. The force cap is what makes an 80 kg body heavy to lift and drag.
- Fast strikes use continuous collision detection plus a swept query, so a fist cannot tunnel through a forearm between steps.

### Target sources

| Source | Mode | How the target pose is produced |
| --- | --- | --- |
| OpenXR grip poses | VR | Tracked controller pose each frame |
| Virtual hands | Desktop | Hands rest in front of the camera; the aim ray picks a reach point; each verb plays a parametric trajectory toward it (wind-up, peak speed, follow-through) |
| Scenario script | Headless tests | Trajectories read from the scenario file, or calibrated impulses applied directly to a named body |

VR has no foot tracking, so the kick is a scripted leg effector in both modes, aimed by gaze or controller direction. Strike speeds are parameters; starting values are 6 m/s for a slap, 8 m/s for a punch and 10 m/s for a kick, to be tuned.

As built in M2: two hand effectors, each a 1.5 kg sphere on a spring with a 300 N cap, and two of the three sources. The desktop source holds the hands below the line of sight and sends one straight ahead while its mouse button is held; the scripted source plays the keys of a scenario's `effector` events, which is how the strike scenarios deliver a slap at 6 m/s and a punch at 8 m/s. Continuous collision detection is on for the hands and they do not tunnel up to 28 m/s; the swept query is the test's own measurement of that, not part of the hand. Strike verbs, the kick and grabbing are M4. The values are in `Config/Tuning/effectors.json`.

As built in M4 part 1: a recorded source (a session's hands replayed frame for frame) and the tracked source for a headset. `FSandboxTrackedTargetSource` takes each controller's grip pose, with the linear and angular velocity the runtime tracks, from tracking space into the world through the pawn, which in a headset is the origin of the play space on the floor; the hand's body sits at a tunable offset from the grip pose and gets the velocity the controller's turning gives it there; the grip is the squeeze axis. It asks one interface where a controller is (`ISandboxControllerTracker`), which `FSandboxXRControllers` answers from the engine's XR system and a unit test answers with made-up poses. Not yet run in a headset: that is step 4 of part 1. (Run in the headset on 24 November 2026, the first look `vr_check`, and in the owner's sessions of step 4 on 25 November.)

### Desktop test conveniences

- **Impulse tool.** Click a body to apply a chosen impulse in N·s along the aim ray. It bypasses the hands, so results are calibrated and repeatable.
- **Drag handle.** A spring from the cursor to the clicked body, for pulling limbs and posing the NPC.
- **Time control.** Pause, single-step, slow motion.
- **Reset.** Return the NPC to standing at the spawn point, or to any saved pose.
- **Record and replay.** A live session's effector targets can be saved as a scenario file. A bug found by hand becomes a regression test.
- **Cameras.** First-person, free-fly and orbit around the NPC.

As built in M2: the impulse tool, the drag handle, pause, single step, slow motion, reset to the spawn pose and a free-fly camera that can leave the hands behind, in `Tools\play.ps1`. Slow motion and single step leave frames out and never shorten the physics step. Saved poses and the orbit camera are not built yet. Record and replay of the hands is built since M4 part 1 (`Tools\play.ps1 -Record`, the K key, a scenario's `"recording"`); the session's other tools are not recorded yet.

### VR specifics

- Haptic amplitude follows contact impulse. There is no hit-stop; freezing the view in VR is uncomfortable.
- The player body is a capsule with smooth stick locomotion and snap turn. It pushes the NPC with a capped force instead of passing through.
- **The owner, 26 November 2026: in VR the player moves around the room with the stick of the RIGHT controller (FR-42).** As built that day: no stick is read for movement (`FSandboxXRControllers` reads the grips; every key that arrives is only logged), and in a headset the pawn is the middle of the play space and does not move or turn. The right stick of the PS VR2 controllers does reach the game (`OculusTouch_Right_Thumbstick_X`, `_Y`, `_2D` in the session `vr_check3`). The capsule exists only as `docs/recon/m4_part5_body.patch`: an effector of 70 kg, radius 22 cm, half height 80 cm, on a spring of 6000 N/m capped at 300 N, with no stick and no locomotion. Decided the same day (`docs/active-ragdoll.md`, decision 24): the right stick moves, the left stick snap-turns by 30 degrees, up to 1.4 m/s, no darkening, the capsule with its cap; built before R2.
- **As built on 26 November 2026** (`docs/testing.md`, "The player's movement in the headset"; decisions 25 to 28). `FSandboxLocomotion`, arithmetic only and unit-tested, moves the play space (the pawn): the right stick past a dead zone of 0.15, up to 1.4 m/s relative to where the head looks, eased over 0.2 s; the left stick snap-turns 30 degrees about the head, one turn a tilt. The pawn reads the sticks and the head through `ISandboxControllerTracker`, as it reads the controllers (`FSandboxXRControllers`: the Touch, Index and Mixed Reality thumbsticks, the most tilted counts). Once the head's pose is known, the head (not the middle of the play space) is put at arm's length from the NPC, facing it, and the hands and the player's body are made: the effector `body`, an upright capsule of 160 cm and 10 kg on a spring capped at 300 N, of an object type of its own that the hands and feet ignore (`PlayerBody`), never asleep, unseen by the player and recorded with the hands. It follows the head beyond a lean of 20 cm, at 2 m/s at most. When something presses it back, the stick's motion against that push fades from 100 N to none at 250 N: the player stops at the NPC and slides along the furniture. The hands ride with the play space (its velocity is added to their targets) and catch up after a snap. The view darkens as the eyes come within 10 cm of the NPC or the furniture (decision 25); the edges' darkening is a value at 0. A session without a person walks a made-up headset through all of it (`Tools\play.ps1 -Demo -Walk`, `Tools\record-replay.ps1 -Walk`, a step of the bootstrap). Not yet tried in the headset.
- Hand tracking without controllers is out of scope for the prototype.

## Rendering and performance

Bake the room's lighting and spend the frame on the character: deferred renderer, baked global illumination, one shadowed movable light on the NPC, and DLSS. Lumen stays a desktop-only quality tier.

### Renderer options

| Option | Status in VR | Role |
| --- | --- | --- |
| Deferred + baked GI + reflection captures + DLSS/DLAA | Supported path; zero runtime GI cost; full skin, eye and decal shading | Baseline for VR and desktop |
| Forward + MSAA + baked GI | VR Template default and the cheapest; loses screen-space reflections, contact shadows and Nanite | Tested fallback if deferred stereo bugs block us |
| Deferred + Lumen + Nanite | Epic documents it as [experimental and not officially supported in XR](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-and-lumen-for-xr-in-unreal-engine); community reports range from 40 to 90 FPS on older engines and cards, none on this hardware | Desktop-only scalability tier |

A static room gains nothing from dynamic GI that a bake does not give at higher quality. The only dynamic object that matters is the NPC, lit by a Volumetric Lightmap plus one movable shadow-casting key light.

### Configuration

- DX12, deferred shading, instanced stereo, built-in OpenXR plugin.
- NVIDIA DLSS plugin 8.7.2, which [supports UE 5.5 to 5.8](https://forums.developer.nvidia.com/t/nvidia-dlss-unreal-engine-plugin-archive/377564). DLAA where headroom allows, DLSS Quality otherwise.
- Lighting baked with CPU Lightmass by default. [GPU Lightmass is still Beta](https://dev.epicgames.com/documentation/unreal-engine/gpu-lightmass-global-illumination-in-unreal-engine) with crash reports on 5.6 to 5.8, so it is used only if it proves stable.
- Kept off in VR because of open stereo bugs or unsupported combinations in 5.8.x: MegaLights, volumetric fog, TSR below 100% screen percentage, DLSS Frame Generation, and VRS foveation ([not compatible with DLSS](https://dev.epicgames.com/documentation/en-us/unreal-engine/xr-performance-features-in-unreal-engine)).
- Runtime reprojection (ASW, SteamVR motion smoothing) is a safety net, not a design target. It smears fast hand motion, which is the core of this product.

### Character

- **Source: MetaHuman, UE Optimized assembly.** Free under the UE EULA below $1M revenue, and Creator has a [Python API for create, assemble and export](https://dev.epicgames.com/documentation/metahuman/metahuman-creator-python-scripting-in-unreal-engine). Auto-rig and texture download need one interactive Epic sign-in.
- **VR settings:** hair cards instead of strands, face LOD 1 or 2. Strand hair in stereo is assumed unaffordable until measured.
- **Physics asset:** built on primary bones only. Twist and corrective joints stay animation-driven; adding or renaming joints breaks Creator compatibility.
- **Alternative: Character Creator 5.** Freer skeleton and mesh editing and a simpler custom physics asset, at about $299 and with a weaker face rig. It is the fallback if the MetaHuman skeleton fights the physics asset.
- **Soft tissue:** spring-driven jiggle bones on cheeks and torso, impact-triggered morph targets, and a material mask for skin flush. Each is sub-millisecond. Chaos Flesh and ML Deformer are out of scope for the prototype.

### Room

- One interior of about 5 m by 4 m, static shell and furniture, plus 5 to 10 simulated props (chair, table, bottles).
- [Megascans is free on Fab again](https://80.lv/articles/entire-quixel-megascans-library-now-available-for-free/) as of November 2026. Fab has no public API, so a human claims the chosen assets once.
- Scriptable CC0 sources fill the rest: the [Poly Haven API](https://github.com/Poly-Haven/Public-API) and [ambientCG API](https://docs.ambientcg.com/api/v3/).

### Frame budget

These are planning estimates, not measurements. Milestone 1 replaces them with numbers from the reference machine.

| Thread | Budget | Main items |
| --- | --- | --- |
| Game | 4 ms | Physics 1 to 1.5 ms; animation and face rig 1 to 2 ms |
| Render | 4 ms | Draw submission for two eyes |
| GPU | 8.5 to 9 ms | Base pass and shadows about 3; character about 2; lighting and reflections about 1; post and DLSS about 2 |

The remaining 2 ms of GPU time is headroom for the compositor and, on Quest over Link, video encoding. Quest 3 stereo is about 9 megapixels at 90 Hz, close to the pixel rate of 4K at 100 FPS.

## AI-agent development workflow

Agents work through a small set of CLI scripts that build, generate assets, run headless scenarios and return JSON. Text files are the source of truth, binary assets are build outputs, and a human is needed only for a short list of mostly one-time steps.

### Text as the source of truth

| What | Authored as | Becomes engine data by |
| --- | --- | --- |
| Gameplay, physics control, tools | C++ in `Source/` | `Build.bat` |
| Physical parameters | JSON in `Config/Tuning/` | Loaded at runtime, hot-reloaded, overridable from the console (`Sandbox.Tune`) and the command line (`-Tune`) |
| Physics asset: bodies, shapes, masses, limits | JSON spec | Editor-module commandlet using `FPhysicsAssetUtils` and constraint templates |
| Room layout and lighting | JSON spec | Commandlet builds the map; lighting bake commandlet |
| Animation logic | Native `UAnimInstance` with a custom proxy | Compiled; no Animation Blueprint |
| Input mappings | C++ creating input actions at startup | Compiled; no input assets |
| Test scenarios | JSON in `Scenarios/` | Read by the scenario runner |
| Imported art: meshes, textures, animations, MetaHuman | Source files in Git LFS | Import script through editor Python |

Animation Blueprint graphs are the one asset type with no scripting route: [Python can create the asset but cannot populate its graph](https://forums.unrealengine.com/t/creating-animation-blueprints-control-rigs-using-python-scripting/136188). The native animation instance removes the need.

### Command set

Each script wraps one engine command, prints machine-readable output and returns a meaningful exit code.

| Script | Wraps | Returns |
| --- | --- | --- |
| `build` | `Build.bat <Project>Editor Win64 Development -WaitMutex` | Compiler errors in `file(line): error` form |
| `gen-assets` | `UnrealEditor-Cmd.exe -run=GenerateAssets` | `Content/Generated/` plus a result JSON |
| `test` | `-ExecCmds="Automation RunTest <filter>;Quit" -nullrhi -unattended` | Test report JSON |
| `scenario` | `-game -nullrhi` with a fixed timestep and a scenario file | Metrics JSON, pass or fail |
| `sweep` | Several `scenario` processes in parallel with parameter overrides | One results table |
| `shot` | `-game -RenderOffscreen` with timed screenshots (built as `scenario.ps1 -Shot` and `film.ps1`) | PNG files the agent reads |
| `perf` | `-game -emulatestereo -csvprofile` (not built) | Frame-time percentiles |
| `package` | `RunUAT.bat BuildCookRun` (not built) | Packaged Win64 build |

### The loop

1. Edit C++, a parameter file or a spec.
2. Run `build` if code changed; fix errors until it is clean.
3. Run `gen-assets` if a spec changed.
4. Run the scenario suite headless.
5. Compare metrics with the thresholds and with the committed baseline.
6. For visual questions, run `shot` and inspect the images.
7. Commit when green, with updated baselines.

### Guardrails for agents

- A `CLAUDE.md` and `AGENTS.md` at the repo root hold the commands, the module map and the rules. `Intermediate/`, `Binaries/` and `Saved/` are excluded from context.
- No Live Coding. It [cannot add new reflected functions](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor?application_version=5.8); the agent closes the editor, builds, and relaunches.
- Every script writes a result file. Editor Python can exit with success after an error, so exit codes alone are not trusted.
- A task is done when its scenarios pass, not when the agent says so.
- Epic's official MCP server is Experimental in 5.8. It is used for inspection when convenient and nothing depends on it. Third-party MCP servers are not used.

### Toolchain

- **Engine:** UE 5.8.4 installed through the Epic Games Launcher, about 60 GB. A source build needs 160 GB or more and is not required.
- **Compiler:** Visual Studio 2026 is already on this machine and is [Epic's recommended version for 5.8](https://dev.epicgames.com/documentation/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine). The MSVC 14.50 toolset must be added and pinned: the default 14.51 toolset [breaks 5.8 source builds](https://forums.unrealengine.com/t/ue-5-8-fails-to-compile-with-visual-studio-2026-hash-map-missing-source-fix/2732357).
- **Other:** Windows SDK 10.0.22621, the version the installed engine's `Windows_SDK.json` prefers (newer SDKs are accepted); the engine bundles its own .NET.
- **Version control:** Git with LFS for `.uasset`, `.umap` and source art. `Content/Generated/` is ignored if regeneration proves fast and deterministic.

### What still needs a human

| Step | How often |
| --- | --- |
| Epic account sign-in, EULA and engine install in the Launcher | Once |
| Administrator approval for Visual Studio components | Once |
| MetaHuman cloud sign-in for auto-rig and texture download | Once per character |
| Claiming Megascans and other Fab assets | Once per asset set |
| Meta XR Simulator install and sign-in | Once |
| Headset sessions to judge feel, weight and comfort | Every milestone gate |
| Sign-off on visual quality and on whether motion looks natural | Every milestone gate |

## Physics testing and diagnostics

Every physical behaviour has a scenario: a JSON file that places the NPC, applies scripted stimuli at fixed times, simulates at a fixed step with no rendering, and writes metrics. Tuning then becomes a measured search an agent can run unattended.

### Scenario format

```json
{
  "name": "push_chest_front_80",
  "duration_s": 6.0,
  "npc": { "pose": "standing" },
  "events": [
    { "t": 1.0, "type": "impulse", "body": "chest",
      "impulse_ns": 80, "direction": [1, 0, 0] }
  ],
  "expect": {
    "end_state": "Standing",
    "fell": false,
    "max_joint_stretch_cm": 2.0
  }
}
```

Event types are a direct impulse on a named body, an effector trajectory (strike or push), a grab with a hand path, and a parameter override. Recorded live sessions replay through the same format.

As first built: `impulse` (a single blow, or a push when it has a duration), `effector` (a trajectory of one of the player's hands: keys with a time and a place, straight lines between them), `pin`, `console` (any console command at a simulated time; a parameter override is `Sandbox.Tune ...`) and `edit_tuning_file` (an edit of the run's own copy of the tuning files, to test hot reload). Expectations include the end state and the whole state sequence. The format in force, with the event types added since (`viewer`, `step`, `hand_target`, `foot_target`, `clip_pose`, `prop_move`), is in `Scenarios/README.md`.

### Standard suite

Thresholds are starting targets to be tightened as tuning matures.

| Family | Stimulus | Passes when |
| --- | --- | --- |
| Stand | No input for 10 simulated minutes | Pelvis drift under 5 cm, no state change, no visible jitter at rest |
| Push matrix | Impulses of 10, 30, 80 and 200 N·s at head, chest and thigh from 8 directions | Outcome class (stand, step, fall) matches the table; left and right results are symmetric |
| Strikes | Slap, punch and kick trajectories at head, torso and leg | No tunnelling; peak joint angular velocity under 30 rad/s; target region visibly displaced |
| Grab and drag | Lift an arm; pull a standing NPC; drag a fallen NPC 2 m with one and two hands | Joint stretch under 3 cm; hand force stays at its cap; no blow-up |
| Fall and rest | Knockdowns from 8 directions | Comes to rest within 3 s; kinetic energy never rises without input; penetration under 2 cm |
| Get-up | 50 randomised falls, including against a wall and furniture | Returns to Standing in 90% of runs at Milestone 3, 95% at Milestone 5 |
| Soak | 10 minutes of random stimuli | No NaN, no body outside the room, no stretch above threshold |
| Repeatability | Any scenario run twice | Identical trajectory hash, or deviation inside a stated tolerance |
| Performance | Scripted interaction with stereo rendering | 99th-percentile frame time at or under 11.1 ms; physics step time within budget |

For scale, an 80 kg person walking at 1.25 m/s carries 100 N·s of momentum, and a 200 N·s impulse changes the body's speed by 2.5 m/s.

### Metrics recorded on every run

- State timeline, time upright, fall time and direction.
- Centre-of-mass path and the capture-point margin to the support polygon.
- **Assist share:** the fraction of supporting force that comes from the world-space assist. It is the numeric proxy for the marionette look and should fall as balance improves.
- Peak joint angular velocity, maximum joint stretch, joint-limit violation.
- Maximum penetration depth and tunnelling count.
- Kinetic-energy trace and time to rest.
- Physics step time, average and worst.
- A hash of all body transforms at fixed checkpoints.

As built in M2: the state timeline, the fall, centre-of-mass drift, the assist load, peak joint angular velocity, joint stretch, joint-limit violation, physics step time and the hashes are recorded on every run; penetration depth and the tunnelling count are measured for the player's hands (by the runner, with scene queries after every frame); the capture-point margin, the kinetic-energy trace and penetration between the character and the world come with M3.

As built in M3 part 1: the capture-point margin and the centre of mass's margin, the floor's push on the feet, kinetic and gravitational energy with the largest gain no input explains, the time from the start of a fall to rest and the fall's direction, and penetration of the body into the world and into itself are recorded on every run with a simulated body, per frame in `series.csv`. The assist share is still the M2 estimate (commanded force over body weight).

### Diagnostic tools

| Tool | Triggered by | Used for |
| --- | --- | --- |
| Chaos Visual Debugger | [`p.Chaos.StartVDRecording` and `p.Chaos.StopVDRecording`](https://dev.epicgames.com/documentation/en-us/unreal-engine/recording-to-file?application_version=5.8) | Frame-by-frame replay of particles, contacts and joints; a human opens the recording in the editor |
| Engine debug draw | `p.Chaos.DebugDraw.Enabled 1`, `p.Chaos.Solver.DebugDrawJoints` | Joint frames, shapes and sleep state in the live view |
| Project overlay | Console command | Centre of mass, support polygon, capture point, state, drive targets against actual pose |
| Offscreen screenshots | `shot` script | Images an agent can inspect at marked moments of a scenario |
| CSV profiler and Unreal Insights | `-csvprofile`, `-trace=cpu,gpu,frame` | Frame-time breakdown per thread |
| Meta XR Simulator | [`metavr` CLI](https://developers.meta.com/horizon/documentation/unreal/xrsim-getting-started/) | Smoke test of the OpenXR path with no headset |

As built in M2: the project overlay is `Sandbox.Overlay all|off|toggle|<layers>` with the layers `com`, `support`, `joints`, `assist`, `contacts`, `state` and `hands`, and since M3 part 1 `capture` (the capture point against the support polygon); screenshots are `Tools\scenario.ps1 -Shot`, with `-ShotAt` for moments of the run and `-Overlay` to draw the overlay into them. The layers are described in `Scenarios/README.md`.

### Parameter sweeps

`sweep` launches several headless runs in parallel, each with a parameter override file, and gathers their metrics into one table. An agent uses it for coordinate searches over muscle strength, damping and assist, and keeps the best set as the new baseline.

As built in M3 part 1: `Tools\sweep.ps1` runs chosen scenarios over every combination of the values given for some tuning names, or over one value at a time, eight runs side by side, and writes one table of chosen metrics (`Saved\Sweeps\<name>\sweep.csv`). The values go to each run as command-line overrides, not as files. `Tools\baseline.ps1` keeps the results of a suite run and names the scenarios that differ from it later.

### Limits of automation

- **Determinism is not guaranteed.** Epic documents none for Chaos, and solver parallelism grew in 5.6 to 5.8. Milestone 0 measures run-to-run deviation; if runs are not identical, tests use tolerance bands and repeated runs.
- **Headless animation needs forcing.** With no renderer nothing counts as recently rendered, so the NPC mesh is set to always tick its pose. One comparison against an offscreen-rendered run confirms the two agree.
- **Metrics catch instability, not charm.** Whether motion looks natural is judged by a human from rendered clips at each gate.

## Milestones and acceptance criteria

Seven milestones, each closed by a gate an agent can check from CLI and, from M1 on, a short human review in the headset. The first two exist to retire the three unknowns before the expensive work begins.

```mermaid
flowchart LR
    M0["<b>M0 Toolchain and agent loop</b><br/>Engine, project skeleton, CLI scripts,<br/>passive ragdoll test<br/><i>Gate: clean clone to green tests<br/>with one script</i>"]
    M1["<b>M1 Feasibility spikes</b><br/>MetaHuman, generated physics asset,<br/>baked room, stereo cost<br/><i>Gate: stereo frame within budget;<br/>assets built from text</i>"]
    M2["<b>M2 Active ragdoll core</b><br/>Muscles, assist, flinch, fall,<br/>desktop effectors, overlays<br/><i>Gate: stands 10 min; push matrix passes;<br/>no joint stretch</i>"]
    M3["<b>M3 Balance and recovery</b><br/>Capture point, stumble steps,<br/>protective fall, get-up<br/><i>Gate: get-up succeeds in 90%<br/>of 50 random falls</i>"]
    M4["<b>M4 Full interaction and VR</b><br/>All verbs, two-hand grab, VR hands,<br/>haptics, replay<br/><i>Gate: verb scenarios pass;<br/>headset review signed off</i>"]
    M4b["<b>M4b The NPC's own actions</b><br/>Walk, sit, pick a chair up,<br/>get out from under the table<br/><i>Gate: 80% of 50 random falls<br/>end seated (proposed)</i>"]
    M5["<b>M5 Photoreal at 90 FPS</b><br/>Final room and bake, soft tissue,<br/>audio, packaging<br/><i>Gate: 90 FPS at p99 on headset;<br/>10 min soak clean</i>"]
    M0 --> M1 --> M2 --> M3 --> M4 --> M4b --> M5
    style M1 stroke-width:3px
```

*Roadmap: feasibility is settled at M1, before the ragdoll work starts.*

For the milestones without M4b, a rough estimate is 13 to 16 weeks with agents implementing and one person reviewing at gates. M3 carries the most uncertainty.

### M0: Toolchain and agent loop (about 1 week)

Install UE 5.8.4 and the MSVC 14.50 toolset. Create the C++ project with its five modules, the CLI scripts and `CLAUDE.md`. Drop the stock mannequin as a passive ragdoll through scenario runner v0.

- [x] One script takes a clean clone to a passing test run
- [x] A drop-test scenario runs headless at a fixed step and writes metrics JSON
- [x] Run-to-run deviation is measured and the tolerance policy is written down
- [x] Headless and offscreen-rendered runs give matching bone transforms
- [x] An agent completes an edit, build and test cycle without the editor GUI

**M0 completed on 22 November 2026.** A clean-state bootstrap takes 98 s. Three headless runs and one rendered run of each scenario gave identical per-frame hashes. A headless scenario simulates about 10 times faster than real time. Details are in `docs/testing.md`. One deviation from the plan: the passive ragdoll is the stock UE5 mannequin copied from the engine's templates, because the engine's tutorial character explodes when fully simulated.

### M1: Feasibility spikes (about 2 weeks)

Assemble and import the MetaHuman. Generate the physics asset from its JSON spec. Generate and bake a graybox room from CLI. Launch through OpenXR and measure stereo cost. Hang the ragdoll from one hand constraint to stress the joints.

- [x] Character in the baked test room renders in stereo within 9 ms of GPU time at headset resolution
- [x] Regenerated physics asset matches the spec's body count, masses and limits, checked by a test
- [x] The lighting bake completes from the command line
- [x] The same build launches in VR with `-vr` and flat with `-nohmd`
- [x] Joint stretch under an 80 kg hanging load stays under 3 cm
- [x] Renderer path, character source and solver settings are confirmed or switched to their fallbacks

**M1 completed on 22 November 2026.** The MetaHuman is created by script; the physics asset (16 bodies, 80 kg) and the test room are generated from JSON specs; lighting bakes from the command line; hanging the body from one hand stretches no joint by more than 0.49 cm. In the PlayStation VR2 the test scene takes 7.1 ms of GPU time (7.8 ms at the 99th percentile) at 90 FPS with TAA and an 85% render scale; at SteamVR's full target it takes 10.6 ms. The owner confirmed the choices: deferred renderer with baked lighting and TAA, MetaHuman, synchronous physics at 90 Hz with two substeps. DLSS evaluation is deferred to M5. Deviations: collision shapes and joint frames come from the stock MetaHuman asset as a template, joint limits are still the stock values, and flat launches switch the OpenXR plugin off because `-nohmd` alone costs 26 s at start-up. Measurements are in `docs/testing.md`. Two defects of that template were found and fixed in M2, and the hanging-load figure changed with them; see the M2 section.

### M2: Active ragdoll core (about 3 weeks)

Muscles, balance assist at level 0, and the Standing, Flinch, Falling and Lying states. Parameter file with hot reload. Desktop pawn with effectors, impulse tool, drag handle and overlays.

- [x] Stand scenario passes: 10 minutes, drift under 5 cm
- [x] Push matrix: 10 N·s never causes a fall, 200 N·s always does, left and right agree
- [x] Strike scenarios show no tunnelling and no joint above 30 rad/s
- [x] No scenario shows joint stretch above 2 cm
- [x] A parameter edit takes effect in a running session
- [x] Physics step averages 1.5 ms or less

**All five steps of M2 are built and all six criteria are met. The owner's own review (the desktop session by hand and three smaller items) was deferred by the owner on 23 November 2026 and does not hold up M3; the list is at the end of this section. Step 1, "the character stands", was finished on 22 November 2026.** The NPC stands under full simulation for 10 simulated minutes: pelvis drift 0.76 cm, joint stretch under 0.01 cm, solver time 0.39 ms per frame, identical results in repeated headless and rendered runs. The target pose is the reference pose (an A-pose); there is no idle animation yet. Measurements are in `docs/testing.md`.

How M2 was built, step by step, its gate and what was deferred at it are in
[`docs/history/milestones.md`](history/milestones.md#m2-active-ragdoll-core-as-built), moved whole on 29 November 2026.

### M3: Balance and recovery (3 to 4 weeks)

Capture-point controller, Stagger with stumble steps, protective fall pose, Get-up from prone and supine, assist-share metric, parameter sweeps.

- [x] 30 N·s pushes are absorbed without a fall; 80 N·s pushes produce a recovery step or a fall as the outcome table states (push matrix 160 of 160)
- [x] Get-up succeeds in 90% of 50 randomised falls (at the gate: 49, 50 and 49 of 50 over three seeds)
- [x] Standing assist share is at most half its M2 value (judged against the corrected M2 figure 0.0185: at most 0.0093 of body weight; 0.0063)
- [x] Every fall comes to rest within 3 s with no energy gain (8 of 8 knockdowns within 2.21 s; "no energy gain" read as "no more than the muscles' work", 40 J)
- [x] Human review of rendered clips: it reads as a person losing balance, not a puppet (the owner handed the review to the agent on 24 November 2026; 26 sheets looked at, the findings are under "The gate's review" below; the owner's own look in a session stays on the deferred list)

**M3 was started on 23 November 2026, built in seven parts, and closed on 24 November 2026** (the gate's table, the known limits and the review are at the end of part 7 below). **Deferred, and not holding up M4:** the owner's own look at the body in a session (`Tools\play.ps1`): the sway of the stance, one hand on a body that is getting up, and, from M2, the desktop session by hand and a strike with the overlays. They are looked at in M4's headset review at the latest.

| Part | What it builds | Criterion it serves |
| --- | --- | --- |
| 1. Senses, metrics, tools | The body's own sense of balance (standing feet, support polygon, capture point); energy, rest after a fall and penetration measured in every run; the capture-point overlay; the suite run in parallel, baselines, sweeps | The measuring ground for all five |
| 2. Target pose source | A native animation instance: a base pose, additive offsets (the flinch's pose offset, a lean), two-bone leg placement; poses written as text | Needed by 3 to 6 |
| 3. Standing balance | The capture point decides a fall instead of the pelvis thresholds; ankle and hip strategy as offsets of the muscles' targets; the assist's anchors follow the support; a held push is leant into | 30 N·s absorbed; assist share |
| 4. Stagger and the recovery step | The Stagger state, a step placed at the capture point within reach, the foot's anchor moved with it | 80 N·s: a step or a fall, by the outcome table |
| 5. The fall | A protective pose aimed along the fall; muscle torque caps and joint-limit softness tuned; continuous collision detection on feet and head decided by measurement; knockdowns from 8 directions | Rest within 3 s, no energy gain |
| 6. Get-up | Lying to Get-up to Standing, chosen by how the pelvis lies; a stand of 50 seeded falls, some against a wall | 90% of 50 falls |
| 7. Gate | The idle from `MM_Idle` (moved here from part 2; done in the audit after part 4); sweeps over muscle strength, damping and assist; clips for review; the criteria table | Human review; final figures |

How M3 was built, part by part, the owner's decisions in it, its gate, the known limits and the review are in
[`docs/history/milestones.md`](history/milestones.md#m3-balance-and-recovery-as-built), moved whole on 29 November 2026.

### M4: Full interaction and VR (2 to 3 weeks)

All eight verbs on desktop, one- and two-handed grab and drag, the kick effector, OpenXR hands, locomotion and haptics, session record and replay.

Order, decided by the owner on 24 November 2026: the hands reach the headset first.

**Where M4 stands is in [Status](#status); when its rest comes is [`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts)** (after R3 by the owner's decision of 26 November 2026, after R10 by decision 40 of 27 November, after the audit by the owner's word of 28 November). The sections below are the record of the work, by date; a switch they call off may have been switched on later, and the notes in parentheses say so.

**The blow (25 November 2026, the owner's decision after his look at the desktop session).** Punches and the
kick looked weak. Decided: a punch into the chest makes the body step; into the solar plexus or the belly it
also doubles over for a couple of seconds; a kick there fells it. Step 1, done: a hand that comes fast has, for
0.15 s, the arm behind it (`effectors.hand.strike_*`: up to 900 N and 9000 N/m, graded by the speed it arrived
at; pushing, holding and dragging keep the 300 N, so "one hand slows a get-up, two hold it" and "a lying body
is dragged by two" stand, measured again; since the led get-up of 26 November one hand no longer slows it, the first item of R2). A punch with weight behind it: chest 77 to 83 N*s, belly 104 to
113 N*s, the body steps two to four times; a jab 23 to 31 N*s. The desktop hand goes at 8 m/s to what the
camera aims at and 15 cm through it. Step 2, done: the reaction "doubled over". A hit from the front into the
belly or the solar plexus (from the groin to just under the chest's centre) that brings 40 N*s or more makes an
upright body double over for two seconds (`reactions.double_over_*`, `poses.double_over`): a punch with weight
behind it and a kick do, a jab, a push and a hit into the chest do not. The push matrix (160 of 160, every run
ending as before), the knockdowns and the stand (49, 50 and 49 of 50) are as they were. Step 3, done: the foot
is 10 kg on 3500 N (from 5 kg and 1800 N, which was no more than a punch): a kick into the belly is 130 to
211 N*s and fells the body, which goes down doubled over; into the thigh 108 N*s and steps. Figures in
`docs/testing.md`, "M4, the blow" and "M4, doubling over, and the kick's strength". The owner's look on the
desktop that day: the punch is right; the kick weak. Step 4, done: the desktop's kick is a level thrust (it came
from a metre under the camera at 54 to 65 degrees upward), and a hit on the head that brings 35 N*s or more
knocks an upright body down (`reactions.knockdown_head_ns`: every kick into the head of twelve, no punch).
**This changes six cells of the M3 push matrix, which still passes by its rules: a blow of 80 N*s on the head
now fells the body where it stepped.** Figures in "M4, the desktop's kick as a thrust, and the knockdown by a
hit on the head". The owner looked at punch, doubling over and kick on the desktop: good (committed, 57dbcbc).
**The second look in the headset, the same day** (`vr_check2`, 180 s with the grab on): frame rate, tracking,
every key of both controllers (the triggers too) and the grab are right; the punch is weak, "about as a slap",
the open hand is a ball and a rectangle of which only the ball collides, and a fist is no stronger than an open
hand. Step 5, done: the open hand is the plate as a body (`effectors.hand.palm_collides` 1); only a fist has a
blow; and a blow is carried at least 25 cm (40 cm since the owner's decision later that day) beyond where it landed, though the player's hand stops at the surface
(`effectors.hand.strike_through_cm`), so that its strength is set by the speed the fist came at: 33, 70 and
86 N*s into the chest at 3, 4 and 5.5 m/s, 39, 86 and 110 into the belly (doubling over from 4 m/s), an open hand
7 to 9. Figures in "M4, the second look in the headset". **The owner's third session in the headset, the same
day, with these hands: the punch is good, the open hand lies as his palm does and the body answers it, a hand
out of sight behaves, the vibration is felt; a very hard punch on the head may knock the body down (one did,
at 35.1 N*s). Of the launch's questions below, only the take's gesture is still open: he did not try it.** A
session with hard blows is not reproduced by its replay (153 cm apart at the end).

**Built on the night of 24 to 25 November 2026 in the owner's absence, on the owner's word to work by the plan and to decide by the data; every item is for the owner to confirm or to take back.** Nothing of it changes a run of before: the 73 scenarios that existed keep their hashes, and what changes behaviour is off until it is switched on. The measurements and what was found on the way are in `docs/testing.md` (the sections of that night); the code was read by an independent reviewer nine times, and what each reading found was fixed.

| What | Part | How it is switched on | State |
| --- | --- | --- | --- |
| The open hand as a body | 2 | `effectors.hand.palm_collides` | off; waits for the owner's look at the plate in the headset (**on since 25 November 2026**, after the owner's second look) |
| The grab: a closing grip takes hold of the body or a thing within 3 cm | 3 | `effectors.hand.grab`; a session: `Tools\play.ps1 -Grab` (G opens the hands on the desktop) | **on since 25 November 2026 (the owner's decision, after three sessions with it)**; 9 scenarios `grab_*`, 93 pulls, the rule "one hand slows a get-up, two hold it" measured on the stand (open again since the led get-up of 26 November: one hand no longer slows it) |
| A thing that is held keeps its direction in the hand, and is taken by its handle if it names one | 4 | with the grab | a stick taken by its end can be swung at the arm |
| The kick: a foot of 10 kg on a spring capped at 3500 N (5 kg and 1800 N that night) | 5 | scenarios name `foot_right`; on the desktop the F key | additive; 4 scenarios; no kick in the headset yet (3 December 2026: in the headset by the left controller's Y since decision 84, `tools.headset.kick` 1) |
| Things with mass in a scenario (`"props"`) | 4 | a scenario lists them | additive; 11 scenarios `prop_*` |
| A thing as support for the body | 4 | `reactions.thing_support` | **on since the owner's decision of 25 November 2026** (a thing that has a weight of its own and does not come up faster than 1 m/s is support, however hard it pushes); on a movable plate the body stands, steps and gets up; the balance goes with a thing that carries the body (25 November 2026, `docs/testing.md`) |
| A body's event stream has the grab and its release | 3 | always | reporting only |
| A scripted hand can be sent to a part of the body (`"at_bone"`), the stand of falls has holding hands (`-HoldHands`) | tools | by option | measuring only |

Measured that night with no value changed, as input to decisions that are the owner's: a hand that goes on through the body fells it as the hands are tuned, and a punch that comes back delivers 12 to 28 N*s (part 2's tuning); a standing leg does not come to one hand, mostly because a loaded foot takes 280 N to slide; the velocity from the difference of two poses is kept.

1. OpenXR hands on today's spheres, with the hand's velocity from the tracking rather than from the difference of two poses, and recording of motions.
2. The hand: grip closed is a fist, open is a flat palm, two shapes of one body, with a mass of its own for the fist as a tuning value. A grip that closes on a body or an object grabs it; one that closes in the air is a fist. Haptics; the force cap and the mass tuned on recorded motions. New scenarios: a strike on the shoulder, a push with both hands. **Then the player's hands as hands** (placed by the owner on 28 November 2026, after the audit and before the rest of M4): a visible left and right hand with fingers instead of the sphere and the plate, the fingers' poses in C++ (open, fist, a blend by the grip), fingers that close around what a grab holds, the fist's and the palm's physics fitted to the visible hand behind a switch at 0 first; its design, mesh and risks in [`docs/active-ragdoll.md`, section 8, item 4](active-ragdoll.md#8-order-of-work-and-plan-of-parts).
3. Grab and drag, and the wrist's model.
4. Objects, movable furniture, support or hit.
5. Verbs on desktop, the kick, locomotion (in VR by the right controller's stick, FR-42, the owner's of 26 November 2026; with the player's capsule brought forward before R2, decision 24). (A first step of the player's body as a capsule was made on the evening of 25 November 2026 and taken out of the tree at the start of that night; it is kept as `docs/recon/m4_part5_body.patch` (in `Saved\Recon` until 26 November), seven files. **Applied on 26 November 2026 and built on** with the headset's movement ("VR specifics" above): its masks did not keep the hands out of the capsule in Chaos 5.8 and were replaced by an object type of the capsule's own, and the capsule was made again as a capsule after its tuning arrived; the suite's 127 scenarios keep their hashes.) In the headset: done (the owner's look to come). On the desktop: the verbs and walking, with the rest of M4.
6. Headset review.

The body also gets a public stream of events (hit, grab, change of state). Haptics, audio and faces use it now; a language model or a health system can later. **Built on 24 November 2026 for hits and changes of state** (`USandboxBodyController::OnBodyEvent`; a run's `control.events`, the expectation `hit_events`), **and that night for a grab and its release** (told to the body by the run or the session, `TellHolds`; the expectation `grab_events`). The controllers' haptics do not use it: they follow the hand's own contact force (`tools.headset.haptic_full_n`), since the player's side does not know the character.

Carried over from M3's gate (24 November 2026), each with the part that takes it:

- **One hand slows a get-up, two hold it** (part 3; measured with the grab on the night of 24 to 25 November, see part 3 below: it holds). **Open again since 26 November 2026:** with the led get-up (R1) two hands hold, but one is torn off (42 of 50 pull free; `grab_getup_held` fails on purpose); it is the first item of R2. With the body's friction on the floor at 0.5 one hand at 300 N keeps two bodies of three down for as long as it presses. Set again on the hand as part 2 leaves it (shape, mass, force cap), by the rule for a pressed body (`getup.hold_force_n`, `getup.pressed_*`), and measured on the stand with `-PressN` on three seeds. (3 December 2026: closed by R2 on 27 November: a hold slows the clip by its force, `grab_getup_held` passes and fails on purpose no more, and `getup.pressed_*` went in R2's rest; a press counts at `getup.hold_press_pace`.)
- **The wrist's model** (part 3): a hand turned palm down bends back by 25 degrees only; its limits are to count in the hand's own frame. **Moved to N8 A on 25 November 2026 (the owner's decision): the asset changes there anyway. Measured, not built (`docs/testing.md`).**
- **A body lifted by a hand has no state of its own** (part 3); it hangs in its stance's pose under Falling or Lying. **Not needed as the hands are (25 November 2026): 300 N each lift the chest of a lying body to 34 cm and slip.**
- **A lying body is dragged from about 400 N** (part 3): one hand does not move it, two do.
- **A scripted hand goes to a point of the world and slides off a body that moves** (part 1): a recorded motion replayed against a body that moves differently meets the same; recordings are replayed for the hand's own tuning and for scenarios whose body starts the same way.
- **The owner's look in a session** (part 6): the sway of the stance, one hand on a body that is getting up, the desktop session by hand, a strike with the overlays.

**Part 1 of 6, the hands in the headset (planned on 24 November 2026): all four steps are done: of step 4, the owner's ten minutes in the headset, the two sessions were made on 25 November (462 s, `docs/testing.md`, "M4 part 1, step 4") and the owner's answers are written there: the hands and the grab are right; the punches are weak, a slap does not turn the head, and the get-up is unnatural at its end. The get-up was worked on that day as a part of its own (three attempts; the toes of N8 D and the ankle's range tried first; none met the limit set before its runs, all taken out), and is **put off with its cause written down** in `docs/testing.md`: the clip brings its feet under the body while they are loaded on ours. A slap that turns the head is a criterion of N8 A. **The punch, the owner's decision of 25 November: a blow is carried 40 cm through (`strike_through_cm`, 25 before), and a strong fist fells the body:** 8 m/s into the head, the chest and the belly, 5.5 m/s into head, chest and belly, where 3 and 4 m/s do not (`docs/testing.md`, "The punch"). Part 1 is done.**

1. **Recording and replay of the hands. Done on 24 November 2026** (`docs/testing.md`, "M4 part 1, step 1"). The rig keeps the target each hand is given in every stepped frame (place, turn, velocity, grip); a recording is a text file with one line a frame; a scenario names one in place of `effector` events (`"recording"`, `"recording_start_s"`) and plays it back frame for frame. A session records with `Tools\play.ps1 -Record <name>` or the K key and writes the recording with a scenario that replays it against a body of the same age. `Tools\record-replay.ps1` (a step of the bootstrap) has a session without a person use the hands alone, replays the recording and holds the replay against the session: the same states of the body, each within a frame, the pelvis 0.27 cm apart, the hands' impulses within 2.8%, and two replays with the same hashes. **The plan's "the same hashes as the session" was wrong** and is not what was built: a run's hashes are of every frame of that run, and a session is another run (no warm-up, hands from its first frame); they agree in every figure through the first contact and by stated limits after it. The suite's 63 scenarios keep their hashes; `replay_demo_hands` is new. The tools of the session (drag handle, impulse tool, reset) are not recorded and join in part 5.
2. **The OpenXR source. Done on 24 November 2026, without a headset** (`docs/testing.md`, "M4 part 1, step 2"). `FSandboxTrackedTargetSource` is the arithmetic: each controller's grip pose, with the linear and angular velocity the runtime tracks, carried from tracking space into the world through the pawn's origin; the hand's body at a tunable offset from the grip pose (`effectors.hand.offset_thumb_cm`, `offset_palm_cm`, `offset_knuckles_cm`, all 0 until step 4), moving with the velocity the controller's turning gives it there; the grip from the squeeze axis. It asks `ISandboxControllerTracker` where a controller is; `FSandboxXRControllers` answers from the engine's XR system and is the one file that knows a headset exists, and a unit test answers with made-up poses (33 unit tests; with the sign of the turning term flipped the new one fails). The pawn got a root of its own with the camera under it, because the engine moves a headset's camera under its parent: in a headset the pawn is the middle of the play space, on the floor and level, and neither flies nor turns with the mouse. `Tools\play.ps1 -VR` runs the same binary in the headset, where the headset paces the frames; without a headset it ends after 37 s and says why. The suite's 65 scenarios keep their hashes, and the session without a person records the same hands as before the pawn was rebuilt. Locomotion is part 5. **A first look in the headset the same evening (72 s recorded, `Saved\Recordings\vr_check`):** both controllers' grip poses and both velocities arrive, the squeeze arrives as the Touch profile's grip axis and reads 0 or 1 (a button), the headset holds 89.9 frames a second, and the recording replays to the session's outcome to the last digit shown. Three findings go to steps 3 and 4: the runtime's velocity trails the motion of its own predicted poses by about 38 ms; a controller out of the cameras' sight is not reported as lost, its pose wanders by a metre and jumps back in one frame, and the hand flew after it at 13 m/s; and a third-party OpenXR layer on this machine crashed the first launch and is left out of `-VR` runs. The owner's answers: the spheres sit on the fists (the offsets stay 0), the place 80 cm in front of the character is right, the hands follow with no lag or tremble to the eye.
3. **The hand against its target. Done on 24 November 2026** on scripted swings and on the first recording of a person (`Tools\swing-lag.ps1`; `docs/testing.md`, "step 3"); step 4's recordings go through the same tool. Behind a target that travels 60 cm and peaks at 2, 4, 6 and 8 m/s the hand is 1.9, 4.5, 7.4 and 10.5 cm when the spring is told the target's true velocity: one frame of the target's travel and little else (three times the force cap takes 0.2 cm off the gap at 8 m/s, a third less mass a centimetre). Told the difference of two poses it is 2.1 to 13.1 cm behind; told the velocity as the headset's runtime gives it, late by 38 ms, 4.6 to 26.6 cm; told none, 10.4 to 32.1 cm. On the owner's recording a hand behind a target faster than 3 m/s is 8.2 cm off with the runtime's velocity and 4.7 cm with the difference of the recorded positions. **So the order "velocity from the tracking, not from the difference of two poses" does not hold on this headset;** the source takes either (`tools.headset.runtime_velocity_share`; 0, the difference of poses, since that night: the owner's choice for the next launch, with the owner's eye there to confirm). For part 2: in free air the cap, the mass and the stiffness hardly move the hand; what they decide is contact, and they are tuned on that.
4. **The owner in the headset** (about 10 minutes): slaps, punches, pushes and shoves of the NPC at several speeds, recorded. **Done on 25 November 2026** (two sessions, 462 s; the answers are in "Part 1 of 6" above). The recordings are part 2's data and the first scenarios made from a person's motion. Also then: whether the hands are where the controllers are, and the look deferred from M3.

Decided for part 1 by the agent, on the owner's word to decide by the plan (each is the owner's to take back): recordings are JSON, one entry a frame (a minute of two hands is about 1.5 MB), the ones that scenarios use are kept under `Recordings\`; the hand follows the grip pose, not the aim pose; a recording replayed against a body that moves differently slides off it, as a scripted hand does, so a replay is a regression test only from the same start. Not decided, for the owner: when the headset session of step 4 happens (it happened on 25 November), and whether Meta XR Simulator is installed on this machine for the smoke test (while it is the active OpenXR runtime the headset does not start through SteamVR; it is switched back after each use).

Decided in step 2 the same way:

- **In the headset the player stands 80 cm from the character,** on the side of it the desktop camera starts on, facing it (`tools.headset.stand_distance_cm`). The plan's "where the desktop pawn starts" is 180 cm away in the test room, which is not arm's length; the direction is the desktop's and the distance is the plan's.
- **The squeeze is read as the engine's keys for the controllers' grip axes,** with no input asset: the OpenXR plugin makes an action of every controller key when the project gives it no mapping context, and the pawn's player input then has `OculusTouch_Left_Grip_Axis` and its like. The runtime chooses the profile, so the grip of every profile is asked and the largest counts. The engine calls this path deprecated in favour of mapping contexts given to the plugin before the session begins; it is taken because nothing reads the grip before part 2, where the hand's shape hangs on it and the path is looked at again.
- **A runtime that gives no velocity gets the difference of two poses,** counted for each hand and written into the log and the session's file, so that a session is still usable and nobody takes its recording for one made with tracked velocities.
- **A controller that is lost leaves its hand where it was last seen, at rest.** A pose that is given but not marked as tracked was followed at first; the first session showed such a pose wander a metre and a half and jump back 116 cm in one frame (a controller laid on a table, the headset off). **Owner's decision of 24 November:** such a pose is a loss, and a target never jumps: found again or jumped, the controller is caught up with at 1.5 m/s on top of its own speed (`tools.headset.catch_up_speed_mps`, `max_hand_speed_mps`). Added by the agent that night, so that a mark dropped for a few frames in a swing does not freeze a punch: a guessed pose is still followed for 0.15 s after the controller was last tracked (`tools.headset.estimated_follow_s`). Not yet seen in the headset. (Seen on 25 November: a hand out of sight behaves, by the owner's answer.)
- **No text in the headset** (owner, 24 November): the HUD was drawn across both eyes and could not be read.
- **A new take puts the character back and starts a new recording** (owner, 24 November), so that the ten minutes of step 4 give several recordings that each begin with a fresh body. Built on 24 November without the headset: both fists raised above the eyes with the grips held closed for a second in the headset (the grips are the buttons known to reach the game, the triggers did not; and closed grips alone would not do, since a person who punches holds both closed), the N key on the desktop; the controllers buzz. Each take is a recording and a scenario of its own, and replays within the check's limits (`Tools\record-replay.ps1 -Takes`: a frame, 0.7 cm, 2.6%), not to the digit as a session's first recording does: every second body put into a world that has had one stands 0.03 cm apart from the start, and what makes it so was not found. A gesture of the grips will not do once a closed grip is a fist that grabs (part 2); a button takes its place when the next launch has shown which ones arrive.
- **The target's velocity is the difference of two poses** (`tools.headset.runtime_velocity_share` 0; the owner's choice for the next launch, kept by the agent on the data: the hand is nearer its target and trembles no more). The owner's eye in the headset has the last word.
- **Toward part 2, built without the headset and changing no physics** (`docs/testing.md`): the hand has a frame of its own (x along the fingers, z toward the thumb), into which a tracked hand is turned from the grip pose by three tunable angles; a hand is a fist or open by its grip (desktop and scripted hands are fists); an open hand shows a flat plate, 18 by 9 by 3 cm, that collides with nothing yet (a body of its own since 25 November, `palm_collides` 1), for the owner to say at the next launch whether the palm faces as the real one does; the controllers vibrate with the hand's contact force. The open hand as a shape that collides, the fist's own mass, and the measures of a hand that is not a ball are part 2 proper, after that look.
- **A run in the headset is started only on the owner's word that the headset is on and SteamVR is up.** A launch that had to start SteamVR itself ended in a blue screen of the graphics driver and a reboot (24 November, 22:03); the scripts now refuse it (`docs/testing.md`).
- **The hand's body starts at the grip pose** (offsets of 0), which OpenXR defines as the middle of the closed fist; the first look in the headset sets them.

**What the next launch in the headset has to answer** (a few minutes, before the ten of step 4; the session prints most of it when it ends):

| Question | How it is answered |
| --- | --- |
| Which buttons of the controllers reach the game (the triggers did not). **Answered 25 November: all of them, the triggers too** | Press every button and stick once; the session's last lines name every key that arrived |
| What a hand does when the headset cannot see its controller. **Answered 25 November: it behaves (the owner), though the runtime never reported a controller lost** | A hand behind the back for a few seconds, and the headset taken off with the session running: the hand should stay where it was and come back at walking pace (`lost_frames`, `estimated_frames`, `catch_ups` of the session's file) |
| Whether the open hand's plate faces as the real palm does. **Answered 25 November: it does** | Look at an open hand and turn it: the plate should lie in the palm, its long side along the fingers. If not, say how it lies: `effectors.hand.grip_*_deg` |
| Whether the hand trembles now that its velocity is the difference of two poses | Hold the hands still, then move them slowly |
| The gesture of a new take (**still open on 25 November: not tried**; it did not happen by itself in 360 s of punching) | Both fists raised above the eyes, grips closed, for a second: the controllers buzz, the character is back on its feet. And it must not happen by itself while punching |
| The vibration of a contact. **Answered 25 November: it is felt** | Press a hand against the character, then strike it: stronger for more force, nothing in the air |
| The grab (tried by the owner in three sessions on 25 November and switched on for good) | Open hand on a forearm, close the grip, lift and pull; on the chest of the standing character, pull it along; knock it down and drag it with one hand and with two. The controller vibrates while the hand pulls. Say whether a hand takes hold where it looks as if it should (the reach is 3 cm), and whether the grip slips too soon or too late (45 cm) |

**Part 2 of 6, the hand: steps proposed by the agent on the night of 24 November 2026, for the owner to confirm.** Step 0 is built (the hand's own frame, fist or open by the grip, the open hand shown, the vibration, the body's events; above). **Where it stands on 26 November 2026:** steps 0, 1, 2, 3 and 5 are built and in use (the plate lies in the palm, by the owner's answer of 25 November; the open hand is a body, `palm_collides` 1; the fist has its blow, above); step 4, the fist's mass, cap and stiffness tuned on the recordings, is not done, and the part is not closed.

1. **The way the palm faces,** from the launch above: the three angles are set, and the plate's size is looked at.
2. **Two shapes of one hand. Built on the night of 24 November behind a switch that is off** (`effectors.hand.palm_collides`; `docs/testing.md`; on since 25 November). The fist stays the ball it is, with its code untouched, so every scenario of before keeps its hashes (65 of 65). The open hand is a second body, a box of the plate's size, that takes the ball's pose, motion, spring and place when the grip opens and gives them back when it closes; only one of the two is in the world's physics at a time, and a hand that never opens never has the second. (Of the three ways considered, this one needs nothing of the engine that the ball does not already use; one body with two shapes, or a box welded to the ball, would have changed the fist's bounds or its contacts' reports.) The runner's measures of a hand's penetration and tunnelling take the hand's own shape. Switched on by the owner after the plate has been seen to lie in the palm.
3. **Scenarios with an open hand. Four are in the suite** (`palm_slap_head`, `palm_slap_head_edge`, `palm_push_chest_both`, `palm_open_close`); a scripted hand's keys say `"grip"`. No tunnelling in 30 slaps on head, chest and forearm up to 19.6 m/s, 0.24 cm at most in the body. With them: `palm_slap_leg`, `strike_punch_shoulder` (a fist on the collarbone at 8.7 m/s) and `palm_close_on_chest`. The owner's own recording, replayed with open hands as bodies, goes through 72 s without a frame of tunnelling.
4. **The fist's own mass, the force cap and the stiffness, on the recordings of step 4** (`Tools\recording-report.ps1`: every hit with the hand's speed as it arrived, the impulse the body felt and the largest contact force). In free air these values hardly move the hand (step 3 of part 1); what they decide is what a strike delivers and how hard a hand pushes, and that is what is tuned.
5. **A grip that closes on a body** is told apart from one that closes in the air, as the flag part 3's grab starts from. **Built with the open hand's body:** a hand changes between ball and plate only where the other one has room, so an open hand that lies on something and closes stays as it is, and the closing is counted (`grips_on_body`, `last_gripped`; the expectation `effector_grips_on_body`).

**Part 3 of 6, grab and drag: step 1, the grab itself, built by the agent on the night of 24 to 25 November behind a switch that is off (on since 25 November)** (`effectors.hand.grab`; `docs/testing.md`, "M4 part 3, step 1"), for the owner to try and to confirm. A grip that closes with a simulated body within 3 cm of the hand takes hold of the nearest: a joint keeps the hand's own point and that body together, free to turn; the force is the hand's spring's, with its cap. It lets go when the grip opens, when the hand is left 45 cm behind its target for a quarter of a second (the grip slips), when the joint carries more than 450 N for a tenth of a second (torn open) and when what it held is gone. A hand that holds something collides with no simulated body. On the desktop the G key holds the hands open, so the grab can be tried there (`Tools\play.ps1 -Grab`; in the headset `-VR -Grab`); a session without a person checks it and a reset while a hand holds the character (`Tools\play.ps1 -Demo -Grab`, a step of the bootstrap). Nine scenarios `grab_*` and `Tools\grab-pulls.ps1` (93 pulls on seven bodies: the grab's joint stretches 0.02 cm at most, the body's joints 0.16 cm, the joint carries the spring's 300 N and no more on average) hold the plan's row: an arm is lifted, a standing body pulled by an arm comes along in steps, a fallen body is dragged 2 m by two hands and not by one. The 73 scenarios of before keep their hashes. Not done, and the order proposed for the rest of part 3: (2) what the body does when it is held (it does not feel a hold; the run and the session now tell it every frame which parts are held and how hard, `USandboxBodyController::TellHolds`, and it tells its listeners of a grab and a release, but it neither leans into a pull nor counts a hold as a press on a get-up yet); (3) a standing leg that is pulled does not come: measured, it is mostly the hand's 300 N against the 280 N it takes to slide a loaded foot, and a cap of 80 N on the pelvis's assist would let a thigh pulled forward bring the body along at no cost to the push matrix (not changed; the owner's to say); (4) one hand slows a get-up and two hold it: **measured that night on the stand with holding hands** (`Tools\getup-stand.ps1 -HoldHands`, three seeds: from one hand half the bodies pull free and 37 of 146 are on their feet within the 15 s it keeps its place, from two hands none; 141 and 140 stand in the end), so the rule holds with the grab as built and nothing was added for it (with the open hand as a body: 47 of 146 pull free and stand, 46 with `reactions.hold_felt`; since the led get-up of 26 November one hand no longer slows it, the first item of R2); (5) a body lifted by a hand; (6) the wrist's model. **Of these (5) has no situation to be in and (6) is N8 A's (25 November 2026), which closes part 3 but for (2) and (3); **those two on 25 November 2026 by `reactions.hold_felt` (the owner's decision)**; next is part 4.**

**The verbs and their scenarios, as of that night:** slap and punch (`strike_*`, `palm_slap_*`), push (`effector_push_chest_steps`, `palm_push_chest_both`, and to a fall `effector_push_chest_falls`), grab and drag (`grab_*`, with the grab switched on by each), knock down by hands (`effector_shove_knockdown_gets_up`: a hand that goes on through the body fells it as the hands are tuned; `docs/testing.md`). The kick has its effector and four scenarios since that night (`strike_kick_*`; a foot of 5 kg on a spring capped at 1800 N, values proposed by the agent from measurement: at 900 N a kick through the trunk drives the body back and it stands, at 1800 N it falls; 10 kg and 3500 N since 25 November), and on the desktop the F key kicks at what the camera aims at (a kick in the headset waits for a button). Without one: a held object (part 4), of which the first step is there: a scenario can put boxes with mass into its world (`"props"`), and four scenarios push one, lift and carry one with a grab, drop one on the character's head, knock the character over onto one, and take a stick by its end and swing it at the arm (`prop_*`; `docs/testing.md`); a thing that is held keeps its direction in the hand. Measured for the rest of part 4: the body has no support on a movable thing (on a plate it reads no foot on the ground and feels its own weight as a press), and a stick's blow is 2.5 N*s, not a hit, for want of a wrist's strength. The body's step, support from a thing, is built behind a switch that is off (`reactions.thing_support`; on since the owner's decision of 25 November): with it on the body stands on a movable plate as on the floor (the assist at 0.0052 of body weight), steps there after 80 N*s where without it it falls, and gets up there at the second attempt (its own fall onto the thing is told as hits: the rule's limits are listed in `docs/testing.md`); 90 of 95 scenarios are unchanged with it on, and the one with a hand that differs is a hand under a lying body.

- [ ] Every verb has a passing scenario
- [ ] Grab and drag scenarios meet the stretch and force-cap criteria (met by the nine scenarios `grab_*` and the 93 pulls of `Tools\grab-pulls.ps1` with the grab switched on by each; open until the owner has confirmed the grab and it is on. The grab is on since the owner's decision of 25 November; ticked at M4's gate)
- [ ] One binary runs flat and in VR, with VR-specific code confined to the target source (built in part 1, step 2: `FSandboxXRControllers` behind `ISandboxControllerTracker`, and a pawn that is the origin of the play space; open until it has run in the headset. It ran there on 24 and 25 November, `vr_check` to `vr_check3`; ticked at M4's gate)
- [ ] A recorded desktop session replays to the same outcome (a 72 s session in the headset, recorded from its first frame, does: `Tools\record-replay.ps1 -Recorded vr_check`, every figure the same; a desktop session by hand is still untried)
- [ ] The OpenXR path passes a smoke test in Meta XR Simulator
- [ ] Headset review: hands feel weighted, nothing launches, no discomfort

Held objects (FR-22), decided by the owner on 24 November 2026:

- **Blunt objects only:** bottle, stick, book, cushion, chair. Cutting, stabbing, ropes and cloth are out.
- **Grip:** a handle named in the object's spec draws the hand in when it is near; anywhere else the object is held where it was touched.
- **Overload:** the object lags behind the controller and sinks; two hands hold twice as much. The grip opens when the load stays above a limit for a fraction of a second, or when the hand is too far from its target.
- **Support or hit is read from the contact, not from the kind of object:** a steady force from below is support, a sharp impulse from the side or above is a hit. The body still does not know what touches it. A hand that lifts or presses must keep reading as it does now; that is checked, not assumed.

Criteria; the figures are proposals, set at the milestone's start:

- [ ] Take, hold, put down and throw: hand force stays at its cap, joint stretch under 3 cm, the thrown object leaves with the hand's speed (first figures of the night of 24 to 25 November, with a scenario's boxes: `prop_lift_box`, `prop_throw_box`, the box let go at 5 m/s lands 6 m away, the grab's joint stretches 0.000 cm; on 2 December, on the new body, the box of 2 kg leaves at 5.59 m/s from a hand at 5.10 m/s, 1.1 times, by the runner's new `props[].speed_at_release_mps`, and one of 5 kg is put down at 0.05 m/s; `docs/testing.md`, the eighth window)
- [ ] A stick strikes head, chest, shoulder and forearm at several heights with its end at up to 12 m/s: no tunnelling, and the impulse grows with the speed (not met; where it stands on the night of 24 to 25 November: a stick taken by its handle and swung at four heights and 3 to 7 m/s is held and does not go through, the body feels 13 to 53 N*s and tells of one hit in twelve, and what it feels does not grow with the speed; `docs/testing.md`; 25 November: behind `effectors.hand.strike_held`, on since the owner's decision with a hold of 5 times, it grows with the speed in three places of the trunk (20 to 30 N*s at 3 to 7 m/s; up to 9 m/s in three places of the trunk with nothing through it, at 11 m/s in one; not at the head)) On 2 December, on the new body, swung by a turning hand with its end at 3 to 12 m/s at four heights: nothing tunnels, a hit is told in 14 of the 16 swings of 5 m/s or more, and the sum still does not grow with the speed (16 to 23 N·s at the belly up to 7 m/s, 6 to 9 at 10 and 12: a fast stick glances off); `docs/recon/w8/stick_swing.py`.
- [ ] One hand lags under a 5 kg chair and two hands lift it; a stuck or overloaded object is let go and nothing launches (first figures of that night with a crate of 40 kg, which is what one hand of 300 N cannot lift: one hand is left behind and its grip slips, the crate does not move; two hands lift it 53 cm at 169 N each; `prop_lift_heavy_*`. A thing of 5 kg one hand lifts as it is tuned) On 2 December, on the new body, a box of 5 kg: one hand 1.3 cm behind its target in the median while it holds (3.1 at most), two hands 1.1 (1.7); the crate of 40 kg one hand cannot move and two lift 53 cm.
- [ ] Standing on a stick or propped on a movable chair, the body does not flinch and the contact counts as support; a blow with the same object counts as a hit (the rule is on since 25 November 2026 and held on a plate, a box and the room's furniture; a stick under both feet is stood on (`prop_stand_on_stick`), a plate that rides at 0.3 m/s without a step (`prop_ride_plate`); a chair leant on was not run by itself)
- [ ] Scenarios without movable objects keep their hashes; the stand of 50 falls is repeated with movable furniture on three seeds (**met on 25 November 2026 with a table of 30 kg and a chair of 5 kg of a room's spec: 50, 49 and 50 of 50, against 50, 50 and 49 with them static**; before that 150 of 150 with things of a scenario; `docs/testing.md`) On 2 December, on the new body, at the table and the chair with them movable: 48 of 48 on three seeds, 44 at the first attempt (`getup-seeds.ps1 -FurnitureRoom movable_room -Only "table,chair"`).

**Moved here from `CLAUDE.md` on 26 November 2026**, when its status paragraph was cut to a few lines (the owner's decision): the figures of M4 that this section did not have yet.

- **The blow carried 40 cm.** A fist that comes at 3, 4 and 5.5 m/s is 51, 101 and 120 N·s into the chest, 60, 127 and 154 into the belly and 20, 41 and 47 into the head; one of 5.5 m/s, and the desktop's of 8, fells the body, and the body steps. An open hand at 4 m/s is 7 to 9 N·s. In the owner's first session with a blow (`vr_check2`) the punches were 8 to 34 N·s: the hand was open most of the time and stopped at the surface.
- **The grab's joint and the head's knockdown.** The grab is a joint at the hand's own point (`FSandboxGrabJoint`). A hit on the head knocks an upright body down from 35 N·s: a kick does, a punch, at 27 N·s at most, does not. (Corrected on 26 November 2026, the review of the audit: 27 N·s was a fist carried 25 cm; carried 40 cm, a fist of 5.5 m/s brings 47 N·s into the head and fells the body, `docs/testing.md`, "The punch, how far a fist is carried".)
- **The kick on the desktop.** It comes up to the height of its point and is thrust level through it (`tools.kick.chamber_cm`); the F key kicks at what the camera aims at (`tools.kick.*`); a desktop session's rig and its recordings have the foot as a third effector; at rest the foot is held with 40 N, and a kick reaches 150 cm at most (`tools.kick.reach_cm`).
- **Things in the hand.** A thing that is held keeps its direction in the hand (`effectors.hand.grab_hold_*`) and is taken by its handle if it names one (`"handle_cm"`). The run and the session tell the body what is held (`FScenarioStage::TellBodyOfHolds`), and it tells its listeners; with a hold felt as a push that is kept up (`reactions.hold_felt`) a pulled thigh or calf is followed by a step in 9 of 24 pulls (2 before). A thing in the hand strikes as a fist does (`effectors.hand.strike_held`, `strike_hold_scale` 5): 21, 25 and 30 N·s at 3, 5 and 7 m/s into the trunk (`prop_stick_blow_torso`), to be tuned after the owner's look in a session.
- **Furniture with mass and things that carry the body.** A room spec's piece can have a mass (`mass_kg`; `Specs/rooms/movable_room.json`, scenarios `room_movable_*`); the stand among movable furniture (`Tools\getup-stand.ps1 -FurnitureRoom movable_room`) is 50, 49 and 50 of 50, and 49, 50 and 49 with the head as its own body. The balance goes with what carries the body (`CarrySupport`: a plate moving at 0.3 m/s is ridden without a step; `prop_ride_plate`, `prop_stand_on_stick`; the event `prop_move`).

**Added on 27 November 2026, the owner's FR-44 to FR-47** (placed by the owner's decision 40, [`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts),
with the rest of M4). The player's side of them is M4's rest: part 3's grab carries the yank, the pull along and the lift with two hands;
part 5 brings the kick to the headset by a button and aims the desktop's kick at a leg; the lift's effort shows as the hands' lag
behind their targets and the controllers' vibration by the force the grab carries (how much two hands may lift is decision 46,
measured first); a throw is a swing of both holding hands and the grips opened, its strength the hands' own (their caps and their
speed), never a blow given by a rule. The body's side (the arm that gives, the legs that follow, the outcome of a kick at a leg) is
R4's and R5's. New scenarios (3 December 2026: `grab_yank_arm_fast`, `grab_pull_along_wrist` and the three `grab_throw_*` made; `kick_leg_*` and `grab_lift_two_hands` not, the sweep table is `Tools\kick-table.ps1`): `grab_yank_arm_*`, `grab_pull_along_*`, `kick_leg_*`, `grab_lift_two_hands`, `grab_throw_standing`,
`grab_throw_lying`, `grab_throw_rising`; and two tables made from them, measured again on R4's body: the pull table (`Tools\grab-pulls.ps1`
with an outcome for every pull and C28's and C29's figures) and the sweep table (C30). Criteria, proposals:

- [ ] A yanked arm gives before the body, and a fast or hard yank can fell it (C28; the pull table)
- [ ] Pulled along at walking pace, the body steps after the pull and does not fall (C29)
- [ ] A weak kick at a leg is stood and a medium or strong one fells, by a table the owner sets (C30, decision 43)
- [ ] Two hands lift as decision 46 says, with the hands' lag and the vibration showing the load, and nothing launches (C31)
- [ ] A throw goes the way of the swing, standing, lying and getting up (C32)

### M4b: The NPC's own actions (duration set after its first step)

Added by the owner on 24 November 2026 (FR-19 to FR-21), between M4 and M5, so that M5's soak, motion sign-off and packaging are done once. The body stays fully simulated (FR-18): a recorded clip is a target for the muscles (and, within the budget the owner sets for the action, for the authority's springs: `docs/active-ragdoll.md`), and a hit, a push or a grab is answered at every moment of an action. What chooses an action asks the body's controller for it and writes nothing to the body. Every action can also be asked for by a scenario event. The NPC's hand gets a target at a point of the world, as the foot has one (`SetFootTarget`): for the chair, and for gestures later.

It needs four things from M4: furniture with mass, the capped grab constraint, the difference between a movable thing that supports the body and one that hits it, and the corrected wrist. (26 November 2026: the first three exist. The wrist moved to N8 A on 25 November and was no-go, so what M4b's hands need of it is asked again when M4b begins. M4b comes after R4, R5, R6 and R7, on the soft body and led within the budgets R7 leaves: `docs/active-ragdoll.md`, section 8.)

1. Walking: straight, turning, stopping, pushed on the way.
2. A path through the room around the furniture.
3. Sitting down and standing up. The balance sense takes the seat as support (today it takes the feet only).
4. The table: crawl out or overturn it, by its weight and the room around it.
5. The fallen chair: first lying on its side or back, then any way. Fallback after a bounded number of tries: another chair, or stay standing.
6. All together, from random falls.

**Added on 27 November 2026, the owner's FR-52 and FR-53** (placed by the owner's decision 40, `docs/active-ragdoll.md`):

0. **The seated body first** (FR-53): the NPC begins seated on the chair at the table (a seated start, the pose from the sample's bench
   clips, the seat as support in the balance sense), with an authority of 0, since sitting still is not an action led within a budget;
   then the three verbs of FR-53: its head struck on the table or pressed to it and held (it is a hold: the hands push on the table and
   the body struggles), the chair kicked out (it falls on its backside or its back, R3's sitting fall), the table pushed forward (it goes
   over with the chair). A seated body that is approached from behind does not see it (`perception.view_half_angle_deg`).
7. **The commands that are actions** (FR-52): jump (hops in place, by the muscles alone on R4's legs; refused while held, pressed, lying
   or within reach of furniture), sit down, stand up from the chair, come here, step back, turn round; told and recorded as R10's commands
   are, and answered with done, refused or interrupted.

Clips: Epic's Game Animation Sample has walking, and sitting down on, sitting on and getting up from a bench. None for crawling, lifting or overturning was found; those are written as poses, or a clip is proposed to the owner under the rule for paid content.

Criteria; the figures are proposals, set by the owner at the milestone's start:

- [ ] From random places and headings it walks to a point across the room around the table: at least 95% of 50 runs arrive without falling
- [ ] Pushed while walking with 30 N·s it stays up; felled, it gets up and goes on
- [ ] Sits down on a standing chair, stays seated 60 s and stands up: at least 90% of 50
- [ ] Sets a fallen chair on its legs and sits down: at least 80% of 50; otherwise it gives up after a bounded number of tries
- [ ] Under the table after a fall: at least 90% of 50 end standing clear of it
- [ ] Knocked down, with the chair standing or fallen at random: at least 80% of 50 end seated
- [ ] Hit, pushed and grabbed in the middle of every action it answers and nothing blows up; the assist's share is recorded for each action
- [ ] Seated (FR-53, C40): the seat carries 60% or more of the weight; a head pressed to the table stays there while pressed and the body struggles; a chair kicked out drops the body on its backside or back with the head under C16's limit; a table pushed 30 cm takes the body over with its chair; each in 45 or more of 50 seated starts
- [ ] Jump on command (FR-52, C39): the feet 5 cm or more off the floor, landing standing, 2.0 to 2.9 hops a second; refused with its reason where it cannot
- [ ] The owner signs off films of every action

### The natural body: a track beside the milestones (proposed on 25 November 2026)

Asked for by the owner on 25 November 2026: a body that behaves and reacts as a real one does, with live interaction and live reactions. The body passes every gate so far, but nothing measures whether it moves like a living person, and several things say it does not yet: it answers a hit in 11 ms where a person needs 70 to 110, its ankles are about twice as stiff as a person's, it does not see a blow coming or feel a hold, it falls without reaching for the floor, lies without a motion, and gives the same answer to the same push every time.

**The whole plan is `docs/natural-body.md`** (in Claude Docs: the tab "Natural body"): seven rules that define "natural", nine proposed requirements (FR-24 to FR-32), 26 criteria with the human figures they rest on and their sources, and nine parts, each with its design, tuning names, scenarios, what must not change, risks, steps and what closes it. **N1 is done (25 November 2026): no behaviour changed, every run measures how natural it is, `Tools\natural.ps1` is the scorecard and its first report, "before the track", is in `docs/testing.md` (of 26 criteria 3 within the proposed limits, 14 outside, 9 not measured yet). The reconnaissance before N8 and N2 is done too (25 November 2026, no behaviour changed: close-ups of hands and skin, and where the jumps of C25 come from). Every figure in a criterion is the owner's to set.** **In the night of 25 to 26 November 2026, the owner away, N8 A and B were built and N2, N3, N6 and N4 begun, each stopped at a limit it did not meet, and N5's first two steps (perception that judges, the gaze) built; everything is behind switches that are off or in physics assets beside today's, with the baseline's hashes, and is for the owner to confirm** (`docs/natural-body.md`, `docs/testing.md`, the sections of that night). The track's own order (the owner's of 25 November 2026) is **superseded by the one order of the project, `docs/active-ragdoll.md`, section 8** (26 November), which also says where each part went.

| Part | What it builds | State on 26 November, and where it went |
| --- | --- | --- |
| N1 | Measures of naturalness and a scorecard (`Tools\natural.ps1`); changes no behaviour | **Done**; the measuring base of every R part |
| N8 A, B | The head as its own body; fingers that are posed | The head is **the default body since the owner's decision of 26 Nov**; the wrist no-go; the fingers behind a weight of 0, shown to the owner in R2 and R3 |
| N2 | Weight carried by joint torques, softer springs, the assist delivered as torques of the legs | Four of the jumps' repairs on since the owner's decision of 26 Nov, `settle_smooth` off; the weight torques not usable yet. Goes to R4 and R7 |
| N3 | Strength joint by joint and a tone that rises and falls | Values, tone, brace, daze, all neutral; the caps miss the stand. Goes to R4; the daze is dropped |
| N6 | The fall with an aim: a hand target, arms that reach and brake, the head kept off the floor | The hand target built; the reach kept off by the owner's decision of 26 Nov (falls come to rest late). Goes to R3 |
| N4 | Mechanics, then reflex, then intent, at a person's delays | The reflex's clock behind a switch; put off by the owner on 26 Nov. Goes to R4; the hand to the struck place to R5 |
| N5 | Perception: gaze, bracing before a blow that is seen, the answer to a hold | Perception, gaze, anticipation and the guard behind switches; in the session with `play.ps1 -Perception` since the owner's decision of 26 Nov. Goes to R5 (upright) and R6 (lying) |
| N8 D | Toes, as an experiment | Put off on 25 Nov; decided yes or no before R4 |
| N7 | Life on the floor and a get-up that never holds a pose | About 25 variants of the clip-following get-up on 26 Nov, none taken. Goes to R1 and R2 (the get-up), R6 (the floor), R7 (the pull down) |
| N9, N8 C | Variation from a seed; skin at twisted joints | Not begun. N9 goes to R9, with variation from physics; N8 C to M5 |

Fifteen decisions of the track are listed in its plan; how each stands since 26 November is written there.

**The second architecture of the active ragdoll (proposed on 26 November 2026, on the owner's request; `docs/active-ragdoll.md`, the tab "Active ragdoll 2").** An audit of the body found seven causes of its mechanical look (one spring that both carries weight and tracks the pose; a root with no actuator and no plan of contacts; too little recorded motion; instant, discrete decisions; limbs that chase points of the world; gates cut around the stiff body; one class for everything), and that neither Euphoria in Rockstar's games nor Epic's sample for 5.8 gets a body up by simulation. The design keeps the body simulated at every moment and adds an explicit, capped, measured authority of a whole-body reference over it, a motion library matched by the body's physical state, a fall driven as the references drive it, a soft upright body on feed-forward torques, and behaviours as separate classes. Parts R1 to R9 take the natural-body track's criteria and replace its order; the requirements FR-33 to FR-41 and the criterion C27 are there. **R1, the led get-up, is on since the owner's decision of 26 November (`getup.carry` 1; the owner: the led get-ups look natural):** 3.2 s instead of 5.0, no pauses but the 0.6 s in which the muscles come up, 149 of 150 standing and 139 at the first attempt instead of 150 and 130, at the price of 1.16 of the body's weight from the world instead of 0.28; a hit of 60 N·s lets the body go, a press takes the pull away in proportion, two hands hold, and one holding hand no longer slows it (open, the first item of R2). Baseline `led`: 15 scenarios with a get-up have other hashes than `n2`; the suite is 126 of 127. **The owner's decisions of the same day** (`docs/active-ragdoll.md`, section 10): authority is a rule with budgets (0 for a body that stands, flinches, staggers, falls or lies; the get-up what it takes now, then down); the order is R2, R3, the rest of M4 and its gate, R4 with new tables (R8 a spike beside it), R5, R6 and R7, M4b, then R9 (M4b's place against R5 to R9 decided later the same day); every R part is judged by the push matrix, the knockdowns and the stand on three seeds as "no worse without a reason written down", with a video for the owner; the natural-body track's parts are placed in the R parts; the dead switches go in a clean-up at R2's step 0. The order is written once, in section 8 of that document. (`getup.carry` went with the clip-following path on 27 November, below: the led get-up is the only one.)

### R2, R3 and R10 as built (26 to 28 November 2026)

The record of the second architecture's parts after R1 is in
[`docs/history/milestones.md`](history/milestones.md#r2-r3-and-r10-as-built-26-to-28-november-2026), moved whole on 29 November
2026. What each part of the living body builds is added under the next heading as it is done.

### The living body: the owner's review of 29 November 2026 and the plan L1 to L8

On 29 November 2026 (midday), with no code changed, the owner asked what a natural body is; the answer was a list of 71 rows (how
the body moves, its answer to a blow by place, how it falls, gets up, protects itself and lies), each with the criterion it rests on
or marked new. The body of commit `fb93c07` was held against it: 24 rows met, 22 in part, 18 not, 4 built and switched off, 3 with
no measure. Then the engine was run: 57 films of the stance, 20 blows by place, 18 falls, the get-ups, the covers and the lying
body, with every body's place read from each film's trace; and five trials by tuning alone (R3's catch, the same with stiff arms, a
person's delays, the breath, soft arms and neck). The owner looked at them and said of each what reads as a living body; the trial of soft arms and neck alone was not judged, the question as put not being clear.

What came of it: FR-56 to FR-61 above, in the owner's words; decisions 95 to 105 of `docs/active-ragdoll.md`; the criteria C41 to
C51 and the list with every row's fate in `docs/natural-body.md`; the figures in `docs/testing.md`; the films on
https://claude.ai/artifact/XoDrurLogQPQ85ynAz8KPf; the scripts in `docs/recon/living/`. Two things changed how the work is done.
The eye decides what is work: the stance, half of the blows by place, the falls backward, the knockdown, the lying pose and most of
the get-up look natural to the owner as they are, and nothing is built for them, whatever the list asked. And a figure that moves is
not a picture that changes: R3's catch, which spared the head on the scorecard, made no difference the owner could see, so every
part is passed by the owner's yes on a film of two halves and its figures only bound it.

The plan is [`docs/active-ragdoll.md`, "The living body, L1 to L8"](active-ragdoll.md#the-living-body-l1-to-l8): each part with
what the owner said, what the body does today, the design, its scenarios and measures, what must hold, the risks and the steps.
What each part built is added here by date as it is done.

| Part | What the owner will see | State |
| --- | --- | --- |
| L1 | A body that lies breathes | Done on 29 November 2026: `behaviour.breath` on by the owner's yes on two films (decision 110) and `behaviour.breath_front`, the breath of a body whose front looks at the floor (decision 111); it began with twelve films of what the owner had not seen (decisions 108, 109) |
| L2 | A push into the chest is stepped off, the other foot follows, the stance is gathered; a new baseline and the owner's push table | Built and on since 29 November 2026 (night), under the owner's delegation; eight films wait for the owner (answered on 30 November, decisions 115 to 126) ([Status](#status)). Found on 30 November: the step from 30 N·s holds for a blow, and a shove spread over 0.05 to 0.1 s is stepped off only from 40; `balance.chosen_step_push` counts a new contact's first window whole, with which the matrices of pushes over time pass the owner's table: on since 30 November (decision 144). And the suite's largest command jump (439 N·m) is the start of a step in a tilted body: `balance.step_ease_tilt_deg_per_s` brings it to 352: on at 250 since 30 November (decision 130) |
| L3 | The hand of the blow's side takes hold of the struck place with its palm, standing and on the floor | Begun on 29 November 2026 (night), nothing on: built behind switches at 0, ten films with the owner; the flat hands it needs are the body since 30 November (decision 129) ([Status](#status)). **Done:** on since 30 November (decision 170) |
| L4 | A struck part moves with the blow in every state | Begun on 30 November, on the floor: a measure of the struck part's travel (`control.blows`): a lying head struck from a side goes 0.63 to 0.67 of a standing head's travel, which is the film the owner called not moving, a trunk 0.8; the give of a lying body behind `reactions.lying_flinch` (0) brings the head to 0.9, and the films' halves hardly differ to my eye; the owner's look first. Built in two halves, on the floor with L3 and while getting up with L6 (the owner's choice of 29 November, afternoon). **Done** (3 December 2026): the half on the floor by decision 142 (`reactions.lying_flinch` stays 0, the struck place held by L3's palm), the half while getting up on since 1 December (decision 190, `getup.hit_frees_part` 1) |
| L5 | The fall onto both hands, turned to the floor | Step 1 measured on 30 November (nothing acts on it): the sign of a fall, the capture point 60 cm outside the support, comes 0.33 to 0.39 s before the fall is called after a blow of 200 N·s and 0.02 to 0.04 s after a shove by two hands, the plan's worst case (`control.fall.sign`); a first trial by tuning alone (R3's catch with arms four times as stiff under a person's torque cap) has C14 to C17 within their limits for the first time (the head strikes in 9% of the falls by hand for 55%), seven films with the owner; nothing switched on, R3's switches stay at 0 until it lands. **Done:** on since 30 November (decision 174) |
| L6 | A get-up that starts without a jerk | Step 1 measured on 30 November (`control.get_up.first_seconds`: over 155 get-ups a hand at 2.77 m/s in the median, 33 cm in the first 0.3 s; and the jerk as a figure, the largest change of a hand's velocity between two frames over the first 0.6 and 1.2 s). Step 2, two trials behind `getup.start_order` (0): the start crossed part by part within today's 0.6 s, which moves the jerk later more than it removes it; and the plan's design, the body gathering itself part by part over 1.2 s while the clip's clock waits (`getup.ease_s` and `start_order_s` 1.2), which about halves it in the get-ups that begin by a clip (a hand 28 m/s² for 50) for 0.6 s more of every get-up; it is not ready to switch on (ten scenarios of the suite fail with it, most of them scripts timed to today's get-up; two targets step 139 and 167 degrees; one pose held 2.98 s on seeds 1 to 3 where today has none). Nearly half of the stand's get-ups begin with a roll, twice as abrupt and hardly reached by either trial: step 3 is the larger half. Six films with the owner. Not begun: the start from a side and the roll's, the struck part freed while getting up (a head struck while the body gets up goes 0.13 to 0.34 of a standing head's travel). **Done:** the gathered start on since 30 November (decision 175), the struck part freed while getting up since 1 December (decision 190); and (3 December 2026) the roll's start since 1 December (decision 177, `getup.roll_side_deg` 60), the staged roll (decisions 194 and 195, `getup.roll_staged` 1, `getup.roll_way` 2) and the first second (decision 197, `getup.start_knees_first` 1) |
| L7 | A guard of the face that reads as one | **Done:** both forearms turned back by the owner (decision 187); the guard graded by the fist's distance on (`perception.guard_graded` 1, decision 215), in a session with `-Perception` |
| L8 | The gate in the headset; what was put off goes back to the owner | **Done:** the owner's session in the headset on 1 December (decision 193) |

### M5: Photoreal at 90 FPS (2 to 3 weeks)

Final room art and lighting bake, character shading, soft-tissue motion, impact audio, performance tuning and packaging.

Also simple facial expressions (FR-23), three or four ready ones chosen by the impulse and the body's state, added to the work on the face. Their cost in the frame is measured before they stay.

- [ ] 99th-percentile frame time at or under 11.1 ms in the headset during the standard interaction scenario
- [ ] Desktop holds 120 FPS at 2560×1440
- [ ] 10-minute soak is clean and get-up succeeds in 95% of runs
- [ ] The packaged Win64 build runs outside the development environment
- [ ] Visual sign-off on room, character and motion

**After M5, ideas without dates** (owner, 24 November 2026): talking to the NPC through a language model (speech, lips, gaze) and health. Neither is planned; M4's events and the rule on who writes to the body keep them possible.

## Risks and open questions

The technical risks sit in the Hardest problems table. What remains are assumptions the research could not confirm and decisions that are yours.

### Assumptions to verify

| Assumption | Why it is uncertain | Verified at |
| --- | --- | --- |
| The MetaHuman licence permits this use | The EULA text could not be retrieved; no violence clause is known, and the licence grants no likeness rights | Confirmed: the owner read the licence on 22 November 2026 and accepts it |
| Unreal Build Tool finds Visual Studio 2026 without editor settings | One 5.8.1 user needed to set a preference in the editor first | M0 |
| Fixed-timestep flags (`-UseFixedTimeStep`, `-FPS`, `-deterministic`) behave as expected in 5.8 | Long-standing flags, not re-confirmed against current docs | M0 |
| Skeletal animation and physics evaluate fully under `-nullrhi` | Extrapolated from dedicated-server behaviour | M0 |
| Lighting can be baked by commandlet | Confirmed on 22 November 2026: the test room bakes by commandlet with no errors | M1 |
| A MetaHuman in stereo fits a 2 ms GPU share | No published measurement exists | M1 |
| Generator code can set every constraint limit and profile | Engine APIs exist, but coverage for this spec is untested | M1 |
| Segment mass fractions for trunk, head and arms | Not checked against the original paper | M1 |

### Decisions for you

- [x] **Does the NPC depict a real person?** A recognisable likeness raises likeness-rights and store-policy questions and changes the character pipeline. The plan assumes a fictional character.

  Decided 22 November 2026: a fictional character, for now. Revisit before any change toward a real likeness.

- [x] **Which headset is the reference?** Quest 3 over Link or Virtual Desktop adds video-encoding load; a native PCVR headset does not. It sets the resolution in every performance gate.

  Decided 22 November 2026: PlayStation VR2 through the official PC adapter. It runs on SteamVR, which is installed and is the active OpenXR runtime on the development machine. The link is DisplayPort, so there is no video-encoding load. The panels are 2000×2040 per eye at 90 or 120 Hz; SteamVR's actual render target is larger than the panel and is read from SteamVR at the M1 gate.

- [x] **Private prototype or public release?** Release brings content-rating and licence checks that a private build can skip.

  Decided 23 November 2026: a private prototype for now; the question is decided again before M5. Third-party content is taken only under licences that allow publishing, so that a release stays possible.

- [x] **Budget for paid content.** Character Creator 5 is about $299; animation and interior packs vary. The plan works with free sources but paid packs save time.

  Decided 23 November 2026: free sources by default. When a paid pack would really save time (a recorded get-up clip at the M3 gate, for example), the agent brings the pack, its price and its licence, and the owner decides.

- [x] **Agent permissions.** May agents install software, run multi-hour sweeps unattended and commit directly, or should each be approved?

  Decided 23 November 2026: long runs (sweeps, the 50-fall stand) start without asking, in the background, with a report. Installing software needs the owner's consent. Commits only on the owner's command, to `main`; no push unless asked.

- [x] **Should the NPC walk and act on its own, and when is it built?** It reverses the non-goal on locomotion.

  Decided 24 November 2026: yes (FR-19 to FR-21), as milestone M4b between M4 and M5. After M5 was the alternative; it would have meant repeating M5's soak, sign-off and packaging. Walking alone right after M3 was the other.

- [x] **NPC build.** The spec defaults to an 80 kg adult male; mass and proportions change every tuning value.

  Decided 23 November 2026: the 80 kg adult male, as built.

## Sources

Research was done on 22 November 2026. Forum threads are anecdotal and are marked as such where the plan relies on them.

**Engine and physics**

- [Unreal Engine 5.8 release notes](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) and [release thread](https://forums.unrealengine.com/t/unreal-engine-5-8-released/2729274); [5.8.4 hotfix](https://forums.unrealengine.com/t/5-8-4-hotfix-released/2842775); [5.9 Preview thread](https://forums.unrealengine.com/t/2852840)
- [UPhysicsControlComponent API](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/PhysicsControl/UPhysicsControlComponent?application_version=5.8)
- [Physics constraint reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-constraint-reference-in-unreal-engine?application_version=5.8) and [physics project settings](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-settings-in-the-unreal-engine-project-settings?application_version=5.8)
- [Chaos Visual Debugger: recording to file](https://dev.epicgames.com/documentation/en-us/unreal-engine/recording-to-file?application_version=5.8)
- [Game Animation Sample updated for 5.8](https://www.unrealengine.com/tech-blog/download-the-latest-game-animation-sample-project-now-updated-for-ue-5-8)
- Forum: [async physics and Physics Control](https://forums.unrealengine.com/t/async-physics-and-physics-control/2838779); [Chaos determinism](https://forums.unrealengine.com/t/chaos-physics-determinism/151350)
- Alternatives reviewed: [UnrealJolt](https://github.com/Yadhu-S/UnrealJolt), [URLab (MuJoCo)](https://github.com/URLab-Sim/UnrealRoboticsLab)

**Active ragdoll practice**

- [Physical animation in Jedi: Fallen Order](https://gamedeveloper.com/programming/leveraging-physical-animation-to-sell-force-powers-in-i-jedi-fallen-order-i-)
- [Landfall on physics in TABS](https://gamedeveloper.com/design/how-landfall-games-finds-the-fun-in-physics-engines)
- [Boneworks physics design](https://gamedeveloper.com/design/how-classical-game-mechanics-and-physics-converge-in-vr-hit-i-boneworks-i-)
- [Half Sword developer interview](https://store.epicgames.com/news/how-half-sword-makes-bloody-brutal-medieval-combat-feel-real)
- [Epic: physics-driven animation](https://dev.epicgames.com/documentation/unreal-engine/physics-driven-animation-in-unreal-engine)
- [Capture point, Pratt et al. 2006](https://www.cs.utexas.edu/~shivaram/readings/b2hd-PrattCDG2006.html); [SIMBICON](https://www.cs.ubc.ca/~van/papers/Simbicon.htm); [DReCon](https://montreal.ubisoft.com/en/drecon-data-driven-responsive-control-of-physics-based-characters/)
- [HurricaneVR: tuning physical hand strength](https://cloudwalker2020.github.io/HurricaneVR-Docs/manual/rig/pdstrength.html); [VRPuppetHands](https://github.com/szanuj/VRPuppetHands)
- [Segment masses after de Leva](https://pmc.ncbi.nlm.nih.gov/articles/PMC9602786/table/healthcare-10-02054-t005); [joint range of motion](<https://wikem.org/wiki/Joint_ROM_(Table)>)

**Rendering and VR**

- [Nanite and Lumen for XR](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-and-lumen-for-xr-in-unreal-engine); [features by rendering path](https://dev.epicgames.com/documentation/en-us/unreal-engine/supported-features-by-rendering-path-for-desktop-with-unreal-engine); [XR performance features](https://dev.epicgames.com/documentation/en-us/unreal-engine/xr-performance-features-in-unreal-engine)
- [GPU Lightmass](https://dev.epicgames.com/documentation/unreal-engine/gpu-lightmass-global-illumination-in-unreal-engine)
- [NVIDIA DLSS plugin archive](https://forums.developer.nvidia.com/t/nvidia-dlss-unreal-engine-plugin-archive/377564)
- Forum: [instanced stereo in 5.8](https://forums.unrealengine.com/t/instanced-stereo-deferred-rendering-broken-in-5-8/2736359); [Lightmass issues in 5.7](https://forums.unrealengine.com/t/5-7-lightmass-issues-crashes-and-bugs/2694991)
- [UE 5.8 performance highlights, Tom Looman](https://tomlooman.com/unreal-engine-5-8-performance-highlights/)
- [Command-line arguments reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-command-line-arguments-reference)
- [Meta XR Simulator](https://developers.meta.com/horizon/documentation/unreal/xrsim-getting-started/)
- [MetaHuman licence](https://www.metahuman.com/license); [MetaHuman Creator Python scripting](https://dev.epicgames.com/documentation/metahuman/metahuman-creator-python-scripting-in-unreal-engine)
- [Megascans free on Fab](https://80.lv/articles/entire-quixel-megascans-library-now-available-for-free/); [Poly Haven API](https://github.com/Poly-Haven/Public-API); [ambientCG API](https://docs.ambientcg.com/api/v3/)

**Toolchain and automation**

- [Visual Studio setup for Unreal](https://dev.epicgames.com/documentation/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine); forum: [MSVC 14.51 and 5.8](https://forums.unrealengine.com/t/ue-5-8-fails-to-compile-with-visual-studio-2026-hash-map-missing-source-fix/2732357), [VS 2026 detection](https://forums.unrealengine.com/t/5-8-1-project-fails-to-build-with-visual-studio-2026/2743331)
- [Editor Python scripting](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python); [running automation tests](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine); [CQTest](https://dev.epicgames.com/documentation/unreal-engine/cqtest-test-framework-for-unreal-engine)
- [Unreal MCP in the editor](https://dev.epicgames.com/documentation/unreal-engine/unreal-mcp-in-unreal-editor?application_version=5.8)
- Forum: [editing physics assets via Python](https://forums.unrealengine.com/t/editing-physics-assets-via-python/142027); [Animation Blueprints via Python](https://forums.unrealengine.com/t/creating-animation-blueprints-control-rigs-using-python-scripting/136188)
- [Using Claude Code with Unreal Engine](https://store.algosyntax.com/tutorials/unreal-engine/how-to-use-claude-code-with-unreal-engine/)

<!-- removed: getup.carry getup.match getup.pelvis_follow_s push_thigh_200_falls -->
<!-- removed: getup.clip_* -->
<!-- removed: getup.pressed_* -->
<!-- removed: getup_*_yields -->
<!-- removed: getup_match_* -->
<!-- removed: getup.hold_by_body getup.hit_by_impulse balance.ankle_side_gain behaviour.lower_end_cm -->
<!-- planned: grab_lift_two_hands grab_throw_* -->
<!-- planned: grab_yank_arm_* -->
<!-- planned: grab_pull_along_* -->
<!-- not-names: vr_check* head_switch -->
