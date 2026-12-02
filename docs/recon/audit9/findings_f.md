# Audit 9, area F: CLAUDE.md's Rules against the code

Written by the area's agent (reading only; saved here by the lead). Ten rules checked against `Source/` (all five modules and their
`*.Build.cs`), `Config/` and the asset names in `Content/`: seven kept, three in part; 13 findings. None of the fixes proposed needs
to move a hash; F1 and F5 would if done in code, and are given as changes of the documents.

## The rules

| # | Rule | Verdict | Evidence |
| --- | --- | --- | --- |
| 1 | Module dependencies | kept | `SandboxBody.Build.cs` and `SandboxInteraction.Build.cs` name only `SandboxCore` among Sandbox modules; `SandboxCore` none; `SandboxScenario` all three; `SandboxEditor` only `SandboxCore`; nothing depends on `SandboxScenario`; no `#include` crosses Body and Interaction. |
| 2 | No Blueprint logic, no Animation Blueprints | partly | Own code has no `Blueprint*` specifier; `USandboxAnimInstance` is `NotBlueprintable` and set as a native class. Epic's `ABP_Body_PostProcess` runs on the body mesh (F1). |
| 3 | Tuning in `Config/Tuning`, no default in C++ | partly | Every field of `FSandboxBodyTuning` (712) and `FSandboxInteractionTuning` (129) is visited; `FromParams` fails on the first missing name, so the headers' `= 0.0` are never what a run uses. Tuning-like literals with no name (F2, F3, F7), a live change of a text value dropped (F4), `mesh_fit` overwriting file values (F9). |
| 4 | The pawn and the character do not know each other | kept | No include either way; the pawn's delegates are bound only in `SandboxPlaySubsystem.cpp`; commands go as console commands (F8). |
| 5 | A scenario run has no pawn | kept | The runner sets `ASpectatorPawn`, a plain `APlayerController` and `AHUD`. |
| 6 | Overlays only look | kept | Const getters only; a listener on `OnComponentHit`; `SetLayers` refuses without a renderer; `IsTickable` is `Layers != 0`. |
| 7 | Measuring changes nothing | kept | No write call in the probe, `FNaturalMeasures`, the authority tally or the runner's per-frame measures; the runner's writes are the scene's set-up and its `impulse` events. |
| 8 | Never sleeps; fixed step; no wall clock in simulation | kept | `NeverSleep` in `Start`; no clock read in `SandboxBody`, `SandboxInteraction`, `SandboxCore`; the fixed step forced in the runner and the session. |
| 9 | Units in names, tests `DictatorSandbox.*`, `LogSandbox` | partly | 69 tests named so; `LogTemp` three times (F10); a metric without its unit (F11); the key `t` (F12). |
| 10 | No state makes the body kinematic | kept | No `SetSimulatePhysics(false)` or kinematic flag in `SandboxBody` or `SandboxScenario`; `NoCollision` only on attached visual meshes. |

## Findings

| id | file:line | kind | what is wrong, with evidence | proposed fix | risk to hashes |
| --- | --- | --- | --- | --- | --- |
| F1 | SandboxRagdollActor.cpp:68-76; CLAUDE.md, Rules | rule breach / doc-code mismatch | Epic's `ABP_Body_PostProcess` runs after `USandboxAnimInstance` on the body mesh every frame (known: `docs/pitfalls.md`, assets; switching it off moves every hash by rounding). The rule says flatly there are none. | Write the exception into the rule. Do not switch it off. | none for the document; yes in code |
| F2 | SandboxBodyController.cpp:620-621, 1240, 1293, 2477-2478, 4309, 6722, 8482, 9034, 9042, 9089, 10104, 10131, 11088, 11558, 12615, 14266 | rule breach | Thresholds, gains and durations that decide behaviour with no name in `VisitValues` (the fall sign's 12 cm balls and 10 s look-ahead, a catching hand's 5 cm, `AlongArm` 0.8, a clip foot's 2.0/1.5 cm lift, the get-up's 250 cm sweep, a follow step within 10 s, the cosines 0.3 and 0.1, the palm's 4 and 7 cm, the internal assist above 0.2 of the weight, a threat kept for 2x its time, a palm within 0.95 of the reach, the feet still below 2 cm/s). Several carry a comment and a `constexpr` name. | Name each in the tuning files (new public names: the owner's), or write the class of fixed design constants into the rule. | none expected with the same literal; a new name is a public name |
| F3 | SandboxBodyController.cpp:11094-11096 | rule breach / doc-code mismatch | `GetClampedToMaxSize2D(0.6 * LoadN)`, "No more than the soles' friction carries", where the soles' friction is `surface.feet_friction` 0.7. Runs only with `assist.internal_share` > 0 (0 in the files and every scenario). | Read `feet_friction`, or name the share. | none for the suite; reading 0.7 would change trials with the switch on |
| F4 | SandboxBodyTuning.cpp:941-947; SandboxBodyController.cpp:10834-10837 | quality standard | `HasSameValues` compares only the numbers: a live change of only a text value (`poses.idle.animation`, `fall.clip_reach_*`, `motion.library`) is dropped with no log line. No scenario changes these keys. | Compare the text values too, or warn. | none |
| F5 | SandboxCarry.cpp:21, 174, 279-280 | doc-code mismatch | The carry's caps use `CarryGravityMps2 = 9.81`; the controller's weight uses the world's 980 cm/s^2. A cap of N weights is 0.1% more than the rest of the code counts. | Document it beside the constant. Do not change it. | yes if changed |
| F6 | SandboxBodyController.cpp:42; SandboxCarry.cpp:20; SandboxGrabJoint.cpp:19; SandboxWorldSpring.cpp:13 | quality standard | The engine's angular drive scale 1.5 copied as a literal under four names in two modules. | One shared constant (SandboxCore), or a check at `Start`. | none: 1.5 exactly either way |
| F7 | SandboxEffectorComponent.cpp:1283 | rule breach | A held thing's blow takes the step's start velocity as its direction above 50 cm/s, unnamed; it moves the hand's target. | Name it (tuning or a commented `constexpr`). | none with the same value |
| F8 | SandboxPawn.cpp:909-932, 965; SandboxPlaySubsystem.cpp:293-300; CLAUDE.md, Rules | doc-code mismatch | The rule says the pawn "only requests through a delegate"; the commands (`get_up`, `stop`, `give_hand`) and the overlay go out as console commands. | Name the second channel in the rule. | none |
| F9 | SandboxEffectorComponent.cpp:364-369 | doc-code mismatch | With `effectors.hand.mesh_fit` 1, five file values are overwritten by sizes measured on the mesh, clamped to ranges copied from `Validate`. Off today. | Say so in `Config/Tuning/README.md`; one set of bounds. | none (switch at 0) |
| F10 | PhysicsAssetGenerator.cpp:322, 390, 537 | rule breach | `UE_LOG(LogTemp, ...)`; the rule asks for `LogSandbox`. | `LogSandbox`. | none |
| F11 | ScenarioRunnerSubsystem.cpp:3740; SandboxBodyController.h:693 | rule breach (units) | The metric `get_up.table_arm_reach_max` is a share with no unit in its name and no comment. No tool or document reads it. | Comment the field (a rename is a public name: the owner's). | none |
| F12 | ScenarioSpec.cpp:14, 311; Scenarios/README.md:61 | doc-code mismatch (units) | Every event's time is `"t"`, seconds, no unit in the name; some 600 events: the established form. | Name the exception in the Units rule and in `Scenarios/README.md`. | none |
| F13 | CLAUDE.md, Layout; SandboxBody.Build.cs:4-5; SandboxCore.Build.cs:3 | doc-code mismatch | The Layout's SandboxCore row leaves out `SandboxShapes`; its SandboxScenario row leaves out `USandboxFaceRigComponent` and `SandboxPlayWalkRoom.cpp`; the Build.cs comments "Later: balance controller, state machine, reactions" and "Later: metric types" describe work done long ago. | Add the names; rewrite the comments. | none |
