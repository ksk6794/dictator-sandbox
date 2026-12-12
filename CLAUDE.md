# DictatorSandbox

Unreal Engine 5.8 C++ prototype: one photoreal room, one active-ragdoll NPC the player can hit, push, grab and drag, on desktop
and PCVR. **The goal** (the owner, 26 November 2026): the ragdoll looks and moves naturally, as a living person, and can be
interacted with at every moment; both halves bind every part. The body is the MetaHuman `SandboxNPC70W` (a man of about 70, in a
field uniform). A part is passed by the owner's yes on a film of two halves, today's body and the new one; its figures only bound
it (decision 104). Everything is driven from the command line; do not rely on the Unreal Editor GUI.

## Where things are

- **The status, what is on, what is at 0 and what waits for the owner:** [`docs/PRD.md`, Status](docs/PRD.md#status), the one place it is written.
- **The rules of the owner's decisions in force today**, by theme, what is open and what is not to be offered again: [`docs/decisions-today.md`](docs/decisions-today.md).
- **Every decision**, a row each, a new decision a new row: [`docs/decisions.md`](docs/decisions.md) (cited as "decision N").
- **The order of work:** [`docs/active-ragdoll.md`, section 8](docs/active-ragdoll.md#8-order-of-work-and-plan-of-parts); the architecture audit's plan, AQ-1 to AQ-33, is built ([`docs/architecture-audit.md`](docs/architecture-audit.md)); what each part stands at is in the status.
- **Criteria** C1 to C51 with their human figures: [`docs/natural-body.md`](docs/natural-body.md). **The face's plan:** [`docs/face.md`](docs/face.md). **The headset's frame:** [`docs/headset-performance.md`](docs/headset-performance.md). **Faster checks:** [`docs/fast-checks.md`](docs/fast-checks.md).
- **Measurements**, a section a part: [`docs/testing.md`](docs/testing.md) (November's in [`docs/history/testing-2026-11.md`](docs/history/testing-2026-11.md)); history no longer kept up to date in [`docs/history`](docs/history).
- **What has already bitten**, by area: [`docs/pitfalls.md`](docs/pitfalls.md). Before a part's plan, read the areas its work touches; the plan names them.
- **Every command with its switches and times:** [`docs/commands.md`](docs/commands.md). **What each folder and module holds:** [`docs/layout.md`](docs/layout.md). Formats: `Specs/README.md`, `Scenarios/README.md`, `Config/Tuning/README.md`.

## Commands

Run from the repo root in PowerShell as `powershell -ExecutionPolicy Bypass -File Tools\<script>.ps1`. Each prints a one-line
verdict first (`BUILD OK`, `SCENARIO FAIL: ...`), returns a meaningful exit code and writes a JSON result under `Saved\`. The
switches and what each does: [`docs/commands.md`](docs/commands.md) and the script's head comment.

| Task | Script |
| --- | --- |
| **The gate on every commit: read first in every session** | `gate.ps1 -Status` |
| A clean clone to a verified build | `bootstrap.ps1` |
| Compile; unit tests | `build.ps1` (`-Rebuild`); `test.ps1` |
| One scenario (`-Shot` a picture, `-Tune`, `-CVars`, `-VR`) | `scenario.ps1 -Name drop_passive` |
| All scenarios (`-Tier smoke` the inner loop's 31) | `suite.ps1` |
| Keep the suite's results, see what changed since | `baseline.ps1 -Save <name>`, `-Compare <name>` (or `suite.ps1 -SaveBaseline`, `-Baseline`) |
| A motion as a sheet of pictures; two videos side by side | `film.ps1 -Name <scenario> -Times "..."`; `film-pair.ps1` |
| Several tools of runs through one queue | `checks.ps1 -What suite,matrix,knockdowns,stand,seeds` |
| A pool of engine processes that wait for jobs | `pool.ps1 -Start` (`-Stop`, `-Status`) |
| Scenarios over a set of tuning values | `sweep.ps1` |
| The tables: push matrix, knockdowns, sweep table, compliance, pull table | `push-matrix.ps1`, `knockdowns.ps1`, `kick-table.ps1`, `compliance.ps1`, `grab-pulls.ps1` |
| The stand of falls and get-ups; on three seeds | `getup-stand.ps1`; `getup-seeds.ps1 -Label <name>` |
| The scorecard of the natural body, C1 to C51 | `natural.ps1 -Label <name>` (`-Quick`) |
| Every tool's hashes against a kept measurement | `bench.ps1 -Hashes -Label <name> -Against <name>` |
| An interactive session; its self-test; in the headset | `play.ps1`; `play.ps1 -Smoke`; `play.ps1 -VR` (never in unattended work) |
| A session's hands recorded and replayed | `record-replay.ps1` |
| The game as it ships: a Shipping build without the harness, cooked, its session started | `ship-check.ps1` |
| A cooked Development game's smoke tier beside the editor's (weekly in the gate) | `pack-check.ps1` |
| The face: films, probe, the steps after a face build | `face-film.ps1`, `face-probe.ps1`, `face-rebuild.ps1` |
| Assets from specs; lighting; the MetaHuman | `gen-assets.ps1`; `bake-lighting.ps1`; `metahuman.ps1` |
| The headset's frame against its budget, on the desktop | `frame-budget.ps1` |
| The documents' links and names; the Python scripts; the scenarios | `check-links.ps1`; `check-python.ps1`; `check-scenarios.ps1` |
| What to measure after a change, by the files it touched | `after-change.ps1` (`-Since <rev>`) |
| Clear old runs under `Saved\` | `clean-saved.ps1` |

**The loop:** edit, `build.ps1`, `test.ps1`, `suite.ps1 -Tier smoke` and the step's own scenarios, read the JSON, repeat; the whole
suite with its baseline comparison closes the step. A task is done when its scenarios pass, not when the code compiles; for anything
visual, look at the pictures. Before a change to the body or its controller take a baseline, after it `suite.ps1 -Baseline <name>`:
a scenario the change should not touch must not be in its list, and those that are get explained in the part's report. Baselines
a decision names and kept: `rev517`, `rev526`, `rev536b`, `rev540`, `rev579`, `rev582`, `rev585`, `rev586`, `rev587`, `rev595`, `rev596` (the suite's, `rev596` the files since decision 596; `aq4` the same hashes, which the audit's stages are
held to), and of the bench `aq28` and `w8_bench`. **No loops over tools that start the engine:** several runs go through one
`sweep.ps1`, several films through one `film.ps1`, several tools through one `checks.ps1`. **At the end of every autonomous
session** run `clean-saved.ps1` after the last commit, once no run is under way (`-Keep` what a page or the owner still needs).

## Layout

`Source/SandboxCore` shared services (logging, JSON, the tuning store, chance, units, the command bus); `Source/SandboxBody` the
simulated body and its controller, behaviours and senses; `Source/SandboxInteraction` the player's hands, foot, pawn and tools;
`Source/SandboxCharacter` the face's rig and the things with mass; `Source/SandboxSession` the scene, the feed and the session;
`Source/SandboxMeasure` the measures, the tally, the face's probe and the overlays; `Source/SandboxHarness` the scenario runner and
the job queue; `Source/SandboxXR` a layer between the engine's OpenXR plugin and the runtime; `Source/SandboxEditor` the asset
generators. `Specs/` the specs assets are generated from,
`Scenarios/` scenario files, `Config/Tuning/` every tunable number, `Baselines/` small baselines a decision names, `Recordings/`
sessions' hands that scenarios replay, `Tools/` the scripts (their helpers the module `Tools/SandboxTools`, `Tools/python` the
Python scripts, the editor's and Blender's among them). Each in full: [`docs/layout.md`](docs/layout.md).

## Rules

- **Module dependencies** (AQ-15). `SandboxBody` and `SandboxInteraction` must not depend on each other; they meet only as rigid
  bodies in the physics world. Both may depend on `SandboxCore`. `SandboxCharacter` depends on the body and not on the hands;
  `SandboxSession` on those four. `SandboxMeasure` and `SandboxHarness` are developer's modules that a Shipping build leaves out
  (`Tools\ship-check.ps1`): nothing of the game depends on them, and nothing at all on the harness; the session asks the overlays
  only through `ISandboxOverlayQuery`. `SandboxXR` depends on none of them and nothing depends on it.
- **No Blueprint logic, no Animation Blueprints.** Gameplay, input and animation logic are C++. The one exception is Epic's
  `ABP_Body_PostProcess`, which the MetaHuman brings and the engine runs after `USandboxAnimInstance` (`docs/pitfalls.md`, assets).
- **Text is the source of truth.** Never hand-edit `.uasset` or `.umap` files. Generated assets come from `Specs/` through the
  `GenerateAssets` commandlet; imported art is imported by script.
- **Tuning values live in `Config/Tuning`, not in code.** A new tunable number gets a line in its module's table of values (`SANDBOX_VALUE` in
  `SandboxBodyValues.inl`, `X(...)` in `SandboxInteractionTuning.cpp`; `VisitValues` is made from them) and a value in the JSON file; no default in C++. A value missing from the files, or a name the code does not know, is an error (but a
  pose's joint angle left out is 0, AQ-26). A fixed design constant stays in the code as a named `constexpr` with a comment that
  says why it is fixed (decision 261).
- **The pawn does not know the character and the character does not know the pawn.** The character feels a hand through its own
  contact events; what needs the character itself the pawn requests through a delegate that `USandboxPlaySubsystem` carries out;
  commands to the body go on the core's command bus (`FSandboxCommandBus`; the console's `Sandbox.Command` is its wrapper) and the
  overlay's toggle as a console command.
- **A scenario run has no pawn.** A scenario's world holds only what its file puts there; hands come from `effector` events.
- **Overlays only look, and measuring changes nothing.** A run gives the same hashes with overlays and without, and a new metric
  is checked that way before it is used.
- **The body can be interacted with at every moment** (FR-18). In every state it is a simulated body whose muscles are asked for a
  pose: never kinematic, never played back, never deaf to a contact; it is never moved, only pushed.
- **Authority is a rule with budgets** (`docs/active-ragdoll.md`, section 5). Besides its muscles the body may be pulled toward its
  reference only by capped springs from the world that never pull downward (`FSandboxCarry`), measured in every run: none for a body
  that stands, flinches, staggers, falls or lies, but for the get-up and its release; the balance assist on an upright body (decision
  237) and a lead through a recorded clip (245, the pull walk's 432) are the exceptions; any contact from outside takes authority
  away, and a hit of 20 N*s or more ends a lead. Every value: [`docs/decisions-today.md`](docs/decisions-today.md), theme 1.
- **A body under control never sleeps.** It has to sense its balance and answer a touch at once.
- **Physics timing is fixed.** Synchronous physics, 90 Hz frame, 2 substeps; time control never changes the step, no time
  dilation, no wall-clock time in simulation code. The solver's determinism mode is on and every run checks it; every scene keeps
  the solver's background rebuild in step (`FScenarioStage::KeepSolverInStep`).
- **Units.** Unreal units in code (cm, kg, cm/s); scenario files and metrics carry the unit in the field name (`_cm`, `_s`, `_ns`
  for newton-seconds, `_mps`); an event's time is `"t"`, in seconds of simulated time.
- **Tests are named `DictatorSandbox.*`**; `UE_LOG(LogSandbox, ...)` for logging. **Result files over exit codes:** an editor
  process can exit 0 after an error. **Close the Unreal Editor before building;** Live Coding is not used.

## Things that have already bitten

These spoil a result in any part without a sign; each in full, with how it was found, in [`docs/pitfalls.md`, "Every
session"](docs/pitfalls.md#every-session). A new one goes there and gets its line here.

- **Toolchain:** engine 5.8.4 from the launcher, Visual Studio 2026 with MSVC 14.50 and Windows SDK 10.0.22621; MSVC 14.51 breaks 5.8.
- **Chaos puts a still island to sleep** one substep in six: when a sum of forces is short by a simple fraction, suspect sleep.
- **Without its determinism mode Chaos can differ run to run;** a baseline that names a scenario the change cannot touch: run it again.
- **The solver's determinism does not make a fall repeat on a busy machine;** a run that differs once is a defect to measure.
- **The first scenario an engine process runs differs from every later one;** the queue runs a warm-up first.
- **A console variable the engine does not know is accepted in silence** (`scenario.ps1` warns).
- **New solver iteration counts are ignored on an island that does not change,** and a tuning change that "applied" may not have
  reached the solver: change it mid-run and see the hashes move.
- **A bash heredoc breaks on an apostrophe and halves backslashes** in the agent's shell: write the script to a file.
- **Edit source files with the editor, not a shell one-liner.**
- **`| Select-Object -First N` stops the script that feeds it:** redirect to a file and filter that.
- **A pipe in bash gives the last command's status:** a check piped to `head` passes on to a commit after a failure.
- **Passing every check is not moving like a person:** look at the film before calling a behaviour done.
- **A figure from one seed is luck:** choose on three seeds.
- **An engine process takes 1.75 GB:** nine at a time at most.
- **A gate's figure is measured at the gate:** after a change, run every measurement a written claim rests on.
- **A run in the headset that starts SteamVR itself rebooted the machine:** a headset run only when the owner has said in that
  message that the headset is on and SteamVR up; never in unattended work.
- **After a night of unwatched changes, have the diff read by someone who did not write it,** given the code, not the account.
- **Two runs that differ in two things say nothing of either:** switch one change alone (`-Tune`).
- **A change to a shared path is measured on every feature that uses it;** a part's own limits are not all its limits: run the
  scorecard (`natural.ps1 -Quick`) after every change to the body's tone or reactions.
- **Look an idea up in `docs/testing.md` by what it does, not by its name, before offering it as new.**
