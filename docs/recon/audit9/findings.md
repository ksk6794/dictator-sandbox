# Audit 9: the findings brought together and sorted

Six areas, 165 findings (`findings_a.md` 48, `findings_b.md` 16, `findings_c.md` 16, `findings_d.md` 24, `findings_e.md` 48,
`findings_f.md` 13), each confirmed by its agent against the code (the six agents could not write files; their reports are saved
here as they gave them). Sorted here by what is done with each: first what is safe and useful, then the refactors that touch code
the runs reach, then what is the owner's. The column "Done" is filled in as the steps go (the commit, or why not).

## 1. Safe and useful: documents, comments, dead code, bugs in paths no run reaches

| Group | Findings | Why safe | Done |
| --- | --- | --- | --- |
| The documents that say a switch is off when it is on, or values the files do not have | E1 to E7, E17 to E19, E22 | documents only | `cde0966` |
| The documents' stale state and missing pieces (decisions 241 to 248 and the head switch in the Status; "Next: L8"; the suite's figures) | E8 to E16, E20, E21, E23 to E48 | documents only | `cde0966`: E8 to E16, E21, E23, E24, E26 (tools.json), E27, E28, E30, E33 to E35, E38, E40 to E48 (E14 with "In short"); E29 was there already (`prop_move` and `step` are described further down). Then `ced642c` (E25, E32), `49fc558` (E20, E39) and step 10 (E31, E36, E37). E26's units in step 17 (`getup.rate`, `poses.idle.*`) |
| The rules of `CLAUDE.md` put in words the code keeps (Epic's post-process blueprint, the pawn's console commands, the time key `t`, the Layout's missing names) | F1, F8, F12, F13 | documents only | `cde0966`, `fbfca91` (SandboxUnits.h named) |
| Comments in code that say what the code no longer does | A6 to A15, A47 (a), A48/F5 (documented), B6 to B9, C3 to C6, D4, D5, smaller items of A | comments only | `b18fba2`, `a218443`; D4, D5 `494af0f`; A47 (a) and A48/F5 only in step 12 (marked done here before they were: found when the report was drafted) |
| Dead code: branches that never run, members nothing reads, an unused include and parameter | A1, A4, A16 to A19, A21, A22, B5, C7, D17 | the same arithmetic; branches removed only where they cannot run | `b18fba2` (A1, A4, A16 to A19, A21, A22), `a218443` (B5), `494af0f` (D17); C7 not done (the copy is what `Summarise` is given and sorts; the member is kept) |
| Bugs in paths no scenario reaches | B1 (the headset's rig tried 90 times a second), B2 (`-Tune x=-` read as 0), C1 (b) (a session's replay keeps `laid_deg` and the scenario's `perception`), C2 (booleans taken as numbers in expectations), C12, C13, A43 to A46 | only malformed input, sessions, or states no run reaches || `a218443` (B1, B2, C1 (b), C2), `b18fba2` (A43); A44 to A46 in step 13 (listed here and not done until then: the push collected is cleared on the early return, the cover's palms keep their default ways when the trunk's cannot be had, the pose database resets its joints); C12 in step 10 (a job that cannot be read gets its done marker, code 2, at once); C13 not a crash (a JSON null is a value of its own, which `TryGetString` refuses) |
| Tool bugs on error paths | D1, D2, D6, D15, D18, D19, D20, D22 | verdicts of passing runs unchanged | `494af0f` |
| Tool quality | D3 (`-Quality` for the outfit's build), D7, D8, D14 | no input of the engine changes | `494af0f` |
| Code quality | C14/F10 (`LogSandbox`), C16, A38, B16, A39, A40 | no arithmetic changes | `a218443` (C14/F10), `b18fba2` (A38); C16, B16, A39, A40 not done (taste or a wide edit for no reader) |

## 2. Refactors of code the runs reach (each by itself, the suite against `audit_before`)

| Findings | What | Risk | Done |
| --- | --- | --- | --- |
| A2, A3, A29 | the controller's rest test, the "places the limb itself" predicate, the plank rule: one copy each | none: the same operations in the same order | `74824e1` |
| A35, B4, F6 | the engine's drive scale and the strength conversion: one copy in `SandboxCore` | none: the same expressions | `74824e1` (`SandboxUnits.h`; B4's "`Attach` calls `SetHold`" not done) |
| B3, B11, C8 | the penetration walk of the hand and the pawn, the strike share, the scenario path | none: the same queries and expressions | `74824e1` (C8's `ScreenshotFrames` left: one in each subsystem) |
| D9 to D12, D16 | the tools' copied helpers into `common.ps1` | none if word for word; held by `bench.ps1 -Hashes` | D11, D12 (bench's and grab-pulls' medians) in the step after `fbfca91`; D9, D10, D16 and the seeds' median left (each tool reads its verdict or its median its own way; a shared one changes printed text) |
| A23 to A28, A30 to A34, A36, A37, B12, B13, C9, C15 | the larger refactors of the controller and the runner | none if the order is kept; each is wide, done only as time allows | `fbfca91`: A24, A25, A28; `8dc045b`: A23, A27; step 11: A26, A31; step 14: A33 (`FindPelvisAssist`, `AnchorFeet`, `CaptureWithHeldPush`); step 15: A36 (the pelvis's own track was `BodyTracks[0]`, built from the same bone: dropped; one sampler), A37 (the knee's two sines once, the two turn loops of `Evaluate` one); step 17: A32 (`BeginAttemptHolds`, `IsHitOverInState`; step 19: the hold measure, `MeasureGetUpHolds`); step 18: C9 in part (the expectations' six loops over the hands read one list, not a copy each; the checks' order kept); A30 left (one copy is `FVector`, the other `FVector2D`); the rest left: wide edits of the controller, the runner's `Finish` and the animation instance for no change a reader sees |

## 3. The owner's (into the report, not done)

| Findings | Why |
| --- | --- |
| F2, A's list of behaviour numbers, B15, F7 | Each needs a new tuning name, a public name: the owner's choice whether they are tuning or fixed design constants |
| F3 | Reading `surface.feet_friction` (0.7) where the code has 0.6 would change trials with `assist.internal_share` on |
| A41 | Moves hashes where something carries the feet just after a landing |
| A42 | Setting `bTablePush` outside the blend changes get-ups whose start pose could not be read |
| A5 | The authority's figures with `balance.clip_lead_feet_held` 1 (a trial switch at 0): a measuring fix best made with that trial |
| F4 | A live change of a text value is dropped: making it apply is a change of the hot reload |
| A20, D21, D24, F11 | Result or printed fields that would disappear or be renamed |
| D23 | The friction tool's own scenario: its bytes would change |
| C1 (a) | A session that lays the body down as its scenario asks: a change of what a person sees |
| B14 | The foot's strength after a take in a person's session |
| A47 (b) | Refusing `getup.carry_max_up_weights` 0 |
| A48/F5 | `CarryGravityMps2` 9.81 against the world's 9.80: moves every carried get-up if changed |
