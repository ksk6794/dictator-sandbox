# What is in force today

The owner's decisions as they hold today, by theme, drawn from [the register](decisions.md) on 6 December 2026 by his word (decision
433). The register stays the history and this page changes none of it: no row is reworded, merged or removed, and no decision is taken
back or put right here. The page was drawn at decision 432 (commit `b13e527`) and stands at decision 596 (its status table and counts held to the register by `Tools\check-links.ps1` since AQ-31, decision 556); a later decision that changes a rule names the
line it changes, and the line is brought up to it.

A line is one rule: what holds; "By:" the values with today's figures, or the file that holds it; "Decisions:" the rows that give it,
the latest first. The figures were read in `Config/Tuning`, `Specs`, `Config/HeadsetCVars.txt`, the tools and the scenarios at that
commit, and brought up to each later decision's since, to decision 596. Where a line and the register or the files disagree, the register and the files hold, and the line is a fault of this page.
The two rows that carry the number 390 are called 390a (the headset's values) and 390b (the side-lying turn kept on `d384_side`); T1
to T15 are the natural-body track's own decisions, the register's second table. The faster checks keep their own decisions 1 to 13 in
[`docs/fast-checks.md`](fast-checks.md#owners-decisions); they are not repeated here.

How it was made: the register was read in eleven blocks by readers who had the rows themselves and wrote, for each row, its rules, its
status and the rows it revises or is revised by; seven more drafted the themes and held every value a line names against the files;
another held the themes against each other. After the work every old row of the register was compared byte for byte with its text
before it.

- [Rules in force, by theme](#rules-in-force-by-theme)
- [Not to be offered again](#not-to-be-offered-again)
- [Open](#open)
- [Questions: decisions that disagree, and decisions against the files](#questions-decisions-that-disagree-and-decisions-against-the-files)
- [The status of every row](#the-status-of-every-row)

## Rules in force, by theme

### 1. Authority, the order of work and how a part is passed

**What the body may be pulled by**

- A standing body led through a recorded clip has the carry's share its scenario gives it; a hit or a shove that reaches the drop's sum ends the lead in that tick, but for a hit in the middle of a led step, which the lead, weakened, finishes through its recorded stop (section 5); a pull walk that a hand still drives goes on to its stop (442, kept by 455). By: `FSandboxBodyFeel::Frame` and `FSandboxBodyStateFlow::LeaveState` (no switch since decision 592), `balance.clip_lead_drop_ns` 20, `balance.clip_lead_finish` 1, `balance.clip_lead_assist_off` 1; the switch that ended the pull walk on a hit, `balance.pull_walk_hit_ends`, deleted with its code (decision 584). Decisions: 592, 584, 455, 442, 275, 266, 245.
- What a fix adds to the standing body's assist is marked apart and stays within that recorded exception: the idle shift lays its lean on the assist's anchors, the hurt leg's shift of weight uses the same lean. By: `life.idle_shift` 1, `life.hurt_leg` 1; `stand_npc_10min` holds the assist's mean share to 0.025. Decisions: 369, 356, 343.

**Where the order is written and how a part is passed**

- Under a delegation each piece that goes on is one switch that one edit turns back, and every piece the owner has not seen is written down for his look. By: `docs/recon/window6_plan.md`. Decisions: 114.
- The push matrix, the knockdowns and the pulls have no seed and are run once; the stand is run on three seeds. By: `Tools/push-matrix.ps1`, `Tools/knockdowns.ps1`, `Tools/grab-pulls.ps1`, `Tools/getup-seeds.ps1`. Decisions: 96.

**What the order leaves for later**

- R4 keeps the stagger's hold and takes its steps from recorded motion first; the relaxed arms and neck came behind them (232) and are on by decision 455 (section 5); the body led by a pull came as the pull walk, on by decision 432. By: `docs/active-ragdoll.md`, section 8. Decisions: 455, 432, 409, 243, 237.
- R9's variation is work and no longer a question: it comes after L8 with the soft body, whose springs and tone are what physics varies by; the owner can bring it forward; C23 and C24 are its criteria; R9 as a part is not begun. By: `docs/active-ragdoll.md`, section 8. Decisions: 147.
- The bound of one or two steps at 80 N*s into the chest and the pelvis, and of one step and the follow at 30 N*s on the head, was left to the soft legs as their requirement, and by the owner's answer it is an item of R4, put to him on its own film. It is built behind two values at 0: a wider allowance after a needed step that caught the body, and a regrouping step soon after one that caught the body narrowly that takes the body further toward the coming foot; with them (the soon regrouping to 70 cm, the narrow catch 6 cm, a hanging following foot set down once a step is needed) 1 of the 48 cells of three seeds takes three steps for 12, the suite whole and the kick table as the files, and by the owner's yes on the films `Saved/Films/r4_pair` and `r4_pair2` all five are on: no worse, maybe a little better, and by his word still far from natural (577). By: `balance.recoverable_after_step_cm` 8, `balance.regroup_inside_after_step` 0.3, `life.regroup_soon_max_cm` 70, `balance.regroup_inside_margin_cm` 6, `balance.regroup_land_when_needed` 1; the push matrix counts and lists the cells over the bound and does not judge them. Decisions: 577, 576, 575, 573, 451, 150, 128, 127. (Question 6 below; answered by 451.)
- The lean from the ankles after a step back, the knee that folds under a kick with its foot on the floor, and the legs of the pose against a wall were left to the soft legs; by the owner's answer each is an item of R4, put to him on its own film (the knee's, 441, on by his yes, 455; section 2); the ankle strategy stays as it is. By: `balance.ankle_max_deg` 8. Decisions: 455, 451, 441, 153, 152, 151, 122, 116, 115. (Question 6 below; answered by 451.)

- The architecture audit's plan (`docs/architecture-audit.md`) came before R4 and is built: stages A and B with no hash moved, stage D's gate on every commit (AQ-28) and comparison by outcomes (AQ-29) with A, the typed tuning (AQ-24) and the character's manifest (AQ-25) before B ended, the rest of D after B; stage C under his delegation of 10 December afternoon, what moves a hash behind a switch at 0 until his yes (559). R4 goes on, on the new structure; R4's twelve switches at 0 (the nine `balance.clip_lead_*`, `own_lead_unload_first`, `lean_hips_level`, `quick_follow_after_needed`) are R4's to decide first in its plan (584). By: `docs/architecture-audit.md`. Decisions: 584, 559, 547, 545, 542, 541.
- The gate on every commit is run by a task of the user's own in Windows's scheduler, every 10 minutes for a commit without a verdict and at 04:00 for the night's check, each waiting while an engine, a build or SteamVR runs; every baseline a decision names is committed small. By: `Tools/gate.ps1`, `Tools/baseline.ps1`, `Baselines/`. Decisions: 543, 542.
- The body's controller is in eleven parts beside it, each a class that reads the rest of the body through the controller as a behaviour does, with the fields only it uses; the behaviours are objects, none reading another's members; the body, the harness and the measures each have a precompiled header of the engine's headers only. The controller's `.cpp` under 2,000 lines and a header edit's build 35% shorter met the aims AQ-11 and AQ-12 carried. By: `Source/SandboxBody/Private` (`SandboxBodyFeel.cpp` to `SandboxBodySetup.cpp`, `Behaviours/`), `SandboxBodyPCH.h`, `Tools/bench.ps1 -Builds`. Decisions: 583, 548, 546, 544.
- The tuning is a table of declarations, a line a value with its name, field and range, not metadata of `UPROPERTY`, which a Shipping build lacks; the tuning's header is not split by the body's parts, its build measured and the split left by the owner's word (549, 584). A character is a manifest of `Specs/characters` written by its own tool, `default` a name over `SandboxNPC70W`, a body's own fields over its character's (550). The modules are split by what they are, the developer's two out of a Shipping game, which starts the session by itself; the body's commands go on the core's bus (558, ending 551's wait). By: `Source/SandboxBody/Private/SandboxBodyValues.inl`, `Tools/character-manifest.ps1`, `Tools/ship-check.ps1`. Decisions: 584, 558, 551, 550, 549.
- A switch at 0 four weeks without the owner's word goes to him one at a time from 24 December (552); the 39 that 552 listed were put to him at once instead (584): twenty he turned back or the data left at 0 are gone with their code, R3's three fall poses went to him on films (585: two deleted, the blend on, 586), R4's twelve are R4's, the perception's four his next session in the headset's. The stumbles at a run, `fall.aim` and `fall.catch_back` are gone (552). The runs in a cooked game without rendering were measured and closed; AQ-5's 46 checks by hand, AQ-15's character spec apart from the scenario's and AQ-26's variants in one file are closed, not to be made (584). Two switches kept on lost their 0 branch at the next change of their code: `balance.clip_lead_yield` (592) and `balance.arm_blend_by_reference` (593). Decisions: 593, 592, 586, 585, 584, 552.
- What needed the delivery is gone, the Python pinned, the stand's traces only where it reads them (553). A scenario does not set a value to the files' own unless it undoes its own change; a pose names only the joints it turns, an angle left out 0 (554). The tools' helpers are the module `Tools\SandboxTools`, strict at version 1 (555); the pool is the one way headless jobs at 90 frames a second run: a check set's, the one started by hand, or else a pool the call makes and stops; a renderer, console variables, overlays, another frame rate and the headset keep a queue of their own (572). `CLAUDE.md` is a short page that points at the documents and the checks; this page is held to the register by `Tools\check-links.ps1`, a new decision's row drawn here before the gate passes (556). The tables of runs share one builder; each is a spec of its axes and its rules (557). Decisions: 572, 557, 556, 555, 554, 553.
- The solver's wait for its rebuild is kept in every run, and in a session too, kept on after the owner's session in the headset; at 0 a session would wait only from the frame a recording begins to its end. By: `tools.headset.solver_in_step` 1. Decisions: 567, 560.
- In a headset the world's time follows the clock: each frame is 1 or 2 of the scenario's steps of 1/90 s by the clock's time owed, the solver's substep unchanged, the steps written into the recording so that a replay is exact; a session refuses a headset that shows frames faster than 90 a second. By: `tools.headset.real_time_step` 1. Decisions: 567, 565.
- The controllers are read as OpenXR actions handed to the runtime (each hand's grip, trigger, stick and two face buttons), the made-up headset feeding the same. By: `tools.headset.xr_actions` 1. Decisions: 568, 566.
- A hand is one body of two shapes, the ball and the plate, one spring never let go. By: `effectors.hand.one_body` 1. Decisions: 569, 564.
- The face's rig and bones are worked out on the animation's threads, at the mesh's level of detail, and not for a face undrawn for 0.5 s in a process that draws (561). A cooked Development game runs the smoke tier once a week beside the editor, its outcomes held to a 0.001 cm nudge's in the editor, as every hash differs; the clips stay the engine's (562). Decisions: 562, 561.
- The muscles act on the pose decided in the same frame (AQ-20; section 2, "The body as built"), with its refit; the part of its own that refitted the behaviours lost at 1 was passed by the owner's films. By: `solver.decide_before_pose` 1. Decisions: 582, 579, 570, 563.
- The claims are the limbs' one writer by the owner's yes on its film: every write of a hand's or a foot's target by its user through them, one against them refused. By: `behaviour.limbs_by_claims` 1. Decisions: 578, 574, 571.
- The order of work is section 8 of `docs/active-ragdoll.md`: after the living body, L1 to L8 (done), the soft body (R4), then the rest of M4 with its one gate in the headset, then R7, then M4b, then M5; the face is a track of its own beside the list and the owner's work since 4 December. Decisions: 304, 192, 106, 105, 103, 10, 5, 3, T1.
- Until R7, which comes after the soft body and the rest of M4 and before M4b, the get-up takes the authority it needs, with the carry eased while it holds the whole body in the air. By: `getup.lift_cap_share` 0.9. Decisions: 192.
- Where each part of the natural-body track went is the table of section 8 of `docs/active-ragdoll.md`. Decisions: 105, 40, 8.

### 2. The body and its balance

**The body as built**

- The head is a body of its own on the neck, and the foot stays one body: no toes. The toes' spec and muscle group stay in the tree unused, a candidate for removal. By: `Specs/physics/npc_body.json` (19 bodies), `Specs/physics/npc_body_toes.json`, `muscles.toes`. Decisions: 88, T5.
- The body's hands are flat: three capsules a hand that weigh as the old hand. By: `Specs/physics/npc_body.json` (the bodies of hand_l and hand_r). Decisions: 130, 129.
- FR-65 stands as a requirement not begun: a hand that is alive and mobile, finger gestures and a hand that moves while the body stands in M4b, gestures that go with speech after M5. By: `docs/PRD.md`. Decisions: 129.
- A body spawned turned about the vertical faces where it was spawned: the support's frame carries the mesh's turn taken when the assists are set up, so the fall's way, the fall's blend, the stepping strategies and the sway read the body's own forward; an unturned body keeps the frame it had. By: `FSandboxBodySupport::TakeStartFacing`; `hit_chest_200_side_falls_turned`, `legs_chest_80_stays_turned`. Decisions: 587.
- The fingers are posed outside the physics: at rest standing and lying, half a fist in a flinch, spread in a fall, flat under a hand the body rises on. By: `poses.fingers.weight` 1. Decisions: 53.
- Four of N2's jump repairs at a step's lift are on. By: `balance.lift_smooth` 1, `balance.release_smooth` 1, `balance.land_ease_s` 0.05, `balance.fall_ease_s` 0.1. Decisions: T13.
- The muscles act on the pose decided in the same frame (AQ-20), with what its refit found: an arm near a half turn blends the way nearer its reference; a hanging follow foot set down once the body is inside the support to come; a catch begun late keeps its own blend; a landed foot's target drops 4 cm at most at its landing; a step eases in over its knee's change between the frames; R4's allowance after a step only on two feet. By: `solver.decide_before_pose` 1, `FSandboxAnimInstanceProxy::PlaceLimbs` (no switch since decision 593), `life.follow_lifted_margin_cm` 0, `fall.catch_least_s` 0.05, `balance.settle_from_higher` 1, `balance.settle_drop_most_cm` 4, `balance.step_ease_knee_deg_per_s` 800, `balance.recoverable_after_step_both_feet` 1. Decisions: 593, 582, 579, 563.
- A step of a body tilted by more than 12.5 degrees eases in over its tilt divided by 250 degrees a second. By: `balance.step_ease_tilt_deg_per_s` 250, `balance.step_ease_s` 0.05. Decisions: 130.
- Where the pose's bend lies off the knee's anatomical axis the knee is placed about that axis, so that a kick at the leg from outside does not turn the stance thigh's target over. By: `balance.leg_anatomic_hinge` 1; `legs_kick_knee_outside_steps` guards it. Decisions: 230, 222.
- The sole a foot has just landed on is shifted with a moving support while the foot settles, not only during a swing. By: `balance.step_settle_s` 0.15; the support's carry in `Source/SandboxBody/Private/Behaviours/SandboxStepper.cpp`. Decisions: 258.

**Tone and the steady head**

- The four levels' factors are 1 but the relaxed level's neck and arms, on with the relaxed arms and neck (455); the braced level is the ready one, so a brace, by a hit or by anticipation in a session with perception, brings a relaxed neck and arms up to ready and changes no other stiffness. By: `tone.relaxed.neck.stiffness` 0.6, `tone.relaxed.arms.stiffness` 0.5, `tone.braced` (all its factors 1), `tone.brace_from_ns` 10. Decisions: 455, 232, 103, 12.
- A real braced level beside the relaxed one is built as one kit of values; its two switches are on with the relaxed arms and neck (455): a hit of 10 N*s or more braces the body for a second, and the relaxed tone holds only for an upright body. The kit's braced level stays at 0, the braced factors 1: measured on the night of 8 to 9 December it fells a body beside a wall, adds a step to a palm on the jaw and takes C25 over its limit. By: `docs/recon/w8/kit.ps1`; `tone.brace_from_ns` 10, `tone.upright_only` 1, `tone.braced` all 1. Decisions: 514, 455, 227.
- While the body is upright, calm and not struck within a second its neck is damped four times more, so that the head does not wobble in a step; on a hit the level's own damping is back at once. By: `reactions.head_steady_damping` 4, `reactions.head_steady_after_hit_s` 1.0. Decisions: 257, 238, 234.
- A step's foot lifted only once the centre of mass is over the stance foot was built at 0 and is gone: `balance.lift_by_com` deleted with its code (decision 584). Decisions: 584, 234.

**The living body while it stands**

- The body remembers what happened as one number from 0 to 1: a hit raises it by 0.02 a N*s, a stagger by 0.2, a fall to 1, a get-up that ends standing to 0.8, and it falls to 0 over 16 s. By: `life.stir` 1, `life.stir_per_ns` 0.02, `life.stir_stagger` 0.2, `life.stir_fall` 1.0, `life.stir_getup` 0.8, `life.stir_fade_s` 16. Decisions: 369, 341.
- While the body stands with its own pose the stir shows as a breath of the shoulders and the chest, a trunk and a head a little bent, and from 0.25 a glance back toward the last blow every 2 s for 1.2 s; not in a flinch or a stagger. By: `life.stir_breath` 1.0, `life.stir_stoop` 1.0, `life.stir_glance_from` 0.25, `life.stir_glance_every_s` 2.0, `life.stir_glance_s` 1.2, `poses.breath_stand`, `poses.stoop`. Decisions: 369, 341.
- A calm body whose gaze nothing else asks for turns its head and its eyes up to 40 degrees to a side every 4 to 10 s, for about 1.6 s. By: `life.idle_look` 1, `life.idle_look_yaw_deg` 40, `life.idle_look_every_s` 4, `life.idle_look_every_more_s` 6, `life.idle_look_s` 1.6. Decisions: 369, 343.
- Every 7 to 16 s a calm body's stance leans up to 3 cm toward one foot, the other way each time, eased over 1.5 s. By: `life.idle_shift` 1, `life.idle_shift_cm` 3, `life.idle_shift_every_s` 7, `life.idle_shift_every_more_s` 9, `life.idle_shift_in_s` 1.5. Decisions: 369, 343.
- Calm is standing with its own pose, nothing pushing or holding, 4 s since a hit; anything that happens ends a look and brings the weight back. By: `life.idle_after_s` 4. Decisions: 343.
- The idle life's pauses and sizes are drawn from the run's chance; a run without a seed takes a fixed sequence that does not repeat and gives the same hashes every time. By: `Source/SandboxCore/Public/SandboxChance.h`; `measure_stand` asks that the sway have no period. Decisions: 357, 343.
- At every hit that makes a standing body flinch the run's chance draws how this answer differs: the flinch's pose by up to 0.3, each arm by up to 0.5, the delays and the holds by up to 0.4; a run without a seed draws nothing. By: `life.vary` 1, `life.vary_flinch` 0.3, `life.vary_arms` 0.5, `life.vary_times` 0.4. Decisions: 369, 363, 357, 345.
- A standing body that a hand holds looks at that hand 0.4 s after it took hold, for 1.4 s, then at the nearest viewer for 1.6 s, in turns while it is held; a body that staggers keeps its head for its steps. By: `life.hold_look` 1, `life.hold_look_delay_s` 0.4, `life.hold_look_s` 1.4, `life.hold_look_away_s` 1.6. Decisions: 369, 344.
- A body on its feet that is told a command looks at the nearest viewer for 1.5 s, whatever its answer. By: `life.command_look` 1, `life.command_look_s` 1.5. Decisions: 369, 344.
- A standing body pressed with 40 N or more without a break looks at where it is pressed and at whose press it is, in turns, with the hold look's delay and times. By: `life.press_look` 1, `life.press_look_from_n` 40. Decisions: 369, 357, 352.
- A standing body whose trunk has been held, or pressed with 40 N or more, for 0.6 s lays the palm of a free hand on the place for 2.5 s at most, once a hold; the trunk only. By: `life.hold_hand` 1, `life.hold_hand_delay_s` 0.6, `life.hold_hand_s` 2.5, `life.press_look_from_n` 40. Decisions: 369, 363, 357, 354.
- A standing body draws a held arm in by its muscles alone: first 0.5 s after the hand took it, for about 0.45 s, then lets it hang about 0.9 s, again while the hold lasts; only against a hand that holds with 300 N or less. By: `life.arm_pull` 1, `life.arm_pull_delay_s` 0.5, `life.arm_pull_s` 0.45, `life.arm_pull_rest_s` 0.9, `life.arm_pull_max_n` 300, `poses.arm_pull`. A body getting up answers a held arm by its state (48). Decisions: 451, 445, 369, 363, 360. (Question 3 below; answered by 451.)
- A body that staggers has its fingers open and apart; the half fist stays the flinch's. By: `life.stagger_hands` 0.8 of `poses.fingers.splayed`. Decisions: 369, 361.
- The arms against the stepping leg were built at 0 and are gone: `life.arm_swing` deleted with its code (decision 584). Decisions: 584, 369, 350.

**What counts as a hit, and what fells**

- A contact is a hit by the share of it brought by a thing coming at the body, a thing as a hand: none at 0.5 m/s, all of it at 1.0 m/s; a body that runs into a nearly still hand feels a push or a press. By: `reactions.hit_by_speed` 1, `reactions.hit_none_mps` 0.5, `reactions.hit_full_mps` 1.0, `reactions.hit_seen_margin_cm` 30. Decisions: 206, 205, 199.
- A blow is judged by the body's own sum of the hit. Into the groin and the solar plexus it is moderate from 40 N*s and strong from 100. By: `reactions.double_over_ns` 40, `behaviour.belly_curl_from_ns` 100. Decisions: 91, 43.
- On the face a blow is moderate from 10 N*s and knocks the body down from 35 N*s by its sum, or when it reaches the head at 8 m/s or faster with at least a flinch's sum; by a hand's speed only (a held bat would lose it) was built at 0 and is gone. By: `behaviour.face_hold_from_ns` 10, `reactions.knockdown_head_ns` 35, `reactions.knockdown_head_from_mps` 8; `reactions.knockdown_head_speed_hands_only` deleted with its code (decision 584); a thing lighter than 0.8 kg (a cardboard box) fells neither the head nor a leg by its speed, only by its sum, `reactions.fell_by_speed_min_kg` 0.8, unless it brings more than 1.5 times its own momentum (a hand behind it: a box held in the fist and driven into the face fells as a fist), `reactions.fell_by_speed_driven_share` 1.5. A thing with weight that comes at a leg faster than 4 m/s is felt as a hit of up to 20 N*s by 8 m/s (a flinch and a look toward the thrower, not a hurt leg), `reactions.sharp_leg_thing_ns` 20, `sharp_leg_from_mps` 4, `sharp_leg_full_mps` 8; so is a thing no hand holds that comes at an arm (a flinch and a look, the push as the contact gave), `reactions.sharp_arm_thing_ns` 10, `sharp_arm_from_mps` 4, `sharp_arm_full_mps` 8, kept on by his answer (534); and a light thing no hand drives that comes at the trunk fast is felt as up to 15 N*s, not the fist's 45 (a flinch standing, a hand on the place lying), `reactions.sharp_trunk_light_ns` 15, on under the delegation for his yes. Decisions: 584, 535, 534, 520, 519, 507, 506, 504, 501, 240, 239, 89, 43.
- A thrown thing hurts: a thing with weight that comes at the head fast is felt as at least 20 N*s, graded from 3 m/s to 7 (a light box or a bat gives the head 3 or 4 N*s of impulse); a thing at the trunk from 5 m/s as at least 45 N*s, graded to 9 m/s, as any thing. Only the sum the reactions read; the physics as it is; a thing that meets a collarbone or an upper arm glancing stays a light blow. By: `reactions.sharp_head_thing_ns` 20, `reactions.sharp_head_from_mps` 3, `reactions.sharp_head_full_mps` 7, `reactions.sharp_from_mps` 5, `reactions.sharp_full_mps` 9, `reactions.sharp_ns` 45; `prop_throw_box_face`, `prop_throw_bat_face_fast`. Decisions: 503, 502, 501, 475.
- A fall is not called by a doubled-over pose alone: the pelvis's tilt allowed before a fall is the stance's threshold plus a fifth of the forward bend the pose asks for. By: `thresholds.fall_tilt_deg` 30, `thresholds.fall_tilt_by_pose` 0.2; `strike_punch_belly_steps`. Decisions: 163, 11.
- No fall by rule after a second blow: two blows of 30 N*s into the chest 0.4 s apart are stood. The rule that fells is built and stays at 0. By: `reactions.second_blow_within_s` 0. Decisions: 124, 113.
- The step begins at once: a person's delays stay off, and C10's human figure is not a bound on this body's step. By: `reactions.reflex_delay_s` 0, `balance.decision_s` 0.03 (the body's own, not a person's delay). Decisions: 451, 443, 126, 113, 103, T3. (Question 14 below; answered by 451.)
- There is no daze after a hit on the head: no tone value and no state of that name. By: `Config/Tuning/body.json`. Decisions: 9, T4.

**The step and the stance**

- A standing body steps from 30 N*s into the upper trunk, the chest and the upper back: one quick step the way of the push. No step for the side, the small of the back and the pelvis up to 40 N*s, none anywhere at 10. By: `balance.chosen_step` 1, `balance.chosen_step_from_ns` 25; `Tools/push-matrix.ps1`, whose default rules are this table. Decisions: 114, 113, 96.
- A blow of 20 N*s into the face is answered by a half-step back. By: `balance.chosen_step_head_from_ns` 17. Decisions: 113.
- A shove of 30 N*s spread over 0.05 to 0.1 s is stepped off as a blow of 30 is: the first 0.15 s of a new contact counts whole, and a hand pushed in and held is stepped away from once. By: `balance.chosen_step_push` 1; `push_chest_30_over_tenth_steps`. Decisions: 144.
- After a step the body stays where it went and does not return; the other foot follows the stepping one by a half-step. By: `balance.follow_step` 1, `balance.straight_step_foot` 2. Decisions: 114, 113, 97.
- The feet come back to a stance after any stumble, and a body pushed sideways into a wall stands with its stance gathered. By: `balance.regroup_always` 1; `legs_wall_side_stands`. Decisions: 122, 114, 97.
- A leg struck from the front steps first, the other foot follows and the stance is gathered. By: `balance.leg_step` 1, `balance.leg_step_from_ns` 20; `legs_kick_shin_gathers`. Decisions: 117, 114.
- A thigh struck from the front: the other foot steps back and the struck leg follows, taken as it is. By: `balance.follow_step` 1. Decisions: 115, 97.
- A push into the back is caught with the feet: from a chosen step's blow until its foot lands the planted legs neither brake nor pull back. By: `balance.chosen_step_carry` 0; `balance.chosen_step_brake` and `chosen_step_hold` deleted with their code (decision 584). Decisions: 584, 148, 123.
- A body still carried the way its first foot stepped is followed at once, its second foot set within 4 cm of the stance's width and 8 cm fore and aft of the first, so that the catch ends with the feet even. By: `balance.follow_quick_s` 0.3, `balance.follow_quick_catch` 1, `balance.follow_quick_carried_mps` 0.2, `balance.follow_quick_width_cm` 4, `balance.follow_quick_fore_aft_cm` 8. Decisions: 148, 125, 123.
- A slow follow after a chosen step shifts its weight 0.15 s at least, and a chosen step's least move is 0.3 cm a N*s. By: `balance.follow_shift_min_s` 0.15, `balance.chosen_step_cm_per_ns` 0.3. Decisions: 148.
- Two blows into the chest are both seen: a blow that chooses a step while the body staggers from a chosen step, no foot in the air, is answered by a step of the other foot past the first. By: `balance.chosen_step_again` 1; `legs_two_chest_stands`. Decisions: 149, 124.
- After a stagger the assist's anchors glide over the new support in 0.25 s, so that the body is upright sooner after a step. By: `balance.settle_follow_s` 0.25. Decisions: 152, 115.
- Within 2 s of the landing of a step for balance, a stance no more than 70 cm from its own is closed after 0.1 s of standing quietly; the usual wait stays 0.6 s. By: `life.regroup_soon` 1, `life.regroup_soon_wait_s` 0.1, `life.regroup_soon_within_s` 2.0, `life.regroup_soon_max_cm` 70, `balance.regroup_wait_s` 0.6. Decisions: 577, 379, 369, 349.
- The foot of a regrouping step that is no follow lifts no sooner than 0.1 s into its weight shift. By: `life.regroup_shift_min_s` 0.1, held under `balance.regroup_shift_max_s` 2. Decisions: 369, 367, 364.
- A follow's foot that has carried nothing for 0.05 s steps at once; a follow with 40 cm or more to go begins once its foot carries 250 N or less, lifted 18 cm, its step 0.45 s. By: `life.follow_lifted_s` 0.05, `life.follow_lifted_wide_cm` 40, `life.follow_lifted_below_n` 250, `life.follow_lifted_lift_cm` 18, `life.follow_lifted_time_s` 0.45. Decisions: 379, 378, 377, 376, 370.
- A hanging follow's foot is not set down while the capture point is foreseen more than 60 cm outside, so that 80 N*s into the back from behind and a side is stood with one step, as the push matrix's table asks (the cell AQ-20 had broken). By: `life.follow_lifted_foreseen_out_cm` 60; the push matrix's cell of 80 N*s into the back at 135 degrees (`Tools/push-matrix.ps1`). Decisions: 585.
- The bound that held a step's target to an ellipse about the other foot is off; the code stays and one scenario sets the bound for itself. By: `life.straddle_side_cm` 0, `life.straddle_fore_cm` 0; `life_second_blow_gathers`. Decisions: 379, 376, 370.

**Kicks at the legs**

- A kick from a side at a loaded lower leg that arrives at 5 m/s or faster sweeps the leg and the body falls; a slower one is a stumble. By: `reactions.sweep_fell_from_mps` 5; `legs_kick_knee_outside_swept`, `legs_kick_knee_outside_slow_stands`. Decisions: 231, 228.
- For kicks at a leg from the front, from inside and from behind there is no threshold: the mechanics decide, and the sweep table judges no outcome. By: `Tools/kick-table.ps1`. Decisions: 231, 43.
- The sweep of a loaded lower leg by the hit's sum is built and stays at 0. By: `reactions.sweep_fell_from_ns` 0. Decisions: 231, 228, 224.
- The knee gives to a blow from behind: a light blow behind the thigh bends the knee and there is no step; a kick under the knee folds it, the hip keeping 70% of its strength and the knee asked to bend 40 degrees while it is weak, so that the body dips and rises again with a step and a short follow (441, on by his yes, 455). By: `reactions.knee_give` 1, `reactions.knee_give_from_ns` 15, `reactions.knee_give_full_ns` 80, `reactions.knee_give_s` 1.2, `reactions.knee_give_weakening` 0.03, `reactions.knee_give_hip` 0.3, `reactions.knee_give_bend_deg` 40. Decisions: 455, 441, 120, 116, 114, 112.
- A blow of 70 N*s or more from behind at the knee fells the body, and the rule reaches 24.7 cm above and below the knee; it is not narrowed to the knee itself. By: `reactions.knee_fell_from_ns` 70, `reactions.knee_give_reach_cm` 24.7. Decisions: 157, 156, 121, 114, 112.
- A body whose legs a blow from behind has knocked from under it sinks onto its heels, sits back and lies with its knees up, on by the owner's word on the film `morphix_five\1_knees_knocked`. By: `reactions.knee_fell_pose` 1, `poses.fall_knee`. Decisions: 596.
- The knees giving in a forward fall, onto the knees and hands (`fall.kneel`), and the writhe of a body felled onto its back (`life.writhe`) are built and stay at 0 until he takes their figures (C15, C16, C18; C17). Decisions: 596.

**Hands to the struck place**

- After a blow the hand of the side the blow came from lays its palm on the struck place, on the body and not near it, for 2.5 s; the back of the head too, held in contact. By: `behaviour.palm_hold` 1, `behaviour.palm_hold_behind` 1, `behaviour.palm_hold_s` 2.5. Decisions: 170, 164, 133, 132, 131, 98.
- A blow of 10 N*s or more on the head, below the knockdown, on a body that stays up brings the palm to the struck side 0.15 s after it; while it holds, a body that stands or flinches and holds no belly bends a little (twice the stoop pose). By: `behaviour.face_hold` 1, `behaviour.face_hold_from_ns` 10, `behaviour.face_hold_delay_s` 0.15, `behaviour.face_hold_stoop` 2, `face_hold_stoop_in_s` 0.35, `face_hold_stoop_out_s` 0.8, `face_hold_stoop_neck` 1 (the bend takes a palm held on the brow with the elbow up 1.8 cm off it, C41's 1 cm: kept so by his word, decision 511). Decisions: 511, 505, 502, 501, 170, 98, 89.
- The elbows: forward when the hand is at the head, by the sides when the hands are at the belly or the groin (a hand on a struck chest has its elbow out before the chest, 372), out to the side and a little back for a palm on the back of the head, and so for a struck place of the head at the ear's height or over it (458). By: `behaviour.palm_elbow_out` 0.7, `behaviour.palm_elbow_fore` 2.0 (a place above the shoulder), `behaviour.palm_elbow_low_out` 1.0, `behaviour.palm_elbow_back` 0.7 (a place on the trunk), `behaviour.palm_behind_elbow_out` 1, `behaviour.palm_behind_elbow_up` 0.2, `behaviour.palm_behind_elbow_fore` -0.3, `behaviour.palm_head_high_cm` 0 (cm over the head's middle). Decisions: 458, 451, 445, 372, 170, 164, 134, 131, 98. (Question 4 below; answered by 451.)
- A body doubled over by a blow into the belly or the groin that stays up holds the place with both palms, one above the other, the forearms across the trunk, until the doubling ends; the palms on the belly, 12 cm up the trunk from the struck point's height, not on the pelvis at the groin. By: `behaviour.belly_hold` 1, `behaviour.belly_hold_spread_cm` 6.8, `behaviour.belly_hold_blend_s` 0.5, `behaviour.belly_hold_up_cm` 12. Decisions: 477, 170, 160, 134, 98, 90.
- A second blow into the belly takes the hand from the face and both go to the belly; the legs are left as they are, held by the sum of steps and the falls, not by each case. By: `palm_face_then_belly`, `palm_hit_head_stands`. Decisions: 170, 166, 135.
- A blow of 100 N*s or more into the belly or the groin of an upright body that then lies within 4 s begins the cover of the trunk or the groin as it lies; the curl is asked for after the landing. By: `behaviour.belly_curl` 1, `behaviour.belly_curl_from_ns` 100, `behaviour.belly_curl_wait_s` 4; the fall's own curl, `fall.curl`, is deleted with its code (decision 585) and was never used for it. Decisions: 585, 91.
- After a hit of 25 N*s or more on a leg of a body on its feet the leg is a hurt one for 6 s: standing, the weight goes 6 cm toward the other foot and the hand of that side is laid on a struck thigh for 3 s. By: `life.hurt_leg` 1, `life.hurt_leg_from_ns` 25, `life.hurt_leg_s` 6, `life.hurt_leg_cm` 6, `life.hurt_leg_palm_s` 3. Decisions: 380, 369, 367, 363, 356.
- The hand on a hurt thigh lies on it: its place is taken up the thigh to within 0.9 of the arm's reach, turned round the thigh by 0.75, the hand aimed 10 degrees into the surface, and the trunk leans to it. By: `life.hurt_leg_reach_share` 0.9, `life.hurt_leg_turn` 0.75, `life.hurt_leg_tilt_deg` 10, `life.hurt_leg_bend` 1.0, `life.hurt_leg_bend_in_s` 0.5, `poses.hurt_thigh`. Decisions: 380, 371, 366.
- After a hit of 25 N*s or more from the front on the chest or a shoulder, once the body stands again, a hand is laid on the struck place for 2.2 s, from 0.5 s after the hit and within 4 s of it. By: `life.hurt_trunk` 1, `life.hurt_trunk_from_ns` 25, `life.hurt_trunk_delay_s` 0.5, `life.hurt_trunk_within_s` 4, `life.hurt_trunk_s` 2.2. Decisions: 381, 369, 363, 362.
- The hand on a struck chest lies on it: its elbow goes out before the chest and the hand is aimed 10 degrees into the surface; a fist is not built. By: `life.hurt_trunk_elbow_out` 1.0, `life.hurt_trunk_elbow_fore` 0.7, `life.hurt_trunk_elbow_down` 0.6, `life.hurt_palm_tilt_deg` 10. Decisions: 381, 372, 366.
- A body that lies, struck on the chest or the belly from above with 15 N*s or more and under the cover's line, lays a hand on the place for 2.2 s from 0.5 s after the hit, on the trunk's surface; not when a hand has hold of it or a cover begins; its get-up waits for the hand. Not the arm it lies on; a `get_up` command lets the hand go. Kept on by his answer (534). By: `life.hurt_trunk_lying` 1, `life.hurt_trunk_lying_from_ns` 15. Decisions: 534, 518, 517.
- A thing seen thrown at the head raising the event guard though the graded guard answers fists is built and stays at 0: the arm rises after the thing has landed. By: `perception.guard_things` 0. Decisions: 518.

**The head and the neck**

- On its feet, as the head is thrown more than 13 degrees from where the pose asks it to be, the neck's tone goes up, to 9 times at 30 degrees; no reflex for 0.6 s after a hit on the head or the neck itself. By: `life.neck_reflex` 1, `life.neck_reflex_from_deg` 13, `life.neck_reflex_full_deg` 30, `life.neck_reflex_stiffness` 9, `life.neck_reflex_damping` 9, `life.neck_reflex_after_head_hit_s` 0.6. Decisions: 391, 369, 357, 348.
- There is no neck reflex while the chest goes the way it faces faster than 1 m/s, so that a body felled forward lays its head down. By: `life.neck_reflex_forward_mps` 1.0. Decisions: 367, 365.
- The head held level against the chest's tilt is not made again: the head that goes back with a blow into the trunk, held only by the neck's reflex, is the look the owner takes. By: `life.head_level` deleted with its code (decision 584). Decisions: 584, 391, 375, 369, 342.

- The standing body's centre of pressure is held to 0.2 cm fore and aft and to 1.5 cm side to side. By: `measure_cop`. Decisions: 343, 163, 160.

### 3. The fall

**When a fall is called**

- A fall is called when the pelvis tilts 30 degrees (FR-67): the chest falls from 140 to 160 N*s, and from 200 N*s in every direction; not 25 degrees, not a weaker body, no cap on the number of steps, and the quick catch with the feet stays as it is. By: `thresholds.fall_tilt_deg` 30; the push matrix's row of 200 N*s. Decisions: 163, 161, 96.

**The fall onto the hands (L5)**

- Falling forward or to a side the body turns to the floor and lands on both hands, the palms to the place of the fall (C48); the landing is one step of six switches, kept by his yes on its films. By: `fall.catch`, `fall.arm_curve`, `fall.head`, `fall.palms`, `fall.turn`, `fall.ready` 1, `fall.turn_side_fall` 1. Decisions: 183, 174, 173, 143, 100.
- The turn begins at the fall's sign, with the head raised and the hands further ahead along the fall; there is no turn with under 0.2 s to the floor. By: `fall.turn_head` 1, `fall.catch_ahead` 1, `fall.turn_min_s` 0.2. Decisions: 467, 174, 173.
- The falling arms are 3 times as stiff while they travel, 4 braced and 3 at the touch with 2.5 times the damping, their torque capped at 0.35. By: `fall.arm_far_stiffness` 3, `fall.arm_brace_stiffness` 4, `fall.arm_touch_stiffness` 3, `fall.arm_touch_damping` 2.5, `fall.catch_max_torque_scale` 0.35. Decisions: 174, 173, 55.
- The catch is aimed at a trunk foreseen 55 degrees over, the floor's direction taken 1 along the way for each unit down, at 0.75 of the arm, with no catch backward; each catching arm is solved from the chest the body has (its target in the chest's own space); it is let go once the fall's way turns 60 degrees and kept until the body lies. By: `fall.catch_in_chest` 1, `fall.catch_tilt_deg` and `fall.catch_tilt_forward_deg` 55, `fall.catch_ahead` 1, `fall.catch_reach` 0.75, `fall.catch_turn_deg` 60; the catch backward, `fall.catch_back`, deleted with its code (decision 552) and the arm let go at the trunk's touch, `fall.catch_let_go_at_trunk`, deleted with its code (decision 584). Decisions: 584, 552, 467, 466, 174, 55.
- A falling body that holds drag along the floor, once a hand or the trunk is on it, lies and answers the drag as a lying body does. By: `fall.dragged_lies` 1. Decisions: 468, 18.
- A catching arm is blended in and out by its joints' turns, not by where the hand is. By: `fall.catch_joint_blend` 1. Decisions: 56.
- While the body still stands on its legs an arm's catch begins only with the capture point 60 cm or more outside the support; a catch under way, the brace on a wall, goes on. By: `fall.ready_catch_sign` 1, `fall.sign_outside_cm` 60. Decisions: 207, 200, 184, 174.
- Within 0.05 s of a step's landing the fall's sign and the catch's sign are read against the stance foot and the landing together, so that a body its step is about to catch does not raise its head and throw an arm for a fall. By: `fall.sign_step_support_s` 0.05. Decisions: 479.

**The head and the palms**

- In a fall the neck is 3 times as stiff and the head is turned 35 degrees going backward, 50 forward and 35 sideways. By: `fall.head` 1, `fall.head_stiffness` 3.0, `fall.head_back_deg` 35, `fall.head_forward_deg` 50, `fall.head_side_deg` 35. Decisions: 174, 55.
- The palm of a catching hand is bent back by 0.6 of a right angle. By: `fall.palms` 1, `fall.palm_share` 0.6. Decisions: 174, 55.

**Falls left as they were**

- A knockdown by a blow at the face from ahead lets the neck go to 0.1 of its tone for 0.3 s and falls over backward by `poses.fall_knockout`. By: `fall.knockout_back` 1, `fall.knockout_front_share` 0.3, `fall.knockout_neck_share` 0.1, `fall.knockout_neck_s` 0.3. Decisions: 540.
- A fall mostly backward, and the fall of a knockdown by a hit on the head (but 540's from ahead), are left as they were before L5: no catch, no curve of the arms' tone, no head's turn or braced neck, no turn. By: `fall.plain_falls` 1, `fall.plain_back_share` 0.5. Decisions: 183, 173, 100.
- A fall 0.7 or more forward, felled by 100 N*s or more within the second before, is left as it was before L5 in the same way; a shove by two hands is no such fall. By: `fall.plain_blow_ns` 100, `fall.plain_forward_share` 0.7. Decisions: 183, 179, 100.
- The elbows are bent at the catch: with the arm solved from the chest the forward reach of 0.75 brings them to 74 to 97 degrees at the touch, within C48's 60 to 100 (at 0.65 they had been 107 to 114 by the old solution, decision 439). By: `fall.catch_reach_forward` 0.75. Decisions: 467, 455, 439, 179.

**The step that fails**

- As a fall from the feet begins one leg is thrown out the way the body goes, the leg that was in the air or else one by the run's chance, with the milder poses, and is let go as the body lies; kept as it is by his choice. By: `life.fall_step` 1, `poses.fall_step_back`, `poses.fall_step_forward`, `poses.fall_step_side`. For the knockdown too it stays, by his answer on the film of 438 with the step and without (455). Decisions: 455, 451, 438, 383, 374, 369, 357, 353. (Question 7 below; answered by 451.)
- Two scenarios keep the fall they were aimed at, with the step at 0 in their own files (a third, `getup_one_foot_stands`, went with `getup.over_surface`, decision 584). By: `fall_hurt_wall_forward`, `fall_hurt_wall_side`. Decisions: 584, 374.

**After a get-up given up**

- A fall that follows a get-up given up to cover a struck place is the body's own soft fall by its muscles, without the world: the crouch's pose over the cover's, one arm to the floor while the other keeps the cover; a head's cover keeps both forearms. By: `fall.crouch` 1, `poses.fall_crouch`. Decisions: 83.

**The reaching poses' blend (R3's, on since 586)**

- The sample's reaching poses are blended over the arms by the fall's way, on by the owner's yes on its films after a refit as a part of its own (585, 586): at a share of 0.75, each arm's pose read at 0.6 s of its reaching clip; an arm let go while a user other than the fall holds it, once the catch has taken it and once its hand has met the world; the whole blend let go as the trunk meets the floor; not laid over a knockdown by a hit on the head nor over a fall mostly backward. By: `fall.blend` 1, `fall.blend_share` 0.75, `fall.blend_clip_s` 0.6, `fall.blend_free_arms` 2, `fall.blend_free_touched` 1, `fall.blend_until_trunk` 1, `fall.blend_knockdown` 0, `fall.blend_back` 0. Decisions: 586, 585, 584, 100, 58, 37.

**Gone, and built and at 0**

- Curling up in a fall and sitting down going backward are deleted with their code by the owner's «Сейчас» on their films (decision 585). Decisions: 585, 584, 100, 57.
- The far arm sent forward before the chest is built and stays at 0. By: `fall.far_arm_forward` 0. Decisions: 173.
- A thing with weight that no hand holds is felt at the trunk apart from a fist, as at least 20 N*s graded by its speed, not the fist's sharp blow: a body getting up is not laid flat by a thrown bat, and a body lying on its back struck on the chest by one lays a hand on it (decision 517) instead of covering. A held thing carries the tag `SandboxHeld` once a hand whatever the switch. By: `reactions.sharp_trunk_thing_ns` 20. Decisions: 515, 526, 503.

**Falls at furniture and walls**

- The falls onto the table, onto the chair and at a wall are natural as they are by the owner's word; a fall at furniture is filmed in the room whose furniture has mass. By: `Specs/rooms/movable_room.json`, `room_movable_fall_gets_up`. Decisions: 109.
- In a fall toward the table each catching hand is aimed at the tabletop where the trunk will meet it; pushed sideways the near hand lies on it (FR-63). By: `fall.catch_thing` 1, `fall.catch_thing_spread_cm` 18. Decisions: 191, 109.
- After a hard fall, and after the face against a wall, the body shows that it hurts and takes hold of the hurt place (FR-62). By: `behaviour.fall_hurt` 1, `behaviour.fall_hurt_side` 1. Decisions: 172, 171, 141, 109.

**The led walker's fall**

- The side fall's own bound of rest is 3.1 s, in one scenario and in the knockdowns' cell of that blow; 3.0 s holds for every other fall. By: `hit_chest_200_side_falls`; the default rest exception of `Tools/knockdowns.ps1`. Decisions: 130.
- A body felled by a blow from behind at the knee is one of the falls the fall onto the hands is held to: it turns so as to soften the fall with its hands. By: `docs/active-ragdoll.md`, section 8 (L5). Decisions: 121.
- A blow toward a wall from a side: the falling body braces on the wall, kept on. By: `fall_wall_side_braces`. Decisions: 184.

### 4. The get-up

**The led get-up and its clip**

- Every get-up is led: the recorded clip is a target for the muscles, and the carry's capped springs pull every body toward it; there is no other get-up. By: `getup.carry_n_per_m_per_kg` 400, `getup.carry_max_weights` 2. Decisions: 1.
- The clip, the time it starts at and where it is laid are chosen by the motion library's matcher among the stand clips and their mirror images; while the roll is on, the clips that begin on a side are left out. By: `Specs/motion_library.json`, `getup.roll` 1. Decisions: 50, 49, 39.
- The matcher's window is 1 s and a late start costs 40 cm a second. By: `getup.match_window_s` 1.0, `getup.match_late_cm_per_s` 40. Decisions: 52, 51.
- A roll waits up to 0.5 s for the trunk to turn under 60 degrees a second before its clip, propped or not; a get-up's clip slows in an attempt's first 2 s while the pelvis lags its tilt (from 25 to 60 degrees, to 0.2 of its pace at most). By: `getup.roll_still_s` 0.5, `getup.roll_still_dps` 60, `getup.roll_still_propped` 1; `getup.lag_pace` 1, `lag_pace_from_deg` 25, `lag_pace_to_deg` 60, `lag_pace_min` 0.2, `lag_pace_s` 2.0. Decisions: 472, 471, 465.
- The clip is fitted to the surface and to the floor. By: `getup.fit_surface` 1, `getup.fit_floor` 1, `getup.fit_free_z` 1. Decisions: 52.

**The roll and the turn onto the front**

- A body counts as on its side when its hips' line is 60 degrees or more from level; a body nearly on its front gets up by its clip with no roll before it. By: `getup.roll_side_deg` 60. Decisions: 183, 177.
- A body no hand holds that lies on its back or on its side turns over a side onto its front by its own muscles, with no pull from the world, in stages of written poses, and rises by the clip from the front. By: `getup.turn_front` 1, `poses.turn_gather`, `poses.turn_push`, `poses.turn_over`, `poses.turn_settle`. Decisions: 390b, 388, 385, 384, 50. A body nearly flat on its back turns over the clear side when something lies beside the side it would turn over, the player's own body among them (`getup.turn_away` 1; decisions 524, 527).
- Going over, the hand of the side that comes over is laid on the floor as a support, palm down, 24 cm in front of the lying shoulder; the turn ends with no settled stage and the body rises from the hand, held there for the clip's first 0.8 s. By: `getup.turn_palm` 1, `getup.turn_palm_out_cm` 24, `getup.turn_palm_from_deg` 80, `getup.turn_palm_hold_s` 0.8. Decisions: 388, 387.
- The far hand of a side-lying body swings past the face, and a laid hand whose place is lost is let go at once. By: `poses.turn_over` (the far upper arm -50, the forearm 15 degrees); `Source/SandboxBody/Private/Behaviours/SandboxGetUp.cpp`. Decisions: 390b, 389.
- Where no hand is laid the turn settles with the hands off the head: the upper arms raised 20 and turned out 60, the elbows at 70 degrees. By: `poses.turn_settle`. Decisions: 386.
- A body a hand holds by any part as its get-up begins does not turn: on its side it rolls onto its back by the staged roll, on its back it rises as it lies. By: `getup.roll_staged` 1, `getup.roll_way` 2, `getup.roll_s` 4.5. Decisions: 388, 196, 195, 194, 193, 189.
- Three scenarios keep the rise from the back, with the turn at 0 in their own files. By: `getup_roll_left_back`, `getup_roll_right_back`, `getup_gathers_over_a_second`. Decisions: 388.

**The start**

- A get-up that begins by a clip, with no roll or turn before it, gathers the body part by part over 1.2 s with the clip's clock waiting, over the 0.3 s blend from the lying pose into the clip. By: `getup.start_order` 1, `getup.start_order_s` 1.2, `getup.ease_s` 1.2, `getup.start_blend_s` 0.3, `getup.start_order_roll` 0. Decisions: 183, 177, 175, 145, 101, 36, 22.
- In that start the knees, feet and toes cross from 0.1 of the gathering and the thighs from 0.4, and the trunk, the neck and the legs are damped as at full strength from the first frame. By: `getup.start_knees_first` 1, `getup.start_knees_at` 0.1, `getup.start_legs_at` 0.4, `getup.ease_damping_floor` 1. Decisions: 197, 193.

**The pace**

- The get-up's clip runs at half its pace. By: `getup.rate` 0.5. Decisions: 196, 194, 163, 161.
- The rise is held to a man's pace: the pelvis rises at 0.6 m/s at most, with no limit on the feet and never under 0.3 of the pace, and the clip's last second runs twice as fast. By: `life.rise_pace` 1, `life.rise_pace_rise_mps` 0.6, `life.rise_pace_foot_mps` 0, `life.rise_pace_min` 0.3, `life.rise_end_s` 1.0, `life.rise_end_rate` 2. Decisions: 382, 373, 369, 355.

**The carry and its budgets**

- Authority is a rule with budgets: 0 for a body that stands, flinches, staggers, falls or lies, but for the upright body's assist and a clip's lead; the get-up takes what it needs until R7, which comes after the soft body and the rest of M4. By: `getup.carry_max_weights` 2, `getup.carry_max_nm_per_kg` 4. Decisions: 245, 237, 192, 2.
- The carry's spring never pulls a body downward; the downward part of its damping, which slows a body that rises faster than its reference, stays. By: `Source/SandboxBody/Private/SandboxCarry.cpp`, `getup.carry_damping_s` 0.1. Decisions: 30.
- A cap of 0 on the carry's upward pull means no vertical pull at all, not no cap; the files have 2. By: `getup.carry_max_up_weights` 2. Decisions: 265, 254.
- The carry is eased while it holds the whole body in the air, and a body its own carry lifts for a moment is not taken for one held up. By: `getup.lift_cap_share` 0.9, `getup.lift_release_share` 0.8, `getup.held_up_carry` 1. Decisions: 192, 188, 186, 182.
- After an attempt given up the release is strict, level 1: a hit that makes a rising body cover takes the pull by its impulse before the attempt is given up, and a hit takes the pull while it fades, in any state; after a lowering it fades over 1.5 s. By: `getup.strict_release` 1, `getup.carry_release_s` 0.4, `behaviour.lower_release_s` 1.5. Decisions: 83, 79.

**A hit on a body getting up**

- A hit takes the world's pull in proportion to its impulse, all of it at 60 N*s; the pull comes back over 0.6 s, and what a blow takes beyond the whole share is owed. By: `getup.carry_yield_ns` 60, `getup.hit_back_s` 0.6. Decisions: 35, 34, 33, 20.
- The struck part is freed of the carry's pull at once and whole, so a blow to the head of a rising body moves the head (C47). By: `getup.hit_frees_part` 1, `getup.hit_frees_links` 2, `getup.hit_frees_full_ns` 15. Decisions: 190, 101.
- A hit of 15 N*s or more, or a hand that comes to press or to hold, stops the rise once for 0.5 s; the head turns toward where the blow came from, and the clip runs again over 0.4 s. By: `life.rise_hit` 1, `life.rise_hit_from_ns` 15, `life.rise_hit_pause_s` 0.5, `life.rise_hit_back_s` 0.4. Decisions: 369, 357, 351.

**A held, pressed or dragged body**

- A hold acts body by body: the held body, its chain to the pelvis with the pelvis, and what hangs from the held body are hardly led, and every body loses the pull in proportion to the holds' pull, all of it at 450 N. By: `getup.hold_chain` 3, `getup.hold_chain_share` 0, `getup.hold_rest_full_n` 450. Decisions: 32, 31, 14.
- The clip's pace goes down in proportion to the hold's force from 0 N, to a stop at 450 N; holds and a press add as vectors, the press at 0.15 of its force; a helping pull under the command give_hand does not slow it. By: `getup.hold_slow_from_n` 0, `getup.hold_force_n` 450, `getup.hold_press_pace` 0.15, `behaviour.offer_along_deg` 60. Decisions: 71, 47, 32, 31, 14.
- A body pressed down with 450 N or more does not push on: its clip waits, and the attempt is given up after 3 s. By: `getup.hold_force_n` 450, `getup.stall_s` 3.0. Decisions: 31, 14.
- Holds that pull over the floor with 450 N or more, or move the pelvis at 0.3 m/s or faster, for 0.1 s give the attempt up and take all authority at once: the body is dragged, may struggle, and gets up again once let go. By: `getup.drag` 1, `getup.drag_force_n` 450, `getup.drag_mps` 0.3, `getup.drag_s` 0.1, `behaviour.struggle` 1; the six `getup_drag_*` ask how far a hand's hold takes the pelvis (`min_held_pelvis_travel_cm`): 1.5 m by the wrists, as 18 says, and 1.1 m by the ankles, whose legs come round behind the hands first, over a pull of 2 m whose grips last. Decisions: 453, 451, 72, 52, 18.

**At the clip's end and after standing**

- A body upright at its clip's end on one foot has stood: with one foot under 0.8 of its weight for 0.5 s, or after the wait of 3 s with one foot under more than half its weight. By: `getup.stood_one_foot_s` 0.5, `getup.stood_one_foot_share` 0.8, `getup.stall_s` 3.0. Decisions: 388, 186, 181.
- The gathering step after a get-up stays as it is; the stance kept as the body rose is built and stays at 0, and the glide off one foot is gone. By: `getup.keep_risen_stance_cm` 0; `balance.glide_loaded_soles` deleted with its code (decision 584). Decisions: 584, 208, 201, 186.

**At the table**

- A body over the table with its feet on the floor gets up leaning on a palm flat on the tabletop, away from its edge, a foot stepped under it; it does not come off the table on its way up. By: `getup.table_palms` 1, `getup.table_legs` 1, `getup.table_step` 1; `getup_table_palms_stands`. Decisions: 213, 212, 211, 210, 209, 202, 185, 146, 109.
- The push takes 1.8 s, the lower back from 0.3 of it, the chest from 0.4, the head from 0.45; then the clip runs from 2.0 to 2.3 s at its own pace. By: `getup.table_push_s` 1.8, `getup.table_push_spine_at` 0.3, `getup.table_push_chest_at` 0.4, `getup.table_push_head_at` 0.45, `getup.table_from_s` 2.0, `getup.table_to_s` 2.3, `getup.table_rate` 1.0. Decisions: 213, 211, 210.
- The push from a tabletop is set before the start's blend, so a get-up whose start pose could not be read keeps the table's rate, release and step. By: `Source/SandboxBody/Private/Behaviours/SandboxGetUp.cpp`, `Source/SandboxBody/Private/SandboxBodyClips.cpp`. Decisions: 254.
- The get-up that pushes off the table with the trunk, without the hands, is gone: `getup.over_surface` deleted with its code and the three scenarios that switched it on (decision 584); FR-63's get-up from the tabletop is to be built anew, with the hands. Decisions: 584, 185.
- The palms on a tabletop are never shown to the owner without the get-up they lead to. By: how a film is put to him, no value. Decisions: 209.

**The lying body before it rises**

- A body on its back with no cover, hold or offered hand for 1.8 s settles into the rest pose over 1 s, but not under its own palms, a command or a pose from outside; one that gets up at its first chance, after 1.5 s, never settles. By: `life.lie_rest` 1, `life.lie_rest_after_s` 1.8, `life.lie_rest_blend_s` 1.0, `getup.rest_s` 1.5, `poses.lie_back`. Decisions: 369, 357, 347.
- A body on its back lets its arms down at once, by muscles of their own over about a second, then the lying body's own; not while a cover, a palm on the body or an offered hand has them; kept through a get-up begun from it. By: `life.supine_arms` 1, `life.supine_arms_nm_per_rad` 15, `life.supine_arms_damping_s` 0.2, `life.supine_arms_hold_s` 0.8; a cover, a palm or an offered hand that takes those arms ends their muscles at once (`life.supine_arms_yield` 1). Decisions: 493, 486.
- A body on its front that nothing looks at, holds or covers turns its face to a side after 3 s, onto a cheek over a second; once it lies its shins are let down, the hips' and knees' bend of the fall's pose times 0.2. By: `life.prone_turn` 1, `life.prone_turn_after_s` 3, `life.prone_turn_yaw_deg` 60, `life.prone_legs` 2, `life.prone_legs_share` 0.2; `breath_lying_front`'s longest stillness 1.1 s. Decisions: 455, 449, 448.

- The neck's hold of the head while the trunk turns in the staged roll is not built: closed with no code; the upturned table that rests on the head and neck is judged as a thing that comes at the body. By: `reactions.hit_by_speed` 1; `room_movable_fall_gets_up`. Decisions: 205.

- A clip begun after a roll crosses from the pose the muscles were asked for at the roll's end, not from the body's own pose (the trunk's command no longer jumps at every roll's end). By: `getup.start_from_target` 1. Decisions: 485.
- A turn onto the front that ends propped on the hand that came over rises from the prop: its clip is chosen from a later part, not from the clip's first frame, flat on the front. By: `getup.turn_prop_from_s` 0.5. Decisions: 491.

### 5. R4: steps and walks led by recorded motion

**The hold on the pelvis**

- The world's assist on an upright body (the stagger's hold on the pelvis and the standing body's assist) is a lasting part of the body, capped in a stagger and measured in every run; R4 does not take it away. By: `states.stagger.assist.pelvis.max_torque_nm` 150. Decisions: 237, 236, 235, 229.
- None of the upright assist is given by the legs' muscles, and the levers built to stand in for the hold are at 0. By: `assist.internal_share` 0, `assist.internal_hips` 0, `balance.shift_com_gain` 0; `balance.lift_by_com` deleted with its code (decision 584). Decisions: 584, 237, 229, 226.
- The asked long step with the pelvis carried after the foot is not offered again: a foot that lands where it was aimed is not a step that looks like a person's. By: `balance.asked_step_carry` and `asked_step_stance_follow` deleted with their code (decision 584). Decisions: 584, 242, 241.

**The lead through a clip**

- Steps, walks and runs come from recorded motion: a step's swing, weight shift and trunk are taken from the sample's clips of a person as targets for the muscles, as the get-up's clips are. By: a scenario's clip_pose event with a lead. Decisions: 243, 237.
- A standing body may be led firmly through a recorded clip, simulated throughout: the authority rule's second exception for an upright body, the carry's share the lead is given, measured in every run. A clip's lead has no values in the files: each scenario sets its own; the pull walk's lead (`balance.own_lead_carry_n_per_m_per_kg` and its kin) is the one lead the files carry and switch on. Decisions: 432, 409, 245, 244.
- A led walk follows its clip within about a centimetre; the body walks slowly, at a walk and fast, and runs, the trunk more upright the slower it goes. By: each scenario's console event, not the files (the carry 8000 N/m and 80 N*m/rad per kg, the lead's scale 0, its start blend 0.4 s, its unload share 0.15, the trunk upright 0.8, 0.6, 0.5 and 0.3 by speed; `docs/recon/r4/clip_speeds.py`); in the files `balance.clip_lead_scale` 1, `balance.clip_lead_start_blend_s` 0, `balance.clip_lead_unload_share` 0, `balance.clip_lead_trunk_upright` 0. Decisions: 248, 247, 246.
- The assist is let go while a clip leads and anchored where the body stands as the lead ends. By: `balance.clip_lead_assist_off` 1. Decisions: 266.
- A lead that goes on from another clip crosses the carry's targets over 0.25 s, and a carry target whose velocity steps by more than 1.5 m/s in one tick keeps its velocity before for that tick. By: `balance.clip_lead_cross_s` 0.25, `getup.carry_step_mps` 1.5. Decisions: 369, 363, 358.
- As a lead ends each knee starts where the clip's pose has it and goes over to the feet's own placement. By: `balance.clip_lead_end_bend` 1; `step_clip_left_hit` allows a joint 3.5 degrees beyond its range. Decisions: 369, 367, 363, 359.

**What a hit does to a lead**

- A contact whose hit reaches 20 N*s ends a lead in that tick and the body answers by its own states; a fall or a stagger while led ends it too; a lighter hit is answered within the walk; a press or a hold takes the lead in proportion to its force. A pull walk a hand still drives goes on to its stop after the struck step (442): the walk ended as every lead (450) felled 11 of 12 bodies the hand still pulled, and the owner turned it back on its film (455; its switch, `balance.pull_walk_hit_ends`, deleted with its code, decision 584). A led leg that runs into a heavy thing lying in its way (not a light one, not one thrown) trips the body: the lead dropped at once, its step not finished, no pull leading it again until every hand has let go of it or it has gone down (522, 524). By: `FSandboxBodyFeel::Frame` and `FSandboxBodyStateFlow::LeaveState` (no switch since decision 592), `balance.clip_lead_drop_ns` 20, `balance.lead_trip_ns` 12. Decisions: 592, 584, 522, 455, 451, 450, 442, 266, 245.
- The one exception: after a hit of 20 N*s or more in the middle of a led step the lead, cut by the hit (all of it from 120 N*s), finishes the step and the recorded stop chained after it; a second such hit, a stagger or a fall ends it at once. By: `balance.clip_lead_finish` 1, `balance.clip_lead_finish_to_stop` 1, `balance.clip_lead_finish_full_ns` 120, `balance.clip_lead_finish_max_s` 0.6. Decisions: 275, 274, 273.
- After a lead's drop: no fall's sign for 0.3 s, a calm of 1.0 s, only the steps balance needs for 2.0 s, the stance closed after 0.25 s within 32 cm. By: `balance.clip_lead_drop_ready_s` 0.3, `balance.clip_lead_drop_calm_s` 1.0, `balance.clip_lead_drop_needed_s` 2.0, `balance.clip_lead_drop_regroup_wait_s` 0.25, `balance.clip_lead_drop_regroup_max_cm` 32. Decisions: 275, 272, 271, 270, 269.
- A standing body led by a clip whose pelvis is more than 19.6 cm under where the clip has it has its lead dropped, judges itself in that tick and falls by its own rule. By: `life.lead_fall` 1, `thresholds.fall_pelvis_drop_cm` 19.6; scenario `life_led_walker_felled`. Decisions: 369, 368.
- Every run reports the led steps a hit let finish and for how long (control.clip_lead_finishes, control.clip_lead_finished_s); `walk_hit_chest` and `step_clip_left_hit` hold the struck walk's and the struck step's answer. Decisions: 275, 266.

**Steps every way**

- The look of the steps to the left, to the right, back and on the diagonals from either foot, led through the sample's start and stop clips, is taken; nothing of it is on in the files, each scenario sets its lead. By: `balance.clip_lead_lay_facing` 0, `balance.clip_lead_lay_pelvis` 0, `balance.clip_lead_legs_own` 0 in the files, 1 in the step_clip scenarios. Decisions: 267, 245.

**The stumbles**

- A shove into the back of a run ends in the body's own fall. Both ways of keeping a shoved runner on its feet by the lead are gone: `balance.clip_stumble` and `balance.clip_stumble_led` deleted with their code, their clips and scenarios (decision 552); a stumble there is not offered again without the owner's word. By: `run_push_back`. Decisions: 552, 395, 394, 268.

**The legs that follow a pull**

- The legs that follow a pull are on, by the owner's yes on the film Saved/Films/r4_pull_walk: a body on its feet that a hold pulls along the floor is led through the recorded walk of the pull's way, forward or back, and to a side by the walk turned to the hand (434, on by 455, below). A hit during the walk: see the lead's rule above (442, and 450 by his answer, turned back on its film by 455). By: `balance.pull_walk` 1, `balance.pull_walk_turn` 1, `Specs/pull_walks.json`. Decisions: 455, 451, 450, 442, 432, 409, 233, 221, 48. (Question 5 below; answered by 451.)
- The walk begins at a pull of 40 N or more for 0.1 s with the held point at 0.3 m/s or faster and going no steeper than 30 degrees from level, and goes at the hand's pace, the clip's rate 0.45 to 1.2. By: `balance.pull_walk_from_n` 40, `balance.pull_walk_wait_s` 0.1, `balance.pull_walk_min_mps` 0.3, `balance.pull_walk_level_deg` 30, `balance.pull_walk_rate_min` 0.45, `balance.pull_walk_rate_max` 1.2. Decisions: 432, 409.
- Let go, the pulled body walks its recorded stop and stands; a hand that stops and holds on, or that the body has passed, drops the lead at once, but for the walk turned to the hand, which brakes behind a hand that stops by its recorded stop (below); a hand that turns more than 50 degrees begins a new walk its new way. By: `balance.pull_walk_stop_mps` 0.22, `balance.pull_walk_stop_n` 60, `balance.pull_walk_stop_s` 0.15, `balance.pull_walk_cone_deg` 50, `balance.pull_walk_turn_stop` 1. Decisions: 455, 434, 432, 409.
- The pull walk's lead is the standing body's second exception of authority and no new one; it is the one lead with values of its own in the files. By: `balance.own_lead_carry_n_per_m_per_kg` 8000, `balance.own_lead_carry_nm_per_rad_per_kg` 80, `balance.own_lead_scale` 0, `balance.own_lead_start_blend_s` 0.4, `balance.own_lead_trunk_upright` 0.6. Decisions: 432, 409, 245.
- `grab_pull_along_wrist` passes and is no known failure any more; the pull_walk scenarios have no switch of their own. By: baseline r4_pull_walk_on, the suite 368 of 368. Decisions: 432, 409, 221.
- The first way of a body led by a pull, its steps chosen the pull's way, is built and left at 0: it fells `grab_pull_standing`, which stands today. By: `balance.led_from_n` 0. Decisions: 409, 233, 221.
- A hand that lets go of a pull's walk as it begins (a throw, a yank): the walk's start and its stop are walked out, as before. Its drop, with a step asked the pull's way, is built and left at 0: a slow throw then fells the body. By: `balance.pull_walk_early_release_s` 0. Decisions: 480.

**A push walked off (R4's way 2)**

- A blow into the upper trunk that asks an upright body no hand holds for a step, led through the pull walk's recorded walk of its way within the own lead's budget, is built at 0 and not to be switched on as the library is: decision 96's row (30 N*s stepped off with one step) fails in 5 cells of the matrix, the suite fails 18 of 434 and C25 reaches 676 N*m, and on film the led body walks off upright and calm. Way 2 for a push needs recorded steps that catch a shove, the owner's to give. By: `balance.push_walk` 0, `balance.push_walk_first_step` 0, `balance.push_walk_from_ns` 20, `balance.push_walk_to_ns` 120, `balance.push_walk_ns_per_join` 60. Decisions: 590, 237.

**On by the owner's answers of 7 December**

- A person's relaxed arms and neck are on, held while the body reacts or a hand of its own is placed (440) and relaxed for a calm body, an arm held from outside relaxed as on the yank he took (232; on by his yes, 455). The four scenarios that measure the muscles keep the tone they were written for, and the side brace at a wall is struck with 184 N*s (it holds to 192 and falls from 194). By: `tone.relaxed_calm_only` 1, `tone.upright_only` 1, `tone.brace_from_ns` 10, `tone.standing.neck` 1, `tone.standing.arms` 1, `tone.relaxed.neck.stiffness` 0.6, `tone.relaxed.arms.stiffness` 0.5, `tone.relaxed_joints.hand` 0.27, 0.27 and 0.33, `tone.relaxed_joints.lowerarm.max_torque` 0.68. Decisions: 455, 440, 243, 237, 232, 220.
- The walk after a pull to the side is turned to the hand (on by his yes, 455): the body walks after the hand facing forward and brakes behind a hand that stops by its recorded stop. By: `balance.pull_walk_turn` 1, `balance.pull_walk_turn_stop` 1, `balance.pull_walk_turn_stop_past_cm` 10, `balance.pull_walk_turn_fade_s` 0.5 (its clip, let go, fades over 0.5 s, so that no knee bends the other way), `balance.pull_walk_held_yield` 1 (past the hand, the foot in the air set down while the lead pushes nothing further along the way: the hand stops the body); `pull_walk_tug` holds its drift to 110 cm as `pull_walk_turn_tug`. Decisions: 481, 455, 434, 436, 432.

### 6. Behaviour and perception

**Fear and staying down**

- A body the player has hurt is afraid and stays down, covered, while the player is near; no longer afraid, it gets up with the player near; the command get_up sets the fear aside at once. By: `behaviour.fear` 1, `behaviour.stay_down` 1, `behaviour.fear_stay_down` 0.2. Decisions: 67, 62, 41.
- Fear grows by 0.02 a N*s of a hit and by 0.2 a threat, and is gone in a straight line over 15 s from the last hit or threat; nearness alone does not feed it. By: `behaviour.fear_per_ns` 0.02, `behaviour.fear_per_threat` 0.2, `behaviour.fear_fade_s` 15. Decisions: 62, 41.
- The player is near within 120 cm over the floor of the nearest body of the character and no longer near beyond 150 cm; a body that stayed down gets up 1.5 s after the player has gone. By: `behaviour.near_cm` 120, `behaviour.near_margin_cm` 30, `getup.rest_s` 1.5. Decisions: 62.
- For the body the player is the head (the desktop's camera, the headset's head) and, in the headset, the player's capsule; a session tells the body the head always, with the perception or without. By: `Source/SandboxSession/Private/SandboxPlaySubsystem.cpp`; `behaviour.look_viewer_together_cm` 50. Decisions: 64.
- A get-up under way when an afraid body's player comes near is lowered, not dropped: its clip runs back at 0.7 of its pace, the pelvis no faster down than 0.8 m/s, then the attempt is given up and the world's pull let go over 1.5 s. By: `behaviour.lower_rate` 0.7, `behaviour.lower_turn_s` 0.3, `behaviour.lower_max_mps` 0.8, `behaviour.lower_release_s` 1.5. Decisions: 59.
- While a get-up is lowered a held arm is not answered: it goes with the body, and the lowering does not wait for a hold. By: the arbiter of limbs, `Source/SandboxBody/Public/SandboxLimbClaims.h`. Decisions: 70, 63.

**The cover of a struck place**

- A hit on a body that lies or rises, of 10 N*s or more on the head or 40 N*s on the trunk, the groin or a leg (a press sums too), makes the body give its get-up up and cover the struck place for 3 s. By: `behaviour.protect` 1, `behaviour.protect_from_head_ns` 10, `behaviour.protect_from_ns` 40, `behaviour.protect_hold_s` 3.0. Decisions: 67, 65, 45.
- The head's protective pose is written as joint angles, not taken from a clip, and held lying by muscles of its own, in over 0.5 s. By: `poses.protect_head`; `behaviour.protect_spine_nm_per_rad` 200, `behaviour.protect_neck_nm_per_rad` 40, `behaviour.protect_arms_nm_per_rad` 120, `behaviour.protect_legs_nm_per_rad` 200, `behaviour.protect_damping_s` 0.15, `behaviour.protect_blend_s` 0.5. Decisions: 61.
- A leg's cover begins 0.15 s after its hit, and not at all if a hand takes hold of a leg meanwhile; a hand that takes a leg lets a leg's cover go. By: `behaviour.protect_held_leg` 1, `behaviour.protect_leg_wait_s` 0.15. Decisions: 73.
- The head's cover on the floor is both palms together on the back of the head, 3.5 cm either side of its middle, held by contact, the elbows forward and in before the face; on a body on its back too. By: `behaviour.cover_head_palms` 1, `behaviour.cover_head_spread_cm` 3.5, `behaviour.palm_head_elbow_out` -0.6, `behaviour.palm_head_elbow_up` 0.3, `behaviour.palm_head_elbow_fore` 1, `behaviour.cover_head_floor_share` 1. Decisions: 170, 165, 139, 99.
- A lying body that is struck takes hold of the struck place with its palms over the cover's pose: both palms on a struck belly or groin, a hand that touches a struck thigh, held by contact and not near it at a distance; a struck leg's place, which has no point of the blow, is on its front at the middle of its length, not at its knee end. By: `behaviour.cover_palms` 1, `behaviour.cover_leg_across` 1. Decisions: 470, 170, 142, 138, 98.
- The palms let go before the cover does, so that the arms are back in the cover's pose as it fades. By: `behaviour.palm_turn_out_s` 0.15, `behaviour.palm_release_s` 0.6. Decisions: 165.
- A body on its back with no cover under way takes a palm let go from above its chest down onto its trunk first, over 0.5 s, and lets it go from there; let go where it was, the arm went to its pose by its joints and the hands rose into the air. By: `behaviour.palm_lower_lying` 1, `behaviour.palm_lower_s` 0.5, `behaviour.palm_lower_out_cm` 12, `behaviour.palm_lower_side_cm` 10. Decisions: 478.
- A body face down that covers itself, lying or giving up a get-up afraid, keeps half of the cover's leg bend: it stays on its front and draws its knees part way; the whole curl put it onto its knees and flung it onto its side. By: `behaviour.cover_prone_legs` 0.5. Decisions: 482.
- A cover held 2 s without a hit tires: the muscles of its legs, trunk and neck go down to 0.15 of their strength over 1.5 s, the arms keep the cover, and a hit that starts a cover brings the strength back. By: `life.cover_tire` 1, `life.cover_tire_after_s` 2.0, `life.cover_tire_in_s` 1.5, `life.cover_tire_share` 0.85. Decisions: 369, 346.
- The give of a lying body's struck part, tried and left at 0 by the data, is gone: `reactions.lying_flinch` (and `rising_flinch`) deleted with their code (decision 584). Decisions: 584, 142.
- A cover that peeks at the player (on by his yes, 455): a body that stays down afraid under the head's cover turns its head to the player near it for 1.2 s every 2.5 to 5 s, its look let past the gaze's bounds and the cover's bow of the neck given up (on its back the face turns to him; sitting against the chair the head lifts toward him). By: `life.cover_peek` 1, `life.cover_peek_yaw_deg` 70, `life.cover_peek_pitch_deg` 50. Decisions: 455, 435, 437, 346.

**Palms on a struck place and pain shown**

- A palm is held on its place by the hand's own press: under 3 N it is moved in at 25 cm/s, over 20 N back out, and a hand that touches is not moved along the surface. By: `behaviour.palm_press_min_n` 3, `behaviour.palm_seek_cm_per_s` 25, `behaviour.palm_press_max_n` 20. Decisions: 170, 164.
- The servo that takes a palm's miss away adds up only while the hand is still against the struck body, three times the miss a second, within 15 cm. By: `behaviour.palm_seek_still_cm_per_s` 30, `behaviour.palm_servo_per_s` 3, `behaviour.palm_servo_max_cm` 15. Decisions: 164.
- A point out of the surface that the hand comes to first is built and stays at 0. By: `behaviour.palm_approach_cm` 0. Decisions: 164.
- The arm that lays its palm has the standing arm's time and is twice as strong standing, five times lying; a lying arm comes to the face within the hold's first 1.5 s. By: `behaviour.palm_arm_damping_s` 0.15, `behaviour.palm_arm_strength` 2, `behaviour.palm_arm_strength_lying` 5, `behaviour.knockdown_face_reach_s` 1.5. Decisions: 172, 171, 169.
- Knocked down by the head, the lying body holds its face in both palms from 0.3 s after it lies, for 2.5 s, then gets up; a limp fall after a knockdown is not built. By: `behaviour.knockdown_face` 1, `behaviour.knockdown_face_after_s` 0.3, `behaviour.knockdown_face_s` 2.5. Decisions: 170, 137, 99.
- FR-62: after a fall whose head met the world hard, the lying body shows pain: both palms on the face if it can be reached, else the free hand's palm on the reachable side or back of the head, held 2.5 s; none when no free hand reaches; the body is not turned over first. By: `behaviour.fall_hurt` 1, `behaviour.fall_hurt_side` 1, `behaviour.fall_hurt_from_mps` 1.4, `behaviour.palm_hold_s` 2.5. Decisions: 172, 171, 141.
- While palms hold a place of a lying body, the rest after its fall is judged by the bodies that are not the arms, the clavicles, the neck and the head. By: the runner's measure, `Source/SandboxHarness/Private/ScenarioRunnerSubsystem.cpp`. Decisions: 169, 137.
- The palms are a user of their own in the arbiter of limbs: after the fall and the steps, before the cover, the guard, the held arm's answer, a command and staying down. By: `Source/SandboxBody/Public/SandboxLimbClaims.h`. Decisions: 167, 70.

**Commands and the offered hand**

- The command get_up is refused while the body stands, falls, is held by two hands, is pressed down or held up; its first attempt waits 0.3 s from the command; it is ended after 3 attempts or by stop. By: `behaviour.command_tries` 3, `behaviour.command_react_s` 0.3, `perception.react_s` 0.15. Decisions: 68.
- A get_up or a give_hand lets the protective pose go 0.3 s after it is told, and the wish to stay down is set aside at once. By: `behaviour.command_cover_react` 1, `behaviour.command_react_s` 0.3. Decisions: 74.
- Told give_hand, a lying body reaches the arm of its nearer shoulder for the player's nearest open hand within 84.6 cm, keeps to that hand for 6 s and begins no get-up meanwhile. By: `behaviour.give_hand` 1, `behaviour.offer_reach_cm` 84.6, `behaviour.offer_s` 6.0, `behaviour.offer_arms_nm_per_rad` 120. Decisions: 160, 157, 156, 71.
- Once a hand takes the offered arm the body gets up on it; a pull within 60 degrees of straight up is a help and does not slow the clip, any other pull is a hold as ever. By: `behaviour.offer_along_deg` 60. Decisions: 71, 47.
- The command give_hand is taken from the floor at any moment: told during a cover, the hand is offered once the cover is over; told in a fall, a roll or a rise with the pelvis under 50 cm, the get-up is turned back and the hand offered once the body lies; higher up it is refused; a new hit ends the offer. By: `behaviour.offer_turn_back_cm` 50. Decisions: 94.

**The struggle**

- A lying body that two hands drag struggles, drawn once a drag with a chance of 0.5 and a vigour from 0.4; whether it gets free is the grip's own rules (45 cm behind for 0.25 s, 450 N for 0.1 s), which are not eased for a limb that struggles. By: `behaviour.struggle` 1, `behaviour.struggle_chance` 0.5, `behaviour.struggle_vigour_min` 0.4; `effectors.hand.grab_slip_cm` 45, `effectors.hand.grab_slip_s` 0.25, `effectors.hand.grab_max_force_n` 450, `effectors.hand.grab_overload_s` 0.1. Kept as built until he sees a struggle in the headset. Decisions: 451, 445, 72, 44. (Question 11 below; answered by 451.)
- Struggling, the arms are drawn in to 42.3 cm and the legs to 68.2 cm, and no limb's target moves faster than 4 m/s (a grip of two that goes turns a free leg's dig-in way at once). By: `behaviour.struggle_pull_in_cm` 42.3, `behaviour.struggle_leg_in_cm` 68.2, `behaviour.struggle_target_mps` 4, round the limb's root rather than across it (`behaviour.struggle_target_arc` 1). Decisions: 492, 473, 160, 157, 156, 72.

**The breath**

- A lying body breathes, from 2.5 s after it lies. By: `behaviour.breath` 1, `behaviour.breath_after_s` 2.5. Decisions: 110, 102.
- The breath begun also once no part of the lying body has gone further than 0.5 cm for 0.5 s (by distance, as C18's measure), on by the owner's yes on its film `Saved\Films\d589_breath`; C18 is within, and `palm_cover_head_lying`'s limit of an arm's first-tick turn is 98 degrees. By: `behaviour.breath_still_s` 0.5, `behaviour.breath_still_cm` 0.5. Decisions: 595, 589.
- The floor a lying body keeps taken only from where it last stood upright, so that a foot thrown onto a chair or a table in a fall does not make that the floor, on by the owner's yes on its film `Saved\Films\shu_chair43`: C19's share given up 12% to 6.7% and the body at the chair stands. By: `balance.support_height_upright` 1. Decisions: 595, 591.
- Just after a fall the lying body's breath is three times as deep (deeper by twice its depth) and quiets as its rate does; a placed arm's twist beyond its range is held without a turn over for a body that lies or gets up, so that a palm on the head or the chest does not flip its shoulder's target. By: `behaviour.breath_effort_depth` 2, `balance.arm_twist_hold` 3; `getup_laid_beside_table_front`'s start within 15 cm. Decisions: 455, 447, 446.
- On a body that lies with its front not toward the floor, a placed arm's shoulder asked to turn past the 151-degree mark going by the way that keeps the elbow highest (so the breath's phase cannot drive a covering elbow into the trunk and the floor), on by the owner's yes on its film `Saved\Films\d588_arm`, its side held through a band about a body on its side; on a body that does not lie so, the way by the shoulder's reference holds past the mark. By: `balance.arm_blend_by_lift` 1; `FSandboxAnimInstanceProxy::PlaceLimbs` (no switch since decision 593). Decisions: 595, 593, 588, 579.
- A body whose front looks at the floor breathes by a pose of its own, the chest bent forward 30 degrees so that the middle of the back rises: none of it under 20 degrees below level, all of it from 45, following over 1 s. By: `behaviour.breath_front` 1, `behaviour.breath_front_from_deg` 20, `behaviour.breath_front_full_deg` 45, `behaviour.breath_front_turn_s` 1.0, `poses.breath_front`. Decisions: 158, 111, 110.

**Looks**

- An upright body struck with 8 N*s or more turns its head 0.5 s later toward the player's head when one is told within 3 m, else to a point 120 cm back along the blow, for 2 s, at the gaze's pace and within its 35 degrees. By: `behaviour.look_at_blow` 1, `behaviour.look_from_ns` 8, `behaviour.look_delay_s` 0.5, `behaviour.look_hold_s` 2.0, `behaviour.look_reach_cm` 120, `behaviour.look_viewer_cm` 300, `perception.gaze_max_yaw_deg` 35. Decisions: 92. A thing with weight that no hand holds, coming at 2 m/s or faster, is looked at from 1.5 N*s instead of 8 (`behaviour.look_thing_ns` 1.5, `behaviour.look_thing_from_mps` 2; decision 525). A blow more down than across on a leg or a foot from a thing with weight that no hand holds, a thing let fall on it, is looked at where it struck, not back along the blow nor at the player (`behaviour.look_down_struck` 1; decision 530); a hand's blow or a held bat's from above is looked at as any other. A foot so struck is pulled out from under the thing 0.3 s after the blow, a regrouping step of 20 cm away from where it was struck, and the other foot then closes the stance (`life.pull_foot_out_cm` 20, `life.pull_foot_out_after_s` 0.3; decision 532). A body that lies on its back looks at such a blow on a leg by the same look, its head coming up off the floor, and the look ends as it leaves the floor (`behaviour.look_lying_struck` 1; decision 533).
- Once it has lain 1 s, a lying body watches the player's head while one is told within 2.5 m, inside a cover as well; the head goes back as the body leaves the floor. By: `behaviour.watch_lying` 1, `behaviour.watch_lying_after_s` 1.0, `behaviour.watch_lying_cm` 250. Decisions: 93.

**What the body sees, and the guard**

- The gaze, the anticipation and the guard are at 0 in the files and on only in a session that sees; whether they go on is decided in the owner's next session in the headset, with `-Perception` and without (584). By: `perception.gaze` 0, `perception.anticipate` 0, `perception.guard` 0, `perception.guard_things` 0; `Tools\play.ps1 -Perception`. Decisions: 584, 215, 176.
- In such a session the guard is graded by the threat's distance: both hands ready before the chest with a fist 80 to 50 cm from the face, before the face with loose half-closed hands from 35 to 18 cm. By: `perception.guard_graded` 1, `perception.guard_ready_far_cm` 80, `perception.guard_ready_near_cm` 50, `perception.guard_face_far_cm` 35, `perception.guard_face_near_cm` 18. Decisions: 215, 214, 203, 187.
- In such a session a thing seen coming at the head raises both open hands before the face, 38 cm out and 4 cm apart, held 0.3 s after the thing stops coming, on by the owner's word on the film `morphix_five\4_hands_before_face`. By: `perception.guard_graded_things` 1, `perception.guard_graded_things_hold_s` 0.3, `_fore_cm` 38, `_spread_cm` 4. Decisions: 596.
- The guard with both forearms held out before the face, turned back by the owner, is gone: `perception.guard_both` and its values deleted with their code and its three scenarios (decision 584). Decisions: 584, 187, 176.
- A hand only near the face is anticipated as a blow, left as it is. By: `perception.anticipate_near` 1. Decisions: 223.

**Audit 10's fixes of the body's life (their rows are with the body's balance, the fall and the get-up; here only which are on)**

- Kept by the owner's yes and on: `life.stir` 1, `life.idle_look` 1, `life.idle_shift` 1, `life.hold_look` 1, `life.command_look` 1, `life.vary` 1, `life.cover_tire` 1, `life.lie_rest` 1, `life.press_look` 1, `life.hold_hand` 1, `life.arm_pull` 1, `life.stagger_hands` 0.8, `life.regroup_shift_min_s` 0.1, `life.lead_fall` 1. Decisions: 369.
- Made again or switched on, each kept by his yes on its film: the hand that lies on a hurt thigh, the hand that lies on a struck chest, the rise at a man's pace, the step that fails in a fall. By: `life.hurt_leg` 1, `life.hurt_trunk` 1, `life.rise_pace` 1, `life.fall_step` 1. Decisions: 383, 382, 381, 380, 374, 373, 372, 371, 369.
- On as built, with what he asked made again of their films done elsewhere (the follow from a wide stance, the turn onto the front): `life.neck_reflex` 1, `life.regroup_soon` 1, `life.rise_hit` 1. By: `life.follow_lifted_s` 0.05, `getup.turn_front` 1. Decisions: 390b, 388, 379, 369.
- Stays at 0: the bound on the feet. By: `life.straddle_side_cm` 0, `life.straddle_fore_cm` 0. Gone with their code: the head held level (not made again) and the arms against the stepping leg, `life.head_level` and `life.arm_swing` deleted (decision 584). Decisions: 584, 391, 376, 369, 350.

- A body that sits slumped against furniture or a wall breathes by its shoulders, chest and head; kept on at the price of one fall of the stand pressed by 300 N. By: `behaviour.breath_sit` 1, `poses.breath_sit`. Decisions: 218, 217, 216, 204.
- The hand to a struck chest and the hand to a hurt thigh do not begin on a body doubled over by a blow in the belly; the chest's hand draws its side from a chance stream of its own; the arm raised before a seen blow does not take an arm whose palm is laid. Decisions: 367, 363.

### 7. The player's hands, the grab and the session

**The hands' force and the grab**

- A hand's force cap is 300 N, also when two hands hold one body: the body is drawn onto its toes, and the effort shows as the hands' lag and the vibration. By: `effectors.hand.max_force_n` 300. Decisions: 46.
- A held arm of a body getting up yields or pulls in by the body's state, its bend carried with its reach; a tuning value forces either answer. By: `getup.arm_answer` 1 (0 nothing, 2 yields, 3 pulls in), `getup.arm_yield_scale` 0.3, `getup.arm_pull_scale` 1.5. Decisions: 392, 52, 48, 19.
- A standing body's held arm gives by the mechanics first; then the body yields, and a body pulled along the floor walks the pull's way (the legs that follow a pull, section 5). The reflex has no delay in the files. By: `reactions.reflex_delay_s` 0, `balance.pull_walk` 1, `balance.pull_walk_level_deg` 30. Decisions: 432, 103, 48, 19.
- A thing taken by its handle is held in the fist, the thing's longer part out of the thumb's side; not as it lay when the hand closed. The handle lies on the line in the hand that the four fingers close on tightest, base joint first, with no skin of the palm, the ball of the thumb or an open finger in it (the pads let 0.2 cm in), the thumb turned out before it wraps the handle; the fingers together, each joint closed until its own skin meets the thing. By: `effectors.hand.grab_handle_grip` 1, `effectors.hand.grab_grip_fit` 3, `effectors.hand.grab_grip_press_cm` 0.2, `effectors.hand.grab_grip_palm_clear_cm` -0.2, `effectors.hand.grab_grip_thumb_out_deg` 50, `effectors.hand.mesh_wrap_joints` 1, `effectors.hand.mesh_together` 1, `effectors.hand.mesh_wrap_skin_cm` 0.02, `effectors.hand.mesh_fist_base_deg` 90 (110, 75). Decisions: 495, 483.
- A scenario's thing may be a turned thing of `Specs/props` (a baseball bat): capsules along its profile, a lathe for its look. Decisions: 495.
- A thing let go flies with what the hand gave it, nothing added: a light throw barely moves the body, a heavy one off two hands makes it flinch or stagger; its mass shows through the hand's caps, and a held thing's turn through the wrist (20 N*m for a thing over 2 kg; up to 150 N*m for a lighter one, by its weight about the hand, decision 536). By: the hand's `effectors.hand.max_force_n` 300 and the grab's caps as they are; `effectors.hand.held_turn_max_kg` 2, `held_turn_max_torque_nm` 150. Decisions: 536, 496.
- A thing bounces by what it is made of and a turned thing rolls and comes to rest: a prop's own restitution (a bat's 0.7, 0.5 on the floor; a cardboard box's 0.1, a crate's 0) and a turned thing's resistance to rolling (a bat's 0.05 g), its friction the engine's. By: `tools.props.surface` 1, a prop's `"surface"` (`Specs/props/bat.json`). Decisions: 497.
- A thing thrown may be taken again where it came to lie, its handle into the fist as the first time, or caught in flight on the open palm; nothing added to the grab. A scenario's hand is sent to a thing by `"at_prop"` and `"turn_with_prop"`. By: nothing of the files. Decisions: 498.
- A thing held is turned with the wrist, the fist tight on it. A thing of up to 2 kg is turned by a wrist as firm as the thing's inertia about the hand asks, for a turn at 35 rad/s, its cap up to 150 N*m, the grab's hold on it as it was; a heavier thing keeps the hand's own values (no hand lifts the crate or the chair for it); the angular drive is damped toward the target's spin. A bat swung fast is 22 to 91 degrees behind as it meets, not 64 to 113, and strikes the chest with 79 to 143 N*s, a kick's measure; a bat thrown leaves along the fist; a hand that opens its grip on a thing passes bodies up to 0.1 s more while the thing is within 12 cm of it. By: `effectors.hand.held_turn_rad_s` 35, `held_turn_max_torque_nm` 150, `held_turn_max_kg` 2, `spin_target` 1. Decisions: 536, 521, 499.
- A thing is passed from hand to hand: the second hand takes it beside the first, which lets go. The second hand's grip line is taken the way of its grip axis, so that it no longer turns a thing the other holds end for end. By: `effectors.hand.grab_line_sense` 1. Decisions: 500.
- A second hand that closes on a thing the other hand holds takes it in its fist where it closes, on the thing's line, turned the least way; the blow is harder only by the second arm's own blow and the two fists' hold on the stick's turn, nothing added. The hold's multiple for a blow with a thing stays 5 (20 fells the body from 7 m/s with the fist's grip). By: `effectors.hand.grab_handle_grip` 1, `effectors.hand.strike_held` 1, `effectors.hand.strike_hold_scale` 5. Decisions: 484.

**The visible hands**

- The player's visible hands are a person's bare hands, cut by script from the first MetaHuman's body (the hand and 6 cm of the forearm, the cut the skin's colour), without collision, their fingers posed by our own C++ from the grip, laid so that their knuckles are where the XR mannequin's gloved hands had theirs (1 still shows the gloves); nothing is bought or downloaded without the owner's word. By: `effectors.hand.mesh` 2, `effectors.hand.mesh_wrist_back_cm` 3.35, `effectors.hand.mesh_close_s` 0.12, `Tools/player-hands.ps1`. Decisions: 494, 80, 76.
- While a hand holds a body each finger closes around it only as far as it can without lying in it; the fingers have no bodies of their own. By: `effectors.hand.mesh_wrap` 1, `effectors.hand.mesh_wrap_finger_cm` 0.9. Decisions: 81.
- The hand's bodies fitted to the visible hand are built and stay at 0 until the owner has felt the visible hand in the headset; the files' ball and plate stay. By: `effectors.hand.mesh_fit` 0, `effectors.hand.radius_cm` 4.5, `effectors.hand.palm_length_cm` 18, `effectors.hand.palm_width_cm` 9, `effectors.hand.palm_thickness_cm` 3. Decisions: 82.

**The kick and the desktop's verbs**

- In the headset the left controller's Y sends the kicking foot once a press at what the head looks at, or straight ahead; the foot rests under the head inside the player's body; a take stops a kick under way once, and the foot settles at its rest over its own time. By: `tools.headset.kick` 1, `tools.headset.kick_rest_forward_cm` 0. Decisions: 255, 84.
- On the desktop the slap is on Z (the right hand, open, swung across what is aimed at) and the push on X held (both hands open and reaching); the punch has no wind-up. By: `tools.slap.speed_mps` 7. Decisions: 225.
- On the desktop the player is the free camera, a tool; no capsule and no walking there, and walking there is not built. Decisions: 451, 225, 27. (Question 10 below; answered by 451.)
- A scenario's kick or fist at a lying body stops at the surface, as a person's does; the foot's tuning is the player's and is not weakened for it. By: scenarios `palm_kick_lying_belly`, `palm_kick_lying_thigh`, `palm_fist_lying_belly`. Decisions: 170, 168.

**Commands and the session**

- A command is the console's Sandbox.Command with get_up, stop or give_hand, in any session and as a scenario's console event (no event type of its own); the desktop's keys U, J and H send it, and in the headset the right controller's A (get_up) and B (stop) and the left's X (give_hand), once a press, with a buzz; a recording keeps it at its frame. By: `behaviour.commands` 1, `tools.headset.command_buzz_s` 0.08, `tools.headset.command_buzz_strength` 0.5. Decisions: 84, 71, 69, 68, 67, 42.
- A session's seed comes from the sessions' own counter (Saved/Play/session_seed.txt, 1 the first), is said in the log and written into the scenario that replays each recording; never the clock. Decisions: 66.
- A session opened on a scenario lays the body down and perceives as the scenario's run does. By: `Tools/play.ps1` with -Name. Decisions: 259.

### 8. The character and the room

- FR-66: the body is a man of about 70: 168 cm, about 80 kg, shoulders about 44 cm wide, chest about 100 cm round, waist about 90, hips about 100, each within a couple of units. By: the MetaHuman SandboxNPC70W (FR-66's body with the head replaced on 2 December); `Specs/physics/npc_body.json`, total mass 80 kg. Decisions: 160, 158, 154.
- The owner's figures are met as the body's mesh measures them, not as the model's own figures say; the body is built from the preset Walter with the belly drawn in, old but toned: on the mesh height 168.3, shoulders 43.9, chest 101.7, waist 93.7, hips 98.0 cm. By: `Tools\metahuman.ps1`, `docs/recon/body70/measure_body.py`; the build's settings are in the character asset. Decisions: 158, 157, 155.
- Every tuning value that stands for a length of the body follows the body's measured lengths, and the muscles follow its size: stiffness and torque cap 0.98 for the trunk, the collarbones and the legs, 0.94 for the arms, 1 for the neck and the head; the world's springs are left. By: `muscles.joints.thigh.stiffness_scale` 0.98, `muscles.joints.upperarm.stiffness_scale` 0.94, `muscles.joints.neck_01.stiffness_scale` 1; `docs/recon/body70/tuning70.py`. Decisions: 160, 157, 156.
- FR-67: the actions that take effort are slowed to an old man's in normal shape, catching the balance with the legs stays as it is, and a fall is called at 30 degrees. By: `getup.rate` 0.5, `life.rise_pace` 1, `thresholds.fall_tilt_deg` 30. Decisions: 382, 196, 163, 159.
- A scenario that a change of the body tips over its edge is put right by what the scenario is meant to show: none is marked a known failure to make the suite green, and no set of values is chosen by the number of scenarios it passes. By: `docs/recon/body70/edge_fixes.py`. Decisions: 160, 156.
- A recovery step aimed anew in the air moves its foot's target no faster than 10 m/s, which holds C25. By: `balance.reaim_max_cm_per_s` 1000. Decisions: 160.
- The rest after a fall does not count the breath of a lying body that nothing has acted on for a second. By: the runner's measure, `Source/SandboxHarness/Private/ScenarioRunnerSubsystem.cpp`. Decisions: 160.
- Passed by the owner's eye though outside a figure: the breath of a body that has fallen forward and lies more on its side has pauses up to 1.9 s (a body laid on its chest is held to 1.1 s since decision 455), and the scenario of the centre of pressure allows 0.2 cm fore and aft. By: `Scenarios/breath_lying_flat.json`, `Scenarios/breath_lying_front.json`, `Scenarios/measure_cop.json`; C51 in `docs/natural-body.md` names the 1.9 s. Decisions: 455, 451, 443, 163, 160, 158. (Question 19 below; answered by 451.)

- The test room is lit softer: a static direct lamp of 1800 and the stationary one of 1300, and four static lamps of 600 with a source radius of 30 cm at (+-150, +-100, 200), a metre off the walls; one lamp still casts the shadows, and the other rooms are as they were. By: `Specs/rooms/test_room.json`. Decisions: 280.

### 9. Clothes

- FR-68: a green military uniform without headwear, simple, without simulated cloth (that is M5's): the default character wears the bought outfit, Lespol's Military Outfit 2, its assets committed whole under Content/Outfits/MilitaryOutfit2 and the package itself out of git. Decisions: 307, 159.
- The cloth is painted by script from a spec in a four-colour pixel camouflage, a pixel of 0.2 cm, at 0.6 of its brightness, the outfit's seams, folds and wear kept as shading. By: `Specs/clothes/uniform_emr.json` (the pattern's pixel 0.2 cm, the jacket's and the trousers' gain 0.6), `Tools\outfit-style.ps1`. Decisions: 307.
- The patches are sewn on blank, in two olive shades, with no emblem or lettering: two name tapes, a round patch on the chest, a panel on each sleeve. By: the jacket's patches in `Specs/clothes/uniform_emr.json`. Decisions: 307.
- Each name tape lies on its pocket's flap, cut on the flap's own cloth and turned along its top seam, its middle across as the front view shows the flap, its height the middle of the flap's cloth. By: the patches tape_right and tape_left: lay cloth, length up, turned -7 and 5 degrees. Decisions: 315, 313, 311.
- The round patch, 7 cm, lies over the middle of the right pocket as the standing body is seen from the front, sewn on the chest's piece alone so that the collar's tip lies over it. By: the patch chest_round at (-10.5, 139.6). Decisions: 315, 311.
- The sleeves' panels, 8 by 9.5 cm at 134.5 cm, are cut square on the cloth itself and turned to stand upright on the standing body. By: the patches sleeve_left and sleeve_right: lay cloth, turned -7 and 5 degrees. Decisions: 313, 311.
- The light stitches along every seam are out of the jacket's and the trousers' own surface and relief: no roughness under 0.76, no metal on the cloth, the threads' ridges out of the normal map. By: each garment's surface in `Specs/clothes/uniform_emr.json`. Decisions: 311.
- The light lines along the hems and seams, seen only close, stay; the matte cloth is not taken, in no spec, and not offered again. Decisions: 315, 311.
- The outfit's undershirt is cut to a T-shirt's round neck by a mask, on a material of our own. By: the undershirt's neck and own material in `Specs/clothes/uniform_emr.json`. Decisions: 307.
- The clothes collide with nothing, and the uniform is applied again after every build of the character. By: `Tools\outfit-style.ps1 -Name SandboxNPC70W -Steps apply`. Decisions: 307.

### 10. The face: shape

**The way of work**

- The face's shape changes only by local edits, one feature at a time, each taken by the owner on pictures of the photo, before and after; a point no edit reaches is kept to the bit. By: `Tools/head-local.ps1`, `Tools/python/head_local.py`, `Specs/face/local_edits.json` (14 edits on the base wrap `Specs/face/source/wrap_lids2`). Decisions: 281, 279.
- A fit of the whole head's shape to the photos is not offered again without the owner's word on what it may touch; its tool stays for measuring. By: `Tools/head-photo-fit.ps1`, `Specs/face/photo_fit.json`; nothing of the fit is in the character. Decisions: 279.
- What is said of a photo is measured first; a figure read off a sheet by eye is not put to the owner. By: a rule of work, no value. Decisions: 282.

**The edits as they stand** (edits 4, 5, 12, 13 and 14 of the spec are the lids' and are under the lids)

- The ears and the skin round them are 1.2 cm up. By: edit 1, ear_lift, cm 1.2. Decisions: 281.
- The ears are 1.5 cm further back, whole, as far from the head's middle as they were; the skin in front of the ear is stretched in a narrow strip, told to the owner. They are not turned further out. By: edit 2, ear_back, cm 1.5, with_the_head_sideways false. Decisions: 414, 282.
- The groove under each eye is filled by 1 mm at most; the lids, the bag and the socket's depth are not touched. By: edit 3, groove_fill, cap_cm 0.1. Decisions: 286.
- The hollow of the nape is filled by 0.8 cm, the neck deeper and no wider; the neck's width is the photo's and is not changed. By: edit 6, nape_fill, back_cm 0.8 between z 143.5 and 157.5 cm. Decisions: 298.
- The hollows beside the lower face's middle line are filled: under the jaw's edge 1.0 cm, beside the chin 0.4 cm, under the cheekbone 0.3 cm; the skull and the middle line are not touched; more or less of the jaw's fill is not offered again without his word. By: edits 7 to 9, kind swell. Decisions: 414, 407.
- The groove and the cords of the neck's front are made even. By: edit 10, smooth, full 0.4, passes 30, share 0.5. Decisions: 414, 407.
- The front of each cheek is filled by 0.3 cm at most; the fold from the nose's wing to the mouth's corner is deeper with it and is not softened. By: edit 11, swell, cm 0.3, centre_cm 4.9, -7.9, 152.5. Decisions: 414, 412.
- The mesh's own fold beside the mouth stays as it is: a smoothing of it was built and dropped. By: no edit of the spec. Decisions: 410.
- The skin where the forehead turns into the top of the head is not raised. By: the kind vault_raise stays in `Tools/python/head_local.py` and is in no spec. Decisions: 294.

**Builds and sources**

- The template step keeps the head apart from the body, so that a change to the wrap's neck arrives whole. By: `Tools/metahuman-head.ps1`, -IsolateHead 1 by default. Decisions: 298.
- The freelancer's import and delivery are deleted; the base wrap and the base bake in `Specs/face/source` are the only source of the shape and the skin, and a build of the face makes the import again. By: no folder Content/HeadImport on the disk today. Decisions: 303, 279.
- After every build of the face: the fold's maps made again, forced; the lashes' colour and opacity set again on the built materials (the lashes' type needs the build itself); the clothes' style applied again; both grooms styled again and their colours set again. By: `Tools/face-fold.ps1`, `Tools/metahuman-head.ps1` (the lashes' step), `Tools/outfit-style.ps1`, `Tools/hair-style.ps1` (both specs), `Tools/metahuman-outfit.ps1` (the colours alone). `Specs/face/lid_close.json` is put back from git after a build (question 8 below, answered by 451). Decisions: 417, 416, 415, 310, 308.

### 11. The face: skin

**The base and the tone**

- The MetaHuman's pores, spots and fine relief are laid over the face's own colour and normal map, and the face's own relief is 1.4 times as steep. By: `Tools/python/head_detail.py` from `Specs/face/skin_detail.json`: fine_share 0.85, mid_share 0.5, normal_share 1.0, face_normal_gain 1.4. Decisions: 278.
- The skin is warmer by one gain a channel of the linear colour, on the face and the body alike; the tints by place lie over it. By: tone_gain 1.07, 0.985, 0.815. Decisions: 404, 290.

**Zones with their own values** (the spec's zones, 8 entries, and lid_clean)

- On the neck nothing of the MetaHuman's detail is laid a second time and the creases are kept by 0.6, the pores as they are. By: zone the neck: fine_share 0, mid_share 0, normal_share 0, face_normal_gain 0.6, face_colour_fine 0.6, face_pores_gain 1.0. Decisions: 284.
- Under each eye and beside its outer corner the face's own relief is kept by 0.7; the colour there as it is. By: the two zones under an eye and beside it, face_normal_gain 0.7. Decisions: 285.
- On each cheek and jowl, on the chin and round the mouth the MetaHuman's lines in the relief are kept by 0.35 with its pores whole, and its fine detail in the colour by 0.4. By: three zones, normal_share 0.35, normal_pores_share 1.0, fine_share 0.4. Decisions: 414, 406, 287.
- On the forehead the MetaHuman's colour is weakened; the relief is not touched. By: zone the forehead, fine_share 0.4, mid_share 0.15. Decisions: 288.
- The photos' ten lines of the forehead are drawn in the colour and the relief, and the head's own creases are the fainter lines between them. By: the spec's lines, 10 entries (shade 0.107 to 0.419, depth_tx 1.21 to 4.72); zone the forehead's lines, crease_shade 0.25, face_normal_gain 0.8. Decisions: 414, 405, 289.
- The upper lids' skin that an open eye hardly shows is clean of the bake's lashes and streaks. By: lid_clean, shown_under 0.8, reach_tx 60, feather_tx 20, mh_share 1.0; the zone `Specs/face/lid_shown.png`, read from the mesh by `Tools/python/lid_zone.py`, read again from the lids as they were on 7 December (454); read again after a change of the lids' shape, on a sheet before and after. Decisions: 454, 451, 306. (Question 18 below; answered by 451, done by 454.)

**Relief taken out of the normal map** (the spec's normal_smooth, 7 patches)

- The left temple's two upright ridges are out of the relief, the pores kept; the right temple is left alone. By: patch the left temple's ridges, keep_finer_tx 6. Decisions: 283.
- The delivery's crease along the jaw's edge is out of the relief and made even in the colour. By: patch the crease under the jaw's edge, keep_finer_tx 3; tint the line under the jaw's edge, even 0.6. Decisions: 414, 407.
- The crisp line from each corner of the mouth down to the jaw is out of the relief; on the left its dark line in the colour is made even, its start at the corner kept. By: two mirrored patches, keep_finer_tx 3; tint the dark line down from the left corner of the mouth, even 0.8, even_finer_tx 4. Decisions: 414, 410.
- The delivery's crease from each eye's outer corner outward, and on the left eye the fold's baked slope before the corner, are out of the relief; a thin line from the corner outward stays. By: three patches, keep_finer_tx 3. Decisions: 423.

**Colour by place** (the spec's tints, 20 entries)

- Beside each eye's inner corner half of the bake's brown bar is made even, and 0.4 of the red line along the crease under each lower lid. By: four tints, even 0.5 and even 0.4. Decisions: 414, 403.
- The skin under the eyes and the eye white are left as they are: measured, they are the photos'. By: nothing in the files. Decisions: 403.
- The cheeks, the jowls and the nose are fuller in colour by a gain on green and blue, and the red line in the fold beside each nostril is made even; a paler flush of the cheeks is not offered again without his word. By: gains 1.0, 0.86, 0.77 (cheeks), 1.0, 0.90, 0.83 (jowls), 1.0, 0.91, 0.85 (nose); even 0.7. Decisions: 414, 404.
- The lips are pink against the skin, their shape not touched; the lips' colour is not offered again without his word. By: gains 0.88, 0.76, 0.78 (upper lip) and 0.84, 0.70, 0.72 (lower lip). Decisions: 414, 406.
- The chin and the skin round the mouth are darker and no redder than the bake; a lighter skin round the mouth is not offered again without his word. By: tint the lower face's colour, gain 0.81, 0.855, 0.875. Decisions: 414, 411, 406.
- The ears' colour is nearer the face's own. By: tint the ears' colour, saturation 0.85; tint the ears' hollows, even 0.85, even_finer_tx 6. Decisions: 414, 408.
- The skin between each brow and the upper lid's crease and in the socket beside the nose's root is darker. By: gains 0.736, 0.745, 0.736 (under each brow) and 0.855, 0.89, 0.878 (each socket). Decisions: 431, 430.
- The stubble's grey is not drawn. By: nothing in the files. Decisions: 406.

**Wrinkle maps and lashes**

- The wrinkle maps have five regions, each a share of one switch, all on; a switch over 0 that reaches no material is an error. By: `face.wrinkle_maps` 1; `face.wrinkle_lids`, `face.wrinkle_brows`, `face.wrinkle_cheeks`, `face.wrinkle_mouth`, `face.wrinkle_neck` 1 each. Decisions: 319, 314, 305.

### 12. The face: lids

- The upper lids at rest are not raised by the rig, and the eyes at rest stay raised; the pupils' aim and the lids' follow of a raised eye lie on top. By: `face.eye_widen` 0, `face.eye_look_up` 0.2; `face.pupil_aim` 1, `face.lid_follow` 1. Decisions: 291, 278.
- The upper lid's edge is an arch and the lower edge lies a little lower. By: edit 4, lid_arch: the upper edge down 0.105 cm over the iris, 0.23 toward the outer corner, 0.15 toward the inner; the lower 0.085 cm at most; the skin follows to 1.4 cm above and 1.0 cm below. Decisions: 292.
- Both edges lie lower against the iris: a little white shows under it and the upper lid comes down to the pupil; a raise of the left lid's edge in the shape is by the owner's word only. By: edit 13, a second lid_arch: upper 0.08 cm, lower 0.15 cm, side_share right 1.3. Decisions: 431, 428, 416.
- The eye's corners are down with the lids round them, so that the upper edge is an arch on the photos' line; the lids against the iris stay as edit 13 has them. By: edit 14, canthus_drop: outer 0.18 cm, inner 0.12 cm. Decisions: 417.
- The skin over the drawn fold's line is brought forward by 2 mm at most. By: edit 5, lid_fold, forward_cm 0.2; on the left eye along the line 426 moved the drawn fold to (2.7 mm lower over the pupil). Decisions: 452, 451, 295. (Question 17 below; answered by 451, the trial taken by 452.)
- The skin between the upper lid's edge and the brow hangs over the eye's outer half, the gentler of two trials, and ends at the eye's outer corner. By: edit 12, lid_hood: drop 0.19 cm at most (0.10 at 0.95 cm outward, nothing at 1.07), lip_cm 0.39, to_cm 0.85, forward_cm 0.12. Decisions: 422, 415, 414.
- The fold drawn over each upper lid is a thin line on each eye's own line of the photos, the left one lower since its move. By: the spec's folds in `Specs/face/skin_detail.json`: width_tx 3.0, under_shade 0, shade 0.9, shade_rgb 0.85, 1.0, 1.15, depth_tx 3.0, bulge_tx 3.0, ends_fade 0.3. Decisions: 426, 424, 403, 295.
- The drawn fold stays in the skin's textures and the rig takes it out as the lid comes down or the brow goes up; its maps are made again after each change of the fold's line. By: `face.wrinkle_maps` 1, `face.wrinkle_lids` 1; `Tools/face-fold.ps1` from `Specs/face/fold_follow.json`. Decisions: 426, 424, 308.
- The shut lids meet by a corrective on the lids' joints by the blink's share: translations only, ten joints an eye; its spec is fitted by the tool and never written by hand, the upper edge aimed 0.8 mm under the lower. By: `face.lid_close` 1; `Specs/face/lid_close.json`; `Tools/lid-close.ps1`, -CrossingMm 0.8; after a build of the face 420's fit is put back from git, and a new fit goes in only by his yes on a sheet. Decisions: 451, 422, 309. (Question 8 below; answered by 451.)
- The corrective's fit the owner took weighs the smoothness 10 and the skin 3: the shut lids meet along an even line, the half-way blink 0.1 to 0.3 mm more open. It is kept on today's shape; a fit made again on it was not taken. By: `Specs/face/lid_close.json` as committed in e41884a; defaults of `Tools/python/lid_close.py`. Decisions: 422, 421, 420.
- The shut lids' crossing is bound by the MetaHuman's own head's, an even crossing of 1.6 mm at most, and the wet rim under the upper lid's edge is left to the lashes. By: no value. Decisions: 309, 305.
- The lids are measured on the skin itself, the same way on every head: a shut eye's gap is the eyeball a viewer straight in front sees, the overlap the lower lid's edge over the upper's. By: `Tools/face-probe.ps1`. Decisions: 305.
- Measured and left as they are: the lower lid toward the outer corner, the sheets from three quarters, a dark fold over the inner corner. By: no change. Decisions: 420, 292.
- The look round the eyes is not checked in the headset, which is never run without the owner. By: no run. Decisions: 420.

### 13. The face: the look

- The irises are a grey with a little green at the photos' lightness; the pupil, the sclera and the eye's shape are as they were. By: `Specs/face/eyes.json` (the two colours 0.38, 0.79 and 0.34, 0.55, saturation 1.2, tint 0.7), set by the eyes step of `Tools/metahuman-head.ps1` and baked by the build. Decisions: 297.
- The eyes look at what the body's attention is on: the point its neck is turned to, else the nearest viewer within 3 m, whether the body perceives or not. The face asks, the body does not know it has a face, no hash moves. By: `face.gaze` 1, `face.gaze_viewer_cm` 300; scenario `face_gaze`. Decisions: 325, 320.
- The eyes jump as a person's and stop at their range; the rest of a turn is the head's. By: `face.gaze_speed_dps` 400, `face.gaze_max_yaw_deg` 30, `face.gaze_max_pitch_deg` 20. Decisions: 320.
- The eyes make small moves by the run's seed, from a stream of the face's own chance; they move no blink. By: `face.darts` 1, `face.dart_min_s` 0.8, `face.dart_max_s` 3, `face.dart_deg` 2. Decisions: 325, 320.
- The look controls' ranges are the rig's own, measured by the probe and kept in the code as named constants; another rig needs its own. By: `Source/SandboxCharacter/Private/SandboxFaceRigComponent.cpp` (30 degrees up, 40 down, 42.6 out, 37.5 in). Decisions: 320, 261.
- Each eye is turned up by what its pupil points under its joint's look, measured on the face mesh itself (3.0 degrees the left eye, 4.1 the right), whatever aimed the eye: the rest, a key, the gaze. To a side nothing is corrected: the eyes' turn outward is a person's own. By: `face.pupil_aim` 1. Decisions: 419, 418.
- The lids follow an eye turned up over where the pose's own keys have it, in proportion to the turn: nothing at the rest or under it, nothing on a lid a blink brings down, less by as much as the eye's brow is raised. By: `face.lid_follow` 1, `face.lid_follow_deg` 5, `face.lid_follow_upper` 1, `face.lid_follow_widen_l` 1, `face.lid_follow_widen_r` 0.5, `face.lid_follow_lower_l` 0.5, `face.lid_follow_lower_r` 0.4. Decisions: 431, 428.
- The look's order of work, taken by the owner's word, stands so: step 1, the lids' follow, is on and kept by his yes; step 2, the brows darker and fuller, is taken; in the place of steps 3 and 4 the skin round the eyes is darker. By: the two lines above, the brows' lines below, `Specs/face/skin_detail.json`. Decisions: 431, 430, 429, 428.
- Steps 3 and 4 of that order are not offered: the brows drawn together at rest by the rig hardly show and give no furrow, and denser, darker lashes darken the lower lashes, which the photos lack. Nothing of them is in the files. By: `Specs/face/lashes.json` as decision 310 left it. Decisions: 430, 428.
- By the owner's word only: the two furrows between the brows, and a raise of the left upper lid's edge in the shape (his left lid lies 0.07 of the iris's radius under the right). By: no file. Decisions: 431, 430, 428.

### 14. The face: expressions and its own life

**The plan**

- The face is a track of its own, parts F1 to F14, in the owner's order: the lids' two defects first, then the expressions after his photos. Each part is passed by his yes on pictures. By: `docs/face.md`. Decisions: 304, 104.
- Of the plan F1 to F12 and F14 are done; only F13 is left. F13, the hands of e2 and e5 (a palm at the mouth, a raised finger), is put off and stays the owner's to place. By: `docs/face.md`, section 7. Decisions: 340, 336, 335, 304.
- The six photos stay on this disk alone, under Saved, with the look before the track beside them; the stand's sheets hold the photos and stay there too. By: `Specs/face/match.json` (the photos' folder). Decisions: 316, 304.

**Named expressions**

- The expressions are a spec: layers in order and names, each name of one layer, as raw controls of the rig; a control the rig lacks is an error when a face is made. Twenty names today: thirteen stock poses, five after the photos, fright and effort. By: `Specs/face/expressions.json`. Decisions: 338, 321, 312.
- Four layers, the emotion, the blink, the gaze and the mouth: one expression a layer at a time, eased from what the layer shows; the layers add over the rest and a scenario's keys, each control kept within 0 to 1; a layer takes an expression by a share. By: `Specs/face/expressions.json`, `Source/SandboxCharacter/Private/SandboxFaceLayers.cpp`. Decisions: 321, 312.
- One way in for everyone: the console command Sandbox.Face with a name and seconds, or none with a layer to empty it; a scenario asks by its console event. A change takes the ask's seconds, else the files' value. By: `face.blend_s` 0.3; scenario `face_named`. Decisions: 312.
- An expression after a photo is a named expression beside the stock ones: it shows only when asked for, changes no taken look and is not made the rest. Its values change only by the owner's word. By: `Specs/face/expressions.json`. Decisions: 322, 317.
- The gaze is no part of an expression after a photo: a photo's look into the camera or aside belongs to the gaze's layer (its stock look poses and the face's own gaze), and a hand in a photo is the body's (F13). By: `Specs/face/expressions.json`: the five expressions after the photos hold no look control. Decisions: 334, 330, 323, 317, 312.
- The expression stern, after photo e3, is taken: brows down 0.4 and together 0.2, lower lids up 0.3, upper lids held up 0.3, the mouth's corners up 0.3, the upper lip rolled out 0.2, the lower 0.12. By: `Specs/face/expressions.json`. Decisions: 322, 317.
- The expression scowl, after e4, is taken: brows down 0.8 and together 1 with their outer ends raised 0.6, upper lids up 0.6, eyes widened 0.3, lower lids up 0.3, the mouth stern's with the corners at 0.15 and a press of 0.1. The stock frown stays. By: `Specs/face/expressions.json`. Decisions: 327, 323.
- The expression soft_smile, after e6, is taken: an uneven smile (the left corner pulled 0.75, the right 0.45), the eyes slits that keep the iris, the lips closed. The stock smile stays. By: `Specs/face/expressions.json`. Decisions: 338, 329, 328.
- The expression brows_high, after e2, is taken: the brows' inner ends up 1, the outer 1 on the left and 0.7 on the right, the upper lids up 0.3. The stock brows_up stays. By: `Specs/face/expressions.json`. Decisions: 331, 330.
- The expression sharp_speech, after e5, is taken: the whole face in the emotion's layer, the lower teeth 0.1 down and the tongue down, in, bent down and thin by the rig's own controls. The stock speech and shout of the mouth's layer stay. By: `Specs/face/expressions.json`. Decisions: 335, 334.
- The laugh is out of the face: the spec has no laugh and photo e1 has no expression; of the smiles soft_smile and smile stay. By: `Specs/face/expressions.json`; scenario `face_skin` asks for soft_smile in its place. Decisions: 338.
- The teeth's colour and shape stay as they are (yellower than the photo's, with gaps, the middle pair longer). By: no file changed. Decisions: 338, 333, 332.
- The mouth's inside stays lit and pink where the photos' is dark: it is the mouth's material and no part of an expression; the teeth material's two values were tried and left. By: no file changed. Decisions: 337, 334.
- The expressions fright and effort are the session's own, taken by the owner as shown, and change by his word as the photos' ones do. By: `Specs/face/expressions.json`. Decisions: 326, 321.

**The face's own life**

- The face blinks by itself in every rendered run and session, the headset's too: 2 to 6 s between blinks, 0.1 s down, 0.04 s shut, 0.2 s up. By: `face.blink` 1, `face.blink_min_s` 2, `face.blink_max_s` 6, `face.blink_close_s` 0.1, `face.blink_hold_s` 0.04, `face.blink_open_s` 0.2; scenario `face_alive`. Decisions: 324, 318, T6.
- The blink's pauses and the eyes' small moves are drawn by the run's seed from streams of the face's own, never from the body's: the face draws nothing of the body's chance. By: `Source/SandboxCore/Public/SandboxChance.h` (the purposes Blink and Dart). Decisions: 320, 318.
- A blink shuts what is left open of the lids: half shut eyes blink too, and shut eyes stay shut. By: `Source/SandboxCharacter/Private/SandboxFaceRigComponent.cpp`. Decisions: 318.
- The face answers what happens to the body: its component hears the body's events and reads its perception, as an overlay does; nothing of the body is written, no hash moves. By: `face.react` 1; scenario `face_reacts`. Decisions: 326, 321, T6.
- One emotion at a time, by a fixed order: pain while a hit's pain lasts, else fright in a fall, else a wince before a blow seen coming, else effort in a get-up, else calm. A hard hit that fells the body shows pain through the fall, not fright. By: `face.wince_s` 1, `face.effort` 0.7. Decisions: 326, 321.
- Pain is by the hit's impulse, from a least share at 10 N*s to all of it at 90, and lasts longer the harder the hit; the eyes shut for a quarter of a second at any such hit. By: `face.pain_from_ns` 10, `face.pain_full_ns` 90, `face.pain_least` 0.4, `face.pain_hold_s` 1.2, `face.pain_fade_s` 1, `face.blow_shut_s` 0.25. Decisions: 326, 321.
- How fast each reaction comes and goes is fixed in the code as named constants. By: `Source/SandboxCharacter/Private/SandboxFaceReact.cpp`. Decisions: 321, 261.
- The tools that film or measure a keyed state of the face switch the blink, the gaze, the small moves and the reactions off for their own runs unless the call names the value. Any other film that needs open eyes at a set moment gives the blink 0 by its own tuning. By: `Tools/face-film.ps1`, `Tools/face-probe.ps1` (and through it `Tools/lid-close.ps1`), `Tools/python/face_match.py`. Decisions: 326, 325, 324.

**Wrinkles, lines and the flush**

- Each set's whole map is the original plus what the build's difference texture adds at a full mask, the lid fold's opposite on top in the first; of the colour difference only lighter and darker is kept, the gains stay 1. The build's difference way is not gone back to. By: `Specs/face/fold_follow.json` (the wrinkles' colour_hue 0, gains 1, 1, 1), `Tools/face-fold.ps1`. Decisions: 314.
- The brows' raise masks, brought to 0 over the fold, go into Epic's array of masks as two slices of ours: the only thing of Epic's the face's track writes, and every MetaHuman of the project reads it. The tool's restore step puts the array back. By: `Tools/face-fold.ps1`. Decisions: 314.
- This face's own lines are deepened by the expression in the same maps, the second set (the frown, the stretch, the neck, the nose) at 0. By: `Specs/face/fold_follow.json`, the wrinkles' own_lines: relief gains 2.0, 0, 1.75, colour gains 1.5, 0, 1.5, a band of 4 to 20 texels. Decisions: 339, 337.
- The skin flushes by the expression: a named expression's flush, followed with a lag, is given to the face's skin materials as their colour's multiply. By: `face.flush` 1, `face.flush_red` 1, `face.flush_green` 0.86, `face.flush_blue` 0.86, `face.flush_rise_s` 1.5, `face.flush_fall_s` 8; the spec's flush: pain 0.6, scowl 0.5, sharp_speech 1.0, effort 0.9; scenario `face_skin`. Decisions: 340, 337.

**The stand against the photos**

- The stand judges nothing: an expression is taken by the owner on pictures. A trial's camera is the photo's direction laid on the body's head at a portrait's distance; the first guess is the face finder's weights less the neutral photo's, through the spec's map. By: `Specs/face/match.json` (150 cm, 21 degrees across, neutral e3_neutral, gain 1.0, floor 0.1), `Tools/face-match.ps1`. Decisions: 316.
- The stand is in no check set and no bootstrap, since the photos are on this disk alone. By: `Tools/checks.ps1` and `Tools/bootstrap.ps1` do not name it. Decisions: 316.

### 15. Hair and brows

**The grooms and their colour**

- Every scenario with the character wears the styled copies of the wardrobe's grooms, the combed hair and the soft brows; the wardrobe's grooms are kept. By: `Tools/hair-style.ps1` from `Specs/hair/hairloss_combed.json` and `Specs/hair/brows_soft.json`; 373 scenario files name both bindings. Decisions: 277.
- The hair has two colours: the first, the back's, an ashen sand; the second, the temples' and the front's, nearly white. By: the default groom scalars of `Tools/metahuman-outfit.ps1` for the hair: hairMelanin 0.45, hairRedness 0.3, WhiteAmount 0.35, Desat 0.25, OmbreMelanin 0.06, OmbreRedness 0.3. Decisions: 397, 299, 276.
- Each strand has a tone, its share of the second colour, by where its root is from back to front: the back is darker, and darker strands lie among the light ones at the temples. By: `Specs/hair/hairloss_combed.json`, tone: share 0, 0.5, 0.9 at y -5.5, -2.5, 0.5 cm, spread 0.3. Decisions: 397, 299.
- The top's hair is as light as the temples. By: `Specs/hair/hairloss_combed.json`, the tone's top: share 0.8, whole from 166 cm up, none under 164. Decisions: 425, 399.

**The hair's shape**

- The sides and the back go straight down, not swept back: the spec has no block of the sides' sweep. By: `Specs/hair/hairloss_combed.json`, flow: down 0, -0.1, -1. Decisions: 414, 413, 396, 277.
- On the far side of the head, and behind the part on the part's own half, the top's hair, combed across, turns to straight down as the skin turns from facing up. By: `Specs/hair/hairloss_combed.json`, flow: far_side and back, each with down 0, -0.1, -1 (back from y -2 to -4.5). Decisions: 413, 300, 299.
- The sides are about 4 cm long and the nape's strands longer. By: `Specs/hair/hairloss_combed.json`, length: sides_share 2.2, nape_share 1.5. Decisions: 413, 396, 299.
- No strand rooted at 155.5 cm or lower is asked to be shorter than 1.75 cm, none of it from 157.5 cm up. By: `Specs/hair/hairloss_combed.json`, length: floor_cm 1.75, floor_whole_below_z 155.5, floor_none_above_z 157.5. Decisions: 396, 301.
- The sides and the back are thicker by copies of their own strands, 1.6 times, the hairline kept. By: `Specs/hair/hairloss_combed.json`, thicken: times_more 0.6, whole below 160 cm, none above 164. Decisions: 299.
- The part is a straight line 6.3 cm from the head's middle, from y 5 back, the strands leaving it straight across. The band of hair along the part stays as it is. By: `Specs/hair/hairloss_combed.json`, flow: part_x_cm 6.3, part_front_y 5, part_soft_cm 0.5, across -1, -0.05, 0. Decisions: 414, 413, 398.
- The top's strands are twice as long and lie close to the skin, with skin showing between. By: `Specs/hair/hairloss_combed.json`: length top_share 2, lift cap_cm_top 0.3, fill target_share 1.0. Decisions: 399.
- The top's hair is thinned: a strand on the top stays with a chance by its root's place, 0.8 at the back down to 0.25 at the front. By: `Specs/hair/hairloss_combed.json`, thin: keep 0.8, 0.45, 0.3, 0.25 at y -6, -1, 3, 6 cm. Decisions: 425.
- The top's dense front line lies 5.6 cm in front of the head's top in the middle and back to 3.1 at the part: 0.4 of the reference density at the line, whole 1 cm behind it, no root further than 0.8 cm in front. By: `Specs/hair/hairloss_combed.json`, front: line_y_cm 5.6 to 3.1, share 0.4, 0.8, 1, clear_cm 0.8. Decisions: 425, 400, 293.
- In front of that line stands a triangle tuft, its point 3.2 cm before the line and its base 7.6 cm wide, a veil of long strands. By: `Specs/hair/hairloss_combed.json`, tuft: length_share 2.5, length_cm 3.5 at its line to 4, share 0.9, 0.9, 0.85, 0.8, 0.6, centre_x_cm 1.5 toward the part. Decisions: 427, 425.
- The temples' hair comes forward to the photos' line and is dense up to it, no root further than 0.3 cm in front. By: `Specs/hair/hairloss_combed.json`, temple: line_y_cm 5.8, 5.6, 4.5, 3.2 at 160, 162, 164, 165.5 cm, clear_cm 0.3. Decisions: 400.
- The hair comes to the top of the ear, and no fold of hair lies over the ears: the strands are laid on the skull without the ears and cut round them. By: `Specs/hair/hairloss_combed.json`, edge: ear_margin_cm 0.9; ear: bare_cm 0.4, clear_cm 0.3. Decisions: 414, 413, 396.
- Over the neck the hair ends along a raised, rounded, thinned line, 155 cm behind the ear to 152.8 in the middle. By: `Specs/hair/hairloss_combed.json`, edge: nape: line_z 155, 154, 153, 152.8, feather_cm 1.0, fade_cm 0.3. Decisions: 396, 301.

**The brows and the lashes**

- The brows' colour is a dark warm brown. By: the default groom scalars of `Tools/metahuman-outfit.ps1` for the brows: hairMelanin 0.65, hairRedness 0.55, WhiteAmount 0.05, Desat 0.1. Decisions: 429, 402, 296, 277.
- The brows are low, thick downward and full: a band of roots 0.6 cm to either side of the brow's line, the roots brought down 0.3 cm at the inner end to 1.0 at the tail, none nearer the face's middle than 1.2 cm or beyond 5.4. By: `Specs/hair/brows_soft.json`: band half_height_cm 0.6, reshape down_cm 0.3 to 1.0. Decisions: 429, 414, 402, 296.
- A brow's strand is 0.85 of its length, turns 16 degrees and is copied 2.6 times, a copy about 0.2 cm from its strand. By: `Specs/hair/brows_soft.json`: length share 0.85, flow spread_deg 16, fill clone_share 2.6, jitter_cm 0.2. Decisions: 429, 402.
- The brows, as any likeness, are read from each photo's own measured camera (the front photo's 5.9 to 6.4 degrees up), not from a level camera nor from 296's 10 degrees above it. By: `docs/pitfalls.md`, assets. Decisions: 451, 445, 428, 418, 296. (Question 13 below; answered by 451.)
- The lashes are the face mesh's own cards, no groom of strands: the type SHORT_SPARSE, a muted brown, drawn thin. By: `Specs/face/lashes.json`: melanin 0.4, redness 0, Opacity and OpacityRT 0.6, set by the lashes step of `Tools/metahuman-head.ps1`. Decisions: 430, 310.

### 16. The headset and performance

**Starting a run in the headset**

- A run in the headset is started only when the owner has said, in that message, that the headset is on and SteamVR is up; never in unattended work or under a delegation. By: `Tools/SandboxTools/Headset.ps1` (Get-HeadsetBlocker refuses a -VR run unless SteamVR's server and compositor run, the compositor has been up 30 s and SteamVR says ready or standby); CLAUDE.md. Decisions: 420, 219.

**The frame**

- Every run in the headset starts with seven console variables: r.HairStrands.SkyAO=0, r.AmbientOcclusionMaxQuality=20, r.SSS.HalfRes=1 and sandbox.CharacterShadow=2 (the character's parts cast the lamp's shadow as one group, the grooms cast none); r.NGX.DLSS.Enable=1, r.NGX.DLSS.Preset=5 and r.ScreenPercentage=77 (DLSS's preset E at 77% of the size). By: `Config/HeadsetCVars.txt`, as the file has it today. Decisions: 581, 390a, 302.
- The character's two textures of 8192 are capped at 4096 for every run. By: `Config/DefaultDeviceProfiles.ini`. Decisions: 537.
- The headset's values live in `Config/HeadsetCVars.txt`, read by every run with -VR, not in `Config/DefaultEngine.ini`: the desktop and its films keep their picture; a run's own -CVars come after the file's and win. By: `Tools/SandboxTools/Headset.ps1` (Get-HeadsetCVars, Add-HeadsetCVars). Decisions: 390a.
- A further value goes into `Config/HeadsetCVars.txt` only by the owner's yes on the picture in the headset; its four values of 390a came by his word before his look, and he has run the headset with them since (9 and 11 December), DLSS's three by his yes there (581). By: the file's head comment; `docs/headset-performance.md`. Decisions: 581, 451, 443, 393, 390a. (Question 23 below; answered by 451.)
- The body keeps its one shadow in the headset: no shadow of the body at all (0.05 to 0.17 ms more) is not offered. By: sandbox.CharacterShadow=2 in `Config/HeadsetCVars.txt`. Decisions: 390a.
- The headset's frame is held to limits on the desktop stand, after every change to the character, the room or the renderer. By: `Tools/frame-budget.ps1` with `Tools/frame_budget.json`: far 7.9 ms, at the face 8.5 ms, the session's scene 7.5 ms, the session with things to take 8.5 ms, 6.2 GB on the card; scenarios `vr_room_perf`, `room_stand_npc` and `prop_take_bat_corner`. Decisions: 512, 393.
- A scene for the headset is made in a room lit as the test room is, one stationary lamp and the rest baked: the stand's room with the table (`GetUpRoom`, two stationary lamps, never baked) takes 9.6 ms where the test room's takes 7.0. By: `Specs/rooms/session_room.json`, baked by `Tools/bootstrap.ps1`'s step `bake-session-room`. Decisions: 512.
- What the lenses hide of each eye's picture is asked of SteamVR itself, with no engine (22.5% of each eye on the PlayStation VR2, measured with the headset on, 9 December), and given to the engine by a layer of our own between the runtime and the OpenXR plugin; seen in the headset on 9 December, 0 to 0.3 ms saved. By: `Tools/lens-mask.ps1`; `Source/SandboxXR`. Decisions: 538, 393, 390a.
- The engine renders each eye at the size SteamVR asks for, which SteamVR's resolution setting decides. By: `xr.SecondaryScreenPercentage.HMDRenderTarget` 100 in `Config/DefaultEngine.ini`. Decisions: 539.
- Dynamic resolution of the project's own is built and stays off until the owner's yes in the headset. By: sandbox.DynamicResolution 0 in `Source/SandboxSession/Private/SandboxDynamicResolution.cpp` (its budget 9 ms, its smallest size 75%, its rise under 85% of the budget); not in `Config/HeadsetCVars.txt`. Decisions: 393.
- The frame measured in the headset: on 9 December, with the four values and the lenses' mask, 4.7 ms of the GPU a frame for 8.3 without the values, 90 a second held; on 11 December at SteamVR's 120% (3728 x 3800 an eye), on the cooked game, TAA 10.24 ms with drops to 58 a second at the face up close, DLSS preset E at 77% 8.18 ms with 90 a second held. Dynamic resolution, the hair's voxels and the target at 80% are held in reserve, not needed at 90. By: `docs/headset-performance.md`, "Where things stand". Decisions: 581, 580, 539, 538, 393, 390a.
- NVIDIA's DLSS is installed from the owner's download (`Tools/dlss.ps1`, the plugin not committed: a fresh clone runs it before a headset run); on in the headset only, preset E at 77% (the default preset saves nothing at the headset's size); off on the desktop and in films. With dynamic resolution, its largest size is DLSS's (sandbox.DynamicResolution.MaxPercent 77). By: `Config/HeadsetCVars.txt`; `docs/headset-performance.md`. Decisions: 581, 580.
- A run in the headset may use the cooked Development game and a trace by Unreal Insights. By: `-Cooked` and `-Insights` of `Tools/play.ps1`, `Tools/scenario.ps1` and `Tools/frame-budget.ps1`; `Tools/stage.ps1`. Decisions: 580.
- A motion judged in the headset at fewer than 90 frames a second is seen with made-up frames between and may read less smooth than it is; since 9 December the headset holds 90 (on 11 December with DLSS at SteamVR's 120%); films on the desktop are not touched by it. Decisions: 581, 538, 302.

**The player in the headset**

- The right stick moves the player smoothly, relative to where the head looks, in proportion to its tilt; the left stick turns by a snap; the view's edges are not darkened. By: `tools.headset.move_speed_mps` 1.4, `tools.headset.move_dead_zone` 0.15, `tools.headset.move_ease_s` 0.2, `tools.headset.snap_turn_deg` 30, `tools.headset.vignette` 0. Decisions: 26, 24.
- The player's body is a capsule with a capped force that the stick drives and the camera follows; it does not pass through the NPC or the furniture and presses no harder than a hand. By: `effectors.body.mass_kg` 10, `effectors.body.radius_cm` 22, `effectors.body.half_height_cm` 80, `effectors.body.stiffness_n_per_m` 6000, `effectors.body.max_force_n` 300. Decisions: 28, 24.
- The head may go where the capsule cannot: the view darkens as the eyes come within 10 cm of the surface of the NPC or the furniture and is black at the surface and inside. By: `tools.headset.head_fade_cm` 10. Decisions: 25.
- The snap turn turns the world about the player's head; the head and the player's body stay where they are, and the hands catch up with their new places without being flung. By: `tools.headset.snap_turn_deg` 30, `tools.headset.catch_up_speed_mps` 1.5. Decisions: 26.
- The session with things to take is the scene `Tools/play_props.json`: the session room with its table and chair, the bat standing in the corner behind the player's right, a light box on the table and a crate of 10 kg on the floor; a new take puts them back. By: `Tools/play.ps1 -VR -File Tools/play_props.json`; `prop_take_bat_corner` guards that the bat can be taken. Decisions: 512.
- A new take puts the player back where the session first put them: the head at arm's length before the character and facing it, the hands made anew with no catch-up, the view black at once and clearing evenly. By: `tools.headset.take_fade_s` 0.3, `tools.headset.stand_distance_cm` 80. Decisions: 86.

### 17. Tools, checks and process

**Who decides, and how it is recorded**

- A part is passed by the owner's yes: a part of the body on a film of two halves, today's body and the new one, the words in the picture; a part of the face on pictures (the photo, before, after). The criteria's figures bound a part and do not pass it. Outside a delegation nothing is switched on without that yes. By: `Tools/film-pair.ps1`; CLAUDE.md. Decisions: 304, 136, 114, 104.
- Where a row of a list put to the owner has no film, Claude decides it by the data and the project's goals and writes it in the register as taken under that rule; the owner's look is kept for what can be seen. Decisions: 128.
- A choice of what is seen goes to the owner, one question at a time, with its sheets or films and the recommended option first; Claude chooses from the data only where the owner delegates, and decision 128 holds for the rows that have nothing to see. Decisions: 451, 414, 151, 128. (Question 1 below; answered by 451.)
- A delegation holds for its window: the choices that are the owner's are taken from the data and the project's aims, each a row marked as taken under it with the options turned down, and put to the owner after. Every delegation given from 28 November to 10 December is over (28 and 29 November, 1, 3 to 9 December, 10 December's two), and 11 December night's ends at 04:56 on the 12th. Decisions: 420, 401, 341, 249, 219, 114.
- Rows taken under a delegation that the owner has not answered since stand as taken: the headset's buttons and take, the documents' check and the switches' audit (28 November); audit 9's rules for the tools (3 December). Decisions: 264, 263, 262, 261, 260, 256, 251, 250, 249, 87, 86, 78, 77, 75, 69.
- After a night of unwatched changes the diff is read by someone who did not write it, given the code and not the account of it; audit 10's three readings each ended in repairs. By: CLAUDE.md. Decisions: 367, 363, 357.
- The register is `docs/decisions.md`: a new decision is a new row there. Decisions: 107.

**Films for the owner**

- A motion is given to the owner as a video file. By: `Tools/film.ps1` with -Video (ffmpeg); `Tools/film-pair.ps1` for the film of two halves. Decisions: T9.
- A rendered scenario run, and every film with it, forces the body's meshes to their full level of detail and draws the groom's first level; a session is left to the renderer. By: SetForcedLOD in `Source/SandboxHarness/Private/ScenarioRunnerSubsystem.cpp` and `Source/SandboxSession/Private/ScenarioStage.cpp`. Decisions: 271, 249.

**The suite and its gates**

- A scenario may be marked as failing on purpose: its file names known_failure (the reason and until when) and known_failure_checks (the checks it fails on purpose); the suite runs it, does not fail for it, fails for any other failed check, and says so when it passes so that the mark is taken away. By: `Tools/suite.ps1`; `Scenarios/README.md`. Decisions: 250, 23.
- A gate says what it did not judge: a run whose body simulates and has no joint stretch, or a run with a result and no step time, breaks the suite's whole-set limit; a set of picture scenes alone owes none; a push matrix with nothing enforced prints REPORTED, NOTHING JUDGED and exits 0. By: `Tools/suite.ps1` (2 cm of joint stretch, C25's 439 N*m); the 1.5 ms mean physics step is `Tools/bench.ps1`'s limit since AQ-29; `Tools/push-matrix.ps1`. Decisions: 542, 250.
- A run whose get-up was not led fails on a check of its own, get_up_led; a session writes it to its log and, on the desktop, on the screen. By: `Source/SandboxHarness/Private/ScenarioRunnerSubsystem.cpp`; `Source/SandboxSession/Private/SandboxPlaySubsystem.cpp`. Decisions: 17.
- The inner loop runs the suite's smoke tier after each edit, and the whole suite with its baseline comparison closes a step; the tier is the scenario files that carry "tier": "smoke": every state with a hit, a push and a grab in it and every kind of interaction once. By: `Tools/suite.ps1` with -Tier smoke; 31 scenario files today; the tier grows with a part's own scenarios. Decisions: 451, 443, 262. (Question 21 below; answered by 451.)
- A tier's run is not the suite: no baseline is made of it and the scorecard's C25 is not read from it. By: `Tools/suite.ps1`, `Tools/baseline.ps1`, `Tools/natural.ps1`. Decisions: 262.
- A kept result's name in use is refused without -Force: a baseline's, kept runs' and a bench's label. By: `Tools/baseline.ps1`, `Tools/suite.ps1`, `Tools/bench.ps1`. Decisions: 251.
- A test blow comes as a person's does: from a side for a body on the floor, not straight into the floor. Decisions: 104.
- The friction tool takes the NPC's body from the standing scenario's file, as the other tools do. By: `Tools/surface-friction.ps1` reads `Scenarios/stand_npc.json`. Decisions: 260.
- A step of the MetaHuman pipeline fails when it made nothing: a build is judged by a mesh written since the step began, an export and the textures' step raise when nothing was written, the hair's import goes by its own imported paths, a colour's name that no material has is an error. By: `Tools/python`. Decisions: 264.

**The documents**

- The one order of work is section 8 of `docs/active-ragdoll.md`; the one status is `docs/PRD.md`, "Status"; every other document points there. Decisions: 6.
- Status keeps the state now: a row a milestone or track, what waits for the owner, the body's and the runs' figures. Decisions: 77.
- History is moved whole, no line reworded, and is no longer kept up to date: `docs/history/milestones.md` and `docs/history/natural-body-parts.md`; M4's record stays in `docs/PRD.md` until M4 is closed; `docs/active-ragdoll.md` and `docs/natural-body.md` are not merged into one plan. Decisions: 107, 77.
- A document lists itself, once, in a comment the link check reads, the names it writes that are gone (removed), proposed for later (planned) or only look like names (not-names); a living text that calls such a name live is put right instead; `docs/recon` is the archive of plans as they were: only its links and anchors are held. By: `Tools/check-links.ps1`. Decisions: 75.

**Tuning names and constants in code**

- A number a person would turn to change how the body behaves gets a tuning name; a constant of the arithmetic (a tolerance, a probe's size, a share that only says "down" or "within reach") stays in the code as a named constexpr with a comment that says why it is fixed, until someone needs to change it. By: CLAUDE.md, Rules. Decisions: 261.
- Of the switches' audit seven names are taken out or folded into the behaviour and are gone from the files; the rest stay switches. By: `fall.turn` 1, `perception.anticipate` 0, `getup.rest_per_ns_s` 0, `getup.roll` 1, `behaviour.fear` 1, `behaviour.stay_down` 1, `behaviour.protect` 1, `behaviour.commands` 1; `fall.catch_back` and `fall.aim` deleted with their code, the hashes unmoved (decision 552), `fall.curl` and `fall.sit` deleted with their code (decision 585). Decisions: 585, 552, 451, 87, 78. (Question 24 below; answered by 451.)
- The physics asset's spec has no limits_in field: every joint's swings are limited in the parent's frame, and a spec that names the field is refused. By: `Source/SandboxEditor/Private/PhysicsAssetSpec.cpp`; `Specs/README.md`. Decisions: 29, 9.
- Audit 9's leftovers stay as they are: the internal assist's cap and the authority's count under a lead with held feet are put right only with the trial of their switch; the carry's 9.81 against the world's 9.80 stays; the event guard stays idle until the graded guard is final. By: `assist.internal_share` 0, `balance.clip_lead_feet_held` 0. Decisions: 256.
- The tuning's checks refuse a regroup shift's least wait at or over its longest. By: `life.regroup_shift_min_s` 0.1, `balance.regroup_shift_max_s` 2; `Source/SandboxBody/Private/SandboxBodyTuning.cpp`. Decisions: 367.

**The faster checks**

- `docs/fast-checks.md` keeps its own decisions 1 to 13, a numbering apart from the register's: read them there.
- Of its plan's rest: SP-10 (the large files split) is met by the architecture audit's split instead (541, 583: the controller in eleven parts, a header edit's build 35% shorter); SP-7 is replaced by that plan's AQ-1 and SP-12 by its AQ-29, both run now (541, 542); SP-8 waits until R4 is passed; the shared pool stays started by hand, and without it every call and every check set runs in a pool of its own (572). By: `Tools/pool.ps1`; `docs/fast-checks.md`; `docs/architecture-audit.md`. Decisions: 583, 572, 541, 263, 54.

- A motion the sample has no recording of is written as poses first; a clip pack is brought to the owner with its price and licence. By: `Config/Tuning/poses.json`. Decisions: 61, T10.
- The stand reshuffles its trials when one of them changes, so a count of first attempts is compared on other seeds as well. By: `Tools\getup-stand.ps1`, `Tools\getup-seeds.ps1`. Decisions: 174.
- A rendered run loads its character's textures whole before its first picture. By: `Source/SandboxHarness/Private/ScenarioRunnerSubsystem.cpp`. Decisions: 305.
- A picture "the same as today's" is held to what two runs of one build differ by, about 1 of 255 in the mean. By: `Tools/face-film.ps1` with -Diff. Decisions: 305.

### 18. Criteria and measures

- A criterion's figure bounds a part and does not pass it: a part is passed by the owner's yes on a film of two halves; a figure is a proposal until the owner sets it. Decisions: 104, T2, 7.
- C25 binds every part: no part may raise the suite's largest jump of a command above 439 N*m; the limit proper, with 60 N*m the aim, is not set. By: `docs/natural-body.md`, C25; the suite holds it as a limit of the whole set since decision 443 (`-MaxCommandJumpNm`); the latest suite's largest is 326 N*m (`push_pelvis_80_side_steps`, 12 December, every hash as `rev587`'s). Decisions: 451, 443, 252, 160, T15. (Question 20 below; answered by 451.)
- C17 binds: a fall gains at most 40 J from the body's own muscles, and the limit is not raised. By: the default of 40 J in `Tools\knockdowns.ps1`, `Tools\kick-table.ps1` and `Tools\grab-pulls.ps1`; the falling scenarios' own 40 J. Decisions: 257, T7.
- R2's gate: C19, no pose asked for longer than 1.0 s while getting up and 10% or less of attempts given up; C20, 95% end standing and 135 of 150 at the first attempt over three seeds. By: `docs/natural-body.md`; `Tools\getup-seeds.ps1`. Decisions: 16.
- C27: the trunk at most 45 degrees from upright and the pelvis within 30 cm as the rise begins, read as the median of the stand of 150 and for each clip apart; the gate is not fitted to what exists. By: `docs/natural-body.md`; `Tools\getup-seeds.ps1`. Decisions: 21, 16.
- C21's limit is written as 2.6 to 4.2 s from the first move to standing; the get-up the owner chose takes longer, and since decision 445 C21 is a measure for the body of 70, today's 5.6 s from the back its reference. By: `docs/natural-body.md`, C21; `getup.rate` 0.5, `life.rise_pace` 1, `getup.turn_front` 1. Decisions: 451, 445, 388, 382, 196, 16. (Question 2 below; answered by 451.)
- The get-up's authority has no numeric limit: it may not go above a mean of 1.16 of the body's weight without a reason written down, is reported body by body and by direction, and bringing it down is R7's. Decisions: 192, 15.
- One hand slows a get-up, two hold it: on the stand of 150, held by one hand 20 to 60 bodies pull free and stand within the hold's 15 s, held by two at most 5. By: `Tools\getup-seeds.ps1 -HoldHands 1`. Decisions: 13.
- For a lowered attempt C33's "given up within 0.5 s" is read as turned back within 0.5 s (0.16 s as built); the attempt is given up formally when its lowering ends. By: `perception.react_s` 0.15 and a frame. Decisions: 60.
- The pull table is a gate of the check set: it names every pull's outcome as the push matrix does, and C29's rule (no fall in a pull along the floor at 1 m/s or less) and C28's fast row on every direction pulled are part of its verdict, enforced by the check set's `grabs`. By: `Tools\grab-pulls.ps1` with -Enforce, `Tools\checks.ps1`. Decisions: 451, 443, 85, 4. (Question 9 below; answered by 451.)
- Neither limit is raised: the 40 J of the sweep table and C29's no fall when enforced; both pass today (the sweep table since 5 December, C29's row since the pull walk), and the steady head stays. By: `reactions.head_steady_damping` 4. Decisions: 432, 409, 257.
- C46: after a step the feet end within 4 cm of the stance's width and 8 cm fore and aft; no small step is added to bring a foot level. By: `balance.regroup_tolerance_cm` 8, `balance.follow_quick_width_cm` 4, `balance.follow_quick_fore_aft_cm` 8. Decisions: 148, 125.
- C41: the palm within 1 cm of the struck place for 0.6 s or more of the hold, pressing 60 N or less as it arrives. C42: the lower palm within 6 cm of the trunk's shape, the upper on the lower, no elbow ahead of its wrist nor further than 15 cm from the trunk's side. By: `docs/natural-body.md`. Decisions: 136.
- A scenario's own bound looser than five times what it measures is set at twice it (a minimum at half); the limits every scenario shares and C25's 439 N*m are left as they are. By: the scenario files. Decisions: 252.
- The scorecard's C3 reads the ankle as C4 reads the wrist and the neck: the legs' spring by the foot joint's scale and the legs' standing tone; a measure only. By: `Tools\natural.ps1`; `muscles.legs.stiffness_nm_per_rad` 800, `muscles.joints.foot.stiffness_scale` 0.98. Decisions: 253.
- C14 counts only a hand or forearm that meets the floor before the trunk and ahead of the chest along the fall; its limit is 80% or more of the falls forward and sideways by hand. By: `Source/SandboxMeasure/Private/NaturalMeasures.cpp`, `Tools\natural.ps1`. Decisions: T11.
- C15 counts a head that comes down on the floor at 0.5 m/s or more; its limit is 15% or less of the falls by hand. By: a named constant of `Source/SandboxMeasure/Private/NaturalMeasures.cpp`. Decisions: T12.
- The pose database is made of a chosen part of Epic's sample, 159 clips, with the project's 65: 224 in all. By: `Specs/pose_prior.json`. Decisions: T8.

## Not to be offered again

What the owner refused. "in words": the register says it stays, is not made again or is not offered again; "by sense": he turned it down on a film or a sheet; "not chosen": an option or a trial he did not take when he chose another. Options a row lists as not chosen with no word of his are left in their rows. His words are copied from the rows, in the language the row has them.

| Decision | How | What is not offered again | His words, as the row has them |
| --- | --- | --- | --- |
| T4 | not chosen | A daze after a hit on the head (two steps where the table allows one): measured to do nothing, removed in R2's step 0, closed. |  |
| 6 | not chosen | The order of work and the status both in docs/PRD.md, or both in CLAUDE.md. |  |
| 17 | not chosen | A get-up that was not led passing a run with only a warning in the log. |  |
| 23 | not chosen | A switch of the bootstrap that goes on after a failed step; the later steps run by hand while a scenario fails on purpose. |  |
| 24 | not chosen | For the headset's movement: both movement and turn on the right stick, or no snap turn; 1.0 m/s with the view's edges darkened, or 2.5 m/s and 45 degrees; a capsule against walls and furniture only, or no body of the player. |  |
| 25 | not chosen | The head goes into the NPC or furniture and nothing darkens; the play space pushed back so that the head never goes in. |  |
| 26 | not chosen | The snap turn about the middle of the play space. |  |
| 28 | not chosen | The player's body at 25 kg, or at 70 kg as decision 24 had it. |  |
| 29 | not chosen | The spec field limits_in kept as a possibility of the format. |  |
| 30 | in words | The downward part of the carry's damping taken off. |  |
| 37 | in words | fall.blend switched on (the sample's reaching poses blended over the arms). Reversed: put to him again on a film by decision 584 and on by his choice, refitted, decisions 585 and 586. |  |
| 50 | not chosen | The world rolling a side-lying body, and other recorded clips for the roll (Mixamo, a pack on Fab). |  |
| 55 | not chosen | The catch backward (fall.catch_back stays 0), the palm bent back by 0.8, and the catch let go as the trunk touches. |  |
| 56 | not chosen | A catching arm blended by where the hand is, or by the hand coming in and by the joints going out. |  |
| 57 | in words | Curling up in a fall (fall.curl) and sitting down going backward (fall.sit) as behaviours. |  |
| 95 | not chosen | Building by the audit's list alone. Of that list still unbuilt and unasked: a limp fall after a knockdown, a longer pause after a harder blow, a body that mends an awkward lie, a struck limb drawn back, bending toward a struck side. |  |
| 96 | not chosen | Not chosen by the owner: (b) a step from 30 N*s anywhere on the trunk; (c) a step only from 80 N*s with only its return mended. |  |
| 99 | not chosen | A limp fall after a knockdown (the audit's list): dropped. |  |
| 100 | by sense | R3's catch, variant A, as it was, and A made stiffer by tuning. | the falls hardly differ; I did not see even an attempt to soften the fall with the arms |
| 103 | not chosen | R4 whole before anything else; soft arms and neck as a part of their own between L5 and L8; soft legs inside L2. |  |
| 106 | not chosen | The rest of M4 first and the soft body after it; no order written for after L8. |  |
| 113 | by sense | A fall by rule after a second blow of 30 N*s within 0.8 s (reactions.second_blow_within_s stays 0); row 124: 'Still no fall'. | let us leave it as it is now for the time being |
| 121 | in words | Narrowing the rule that fells from behind at the knee to the knee itself: the threshold and its reach stay. | good, as it is |
| 123 | by sense | A push into the back that looks like a light push and then a step; and leaving it to the soft legs (option b). | after the push the right foot goes forward, then the left catches up; the left must step after the right much faster! I have already written that now it looks like a light push and then a step after it, and it must look like the search for balance with the feet after a push forward. |
| 124 | by sense | Two blows where the second is not seen (no step after it), and a stance closed by the wrong foot. | The second push is not even seen! The first, СЕЙЧАС [today's half], looks better. Only at the very end the right foot should rather be set back to the left (now the left foot comes back to the right). |
| 125 | not chosen | A bound of 5 cm fore and aft on the stance gathered after a step, and a small step added to bring a foot level. |  |
| 126 | in words | A person's delays before the step (the foot off the floor at 0.18 s for 0.11 s): the step begins at once, 'the delays stay at 0'. | leave it |
| 131 | by sense | Hands at the belly with the elbows held out from the body. | Here the elbow forward is the natural place of the arm. I complained of elbows in other scenes because there it looked wrong: to take hold of the belly and hold the elbows out from oneself is wrong. |
| 133 | by sense | A palm held near the back of the head without touching it, and a hand that strikes the head on its way. | It holds its palm at a distance from the back of the head, and it must take hold of the back of the head! Also on the way the hand catches the head: crooked and not natural. |
| 138 | by sense | A hand held at a distance from a struck thigh without touching it (a hand aimed at a point by the thigh). | the hands are at a distance, they do not touch the thigh. |
| 139 | by sense | Variant (b) of the head's cover on the floor: the forearms before the face. | it would seem more natural to cover the head harder, to hold both palms together on the back of the head and squeeze the elbows together as hard as possible, to protect the head and a little the face. |
| 142 | in words | The give of a lying body's struck part (reactions.lying_flinch): stays 0. | no difference between the halves to see, but on the whole good, more or less; it would be better if the ragdoll took hold of the struck place with its palms (now it only holds its palms in the area of the blow, at a distance). |
| 161 | not chosen | A fall called at 25 degrees, a weaker body, or a cap on the number of steps, as ways to FR-67's easier fall. |  |
| 184 | by sense | A quick swing of an arm while the body regains its balance after a blow toward a wall. | хорошо, но во время восстановления равновесия после удара быстро взмахивает рукой - это лишнее и выглядит неестественно |
| 185 | in words | A get-up from the table in which the body pushes off the tabletop with its trunk and stands, without leaning on it with its hands (178 and 180 as built: getup.over_surface 1, getup.over_feet_cm 95). | он как будто оттолкнулся телом от стола и встал на ноги - выглядит неестественно, нужно опираться на крышку стола руками |
| 187 | by sense | The guard of decision 176: both forearms held out before the face with the fingers reaching forward (perception.guard_both stays 0). | выглядит неестественно, он тянет пальцы вперёд! лучше в зависимости от расстояния, когда кулак в ~50 см от лица - руки как бы «наготове», немного приподнимаются ближе к груди, а когда кулак рядом - руки ragdoll должны быть перед лицом, а ладони что-то типа разжатого расслабленного кулака. В общем нужна естественная защитная реакция |
| 189 | by sense | The roll's pose made smaller, variant C, as on film 23. | первые секунды подъёма выглядят странно - он вытягивает левую ногу и руку вперёд и странно дёргается, выглядит очень неестественно, как кукла |
| 192 | not chosen | R7 straight after L8, before the soft body; R7 put off past M4b. |  |
| 194 | by sense | The staged roll from a side onto the front as shown on pair 2: the left leg and arm stretched out, jerking several times in that position. | 2 Ужасно, стало хуже! Он также вытягивает левую ногу и левую руку и при этом дёргается в таком положении несколько раз. |
| 196 | by sense | The get-up's pace 0.4, nearly twice slower. | слишком медленно, лучше взять 1.5 |
| 205 | in words | The neck that holds the head while the trunk turns in the staged roll (decision 198): closed with no code. | Давай |
| 208 | in words | A body that keeps the stance it rose in instead of gathering it with a step (getup.keep_risen_stance_cm, 0 in the files). | Почему он стоит с раставленными ногами в 'проба'? В 'сейчас' было лучше! |
| 208 | in words | A body that rose on one foot gliding off it and stepping (balance.glide_loaded_soles, 0 in the files); that case is not filmed again. | Абсолютно неестественно! Какое-то деревянное тело! Живое тело так не встает! |
| 209 | in words | The hands laid where they lay by the tabletop's edge (wrists pressing the corner, arms going under the table, the body sliding off), and palms shown to him without the get-up they lead to. | все плохо, он падает со стола! И он должен опираться ладонями о столешницу! Сейчас он давит кистями об угол столешницы, затем руки уходят под стол! Он не должен падать и должен опираться ладонями о крышку стола и подниматься на ноги! |
| 234 | in words | balance.lift_by_com, a step's foot lifted only once the centre of mass is over the stance foot: 'stays at 0'. | как то сильно болтается голова |
| 236 | by sense | A step, and R4's next part, without the stagger's hold on the pelvis (the body's own long step without the hold, then the hold taken away). | ну, такое не годится, он будет ходить как зомби и будет падать; Я не знаю как сделать лучше и правильнее. Без опоры шаг никуда не годится! Предложи варианты и отметь рекомендуемый |
| 242 | in words | The asked long step with the pelvis carried after the foot (balance.asked_step_carry stays 0). | нет, совершенно не годится! шаг очень кривой и неестественный, ноги разъезжаются, тело шатается... |
| 244 | by sense | The first led walk: the carry holding nearly all the weight, the feet sliding, the clip a brisk walk. | Движения ног не синхронизированы с перемещением. Выглядит так, будто он двигает ногами отдельно, а перемещается отдельно. И это больше выглядит как бег, а не походка. |
| 246 | by sense | The relaxed walk led firmly along the floor and little upward (loosely led legs: on tiptoe, the legs apart from the travel). | Нет, выглядит очень неестественно! Он будто передвигается на носочках, волоча их, это не выглядит как шаг! И движение ног и перемещение по земле все также не синхронизировано! Сейчас все такое же ощущение, что анимация ног отделена от перемещения. |
| 267 | by sense | The answer of a led step struck by 60 N*s once the hit drops the lead: a stagger with the arms raised and the head jerking. | В «как будет» все хорошо, кроме последнего - он задрал руки и начал дергать головой - выглядит криво и неестественно! |
| 268 | in words | The body's own stumble after a shove into a run, led again through the sample's landing of a forward jump and the run's stop (balance.clip_stumble stays 0). | В «как будет» после первого толчка он как будто прерывает падение и бежит дальше - выглядит неестественно! |
| 269 | by sense | The struck step with balance.clip_lead_drop_ready_s 0.3 alone, on its own film. | В «Удар на шаге» - «как будет» - первое движение шаг влево - выглядит неустойчиво, ragdoll немного теряет равновесие, голова опрокидывается - выглядит неестественно. |
| 279 | in words | A fit of the face's whole shape to the photos (Tools/head-photo-fit.ps1) without the owner's word on what it may touch; the tool stays for measuring. | Стало значительно хуже чем было! Черты лица поменялись значительно, линия волос у нас сильно дальше, у нас нос сплюснут |
| 284 | not chosen | The neck's levels A (no gain at all) and C (the creases kept by 0.35, called too young for 70): not chosen. | Берем B |
| 294 | by sense | A raise of the skin where the forehead turns into the top of the head (vault_raise, 0.4 or 0.6 cm). | Оставь как было |
| 295 | by sense | The trial first offered for the upper lid (step 10), before the fold was found: refused; and, of the fold's three trials, A and B (he took C, whose dense drawing he later had made thin, 424). | Не нужно |
| 298 | not chosen | The nape's fill B, 1.4 cm: not chosen (he took A, 0.8 cm). |  |
| 315 | in words | The matte cloth (311's variant 3: the cloth's mirror of the lamp lowered, specular 0.15 on the jacket and the trousers) as a cure for the light lines along the hems and seams. | Не раздражают |
| 315 | in words | Work on the light lines along the hems and seams of the uniform, seen only close: they stay. | Не раздражают |
| 333 | in words | A change of the teeth's colour or shape (yellower than the photo's, with gaps, the middle pair longer). | Пойдет |
| 336 | in words | F13, the hands' gestures of e2 and e5 (a palm at the mouth, a raised finger), begun before the owner places it. | Давай жестикуляции оставим на потом, займись F14 |
| 338 | by sense | A laugh as an expression of this face (the expression after photo e1): taken out; of the smiles soft_smile and smile stay. | Давай уберем смех, пусть останется только легкая ухмылка и улыбка |
| 369 | in words | life.arm_swing, the arms against the stepping leg: not switched on, 'stays at 0'. |  |
| 369 | by sense | Legs that spread apart after a second blow and do not come back (fixes 8 and 9 of audit 10). | they must not spread like that |
| 376 | in words | A bound that holds a step's target to an ellipse about the other foot after a blow (life.straddle_side_cm, life.straddle_fore_cm): off; row 379: 'the bound on the feet stays off'. | Это какой-то танец! Выглядит очень неестественно! Совершенно не годится! |
| 382 | by sense | The rise at a man's pace as 373 switched it on: the whole clip slowed, the feet limited to 0.35 m/s and the pelvis to 0.2 m/s. | Подъем очень медленный и неестественный! Он встает как будто в slow mode |
| 383 | by sense | Switching life.fall_step off (the session's own advice, the film showing almost no difference) and bringing the strong poses of 353 back: both passed over. | Оставить как сейчас |
| 386 | by sense | A hand that goes to the head, or lies on it, as the body turns onto its front. | При перевороте на живот он зачем-то хватается за голову - это лишнее и выглядит странно! |
| 387 | by sense | A turning body's far arm that is hidden under the body, twisted at the elbow, and hardly touches the floor: it must be a support at once. | something strange happens with the left arm. Turning over, he must use it as a support at once and lean on the floor with it. First the move goes more or less well, then he hides the arm under himself, twisting it at the elbow, then straightens it, but hardly touches the floor for a quarter of a second at the end of the rise. It looks extremely unnatural and strange. |
| 390a | in words | No shadow of the body at all in the headset (0.05 to 0.17 ms more). |  |
| 391 | in words | The head held level against the chest's tilt (life.head_level): stays at 0 and is not made again; the three things left of decision 375 are not done. | «До» выглядит более естественно |
| 395 | in words | A stumble that keeps a runner shoved into the back on its feet by the lead (balance.clip_stumble_led, and with it balance.clip_stumble of decision 268): both stay 0; a shove into the back of a run ends in the body's own fall. | Нет! Падение в «сейчас» выглядит гораздо более естественно! |
| 413 | by sense | The sides' hair combed back at an angle (decision 396's sweep) and a fold of hair over the ears. | Обрати внимание на рост волос по бокам! У нас они под углом, а на фото ровно вниз. Также исправь складки волос над ушами! |
| 414 | in words | A change of the band of hair along the part (the trial of decision 413's journal): it stays as it is, decision 398 stands. |  |
| 414 | in words | Softening the fold from the nose's wing to the mouth's corner. | Не смягчать |
| 414 | in words | Turning the ears further out. | Не трогать |
| 414 | in words | A paler flush of the cheeks for the view from above, a lighter skin round the mouth, the lips' colour, more or less of the jaw's fill. |  |
| 415 | not chosen | The stronger hood over the upper lid, 0.28 cm: not chosen (he took 0.19 cm). | Проба мягче |
| 418 | by sense | Turning the eyes sideways onto the camera or the viewer as well as up: the first trials did, and he saw the left iris moved toward the nose. To a side nothing is corrected. | Там где зрачки подняты на камеру и зрачки точно в камеру - радужка в левом зрачке сместилась к носу, это видно по увеличенному белому пространству в левом глазу. |
| 424 | not chosen | Variant 2 of the drawn fold: the thin line with two fine lines above it. | Вариант 1 |
| 425 | by sense | A top of the hair darker than the temples and dense (decision 399's top), and a front line with a dense edge (decision 400's). | Обрати внимание, что на фото над лобными морщинами есть едва заметный треугольник из светлых редких волос. Также обрати внимание, что у нас слишком много волос наверху, во-первых нужно их сделать более редкими и светлыми. Сравни с фото и предложи исправления! |
| 427 | not chosen | The first of the two trials of the forehead's hair on forehead_trials.jpg (the row does not say what it was). | Проба 2 |
| 429 | not chosen | The brows' trial with the colour alone (trial A): he chose the other. | Проба Б |
| 430 | not chosen | The brows drawn together at rest by the rig's controls (step 3 of the look): tried and not offered. |  |
| 430 | not chosen | Denser or darker upper lashes (step 4 of the look): tried and not offered; decision 310's lashes stay. |  |
| 430 | in words | The two furrows between the brows: his other option, not chosen; open by his word only. | Затемнить кожу у глаз |
| 430 | not chosen | The tint round the eyes at half the way (trial A). | Проба Б |
| 431 | in words | A raise of the left upper lid's edge in the shape (about 0.4 mm; it would touch decision 416): his third option, not chosen; by his word only. | Да, оставляем |
| 451 | in words | Walking on the desktop (question 10): dropped for good; the free camera is the player's there, and the headset is where the player walks (225; 27 revised). | (Рекомендую) |
| 453 | not chosen | For the drag scenarios by the ankles: a longer pull that meets 1.5 m (a grip slipped in two of three), or no bound by the ankles. |  |
| 455 | by sense | A hit of 20 N*s that ends the pull walk as every lead (balance.pull_walk_hit_ends, decision 450, on its film Saved\Films\d450_pull_hit): turned back, stays 0; the walk goes on under a hit while the hand pulls (442). |  |
| 455 | not chosen | The knockdown without the step that fails (the other half of decision 438's films): the step stays, as in the falls forward and sideways (374, 383). |  |
| 456 | not chosen | The 22 November line of `docs/PRD.md`, "a fictional character", written as revised by the likeness to his photos: the line and the likeness work stand side by side. | Оставим как есть |

## Open

Each item is a question no later row answers, or a piece of work a decision asked for that no row reports done. The headset is
never run without the owner (CLAUDE.md, "Things that have already bitten").

**Waiting for the owner's session in the headset**

- The frame with the four values of `Config/HeadsetCVars.txt` was measured in the headset on 9 December (4.7 ms of the GPU, 90 a
  second, with the lenses' mask that `Tools\lens-mask.ps1` measured, 538) and on 11 December with DLSS (8.18 ms at SteamVR's 120%,
  90 held, 581); what stays open: the hair's voxels off and the headset's target at 80%, decision 302's question of a lower render
  scale (302, 390a), and the dynamic resolution into the file (393), all in reserve should frames drop again.
- The dynamic resolution with DLSS, from 77% down to 50%, if frames drop again in the headset (580; not needed at 581's 90 frames a second).
- What the test room's lamps (280), the uniform (307), the styled hair (299) and the flush (340) cost in the headset's frame: measured
  only on the desktop, as the whole character.
- The look round the eyes (the lids' shape, the hood, the thin fold, the tints, the pupils' aim, the lids' follow), never seen in the
  headset (420, 431).
- The graded guard as he feels it, and whether the perception (gaze, anticipation, guard) goes on by default, in the files or in the
  headset's sessions; today `perception.gaze`, `perception.anticipate` and `perception.guard` are 0 in the files (176, 203, 215); what
  the anticipation does near the face (223).
- The visible hands and the hand's bodies fitted to them (`effectors.hand.mesh_fit` stays 0 until he has felt the visible hand),
  the kick by Y not yet run in the headset (80, 81, 82, 84, all taken under the delegation of 28 November); his remark on L1's film
  that a hand holding an arm reads as "a fist beside the arm" (109).
- The stick's speed, the snap's angle and the undarkened edges, put in the files "for the owner's first session to judge" (24); which
  physical buttons of the PS VR2 controllers SteamVR binds to A and B (69; X was seen pressed in his session, 94).
- R10's four switches (`behaviour.fear`, `behaviour.stay_down`, `behaviour.protect`, `behaviour.commands`), kept as switches, "folded once
  the owner has seen them in the headset" (78, 87); no row says whether they are now folded into the behaviour. On 11 December
  all four are still switches, 1 in the files, read in 21 places of the body's code; by AQ-27 each loses its 0 branch at the next
  change of its code.
- The softness judged by his hand (103): the relaxed arms and neck have his "годится" on films (232) but no session by hand; the braced
  level of R4's tone kit, left at 0 by 514 for a fall and a step it adds, felt only if he asks (227, 514); a session with the table in the scene (L8's was without furniture, 193).

- A slow lean into the player or a wall with the palms (after 529's not taken): «Сначала в очках» (534); the held bat swung fast, the other, was answered by his session and 536.
- His session of 9 December, the order he agreed to after 536: a bat to the face or the chin throws the head back and lays the body on its back (on as 540 by his yes on `Saved\Films\p537_chin5` and `p537_punch5`); the turn onto the belly in a get-up (the left arm bent under the trunk) and the rise «как деревянная кукла»; then the movable chair and the hand to a pressed head (534).

**His remarks on films with no answering film**

- A kick under the knee that throws the leg forward instead of bending the knee (116, "not quite"), the lean forward from the ankles
  after a step back (115, 152), the legs of the crooked pose against a wall (122, 153), the bound of one or two steps at 80 N*s into the
  chest and the pelvis and one step at 30 N*s on the head (127, 128, 150): each left "to the soft legs", which decisions 237 and 243 did
  not make (see the first question below). **The kick under the knee answered by 441, on by his yes (455).** **The bound of steps at
  80 N*s answered by the set of five values of 573, 575 and 576, on by his yes (577).**
- The wide stance after a second blow, "left to R4's stumbles" (379), which decision 395 refused the same day. Read again on 7 December: the
  feet are wide for the last second of nine steps and the stance is closed by 7 s (`docs/testing.md`, "The wide stance after a second blow, read again").
- What two hands may lift: 300 N a hand was taken under the delegation, and "the figure is then put to the owner" (46).
- C28's directions of the pull table's fast row, set under the delegation (85); the 40 J of C17 and the kick that gains 47.4 J,
  kept under a delegation, never answered by his own word (T7, 257).
- The decisions taken under the delegation of 28 November with no word of his since: the arbiter's extent, the struggle as built (all
  attempts by the ankles free the body, none by the wrists, for his "about half"), the leg's cover withheld under a hand, the cover let
  go after a command, the look at who struck, the lying body's watch (70, 72, 73, 74, 92, 93, with 44).

**Decided, and the work not done**

- The knees giving in a forward fall (`fall.kneel`, at 0 by 596), to do before it is put to him again: the head held up by the neck
  and the hands out sooner as the body goes down onto its knees, so that the head no longer strikes the floor (with it on, C15 10% of
  falls by hand and 13% by blows, C16 by hand 0.11 to 0.74 m/s) and C18 is back within 1.0 s (1.04 s in `blow_090`); measured on three
  seeds and shown on a new film of two halves; on if both hold, left at 0 if not (12 December, his «Запиши это в todo»).
- The writhe on the floor (`life.writhe`, at 0 by 596): C17 is outside in every pose tried (41 to 49 J gained by the lying body's own
  muscles against 40), and C17's 40 J was never set by his own word; to be put to him with the film `morphix_five\5_writhe`.
- The session room's chair made movable, to be taken, pushed and let fall; and a hand brought to a head pressed down: both "after the session" (534).
- The cover of a struck thigh from the knees, on its limit's edge (388, 390b): measured over the rise on 7 December, the limits hold at
  5 moments of 14; what fails is the fall from the knees itself (the covering hand lands and carries, the head comes down at 2 to 2.6
  m/s), and a palm laid during that fall was tried and taken back (`docs/testing.md`, "The cover of a struck thigh from the knees, tried and left").
- C25's limit itself (the aim 60 N*m), to be set once the jumps are sorted; given to R4 on 26 November and nobody's task since 237
  (T15). Sorted on 11 December at the files (`docs/testing.md`, "C25's jumps sorted, R4's item"): the largest 386 N*m, ten of the
  thirteen largest the damping's answer to a sole striking the floor, three a target changed by design, no defect; 60 N*m is out of
  reach of today's legs, and the limit stays 439 until the owner sets another.
- Which tables judge R4 now that it keeps the hold and steps by recorded motion (4, 237).
- Whether the get-up still meets "held by one hand 20 to 60 of 150 pull free, by two at most 5" after decision 455's changes to the
  body: counted on 7 December before them, 33 and 0 of 150 (437); counted again that evening after decisions 467 to 472, 30 and 0 of
  150 (`Saved\Matrix\getup_seeds\hold1_472`, `hold2_472`; `docs/testing.md`), and on 8 December after decisions 477 to 481, 30 and 0
  (`hold1_481`, `hold2_481`): both hold; not counted since decisions 582 and 586.
- The look's last step, "then the iris and the lower lid's rim", of the order he took with "Приступай по порядку" (428): the iris was
  measured and left in the journal; no row says either was done or dropped.
- F13, the hands of e2 and e5: put off, the owner's to place (336); the only part of the face's plan left.
- The six rows of the scorecard outside their proposed limits, each a part of its own with a film of two halves (457): C49, the get-up's first second (a roll onto the front in 0.3 s, a hand at 7 m/s); C43, the hands on
  the struck place on the floor and the head's cover's elbows; C48, both hands before the trunk; C47, the lying head under a blow;
  C29, the feet's lift when pulled along. Where the measure is wrong and not the body, the change of the measure is put to him.
  C41 done and on (458). C49: the measure changed (459: 2.6 m/s at the 90th, a clip after a roll a start of its own); the arm under
  a rolling body brought out ahead built at 0 (`getup.turn_free_s`) and left there; C49 taken up again after the four others (460). C43: the measure by its human figures; the leg's palm, the place chosen as the hand goes, put off with C49 (461); the leg's place taken on the thigh's front, on, C43 within (470). C48: both hands straight ahead, a hand first to a side or aslant; `hand_135`, `blow_000` and one elbow at 108 degrees put off with them (462). C47: judged at 0.4 of the standing travel, within (463). C29: the first foot off the floor on the median, the calf left out, within (464). Of decision 457's six rows the measures are done; C48 within since 467 and C43's leg since 470; C49 is out at 2.94 m/s, left so by his word (472). C49: a roll waits up to 0.5 s for the trunk to be still before its clip, on (465); the clip slows in an attempt's first 2 s while the pelvis lags it, on, C49 still out at 2.94 m/s (471), and left so for now by his word (472); C43's leg tried twice more and not built (the arm's reach in the curled pose holds it).

## Questions: decisions that disagree, and decisions against the files

Nothing here was settled by this page: each item was a question for the owner, with the option recommended first. A rule above that a
question touches says so. He answered all 26 on 7 December, one at a time (decision 451); each item ends with his answer. Items 1 to 13 are decisions in force that say different things; items 14 to 24 are places where a decision
says one thing and the files another; item 25 is the documents' text behind the decisions; item 26 is the register's numbering.

**Decisions that disagree**

1. **Who chooses among options** (151 against 414). 151 (30 November): every choice among options is Claude's, from the data and the
   project's aims; only films go to the owner, yes or no. Since 1 December, and as a practice since 414 (6 December), questions go to
   the owner one at a time with the recommended option marked, and he has chosen between trials himself (415, 424, 425, 427, 429,
   430). No row takes 151 back. Recommended: today's practice is the rule (a choice of what is seen goes to the owner, one question at
   a time, the recommended option first), and 128 stays for the rows that have nothing to see. Other: 151 stands as written. **His answer, 7 December (451): today's practice is the rule, as recommended; 151 revised.**
2. **C21's bound and the slower get-up** (16 against 196, 382, 388). C21, from the first move to standing, is bound at 2.6 to 4.2 s
   (`docs/natural-body.md`); by his own choices (the pace 0.5, a man's pace, the turn onto the front) the body on its back stands 5.6 s
   after its first move. 175 and 196 wrote the excess "for the owner"; no row answers. Recommended: C21 is a measure for this body of
   70 (FR-67), today's 5.6 s its reference, no longer a gate. Other: a new bound for the body of 70. **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**
3. **A standing body's held arm** (48 against 360). 48: it gives by the mechanics and pulls the arm in only when braced (afraid, or the
   hand seen coming). 360, kept by his yes (369): on its feet it draws a held arm in at intervals whatever its state (`life.arm_pull` 1).
   Neither names the other. Recommended: 360 holds for a standing body (his later yes on film); 48's answer by state stays for a body
   getting up (`getup.arm_answer`). **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**
4. **The elbows at the trunk** (131 against 372 and 381). 131: by the sides when the hands are at the trunk ("to take hold of the belly
   and hold the elbows out from oneself is wrong"). 372, kept by 381: the hand on a struck chest has its elbow out before the chest.
   Recommended: the chest is the rule's exception, as he kept it on film; "by the sides" holds for the belly and the groin. **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**
5. **A hit during the pull walk** (266 against 409 and 432). 266: a hit of 20 N*s or more ends any lead in that tick. 409, now on by
   432: a hit under 120 N*s leaves the pull walk a smaller share and does not end it (listed there as not done). Recommended: the walk
   ends as every lead does (266); the body session works on this tonight. Other: the walk keeps its 120 N*s. **Taken on 7 December
   from the data (442): the walk goes on while the hand pulls**; ended, 11 of 12 hits of 25 to 60 N*s felled the body the hand still pulled. **His answer, 7 December (451): the walk ends as every lead, from 20 N*s, as recommended; built at 0 as decision 450 (`Saved\Films\d450_pull_hit`), and 442 holds until his yes on that film.** **On that film, 7 December (455): 450 turned back; the walk goes on under a hit while the hand pulls (442 stands).**
6. **Work left "to the soft legs"** (115, 116, 119, 122, 127, 150, 151, 153 and 12 against 237 and 243). The bound of one or two steps
   at 80 N*s, the lean from the ankles after a step back, the knee that folds under a kick, the legs against a wall, tone: each was left
   to soft legs that 237 and 243 then did not make (R4 keeps the hold and steps from recorded motion). No row gives them a place.
   Recommended: each becomes an item of R4's steps from recorded motion, put to him on its own film. Other: dropped. The knee that folds
   under a kick, built and off on 7 December with its films (441). The lean after a step back read again the same night: gone in the
   chest's pushes; the thigh's is the bend to the hurt thigh he kept (380; `docs/testing.md`, "The lean after a step back, read again").
   The steps at 80 N*s read again: 12 pushes of 16 within the bound, the four over it after a crossing step (`docs/testing.md`, "The steps at 80 N*s read again").
   The crooked pose against a wall read again: it stands upright against the wall 1.8 s after the push, no toe, no leg held out (`docs/testing.md`, "The crooked pose against a wall, read again"). **His answer, 7 December (451): each item into R4, each on its own film, as recommended.** **The knee that folds, on by his yes on its film (455).**
7. **The knockdown's fall** (99 against 374 and 383). 99: the knockdown's fall stays as it is. `life.fall_step` 1 (374, kept by 383)
   also changes how a body knocked down by the head lies; his film in 383 was the fall onto the back, not a knockdown. Recommended: a
   film of two halves of the knockdown with the step and without, for his yes. Other: the step stays as it is. The films, made on
   7 December (438): `Saved\Films\d438_knockdown_face` (50 N*s on the face) and `d438_kick_head_knockdown` (the kick at the head). **His answer, 7 December (451): the film, as recommended; the step stays as it is until his word on it.** **On the film, 7 December (455): the step stays.**
8. **The lids' corrective after a build of the face** (309 against 422). 309 and `Tools\lid-close.ps1`: the corrective is fitted again
   after any change of the face's shape. 422 kept 420's fit, which he said yes to (421), because the new fit was worse on the right
   eye; only the journal says to put it back from git after a build. Recommended: after a build 420's fit is put back from git, and a
   new fit only on his yes on a sheet. Other: fitted again each time. **His answer, 7 December (451): as recommended.**
9. **The pull table: a measure or a gate** (85 against 257). 85: a measure, its C29 rule judged only with -Enforce, which no check uses.
   257: C29 under -Enforce is a gate that fails, kept as a known failure. Since 432 C29's row is 0 of 17 falls. Recommended: the check
   set runs the pull table with -Enforce from now on. Other: it stays a measure. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
10. **Walking on the desktop** (27 against 225). 27: walking on the desktop stays in M4's part 5. 225, under a delegation: it is not
    built, the free camera is the player's. Recommended: dropped for good; the headset is where the player walks. **His answer, 7 December (451): dropped for good, as recommended.**
11. **The struggle's "about half"** (44 against 72). 44: each attempt to break free has a chance of about half, by the grip's own
    rules. 72, under a delegation: all attempts by the ankles free the body and none by the wrists, 9 of 18. Recommended: kept as built
    until he sees a struggle in the headset. Other: a dragged body frees its arms about half the time too. **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**
12. **Where the photos' upper lid crosses the iris** (416 against 428). 416 read +0.28 of the iris's radius, 428 +0.38 to +0.46, each by
    "one rule"; both edits are in and kept. Recommended: nothing now; if the lids' edges are touched again, 428's reading (the eyes on
    the camera) is the aim. **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**
13. **The camera a likeness is read from** (296 against 418 and 428; 316). 296 and `docs/pitfalls.md`: a camera 10 degrees above
    level; 418 and 428 measured the front photo's own camera at 5.9 to 7 degrees; the expressions' stand keeps 150 cm for every photo
    (316, `Specs/face/match.json`). Recommended: each photo's own measured camera, written into `docs/pitfalls.md`. **Taken on 7 December as recommended (445).** **His answer, 7 December (451): as recommended.**

**A decision against the files**

14. **The delays** (126). "The delays stay at 0", but `balance.decision_s` is 0.03 (the body's own since M3; `reactions.reflex_delay_s`
    is 0). Recommended: read 126 as the person's delays; 0.03 stays. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
15. **Both hands on the tabletop** (109, FR-63, against 191). Pushed sideways into the table the near hand lies on the tabletop and the
    far arm does not catch; he took that film (191). Recommended: FR-63 is met by the near hand. Other: the far hand still wanted. **His answer, 7 December (451): as recommended.**
16. **The drag scenarios' 1.5 m** (18). None of the six `getup_drag_*` scenarios asks that the pelvis travel 1.5 m or more, as 18 says
    each does. Recommended: the bound added to the six. Other: 18's figure dropped. **Taken on 7 December (443): the figure is met and no
    bound is added**: the hands pull 2 m and hold 200 frames or more, the body's path over the pull 1.6 to 2.2 m; the runner's pelvis drift
    is from the spawn, the fall included, and would not hold the pull's travel. **His answer, 7 December (451): the bound added to the six, as recommended; 443's item 16 is revised, and the scenarios are the body's session's to change.** The body's path measured as the bound holds it: by the wrists 1.71 to 1.82 m, by the ankles 1.14 to 1.49 m (443's figure was wrong for them; a longer pull meets 1.5 m only with a grip that slips); **his answer, 7 December (453): 1.5 m by the wrists, 1.1 m by the ankles, the pull 2 m.**
17. **The skin over the left lid's fold** (295 against 426). 426 moved the left drawn fold down the skin; the skin brought forward over
    it (`lid_fold` of `Specs/face/local_edits.json`) still follows 295's line. Recommended: a trial of `lid_fold` on the moved line, on a
    sheet for his choice. **His answer, 7 December (451): the trial, as recommended; made and taken by his yes (452).**
18. **The lids' clean zone** (306). `Specs/face/lid_shown.png` is of 4 December, before the lids' shape changed (415 to 422).
    Recommended: read again at the next build of the face and shown on a sheet. **His answer, 7 December (451): as recommended, at the next build of the face; done the same day at his word and taken (454).**
19. **C51's 1.9 s** (158). His eye passed pauses of the breath up to 1.9 s for a body lying more on its side; `breath_lying_flat`
    holds it, `docs/natural-body.md`'s C51 still has 1.0 s alone. Recommended: written into C51. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
20. **C25's 439 N*m** (T15). It binds every part, yet no tool holds it: the scorecard prints it, the suite has no such limit, two
    scenarios carry it as their own. Recommended: a whole-set limit of the suite, as joint stretch and the step time are. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
21. **The smoke tier** (262). 27 scenarios by the row; 31 files carry the tier today (four of audit 10). Recommended: the tier grows
    with a part's own scenarios, and 27 is put right where it is written. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
22. **The double buzz** (69). A refused command buzzes twice (`tools.headset.refused_buzz_gap_s` 0.12); no row has it. Recommended:
    taken as part of 69, written here. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
23. **The headset's file and its comment** (390a, 393). `Config/HeadsetCVars.txt` says a value comes there only by his yes in the
    headset, above four values put there by his word before his look. Recommended: the comment says so. **Taken on 7 December as recommended (443).** **His answer, 7 December (451): as recommended.**
24. **Names that were to go** (87). `fall.catch_back` and `fall.aim` were to go when the catch went on (174); both are still in the
    files at 0. Recommended: taken out at the next change of the fall's code. **His answer, 7 December (451): as recommended.** **Done: both deleted with their code, no hash moved (552).**

**The documents behind the decisions**

25. These say what a later decision changed, and no row asks them to: the authority rule in `CLAUDE.md` and `docs/active-ragdoll.md`,
    section 5 ("no state ends the lead"; 266, 275, 368); `CLAUDE.md`, "In short" ("next by 245 ... then stumbles"; 395, 432);
    `docs/active-ragdoll.md`, section 8, and `docs/PRD.md`, Status, on R9's variation (147); FR-23's "six expressions" (338); the head
    comments of `Specs/face/expressions.json` (322 to 335), `Specs/hair/hairloss_combed.json` (425, 427) and `Tools\lid-close.ps1` (309,
    420); the default -Name of `Tools\outfit-style.ps1`, a copy deleted at 307; the note of `Tools/frame_budget.json` against 393's
    figures; C10 in `docs/natural-body.md` and the scorecard (126); the row of `getup.roll_way` in `Config/Tuning/README.md` (388).
    Recommended: one commit of text alone brings them to the decisions; no value changes. **Done on 7 December (444).** **His answer, 7 December (451): as recommended (done by 444).**

**The register's numbering**

26. Two rows carry the number 390 (this page calls them 390a, the headset's values, and 390b, the side-lying turn kept on
    `d384_side`); row 68 stands before 67; "decision 15" in rows 90, 129, 130, 156, 219, 252 and 436 means the track's T15, not row 15; rows 54
    and 263 cite `docs/fast-checks.md`'s own decisions 11 and 8 by bare number. No row is changed for it. Recommended: new text writes
    390a and 390b, T15, and "fast-checks decision N". **His answer, 7 December (451): as recommended.**

## The status of every row

Every row of the register and of the track's table, with its status today. The status is kept here, in a table of its own, and not
as a new column of the register, because a column would change every row's bytes and the register's text is not to change by a
character.

- **in force**: the row holds as written (a confirmation holds with the row it confirms).
- **revised by N**: a later row, N the latest, changes a part of it; what still holds is in the rules above.
- **turned back by N**: a later row took it back whole.
- **one-off**: a measurement, an order carried out, or a delegation whose window is over; nothing of it binds today.
- **open**: its question has no answer yet (see [Open](#open)).

Of the register's 597 rows (596 numbers; two rows carry the number 390): 363 in force, 171 revised, 17 turned back, 46 one-off, 0 open; of the track's 15: 9 in force, 4 revised, 2 turned back.

| Decision | Date | Theme | Status | What it is |
| --- | --- | --- | --- | --- |
| 1 | 11-26 | fall, get-up | in force | The led get-up switched on, R2 next |
| 2 | 11-26 | fall, get-up | revised by 245 | Authority as a rule with budgets |
| 3 | 11-26 | tools, process | revised by 304 | The order of work: the get-up, the fall, the soft body |
| 4 | 11-26 | criteria | revised by 106 | New tables with R4 instead of the old gates |
| 5 | 11-26 | tools, process | revised by 192 | M4's remaining parts and M4b after R3 |
| 6 | 11-26 | tools, process | in force | Where the one order of work and the one status are written |
| 7 | 11-26 | criteria | revised by 104 | How the parts R2 to R9 are judged before R4 |
| 8 | 11-26 | tools, process | revised by 105 | Where the parts of the natural-body track go |
| 9 | 11-26 | tools, process | one-off | The dead switches removed in a clean-up commit as R2's step 0 |
| 10 | 11-26 | tools, process | revised by 192 | Where R5, R6, R7 and R9 stand against M4b |
| 11 | 11-26 | body | in force | A punch into the belly must not fell the body by its pose |
| 12 | 11-26 | body | in force | Anticipation's brace changes no stiffness until R4 |
| 13 | 11-26 | criteria | in force | One hand slows a get-up, two hold it: the criterion in numbers |
| 14 | 11-26 | fall, get-up | revised by 71 | A hold acts body by body and slows the clip |
| 15 | 11-26 | criteria | in force | Authority's budget in R2: no new limit, 1.16 the ceiling |
| 16 | 11-26 | criteria | revised by 388 | The limits of R2's gate: C19, C20, C21, C27 |
| 17 | 11-26 | tools, process | in force | A get-up that is not led fails the run |
| 18 | 11-26 | fall, get-up | revised by 453 | A hold stronger than the body while it gets up fells it and drags it |
| 19 | 11-26 | hands | revised by 48 | FR-43: a held arm yields or pulls in, by the body's state, with a switch |
| 20 | 11-26 | fall, get-up | revised by 206 | A hit on a body getting up takes authority by its impulse |
| 21 | 11-26 | criteria | in force | C27: 45 degrees and 30 cm, by the stand's median and by clip |
| 22 | 11-26 | fall, get-up | revised by 197 | The get-up's start is blended from the lying pose into the clip |
| 23 | 11-26 | tools, process | revised by 250 | A scenario may be marked as failing on purpose |
| 24 | 11-26 | headset | revised by 28 | FR-42: the headset's stick movement, snap turn and the player's capsule |
| 25 | 11-26 | headset | in force | The player's head may go into the NPC or furniture and the view darkens |
| 26 | 11-26 | headset | in force | The snap turn turns about the head |
| 27 | 11-26 | hands | revised by 451 | The desktop keeps its free camera; no capsule there |
| 28 | 11-26 | headset | in force | The player's body weighs 10 kg |
| 29 | 11-26 | tools, process | in force | The spec field limits_in removed with the wrist's asset |
| 30 | 11-26 | fall, get-up | in force | The downward part of the carry's damping stays |
| 31 | 11-26 | fall, get-up | revised by 71 | The hold's four settings: pace, sum, chain, share |
| 32 | 11-26 | fall, get-up | in force | R2's hold switched on after the videos |
| 33 | 11-26 | fall, get-up | in force | getup.carry_yield_ns stays 60 |
| 34 | 11-26 | fall, get-up | in force | A hit's pull comes back over 0.6 s; the excess is owed |
| 35 | 11-26 | fall, get-up | in force | The hit by impulse switched on after the videos |
| 36 | 11-26 | fall, get-up | revised by 197 | The get-up's start blend: 0.3 s |
| 37 | 11-26 | fall, get-up | revised by 586 | R3's blend of the fall's pose stays at 0 |
| 38 | 11-27 | fall, get-up | one-off | The side clips and C27: decided with R2's matcher |
| 39 | 11-27 | fall, get-up | revised by 388 | The matcher may choose the four stand clips and their mirror images |
| 40 | 11-27 | behaviour | one-off | R10 (behaviours, protection, commands) a part of its own after R3 |
| 41 | 11-27 | behaviour | in force | By default a hurt body is afraid and stays down near the player |
| 42 | 11-27 | behaviour | revised by 69 | How a command is given: scenario event, console, keys, face buttons |
| 43 | 11-27 | body | revised by 240 | Where a moderate blow ends and a strong one begins |
| 44 | 11-27 | behaviour | in force | FR-50: the struggle drawn once a drag, freeing by the grip's rules |
| 45 | 11-27 | behaviour | revised by 206 | Which hit gives a get-up up: by the place struck |
| 46 | 11-27 | hands | in force | What two hands may lift: 300 N a hand stays |
| 47 | 11-27 | behaviour | revised by 71 | Under give_hand a pull along the clip's way does not slow the get-up |
| 48 | 11-27 | hands | in force | A standing body's held arm: mechanics first, then yields; pulls in when braced |
| 49 | 11-27 | fall, get-up | in force | R2's matcher switched on |
| 50 | 11-27 | fall, get-up | revised by 390b | A body on its side rolls itself by its muscles before it gets up |
| 51 | 11-27 | fall, get-up | revised by 52 | The matcher's window stays 1 s; C21 judged at the gate |
| 52 | 11-27 | fall, get-up | revised by 213 | R2's rest switched on: roll, fits, drag, held arm |
| 53 | 11-27 | body | in force | The fingers' poses switched on |
| 54 | 11-27 | tools, process | one-off | After R2: R3 now, stage 2 of the faster checks after R3 |
| 55 | 11-28 | fall, get-up | revised by 174 | R3's values for the catch, the arms, the neck and the palm |
| 56 | 11-28 | fall, get-up | in force | A catching arm is blended in and out by its joints' turns |
| 57 | 11-28 | fall, get-up | revised by 174 | R3's curl, sit and turn built at 0 and not proposed |
| 58 | 11-28 | fall, get-up | turned back by 174 | R3's fall catch: switched on or held back |
| 59 | 11-28 | behaviour | in force | How a get-up is lowered when the body is afraid |
| 60 | 11-28 | criteria | in force | How C33's 'given up within 0.5 s' is read |
| 61 | 11-28 | behaviour | revised by 346 | The protective pose for the head, written as joint angles |
| 62 | 11-28 | behaviour | in force | Fear's and staying down's values |
| 63 | 11-28 | behaviour | revised by 70 | A held arm is not answered while a get-up is lowered |
| 64 | 11-28 | behaviour | in force | Who the player is for the body: head and capsule |
| 65 | 11-28 | behaviour | revised by 346 | The cover of a struck place, lying or rising |
| 66 | 11-28 | hands | in force | A session's seed from a counter of sessions |
| 67 | 11-28 | behaviour | in force | R10's four switches on: fear, stay down, protect, commands |
| 68 | 11-28 | behaviour | in force | How a command reaches the body: console and keys |
| 69 | 11-28 | headset | in force | The headset's face buttons for the three commands |
| 70 | 11-28 | behaviour | revised by 167 | The arbiter of limbs: how much of it now |
| 71 | 11-28 | behaviour | revised by 160 | give_hand: the offered hand and a helping pull |
| 72 | 11-28 | behaviour | revised by 160 | The struggle of a dragged body, switched on as built |
| 73 | 11-28 | behaviour | in force | A leg's cover withheld when a hand takes the leg |
| 74 | 11-28 | behaviour | in force | A command lets the cover go after a reaction time |
| 75 | 11-28 | tools, process | in force | How the documents' check treats names that are gone |
| 76 | 11-28 | hands | in force | The player's visible hands: the XR mannequin's mesh |
| 77 | 11-28 | tools, process | revised by 107 | Where the dated history of PRD's Status goes |
| 78 | 11-28 | tools, process | revised by 87 | The audit: switches taken out and switches folded |
| 79 | 11-28 | fall, get-up | in force | Authority after an attempt given up: strict release, level 1 |
| 80 | 11-28 | hands | revised by 494 | The visible hands: how the mesh is laid and posed |
| 81 | 11-28 | hands | in force | The fingers close around what a grab holds |
| 82 | 11-28 | hands | in force | The hand's bodies fitted to the visible hand: kept at 0 |
| 83 | 11-28 | fall, get-up | in force | The fall from a crouch after an attempt given up |
| 84 | 11-28 | hands | in force | The kick in the headset by the left controller's Y |
| 85 | 11-28 | criteria | revised by 443 | The pull table as a tool; C28's directions |
| 86 | 11-28 | headset | in force | A new take in the headset puts the player back |
| 87 | 11-28 | tools, process | revised by 237 | The audit's candidates for removal: taken out or kept |
| 88 | 11-28 | body | in force | The toes: no, the foot stays one body |
| 89 | 11-28 | body | revised by 170 | The hand to the face after a moderate blow |
| 90 | 11-28 | body | revised by 170 | Both hands to a struck belly or groin, doubled over |
| 91 | 11-28 | body | in force | A strong blow into the belly: the fall, then the curl |
| 92 | 11-28 | behaviour | revised by 351 | An upright body struck turns its head toward who struck |
| 93 | 11-28 | behaviour | in force | A body that lies watches the player's head |
| 94 | 11-29 | behaviour | in force | A body on the floor takes give_hand at any moment |
| 95 | 11-29 | criteria | revised by 388 | What of the audit's fuller list of a living body is work |
| 96 | 11-29 | body | revised by 163 | From what push a standing body steps: the owner's table |
| 97 | 11-29 | body | revised by 378 | Where the body ends after it steps |
| 98 | 11-29 | body | in force | The palm takes hold of the struck place |
| 99 | 11-29 | behaviour | revised by 374 | The knockdown, the face held, the head cover, the guard |
| 100 | 11-29 | fall, get-up | revised by 383 | The fall forward and to a side lands on both hands |
| 101 | 11-29 | fall, get-up | revised by 390b | The get-up: no jerk at its start, a struck head that moves |
| 102 | 11-29 | behaviour | revised by 347 | What a lying body does: the breath |
| 103 | 11-29 | tools, process | revised by 245 | The delays of the body's answer and what the plan puts off |
| 104 | 11-29 | tools, process | revised by 151 | How a part is passed: the owner's yes on a film |
| 105 | 11-29 | tools, process | one-off | The order: the living body L1 to L8 before M4 |
| 106 | 11-29 | tools, process | revised by 304 | The order after L8: the soft body, then the rest of M4 |
| 107 | 11-29 | tools, process | in force | Where the documents keep their history and the decisions |
| 108 | 11-29 | tools, process | one-off | The audit's rows closed without the owner's look are filmed |
| 109 | 11-29 | fall, get-up | in force | The owner on L1 twelve films: furniture falls, pain, two blows |
| 110 | 11-29 | behaviour | in force | The lying body's breath switched on, after 2.5 s |
| 111 | 11-29 | behaviour | in force | The breath of a body that lies on its chest |
| 112 | 11-29 | body | one-off | The fall from a blow under the knee built in L2 |
| 113 | 11-29 | body | revised by 149 | The owner's words on L2's first five films |
| 114 | 11-29 | body | revised by 148 | All of L2 switched on while the owner is away |
| 115 | 11-30 | body | in force | The struck thigh: the other foot steps back, the struck leg follows |
| 116 | 11-30 | body | revised by 455 | The kick under the knee: the leg is thrown forward, not quite |
| 117 | 11-30 | body | in force | The kick at the shin: the struck leg steps first, yes |
| 118 | 11-30 | body | one-off | The sweep at the ankle from behind: all good |
| 119 | 11-30 | body | revised by 231 | The ankle sweep from outside is left to the soft legs |
| 120 | 11-30 | body | in force | A light blow behind the thigh: the knee gives, good |
| 121 | 11-30 | body | revised by 157 | A hard blow behind the thigh fells: good as it is |
| 122 | 11-30 | body | in force | Pushed sideways into a wall: it stands, but crooked |
| 123 | 11-30 | body | in force | A push into the back must be caught with the feet |
| 124 | 11-30 | body | in force | Two blows into the chest: both must be seen, no fall |
| 125 | 11-30 | criteria | in force | C46's bounds for the stance gathered after a step |
| 126 | 11-30 | body | in force | When the step begins: at once; a person's delays stay off |
| 127 | 11-30 | criteria | revised by 150 | A bound: one or two steps at 80 N*s, chest and pelvis |
| 128 | 11-30 | tools, process | in force | Rows with no film decided by Claude; the head at 30 (151's revision taken back by 451) |
| 129 | 11-30 | body | in force | The flat hands go on; a living, mobile hand is wanted (FR-65) |
| 130 | 11-30 | body | in force | A tilted body's step eases in over its tilt's time |
| 131 | 11-30 | body | in force | The jaw struck: that side palm on the head; elbows rule |
| 132 | 11-30 | body | in force | The face struck from the front: a palm over the forehead, yes |
| 133 | 11-30 | body | revised by 170 | The back of the head struck: the palm must hold it |
| 134 | 11-30 | body | in force | The belly and the groin struck: forearms across, elbows by the sides |
| 135 | 11-30 | body | in force | The face, then the belly: the hands accepted, the legs crossed |
| 136 | 11-30 | criteria | in force | C41's and C42's figures set from the films the owner took |
| 137 | 11-30 | behaviour | in force | After a knockdown both palms hold the face for 2.5 s |
| 138 | 11-30 | behaviour | revised by 170 | Struck lying: palms on the belly; the thigh must be touched |
| 139 | 11-30 | behaviour | in force | The head cover on the floor: palms behind, elbows squeezed |
| 140 | 11-30 | behaviour | one-off | The rest of L3: what is built and in which order |
| 141 | 11-30 | behaviour | in force | FR-62: a palm on the reachable side of the head after a hard fall |
| 142 | 11-30 | behaviour | in force | A lying body struck: the lying flinch stays off, palms wanted |
| 143 | 11-30 | fall, get-up | revised by 174 | L5: the first trials of the fall onto the hands taken |
| 144 | 11-30 | body | in force | A shove of 30 N·s over a tenth of a second is stepped off |
| 145 | 11-30 | fall, get-up | in force | L6: the get-up's start gathered over 1.2 s taken as direction |
| 146 | 11-30 | fall, get-up | one-off | A body fallen onto the table: left for now, FR-63 |
| 147 | 11-30 | body | in force | R9's variation is work, placed after L8 |
| 148 | 11-30 | body | in force | L2: the push into the back caught by the feet |
| 149 | 11-30 | body | in force | L2: two blows into the chest, both seen |
| 150 | 11-30 | body | in force | The steps at 80 N·s left to the soft legs after L8 |
| 151 | 11-30 | tools, process | revised by 451 | L2's remaining points placed; every choice of options is Claude's |
| 152 | 11-30 | body | in force | L2: upright sooner after a step; the lean itself left |
| 153 | 11-30 | body | in force | L2 closed: the lean and the wall's pose placed elsewhere |
| 154 | 11-30 | character | in force | FR-66: the body is a man of about 70, changed now |
| 155 | 11-30 | character | revised by 307 | FR-66: which MetaHuman, how the figures are met, no wardrobe |
| 156 | 11-30 | character | revised by 160 | FR-66: the tuning that follows the body's size |
| 157 | 11-30 | character | in force | FR-66: the belly drawn in, old but toned |
| 158 | 11-30 | character | in force | FR-66: the owner's yes to ten films of the new body |
| 159 | 11-30 | character | in force | FR-67 and FR-68: an old man's pace, an easier fall, a green uniform |
| 160 | 11-30 | character | in force | FR-66's switch: the edge scenarios put right one by one |
| 161 | 11-30 | fall, get-up | revised by 382 | FR-67: the fall called at 30 degrees, the get-up slowed |
| 162 | 11-30 | clothes | revised by 307 | FR-68: an olive T-shirt and shorts, paid uniforms shown |
| 163 | 11-30 | fall, get-up | revised by 382 | The owner's yes: fall at 30 degrees, slower get-up, olive clothes |
| 164 | 11-30 | behaviour | in force | L3: a palm held by contact; the back of the head |
| 165 | 11-30 | behaviour | in force | L3: the head's cover on the floor with both palms |
| 166 | 11-30 | body | in force | L3: the legs while the palms come on, left as they are |
| 167 | 11-30 | behaviour | in force | L3: the palm is a user of the arbiter of limbs |
| 168 | 11-30 | hands | in force | L3: a foot and a fist at a lying body |
| 169 | 11-30 | behaviour | in force | L3: the rest after a fall while palms hold; the arm in time |
| 170 | 11-30 | behaviour | in force | The owner's yes to the rest of L3; its switches on |
| 171 | 11-30 | behaviour | in force | FR-62: how the palm comes to the reachable side of the head |
| 172 | 11-30 | behaviour | in force | The owner's yes to FR-62; its switches on |
| 173 | 11-30 | fall, get-up | revised by 207 | L5 on the new body: the turn, with the plain falls left alone |
| 174 | 11-30 | fall, get-up | revised by 467 | L5 switched on under the delegation of 30 November |
| 175 | 11-30 | fall, get-up | revised by 197 | L6: the gathering over 1.2 s switched on |
| 176 | 11-30 | behaviour | turned back by 187 | L7: the guard with both forearms before the face |
| 177 | 12-01 | fall, get-up | revised by 388 | L6: no roll for a body nearly on its back or front |
| 178 | 12-01 | fall, get-up | turned back by 185 | FR-63: a body bent over the tabletop straightens up from it |
| 179 | 12-01 | fall, get-up | in force | L5: the fall forward from a blow left as it was |
| 180 | 12-01 | fall, get-up | turned back by 185 | FR-63: a body lying wholly on the tabletop gets off it |
| 181 | 12-01 | fall, get-up | in force | L6: an upright body on one foot at its clip's end has stood |
| 182 | 12-01 | fall, get-up | in force | L6: a rising body its own carry lifts is not 'held up' |
| 183 | 12-01 | fall, get-up | in force | The seventh window's films 1 to 9 and 13 to 16 taken |
| 184 | 12-01 | body | in force | Film 10: the brace on a wall kept; the quick arm swing to go |
| 185 | 12-01 | fall, get-up | in force | Films 11 and 12: the get-up from the table without hands refused |
| 186 | 12-01 | fall, get-up | in force | Films 17 to 20: the one-foot stand and the carry's lift kept |
| 187 | 12-01 | behaviour | in force | Film 21: the guard with both forearms refused; a graded guard asked |
| 188 | 12-01 | fall, get-up | in force | Film 22: the carry eased while it holds the body in the air |
| 189 | 12-01 | fall, get-up | in force | Film 23: the roll's pose made smaller (variant C) not taken |
| 190 | 12-01 | fall, get-up | in force | Film 24: a struck part freed of the carry's pull while getting up |
| 191 | 12-01 | fall, get-up | in force | Film 25: a hand aimed at the tabletop in a fall toward the table |
| 192 | 12-01 | tools, process | in force | R7 (the authority down in a get-up) comes after the soft body |
| 193 | 12-01 | fall, get-up | one-off | L8's session in the headset and three videos: the rolls and the first-second jerk |
| 194 | 12-01 | fall, get-up | turned back by 388 | The staged roll's two film pairs: onto the back yes, onto the front no |
| 195 | 12-01 | fall, get-up | revised by 388 | Every roll onto the back by the staged roll, on |
| 196 | 12-01 | fall, get-up | revised by 382 | The get-up's pace 0.5 (1.5 times slower) on; 0.4 refused |
| 197 | 12-01 | fall, get-up | in force | The get-up's first second without the whole body's twitch |
| 198 | 12-01 | fall, get-up | turned back by 205 | The staged roll that knocks the head: the neck to hold the head |
| 199 | 12-01 | body | in force | A hit is judged by the speed of what comes at the body |
| 200 | 12-01 | body | one-off | Decision 184's arm swing: found and taken away now |
| 201 | 12-01 | fall, get-up | one-off | Decision 186's sway and moving knees: looked into now |
| 202 | 12-01 | fall, get-up | one-off | The get-up from the table with palms on the tabletop: a part of its own |
| 203 | 12-01 | behaviour | one-off | The guard graded by the threat's distance: after the table |
| 204 | 12-01 | body | one-off | A sitting body's breath: a breath pose of its own, last |
| 205 | 12-01 | body | in force | Decision 198 measured and closed with no code |
| 206 | 12-01 | body | in force | A hit by the share brought by a thing coming at the body, on |
| 207 | 12-01 | body | in force | An arm's catch begins only with the capture point outside the support |
| 208 | 12-01 | fall, get-up | in force | The glide off one foot and the kept risen stance: neither taken |
| 209 | 12-01 | fall, get-up | in force | The table get-up, step 1 alone (palms by the edge): refused |
| 210 | 12-01 | fall, get-up | one-off | The table get-up, version 2: still on the wrists, knees bent too long |
| 211 | 12-01 | fall, get-up | one-off | The table get-up, version 3: the rise still wooden |
| 212 | 12-01 | fall, get-up | one-off | The table get-up, version 4: the legs still wooden |
| 213 | 12-01 | fall, get-up | in force | The table get-up on a palm flat on the tabletop: taken and on |
| 214 | 12-01 | behaviour | one-off | The graded guard, pair 1: a fist that comes and stops |
| 215 | 12-01 | behaviour | in force | The graded guard on, in a session with -Perception |
| 216 | 12-01 | body | one-off | The sitting breath, pair 1 (the chair) |
| 217 | 12-01 | body | in force | The sitting breath on |
| 218 | 12-01 | body | in force | The sitting breath kept at the price of one pressed fall |
| 219 | 12-01 | tools, process | one-off | The eighth window's delegation: ten hours, R4's soft body first |
| 220 | 12-01 | body | revised by 455 | R4's relaxed arms and neck: built, left at 0 (on by 455) |
| 221 | 12-01 | R4 | revised by 409 | C29: a body led by a pull of the wrist, built and left at 0 |
| 222 | 12-01 | body | in force | The knee placed about its anatomical axis at a kick from outside |
| 223 | 12-01 | behaviour | in force | C12: a hand only near the face is anticipated as a blow, left as it is |
| 224 | 12-01 | body | in force | FR-46: a sweep of a loaded lower leg by the hit's sum, left at 0 |
| 225 | 12-01 | hands | in force | The desktop's slap on Z and push on X; no wind-up, no walking |
| 226 | 12-02 | R4 | revised by 237 | R4's core: the upright assist given by the legs, none now |
| 227 | 12-02 | body | revised by 514 | R4's tone: a relaxed and a real braced level as one kit, at 0 |
| 228 | 12-02 | body | revised by 231 | FR-46 by the kick's speed: a sweep of a loaded lower leg, built at 0 |
| 229 | 12-02 | R4 | turned back by 237 | R4's core: what the stagger's hold is for; nothing switched |
| 230 | 12-02 | body | in force | Morning page, films 1 and 2: the knee's anatomical hinge stays on |
| 231 | 12-02 | body | in force | The sweep of a loaded lower leg by the kick's speed, on at 5 m/s |
| 232 | 12-02 | body | revised by 455 | Films 3 and 4: the relaxed arms and neck approved; on by decision 455 |
| 233 | 12-02 | R4 | revised by 409 | Film 5: a body led by a pull of the wrist approved, not on yet |
| 234 | 12-02 | body | revised by 238 | Films 7 and 8: lift by the centre of mass stays 0; the head's wobble |
| 235 | 12-02 | R4 | one-off | Film 11: it is clear what the stagger's hold does |
| 236 | 12-02 | R4 | in force | Film 12: a step without the hold will not do |
| 237 | 12-02 | R4 | revised by 243 | R4's way on: the upright body's hold kept as a lasting part |
| 238 | 12-02 | body | in force | The head held steady in a step: the neck's damping switched on |
| 239 | 12-02 | body | revised by 240 | A punch at the head knocks down by the fist's speed (built at 0) |
| 240 | 12-02 | body | in force | The head's knockdown by the fist's speed switched on at 8 m/s |
| 241 | 12-02 | R4 | turned back by 242 | The asked long step with the pelvis carried after the foot (built at 0) |
| 242 | 12-02 | R4 | in force | The carried long step refused: crooked and unnatural |
| 243 | 12-02 | R4 | in force | R4 next: steps from recorded motion |
| 244 | 12-02 | R4 | one-off | First trial of a body led through a walk start and stop: refused |
| 245 | 12-02 | R4 | revised by 395 | A led walk's authority: a firm lead by the recorded clip |
| 246 | 12-02 | R4 | one-off | The loosely led relaxed walk refused: on tiptoe, legs apart from travel |
| 247 | 12-02 | R4 | in force | The walk led to the clip within a centimetre: the way taken |
| 248 | 12-02 | R4 | in force | A slow, normal and fast walk and a run led to clips: look taken |
| 249 | 12-03 | tools, process | in force | Rendered runs force the body's full level of detail; the morning's delegation |
| 250 | 12-03 | tools, process | in force | A gate says what it did not judge |
| 251 | 12-03 | tools, process | in force | A kept result's name in use is refused without -Force |
| 252 | 12-03 | criteria | in force | Scenario bounds far from what is measured brought to twice it |
| 253 | 12-03 | criteria | in force | The scorecard's C3 reads the ankle with its joint's scale and tone |
| 254 | 12-03 | fall, get-up | in force | Two latent points of the get-up: the table push; carry_max_up_weights 0 |
| 255 | 12-03 | hands | in force | A take's first frame no longer stops the kick twice |
| 256 | 12-03 | tools, process | in force | Audit 9's leftovers kept or put off, each as the audit recommended |
| 257 | 12-03 | criteria | revised by 443 | Two gates that fail since the steady head: both kept as known failures |
| 258 | 12-03 | body | in force | A just-landed foot's sole rides on a moving support while it settles |
| 259 | 12-03 | hands | in force | A session opened on a scenario shows the scene as its run does |
| 260 | 12-03 | tools, process | in force | The friction tool takes stand_npc.json's body |
| 261 | 12-03 | tools, process | in force | What a fixed design constant is; the bare numbers named |
| 262 | 12-03 | tools, process | in force | The suite's smoke tier for the inner loop (SP-11) |
| 263 | 12-03 | tools, process | in force | The rest of the speed-up plan: SP-10 not done, the others after R4 |
| 264 | 12-03 | tools, process | in force | The MetaHuman pipeline's steps fail when they made nothing |
| 265 | 12-03 | fall, get-up | in force | getup.carry_max_up_weights 0 kept as 'no vertical pull' |
| 266 | 12-03 | R4 | revised by 368 | A hit or a shove during a led walk gives the body to physics |
| 267 | 12-03 | R4 | revised by 275 | Steps every way from either foot led through start and stop clips |
| 268 | 12-03 | R4 | in force | The body's own stumble after a shove into a run: turned back |
| 269 | 12-03 | R4 | revised by 275 | The struck step made again with no fall's sign after a drop: not taken |
| 270 | 12-03 | R4 | revised by 275 | Next for the struck step: steps that reckon with the body's own speed |
| 271 | 12-03 | R4 | revised by 275 | The owner's look at 270's film; every rendered run draws the hair |
| 272 | 12-03 | R4 | revised by 275 | The struck step with its stance closed sooner: not taken |
| 273 | 12-03 | R4 | one-off | The struck step finished on the muscles alone: tried and taken back |
| 274 | 12-03 | R4 | revised by 275 | The struck step finished by the lead weakened by the hit (built at 0) |
| 275 | 12-03 | R4 | revised by 368 | The struck led step finished by the weakened lead: switched on |
| 276 | 12-03 | hair, brows | revised by 425 | The hair's colour after the photos: an even ash grey |
| 277 | 12-03 | hair, brows | revised by 429 | The hair and the brows styled after the owner's photos |
| 278 | 12-03 | face skin | revised by 430 | The face's skin detail and the eyes at rest after the photos |
| 279 | 12-03 | face shape | in force | The face's whole shape fitted to photos: built, then turned back |
| 280 | 12-03 | character | in force | The test room's light: a weaker direct lamp and four soft corner lamps |
| 281 | 12-03 | face shape | in force | The ears 1.2 cm up; local changes to the face one feature at a time |
| 282 | 12-03 | face shape | in force | The ears 1.5 cm back, not pressed in toward the head |
| 283 | 12-03 | face skin | in force | The left temple's ridges taken out of the face's normal map |
| 284 | 12-03 | face skin | in force | The neck's creases: the neck as the delivery has it, kept by 0.6 |
| 285 | 12-03 | face skin | revised by 423 | Folds under the eyes and beside their outer corners weakened |
| 286 | 12-03 | face shape | in force | The groove under each eye filled in the mesh |
| 287 | 12-03 | face skin | in force | The cheeks' fine net: MetaHuman detail weakened on cheeks and jowls |
| 288 | 12-03 | face skin | in force | The forehead's brown spots faded |
| 289 | 12-03 | face skin | revised by 405 | The forehead's lines darkened where the relief has a crease |
| 290 | 12-03 | face skin | in force | The skin's tone warmer: one gain a channel, face and body |
| 291 | 12-03 | lids | in force | The upper lids at rest no longer raised (eye_widen 0) |
| 292 | 12-03 | lids | revised by 417 | The lids' edges after the photos: upper an arch, lower lower |
| 293 | 12-03 | hair, brows | revised by 427 | Thin hair in front on top (the spec's front) |
| 294 | 12-04 | face shape | in force | The top of the head above the forehead left as it is |
| 295 | 12-04 | lids | revised by 452 | The upper lid's fold drawn and the skin over it forward |
| 296 | 12-04 | hair, brows | revised by 429 | The brows lower, thicker and denser, a warm brown |
| 297 | 12-04 | look | in force | The irises lighter, a grey with a little green |
| 298 | 12-04 | face shape | in force | The neck measured; the hollow of the nape filled 0.8 cm |
| 299 | 12-04 | hair, brows | revised by 413 | The hair: right side, darker back, thicker and longer sides |
| 300 | 12-04 | hair, brows | in force | The dark tuft at the back end of the part removed |
| 301 | 12-04 | hair, brows | revised by 396 | The light strip over the nape closed by longer strands |
| 302 | 12-04 | headset | turned back by 390a | The headset's frame time left for later optimisation |
| 303 | 12-04 | character | in force | The freelancer's head import deleted; base wrap and bake kept |
| 304 | 12-04 | expressions | revised by 338 | The face's expressions a track of its own; lids first |
| 305 | 12-04 | lids | in force | F1 of the face: the tools' choices as built |
| 306 | 12-04 | face skin | revised by 454 | F2 of the face: the upper lids' skin cleaned |
| 307 | 12-04 | clothes | revised by 315 | FR-68: the field uniform on a bought outfit |
| 308 | 12-04 | lids | revised by 319 | F3: the drawn lid fold follows the expression (wrinkle maps) |
| 309 | 12-04 | lids | revised by 422 | F4: the shut lids made to meet by a corrective |
| 310 | 12-04 | hair, brows | in force | F5 of the face: the lashes short, sparse and thin |
| 311 | 12-04 | clothes | revised by 315 | FR-68: the patches' places; the seams' light stitches removed |
| 312 | 12-04 | expressions | in force | F6 of the face: expressions by name, in layers |
| 313 | 12-04 | clothes | revised by 315 | FR-68: tapes on the flaps' middles, sleeve panels even |
| 314 | 12-04 | expressions | in force | F7: wrinkle maps over the whole face, as built |
| 315 | 12-04 | clothes | in force | FR-68: tapes along the flaps' seam; round patch centred |
| 316 | 12-04 | expressions | in force | F8 of the face: the stand against the photos |
| 317 | 12-04 | expressions | in force | F9: stern, the expression after photo e3, as built |
| 318 | 12-04 | look | in force | F11 step 1: the face's own blink, as built |
| 319 | 12-04 | expressions | in force | The owner's yes to F7: the wrinkle maps of the whole face on |
| 320 | 12-04 | look | revised by 428 | F11 step 2: the eyes that look and their small moves, as built |
| 321 | 12-04 | expressions | in force | F12: the face by the body's state, as built |
| 322 | 12-04 | expressions | in force | The owner takes stern as the expression after e3 |
| 323 | 12-04 | expressions | in force | F9: scowl, the expression after photo e4, as built |
| 324 | 12-04 | look | in force | The owner switches the face's blink on |
| 325 | 12-04 | look | revised by 418 | The owner switches the eyes that look on |
| 326 | 12-04 | expressions | in force | The owner switches the face that answers the body on |
| 327 | 12-04 | expressions | in force | The owner takes scowl as the expression after e4 |
| 328 | 12-04 | expressions | in force | F9: soft_smile, the expression after photo e6, as built |
| 329 | 12-04 | expressions | in force | The owner takes soft_smile as the expression after e6 |
| 330 | 12-04 | expressions | in force | F9: e5 put after F10's teeth, brows_high after e2 as built |
| 331 | 12-04 | expressions | in force | The owner takes brows_high as the expression after e2 |
| 332 | 12-04 | expressions | turned back by 338 | F10: the laugh after photo e1, as built |
| 333 | 12-04 | expressions | revised by 338 | The owner takes the laugh with the teeth as they are |
| 334 | 12-04 | expressions | in force | F9: sharp_speech, the expression after photo e5, as built |
| 335 | 12-04 | expressions | revised by 338 | The owner takes sharp_speech as the expression after e5 |
| 336 | 12-04 | expressions | in force | The owner puts F13, the hands' gestures, off; F14 next |
| 337 | 12-04 | expressions | revised by 340 | F14: the face's own lines and a flush, built at 0 |
| 338 | 12-04 | expressions | in force | The owner takes the laugh out of the face |
| 339 | 12-04 | expressions | in force | The owner's yes to the face's own lines deepened by the expression |
| 340 | 12-04 | expressions | in force | The owner's yes to the flush of the skin; F14 done |
| 341 | 12-04 | body | in force | Audit 10, fix 1: the body remembers what happened (life.stir) |
| 342 | 12-04 | body | turned back by 391 | Audit 10: the neck that folds measured three ways, none switched on |
| 343 | 12-05 | body | in force | Audit 10, fix 3: a standing body looks about and shifts its weight |
| 344 | 12-05 | body | in force | Audit 10, fix 4: a hold and a word are answered by a look |
| 345 | 12-05 | body | in force | Audit 10, fix 5: no two answers alike (life.vary) |
| 346 | 12-05 | behaviour | in force | Audit 10, fix 6: a cover that tires (life.cover_tire) |
| 347 | 12-05 | fall, get-up | revised by 357 | Audit 10, fix 7: a body that lies on its back settles |
| 348 | 12-05 | body | revised by 365 | Audit 10, fix 8: the neck's reflex |
| 349 | 12-05 | body | in force | Audit 10, fix 9: the stance closed as the end of the recovery |
| 350 | 12-05 | body | in force | Audit 10, fix 10: the arms against the stepping leg, at 0 |
| 351 | 12-05 | fall, get-up | revised by 357 | Audit 10, fix 11: a rising body that is struck stops and looks |
| 352 | 12-05 | body | in force | Audit 10, fix 12: a press answered by a look |
| 353 | 12-05 | fall, get-up | revised by 374 | Audit 10, fix 13: the step that fails in a fall, built at 0 |
| 354 | 12-05 | body | revised by 363 | Audit 10, fix 14: a hand comes to what holds the trunk |
| 355 | 12-05 | fall, get-up | revised by 382 | Audit 10, fix 15: the rise at a man's pace, built at 0 |
| 356 | 12-05 | body | revised by 371 | Audit 10, fix 16: a kicked leg is a hurt one (life.hurt_leg) |
| 357 | 12-05 | tools, process | in force | Audit 10: the night's diff read by an independent reader, repairs |
| 358 | 12-05 | R4 | in force | Audit 10, fix 17: the jerk at the changes of a led clip |
| 359 | 12-05 | R4 | in force | Audit 10, fix 18: the foot that twists as a lead ends |
| 360 | 12-05 | body | in force | Audit 10, fix 19: a held arm pulls (life.arm_pull) |
| 361 | 12-05 | body | in force | Audit 10, fix 20: open hands in a stagger |
| 362 | 12-05 | body | revised by 372 | Audit 10, fix 21: a hand to the struck chest or shoulder |
| 363 | 12-05 | tools, process | revised by 367 | Audit 10: the second independent reading of the diff, repairs |
| 364 | 12-05 | body | in force | Audit 10, fix 22: a regrouping step shifts the weight first |
| 365 | 12-05 | body | in force | Audit 10, fix 23: no neck reflex for a body that goes forward |
| 366 | 12-05 | body | revised by 372 | Audit 10, fix 24: the hand on a struck thigh or chest bends at the wrist |
| 367 | 12-05 | tools, process | in force | Audit 10: the third reading of the diff, one finding repaired |
| 368 | 12-05 | R4 | in force | Audit 10, fix 25: a led body that goes down falls (life.lead_fall) |
| 369 | 12-05 | body | in force | The owner's answers to the report of audit 10 |
| 370 | 12-05 | body | revised by 378 | Legs spread after a second blow: the bound on the feet, the lifted follow's step |
| 371 | 12-05 | body | in force | The hand on a hurt thigh lies on it, trunk leans |
| 372 | 12-05 | body | in force | The hand on a struck chest lies on it |
| 373 | 12-05 | fall, get-up | revised by 382 | The rise at a man's pace switched on |
| 374 | 12-05 | fall, get-up | in force | The step that fails switched on with milder poses |
| 375 | 12-05 | body | turned back by 391 | The head held level made again in part, left at 0 |
| 376 | 12-05 | body | in force | The owner turns back the bound on the feet (a dance) |
| 377 | 12-05 | body | revised by 378 | The follow from a wide stance lifts its foot higher |
| 378 | 12-05 | body | in force | A wide follow begins before its foot slides |
| 379 | 12-05 | body | in force | The owner keeps the follow from a wide stance |
| 380 | 12-05 | body | in force | The owner keeps the hand on a hurt thigh |
| 381 | 12-05 | body | in force | The owner keeps the hand on a struck chest |
| 382 | 12-05 | fall, get-up | in force | The rise's pace: pelvis held, the end made quicker |
| 383 | 12-05 | fall, get-up | in force | The owner keeps the step that fails as it is |
| 384 | 12-05 | fall, get-up | one-off | The owner's yes: build the turn from back onto front |
| 385 | 12-05 | fall, get-up | revised by 389 | The turn onto the front as built, at 0 |
| 386 | 12-05 | fall, get-up | revised by 387 | The turn's settled arms made again (grabs its head) |
| 387 | 12-05 | fall, get-up | revised by 389 | The turning body's hand laid on the floor as support |
| 388 | 12-05 | fall, get-up | in force | The turn from the back onto the front switched on |
| 389 | 12-05 | fall, get-up | in force | The side-lying body's hand swings past the face |
| 390a | 12-05 | headset | in force | The obvious headset optimisations on for headset runs |
| 390b | 12-05 | fall, get-up | in force | The owner keeps the side-lying body's turn onto its front |
| 391 | 12-05 | body | in force | The head held level stays 0 and is not made again |
| 392 | 12-05 | fall, get-up | in force | A held arm's bend is carried with its reach |
| 393 | 12-05 | headset | in force | Frame-budget tool, lens-mask tool, own dynamic resolution built off |
| 394 | 12-05 | R4 | turned back by 395 | R4: a stumble within the lead, built at 0 |
| 395 | 12-05 | R4 | in force | The owner refuses the stumble within the lead |
| 396 | 12-05 | hair, brows | revised by 413 | Hair step 1: the sides and the back of the hair |
| 397 | 12-05 | hair, brows | in force | Hair step 2: the hair's colour warmer and lighter |
| 398 | 12-05 | hair, brows | in force | Hair step 3: the part, a straight line 6.3 cm out |
| 399 | 12-05 | hair, brows | revised by 425 | Hair step 4: the top's cover, long close strands |
| 400 | 12-05 | hair, brows | revised by 427 | Hair step 5: the front line and the temples' edges |
| 401 | 12-05 | tools, process | one-off | The owner's eight-hour delegation on the head's likeness |
| 402 | 12-05 | hair, brows | revised by 429 | The brows thicker downward and looser (under delegation) |
| 403 | 12-05 | face skin | revised by 424 | The colour at the eyes: the fold brown, two bake marks evened |
| 404 | 12-05 | face skin | in force | The skin's colour by place: cheeks, jowls, nose |
| 405 | 12-05 | face skin | in force | The forehead's lines drawn as the photos have them |
| 406 | 12-05 | face skin | revised by 411 | The lower face: fine wrinkles weakened, lips pink, chin darker |
| 407 | 12-05 | face shape | in force | The jaw's hollows filled, the neck's cords smoothed |
| 408 | 12-05 | face skin | in force | The ears' colour nearer the face's own |
| 409 | 12-05 | R4 | revised by 432 | R4: the legs that follow a pull, built at 0 |
| 410 | 12-06 | face skin | in force | The lines down from the mouth's corners taken out |
| 411 | 12-06 | face skin | in force | The lower face's red taken back (tint gain) |
| 412 | 12-06 | face shape | in force | The front of the cheeks filled by a 0.3 cm swell |
| 413 | 12-06 | hair, brows | in force | The sides' hair straight down, no fold over the ears |
| 414 | 12-06 | character | revised by 429 | The owner's fifteen answers on the head, 6 December |
| 415 | 12-06 | lids | revised by 422 | The upper lids' hood, the gentler of two trials |
| 416 | 12-06 | lids | in force | The lids' edges lower against the iris |
| 417 | 12-06 | lids | in force | The upper lids' edges rounded: the eye's corners down |
| 418 | 12-06 | look | in force | The eyes aimed by their pupils' own height |
| 419 | 12-06 | look | in force | The pupils' aim kept by the owner's yes |
| 420 | 12-06 | lids | revised by 424 | The shut lids meet evenly again; the rest left |
| 421 | 12-06 | lids | in force | The lids' corrective of decision 420 kept |
| 422 | 12-06 | lids | revised by 423 | The lid's hood ends at the eye's outer corner |
| 423 | 12-06 | face skin | in force | The relief map without the creases at the eyes' corners |
| 424 | 12-06 | lids | in force | The fold over the upper lids drawn as a thin line |
| 425 | 12-06 | hair, brows | revised by 427 | The top's hair thinner and lighter, a triangle tuft |
| 426 | 12-06 | lids | in force | The left upper lid's drawn fold moved lower |
| 427 | 12-06 | hair, brows | in force | The hair above the forehead begins lower: a veil |
| 428 | 12-06 | look | in force | The look: its order; the lids follow the eye |
| 429 | 12-06 | hair, brows | in force | The brows darker, warmer and fuller downward |
| 430 | 12-06 | face skin | in force | The look's steps 3 and 4 dropped; skin round eyes darker |
| 431 | 12-06 | look | in force | The lids' follow of the look kept |
| 432 | 12-06 | R4 | in force | R4's legs that follow a pull switched on by the owner's yes |
| 433 | 12-06 | tools, process | in force | The register aggregated: this digest |
| 434 | 12-07 | R4 | in force | The walk after a pull to the side turned to the hand |
| 435 | 12-07 | behaviour | revised by 437 | A cover that peeks at the player (life.cover_peek) |
| 436 | 12-07 | R4 | in force | The turned walk's clip fades over 0.5 s once let go (C25) |
| 437 | 12-07 | behaviour | in force | The cover's peek aimed at the player; the body at the chair looks at who pushed it |
| 438 | 12-07 | fall | one-off | The knockdown filmed with the step that fails and without, for question 7 |
| 439 | 12-07 | fall | one-off | The shove's elbows filmed at two reaches of the catch, for decision 179's remark |
| 440 | 12-07 | body | in force | The relaxed arms and neck held while the body reacts (tone.relaxed_calm_only) |
| 441 | 12-07 | legs | in force | A knee that folds under a kick from behind (reactions.knee_give_hip, knee_give_bend_deg) |
| 442 | 12-07 | R4 | in force | A hit during the pull walk: the walk goes on while the hand pulls |
| 443 | 12-07 | process | revised by 451 | Eight of the questions with nothing to see taken as recommended: C25 a limit of the suite, the pull table a gate; its item 16 revised by 451 |
| 444 | 12-07 | process | in force | Question 25: the documents' text brought to the decisions, no value changed |
| 445 | 12-07 | process | in force | Questions 2, 3, 4, 11, 12 and 13 taken as recommended: readings of his own later yeses, no value changed |
| 446 | 12-07 | body | in force | A placed arm's twist beyond its range held without a turn over (balance.arm_twist_hold; 3 for a body that lies or rises, offered with 447) |
| 447 | 12-07 | lying | in force | A deeper breath after the fall (behaviour.breath_effort_depth; offered at 2 with 446's way 3) |
| 448 | 12-07 | lying | in force | A body on its front turns its face to a side (life.prone_turn) |
| 449 | 12-07 | lying | in force | A body down on its front lets its shins down (life.prone_legs) |
| 450 | 12-07 | R4 | turned back by 455 | A hit of 20 N*s ends the pull walk as every lead (balance.pull_walk_hit_ends), after the owner's answer to question 5 |
| 451 | 12-07 | tools, process | in force | The owner's answers to the 26 questions of this page; the shortened "In short" |
| 452 | 12-07 | face shape | in force | The skin over the left lid's fold brought forward along 426's moved line (question 17's trial) |
| 453 | 12-07 | tools, process | in force | The drag scenarios' bound: 1.5 m by the wrists, 1.1 m by the ankles (question 16) |
| 454 | 12-07 | face skin | in force | The upper lids' clean zone read again from today's lids (question 18) |
| 455 | 12-07 | body, behaviour, lying, R4 | revised by 467 | The owner's answers to the night's page: 434 to 437, 439 to 441 and 446 to 449 on; 438 and 442 as they are; 450 turned back |
| 456 | 12-07 | character, process | in force | The "fictional character" line of 22 November stays as it is beside the likeness to his photos |
| 457 | 12-07 | criteria | in force | The six rows of the scorecard outside their limits taken into work, a part each |
| 458 | 12-07 | body, behaviour | in force | C41: a struck place of the head at the ear's height held with the elbow up and out; on |
| 459 | 12-07 | criteria, get-up | in force | C49: the limit the human 2.6 m/s at the 90th, a clip after a roll a start of its own; the arm under a rolling body to be brought out |
| 460 | 12-07 | get-up | in force | C49's trial, the arm freed before the clip, stays at 0; C49 again after C43, C48, C47, C29 |
| 461 | 12-07 | criteria, behaviour | in force | C43 judged by its human figures (trunk 3, groin 8.8, leg 5.3 cm; elbows 45); the leg's palm put off with C49 |
| 462 | 12-07 | criteria, falls | in force | C48 by the falls he took: both hands straight ahead, a hand first otherwise; two misses and an elbow put off |
| 463 | 12-07 | criteria | in force | C47 judged at 0.4 of the standing body's travel (the eye found 0.69 and 0.97 alike, 142) |
| 464 | 12-07 | criteria, grab | in force | C29 by the first foot off the floor (four frames), the calf left out, the median within 0.20 to 0.45 s, none after 0.8 |
| 465 | 12-07 | get-up | in force | C49: a roll waits up to 0.5 s for the trunk under 60 deg/s before its clip (getup.roll_still_*), on |
| 466 | 12-07 | fall | revised by 467 | The arm's reach in a fall: the catch aimed anew with the arm solved from the chest, at 0 until his yes |
| 467 | 12-07 | fall | in force | The new catch on: from the chest, ahead 1, lean 55, forward reach 0.75; four scenarios' bounds moved; two consequences to take apart |
| 468 | 12-07 | fall, get-up | in force | A falling body dragged along the floor lies down (fall.dragged_lies), on |
| 469 | 12-07 | criteria, behaviour | in force | C34's rising leg cover at 0.63 s for 0.6, after a fall that props on the chest-solved arm, taken as it is |
| 470 | 12-07 | behaviour | in force | C43's leg: a struck leg's place on its front at the middle (behaviour.cover_leg_across), on; C43 within |
| 471 | 12-07 | get-up | in force | C49: a get-up's clip slows in an attempt's first 2 s while the pelvis lags its tilt (getup.lag_pace), on; five rising scenarios retimed |
| 472 | 12-07 | criteria | one-off | C49 left out at 2.94 m/s for now; the rest of its fast starts read and written |
| 473 | 12-07 | behaviour | in force | A struggling limb's target no faster than 4 m/s (behaviour.struggle_target_mps), on: the thigh's 457 N*m jump when a grip of two goes; scenario struggle_one_grip_goes |
| 474 | 12-07 | criteria | in force | M4's held thing's blow judged by what the body does (no tunnelling, a hit from 5 m/s, the struck part moved more the faster the stick), not by the sum of the contacts; props[].met_* measured |
| 475 | 12-07 | reactions | in force | A sharp blow on the trunk felt by its speed: from 5 m/s the reactions read at least 45 N*s graded to 9 m/s (reactions.sharp_*), on; physics unchanged |
| 476 | 12-07 | process | one-off | The owner's delegation of nine hours from 22:17: decisions from data and the project's goals, a report in the morning |
| 477 | 12-07 | behaviour | in force | The belly hold's palms 12 cm up the trunk, on the belly and not the groin (behaviour.belly_hold_up_cm), on under the delegation; for his look |
| 478 | 12-08 | behaviour | in force | A body on its back lets a palm go from above its chest down onto its trunk first (behaviour.palm_lower_lying), on under the delegation; for his look |
| 479 | 12-08 | fall | in force | No fall's sign from a step about to land (fall.sign_step_support_s 0.05), on under the delegation; for his look |
| 480 | 12-08 | R4 | in force | A throw's early release of the pull walk: its drop and step built at 0, not offered (a slow throw fells the body) |
| 481 | 12-08 | R4 | in force | The lead yields to the hand the body has walked past (balance.pull_walk_held_yield 1), on under the delegation; for his look |
| 482 | 12-08 | behaviour | in force | A body face down that covers itself keeps its legs half down (behaviour.cover_prone_legs 0.5), on under the delegation; for his look |
| 483 | 12-08 | hands | revised by 495 | A stick held in the fist, its handle across the palm (effectors.hand.grab_handle_grip 1), by the owner's word, kept by his yes on the films |
| 484 | 12-08 | hands | in force | A stick taken in two hands: the second fist on its line where it closes; two arms' blows behind it; the hold's multiple stays 5; kept by his yes on the films |
| 485 | 12-08 | get-up | in force | A get-up's clip after a roll begins from the muscles' target, not the body's pose (getup.start_from_target 1); C25's jump at every roll's end gone |
| 486 | 12-08 | lying | in force | The arms of a body on its back let down at once by muscles of their own (life.supine_arms 1); 14 phase-timed scenarios rewritten; kept by his yes on the films |
| 487 | 12-08 | hands | one-off | The player's hands stay at 300 N (decision 46): C31 within, C32's throw gives steps and no fall |
| 488 | 12-08 | lying | one-off | The face on the floor for 3 s after a fall on the front kept (life.prone_turn_after_s, decision 455) |
| 489 | 12-08 | behaviour | one-off | A slap's threshold for the face's hold stays 10 N*s |
| 490 | 12-08 | R4 | one-off | Steps across each other after a hard shove left to R4 |
| 491 | 12-08 | get-up | in force | A turn onto the front that ends propped on its hand rises from the prop (getup.turn_prop_from_s 0.5); 5 phase-timed scenarios 1.8 s sooner; kept by his yes on the films |
| 492 | 12-08 | behaviour | in force | A struggling limb's target goes round its root, not across it (behaviour.struggle_target_arc 1): the thigh's 448 N*m jump of a mirrored drag gone; kept by his yes on the films |
| 493 | 12-08 | lying | in force | A cover that takes the arms of a body on its back comes in on the lying body's muscles (life.supine_arms_yield 1): C43 within; the step after a get-up is the regroup, left; kept by his yes |
| 494 | 12-08 | hands | in force | The player's hands a person's bare hands cut from the first MetaHuman (effectors.hand.mesh 2, mesh_wrist_back_cm 3.35); the two-hand chest scenario at 5 m/s; kept by his yes |
| 495 | 12-08 | hands | in force | A baseball bat (Specs/props); a fist that holds a handle tight with no skin in it, the thumb turned out before it wraps (grab_grip_fit 3); kept by his yes on the sheets |
| 496 | 12-08 | hands | revised by 536 | Throws by physics alone: a thing let go keeps what the hand gave it; ten prop_throw_* scenarios, the thrown thing measured; kept as it is by his yes on the film |
| 497 | 12-08 | hands | in force | A thing's own surface: its restitution and a turned thing's roll resistance (tools.props.surface 1); a bat bounces, rolls and rests; by his yes on the film |
| 498 | 12-08 | hands | in force | A thing taken again from the floor and caught in flight; a scenario's at_prop and turn_with_prop; four scenarios; kept as it is by his yes on the film |
| 499 | 12-08 | hands | revised by 536 | A thing turned with the wrist, by his choice of the turn; two scenarios, hands.csv's turn gaps; kept as it is by his yes on the film, a firmer wrist not chosen; the wrist firm on a thing of up to 2 kg by 536 |
| 500 | 12-08 | hands | in force | A thing passed from hand to hand; the second hand's line the way of its grip axis (effectors.hand.grab_line_sense 1), no end-for-end turn; switched on by his word on the pair |
| 501 | 12-08 | reactions | in force | A thrown thing hurts: a thing at the head felt as a sharp blow by its speed (reactions.sharp_head_thing_ns), the face hold bends the trunk (behaviour.face_hold_stoop); on under the delegation of 8 December; the knockdown by a hand's speed only built at 0; kept by his yes (502) |
| 502 | 12-08 | reactions | one-off | The owner keeps decision 501 as it is: the palm on the face and the trunk bent a little |
| 503 | 12-08 | reactions | in force | A thing that meets the shoulder glancing stays a light blow (no sharp blow there); the audit of thrown things goes on two hours |
| 504 | 12-08 | reactions | in force | A light thing (under 0.8 kg) fells neither the head nor a leg by its speed, only by its sum (reactions.fell_by_speed_min_kg); on under the delegation |
| 505 | 12-08 | behaviour | in force | The face hold's bend pulls a palm on the brow 1.8 cm off it (C41); behaviour.face_hold_stoop_neck built at 1; kept by his word (511) |
| 506 | 12-08 | reactions | in force | A light thing that brings more than 1.5 times its own momentum has a hand behind it and keeps the rules of speed (reactions.fell_by_speed_driven_share); on under the delegation |
| 507 | 12-08 | reactions | revised by 535 | A thing with weight that comes at a leg faster than 4 m/s is felt as a hit of up to 10 N*s (reactions.sharp_leg_thing_ns); on under the delegation; 20 by 535 |
| 508 | 12-08 | behaviour | one-off | The owner keeps 10 N*s for the face hold: a 5 kg box on the crown (8.2 N*s) is a flinch |
| 509 | 12-08 | tools | one-off | The owner keeps the walls' bounce as it is (the engine's default material) |
| 510 | 12-08 | tools | one-off | The owner keeps the bat's roll as it is (roll resistance 0.05 g) |
| 511 | 12-08 | behaviour | one-off | The owner keeps the face hold's bend as it is, the palm's middle 1.8 cm off the brow (C41 out there) |
| 512 | 12-08 | headset | in force | The headset's session in a room with a table and a chair and a bat standing in its corner to take (Tools/play_props.json, the session room); by his word; for his look in the headset |
| 513 | 12-08 | behaviour | one-off | The night's re-check on film pairs of 477, 478, 479, 481, 482, 504, 506 and 507: all kept |
| 514 | 12-08 | body | in force | R4's tone kit: the braced level stays at 0 (a fall beside a wall, a step to a palm on the jaw, C25 over its limit); the rest on since 455 |
| 515 | 12-08 | reactions | revised by 526 | A thrown thing on the trunk felt apart from a fist (reactions.sharp_trunk_thing_ns, the tag SandboxHeld): built, at 0; on at 20 by 526 |
| 516 | 12-08 | get-up | one-off | R7's first try: the carry's spring lowered measured and not taken (a pressed or held body no longer rises) |
| 517 | 12-09 | reactions | in force | A lying body struck on the chest or belly under the cover's line lays a hand on the place (life.hurt_trunk_lying): on, for his yes |
| 518 | 12-09 | perception | in force | An arm raised against a thing seen thrown at the head (perception.guard_things): built, at 0; the lying hand of 517 spares the arm it lies on and yields to get_up |
| 519 | 12-09 | reactions | in force | A free thing that comes at an arm faster than 4 m/s is felt as a hit of up to 10 N*s (reactions.sharp_arm_thing_ns): on, for his yes |
| 520 | 12-09 | reactions | in force | A light free thing that comes at the trunk fast is felt as up to 15 N*s, not the fist's 45 (reactions.sharp_trunk_light_ns): on, for his yes |
| 521 | 12-09 | hands | revised by 536 | A held bat swung in under 0.3 s trails the hand and may miss; the hand's spin target (effectors.hand.spin_target) built, at 0; put to him for the headset; on by 536 |
| 522 | 12-09 | balance | in force | A led body whose leg runs into a heavy thing lying in its way is tripped: the lead dropped, its step not finished (balance.lead_trip_ns 12); a light thing is kicked aside |
| 523 | 12-09 | balance | one-off | A led body stopped by the static world in its way (a table, a chair) measured and not taken: more falls, none fewer |
| 524 | 12-09 | get-up | in force | A body nearly flat on its back turns over the clear side when something lies beside the side it would turn over (getup.turn_away 1) |
| 525 | 12-09 | reactions | in force | A thing thrown that strikes an upright body lightly (1.5 N*s, coming at 2 m/s or more) is looked at as a blow is (behaviour.look_thing_ns 1.5) |
| 526 | 12-09 | reactions | in force | A thrown thing on the trunk felt apart from a fist, on at 20: a body getting up is not laid flat by a thrown bat, a lying one lays a hand on its chest (with 517) |
| 527 | 12-09 | get-up | in force | The clear side a body on its back turns over is clear of the player's own body as well (getup.turn_away also looks at the player's own body, PlayerBody) |
| 533 | 12-09 | reactions | in force | A body that lies on its back looks at a leg or a foot a thing with weight struck from above, as an upright one does (behaviour.look_lying_struck 1) |
| 534 | 12-09 | process | one-off | The owner's sixteen answers to the night of 8 to 9 December: 517 to 533 kept; 521 and the slow lean after the headset; the movable chair and the hand to a pressed head after the session |
| 535 | 12-09 | reactions | in force | A thing at a leg felt as up to 20 N*s, as the head and the trunk (reactions.sharp_leg_thing_ns 20), by his word |
| 536 | 12-09 | hands | in force | A held thing of up to 2 kg turned by a wrist as firm as its inertia about the hand asks (35 rad/s, cap 150 N*m), the spin target on: a fast bat follows the controller and strikes harder than a kick, by his word after the session |
| 540 | 12-09 | fall | in force | A knockdown by a blow at the face from ahead throws the head back (the neck let go 0.3 s) and falls over backward with the knees a little bent and the elbows by 60 (fall.knockout_back 1, poses.fall_knockout); on by his yes; the face held after it |
| 532 | 12-09 | reactions | in force | A foot struck from above by a thing with weight is pulled out from under it, 20 cm away, the other foot closing the stance (life.pull_foot_out_cm 20) |
| 531 | 12-09 | reactions | turned back | A hand brought to the head a hand presses down: a wide swing before the face and a fall in one press of four; not taken |
| 530 | 12-09 | reactions | in force | A blow more down than across on a leg or a foot from a thing with weight that no hand holds (a thing let fall on it) is looked at where it struck (behaviour.look_down_struck 1) |
| 529 | 12-09 | falls | turned back | Both palms on a wall or the player a staggering body goes into: too late at 3 to 8 m/s, a harder head at the wall; not taken |
| 528 | 12-09 | falls | turned back | The fall's sweep seeing the player's body as a wall: no run moved (the fall is sensed too late); the arms of a staggering body against a wall or a person put to the owner |
| 537 | 12-09 | headset | in force | The character's two textures at 8192 capped at 4096 (Config/DefaultDeviceProfiles.ini) |
| 538 | 12-09 | headset | in force | The lenses' mask taken from SteamVR by a layer of our own between it and the engine (Source/SandboxXR); not yet seen in the headset |
| 539 | 12-09 | headset | in force | The headset's resolution is SteamVR's |
| 541 | 12-09 | tools, process | in force | The architecture audit's plan first (docs/architecture-audit.md), R4 paused |
| 542 | 12-09 | tools, process | in force | Stage D of the audit's plan: its main part with stages A and B |
| 543 | 12-09 | tools, process | in force | The gate on every commit, run by a task of Windows's scheduler (Tools/gate.ps1) |
| 544 | 12-09 | tools, process | revised by 546 | AQ-6 taken without its 30%; the header edit's build to stage B |
| 545 | 12-09 | process | one-off | The owner's delegation of 9 December, 21:49: ten hours on stage B |
| 546 | 12-10 | tools, process | revised by 548 | AQ-11 closed at its behaviours; the controller's 2,000 lines and the header edit's 30% on to AQ-12 and AQ-13 |
| 547 | 12-10 | process | in force | The owner's delegation of 10 December, 09:07, extended with no end: the rest of stage D, stage C not touched |
| 548 | 12-10 | tools, process | revised by 571 | AQ-12 closed at its funnel; the claims as the limbs' one writer go to stage C |
| 549 | 12-10 | tools, process | in force | AQ-24's typed tuning as a table of declarations |
| 550 | 12-10 | tools, process | in force | AQ-25's character manifests, written by a tool of their own; the default one a name over another |
| 551 | 12-10 | tools, process | revised by 558 | AQ-15 waits for the second session's files; its Shipping build measured |
| 552 | 12-10 | tools, process | revised by 584 | AQ-27: the switches the owner turned back gone with their code; the switches at 0 listed |
| 553 | 12-10 | tools, process | in force | AQ-32: what could not run, gone; the Python pinned; the stand's traces held |
| 554 | 12-10 | tools, process | in force | AQ-26: no scenario repeats the files; a pose names only the joints it turns |
| 555 | 12-10 | tools, process | revised by 572 | AQ-30: the tools' helpers a module with strict mode; the pool's corrupt file an error |
| 556 | 12-10 | tools, process | in force | AQ-31: CLAUDE.md a page of 130 lines, November's measurements in docs/history, this page held to the register by a check, the steps after a face build one script |
| 557 | 12-10 | tools, process | in force | AQ-33: the five tables of runs from one builder, each tool a spec of its axes and its rules |
| 558 | 12-10 | tools, process | in force | AQ-15: the modules by what they are; a Shipping game without the harness starts the session (Tools/ship-check.ps1) |
| 559 | 12-10 | process | in force | The owner's delegation of 10 December, about 14:15: stage C without him and the headset, decisions from the data |
| 560 | 12-10 | tools, process | in force | AQ-19: the solver's wait in a session behind tools.headset.solver_in_step (1 in the files); a recording always waits |
| 561 | 12-10 | tools, process | in force | AQ-21: the face's rig and bones on the animation's threads, at the mesh's level of detail; a face long undrawn not worked out |
| 562 | 12-10 | tools, process | in force | AQ-23: a cooked Development game held to the editor weekly, by a nudge's yardstick; the clips not converted |
| 563 | 12-10 | tools, process | revised by 582 | AQ-20: the tick split around the mesh's animation behind solver.decide_before_pose, at 0 until the owner's yes |
| 564 | 12-10 | tools, process | revised by 569 | AQ-22: the hand as one body of two shapes behind effectors.hand.one_body, at 0 until the owner's yes |
| 565 | 12-10 | tools, process | revised by 567 | AQ-17: the world's time with the clock in a headset behind tools.headset.real_time_step, at 0 until the owner's session |
| 566 | 12-10 | tools, process | revised by 568 | AQ-18: the controllers as OpenXR actions behind tools.headset.xr_actions, at 0 until the owner's session |
| 567 | 12-10 | tools, process | in force | AQ-17 on (tools.headset.real_time_step 1), AQ-19's wait kept at 1, by the owner's session in the headset |
| 568 | 12-10 | tools, process | in force | AQ-18 on (tools.headset.xr_actions 1) by the owner's session in the headset |
| 569 | 12-10 | tools, process | in force | AQ-22 on (effectors.hand.one_body 1) by the owner's yes to its film; the lying hand's gate takes a rounding; walk_slow_slap asks no end state |
| 570 | 12-10 | tools, process | revised by 582 | AQ-20 stays at 0: no common cause between the tick's halves; 13 behaviours lost at 1 go to a part of its own |
| 571 | 12-10 | tools, process | revised by 578 | AQ-12: the claims as the limbs' one writer behind behaviour.limbs_by_claims, at 0 until the owner's yes |
| 572 | 12-10 | tools, process | in force | AQ-30's second step: the pool the one way headless jobs run, a call's or a set's own when none runs; the check set's queue gone |
| 573 | 12-10 | balance, R4 | revised by 575 | R4's step bound at 80 N*s: two values at 0 (the allowance after a caught step, the regrouping share after one); the set of three waits for the owner's film |
| 574 | 12-10 | limbs, AQ-12, review | in force | The night's review: every writer heeds the claims' refusal before it sets a limb up (`MayWriteLimb`); R4's caught step stays judged on the planned support |
| 575 | 12-11 | balance, R4 | revised by 576 | R4's set of four: the regrouping share only after a needed step that caught the body within 6 cm of the support's edge; the suite whole, the film made again |
| 576 | 12-11 | balance, R4 | revised by 577 | R4's set of five: a regrouping foot hanging at the end of its swing set down once a step is needed; the kick table as the files, the film stands |
| 577 | 12-11 | balance, R4 | in force | R4's set of five on in the files by the owner's yes: no worse, maybe a little better, far from natural by his word; baseline rev579 |
| 578 | 12-11 | limbs, AQ-12 | in force | AQ-12 on (behaviour.limbs_by_claims 1) by the owner's yes to its film |
| 579 | 12-11 | tools, process | revised by 582 | AQ-20 a part of its own by the owner's yes; solver.decide_before_pose stays 0 until it refits the lost behaviours with films |
| 580 | 12-11 | headset | in force | DLSS installed behind its switch (0), the cooked game and Insights for the headset's runs, dynamic resolution's largest size; nothing in HeadsetCVars before his yes |
| 581 | 12-11 | headset | in force | DLSS preset E at 77% on for every run in the headset by the owner's yes in it: 90 frames a second at SteamVR's 120% |
| 582 | 12-11 | body, balance | in force | AQ-20 on with its refit by the owner's «Включай»: the pose in its own frame and seven values; 14 checks set to 1's figures; C43 out, open; baseline rev582 |
| 583 | 12-11 | tools, process | in force | The second audit's point 9: the controller in eleven parts, 1,884 lines; three precompiled headers; a header edit's build 35% shorter; no hash moved |
| 584 | 12-11 | tools, process | in force | The audit's open ends by the owner's seven answers: 20 switches at 0 go with their code, R3's three fall poses to him on films, R4's twelve to R4, perception to the headset session; point 8 and the tuning header measured first; AQ-7's rest made, AQ-5/15/26's closed |
| 585 | 12-11 | falls, balance | in force | The owner on four films: fall.sit and fall.curl deleted; fall.blend to be on, a part; the matrix's push that falls since 582 to be mended, a part |
| 586 | 12-11 | falls | in force | fall.blend on by the owner's yes to its films: 0.75, read at 0.6 s, arms let go when held, caught or down, all at the trunk's touch; not in a knockdown by the head nor a fall backward; C18 out by 0.03 s |
| 587 | 12-11 | balance, falls | in force | A body spawned turned faces where it was spawned: the support's frame carries its turn at the start (it took +y); no unturned body's hash moved |
| 588 | 12-11 | limbs, behaviour | in force | The arm's way to the head while lying chosen by the elbow's height past the 151-degree mark (`balance.arm_blend_by_lift`), built at 0; waits for the owner's film |
| 589 | 12-11 | behaviour, C18 | in force | The breath begun once the lying body is still 0.5 s by distance (`behaviour.breath_still_s`), built at 0; C18 in at 0.5; waits for the owner's film |
| 590 | 12-11 | balance, R4 | in force | R4's way 2 for a push through the pull walk's clips built at 0 (`balance.push_walk`); not to be switched on: a walk's start breaks decision 96's one step; needs clips of a step that catches a shove |
| 591 | 12-12 | balance, get-up | in force | The floor last stood on taken from an upright body's feet only (`balance.support_height_upright`), built at 0 waiting for the owner's film: C19's share given up 6.7% for 12%, within its 10%; the body at the chair stands |
| 592 | 12-12 | balance, R4, AQ-27 | in force | The yield of a lead to a hit, on since decision 266, loses its switch and 0 branch with the night's change of its code (AQ-27): a hit always takes a lead; every hash as `rev587` |
| 596 | 12-12 | owner, falls, behaviour | in force | The five Morphix films: legs knocked from under (`reactions.knee_fell_pose`) and both hands before the face against a thing (`perception.guard_graded_things`) on; the kneel and the writhe stay at 0 by their figures; baseline `rev596` |
| 595 | 12-12 | owner, limbs, behaviour, balance, AQ-32 | in force | The owner's nine answers of 12 December morning: 588, 589 and 591 on in the files (baseline `rev595`); 590 stays at 0; FR-63's get-up at furniture by the hands, built anew; the five Morphix motions merged at 0; the gate cleans `Saved` older than 24 h, AQ-32's limit 80 GB; Saved\Tools' head and outfit folders deleted; the headset later |
| 594 | 12-12 | tuning, AQ-24 | in force | Every declared value in `Config/Tuning/VALUES.md`, made by `Tools/python/tuning_values.py` from the declarations, the files and the fields' comments; held by `check-links` |
| 593 | 12-12 | limbs, AQ-20, AQ-27 | in force | The arm's way by the shoulder's reference (on since decision 582) loses its switch and 0 branch with the night's change of its code (AQ-27); every hash as `rev587` |
| T1 | 11-25 | tools, process | turned back by 8 | Where the natural-body track sits in the order of work |
| T2 | 11-25 | criteria | revised by 104 | Who sets the figures of the criteria, and when |
| T3 | 11-26 | body | revised by 126 | A person's delays against the push matrix's table |
| T4 | 11-26 | body | in force | Whether a dazed body may take two steps |
| T5 | 11-26 | body | revised by 88 | The head as a body of its own, and the toes |
| T6 | 11-25 | look | revised by 326 | Eyes and blinking brought forward from M5 |
| T7 | 11-26 | criteria | in force | The 40 J a falling body's own muscles may add |
| T8 | 11-25 | criteria | in force | Which of the sample's clips make the pose database |
| T9 | 11-25 | tools, process | in force | A video file of a motion for the owner's review |
| T10 | 11-26 | fall, get-up | in force | Clips the sample lacks: written as poses, or a clip pack |
| T11 | 11-25 | criteria | in force | C14 counts only a hand that lands ahead of the chest |
| T12 | 11-25 | criteria | in force | C15 counts a head that strikes at 0.5 m/s or more |
| T13 | 11-25 | body | in force | The jumps at a step's lift repaired first in N2 |
| T14 | 11-25 | fall, get-up | turned back by 22 | The clip's first pose taken whole as a get-up begins |
| T15 | 11-25 | criteria | in force | C25's limit: no command jump above the baseline's 439 N·m |

<!-- AQ-27 (10 December 2026): the switches the owner turned back went with their code; their names stay in the record. -->
<!-- removed: fall.aim fall.reach_* fall.arm_reach_* fall.arm_yield_* fall.hand_height_cm fall.way_follow_s fall.catch_back balance.clip_stumble* run_push_back_stumbles run_stumble_* -->

<!-- AQ-27 by decision 584 (11 December 2026): twenty switches at 0 went with their code; their names stay in the record. -->
<!-- removed: life.head_level* life.arm_swing* perception.guard_both perception.guard_near_cm perception.guard_spread_cm perception.guard_up_cm perception.guard_palm_share balance.asked_step_carry balance.asked_step_stance_follow balance.pull_walk_hit_ends balance.glide_loaded_soles balance.lift_by_com balance.lift_com_inside_cm getup.over_surface balance.chosen_step_brake balance.chosen_step_hold balance.chosen_step_hold_back_s balance.ankle_as_torque balance.settle_smooth fall.catch_let_go_at_trunk fall.catch_surface fall.catch_surface_over_floor_cm reactions.lying_flinch reactions.rising_flinch balance.capture_spin_flip behaviour.palm_in_chest fall.catch_hold_fixed reactions.knockdown_head_speed_hands_only guard_both_* getup_on_table_stands getup_over_table_stands getup_one_foot_stands lying_flinch_head_side lying_flinch_not_without_switch -->

<!-- Decision 585 (11 December 2026): the fall's sit switch and the curl went with their code; their names stay in the record. -->
<!-- removed: balance.clip_lead_yield balance.arm_blend_by_reference -->

<!-- removed: fall.sit fall.curl fall.curl_below_s fall.curl_from_ns poses.fall_curl poses.fall_curl.* control.fall_run.curled -->
