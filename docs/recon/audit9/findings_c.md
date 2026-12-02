# Audit 9, area C: Source/SandboxScenario and Source/SandboxEditor

Written by the area's agent (reading only; saved here by the lead). 16 findings: 3 bugs (C1, C2, C12), 4 doc-code mismatches
(C3 to C6), 2 duplications, 2 needless complexity, 5 quality. No state found to leak between the jobs of one batch process. Every
fix proposed leaves the scenarios' hashes; C9 only if its orders are kept.

| id | file:line | kind | what is wrong, with evidence | proposed fix | risk to hashes |
| --- | --- | --- | --- | --- | --- |
| C1 | SandboxPlaySubsystem.cpp:99, 390-400, 527-533, 572-590; ScenarioRunnerSubsystem.cpp:548, 599-610 | bug | The session never lays the body down (only the runner's private `LayBody` does it for `body.laid_deg`) and never reads `body.perception` (it calls `SetPerceptionAllowed` only with `-PlayPerception`). `SaveRecording` copies the scenario JSON into the replay and rewrites only `events`, `expect` and `end_when_standing_s`, so `laid_deg` and `perception: true` stay: a session started on one of the 83 scenarios with `laid_deg` shows a standing body and its replay lays it down; one of the 12 with `"perception": true` shows a body that does not see, and its replay sees. The header says "Its map, body and camera are used". | (b) In `SaveRecording` remove `laid_deg`/`laid_height_cm` and set `body.perception` to the session's. (a) Or move `LayBody` verbatim to `FScenarioStage` and call it in the session. | none for (b); for (a) none if moved verbatim |
| C2 | ScenarioSpec.cpp:945 (also 248, 622) and 659 | bug | Expect values are read with `TryGetNumber`, which takes `true`/`false` as 1/0 (`docs/pitfalls.md`: check `FJsonValue::Type`); tune and pose values the same; `body.simulate` with `TryGetBoolField`, which takes a number. | Check the type first. No repo file relies on the loose form. | none: only a malformed file is refused |
| C3 | ScenarioRunnerSubsystem.h:25-27 | doc-code mismatch | "In a batch -Shot is not available": it is (the job carries `shot`/`shot_at`). | Correct the comment. | none |
| C4 | ScenarioRunnerSubsystem.cpp:3648 | doc-code mismatch | "(none yet: nothing draws before the struggle of step 7)": the struggle draws now. | Drop the parenthesis. | none |
| C5 | ScenarioSpec.h:14-30, 91-93, 284 | doc-code mismatch | The list of event types omits `tone` and the alias `hand_target`; three doc comments stacked above `FScenarioPropBox`, two of them belonging elsewhere; "a typo cannot silently pass" while unknown top-level, body and event keys are ignored (only `expect` keys are strict). | Fix the three comments. | none |
| C6 | GenerateAssetsCommandlet.h | doc-code mismatch | The class comment lists only physics assets; it also builds room maps and has `-DumpBones`. | Update the comment. | none |
| C7 | ScenarioRunnerSubsystem.cpp:2383-2389, 2452, 4396-4399 | needless complexity | `SortedStepMs` is a copy of `PhysicsStepMs` that is never sorted; `Summarise` sorts its own argument. | Use `PhysicsStepMs`. | none: step times are not hashed |
| C8 | ScenarioRunnerSubsystem.cpp:299-308 and SandboxPlaySubsystem.cpp:81-90 | duplication | Scenario-path resolution written twice; `ScreenshotFrames = 30` defined in both files. | One static helper and one constant. | none |
| C9 | ScenarioRunnerSubsystem.cpp:2370-2972 (`Finish`) | duplication | Six loops over `GetEffectors()` each summing one statistic; a long run of near-identical `if (X.IsSet()) AddCheck(...)`. | One pass and a check helper, orders kept. | possible if done carelessly (reported figures, check order) |
| C10 | SandboxFaceRigComponent.h/.cpp; ScenarioSpec.h | quality standard | A raw `FRigInstance*` deleted by hand; `ScenarioSpec.h` includes the face-rig header only for `FSandboxFaceKey`. | `TUniquePtr`; a small header. | none |
| C11 | ScenarioSpec.cpp:753, 1010 | quality standard | `AsObject()` on an event that is not an object logs an engine error; `AddRoomProps` reads its file with `FJsonSerializer` instead of `SandboxJson::LoadObject`. | `TryGetObject`; the helper. | none |
| C12 | ScenarioBatchSubsystem.cpp:377-381 | bug (minor) | A job whose JSON cannot be read is moved to `taken/` with no `.taken` holder and no `.done` marker; in a check set or the pool it is reported lost only at the time limit. The tools write jobs atomically, so unlikely. | Write a marker for it. | none |
| C13 | PhysicsAssetSpec.cpp:223, 228, `ParsePairs` | quality standard | `Values[...]` after `HasField`; `ParsePairs` dereferences elements without `IsValid()` (a JSON `null` crashes the commandlet). | `TryGetField`; check each element. | none |
| C14 | PhysicsAssetGenerator.cpp:322, 390, 537 | quality standard | Logs under `LogTemp`; the rule is `LogSandbox`. No tool parses these lines. | `LogSandbox`. | none |
| C15 | AuthorityTally.cpp (`SecondsOf`) | needless complexity | A map parallel to `FSums`. Low value. | Fold it in, orders kept. | none if orders kept |
| C16 | SandboxPlaySubsystem.h (`NoteCommand`) | quality standard | Declared `public:` in the middle of the private members. | Move it. | none |

## Checked and fine

- Batch jobs: no state leaks between them (world subsystems fresh per job, the param store reset per job, `PriorCache` covered by the pool's fingerprint).
- Overlays only look (const access, `OnComponentHit`; the only write is the HUD's `bShowOverlays`).
- `KeepSolverInStep`'s callback, `TellBodyOfHolds`, `TellBodyWhatMoves`: behaviour, the same in the runner and the session.
- Every member of the runner, the play subsystem, NaturalMeasures and the overlay subsystem is used.
- The editor side parses strictly and fails with a reason; tests cover the spec parser, laying the body down, the tally and the natural measures.
