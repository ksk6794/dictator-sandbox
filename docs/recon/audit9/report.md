# Audit 9: the report

The owner's task of 2 December 2026, 23:27: eight hours alone, audit the architecture, the code and the documents, then put right
what was found, with not one bit of the ragdoll's behaviour changed (the bodies and bones hashes of every run, every tool's
verdict and the tables' figures as they were). Begun at `18a241d`; 165 findings in six areas (`findings_a.md` to `findings_f.md`),
sorted in `findings.md` with what became of each; the journal in `plan.md`.

## 1. What was put right, by area

**The body (`SandboxBody`).** Dead branches removed where they cannot run (the get-up's `bLed`, always true; the fall sign's
check that cannot hold; an unused clip accessor, include and parameter). Copies written once, the same operations in the same
order: the rest test, "places the limb itself", the plank rule, the fall's catch pole and arm length, the trunk surface, the gaze
toward a point, the struck part's give for both flinches, the merge of a bone's turn (ten copies), the projection onto the
support's axes, the pelvis assist's lookup (twelve), the anchoring of the feet (six), the capture point moved by a held push
(five). The engine's units (`1e4`, Chaos's drive scale 1.5, a spring as Physics Control's strength) in one header,
`SandboxCore/Public/SandboxUnits.h`, for the controller, the carry, the grab and the world spring. Latent bugs no run reaches:
`SetClipPose`'s yaw without the pelvis; `UpdateWeight`'s early return that kept a frame's pushes; the cover's palms given
near-zero ways; the pose database's `Init` that appended. One that a run reaches without a sign: `SetClipPose` kept a pointer
into the map of clips across a read that may add to it and move every clip, then read the clip before through it (a lead that
goes on from a lead; R4's chained walks); found after the read now, and the chained walk of `r4w_k_a15_u15` gives the same
hashes on both builds. Guards where no run goes today: a corrupt pose database (an impossible count, a clip index out of
range) refused instead of read. A live change of a clip's path alone (F4) is said in the log instead of dropped in silence, and the tuning's test
holds it. Comments that said what the code no longer does.

**The player side, the runner and the generator.** A headset rig that cannot be made is tried once, not 90 times a second; a
tuning override must hold a digit (`x=-` was read as 0); a session's replay perceives only if the session did and is not laid
down; numbers and booleans in scenario files are checked as such; the queue gives a job it cannot read its done marker at once
(a tool waited for it to its time limit); the hand's and the pawn's penetration walk, the strike share and a scenario's path
resolved once; the generator logs under `LogSandbox`; the walk demo stops on a take that lost its hands instead of reading a
null, and the rig stops a recording whose effectors could not all be made anew; the pose database a process keeps is keyed by the mesh whose bones it
indexes.

**The tools.** Error paths that printed no verdict or a wrong one: `kick-table` (an unknown way), `natural` (no seeds' result),
`suite` (a known failure that gave no result counted as one), `baseline` (two empty hashes taken as the same), `grab-pulls` (`ok`
with a broken table under `-Enforce`), `knockdowns` (`-Film` with `-CVars` filmed runs without them), `sweep` and `swing-lag`
(the error line first). A label or tag that becomes a folder is checked (`..\` reached outside `Saved`); nested calls take
`-NoProfile`; `metahuman-outfit.ps1 -Quality` (the build was MEDIUM for a character built at HIGH); one CSV reader and one median
in `common.ps1`; unused Python imports. Windows PowerShell 5.1's traps, by a reader who tried each: `clean-saved` died at the
first folder with a file in use (no verdict, the rest left on disk); `check-links` read a one-line document by its characters;
`push-matrix`, `knockdowns` and `kick-table` refuse values that round to one run's name (24.5 and 25 N*s were one run judged
twice); `recording-report -Name "*"` emptied every report.

**The documents.** `CLAUDE.md`'s "In short" cut to a paragraph; its rules name the second authority exception (a led clip),
Epic's post-process blueprint, the pawn's console commands; its layout and commands name what exists. `docs/PRD.md`'s Status
brought to decisions 241 to 248 and the head (the Claude Docs tabs brought in step with `a8955d7`, and again after every later change, last with `0fce6b3`). `Config/Tuning/README.md`,
`Scenarios/README.md` and `Specs/README.md` say what the code does (values, distances, switches said off that are on, the states'
ways out, the hair and room specs' fields, the physics template's requirements). A pitfall: the rendered run's bones hash.
From 01:50, fresh readers held each document that says what the code does against the code, a part each, and every claim
they found wrong was checked in the code before it was changed (steps 20 to 32): `Config/Tuning/README.md` (nine rows: the
event guard rises only with `guard_graded` 0, which is 1 in the files; the face hold's length and blows from behind; where the
get-up's clip stops; the fall by the pelvis's drop), `Scenarios/README.md` (the energy check watches only a body that falls or
lies; `measures` cannot reach four parts of the result; a map's movable furniture is every scenario's prop), `docs/fast-checks.md`'s
as-built pool, `CLAUDE.md` (L3's palm and six of R3's fall switches are on, not at 0; film-pair's example gave two equal halves),
`Specs/README.md`, eleven tools' help, `docs/pitfalls.md`'s present-tense claims, and 27 comments of the body's and the hands'
headers (`TellHolds` said nothing reads the holds; the carry said a hit takes it to 0; the get-up said the assist leads it).
Then what says what is on: `docs/active-ragdoll.md`'s order of work, `docs/natural-body.md` and the PRD's requirements and
design (L3, L5 to L8 done and on, R3's catch on with L5, the struggle on; nine pairs that do not collide, not four; a cell cut
off since 30 November), by additions with the dated text kept; the other modules' headers (15) and the comments of every
.cpp, the controller's by a reader a third each (42 in all: `getup.table_push` and `getup.match`, names that are gone; the cover
of any struck place said to be the head's; `lift_cap_share` said 0; the joint blend said the guard's alone, in CLAUDE.md too).
Last, the rule of authority in CLAUDE.md and `docs/active-ragdoll.md` (a standing body's assist has no cap in the files; a hit in
the get-up takes the carry in proportion, decision 20; a lead yields to hits and no state ends it yet, R4's next step; the
get-up's release runs on in the state after it) and how `docs/natural-body.md` says each criterion is read (C18 to C20, C25,
C28, C29, the scenarios built since), by dated additions. Then every other document that says what is built or what a thing
does, each by a fresh reader and every finding checked in the code before a word changed: CLAUDE.md's commands table (the
walk's replay has ten checks, not nine), the PRD's milestones from M4 (the headset's kick, R2's closing of the one-hand hold,
L2, L4 and L6 done) and `docs/fast-checks.md` (one as-built paragraph: SP-0 to SP-4 and SP-6 built, SP-5 in part, SP-7 to
SP-12 no code), the two formats (`Scenarios/README.md`: the body is told of the hands every frame, `at_bone` needs a second
key; `Specs/README.md`: a clip's `lies` decides with the roll on), `docs/pitfalls.md` (my own clip-map entry was a second copy
of an older one, folded into it; two entries on PowerShell's names made one) and `Config/Tuning/README.md` (eight rows: what
0 means for the carry's caps, `roll_way`, `command_tries`, the guard's conditions and others), the head's procedure in
`docs/testing.md` (one dated paragraph with the commands as run today; CLAUDE.md's example of `metahuman-head.ps1` took the
first wrap and would have brought the old lids back), and the scripts' own comments (twenty in fourteen scripts, comments only).
Last, the unit tests held to whether each can fail (step 51): five could pass over a defect and now cannot (the authority's JSON
with the wrong number of bodies; the joints' anatomy with no spec, a renamed `npc_body` or a misspelt bone; the fingers with a
missing bone read as the root; the contact marks with too few marks; the weight torques' refusal without its zero torques).
And the scenarios' own checks (step 52): every expectation is evaluated (a metric the run does not write fails it); three
scenarios named for steps (`effector_push_chest_steps`, `push_chest_80_steps`, `push_pelvis_80_side_steps`) checked no step and
now ask for one (`min_recovery_steps` 1; they take 2, 4 and 3).
And the tools' verdicts held to whether each can pass over a failure (step 53): `knockdowns.ps1 -ByHand` excused every
failed check of a shove not felled, now only the fall's own (its table the same); `bench.ps1 -Against` said SAME for a tool
the other battery never ran, now it differs. Empty inputs that read as passes refuse (step 54): `getup-seeds.ps1` with no seed,
`repeatability.ps1` with nothing to compare, `check-links.ps1` with no document, `grab-pulls.ps1 -Enforce` with no pull along
the floor.
`Tools\check-links.ps1` now refuses a control character in a document: one had come in by this audit's own script (a
backspace for the `\b` of a path, found by the tabs' sync and put right).

## 2. Proof that the behaviour did not change

- After every step of code: build without warnings, 69 unit tests, the suite against `audit_before`: 311 scenarios with the same
  hashes, 0 changed (every one of steps 1 to 40 that touched code or tools; after the close, the tools' comments of step 48
  the suite again, the same, and those of step 49 the knockdowns, 8 of 8 with the same figures, and a parse of every script).
- `bench.ps1 -Hashes -Against audit_before` (every tool that runs scenarios: 1946 runs, which its save counts, and the 5 files
  the comparison hashes as well, 1951), six times before the close: after the tools' step (`audit_tools1`), after the C++
  refactors (`audit_mid`), after step 17 (`audit_late`: SAME), after step 25 (`audit_mid2`: SAME), after step 34 (`audit_mid3`)
  and at the close (`audit_final`, 04:20: **SAME, 1951 of 1951, verdicts 25 of 25**); and once more after the tools' comments
  of step 48 (`audit_final2`, ended 05:20: 1950 of 1951, the one the rendered run's bones hash with its bodies hash the same, on the binary that
  gave SAME at 04:20), `audit_final3` after the tests of step 51 (06:03) and `audit_final4` after the bench's own comparison was changed in step 53 (06:31): the same, that one hash again. The runs in between that were not SAME differed in one place
  only, the rendered run's bones hash (below), each with every other hash and verdict the same.
- That one: the rendered `hit_chest_200_falls` (`scenario-shot`) has the same bodies hash at every checkpoint; its bones hash
  takes one of two values, moved by a build (a comment line moved it) and between runs of one build as well (the same binary
  gave both, `audit_final` and `audit_final2`). Measured: the renderer lowers the body mesh's level of detail
  once it lies, the finger bones drop out mid-blend and keep that frame's pose. With `-CVars "r.SkeletalMeshLODBias=-10"` the
  rendered run gives the headless run's bones hash, `c57203f7`. No headless run's hash is touched; a film's pictures may show
  the fingers so (`docs/pitfalls.md`, measuring).
- The one fix a run reaches (`SetClipPose`'s pointer, step 34) was run on its own path, a chained led walk, on the build before it
  and after it: the same hashes, `bodies=6fde77b4 bones=0347e10a`.
- The close (04:00 to 04:25): `build.ps1 -Rebuild`, tests, the suite, the bench above, `play.ps1 -Smoke` 15 of 15, `-Demo -Walk
  -Room` 10 of 10, `record-replay.ps1` 12 of 12 and `-Walk` 18 of 18, `check-links.ps1` OK, `bootstrap.ps1` 16 of 16 steps in
  200.7 s, and once more at the end of the window (06:38: 16 of 16 in 205.3 s). Earlier: `-Demo -Grab`, `record-replay.ps1 -Perception` 12 of 12 and `-Takes` 3 of 3. The headset was not run.
- Read by readers who did not write it, given the code: the diff of steps 1 to 11, of steps 12 to 33, of 34 to 36, and at the
  close the whole diff in two halves (the C++, the tools). One defect found, in step 35 (a vertical cap of 0 read as no cap),
  taken back in step 37 with the comments that carried the same wrong claim; the rest notes, taken where they were right.
- Changed on purpose outside the hashes: a session's recording writes the perception and the laid pose as the session had them,
  so the replay of a session opened on a scenario that perceives or lays the body down runs as the session did (it did not); a
  live change of a clip's path alone is said in the log; the tools refuse inputs that did something wrong.

## 3. What was not done, and why

- Refactors left for want of value or time, each wide for no change a reader sees: A30 (one copy `FVector`, the other
  `FVector2D`), A34 (the bone names are literal throughout the controller, so A39's two are left too), B12, B13, the rest of C9,
  C15; D9, D10, D16 and the seeds' median (each tool reads its verdict its own way: a shared one changes printed text); C16,
  B16, A40 (taste); C7 (the copy is what `Summarise` is given).
- C13 is no crash: a JSON `null` is a value object, which the reader refuses.
- `push-matrix.ps1` still counts and prints a "pending" that is always 0 since the recovery step: taking it out changes the
  line the matrix prints.
- The tools' help comments that leave out a parameter whose meaning is not obvious (`-Parallel`, `-TimeoutSec`, `-MaxJointStretchCm`
  and the like in about fifteen scripts): each is in the script's `param()`; adding them all is text for its own sake.
- Two tests that stay weaker than their names: `Body.Tuning.RepoFilesAreValid` and `Interaction.Tuning.RepoFilesAreValid`
  read every value through the same list of names the code reads by, so a name wired to the wrong field passes when the two
  values are equal (reading the files on its own would give the test the same number under the same name: only a test of what
  the field does catches a name wired to the wrong field); `Core.Params.PicksUpEditedFiles` cannot tell a
  file read again from one not noticed (the store says neither).
- The Claude Docs tabs are in step with the files at `0fce6b3` (Tab 1, Natural body, Active ragdoll 2, Fast checks, each
  passage read back); the Decisions tab had nothing to change. `Tools\clean-saved.ps1` ran at the very end (below).

## 4. For the owner

Section 3 of `findings.md` (F4 closed by step 36), with nine found since:

**Every row decided on 3 December 2026** (from 07:20, by Claude under the owner's delegation, decision 249 of `docs/decisions.md`;
the journal is `plan.md`'s last section): the rendered run's level of detail 249; the kick table and the pull table's C29 257; F2,
A's numbers, B15 and F7 261; F3, A5, A20, D21, F11, D24, A48/F5 and the event guard 256 (kept, or done with the work they belong
to); A41 258; A42 254; D23 260; C1 (a) 259; B14 255; A47 (b) 265 (kept); the baselines' names 251; the
MetaHuman pipeline's three rows 264; the scorecard's C3 253; `docs/fast-checks.md`'s rest 262 (SP-11 built) and 263; the far
bounds 252; the verdicts that passed over a failure 250.

| What | Recommendation | What it changes |
| --- | --- | --- |
| The rendered run's bones hash moves with the build and between runs of one build (the fingers at a lower level of detail) | Force the body mesh's level of detail to 0 in rendered scenario runs and films | The rendered runs' bones hashes once (to the headless ones); films show the fingers' pose to the end |
| The kick table fails since decision 238: `kick_28_back_40` gains 47.4 J | Decide the limit: `docs/testing.md`, decision 238's entry, already judged the kick (47.4 J against the table's 40 J, `Tools/kick-table.ps1`; the falls' known gain after a stumble, not the neck's; 3 of 15 nearby kicks fall, one gaining 46.6 J); raise the limit or take it as the falls' part to come | Nothing until decided |
| F2, A's numbers, B15, F7: thresholds and gains with no tuning name | Name the ones a person would tune; keep the rest as commented constants | New public names |
| F3: the internal assist caps at 0.6 of the load where the soles' friction is 0.7 | Read `surface.feet_friction` when that switch is next tried | Trials with `assist.internal_share` on |
| A41: a landed sole is not shifted with a moving support after a swing | Shift it in the settle window | Hashes where something carries the feet just after a landing |
| A42: `bTablePush` set only inside the start blend | Set it outside | None at today's values, but for a table get-up whose start pose could not be read (the warning beside it) |
| A5: with `balance.clip_lead_feet_held` 1 the authority counts springs the solver never gets | Fix with that trial | Figures only, switch at 0 |
| A20, D21, F11: fields always 0 or without a unit | Leave, or remove with the next layout change | Result files' keys |
| D24: the queue's `QUEUE WARNING` lines go to the output stream | Leave (the finding's own advice) | Nothing |
| D23: the friction tool spells the body out | Copy `body` from `stand_npc.json` | That tool's file bytes |
| C1 (a): a session never lays the body down as its scenario asks | Decide whether a session should | What a person sees |
| B14: a take's first frame takes the kick's settle time away | Remove the second calls in `RemakeHandsForTake` (`SandboxPawn.cpp`, the desktop's and the headset foot's), which repeat the earlier ones and zero `SettleLeftS` | The foot after a take, in a person's session |
| A47 (b): `getup.carry_max_up_weights` 0 takes the carry's vertical pull away altogether (Physics Control: a per-axis multiplier of 0 is no force), which the finding took for "no cap" | Refuse 0, or keep it (the README and `SandboxCarry.h` already say what 0 does) | None at today's values |
| A48/F5: the carry counts weight by 9.81 where the world has 9.80 | Leave (commented) | Every carried get-up if changed |
| The task's name `audit_before` was the 28 November audit's: its baseline and bench were written over at 23:30 (its close, `audit_after`, and `n2end` keep the same hashes; `docs/pitfalls.md`, measuring) | Have `baseline.ps1 -Save`, `suite.ps1 -SaveBaseline` and `bench.ps1 -Label` refuse a name in use without `-Force` | Those tools' behaviour on a name in use (a refusal where they wrote over) |
| The MetaHuman pipeline (`Tools/python`, read on 3 December, not run: it rebuilds the character's assets): `metahuman_build.py` empties the build's `Grooms` folder before it asks whether the character can be built, so a build that cannot run (a failed cloud rig) leaves the current build without brows and hair | Ask `can_build_meta_human` first; try it on a copy (`metahuman-head.ps1 -Name <copy> -From SandboxNPC70W -Steps copy`, then `metahuman.ps1 -Name <copy> -Steps build`), since opening the character for editing may hold grooms the clearing now removes | The build's order; nothing until a build fails |
| The same pipeline's steps that report ok after a failure: `metahuman_build.py`'s build is judged by any skeletal mesh under the folder (the old build's pass), `metahuman_outfit.py`'s build is never checked, `metahuman_head.py`'s exports ignore `run_asset_export_task`'s answer and `texout` is ok with no texture written, `hair_import.py` checks a groom the import before left, `metahuman_outfit_color.py` passes a colour name no material has | Require a face mesh newer than the step's start, a true export, written textures, `imported_object_paths`; raise on a name coloured nowhere | A failed step says so; tried on a copy first |
| `head_bake.py` leaves a `T_Body_BC.png` of an earlier run in its folder, and `metahuman_head.py -Steps skin` sets any it finds as the body's colour | Delete it when this run does not write one (unless keeping the body's colour across bakes is wanted) | The body's colour after a bake in the delivery's tone followed by another |
| The scorecard's C3 reads the ankle's stiffness as `muscles.legs.stiffness_nm_per_rad` (800) without the foot joint's `stiffness_scale` 0.98 (784 N·m/rad), where C4 applies its joint's scale (`Tools/natural.ps1`) | Apply the scale | C3's figure in every scorecard by 2% |
| `docs/fast-checks.md`: SP-5 is built in part (the pool stopped before a build; nothing waits for other engine processes; that a build does not start the pool again is decision 13), SP-7 to SP-12 have no code | Say which of the rest of stage 2 and stage 3 to build, or close them | Nothing in a run; how long the loop takes |
| Scenario bounds far from what is measured, which no likely regression would cross: decision 15's 439 N·m command jump on the guard scenarios (1.9 to 9.3 measured) and on the light pushes (12 to 13); `target_step_max_deg` 94 and 110 against 5 and 15; struck displacement and impulse minimums 28 to 101 times under their figures; `strike_punch_forearm` takes 8 steps with only a minimum of 1; `max_stance_error_cm` 8 where 0.1 to 1.4 is measured; and `vr_room_perf` bounds no time, `impulse_passive` and `hang_npc_hand` nothing of their own (the list: `docs/recon/audit9/plan.md`, step 52) | Set each at about 1.5 to 2 times its figure where it is meant to catch a change; keep decision 15's cap as the suite's ceiling and give the guard scenarios their own | Which changes the suite catches; no run |
| Tool verdicts that can pass over a failure, each with a cost to change: a `known_failure` scenario is excused whichever check fails (`grab_pull_along_wrist` fails `fell` only today); the suite drops a whole-set limit no result measured (right for `-Filter face*`, whose scenes have no joints to stretch; wrong if the runner renamed the field); `natural.ps1` reads C25 from the latest suite of the files' values whatever its own `-Tune` (the row says the suite's time since step 55); `film.ps1` passes with one picture of several (since step 56 it warns of each time it has no picture for, and of times past the run's end, which the runner takes at its last frame); and `push-matrix.ps1` with no `-Enforce` among the impulses says OK over rows it only reports (an `-Enforce` of none may be meant: a matrix reported, not judged; the other empty inputs refuse since step 54) | Name the checks a known failure may fail; refuse a limit measured nowhere unless every scenario has no such body; make the runner refuse a shot time past the run's end; say "reported, not judged" in the matrix's verdict when nothing is enforced | Verdicts on those paths only; no run |
| The pull table's C29 (decision 85, judged with `grab-pulls.ps1 -Enforce`): 1 of 17 pulls along the floor at 1 m/s falls (`grab_upperarm_l_front_010`), and did so at `18a241d` before the audit (the `audit_before` bench's table); `docs/testing.md` last wrote 0 of 17 in the eighth window (2 December, 01:27). Not looked into: which change since did it would be a bisection over the runs | Find the change by `baseline.ps1 -CompareRuns` over the commits of 2 December, then decide as for the kick table | What `-Enforce` says; no run |
| The event guard (`perception.guard`, `guard_both`, `guard_reach_cm`, `guard_near_cm` and the rest) acts only with `perception.guard_graded` 0; the graded guard is 1 since decision 215 | Once the graded guard is final, decide whether the event guard and its values go; until then the tuning README says they are idle | None until removed; removing them takes names out of `body.json` |
