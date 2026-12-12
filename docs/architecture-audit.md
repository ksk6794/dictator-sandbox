# The architecture audit: requirements AQ-1 to AQ-33

Written on 9 December 2026, on the owner's request (in Russian: "As an expert in Unreal Engine, audit the project's architecture.
Set out modern criteria of quality and of a well-built project and check the project against them. Is everything done optimally
and efficiently? Is there needless complication, over-engineering or needless computation? Do not hold to today's decisions and
implementation; you may propose a deep refactoring. Do not change code, only audit", then "Write a PRD for the fixes"). The audit
read the code of commit `0584229` in four parts: the body; the scenarios and the session; the hands, the core, the XR layer and
the editor; the tools, the tests and the documents. Its key claims were checked against the code a second time. Nothing was built
or run for it: every cost below that is not a line of code is an estimate, and the first requirement is to measure it.

**State of this work:** proposed on 9 December 2026. By the owner's answer to Q1 the same day (decision 541),
R4 is paused and stages A and B run first, one after the other; by his answer to Q3 (decision 542) AQ-28 and AQ-29 come with
stage A, AQ-24 and AQ-25 before B ends, the rest of stage D after B; Q4 and Q5 answered later (section 11). **What each step stands at today is in [`docs/PRD.md`, Status](PRD.md#status); the account below is the record of the days they were built.** **AQ-1 is built**
(9 December, no hash moved: `suite.ps1 -Baseline aq1_before`, `bench.ps1 -Hashes -Against aq1_before`): `SANDBOX_SCOPE` and
`FSandboxTiming` (`Source/SandboxCore/Public/SandboxTiming.h`), each run's `game_ms`, the suite's `[fig ]` lines, the game thread in
`Tools\frame-budget.ps1`, and `Tools\profile.ps1`; the figures before every saving are in
[`docs/testing.md`, "AQ-1"](testing.md#aq-1-the-game-thread-measured-9-december-2026). Its names: a run's `game_ms.<part>.mean` and the
like (`body_tick`, `body_hit`, `body_enter_state`, `body_push_tuning`, `body_controls`, `face`, `hands`, `hand_wrap`,
`runner_sample`, `natural_pressure`), and the suite's `body_tick_ms_mean` and `body_tick_ms_max`. **Found by it** and not in
section 3: a body's first get-up builds the motion library in that frame (`BuildMotionLibrary`, 177 to 185 ms; the suite's
longest frame of the body's tick, 256 ms, is that), and `UpdateRoll` or `StartGetUp` pays it; it belongs with AQ-2, made once at
`Start`. Found as well: the bench could not hold the session's tools since audit 10, each session taking the next seed of a
counter; it now gives each seed 1, and `aq1_after2` was the bench the next steps of stage A were held to (from AQ-28 on, `aq28`; kept today `aq28` and `w8_bench`). **AQ-28 is built** (9 December, decision 543:
the task of Windows's scheduler the owner chose): `Tools\gate.ps1` checks HEAD when the machine is quiet, the build, the unit
tests, the smoke tier and the documents, and each night the check set; its verdicts are in `Saved\Gate`, and every session reads
`Tools\gate.ps1 -Status` first; the suite's baseline of a named revision is committed small, `Baselines\aq1.json` (and since
11 December every baseline a decision names, packed from `Saved\Baselines` by `-Pack`)
(`Tools\baseline.ps1 -Save <name> -Commit`), and `-Compare` reads it with no folder of it on the disk. Its acceptance's week of
verdicts runs from 9 December. **AQ-29 is built** (9 December): `Tools\baseline.ps1 -Compare` names the outcomes that changed beyond
their tolerances first (`Tools\outcome_tolerances.json`), then the hashes, with `-With` and `-Moves`; the 1.5 ms limit of the
physics step is the bench's; on the last ten changes that moved hashes, 448 moved scenarios came to 15 outcomes, two of them not in
their reports ([`docs/testing.md`, "AQ-29"](testing.md#aq-29-outcomes-before-hashes-9-december-2026)). **AQ-2 is built** (9 December): the bones' facts made once at `Start` and the get-up's clips read once a process; no hash
moved, the first get-up's frame 175 to 227 ms down to 9 to 12 ([`docs/testing.md`, "AQ-2"](testing.md#aq-2-what-the-tick-asks-of-a-bones-name-and-the-get-ups-clips-made-once-9-december-2026)). **AQ-3 is built** (9 December): each state's tuning kept until the store's revision moves, made from the values without a
state with its own laid over by place; no hash moved, `EnterState` 0.05 ms for 2.56 ([`docs/testing.md`, "AQ-3"](testing.md#aq-3-the-tuning-of-each-state-kept-not-read-again-9-december-2026)). **AQ-4 is built** (9 December): a muscle's or the assist's control is handed its values only when they changed, 78% fewer
calls over the suite, no hash moved; the test of a tick that hands nothing is `stand_npc`'s check of `control.push` in the smoke
tier, not a unit test ([`docs/testing.md`, "AQ-4"](testing.md#aq-4-the-muscles-controls-handed-only-what-changed-9-december-2026)). **AQ-5 is built** (9 December): nine
trackers, `Finish` 211 lines in parts, events by kind, one `FeedBody` for the run and the session, 33 old keys of `expect` read as
measures; no hash moved and every metric file the same key for key; left, with the reason, 46 expectations checked by hand and the
series in `SampleFrame` ([`docs/testing.md`, "AQ-5"](testing.md#aq-5-the-runner-as-trackers-9-december-2026)). **AQ-6 is built** (9 December, decision 544):
the controller's views apart, headers that only read them declare it, the body's feed apart from the scene's building, RigLogic
private; no hash moved; its 30% not reached (26.6 s to 26.9 s: four compiles at a time on this machine, and two files of 11 to
12 s that every edit of the header compiles), taken to AQ-11 by the owner ([`docs/testing.md`, "AQ-6"](testing.md#aq-6-headers-and-dependencies-9-december-2026)). **AQ-7 is
built** (9 December): seven steps, no hash moved in any tool; left, the face's two items, in a file the other session has open
([`docs/testing.md`, "AQ-7"](testing.md#aq-7-the-small-things-9-december-2026)). **AQ-8 is built** (9 December): the floor's
pressure added by the physics thread into a buffer of its own, every metric the same to the bit
([`docs/testing.md`, "AQ-8"](testing.md#aq-8-the-physics-threads-measurements-apart-9-december-2026)). **Stage A is done.** Stage B
(decision 545): **AQ-9 is built** (9 December): what the tick reads of the bodies and its senses sampled once into a frame, no hash
moved ([`docs/testing.md`, "AQ-9"](testing.md#aq-9-what-the-body-senses-once-a-tick-9-december-2026)); **AQ-10 is built** (9
December): the states as a table with its conditions as pure functions and `EnterState` as steps that hear the transition, no
hash moved, three unit tests ([`docs/testing.md`, "AQ-10"](testing.md#aq-10-the-states-as-a-table-9-december-2026)); **AQ-11 is built** (10 December, decision 546): 31 behaviours moved in 28 steps, no hash moved in any, none reads another's member; the controller's `.cpp` 19,067 lines to 10,171, not the 2,000 asked, and the header edit's build 27.0 s for 26.9, both carried to AQ-12 and AQ-13, and each behaviour's tests to AQ-14 ([`docs/testing.md`, "AQ-11"](testing.md#aq-11-behaviours-as-objects-9-to-10-december-2026)); **AQ-12 is built in part** (10 December): the gaze decided by one arbiter with a unit test of every pair, the strength as the behaviours' layers, every limb target through one funnel (no limb given targets by two users in one tick anywhere in the suite), the pose's blend with its ask; no hash moved; **AQ-12 is closed at that** (decision 548): the claims as the one writer of the limbs were measured, 326 scenarios of 444 with a write the arbiter as asked today would not give and 38 with another user holding the limb, and go to stage C with the controller's 2,000 lines and the header's 30% ([`docs/testing.md`, "AQ-12"](testing.md#aq-12-the-arbiters-in-part-10-december-2026)); **AQ-14 is built** (10 December): every behaviour's decision a pure function under a unit test, 26 tests in twenty steps, 123 unit tests in 1.6 s; no hash moved ([`docs/testing.md`, "AQ-14"](testing.md#aq-14-unit-tests-for-the-decisions-10-december-2026)); **AQ-16 is built** (10 December): the hand's grip, `FSandboxHandGrip`, and its visible fingers, `FSandboxHandVisual`, apart from the physics hand, 2,323 lines to 1,403; no hash moved; the wrap's search kept as it runs ([`docs/testing.md`, "AQ-16"](testing.md#aq-16-the-hand-split-10-december-2026)); **AQ-13 is built** (10 December): the counters, the events and the logs' limit as `FSandboxBodyTelemetry`, what decides read from the behaviours' own state and not from the views, and the runner's subscription (`SubscribeTelemetry`): with nobody subscribed, as in a session, nothing that grows with time beyond the rings and no work done only to measure; the records made once an event stay; no hash moved ([`docs/testing.md`, "AQ-13"](testing.md#aq-13-telemetry-apart-10-december-2026)). **AQ-24 is built** (10 December): the tuning of the player's side and of the body as tables of declarations, a line a value with its name, field and range, from which the visit and the range checks are both made (decision 549: metadata of `UPROPERTY` is the editor's only); 1,128 of the 1,155 `Visitor` lines (the rest in the lambdas of the body's groups) and 1,110 range checks gone, the same verdict for every value at 23 probes, no hash moved ([`docs/testing.md`, "AQ-24"](testing.md#aq-24-typed-tuning-as-tables-of-declarations-10-december-2026)). **AQ-25 is built** (10 December): a scenario's body names its character, `"character": "default"`, a manifest of `Specs/characters` written by `Tools\character-manifest.ps1`; 443 scenarios migrated in one commit; `SANDBOX_NPC` swaps the manifest and the regular expressions of `Tools/common.ps1` are gone (decision 550); no hash moved, with the default character and with `SANDBOX_NPC=SandboxNPC70` ([`docs/testing.md`, "AQ-25"](testing.md#aq-25-the-character-as-a-manifest-10-december-2026)). **AQ-15 is built** (10 December, decision 558, on the owner's word that ended decision 551's wait): `SandboxCharacter`, `SandboxSession`, `SandboxMeasure` and `SandboxHarness` in six steps with no hash moved, the command bus in `SandboxCore`, and a Shipping game without the harness or the measures that starts the session's scene from cooked content, 15 of 15 of its self-test (`Tools\ship-check.ps1`); the character's spec apart from the scenario's and the demos in the harness not made ([`docs/testing.md`, "AQ-15"](testing.md#aq-15-modules-by-what-they-are-built-10-december-2026)). **Stage B is done.** **AQ-27's first pass is built** (10 December): the stumbles at a run, `fall.aim` and `fall.catch_back` gone with their code, no hash moved; the 39 other switches at 0 listed for the owner by date (decision 552; [`docs/testing.md`, "AQ-27"](testing.md#aq-27-the-life-of-a-switch-first-pass-10-december-2026)). **AQ-32 built** (10 December): the scripts and the head's steps that needed the delivery gone, the Python pinned and checked by the gate, the stand's traces only where it reads them (decision 553; [`docs/testing.md`, "AQ-32"](testing.md#aq-32-what-cannot-run-gone-the-python-pinned-saved-held-10-december-2026)); `Saved` under 30 GB over a week not met: 79.6 GB after cleaning on 11 December, not reachable while the gate keeps 72 hours ([`docs/testing.md`, "AQ-32's rest"](testing.md#aq-32s-rest-what-saved-holds-11-december-2026)). **AQ-26 built** (10 December): no scenario's `Sandbox.Tune` repeats the files, checked by the gate; `poses.json` sparse; variants in one file put off (decision 554; [`docs/testing.md`, "AQ-26"](testing.md#aq-26-scenarios-without-repetition-10-december-2026)). **AQ-30 built** (10 December): the helpers a module of seven parts with strict mode, `common.ps1` 7 lines, the pool's corrupt file an error; the pool as the only way put off (decision 555; [`docs/testing.md`, "AQ-30"](testing.md#aq-30-the-helpers-as-a-module-10-december-2026)), and built in the night: the pool the one way headless jobs run, a call's or a set's own when none runs, the check set's queue gone, every tool's hashes the same (decision 572; [`docs/testing.md`, "AQ-30, the second step"](testing.md#aq-30-the-second-step-the-pool-the-one-way-headless-jobs-run-10-to-11-december-2026-the-night-decision-572)). **AQ-31 built** (10 December): `CLAUDE.md` 130 lines and 13 KB, November's measurements in `docs/history`, the decisions' page held to the register by the documents' check, `Tools\face-rebuild.ps1` and `Tools\after-change.ps1`; the page not generated (decision 556; [`docs/testing.md`, "AQ-31"](testing.md#aq-31-documents-that-point-at-checks-10-december-2026)). **AQ-33 built** (10 December): the five tables of runs from one builder, `Tools\SandboxTools\Matrix.ps1`, each tool its axes and its rules; every run the same (decision 557; [`docs/testing.md`, "AQ-33"](testing.md#aq-33-the-tables-of-runs-from-one-builder-10-december-2026)). **Stage C** runs under the owner's delegation of 10 December afternoon, the part that needs neither him nor the headset, what moves a hash behind a switch at 0 until his yes (decision 559): **AQ-19 is built** (10 December, decision 560): the solver's wait put on a world once, its handle kept and taken off with the world, and in a session behind `tools.headset.solver_in_step`, 1 in the files until his yes in the headset, a session at 0 waiting from the frame a recording begins; no hash moved; the wait 0.04 ms a frame on the desktop ([`docs/testing.md`, "AQ-19"](testing.md#aq-19-the-solvers-wait-where-it-is-needed-10-december-2026)); **AQ-21 is built** (10 December, decision 561): the face's RigLogic and bones worked out in its animation's proxy, on the animation's threads, its level of detail the mesh's, a face undrawn for 0.5 s not worked out, its arrays kept; the face's probe the same to the byte at 450 frames, its films within two runs' spread, its game-thread time 0.10 to 0.007 ms ([`docs/testing.md`, "AQ-21"](testing.md#aq-21-the-face-on-the-animations-threads-10-december-2026)); **AQ-23 is built** (10 December, decision 562): `Tools\pack-check.ps1`, a cooked Development game on the smoke tier beside the editor, on the gate's Sunday night; every hash differs (the clips' compressed keys, 0.003 degrees as a rule, and the masses' last bit), the game repeats itself, and its outcomes move as a 0.001 cm nudge's do in the editor, which the check holds it to; the clips not converted ([`docs/testing.md`, "AQ-23"](testing.md#aq-23-a-packaged-build-held-to-the-editors-10-december-2026)); **AQ-20 is built behind its switch** (10 December, decision 563): a pose reaches the solver a frame late, measured by `pose_frame_lag`; `solver.decide_before_pose` splits the tick around the mesh's animation and the pose arrives in its own frame; 0 in the files, no hash moved; at 1, 20 scenarios fail and C25's limit, outcomes moved in 81 scenarios against a nudge's 32, the scorecard one criterion better; the film of two halves waits for the owner ([`docs/testing.md`, "AQ-20"](testing.md#aq-20-the-muscles-on-the-frames-decision-10-december-2026)). **AQ-22 is built behind its switch** (10 December, decision 564): `effectors.hand.one_body` makes the open and the closed hand two shapes of one body with one spring never let go; 0 in the files, no hash moved; at 1 hashes move in the scenarios with hands only, 2 of 440 fail, outcomes moved in 13 against a nudge's 32, the pull table 93 of 93, the swing lag and the sweep table the same; the film of a slap and a grab waits for the owner ([`docs/testing.md`, "AQ-22"](testing.md#aq-22-one-hand-two-shapes-10-december-2026)). **AQ-17 and AQ-18 are built behind their switches** (10 December, decisions 565 and 566): `tools.headset.real_time_step` makes a frame 1 or 2 steps by the clock in a headset, the steps written into the recording and replayed; `tools.headset.xr_actions` reads the controllers as actions handed to OpenXR, the made-up headset feeding the same; 0 in the files, no hash moved; without the headset the made-up one's walk at 1 replays with 19 of 19 comparisons holding, the pelvis 0.000 cm off; the acceptance of both, and of AQ-19, is the owner's session in the headset ([`docs/testing.md`, "AQ-17 and AQ-18"](testing.md#aq-17-and-aq-18-real-time-and-the-controllers-actions-built-for-the-headset-10-december-2026)). Stage C is built: what is left of it is the owner's (the films of AQ-20 and AQ-22, the session in the headset). **The owner's session in the headset** (10 December, evening, decisions 567 and 568): AQ-17 kept the world within 0.06% of the clock over 78 s at SteamVR's 120% and AQ-18's actions all arrived: both on in the files; AQ-19's wait costs under 0.1 ms a frame and stays on. The owner said yes to the films of AQ-20 and AQ-22 too. AQ-22 is on (decision 569). AQ-20 at 1 fails 18 scenarios in every nudge of the yardstick and C25's limit: the behaviours were fitted to the frame's lag, and putting them right is a night's work, by the owner's choice of that evening (`docs/testing.md`, "AQ-20 at 1 on top of AQ-22"). **AQ-20 stays at 0** (the night of 10 December, decision 570): between the tick's halves the arms are handed the same pose, strength and weight and the decisions read the same bodies; what fails at 1 is eight mechanisms' trajectories with no cause in common, and mending them one by one would be fitting; a part of its own would refit them with films (`docs/testing.md`, "AQ-20 at 1: the night's search for a common cause"). **AQ-12's claims are built behind their switch** (the same night, decision 571): every hand's and foot's target written by its user through the claims, `behaviour.limbs_by_claims` 0 in the files with no hash moved; at 1 one scenario of 440 moves; the film `Saved\Films\aq12_pair` waits for the owner (`docs/testing.md`, "AQ-12: the claims as the limbs' one writer, behind a switch"). **The controller's 2,000 lines and the header edit's 30%** that AQ-11 and AQ-12 carried on (decisions 546 and 548) are met by the second audit's point 9 (11 December, decision 583): the controller in eleven parts, its `.cpp` 1,884 lines (1,846 on 12 December), and three precompiled headers of the engine's, a header edit's build 17.6 s for 26.9; no hash moved ([`docs/testing.md`, "The controller's split"](testing.md#the-controllers-split-the-second-audits-point-9-11-december-2026)). **AQ-12's claims are on** (11 December, decision 578, the owner's yes to `aq12_pair`) and **AQ-20 is on** with its refit as a part (decision 582, the owner's «Включай» on its films; baseline `rev582`). **The open ends closed by the owner's seven answers** (11 December, decision 584): AQ-27 done, the twenty switches at 0 of his groups 1 and 2 gone with their code, R3's three fall poses put to him on films (decision 585: two deleted, the blend on by decision 586), R4's switches left to R4 and the perception's to one session in the headset; AQ-7's rest built (the face's records bounded at 512; its rig's instance was AQ-21's); AQ-5, AQ-15 and AQ-26's remnants closed as they are; the first report's point 8 measured and closed, and the tuning header not split ([`docs/testing.md`, "Decision 584's measurements"](testing.md#decision-584s-measurements-the-cooked-games-memory-the-tuning-headers-build-aq-7s-rest-11-december-2026)). **The plan is built but for** AQ-32's acceptance (`Saved` 79.6 GB after a day's cleaning, not reachable while the gate kept 72 hours; the limit 80 GB and the cleaning 24 hours since decision 595; [`docs/testing.md`, "AQ-32's rest"](testing.md#aq-32s-rest-what-saved-holds-11-december-2026)) and AQ-28's week of verdicts (to 16 December). AQ-27's rule applied again on 12 December: `balance.clip_lead_yield` and `balance.arm_blend_by_reference` lost their switches (decisions 592, 593, no hash moved). What is left of the owner's: the session in the headset with the perception off and on, and R4, which went on on the new structure (decisions 573 to 577, 590). The order of work stays
[`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts), and the status
[`docs/PRD.md`, Status](PRD.md#status) (decision 6).

<!-- not-names: body_tick_ms_mean body_tick_ms_max -->

## Contents

- [1. Why](#1-why)
- [2. The criteria and where the project stands](#2-the-criteria-and-where-the-project-stands)
- [3. What the audit found](#3-what-the-audit-found)
- [4. Goals and the rule of the hashes](#4-goals-and-the-rule-of-the-hashes)
- [5. Constraints](#5-constraints)
- [6. Stage A: measured, and no hash moved](#6-stage-a-measured-and-no-hash-moved)
- [7. Stage B: the structure, and no hash moved](#7-stage-b-the-structure-and-no-hash-moved)
- [8. Stage C: changes that move hashes or need the headset](#8-stage-c-changes-that-move-hashes-or-need-the-headset)
- [9. Stage D: data, tools and process](#9-stage-d-data-tools-and-process)
- [10. Not done, on purpose](#10-not-done-on-purpose)
- [11. Order, estimates, risks and the owner's decisions](#11-order-estimates-risks-and-the-owners-decisions)

## 1. Why

The project's goal binds every part: the body looks and moves like a living person and can be interacted with at every moment.
The audit found no CPU hot spot that endangers that goal for one NPC today, and much that endangers the speed at which it is
reached:

- **The cost of a change.** One class, `USandboxBodyController`, holds almost all of the body's logic: 18 653 lines of
  `Source/SandboxBody/Private/SandboxBodyController.cpp` and 3 654 of its header, about 1 240 member fields. Its behaviours keep
  out of each other's way by reading each other's private flags, and the order of its 600-line tick carries meaning written
  nowhere. A new behaviour edits several old ones; most of the defects "a fresh reader found" in the register are of that kind.
- **Two faults of time in the headset.** The session's simulated time follows the count of frames, not the clock, and the
  muscles' targets probably reach the solver a frame after the springs on the pelvis and the feet.
- **Unmeasured cost.** No part of the code has a profiler's scope; the suite holds the physics step and nothing of the game
  thread, where the body, the face and the measurements run.
- **The harness inside the game.** The face, the character's assembly and the solver's wait for determinism live in the module
  of the scenarios, and the session in the headset pays for some of it.
- **Knowledge held as prose.** Rules that a check, a schema or a script could hold live in 3 MB of documents, 90 KB of them in
  `CLAUDE.md`, which every session of an agent reads first.

What is sound stays (section 10): the determinism, the queue of one process for many worlds, the hands as capped springs to a
point of the world, the strict tuning store, the separation of the body and the hands, assets made from text.

## 2. The criteria and where the project stands

| # | Criterion | On 9 December (commit `0584229`) |
| --- | --- | --- |
| 1 | A class has one responsibility; a class over 2 000 lines is split | not met: the controller, the runner (`Finish` 2 480 lines), the hand (2 318) |
| 2 | Behaviours meet through an explicit arbiter and data, not each other's flags | not met: the limbs' arbiter only records who holds a limb |
| 3 | Tuning is typed and has a schema: names, units, ranges, switches as booleans | in part: names are strict; no type, range or schema |
| 4 | Hot paths make no strings and no allocations; the cost is measured (Unreal Insights) | not met: strings in the contact callback, no scope anywhere |
| 5 | Time in the headset is real time with a fixed physics step; the input-to-muscle path is short | not met |
| 6 | Engine idioms: Enhanced Input and OpenXR actions, explicit tick order, physics-thread data apart, animation on worker threads | in part |
| 7 | Development code is apart from the game's (DeveloperTool modules, absent from Shipping) | not met |
| 8 | A test pyramid: logic by unit tests, physics by scenarios judged by tolerances, determinism by hashes; a gate on every commit | in part: no gate, hashes as the regression signal |
| 9 | Build hygiene: private dependencies, small public headers | in part |
| 10 | Tools: one way to run engine jobs, strict errors | in part: four ways, silent `catch {}` |
| 11 | What a rule says lives in code, a test or a schema; documents explain | not met |
| 12 | A switch has a life: on and folded in, or off and deleted | in part: 0-valued switches stay for weeks |

## 3. What the audit found

Lines are those of commit `0584229`. Severity: **critical** spoils the goal or the work on it now; **high** costs time or
correctness every week; **medium** costs in places; **low** is a tidy-up.

| Id | Severity | Finding | Where | Answered by |
| --- | --- | --- | --- | --- |
| K1 | critical | The controller is one class; behaviours exclude each other by hand-written flag chains; `UpdateLimbClaims` says of itself "Read only: nothing here changes a target"; 27 limb and foot targets, 16 `ApplyPose` calls and a global blend override write past it; six ladders of `StepGazeToward` each with its own chain of exclusions | `SandboxBodyController.cpp:6718`, `:17505` | AQ-9 to AQ-14 |
| K2 | critical | In the headset a frame always advances the world by 1/90 s: `-UseFixedTimeStep -FPS=90` and no wait in stereo; a missed frame is slow motion, reprojection at 45 Hz halves the world's speed, and the hands' feed-forward (real m/s) meets a step that is not real time; the GPU's 99th percentile at SteamVR's 100% is 11.2 to 11.4 ms, over the 11.1 of a frame | `Tools/play.ps1:136`, `SandboxPlaySubsystem.cpp:1252` | AQ-17 |
| H1 | high | The muscles' targets are probably a frame late: the controller ticks after the mesh (`AddTickPrerequisiteComponent(Mesh)`), the mesh's pose takes the request the controller made a tick before, and world-space springs (assist, carry) act in the same frame | `SandboxBodyController.cpp:569`, `SandboxAnimInstance.cpp:99` | AQ-20 |
| H2 | high | Every change of state reads the whole tuning again by name: `EnterState` → `ReadStateTuning` → `FromParams`, about a thousand keys made by `Printf` and looked up in a map of strings, in the very frame a blow begins a flinch or a fall; a field a struct has and its visitor lacks keeps a C++ default in silence | `SandboxBodyController.cpp:9110`, `SandboxBodyTuning.cpp:1262`, `SandboxParamStore.cpp:468` | AQ-3, AQ-24 |
| H3 | high | `PushTuningToControls` (257 lines, 31 callers) rebuilds every muscle every tick while any ease runs, with string work per joint and a second name lookup in `SetControlData`; `OnBodyHit` runs for every contact of every substep and calls `GroupOfBone`, a `ToLower` and `StartsWith`; 59 casts of the animation instance | `SandboxBodyController.cpp:17248`, `:11788`, `SandboxBodyTuning.cpp:2680` | AQ-2, AQ-4 |
| H4 | high | No profiler's scope in `Source`; the game thread's cost is not measured anywhere | all of `Source` | AQ-1 |
| H5 | high | The harness and the game are one: the face rig and RigLogic in the scenarios' module, the session's character built from a scenario spec, the face found by `Path.Contains("FaceMesh")`, nothing behind `UE_BUILD_SHIPPING`; the solver's wait for determinism, three blocking rebuilds a substep, also runs in the headset's session, and its delegate is never removed | `ScenarioStage.cpp:241`, `:384`, `SandboxPlaySubsystem.cpp:104` | AQ-15, AQ-19 |
| H6 | high | The headset's buttons are read by polling vendor keys; OpenXR never sees a mapping and takes the engine's deprecated legacy actions; SteamVR's binding page is of no use | `SandboxXRControllers.cpp:88` to `:215` | AQ-18 |
| H7 | high | No gate runs on a commit; the baselines live only on this disk and the clean keeps five; about a hundred commits a day, many unwatched | `Tools/baseline.ps1`, no CI | AQ-28 |
| H8 | high | Equal hashes are the regression signal of a chaotic system: nearly every change to the body moves hundreds of them and each must be explained by a person, while 439 of 446 scenarios already have their own expectations | `Tools/baseline.ps1`, `Tools/suite.ps1` | AQ-29 |
| M1 | medium | The runner: `Finish` about 2 480 lines, `SampleFrame` about 1 075, 834 `Set*Field` calls, 79 hand-written expectation fields beside the generic `measures`, one event struct of 37 members with its type a string | `ScenarioRunnerSubsystem.cpp:909`, `:2807`, `ScenarioSpec.cpp` | AQ-5 |
| M2 | medium | The face rig evaluates RigLogic in full on the game thread every frame, always at its first level of detail, with a new array a frame and no skip when unseen | `SandboxFaceRigComponent.cpp:468`, `:499` | AQ-21 |
| M3 | medium | A physics-thread callback walks game-thread objects and builds a set every substep, unsynchronised | `ScenarioRunnerSubsystem.cpp:444`, `NaturalMeasures.cpp` | AQ-8 |
| M4 | medium | The character is written out in 443 scenario files (50 distinct body blocks, one 245 times); the "before" body (`SANDBOX_NPC`) rewrites them by regular expressions and picks grooms by file times | `Tools/common.ps1:341` to `:397` | AQ-25 |
| M5 | medium | The hand: 2 318 lines in one component; each change of grip takes two bodies out of the simulation and back and joins the spring again | `SandboxEffectorComponent.cpp:1570` | AQ-16, AQ-22 |
| M6 | medium | The controller's header (3 654 lines, 14 includes) is included by twelve files, public headers of the runner among them; every dependency of the scenarios' module is public | `SandboxBodyController.h`, `SandboxScenario.Build.cs` | AQ-6 |
| M7 | medium | Measurement mixed into control: `FSandboxBehaviourView` written from 180 places, `MeasureViewer` every tick with nothing reading it, `Events` and `StepLog` that never shrink in a session | `SandboxBodyController.h:112` | AQ-13 |
| M8 | medium | Four ways of running engine jobs in PowerShell 5.1 (a tool's queue, the check queue, the pool, a process a job), ten silent `catch {}`, no strict mode; a corrupt pool file reads as "no pool" | `Tools/common.ps1:213` to `:1145` | AQ-30 |
| M9 | medium | Switch debt: about 148 switch rows, 91 scenario events that set `effectors.hand.grab` to the files' own 1, 1 584 zeros of 1 920 numbers in `Config/Tuning/poses.json` | `Config/Tuning` | AQ-26, AQ-27 |
| M10 | medium | Every measurement is made on the editor's binary, where clips are read by their raw keys (`bRawData = WITH_EDITOR`); a packaged build would move otherwise, untested | `SandboxClipPose.cpp:278`, `SandboxIdleMotion.cpp` | AQ-23 |
| M11 | medium | Documents: `CLAUDE.md` 90 KB, its "In short" one paragraph of about 1 400 words; `docs/testing.md` 2 MB; `docs/decisions-today.md` kept by hand; rules such as the six steps after a face build held in prose | `CLAUDE.md`, `docs/` | AQ-31 |
| L1 | low | The XR layer holds its lock across the runtime's call on two threads; 650 lines and a module for 0 to 0.3 ms | `SandboxVisibilityMask.cpp:252`, `:373` | AQ-7 |
| L2 | low | `ChaosAngularDriveScale` copied as 1.5 where the engine exports it; a `WakeInstance` a frame on bodies that never sleep; a key scan of every profile a frame; no tick order between the pawn and the body; a dynamic resolution installed once a process; `FRigInstance` by raw `new`; CSV rows of temporary strings; `RemoveAt(0)` windows | `SandboxUnits.h:16`, `SandboxWorldSpring.cpp`, `SandboxXRControllers.cpp`, `SandboxDynamicResolution.cpp` | AQ-7 |
| L3 | low | Pipelines that can no longer run (the head's wrap, lids, bake and likeness scripts) and no pinned Python requirements; `Saved` back at 62 GB two days after a clean | `Tools/python`, `Saved` | AQ-32 |

## 4. Goals and the rule of the hashes

- **G1. A change costs one place.** A new behaviour is a new file and a registration; it edits no other behaviour.
- **G2. Time in the headset is the clock's**, and the muscles act on the frame's decision in that frame.
- **G3. Every millisecond of the game thread is measured** in the suite's runs and in the headset's frame budget.
- **G4. The game carries no harness.** A Shipping build has no runner, no queue, no measurement subsystem.
- **G5. A regression is a changed outcome, not a changed hash.**
- **G6. A rule that can be checked is checked**: by a schema, a test or a script, and the document points at it.

**The rule of the hashes** (as in [`docs/fast-checks.md`](fast-checks.md#the-rule-of-the-hashes)). Stages A, B and D change no
hash of any scenario: each step is held by `Tools\suite.ps1 -Baseline <name>` against `-SaveBaseline <name>` taken before it,
and by `Tools\bench.ps1 -Hashes -Against <name>` for the tools. A step that moves a hash it should not is taken back or its
cause found; it is not explained away. Stage C's requirements move hashes or the picture by design: each is switched (a tuning
value at 0 first, where it can be), shown to the owner on a film of two halves or in the headset, and on by his yes only
(decision 104).

## 5. Constraints

- The rules of `CLAUDE.md` hold throughout: the body and the hands do not depend on each other; no Blueprint logic; text is the
  source; every tunable number in `Config/Tuning` with no default in code (decision 261 for the constants); the body is never
  kinematic; the physics step is 1/90 s in two substeps; synchronous, deterministic physics; measuring changes nothing.
- A run in the headset is started only when the owner has said in that message that the headset is on and SteamVR is up
  (decisions 219 and 420): AQ-17, AQ-18 and AQ-19 are measured in his session.
- A part is passed by the owner's yes on a film of two halves (decision 104).
- Nine engine processes at most; no hardware is bought.
- Decision 8 of `docs/fast-checks.md` let the controller be split only if a header edit's build got 30% shorter, and decision 263
  left that split undone. Stage B splits it for another reason, the cost of a change and the tests; that needs the owner's word
  (section 11, decision Q2; answered, decision 541).
- Decision 263 put SP-7 (a profile of the frame) and SP-12 (comparison reports) after R4. AQ-1 and AQ-29 take their place; when
  they come is the owner's (Q3; answered, decision 542).
- One order of work, `docs/active-ragdoll.md`, section 8; one status, `docs/PRD.md` (decision 6): this page is a plan of parts
  and keeps no status of its own beyond its head.

## 6. Stage A: measured, and no hash moved

### AQ-1. The game thread measured

- A `TRACE_CPUPROFILER_EVENT_SCOPE` on every `Update*` of the controller, on `TickComponent`, `OnBodyHit`, `MeasureBalance`,
  `PushTuningToControls`, the runner's `SampleFrame` and each tracker of AQ-5, the face rig's tick, the hand's tick and its wrap.
  A stat group `STATGROUP_Sandbox` with the same names.
- The runner writes each run's mean and largest game-thread time of the body's tick, the face's and its own measurement into the
  metrics (`body_tick_ms_mean`, `body_tick_ms_max` and the like); the suite prints the worst scenario of each as it does the physics
  step, as a figure and not a limit.
- `Tools\frame-budget.ps1` reports the game thread beside the GPU.
- **Acceptance:** hashes unchanged; a trace of `stand_npc`, `hit_chest_200_falls` and `vr_room_perf` opens in Unreal Insights
  with every scope; the figures in `docs/testing.md`. Every later requirement of this page that claims a saving is held to them.

### AQ-2. Tables by body index, made once

- At `Start` the controller builds, for each body of the physics asset by its instance index: its muscle group, side, limb, foot
  or trunk, its joint's scale and kind, and the `FName`s and indices the tick looks up (the trunk's bodies of `TrunkForward`, the
  feet's, the head's). The animation instance is cast once and kept as a weak pointer.
- `OnBodyHit`, `FeelFrame`, `ScaleSideTurns`, `JointScale` and every `GroupOfBone` of the tick read the tables.
- **Acceptance:** hashes unchanged; no `ToString`, `ToLower` or `Printf` left in `OnBodyHit` or in the tick's path while nothing
  is logged (a grep the unit tests hold); AQ-1's figures before and after in `docs/testing.md`.

### AQ-3. The tuning of each state kept, not read again

- The store resolves each tuning name to an index once; a state's overrides are kept as a list of (index, value).
  `ReadStateTuning` copies a cached `FSandboxBodyTuning` of that state, made again only when the store's revision changes.
- **Acceptance:** hashes unchanged (`tune_live_solver` and every `Sandbox.Tune` scenario among them); `EnterState` makes no string;
  its time by AQ-1 before and after.

### AQ-4. The muscles' tuning pushed by what changed

- `PushTuningToControls` becomes a pass over muscles marked changed: an ease marks the muscles it scales, a state's entry marks
  all. `SetControlData` is called with `bApplyToSetsWithName` false where no set carries the control's name.
- **Acceptance:** hashes unchanged; a test that a tick without a change pushes nothing; AQ-1's figures.

### AQ-5. The runner as trackers

- `IScenarioTracker` (`OnFrame`, `OnSubstep` on the physics thread where it needs it, `Write` into the metrics): the props', the
  get-up's, the lead's, the hands', the feet's, the blows', the series and the natural measures become trackers; `Finish` and
  `SampleFrame` call them in today's order.
- The 79 expectation fields of `FScenarioExpect` become paths of `expect.measures`; the old keys stay as aliases the parser maps,
  so no scenario file changes. Events become tagged structs, one handler each.
- Feeding the body (`TellBodyOfHolds`, `TellBodyWhatMoves`) leaves the sampling for one shared function the runner and the session
  both call, at the same point of their tick.
- **Acceptance:** hashes unchanged; every metric file the same key for key (a script compares the JSON of the whole suite before
  and after); `Finish` under 300 lines; a new metric touches its tracker and nothing else.

### AQ-6. Headers and dependencies

- The controller's views (`FSandbox*View` and the events) move to a header of their own; its runtime state goes behind a
  `TUniquePtr` to a private struct; headers that only name the controller declare it. Every dependency of the scenarios' module
  that no public header needs becomes private, RigLogic first.
- **Acceptance:** hashes unchanged; `Tools\bench.ps1 -Builds` before and after: a build after an edit of the controller's header
  at least 30% shorter, which is also decision 8's own measure.

### AQ-7. The small things

Each a step of its own, held by unchanged hashes: the XR layer calls the runtime outside its lock; `ChaosAngularDriveScale` read
from `Chaos::ConstraintSettings` (the same 1.5 today); no `WakeInstance` on a body that never sleeps; the key scan of every profile
behind a diagnostic switch and the motion controller cached; the pawn's tick made a prerequisite of the body's in the session;
`FRigInstance` held by a `TUniquePtr`; the dynamic resolution installed by the session, not by the first body of a process; the
CSV rows through a string builder; ring buffers for the stillness window and for every log that grows in a session (`Events`,
`StepLog`, `ViewerSeries`, `FearSeries`, the face's `Reactions` and `Asks`), whole in a scenario run.

### AQ-8. The physics thread's measurements apart

- The pressure that `NaturalMeasures` sums in the post-advance callback is written by the physics thread into a buffer of its
  own, from particle handles kept at spawn, and read by the game thread after the step.
- **Acceptance:** hashes unchanged; every pressure metric the same to the bit.

## 7. Stage B: the structure, and no hash moved

### AQ-9. What the body senses, once a tick

- `FBodySense` makes one `FBodySenseFrame` a tick: the bodies' states by index, the contacts of the frame by body, the balance
  (today's `MeasureBalance`), the things seen and coming (`SeeComingThings`), the fall's sense (`SenseFall`), the viewer, the holds.
  Behaviours read the frame and no `FBodyInstance`.
- **Acceptance:** hashes unchanged; the frame is a plain struct a unit test can fill.

### AQ-10. The states as a table

- `FBodyStateMachine`: the six states, the transitions with their conditions, and on entry an event that each behaviour hears,
  in place of the 235 lines of resets in `EnterState` (`SandboxBodyController.cpp:9007`).
- **Acceptance:** hashes unchanged; unit tests for every transition on made-up frames.

### AQ-11. Behaviours as objects

- `IBodyBehaviour`: `Wants` (its asks of limbs, gaze and strength, with a priority), `Tick`, `Release`, `IsActive` (which replaces
  the gates of the tick). The controller holds a list in today's order and runs it.
- They move one at a time, each a commit with unchanged hashes, in this order (about 13 000 lines): life (idle, stir, tone, vary,
  lying rest, supine and prone arms); the palms and holds (face, belly, knockdown, hurt leg and trunk, hand); cover, fear and
  staying down; offer, struggle and held arms; the fall; the get-up (roll, carry, the table's palms); the pull walk and the lead;
  the steps and balance last (step, plan, follow, regroup, strategies), as everything leans on them.
- A behaviour whose switch is 0 at `Start` is not registered; it is made when its switch changes.
- **Acceptance:** each move with unchanged hashes and the smoke tier green; at the end the controller under 2 000 lines and no
  behaviour reads another's member; and AQ-6's measure, carried here by decision 544: `Tools\bench.ps1 -Builds` against
  `aq6_unity`, a build after an edit of the controller's header at least 30% shorter.

### AQ-12. The arbiters decide

- **Limbs:** `FSandboxLimbClaims` becomes the one writer of the animation instance's limb and foot targets; the winner by
  priority writes, the blend time travels with the ask (no `PoseBlendOverrideS`).
- **Gaze:** one request a tick by priority, in place of the six ladders.
- **Strength:** each behaviour adds a layer of scales by muscle; AQ-4's push reads their product.
- The priorities are written as today's chains of exclusion decide them, read off the code. Where the arbiter and today's code
  disagree on a case the suite does not reach, the case is listed and kept as today's.
- **Acceptance:** hashes unchanged; a unit test for each pair of behaviours that today exclude each other.
- **Decision 548 (10 December 2026):** the limbs' part, the claims as the one writer, moves to stage C: measured, the arbiter as
  asked today disagrees with the writers in 326 scenarios of 444, 38 of them with another user holding the limb, so it cannot be built
  with unchanged hashes; it comes beside AQ-20, with films.
- **Decision 571 (the night of 10 December 2026):** the claims as the one writer built behind `behaviour.limbs_by_claims`, 0 in the
  files: every write by its user through them, a write an ask made where it is made, so that only a user of a higher priority asking
  makes it against them; at 0 counted and no hash moved, at 1 refused, one scenario of 440 moved; on by the owner's yes on its film.
- **Done, 11 December 2026 (decision 578):** on in the files.

### AQ-13. Telemetry apart

- The views, counters and logs go into `FBodyTelemetry`, filled from the behaviours' events, behind an interface the runner
  subscribes to; with nobody subscribed (a session) nothing is kept beyond AQ-7's rings, and `MeasureViewer` runs only for a
  subscriber.
- **Acceptance:** hashes unchanged; every metric the same key for key.

### AQ-14. Unit tests for the decisions

- Each behaviour's decision (when to step, give up, cover, look, hold a palm) tested on made-up sense frames, as
  `FSandboxFaceReact` is today. Aim: every behaviour has its tests and every transition of AQ-10.
- **Acceptance:** the unit tests run under 15 s; each behaviour moved by AQ-11 brings its tests in the same commit.

### AQ-15. Modules by what they are

| Module | Type | Holds |
| --- | --- | --- |
| `SandboxCore` | Runtime | as now, and a command bus (the body's commands as an enum, the console command a thin wrapper) |
| `SandboxBody`, `SandboxInteraction` | Runtime | as now, the body split by AQ-9 to AQ-13 |
| `SandboxCharacter` | Runtime | `FSandboxCharacterSpec` and the character's assembly (meshes, grooms, shadows), the face rig with its layers, life and reactions, the props and the bat, the room |
| `SandboxSession` | Runtime | the play subsystem without its demos, the commands' routing, dynamic resolution |
| `SandboxMeasure` | DeveloperTool | the natural measures, the authority's tally, the face's probe, the overlays |
| `SandboxHarness` | DeveloperTool | the runner, the batch, the scenario spec and events, the demos and the made-up headset as data |

- The rule of `CLAUDE.md` gains: nothing depends on the harness; the character depends on the body and not on the hands.
- **Acceptance:** hashes unchanged; a Shipping build of the game compiles and starts the session's scene (no harness module in
  it); `CLAUDE.md`'s Layout and Rules rewritten.
- **Built** (decision 558): the scenario's spec and stage in `SandboxSession`; the demos kept in the session by 558; the
  character spec apart not made, closed (584).

### AQ-16. The hand split

- `USandboxEffectorComponent` becomes the physics hand, `FSandboxHandGrip` (the handle's search, the fingers' wrap, arithmetic on
  the mesh) and `FSandboxHandVisual`. The wrap's search runs only when the grip's value or the held body changes.
- **Acceptance:** hashes unchanged (the wrap is visual and measured; its result per frame the same).

## 8. Stage C: changes that move hashes or need the headset

### AQ-17. Real time in the headset

- In stereo each frame sets the fixed step to k/90 s, k the frames of 1/90 s the clock says have passed, rounded, from 1 to 2;
  the engine's substeps stay 1/180 s each, so the solver's step never changes. k is written into the recording, so a replay is
  exact. The session refuses to go on, with the reason in its log, if the headset shows frames faster than 90 a second (read on
  the fastest tenth of its frames; a slower game is the case the switch is for, `SandboxPlaySubsystem.cpp`). A switch,
  `tools.headset.real_time_step`, 0 first.
- **Acceptance:** in the owner's session with the switch at 1: the world's second equals the clock's within 1% over 60 s with
  frames dropped on purpose (the target at 120%), the hands without spikes on a missed frame (`Tools\recording-report.ps1`), and
  `Tools\record-replay.ps1 -Twice` exact on that recording; his yes in the headset.
- **Done, 10 December 2026 (decision 567):** on in the files after the owner's session in the headset (the world 0.06% from the
  clock over 78 s at 120%).

### AQ-18. The headset's input as OpenXR actions

- An input mapping made in C++ for the headset (grip, trigger, stick, two face buttons a hand) handed to OpenXR at the session's
  start; the controllers read action values, not keys. The made-up headset of `Tools\play.ps1 -Demo -Walk` feeds the same
  actions.
- **Acceptance:** no "deprecated for XR" line in the log; every key of today's session arrives (the session's own count of keys
  after it); SteamVR's binding page lists the actions; `PLAY WALK OK`.
- **Done, 10 December 2026 (decision 568):** on in the files after the owner's session in the headset.

### AQ-19. The solver's wait where it is needed

- `KeepSolverInStep` behind `tools.headset.solver_in_step`: on in scenarios and in a session that records, measured off in a
  session that does not; the delegate's handle kept and removed with the world.
- **Acceptance:** AQ-1's game-thread and physics figures in the headset with it on and off; off only by the owner's yes, and a
  recording is always made with it on, so that its replay holds.
- **Done, 10 December 2026 (decision 567):** kept on (1) after the owner's session in the headset.

### AQ-20. The muscles on the frame's decision

- First measured: a scenario that asks one pose at a known frame and reads the frame the joint begins to turn. If the frame is
  late, the tick splits in two: the decisions before the mesh's animation, the targets' cache and the push after it.
- **Acceptance:** the lag measured before and after in `docs/testing.md`; every hash moves, so the whole suite's outcomes by AQ-29,
  the scorecard (`Tools\natural.ps1 -Quick`) and a film of two halves of the knockdowns, a push and a get-up for the owner; on by
  his yes.
- **Done, 11 December 2026 (decision 582):** on by the owner's «Включай», with its refit's seven values; baseline `rev582` (one of them, `balance.arm_blend_by_reference`, lost its switch by AQ-27's rule, decision 593).

### AQ-21. The face on the animation's threads

- RigLogic evaluated in the face's animation proxy on the worker threads; its level of detail the mesh's; skipped when the face
  was not rendered for a while; buffers kept between frames.
- **Acceptance:** AQ-1's game-thread time of the face before and after; `Tools\face-film.ps1 -Diff` within what two runs of one
  build differ by (decision 305) at the near views; `Tools\frame-budget.ps1` within its limits.

### AQ-22. One hand, two shapes

- The open and the closed hand are two shapes of one body: a shape's collision switched, the mass by `SetMassOverride`, one
  spring that is never joined again.
- **Acceptance:** the hands' scenarios, the pull table, the sweep table and `Tools\swing-lag.ps1` within today's figures; a film of
  a slap and a grab for the owner.
- **Done, 10 December 2026 (decision 569):** on by the owner's yes to `Saved\Films\aq22_pair`.

### AQ-23. A packaged build checked

- A cooked Development build runs the smoke tier once a week, or the clips are baked into a format of the project's that both
  builds read alike.
- **Acceptance:** the smoke tier's outcomes the same in both builds by AQ-29; the hashes' difference, if any, written down.

## 9. Stage D: data, tools and process

### AQ-24. Typed tuning

- The tuning structs become `USTRUCT`s with `UPROPERTY` fields, `bool` for a switch, the unit and range in the field's metadata;
  the names come from the reflection once, cached, and a file is read with every property required, every range held and an
  unknown name refused, as today. The table of `Config/Tuning/README.md` is generated from the metadata, its prose a note per row.
- **Acceptance:** hashes unchanged; the 1 155 hand-written `Visitor` lines gone; a test that a field missing from the files is an
  error; the files unchanged but for booleans written `true` and `false` where the schema says so.
- **Built in part** (decision 549): a table of declarations, not metadata; switches still written 0 and 1; the table of every
  value made from the declarations, `Config/Tuning/VALUES.md` (decision 594), beside the README's prose rows.

### AQ-25. The character as a manifest

- A scenario names its character (`"character": "default"`); the character's meshes, grooms, materials and physics asset are a
  manifest under `Specs/` that the build of the character writes. `SANDBOX_NPC` chooses another manifest; the regular expressions
  of `Tools/common.ps1` go.
- **Acceptance:** hashes unchanged, with the default character and with `SANDBOX_NPC=SandboxNPC70`; the 443 files migrated by a
  script in one commit.

### AQ-26. Scenarios without repetition

- A scenario file may hold variants (a table of values over one body of events), expanded by the spec. A check refuses a scenario's
  `Sandbox.Tune` equal to the files' value. Poses are kept sparse, an absent value 0.
- **Acceptance:** hashes unchanged; the scenarios' names unchanged (a variant keeps its name).
- **Built** (decision 554) but for the variants in one file, closed and not to be made (584).

### AQ-27. The life of a switch

- A switch at 0 for four weeks without the owner's word is deleted with its code; a switch the owner keeps on loses its 0 branch
  at the next change of its code. The first pass deletes what the owner turned back and the register marks not to be offered again
  (the stumbles at a run, `balance.clip_stumble` and `balance.clip_stumble_led`, decisions 268 and 395; `fall.aim` and
  `fall.catch_back` by decision 451) and lists the rest for him.
- **Acceptance:** hashes unchanged; the list in `docs/decisions.md` as a row.
- **Built** (decisions 552, 584; the rule applied again by 592 and 593).

### AQ-28. A gate on every commit

- A task on this machine runs, on every commit to `main`: the build, the unit tests, the smoke tier and the documents' check; and
  each night the whole suite and the check set. Its verdict is written into a file beside the commit's id, and the next session
  reads it first. A small baseline (each scenario's verdict, hashes and five figures) is committed for each revision a decision
  names.
- **Acceptance:** a week of commits each with its verdict; a baseline of a named revision rebuilt from git alone.

### AQ-29. Outcomes, not hashes

- `Tools\baseline.ps1 -Compare` reports first what changed in outcome (fell, the end state, steps, get-up time, the energy, the
  pelvis's drift) against tolerances, then the hashes; the list of scenarios a change must not move is given with the change. The
  limit of 1.5 ms on the physics step's mean leaves the suite's verdict for `Tools\bench.ps1`, which runs alone. Replaces SP-12.
- **Acceptance:** on the last ten changes that moved hashes, the report names the outcomes the parts' reports explained, and no
  more.

### AQ-30. One way to run the engine's jobs

- The pool is the only way; a tool without a pool starts one for its run and stops it. The check queue's own mode goes. The
  helpers become a module with strict mode on, and a corrupt file of the pool's state is an error. Later, and only if the owner
  wants it, the tools become one command line in Python, which the pipelines already need.
- **Acceptance:** `Tools\bench.ps1 -Hashes -Against <name>` the same on every tool; `common.ps1` under 600 lines.
- **Built** (decisions 555 and 572): the module with strict mode; the pool the one way headless jobs at 90 frames a second run (a check
  set's, the one started by hand, or a pool the call makes and stops); the check set's own queue gone; the old tools and the new on one
  build the same hashes in 2,211 runs and files. Left: the one command line in Python, on the owner's wish.

### AQ-31. Documents that point at checks

- `CLAUDE.md` down to about 150 lines: what the project is, where things are, the commands in one line each (the rest in each
  script's help), the rules, the pitfalls of every session; its "In short" goes, the status being `docs/PRD.md`'s (decision 6).
- The six steps after a face build become one script; a rule "after X measure Y" becomes a check that knows which tools read which
  files; `docs/testing.md` rotated by month into `docs/history`; `docs/decisions-today.md` generated from the register's rows,
  each row a record with its theme and the names it binds.
- **Acceptance:** the documents' check green; a new session's first read under 20 KB.

### AQ-32. What cannot run, gone; `Saved` held

- The pipelines that need the deleted delivery go (git keeps them); each pipeline that stays has pinned requirements and a check
  that it imports; `Tools\clean-saved.ps1` runs from AQ-28's task each night; a run's films and trace have a cap.
- **Acceptance:** `Saved` under 30 GB over a week (80 GB since decision 595, with the gate's cleaning at 24 hours).

### AQ-33. The tools' matrices from one spec

- The push matrix, the knockdowns, the sweep table, the compliance table and the pull table share one builder of scenarios and one
  form of summary; each tool becomes a spec of its axes and rules over it.
- **Acceptance:** `Tools\bench.ps1 -Hashes -Against <name>` the same; every table's verdict line the same.

## 10. Not done, on purpose

- **Asynchronous physics or a callback on every substep for the controller.** It would break the bit-exact harness and need
  thread-safe state throughout; the springs already act on every substep. The frame's latency is written down instead (AQ-20).
- **Gauntlet or Functional Tests in place of the queue.** One process for many worlds answers the engine's start of 3.5 s; the
  harness is kept and split (AQ-5, AQ-15).
- **Features compiled out by `#if`.** Switches change at run time and states replace values; a behaviour off at `Start` is simply
  not registered (AQ-11).
- **The forward renderer with MSAA.** Ruled out for the skin and the hair; deferred with TAA and baked light stays.
- **A physics handle in place of the hands' springs.** The capped spring to a point of the world, solved on every substep, is the
  industry's way; it stays.

## 11. Order, estimates, risks and the owner's decisions

| Stage | Requirements | Hashes | Size, in sessions of work | Needs |
| --- | --- | --- | --- | --- |
| A | AQ-1 to AQ-8 | unchanged | 2 to 3 | nothing |
| B | AQ-9 to AQ-16 | unchanged | 8 to 12 (AQ-11 alone 5 to 8) | Q2 |
| C | AQ-17 to AQ-23 | moved, by the owner's yes | 3 to 5, and his time | his session in the headset; films |
| D | AQ-24 to AQ-33 | unchanged | 4 to 6 | Q3 for AQ-29 |

The order within: AQ-1 first (every saving is measured by it), AQ-28 at once beside it (it guards the rest), then A; AQ-17 at the
owner's next session in the headset, as it corrects what he judges there; B behaviour by behaviour between R4's steps, never inside
a step of R4; D's AQ-24 and AQ-25 before B's end, as B rewrites the readers of the tuning.

**Risks.**

- AQ-11 moves 13 000 lines; a hash that moves in a move is a defect found, and may cost a day. Each behaviour is its own commit,
  and the smoke tier runs after each.
- AQ-12's priorities read off today's chains may disagree with the chains in a case no scenario reaches; such cases are listed
  before the arbiter decides them.
- AQ-17 changes what a recording is; recordings made before it replay as they do today (k = 1).
- AQ-20 moves every hash and changes the feel of every motion a little; it comes only with the owner's films.

**The owner's decisions** (put to him one at a time, the recommended answer first):

- **Q1.** Where this plan goes in the order of work. Recommended: stages A and D's AQ-28 now, between R4's steps; AQ-17 at the next
  session in the headset; B after R4's current piece is passed; C's films each when it is ready. **Answered on 9 December 2026
  (decision 541): the whole refactoring first: R4 paused, stages A and B one after the other, then R4 on the new structure.**
- **Q2.** Decision 8 revised: the controller split for the cost of a change and its tests (AQ-9 to AQ-14), not for the time of a
  build. Recommended: yes. **Answered by decision 541**, which puts stage B first.
- **Q3.** SP-7 and SP-12 of `docs/fast-checks.md` replaced by AQ-1 and AQ-29 and taken out of decision 263's wait for R4.
  Recommended: yes. SP-7's half answered by decision 541 (AQ-1 is in stage A). **Answered on 9 December 2026 (decision 542): AQ-28
  and AQ-29 with stage A, AQ-24 and AQ-25 before B ends, the rest of D (AQ-26, AQ-27, AQ-30 to AQ-33) after B and before R4.**
- **Q4.** AQ-17 and AQ-19 in his next session in the headset. Recommended: yes, AQ-17 first. **Answered in his session of 10 December
  2026 (decisions 567, 568): AQ-17 and AQ-18 on, AQ-19's wait kept on.**
- **Q5.** AQ-20's films when the lag is measured. Recommended: measure now, film when B's steps are done. **Answered by his yes to
  the films (decisions 569, 579) and AQ-20 on as a part of its own (decision 582).**

<!-- AQ-27 (10 December 2026): the switches the owner turned back went with their code; their names stay in the record. -->
<!-- removed: fall.aim fall.reach_* fall.arm_reach_* fall.arm_yield_* fall.hand_height_cm fall.way_follow_s fall.catch_back balance.clip_stumble* run_push_back_stumbles run_stumble_* -->

<!-- removed: balance.clip_lead_yield balance.arm_blend_by_reference -->
