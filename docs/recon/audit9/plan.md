# The audit of 2 to 3 December 2026 (the owner away, eight hours)

Start 23:27:48 (Get-Date), 2 December 2026; the window closes at 07:27. The clock is read at every change of stage and written here
only from `date`.

**The owner's task:** the architecture, the code and the documents held against each other; everything as simple as it can be, with
no needless layers; the code to today's standards of C++20, Unreal 5.8, PowerShell 5.1 and Python; the documents saying exactly what
the code does. **The constraint:** the ragdoll's behaviour does not change by one bit. The test is the hashes: every run's bodies and
bones hashes as in the baseline, every tool's verdict the same, every table's figures the same. A change that moves a hash is taken
back whole (one rerun of the scenario first, to rule out the noise `docs/pitfalls.md` describes); a needed change that moves
behaviour goes into the report as a recommendation. Floating-point arithmetic of the body, the controller, the balance and the hands
is refactored only with its order of operations kept.

**Not to be touched:** the values of `Config/Tuning`; behaviours behind switches at 0 (the owner's, waiting for films: candidates go
to the report); public names (tuning, scenarios, script parameters, console commands); `docs/history`, `docs/recon` but this folder,
the rows of `docs/decisions.md`; `.uasset`/`.umap`; the headset (never in unattended work: the XR path is checked by
`play.ps1 -Demo -Walk -Room` and `record-replay.ps1 -Walk`); the untracked files of the parallel head session (`Content/HeadImport`,
`Content/MetaHumans/Common/...`), never added to a commit. No new abstractions, frameworks or layers.

## Areas of the audit (stage 1, six agents side by side, reading only)

| Area | What | Findings |
| --- | --- | --- |
| a | `Source/SandboxBody`: `USandboxBodyController` and everything around it | `findings_a.md` |
| b | `Source/SandboxInteraction` and `Source/SandboxCore` | `findings_b.md` |
| c | `Source/SandboxScenario` and `Source/SandboxEditor` | `findings_c.md` |
| d | `Tools/*.ps1`, `Tools/common.ps1`, `Tools/python` (tracked files only) | `findings_d.md` |
| e | The documents against the code: `CLAUDE.md`'s commands against the scripts' `param` blocks, its Layout against the modules, `Config/Tuning/README.md` against `VisitValues`, `Scenarios/README.md` and `Specs/README.md` against the parsers, `docs/PRD.md` Status against `Config/Tuning` | `findings_e.md` |
| f | The architecture: `CLAUDE.md`'s Rules against the code (module dependencies, the pawn and the character, measuring and overlays, no tuning defaults in C++, no Blueprint logic) | `findings_f.md` |

Each finding is a row: id, file and line, kind (bug, dead code, duplication, a document against the code, needless complexity, a
standard of quality), the fix proposed, the risk to the hashes (none, possible, yes). Each agent checks its findings against the
code and writes only the confirmed. They are brought together, sorted safe and useful first, in `findings.md`.

## Areas of `docs/pitfalls.md` read

All of them, as the audit touches every area: the solver; measuring, runs and tests; muscles, poses and the standing body; falls and
the get-up; hands, the grab and blows; the session, recordings and the headset; PowerShell, scripts and building; assets, the
MetaHuman, maps and lighting; and the entries of `CLAUDE.md`. The ones that bear most on this work: the first scenario of a process
differs (the queue's warm-up); a falling body that does not repeat on a busy machine (one rerun before believing a moved hash);
`| Select-Object -First N` stops the producer; edits of source files with the editor, not a shell one-liner; a nested
`powershell -File` strips a JSON argument's quotes.

## Gates

| When | Gate |
| --- | --- |
| Before any change | `build.ps1`, `test.ps1`, `suite.ps1 -SaveBaseline audit_before`, `bench.ps1 -Hashes -Label audit_before`, `check-links.ps1` |
| Every step of code | `build.ps1`, `test.ps1`, `suite.ps1 -Baseline audit_before` with no scenario changed; a commit of my own paths to `main`, no push |
| A step in `Tools` | the tools it touches, through one `checks.ps1` queue where they are its tools, held against `audit_before` |
| A step of documents only | `check-links.ps1` |
| Every two or three hours and after a large step | `bench.ps1 -Hashes -Against audit_before` |
| The close | `build.ps1 -Rebuild`, `test.ps1`, `suite.ps1 -Baseline audit_before`, `bench.ps1 -Hashes -Against audit_before`, `play.ps1 -Smoke`, `play.ps1 -Demo -Walk -Room`, `record-replay.ps1`, `check-links.ps1`, `bootstrap.ps1`; the whole diff read by an agent that did not write it, its confirmed findings put right and the gates run again |

## Time

| Stage | Until |
| --- | --- |
| 0, the baselines and this plan | 00:00 |
| 1, the audit (no edits) | 02:00 at the latest |
| 2, the fixes | 06:00 |
| 3, the close: gates, the independent reading, the journal, the report, `clean-saved.ps1` | 07:27 |

## Journal

- 23:27:48 start; the tree clean at `18a241d` but for the parallel session's untracked content.
- 23:28 `build.ps1`: `BUILD OK` (0 warnings). `test.ps1`: `TESTS OK`, 69 passed.
- 23:29 `suite.ps1 -SaveBaseline audit_before`: `SUITE OK`, 310 of 311 (the known failure `grab_pull_along_wrist`, on purpose), 113.8 s;
  the largest joint stretch 0.862 cm, the longest mean step 0.956 ms. `check-links.ps1`: `LINKS OK` (47 files).
- 23:31 `bench.ps1 -Hashes -Label audit_before` begun; the six agents of stage 1 launched.
- 23:48 `bench.ps1 -Hashes -Label audit_before`: every tool's hashes and verdicts kept, 25 tools, 1946 runs and files, 1064 s.
  The six agents' findings saved as `findings_a.md` to `findings_f.md` and sorted into `findings.md`.
- 23:55 step 1 committed (`b18fba2`): the body's dead branches and stale comments; build, 69 tests, the suite 311 with the same
  hashes, 0 changed.
- 00:00 step 2 committed (`a218443`): bugs in paths no run reaches, dead accessors, stale comments of the player side, the runner
  and the generator; the same gates, 0 changed.
- 00:03 to 00:20 `bench.ps1 -Hashes -Label audit_tools1 -Against audit_before` after the Tools edits of step 3: 1950 of 1951 runs
  and files the same, 24 of 25 verdicts the same; the one is `scenario-shot`, the rendered run of `hit_chest_200_falls`: bodies
  `ed0cef06` as before, bones `e15a4382` for `56f943c3`. Bisected by building the Source of each commit in place: `18a241d` and
  `b18fba2` give `56f943c3`; `a218443` gives `e15a4382`, as does `a218443` with the pawn's and the hand rig's files as in `b18fba2`; with
  `ScenarioSpec.cpp` new and `SandboxPlaySubsystem.cpp` old it gives `56f943c3`, and **`b18fba2`'s
  `SandboxPlaySubsystem.cpp` with one comment line added at its top gives `e15a4382`**. The change of step 2 there is in
  `SaveRecording`, which a scenario run never calls. The rendered run's bones hash moves with the compiled binary alone: in its
  `trace.json` every body is the same at every checkpoint, and from t = 4 s (the body down) 144 of 342 bones differ by
  centimetres. Headless runs, the film of the same scenario and every bodies hash are not touched. A finding for the owner
  (`report.md`), not a change of behaviour; the Tools step kept.
- 00:25 step 3 committed (`494af0f`).
- 00:26 to 00:32 the C++ refactors (A2, A3, A29, A35/B4/F6, B3, B11, C8): `BUILD OK`, 0 warnings; `TESTS OK`, 69; the suite against
  `audit_before`: 311 with the same hashes, 0 changed. `play.ps1 -Demo -Walk -Room` 10 of 10, `record-replay.ps1 -Walk` the
  bench's hashes (`1c4e0300`, `c8d2587e`), `play.ps1 -Demo -Grab` and `-Smoke` OK. `checks.ps1 -What grabs,kicks`: the pulls 93 of
  93; the sweep table `FAILED` on `kick_28_back_40` (`max_energy_gain_j`, 47.4 J): the same hash, `07175643`, and the same failure
  in `Saved\Checks\d238_on` and `d239_on` (decision 238's head held steady; `d230_sweep` and `w8_close` passed with `30943ab6`):
  every kick's hash as in `d239_on`, 24 of 24. Not this session's; for the owner.
- 00:32 step 4 committed (`74824e1`) and step 5, the documents (`cde0966`). 00:36 step 6 committed (`fbfca91`): A24, A25, A28; the suite 311 with the same hashes, 0 changed.
- 00:37 to 00:54 `bench.ps1 -Hashes -Label audit_mid -Against audit_before` (steps 4 and 6, and the tools' median and CSV reader in
  `common.ps1`): 1950 of 1951 the same, 24 of 25 verdicts; the one is again `scenario-shot`'s rendered bones hash, again `e15a4382`
  (the value the step 2 binary and the comment line gave): two values by binary, bodies `ed0cef06` throughout.
- 00:54 step 7 committed (`ced642c`). (The times of this journal are the commits' and the result folders' own.)
- 00:54 to 00:58 the rendered bones hash looked into: from t = 4 s, 144 of 342 bones differ, every one a finger bone of either hand
  or a child of one (indices 23 to 123 and 154, in groups of three to six), by up to 6.23 cm, the same at every later checkpoint.
  With `-Tune "poses.fingers.weight=0"` the binary of `18a241d` and today's give the same bones hash, `8b253131`: the binary reaches
  the rendered bones through the finger poses only. `FSandboxFingerRig`, `UpdateFingers` and the animation instance's proxy were
  read for an uninitialised value and none was seen; the mesh always ticks its pose. Not found within the time given to it: a
  pitfall in `docs/pitfalls.md` (measuring) and an item of the report. HEAD's Source built again after the trial (`BUILD OK`).
- 01:00 step 8, the documents (`49fc558`): E20 (every way out of each state), E39 (the hair fields). 01:04 step 9 (`8dc045b`):
  A23 (the gaze toward a point once) and A27 (one give of the struck part for both flinches); the suite 311 the same.
- 01:05 the rendered bones hash's cause, put forward by a reader of the code and measured: the renderer lowers the body mesh's
  level of detail once it lies, the finger bones drop out and keep the pose of that frame, mid-blend. On today's binary the
  rendered run gives `e15a4382`, with `-CVars "r.SkeletalMeshLODBias=-10"` `c57203f7`, the headless run's own bones hash
  (`audit_before`). The pitfall says so; forcing the level of detail in rendered runs is a change of what they measure, for the
  owner (report).
- 01:10 step 10: C12 (a job whose file cannot be read gets its done marker, code 2, at once; tried on a pool of one process with
  a job of broken JSON: `.done` = 2 within 6 s), E31, E36, E37 (the room spec's fields). Build, tests, the suite 311 the same.
  C13 is no crash (a JSON null is a value object); A39 left (every bone name in the controller is literal, A34).
- 01:12 the Claude Docs tabs (Tab 1, Active ragdoll 2, Decisions) brought in step with `a8955d7` by a background reader, every
  passage read back: the PRD's Status of this audit and the eighth window's, decisions 230 to 248, R4's way on.
- 01:14 step 11: A26 (one `MergeTurn` for ten copies, the two that normalised a new entry keep doing so) and A31 (the support's
  axes as one lambda, four sites). Build, tests, the suite 311 the same.
- 01:16 drafting the report, every item of the "comments only" row checked at HEAD: A47 (a) (the carry's "never pushed down",
  its damping and a cap of 0) and A48/F5 (9.81 beside the world's 980) had been marked done and were not; written now (step 12).
- 01:19 step 13: A44 to A46 (in the bugs row with nothing said of them; not done until now). Build, tests, the suite 311 the same.
  Every other "done" of findings.md checked at HEAD: B1, B2, C1 (b), C2, the D rows and the comments are in the code.
- 01:15 to 01:20 the whole code diff (`18a241d..e3d7459`, 57 files) read by a reader who did not write it: no defect; one note
  (`film-pair.ps1` refuses a default tag from a file name with spaces, with a message saying to pass `-Tag`).
- 01:23 step 14: A33 (the pelvis assist's lookup, twelve copies; the feet anchored where they stand, six; the capture point moved
  by a held push, five). Build, tests, the suite 311 the same. The report drafted (`report.md`).
- 01:27 step 15: A36 (`FSandboxClipPose`'s `Pelvis` track was `BodyTracks[0]` made from the same bone, `AddBody(PelvisBone,
  NAME_None)`: dropped, the three samplers one) and A37 (the knee's straight and bent sines declared once, `Evaluate`'s two turn
  loops one). Build, tests, the suite 311 the same.
- 01:24 to 01:28 every changed sentence of the documents checked against the code by a reader who did not write them: four wrong
  or misleading and one small (the free heel is `struggle_leg_in_cm` too; the clavicle's cap 0.98; `npc_body_old.json` has the
  flat hands as well; the stagger's second blow is the face's too; a hand carrying while falling held up is flat). Verified and
  put right (step 16).
- 01:32 step 17: A32 (an attempt's beginning, a roll's, a clip's, the table's, in `BeginAttemptHolds`; the eased test's hit in
  `IsHitOverInState`), E26's units. Build, tests, the suite 311 the same.
- 01:32 to 01:48 `bench.ps1 -Hashes -Label audit_late -Against audit_before` (every C++ step to 17): SAME, 1951 of 1951 runs and
  files with the same hashes, 25 of 25 verdicts; this build gives the rendered run's bones hash of `audit_before`, `56f943c3`, as
  well (the level of detail's frame fell where it did then).
- 01:51 step 18: C9 in part (one list of the hands for the expectations, where each of six loops copied the rig's). Build, tests, the suite 311 the same.
- 01:56 step 19: the rest of A32 (how long and how hard hands held a body getting up, three copies, `MeasureGetUpHolds`). Build, tests, the suite 311 the same. Three readers check `Config/Tuning/README.md` (two halves) and `Scenarios/README.md` against the code.
- 01:56 the first half of `Config/Tuning/README.md` held against the code by a reader: six rows wrong, each checked in the code and put right (step 20): the event guard rises only with `guard_graded` 0 (1 in the files); the struggle's pause comes after an attempt; the face hold takes `palm_hold_s` and holds a blow from behind with the files' values; the clip also stops while the trunk rises from a tabletop; the brace not while lying or falling; the one-foot stand looks at one foot only; the carry's damping (A47).
- 01:57 the second half of `Config/Tuning/README.md` held against the code: three rows wrong, checked and put right (step 21): the fall by the pelvis's drop counts from the lowered height and `lower_max_cm` only bounds the legs' solve; `straight_step_foot`'s 0 and its 5 cm for a chosen step; `mesh_fit`'s ball (the ellipsoid's volume).
- 01:58 `Scenarios/README.md` held against the code: six claims wrong and three small, checked and put right (step 22): the energy of a body under control watched only while it falls or lies; `measures` cannot bound `checks`, `performance`, `renderer`, `xr`; upright includes staggering; a room's movable furniture is a scenario's prop; `all_events_applied` fails an event that cannot act; `max_foot_target_error_cm` with no foot left; a column's name, a max named among sums, a push of under 1.5 frames.
- 02:00 `docs/fast-checks.md`'s as-built sections held against the tools: five claims put right (step 23): the kept assets are six, the grooms and the outfit among them; a tool alone and the stand on three seeds go to a live pool's queue; a pool process also leaves when `pool.json` is gone for 2 s; the fingerprint holds the list of kept assets, not the assets; `clean-saved.ps1` stops the pool too. Section 10's row on the fingerprint is the 27 November audit's record and is left (the code's comment and section 12 say what was built). The Fast checks tab is to follow.
- 02:03 CLAUDE.md, `Specs/README.md` and the tools' help held against the code by two readers; what each found checked and put right (step 24, comments and text only): L3's palm and six of R3's fall switches are on, not at 0; film-pair's example compared two equal halves (the struggle is on, and its scenario sets it to 0 at t=0): now `fall.curl` on `hit_chest_200_falls`; `metahuman-outfit`'s brow and hair lines need `-DressDefault`; `metahuman`'s steps and `metahuman-head`'s default and inputs; film's camera looks at the origin; the stand's movable room; scenario's `process.log` under a pool and the overlay's `capture` (also in play); knockdowns' `-ByHand` folder; checks' quick folder; bake-lighting's exit codes; the physics spec's refused keys, the template's material, the table at 75 cm, the motion library's required fields and refusals. Left: help comments that leave out parameters (listed in findings) and smaller ones (`fetch-stock-content`, `pool -Processes` capped at 9, `sweep`'s 'see below', `clean-saved -DryRun`).
- 02:08 `docs/pitfalls.md`'s present-tense claims held against the code: six put right (step 25): the shapes' overlap is `SandboxShapes::OverlapTest`; three values said as today's were the values when found (the fall's start, the catch's torque cap, the strike's full speed 4.5 m/s); the clock is read by the runner and the queue too, to measure; `drop_metahuman` drops today's body's stock asset. `docs/PRD.md`'s Status gets a paragraph on this audit.
- 02:22 `bench.ps1 -Hashes -Label audit_mid2 -Against audit_before` (after step 25): SAME, 1951 of 1951 runs and files, verdicts 25 of 25, the rendered run's bones hash included this time (992 s). Step 26: the public headers' comments held against the code by a reader, 27 checked and put right (comments only): `TellHolds` (the holds are read: the kept push, the drag, the carry, the struggle, the held arms, commands), `TellSeen` (only perception is gated), `Carry` (a hit takes a share by its impulse), the get-up (the carry leads, not the assist), `IsStepNeeded`'s three cases, `MuscleScale`, `EventHitNs`, `bAsked`, the arbiter's users, a misplaced comment, `StrugglePulledS`, a lowering's "commanded up"; the tuning header (the carry a second non-physical force, the GetUp state, the punch that knocks down, `Match` and `TablePush` that no longer exist); `SetTargetPose` (an unlisted bone keeps its target), `ClearLimbSettings` (the end's range stays); the pawn and the hand. Build, tests, the suite 311 the same.
- 02:26 step 27: `docs/active-ragdoll.md` and `docs/natural-body.md`'s present-tense claims of what is on held against the files by a reader; the status cells put right by an addition, the dated text kept: R3's catch, head, palms and turn on as L5's landing (174); R10's struggle on (72 (e)); L3 done and on (170); L7's graded guard on (215); L8's session (193); the fall's tilt 30; `start_order` 1 (175); C41 to C44 on (170), the head's cover done (165); the assist a lasting part of the body (237). The "Today" paragraphs of each part's plan are the body before it and are left. `Config/Tuning/README.md`'s standing row names the step beyond reach.
- 02:27 step 28: `docs/PRD.md` beyond its Status held against the files by a reader, put right by additions with the dated text kept: the L1 to L8 table (L3, L5, L6 on; L7's graded guard; L8's session; L2's cell cut off since 30 November); FR-46's kick in the headset; FR-54's groin; FR-55's hand to the face and graded guard; FR-58's catch on with L5; the plugins; `Content/Imported` not made; the assist a lasting exception and the led clip the second; nine pairs that do not collide, not four; the mass ratio the collarbones break; the event types added since; `shot`, `perf`, `package`.
- 02:31 step 29: the other modules' headers held against the code by a reader (31 found); fifteen checked and put right, comments only: the tracked hand's velocity (the pose difference with the files' share 0, and the play space's), upright includes staggering, the get-up start's fixed 0.6 s, the viewer's source, the play session's perception told every frame, the kick's chamber, the head's travel as a box's diagonal, the recorded head from the first frame, `bLeft`, props of several boxes, the tally's sizes, the natural measure's window, the pool's two more reasons to leave, the store's revision at `ResetForRun`, the joints' softness from the spec. The rest are small (an effector name list, a step's z ignored and the like). Build, tests, the suite 311 the same.
- 02:33 step 30: the tab sync's agent found a backspace in `docs/PRD.md`'s new Status paragraph (a `\b` read as an escape when it was written); put right (434d9f4) and every file and commit message of the audit scanned: no other. `Tools\check-links.ps1` refuses a control character in a document (a tab allowed), tried on a file with one; CLAUDE.md's heredoc pitfall says what happened (the first try at the check wrote control characters into the script the same way, and was taken back).
- 02:37 step 31: the controller's own comments held against the code by three readers (a third each): 25 checked and put right, comments only: the fall run begun by `fall.crouch` too; the protective pose and the cover for any struck place, not the head alone (five comments); the table's push by parts and `getup.table_push`, a name that never was (six comments, the header's too); `lift_cap_share` 0.9, not 0; the release after a turned-back attempt over `lower_release_s`; where the clip stops; the assist back after a get-up; the swing's ease; the cover's palms let go for a struggle, not an offered hand; the fall-hurt hold; fear's gate; the face hold's guard; the groin's point; the matcher's window over a surface; the start's order with the knees; the table palm's elbow; plain falls forward; a limb's radius. Two JSON text fields: `Specs/motion_library.json` named `getup.match`, `breath_sit_chair` said the sitting breath was switched on for itself. Build, tests, the suite 311 the same.
- 02:41 step 32: the runner's, the stage's, the session's and the other modules' .cpp comments held against the code by two readers: seventeen checked and put right, comments only (`series.csv`'s decision margin is not its last column; `getup.match` named twice in the runner; five checks always run, not four; the stagger's hold stays; the face rig's mesh by its path; the viewer read by fear and staying down; the arm blend asked for by several arms, not the guard's alone, in the animation instance and in CLAUDE.md's pitfall; the neck's joints in the pose rig; the hull's turn; a recording's twelve numbers; the buzz of either controller; the hand's cap at 10 cm; the table palm's fade). Build, tests, the suite 311 the same, the documents' check OK. A fresh reader has the code diff since `e3d7459` (steps 12 on).
- 02:47 step 33: the code diff of steps 12 on (and 9 to 11 again) read by a fresh reader given the code: no defect; its two notes taken (a comment true only at today's values; the archive's scope line of the documents' check). The Python docstrings held against the scripts: seven put right (which steps skip, texout, skin, export, the inputs, the outfit's copy). `docs/testing.md`'s Policy: the hashes' contents, `Saved\RunHashes`, the last baseline, the contents list's end. Found by it: this audit's `audit_before` wrote over the 28 November audit's baseline and bench of that name (its close `audit_after` and `n2end` keep the same hashes): a pitfall, and a row for the owner. Build, tests, the suite 311 the same.
- 02:59 step 34: two readers hunted for traps of their kind, the C++'s (pointers into containers that grow, divisions, state kept between the runs of a process, lifetimes) and PowerShell 5.1's. Put right: `SetClipPose` kept a pointer into the controller's map of clips across `HoldClip`, which reads a clip not read before into that map and may move every clip in it, then read the clip before through it (a lead that goes on from a lead; found again after the hold now; `Saved\Films\r4w_k_a15_u15`'s chained walk the same hashes on both builds, `bodies=6fde77b4 bones=0347e10a`, its join taken); the pose database's cache of a process is keyed by the mesh too (a database holds that mesh's bone indices; no run reads one on another mesh today); `clean-saved.ps1` died at the first folder with a file in use (rd's stderr under Stop: no verdict, no result, the rest left; a locked file in a folder now counted, tried by hand); `check-links.ps1` read a document of one line by its characters (tried: a broken link in one is found); `push-matrix.ps1`, `knockdowns.ps1` and `kick-table.ps1` refuse values that round to one run's name (`-Impulses "24.5,25"` was one run judged twice); `recording-report.ps1 -Name "*"` emptied every report. Build, tests, the suite 311 the same.
- 03:20 bench `audit_mid3` after step 34: 1950 of 1951 the same, the one the rendered run's bones hash by the build (bodies `ed0cef06` the same; the pitfall of the level of detail), verdicts 24 of 25 by that line. Step 35: a reader of the other C++ files found no bug a run reaches, and four that wait for a value or a failure no run has; each closed where it lies: the pose database refuses a count no file of its size holds and a clip index out of its list (a corrupt file asserted or read past the end); the carry's reported upward force is not clamped by a vertical cap of 0, which the engine reads as none (`getup.carry_max_up_weights` 2 in the files; nothing sets 0); the walk demo stops if a take could not make the hands anew instead of reading a null; the rig stops a recording whose effectors could not all be made anew (every later frame would be read askew). Build, tests, the suite 311 the same, the walk in the room 10 of 10, its replay 18 of 18.
- 03:24 step 36: F4 of the owner's list closed the way it recommended (warn): a live change of a text value alone (the idle's clip, the motion library, the fall's clips) was dropped with no word; `HasSameTexts` tells it and the controller logs a warning (the tuning's unit test holds that a clip's path alone leaves the numbers the same and the texts not). A scan of the code for functions nothing calls and tuning values nothing reads after they are read: none. Build, 69 tests, the suite 311 the same.
- 03:33 step 37: a fresh reader of steps 34 to 36's code found one defect, mine: step 35's change to `FSandboxCarry::ForceOn` was wrong. Physics Control reads a per-axis `MaxForceMultiplier` of 0 as no force on that axis (`PhysicsControlComponentImpl.cpp`, 658: spring and damping 0; its header: "zero means zero force"); only a `MaxForce` of 0 is no cap. So `getup.carry_max_up_weights` 0 is no vertical pull at all, and the old clamp to 0 said what the engine does: the hunk taken back whole. The same wrong claim, from finding A47, had gone into `SandboxCarry.h` (step 12) and the tuning README's carry row (step 20): both say now what the engine does; the owner's row A47 (b) too. Read in the engine's source, not taken from the finding. A pitfall for the clip map's pointer (muscles and poses). Build, tests, the suite 311 the same, the documents' check OK.
- 03:46 step 38: the final review, the whole diff since `18a241d` given as code to two fresh readers, the tools' and the C++'s. The tools': no defect; taken from its notes: `swing-lag.ps1`'s error line covers a person's replayed recording too, not the scripted swings alone; `natural.ps1`'s `$out =Join-Path` spaced. Its note that `GRAB PULLS` says OK with a failed `PULL TABLE` under `-Enforce` is the design (two lines, two verdicts; the JSON's `ok` is both since step 7). The session's checks: `play -Smoke` 15 of 15, `-Demo -Grab` OK, record-replay 12 of 12, `-Perception` 12 of 12, `-Takes` 3 of 3; `swing-lag` with its defaults as before. The C++ reader's report waits.
- 03:50 step 39: the C++ reader of the whole diff: nothing that changes a run by a bit, every helper and removed branch traced call site by call site; one comment against its code put right (the get-up's in the controller's header: where the led clip stops); its note on a session's replay (perception and the laid pose written as the session had them) is step 7's fix, a replay of such a session now runs as the session did, the one tool result changed on purpose (report, section 2). Build, tests, the suite 311 the same.
- 04:00 step 40: two more readers. The engine's settings and the modules' build files held against the engine: every setting name the engine knows; five comments put right (the start map and when a room is opened; the 90 Hz frame is fixed by the command line and `SetFixedDeltaTime`, the file sets the substeps; a rendered process keeps no assets; the editor module builds physics assets and room maps and dumps bones, it imports nothing; the grooms are the brows and the haircut, also in `ScenarioSpec.h`). The Python scripts of the MetaHuman, head and hair pipeline: seven faults a run can reach (a build that cannot run empties the grooms first; steps that report ok after a failure; a stale body colour from an earlier bake), none edited: the pipeline rebuilds the character's assets and is not run in this audit, and the first fix's order may change which grooms are held; three rows for the owner with the reader's fixes. Build, tests, the suite 311 the same.
- 04:26 close: `build.ps1 -Rebuild` OK (78.7 s, 0 warnings), 69 tests, the suite 310 of 311 with every hash of `audit_before`, `bench.ps1 -Hashes -Against audit_before -Label audit_final` SAME (1951 of 1951, verdicts 25 of 25, 992 s; the rendered run gave the bones hash of `audit_before` on this build), `play -Smoke` 15 of 15, `-Demo -Walk -Room` 10 of 10, record-replay 12 of 12, `-Walk` 18 of 18, the documents' check OK, the bootstrap 16 of 16 in 200.7 s. The journal's entry in `docs/testing.md`; the PRD's Status (the audit's paragraph, the bootstrap's figure); the report's section 2.
- 04:32 step 41: two readers after the close: the rule of authority (CLAUDE.md, `docs/active-ragdoll.md` section 5 and FR-33) and how `docs/natural-body.md` says each criterion is read, each claim checked in the code and the files before a word changed. Authority, by additions: the carry's spring never pulls down, its damping can; a standing body's assist has no cap in the files (150 N*m in a stagger is the cap decision 237 names); a flinch keeps the assist's upright springs; a hit in the get-up takes the carry in proportion (decision 20, as built), and a hit is to take a lead at once (decision 245) but today a lead's share yields as a fading carry's and no state ends the lead (`IsClipLed` reads no state; `EnterState` releases no clip), R4's next step; the get-up's release runs on in the state after it. Natural body: C18 and C19's keys as read, C20 judged per seed (the least of three), C25 over the suite but `measure_*`, `tune_*` and passive runs, C28 and C29 as the pull table reads them, the scenarios built since 28 November, the punch's scenario name, the register's place. For the owner: C3 reads the ankle without the foot's scale 0.98 (a table figure, not changed). The documents' check OK.
- 04:38 step 42: `CLAUDE.md`'s commands table held row by row against the scripts by a fresh reader (the names are the documents' check's; this was what each option does): one wrong, the walk's replay has ten checks since the kick by Y is on in the files (`tools.headset.kick` 1, decision 84), not nine; two put more exactly (the headset's refusal: up 30 s and ready or standby; the grab demo's slap and kick). Every other row as the scripts do it. The documents' check OK.
- 04:42 step 43: two readers on what says built and not built: `docs/PRD.md`'s milestones from M4 and `docs/fast-checks.md`'s requirements, each claim checked in the code and the files. The PRD, by dated additions: the kick in the headset (Y, `tools.headset.kick` 1); one hand on a rising body closed by R2 (`grab_getup_held` passes, `getup.pressed_*` gone); which proposed scenarios were made; L2's films answered (decisions 115 to 126); L4's two halves done (142, 190); L6's roll's start, staged roll and first second on (177, 194 and 195, 197). Fast checks: one dated as-built paragraph after its state (SP-0 to SP-4 and SP-6 built, SP-5 in part, SP-7 to SP-12 no code; what its "today" of 27 November no longer is), not ten notes in the plan's text. The documents' check OK.
- 04:47 step 44: the two formats' documents held against the code that reads them, by two fresh readers, each finding checked before a word changed. `Scenarios/README.md`: the hands are told to the body every frame (`TellBodyWhatMoves`, with or without perception; the foot and things only with it), the player's capsule is told as a viewer, `end_when_standing_s` counts an event over at `t` plus `duration_s` (paths and clip rates not counted), `at_bone` needs a key after the first (`ShiftPath`), the grooms are brows and haircut and the files list them, `pose_prior` is active control only. `Specs/README.md`: a clip's `lies` decides with `getup.roll` on (1) which clips the matcher may choose, not only reports; the tests name an asset by its file; the pelvis group holds the rig's pelvis; the pose prior's set fields; the hair material's keys and the density's noise. Every scenario and spec file uses only keys the code reads (but `description` and `comment`, ignored). The documents' check OK.
