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
- 00:07 to 00:23 `bench.ps1 -Hashes -Label audit_tools1 -Against audit_before` after the Tools edits of step 3: 1950 of 1951 runs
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
- 00:27 the C++ refactors (A2, A3, A29, A35/B4/F6, B3, B11, C8): `BUILD OK`, 0 warnings; `TESTS OK`, 69; the suite against
  `audit_before`: 311 with the same hashes, 0 changed. `play.ps1 -Demo -Walk -Room` 10 of 10, `record-replay.ps1 -Walk` the
  bench's hashes (`1c4e0300`, `c8d2587e`), `play.ps1 -Demo -Grab` and `-Smoke` OK. `checks.ps1 -What grabs,kicks`: the pulls 93 of
  93; the sweep table `FAILED` on `kick_28_back_40` (`max_energy_gain_j`, 47.4 J): the same hash, `07175643`, and the same failure
  in `Saved\Checks\d238_on` and `d239_on` (decision 238's head held steady; `d230_sweep` and `w8_close` passed with `30943ab6`):
  every kick's hash as in `d239_on`, 24 of 24. Not this session's; for the owner.
- 00:43 step 6 committed (`fbfca91`): A24, A25, A28; the suite 311 with the same hashes, 0 changed.
- 00:46 to 01:03 `bench.ps1 -Hashes -Label audit_mid -Against audit_before` (steps 4 and 6, and the tools' median and CSV reader in
  `common.ps1`): 1950 of 1951 the same, 24 of 25 verdicts; the one is again `scenario-shot`'s rendered bones hash, again `e15a4382`
  (the value the step 2 binary and the comment line gave): two values by binary, bodies `ed0cef06` throughout.
