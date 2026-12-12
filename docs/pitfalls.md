# Pitfalls: what has already bitten

Grouped by area, and within an area in the order found. The entries that spoil a result in any part without a sign are the
first area, [Every session](#every-session), and each has a line in [`CLAUDE.md`, "Things that have already bitten"](../CLAUDE.md#things-that-have-already-bitten); read those first.
Before a part's plan, read the areas below that its work touches; the plan names them. An entry marked "(historical: ...)" is about
code that has gone; its lesson still holds. A new pitfall goes into its area here; one that can spoil any part without a sign goes
into the first area and gets its line in `CLAUDE.md`.

| Area | Read it before |
| --- | --- |
| [Every session](#every-session) | Every part: they spoil a result without a sign; `CLAUDE.md` names each in a line |
| [Solver, Chaos and Physics Control](#solver-chaos-and-physics-control) | A change to joints, drives, contacts, constraints or solver settings, or a new force on a body |
| [Measuring, runs and tests](#measuring-runs-and-tests) | A new metric, check, limit or scenario, or a figure that surprises |
| [Muscles, poses and the standing body](#muscles-poses-and-the-standing-body) | The muscles, the poses, the idle, balance and steps, the push matrix |
| [Falls and the get-up](#falls-and-the-get-up) | The fall, lying, the get-up, the authority's springs, the stand of falls |
| [Hands, the grab and blows](#hands-the-grab-and-blows) | The effectors, the grab, strikes and the kick, props, scripted hands |
| [The session, recordings and the headset](#the-session-recordings-and-the-headset) | A session, a recording or its replay, anything in the headset |
| [PowerShell, scripts and building](#powershell-scripts-and-building) | A new or changed script, a C++ build that fails |
| [Assets, the MetaHuman, maps and lighting](#assets-the-metahuman-maps-and-lighting) | The physics asset and its spec, the generator, the MetaHuman, maps and lighting |

## Every session

The entries that spoil a result in any part without a sign, moved whole from `CLAUDE.md` on 10 December 2026 (AQ-31, decision
556); `CLAUDE.md` names each in a line, and a new one goes here and there.

- **Toolchain.** Engine 5.8.4 from the Epic launcher; Visual Studio 2026 with MSVC 14.50 and Windows SDK
  10.0.22621. The MSVC 14.51 toolset breaks 5.8. `Get-EngineRoot` in `Tools\SandboxTools\Engine.ps1` finds the engine from the launcher's
  install list, or from `UE_ROOT` if set.
- **Chaos puts a standing character's island to sleep, and the controller's next tick wakes it.** A body
  that holds still is still enough for the solver's sleep thresholds. Under control it then slept one
  substep in every six: no gravity, no contacts and no contact events in that substep. Nothing looked
  wrong; the feet reported five sixths of the body's weight, the balance assist's load read 0.047 of body
  weight instead of 0.0185, and feet at 8 solver iterations rocked twice as fast as they do awake. Found
  only because the floor's push on the feet did not add up to the weight. The controller's bodies are now
  `ESleepType::NeverSleep`. When a sum of forces or impulses is short by a simple fraction, suspect sleep
  (`-CVars "p.Chaos.Solver.Sleep.Enabled=0"` to compare).
- **Without its determinism mode, Chaos can give a run that differs from the one before it.** It gathers
  contact constraints from worker threads in the order they finish. On a busy machine one run of
  `drop_passive` in about 25 came out differently from the tenth digit on; 96 runs made on purpose did not
  show it again. The mode (`p.Chaos.Solver.Deterministic=1`) changes neither the usual results nor the step
  time. A baseline comparison that names a scenario the change cannot have touched is how this shows: run
  that scenario again before believing it.
- **A console variable the engine does not know is accepted in silence.** `-dpcvars` creates a dummy
  variable and the run is unchanged, which reads like "this setting makes no difference"
  (`p.Chaos.Solver.SleepEnabled` instead of `p.Chaos.Solver.Sleep.Enabled` cost a wrong conclusion for a
  few minutes). `Tools\scenario.ps1` now prints `SCENARIO WARNING` for such a name.
- **A bash heredoc breaks on an apostrophe in its body when run through the agent's shell tool,** and one
  that survives has its backslashes halved (`\\n` arrives as `\n`, `\t` in a path as a tab). Write the
  script to a file with the file tool and run that. A Python or `printf` inside one then reads what is left as an escape: audit 9
  wrote a backspace into `docs/PRD.md` for the `\b` of `Tools\bench.ps1`, and the edit that was to guard against it wrote control
  characters into the script itself. `Tools\check-links.ps1` refuses a control character in a document.
- **Chaos ignores new solver iteration counts on a body whose simulation island does not change.** The
  island's counts are worked out only when something joins or leaves it (`FPBDIslandManager`; the engine
  source has a todo about it). Set before the first step they apply; set on a standing character they were
  silently dropped: same hashes as without the change. `USandboxBodyController::RefreshSolverIsland` adds
  a constraint that restricts nothing for one frame, which counts as a change. Scenario `tune_live_solver`
  guards it.
- **A tuning change that "applied" has not necessarily reached the solver.** The case above was accepted by
  every layer of our code. When a value becomes tunable at run time, change it in the middle of a run and
  check that the hashes differ from the unchanged run.
- **`| Select-Object -First N` stops the script that feeds it.** `suite.ps1 -SaveBaseline x | Select-Object
  -First 15` ended the suite after 15 lines, with exit code 255 and no baseline. Redirect to a file and filter
  that (`*> file; Get-Content file | ...`).
- **In the agent's bash a pipe gives the last command's status.** `check-links.ps1 | head -1 && git commit` committed
  on the night of 10 to 11 December after `LINKS FAIL` (the status was `head`'s 0), and a second commit had to put it
  right. Redirect to a file, read `$?` (or the verdict's first word), then commit.
- **The first scenario an engine process runs differs bit for bit from every later one,** and later ones do not
  depend on what ran before them. The job queue (`-ScenarioQueue`, `UScenarioBatchSubsystem`) therefore runs
  `Tools\batch_warmup.json` first in every process, and a single `scenario.ps1` run is a queue of one job; with
  that, 48 scenarios gave the same hashes in one process, in eight and in twelve.
- **Passing every check is not moving like a person.** The suite and the push matrix were green while the body
  stood with its arms held out, fell like a plank and stayed frozen in a lunge. Look at the motion
  (`Tools\film.ps1`: one sheet of pictures over time) before calling a behaviour done.
- **The solver's determinism mode does not make a falling body repeat on a busy machine.** Chaos rebuilds the
  structure it finds colliding pairs with in a background task and takes it in on whichever step the task is
  done by; a pair, and with it a contact, then comes a step earlier or later. With 16 processes side by side
  3 to 18 runs of 100 of a scenario with a fall differed (always the same few other hashes), none in a single
  process, and no standing body ever did. `FScenarioStage::KeepSolverInStep` waits for the rebuild before every
  substep and lets none run during it. A run that differs "once" is a defect to measure, not to rerun: the same
  scenario 160 times side by side tells in a minute.
- **A figure from one seed is luck.** With the clip waiting for a pelvis 12 cm off in any direction, the stand
  gave 48 of 50 on seed 1, and 45 and 45 on seeds 2 and 3: on the criterion's edge. A setting is chosen on three
  seeds (`Tools\getup-stand.ps1 -Seed`), and a single failed fall that changes with a setting is no finding.
- **An engine process takes 1.75 GB.** Fifteen side by side (three stands at once) took 26 GB of 32 and the
  batch was stopped for want of memory. Nine is the most that run at a time, and every start leaves 1.5 GB
  free (`Test-EngineRoom` in `Tools\SandboxTools\Room.ps1`, which every launcher asks; 1.7 GB at a process's peak, 2.5 GB rendered).
- **A gate's figure is measured at the gate.** "Under 300 N two bodies of three get up" was measured in step 1 of
  part 7 and carried to the gate; step 2 changed the body's friction and nobody ran the pressed stand again: it
  was one of three. A change to the body is followed by every measurement that a written claim rests on, not only
  by the suite.
- **A run in the headset that has to start SteamVR itself rebooted the machine.** On 24 November 2026 the owner
  had closed SteamVR and left; a `-VR` launch 13 minutes later started SteamVR through the OpenXR instance, the
  engine created its D3D12 device while SteamVR's compositor was coming up, and the NVIDIA driver took the system
  down (`nvlddmkm.sys`, bugcheck 0x3B, `Kernel-Power` 41; the engine's log ends between "Emitting draw events
  for PIX profiling" and "Aftermath enabled"). Every uncommitted change was open; none was lost. The scripts now
  refuse a `-VR` run unless `vrserver` and `vrcompositor` are running, the compositor has been up for 30 s and
  SteamVR's own log says ready or standby (`Get-HeadsetBlocker` in `Tools\SandboxTools\Headset.ps1`), and say when it is
  standby (nobody wears the headset); a log it cannot read lets the run through, and `SANDBOX_VR_UNCHECKED=1` skips the check,
  never in unattended work. **A headset run is
  started only when the owner has said, in that message, that the headset is on and SteamVR is up; never in
  unattended work.** Before a run that opens the GPU in unattended work, copy what is not committed
  (`Saved\Backups\backup.ps1`). The dump (`C:\Windows\Minidump`) needs an administrator to read.
- **After a night of unwatched changes, have the diff read by someone who did not write it,** and give them the
  code, not the account of it. Two real defects of 41 files came out that way, both in paths no test reaches.
- **Two runs that differ in two things say nothing of either.** "The same kick is seven steps on a body that
  stays upright and a fall on one that folds over it" was written from a run of the night and one of the
  morning; the two feet had other springs (16000 and 24000 N/m). With the reaction switched off on the morning's
  foot the body fell as well. To say what a change does, switch that change alone (`-Tune`).
- **A change to a path that several features share is measured on each of them.** The arm's blend by its joints' turns was made for
  the guarding arm, which it put right (a target that jumped 9 degrees to 0.5); it reached every arm, and the fall's reach, measured
  before it, gained 44.7 J by hand instead of 38.3 and the head struck in twice as many falls. It is asked for by each
  arm that wants it now (`SetLimbBend`'s `bEaseTwice`, `FSandboxLimbTarget::bJointBlend`: the guard, and since then the fall's catch,
  the palms, the offered, held and struggling arms). Before calling such a change done, name every caller and run what each was judged by.
- **A part's own limits are not all its limits.** N8 A's list for the head had no C25, and decision 15 bounds C25 for every
  part: the head raised the largest command jump from 429 to 512 N*m and it was seen only when the scorecard ran on the default
  body, after the owner had chosen it. Before a change is offered, read the plan's decided rules that bound a figure and measure those
  too (the scorecard, `Tools\natural.ps1 -Quick`, has them).
  It bit again in audit 10 (5 December): the neck's reflex made the head strike the floor at 3.75 m/s, for 0.14, in a fall by two
  fists from behind, which only the scorecard runs; sixteen fixes went by before it ran again, at the closing (decision 365). The
  scorecard after every change to the body's tone or reactions, not once a night.
- **Look an idea up in `docs/testing.md` by what it does, not by its name, before offering it as new.** "Unload, then step" was put
  to the owner on 26 November as untried ("the toes and the ankle were tried, not a shift of the weight"); the third get-up attempt of
  25 November, "the foot held until it is free", had lifted the foot, made the clip wait and aimed the pelvis at the other foot, and it
  failed as the new one then did. Search for the mechanism's words (foot, lifted, shift, held) and read every section on the subject.
- **Edit source files with the editor, not with a shell one-liner.** A PowerShell helper that was to add a name in five files
  flattened `@(@('old', 'new'))` to two strings, indexed them as characters, and `String.Replace` put a letter in place of every tab
  of two files and doubled the line breaks of three. Taken back from git and made again by hand.

## Solver, Chaos and Physics Control

- **Do not make one ragdoll body kinematic to hold it in place.** Kinematic bones follow the component, and
  the component follows the simulated root, so the body is dragged along. Constrain it to the world instead
  (see the `pin` event in `UScenarioRunnerSubsystem`).
- **Physics Control takes its muscle targets from the mesh's pose after the mesh has ticked.** With no
  animation that is the reference pose, constant, as wanted. World-space controls must not use that pose
  (`bUseSkeletalAnimation` off): it is relative to the component, and the component follows the simulated
  pelvis. `USandboxBodyController` ticks the Physics Control component by hand, after the mesh.
- **Leave Physics Control's acceleration mode off for muscles.** It is the plugin's default and scales each
  drive by the inertia of the two jointed bodies only: an ankle got about 18 N*m/rad and the pose crept
  under the body's weight. The controller uses force mode with stiffness in N*m/rad. Chaos multiplies
  angular drive stiffness and damping by 1.5; the controller divides that out.
- **Eight solver position iterations are not enough for a standing body.** A heavy body on light feet
  through stiff joints does not converge: the feet rock at 0.5 rad/s and walk across the floor. The
  controller asks for 64 on the NPC's own bodies (`solver.position_iterations`); it costs 0.4 ms per frame
  instead of 0.26. Shock-propagation and mass-ratio console variables made no difference.
  Measured again in M3 on a body that does not sleep, the gap is smaller: feet at 0.23 rad/s with 8, 0.12
  with 16, 0.15 with 64, pelvis drift 1.5, 1.2 and 1.0 cm. Part of the M2 figure was the sleep below.
- **Chaos's inertia conditioning is global and slows a fallen body's rest.** Raising
  `p.Chaos.Solver.InertiaConditioning.Distance` (default 20) calmed the wrist and the standing feet, but a
  lying body then took 3.3 to 6.7 s to come to rest instead of 2.6. The project scales one body's inertia in
  its spec instead (`inertia_scale`, the hands).
- **A passive body runs on the engine's 8 solver iterations; the NPC's 64 come from its controller.** A
  figure taken from a passive scenario is not the NPC's: hanging from one hand, the wrist stretches by
  2.9 cm at 8 iterations and 0.5 cm at 64 (`-CVars "p.Chaos.Solver.Iterations.Position=64"` to compare).
- **`FConstraintInstance::GetCurrentSwing1`, `GetCurrentSwing2` and `GetCurrentTwist` are not the angles the
  solver limits.** They are the twist of the whole turn about each axis. Compared with the limits they read a
  wrist that swings and twists at once as 40 degrees outside a range it was inside of, and that made hard
  limits look as soft as soft ones. `FSandboxPoseRig::LimitExcessDeg` measures as the solver does; a run's
  `metrics.worst_limit_angles_deg` and `worst_limit_ranges_deg` show the joint that was furthest out. When a
  figure does not move with the setting that should move it, suspect the figure.
- **Continuous collision detection does not keep a heavy body on light feet out of the floor.** A passive
  body dropped from 1.5 m sinks 8.3 cm in and is thrown back out with 149 J, with the feet swept or not; with
  64 solver iterations instead of the engine's 8 it sinks 1.5 cm. It is the solver not converging, not a body
  passing between two steps. A body under control has the 64.
- **A simulated body at rest falls asleep, and a new target for a joint drive does not wake it.** A hand
  that had rested for 2 s stayed where it was while its spring asked for 1900 N. `FSandboxWorldSpring` wakes
  the body it pulls on every update.
- **The engine caps a joint drive's force axis by axis, not by size.** Along a diagonal a drive with one
  cap for all three axes is up to 1.7 times stronger than that cap. `FSandboxWorldSpring::AxisCapsN` sets
  the three caps every frame in proportion to the direction of the force asked for.
- **A drive's target is measured in the frame of the joint's second body.** With `InitConstraint(Body,
  nullptr)` that is the world, so with an identity `Frame2` the targets are world poses. (Chaos solves with
  the second body first: its index 0 is the engine's `Body2`.)
- **A contact's peak force is not limited by a spring's force cap.** A moving hand that is stopped gives up
  its momentum too: 14 N*s in one frame reads as 1270 N. Check a cap with a hand held against something
  (`final_contact_force_n`), as `effector_force_cap` does.
- **Contact events arrive once per pair of bodies and substep, and the impulse vector's sign follows the
  solver's order of the pair.** Use `Hit.ImpactNormal` times the impulse's size to add them up. The floor
  under the feet reports the character's weight in every frame (8.7 N*s at 90 Hz, above the flinch
  threshold), which is why the character counts only contacts with other simulated bodies.
- **A skeletal mesh's bodies ask for contact events only when the component's own flag is set too.**
  `USkeletalMeshComponent::SetNotifyRigidBodyCollision` sets the flag of every body and not the component's
  `BodyInstance.bNotifyRigidBodyCollision`, and `FBodyInstance::BuildBodyFilterData` wants both. With the
  bodies' flags alone the character heard of a contact only when the other body asked for events itself, as
  the hands do: every hand scenario passed while the floor, and any prop to come, went unreported. Found
  in step 5 because the overlay had no foot contacts to draw. `FSandboxBodySetup::StartBody` (from `USandboxBodyController::Start`) sets both.
- **A body spawned in the middle of a frame is ticked in that frame, before its mesh has a pose.** The
  session's reset does that: the new character's controller ran with no bone transforms to take the muscles'
  targets from, and Physics Control logged 30 warnings ("Failed to find bone data", two per muscle) that no
  script looked for. The controller now waits for the mesh's first pose. A body spawned before the world's
  first tick never had this, so no scenario changed.
- **A component's physics state is destroyed before its `OnUnregister` runs.** A constraint on the
  component's own body is released in `OnDestroyPhysicsState` (`USandboxEffectorComponent` does so for its
  spring), not in `OnUnregister`.
- **Chaos sweeps a body with CCD only when it moves more than 0.4 of its smallest extent in one substep**
  (`p.Chaos.CCD.EnableThresholdBoundsScale`). The 9 cm hand at 6 m/s stays under that: the run is identical
  with CCD switched off. From 6.5 m/s it is swept. With CCD nothing tunnels up to 28 m/s; without it a
  hand at 25 m/s ends 6.5 cm inside the chest (`-CVars "p.Chaos.Solver.UseCCD=0"` to compare). Far above
  strike speeds CCD has a price: from 22 m/s some hits deliver about half the impulse they do without it.
- **Physics Control damps a muscle against the target pose's own turning speed** (`AngularTargetVelocityMultiplier`,
  1 by default). A target that jumps in one frame is then a blow: a leg's target that moved 20 cm at lift-off put
  600 J into the body and snapped the calf at 84 rad/s. The muscles' `pose_velocity_share` is 0; only the swinging
  leg, whose target is a smooth path, follows its target's speed (`balance.swing_pose_velocity_share`).
- **A contact's friction is not the body's.** The engine combines the two surfaces of a contact, by the average
  unless one of them asks for a mode with a higher number (the smaller, the product, the larger), and the floor
  and the hands have the engine's 0.7 and 0.3: `surface.friction` 0.3 is 0.5 on the floor, and under the average
  no value of the body gives less than 0.35. A material's "override combine mode" flags are read by nothing. What
  the floor gives is measured (`Tools\surface-friction.ps1`), and a new value of a material reaches the solver
  only through `FChaosEngineInterface::UpdateMaterial` (`FSandboxBodyMuscles::ApplySurface`).
- **A passive body keeps the engine's default surface.** The surface values are the controller's; `drop_*` and
  `impulse_passive` slide and bounce on 0.7 and 0.3.
- **A skeletal mesh answers an overlap query as one thing.** `FOverlapResult::ItemIndex`, by the engine's own
  comment the body's index, came back -1 from `OverlapMultiByObjectType`. To learn which body of a character is
  near, ask each (`SandboxShapes::OverlapTest`: the engine's `FBodyInstance::OverlapTest` over the shapes that collide), as the runner's hand probe does
  (`USandboxEffectorComponent::FindGrabbable` takes the nearest by `SandboxShapes::SquaredDistanceToBody`).
- **A joint's "force" from the engine is its impulse over the last substep of the frame** (`FConstraintInstance::
  GetConstraintForce`): divide by the substep. Calibrated on a hand that drags at a steady 231 N of its spring
  (124 kg*cm/s at 180 Hz). A comment in the solver speaks of force times the step squared; the number does not. And a
  largest force read once a frame misses a jolt in the first of two substeps.
- **A contact event has one point of the contact, the nearest, with the impulse of all of them.** A foot's centre of
  pressure made from the events' points lay 8.6 cm behind the body's centre of mass. Where a force goes through is in
  the solver's manifold points with their own impulses, after each substep (`FNaturalPressureTap::Add`); the last
  substep alone will not do either.
- **The solver moves the bodies after its drives.** Joint projection and unfinished iterations turn a joint by 0.2 to 0.35
  degrees after the drive has acted, so a torque worked out from the spring law is off by about 0.005 rad times the
  stiffness: 4 N*m at 800 to 1200 N*m/rad. With 200 position iterations and no projection the law reads the known
  answer to 0.5%. Projection conserves no momentum: it is why the floor's push on a standing body adds up to 0.995 of
  its weight.
- **A torque put on a body is not a muscle's torque.** Chaos solves its joints with an inertia conditioned for stability
  (`p.Chaos.Solver.InertiaConditioning.*`: a rod jointed at its end gets 1.5 times its inertia), and integrates an outside torque
  with the body's own: the arm's weight given as `AddTorqueInRadians` on the arm and the opposite on the shoulder held it 1.6 to
  1.7 times over (with the conditioning switched off, as worked out). `FBodyInstance::SetInertiaConditioningEnabled` on the
  character's bodies while a run goes changed nothing: the solver does not take it. Asked of the muscle's own drive instead (a turn
  of its target by torque / stiffness) the torque arrives whole: the hand of an arm held out ends where an arm of 1000 N*m/rad holds it
  (128.8 cm against 128.7). The spring's figure (`effort.joints.<joint>.torque_final_nm`) read 3.2 N*m left over all the same, at every
  stiffness from 10 to 80 and every angle from 24 to 70 degrees, and was taken for a delivery of 65 to 75% for a night. A figure that moves
  with neither the stiffness nor the angle is a figure to check against where the body ends: a stiff arm's place is the known answer.
- **In Chaos 5.8 a body's `FMaskFilter` filters scene queries only, not the simulation.** The patch of the player's capsule
  (`docs/recon/m4_part5_body.patch`) gave the hands and the capsule masks with a shared bit so that they would not collide;
  `FQueryFilterData::NarrowFilter` reads the mask, the pairs of the simulation (`FShapeUnionFilterData::BroadFilter`) read the
  channels and the block masks alone. Bodies that must pass through each other and block everything else need object types that
  ignore each other: the capsule is `PlayerBody` (`ECC_GameTraceChannel1`, `Config/DefaultEngine.ini`), which the hands and feet
  ignore. Checked by a scenario in which a hand and a foot go through it (`body_hands_pass`), not by reading.
- **A collision response set in a component's constructor drops the profile named in it.** `SetCollisionProfileName` in a
  constructor only marks the profile as pending, to be applied in `PostInitProperties`; `SetCollisionResponseToChannel` after it
  clears the pending mark (`FBodyInstance::SetResponseToChannel`), and the component kept the engine's default responses and object
  type. Every hand became a body of no profile; two scenarios with two holding hands changed their hashes (one hand's impulse 114
  to 724 N*s) and every other kept them. Set a response after `Super::PostInitProperties()`, before any physics body exists
  (`USandboxEffectorComponent::PostInitProperties`).
- **A blend of two turns by the shorter way steps when the turns pass each other's opposite.** (When a limb or a pose is blended
  by `FQuat::Slerp` between two turns that both move; 30 November 2026.) A struggling arm's solution stood 177 to 180 degrees
  from the pose's turn for 0.6 s; in the frame the two passed 180 the shorter way became the other one and the upper arm's
  target stepped 163 degrees (the weight's share of a whole turn). It showed as C25's largest step on another body and as 43
  degrees on today's, in one scenario of 268. A blend that lasts keeps the way it began (`FSandboxAnimInstanceProxy::FBlendWay`);
  a target step that is near the weight times 360 degrees is this.
- **The engine's `FBodyInstance::OverlapTest` and `GetDistanceToBody` count every shape of a body, whatever the shape's own
  collision setting.** (When a body gets a shape that does not collide; 30 November 2026.) A hand was given the template's box
  for its mass alone (`"weighs_as"`, collision off on that shape) and three capsules to collide with: the solver and the scene
  queries passed the box by, and nine scenarios failed `effectors_not_tunnelled`, a hand "2 cm inside" `hand_r`; the palm's own
  thickness read 4.7 cm again. Read a body's shapes for its surface through `SandboxShapes` (`Source/SandboxCore`), which is the
  engine's arithmetic with that one filter, and through `SandboxShapes::Collides` where the shapes are walked by hand.

## Measuring, runs and tests

- **The standing body faces +y and its left foot stands at +x.** Window 8's lunge table (`docs/recon/w8/lunges.py`) took the body's
  left for -x, so six of its eight ways asked the left foot to cross over the right one (and the right the left), and "the long step
  lands short at 0.7 of its length" was written from steps that ran into the other leg. With the foot of the side it goes to
  (`docs/recon/r4/steps_aimed.py`, 2 December) steps of 30 and 40 cm landed within 8 cm everywhere and straight ahead or back 50 cm
  within 6. Before a table of ways is read, look at where the feet stand in its first frame (`trace.json`).
- **The suite's failures under a setting are no measure of what the setting does to a behaviour.** With the stagger's hold at 75
  N·m, 26 scenarios failed, the get-ups first, and it was written (2 December, the eighth window) that the get-ups' gathering step
  leans on the hold; the stand of 150 falls on three seeds then ended standing without the hold as with it (148 of 149, 143 at the
  first attempt, against 150 and 144), and `getup_laid_back`, failing at 75, passed at 0. A scenario's expectations sit at an edge
  and a setting moves it across; what a behaviour needs is read from the tool that counts it over many trials (the stand, the push
  matrix, the tables), on three seeds, before it is written.
- **A strike scenario can pass because it lands on a lucky spot.** `strike_punch_forearm` passed M2 at
  10 rad/s; 2 cm higher the same punch snapped the wrist at 37 rad/s, and adding the collarbones moved the
  arm enough to land in that band. Sweeping the point of impact (and the stiffness: 11, 49, 41, 35, 30,
  38 rad/s for 100 to 300 N*m/rad) showed it. A figure that jumps back and forth as a setting changes
  smoothly is a scenario on an edge; strike more than one point (`strike_punch_forearm_heights`). `strike_punch_shoulder`
  was another: at its point the collarbone turned at 8.2 rad/s, 2 cm above or below it at 26 to 31, and the head as a body
  of its own moved the contact by a frame and showed it (30.7; the same 26 to 31 off the point on both bodies).
- **A pose of zeros must leave a run bit for bit as it was.** `FSandboxPoseRig::Build` keeps the reference
  rotation itself for a joint at 0, and the animation instance writes only bones some pose has turned:
  `Ref * Frame * Identity * Frame^-1` need not round to `Ref` exactly (not measured; the code does not
  rely on it), and a hash moves with the last bit.
- **Do not judge "at rest" by the fastest body.** A hand trembling against the floor (0.5 kg) kept a lying
  character "falling" for good. The controller uses the mass-weighted root mean square over all bodies.
- **Scenario time and controller time differ by one frame:** the controller's first tick comes one frame
  after the body is spawned. Result files use the run's own frame count; do not mix the two. A threat's time in `control.perception`
  is the body's clock; held against a hand's first contact (the run's clock) it was first read 0.011 s off (0.068 for 0.079).
- **The JSON reader takes a number for a boolean and a boolean for a number.** `TryGetBool` succeeds on `1`.
  Where the kind matters (scenario expectations, tuning values), check `FJsonValue::Type`.
- **Automation tests fail on any logged error.** Code that tests call must hand its errors back
  (`FString& OutError`) and leave logging to the caller, as `FSandboxParamStore` does.
- **What a strike does is over long before a run's last frame.** `-Shot` alone shows a standing character.
  Use `-ShotAt` with the times of the hit, and `-Overlay all` to see the contact and the flinch.
- **Overlay text reaches screenshots through the HUD's actor overlays.** With `AHUD::bShowOverlays` set and
  the actor added by `AddPostRenderedActor`, `DrawHUD` calls the actor's `PostRenderFor` with the scene
  canvas, whatever class the HUD is (the engine's plain `AHUD` in a scenario run, `ASandboxHUD` in a
  session). `AHUD::OnHUDPostRender` hands out the debug canvas instead. The lines are a `ULineBatchComponent`
  the overlay owns, emptied and filled again every frame, in the foreground depth group so that they show
  through the character.
- **`Sandbox.Tune` takes all of its values or none, and with one out of range the run goes on unchanged**; it says so only
  in the log. A scenario's console event did that (`step_reach_cm=500`, range 300), and a check scenario whose one value was
  out of range ran the untuned body and measured that. A scenario that tunes expects `tuning_changes`.
- **A motion of a few centimetres does not show on a sheet of pictures.** The idle moves the hands by 4 to 7 cm
  and the head by 4; the film's tiles of a standing body with and without it look the same. Such a motion is
  measured (`body.bodies[].settled_travel_cm`, `metrics.settled_head_travel_cm`) and held by a check
  (`min_settled_head_travel_cm`); the look of it is for the owner in a session.
- **A body that moves by design needs limits that say so.** With the idle, `stand_npc` broke its limit on the
  fastest body after settling (0.05 m/s, written for a statue; the hands go at 0.08) and `pose_lean` its
  `min_pose_offset_deg` of 29.9 for an elbow asked for 30 (the idle turns it by up to 3). Jitter is still
  watched by the angular speed and the joint speed.
- **`body.bodies[].final_location_cm` is a body's centre of mass from where the character was spawned, not a place
  in the world.** Read as world coordinates in a room, it put eleven bodies "standing inside the table". World
  positions over a run are in `trace.json` (bone origins, every 0.5 s).
- **"In motion" by the mass-weighted speed lasts long after a body has stopped:** limbs go on settling above the
  threshold. Friction worked out of the time a dragged body was in motion read 0.55 where the acceleration gave
  0.69. Check a new measure on a case whose answer is known.
- **A run that only asks whether the body ends standing need not run to its end.** Most bodies of the stand are
  on their feet 8 s after the blow and were simulated for 40 s. `end_when_standing_s` ends a run once every event
  is over and the body has been Standing for that long without a break; checked against the full-length runs
  trial by trial before it became the default.
- **A flat face turned from the stage's one light is black on black.** The open hand's plate did not show on a
  scenario's picture at all; the overlay's hands layer draws it as its edges (`-Overlay hands`). Before
  concluding that a thing is not there, draw it.
- **A limit that a missing thing meets is no check.** `max_prop_travel_cm` passed for a prop that was never
  made (it had travelled 0 cm). A run with props checks that they are there (`props_simulated`).
- **A measure can be met by what it was not meant for.** "A hand touches before the trunk" read 100% of forward falls: the
  hands land beside the hips and the head strikes the floor; asked for a hand ahead of the chest, it still read 86%. Look at
  the motion (`film.ps1 -Around`) before a criterion that is met is believed, and run a sharper rule before saying what it
  will read.
- **A check that a thing is its own inverse does not say it is right.** A pose database mirrored without changing sides
  passed "mirrored twice it is itself". Break a measure on purpose and see its check fail before relying on either.
- **The largest change of a command in a frame is not its largest jump.** A swinging leg's is 65 N*m, and 4 of them are a
  jump: read `command_jump_max_nm`. And a frame can have several causes: of 365 N*m 333, 333 and 140 were left with each of
  three put right alone, 26 with all.
- **A tuning file edited while runs go is read by them.** Every scenario run looks at `Config/Tuning` every 30 frames and reloads it
  (hot reload). On 27 November 2026 a value added to `body.json` for code not yet built went in while three stands ran: the running
  processes refused the changed file and kept their values (an error in each run's log, the physics as before), but every process that
  started after it could not read the tuning at all, and one stand of 150 ended with no result. A build that does not know a name
  refuses the file ("is not a tuning value"): add a name and its value in the same build, change the tuning files only while no
  engine process runs (or put the new value in after the build that knows it, before the runs), and run a stand that spans an edit again.
- **Eight falls are not a measure of a fall.** R3's catch and head kept the head off the floor in 8 of the 8 knockdowns by blows (5 of 8
  struck today); on 41 blows of 160 and 240 N*s from 24 directions it struck in 27% (29% today). The knockdowns and the scorecard are a
  few directions at one impulse; a change to how the body falls is judged on many (`knockdowns.ps1 -Directions 24 -Impulses "160,240"`,
  `-ByHand -Directions 24 -ShoveMps 3.5` and `4.5`, run through one sweep), and the few are reported beside them.
- **Check a limit against today's body before it judges a change.** "No joint faster than 30 rad/s in the knockdowns" was written
  for N6 and today's neck reaches 36 after the blow at 90 degrees; the plan said "the arms, when they meet the floor". Read today's
  figure of a new limit before the runs it is to judge.
- **`film.ps1 -Around` is where a film begins (0.1 s before it), not its middle.** On 28 November two films of the commands were asked
  for "around" the moment to be seen with half the span on each side; they began there and missed the lowering and the first motion
  they were made for. Give `-Around` the first moment to be seen, and read the sheet's first time before the film is looked at.
- **A film of a body that lies is framed for the floor.** The cameras `side`, `front`, `back` and `quarter` stand 4.2 m from a point
  at chest height: a body on the floor is about 70 pixels wide of 1280, and a breath that moves an elbow 3 cm is a pixel. On 29
  November the breath's first films and three of L1's were rendered again for it. Give a film of a lying body a camera of its own
  (3 m away, aimed at the floor where the body lies, read from a run's `trace.json`), and look at a still before a film is shown.
- **In a film of two halves the blow must be the same blow.** A kicking foot sent at a lying body delivered 71.7 N*s to the body
  without the breath and 69.4 with it (the chest was elsewhere in its breath), one body stayed on its back and the other rolled
  onto its side and curled: the halves differed in everything, and the breath could not be seen for it. To show one change, strike
  with an impulse, which is the same in both halves; a hand's or a foot's blow is for a film of the blow itself.
- **What needs the renderer runs before a long batch, not after.** With nine engine processes as the bound, a batch of stands of
  twelve minutes started first kept two films waiting, and the owner with them (29 November, L1). Render first, then measure.
- **A baseline keeps whatever push matrix lies in `Saved\Matrix\push`, and a rule's reach is wider than its name.** `l2_legs` was
  saved with the afternoon's matrix of the body before L2 (the suite was new, the matrix was not; `baseline.ps1 -Save` now leaves
  out a matrix older than the suite and says so). And "the matrix 160 of 160 by decision 96's table" was written of a tool that
  judges one row by that table: eleven pushes into the back of a thigh fell that had stood, by the knee's rule, whose 25 cm reach
  the thigh's middle, and the journal did not say so until someone who had not written it compared the two matrices cell by cell
  (29 November 2026, night). After a change to a rule of the body, compare the tables' cells with the baseline's, not only the
  verdict line; a pass says what the tool judges, not what moved.
- **A measure taken at the top of a tick sees a change of state a tick late.** (When a measure times something against a
  state: a lead, a delay, a first moment; 30 November 2026.) The sign of a fall was looked for first thing in `UpdateState`,
  which is also where most falls are called: every fall called by the tilt was seen in the next tick, and each lead was 0.011 s
  long, a third of the 0.03 s it was measuring after a shove. Time against the state's start (`States.EnteredS`), not against the tick the measure
  happens to notice in; and say in the journal which of the two a figure is.
- **A setting found on a tool's own blows is tried on others before it is offered.** (When a tuning is chosen by the scorecard,
  the knockdowns or the matrix; 30 November 2026.) The catching arms' values that put C15 and C16 within their limits for the
  first time were found on the scorecard's shove of 4 m/s and blow of 200 N*s. At 5 and 6 m/s one fall in six still had the head
  at 5 m/s, and at both ends the energy passed its bound. Before a candidate goes on a page: other speeds (`knockdowns.ps1
  -ShoveMps`), other impulses (`-Impulses`), its neighbours one value at a time, and what else it rests on (it rested on when
  the fall is called: `thresholds.fall_tilt_deg` 25 for 35 undid it).
- **What a film showed the owner is read from the film's own scenario, not remembered.** (30 November 2026; read before writing
  what the owner's words were said of.) A row for the owner said "the films those words were said of struck the lying body
  straight into the floor", and a part's first question was built on it; the head's film (`au_cover_head`, made from
  `protect_hit_lying_head` by `docs/recon/living/make_films.py`) struck the head from a side with the very blow the new measure
  called "moves already". A reader who held the written claims against the runs found it. Before citing a film: the line that
  made it, the scenario it names, the event in it.
- **A figure written into a page from a run that was then replaced.** (30 November 2026; read before a table goes to the
  owner.) Of eleven wrong claims a reader found in one night's text, four were figures of a run made minutes before the code's
  last change (a far hand's 1.3 s, a target's 85.5 degrees, a range of energy from seven films written as all sixteen falls',
  and "in every direction" where the table printed above it showed one that was not), and one was a measure compared across a
  switch that changes when the measure begins (energy counted from the fall's call, with arms that now move before it). A
  figure goes into a text from the run that is kept, with its folder beside it; and before two figures are compared, what
  each one's measure counts from.
- **A change taken back with git is still in the binary until the next build.** (30 November 2026; read after `git checkout` of
  source files.) A switch tried and taken out by `git checkout -- Source Config` left the editor's module built with it; the
  next run stopped at once, "'getup.match_within_lost' is missing from the tuning files", only because the value had gone
  from the files too. A change of behaviour taken back the same way, with no tuning value of its own, would have run on in
  every tool until the next build, and the suite's hashes would have been the old code's. After any checkout of sources:
  `Tools\build.ps1`, then the suite against the baseline, before anything is measured or closed.

- **A new body tips a dozen of the suite's scenarios over their edges, whichever way it is tuned.** On FR-66's body four sets of
  tuning each failed 12 to 17 scenarios, a different dozen each time; read one by one, every one sat on an edge that today's body passes
  by a hair (a press of 40.5 N·s for 40, a pelvis tilt of 31.9 degrees for 35, a clip's side chosen on a tie of 0.3 cm). Choose the
  body's tuning by its principle and the owner's tables, not by how many scenarios pass, and put each scenario right by what it is
  meant to show (`docs/testing.md`, "FR-66, the new body").

- **The stand draws a trial again when its body never comes down to the floor, and that hides a body that stands up from a
  table.** `Tools\getup-stand.ps1` keeps a trial only if `metrics.fell` (the pelvis down near the floor); a body thrown onto the
  tabletop that gets up from there (FR-63, `getup.over_surface`; since decision 213 by `getup.table_palms`, and
  `getup.over_surface`, 0 since decision 185 of 1 December, went with its code by decision 584; noted 3 December 2026) never is, so its trial is drawn again and every later trial of
  the seed is reshuffled. A switch that changes what happens at the table then moves the stand's count by three or four first
  attempts either way while the table itself got better (the seventh window: 133 and 137 first attempts on the same values; the
  table's 48 falls run as fixed files gave 43 at the first attempt for 32). Measure such a change on the stand's scenario files as
  they are (`Saved\Matrix\getup_seeds\<label>\seed_N\scenarios`, through `Tools\sweep.ps1 -Files`), and judge the stand on six seeds
  for a change of the table (the three of the rule are not enough there).
- **A rendered run's bones hash moves between builds and between runs of one build, through the fingers.** In the audit of 3 December 2026
  `bench.ps1 -Hashes` held 1950 of 1951 runs and files, the one `scenario-shot` (the rendered `hit_chest_200_falls`): bodies
  `ed0cef06` as before, bones `e15a4382` for `56f943c3`. Building each commit's Source in place, one comment line added at the
  top of `SandboxPlaySubsystem.cpp` moved it; from t = 4 s the finger bones of both hands (and their children) sit up to 6 cm
  apart, the bodies the same at every checkpoint; with `-Tune "poses.fingers.weight=0"` both binaries give the same
  bones hash (`8b253131`). Headless runs and the film of the same scenario were not touched. The cause: a rendered run lets the
  renderer choose the body mesh's level of detail, and once the body lies small on the screen it drops to one without finger bones;
  those keep the pose of the frame they were dropped on, in the middle of the fingers' blend (`poses.fingers.blend_s`), and which
  frame that is shifts with the build, and between runs of one build too (the same binary gave `56f943c3` at 04:20 and
  `e15a4382` at 05:18 on 3 December 2026, the bodies hash the same: what the renderer draws is not stepped with the simulation).
  With `-CVars "r.SkeletalMeshLODBias=-10"` the rendered run gives the headless run's bones hash, `c57203f7`. A moved bones hash of a rendered run with the bodies hash kept is therefore no sign of a change of behaviour;
  run it with that bias before believing it (`docs/recon/audit9/plan.md`, journal). Since decision 249 (3 December 2026) a
  rendered scenario run, and with it every film, forces the body's meshes to their full level of detail
  (`UScenarioRunnerSubsystem`, after the body is made): the rendered `hit_chest_200_falls` gives `c57203f7`, the headless hash,
  run after run. A session still shows what the renderer chooses.
- **A baseline's name is a folder, and saving under a name already taken writes over it without a word.** Audit 9 (2 December
  2026, 23:30) was told to save `audit_before`, the name the audit of 28 November had used for its own baseline and bench; both
  were replaced (that audit's close, `Saved\Bench\audit_after`, and `n2end` keep the same hashes, so nothing was lost this time).
  Since decision 251 (3 December 2026) `baseline.ps1 -Save` and `-SaveRuns`, `suite.ps1 -SaveBaseline` and `bench.ps1 -Label`
  refuse a name in use unless `-Force` is given. Give an audit's baseline its number (`audit9_before`).

- **Two rendered runs of one build do not give the same picture, and a picture early in a run could be of blurred skin.** F1 of
  the face (4 December 2026) filmed the lids twice with the same values: no picture of 20 was the same to the pixel. Part of it was
  a defect: textures come in by the clock, not by the run's time, and at 1.2 s one row's skin was still smooth (9.5 of 255 in the
  mean). A rendered run now loads its character's textures whole before its first picture. What is left is fine noise: about 1
  of 255 in the mean on 80% of the pixels in three views of five, 25 to 42 at most. "The same picture" is held to that
  (`Tools\face-film.ps1 -Diff` with the same values in both rows), never to the pixel, and a before and an after are read by
  the eye. Part of the noise is one shift of the whole picture (1.4 to 1.7 of 255 in the right eye's view between two films of
  F2): take the median difference out before looking for where a change is.
- **A lid's skin is not hidden on the open eye, it is gathered.** F2's plan took "the texels no camera sees on the open eye" for
  the zone to clean; a fan of directions in front of the face saw all but 585 and 845 texels of the two lids. The skin lies
  in a slit under the fold, each texel a fraction of the size it has on the shut eye. A zone of that kind is a share (what the
  open eye shows against what the closing one does, `Tools/python/lid_zone.py`), and what is filled into it shows on the open
  eye a little: the right lid's comb did.
- **A patch filled from its own edge takes what the edge has.** The lid's zone ends under the fold, where the bake has the
  fold's shadow: a membrane from that edge made the shut lid an even brown band. The colour is taken from farther out
  (`lid_clean`'s `reach_tx`). Look at the edge's texels before a fill is stretched from them.
- **`Tools\film.ps1 -Around` is where the strip starts, not its middle, and a window past the scenario's end made a slow
  video.** `-Around 2.4 -Span 4.0` over a scenario of 4.6 s took 2.3 to 4.6 s and missed the two blinks before it; the run's
  last frame came once more under the last time asked, and the video's rate, worked out from the first and last times,
  played 2.3 s over 4.0. The owner was sent it as "real time". The tool now leaves that picture out of the video, and
  `Tools\film-pair.ps1` no longer drops the film tool's warnings. After a video is made, hold its length (`ffprobe`) against
  the span of motion it is to show, and look at frames at the moments named in what the owner is told.
- **The face finder's expression weights are a reading, not the face.** A photo of the face at rest reads as a frown of
  0.42 and a squint of 0.64; an outer brow raised all the way on our face reads as nothing; a smile on one side reads
  more as a dimple than as a smile (F8). Take a weight only as a difference from the same face at rest, use it to say
  which way a trial is off, and judge the expression on the pictures (`Tools\face-match.ps1`).

## Muscles, poses and the standing body

- **A muscle target that jumps puts energy into the body.** The flinch's pose offset first ended with the
  Flinch state; a hit that knocked the body over ended it in one step, the muscles snapped the falling body
  back, and the run gained 13.8 J (`max_energy_gain_j` caught it). Anything added to the target pose fades by
  its own clock, not with a state.
  The same holds for a foot placement switched on at full weight (the calf snapped at 84 rad/s): weights
  ease in over `poses.blend_s`.
- **A point fixed in the world is a moving target for a body that turns.** A leg placed at a world point
  on a body pinned by a ball joint tipped the body, the point moved against it, the leg chased it, and the
  body fell. Test a placement on a welded pelvis (`"lock_rotation": true` on a `pin` event).
- **A sustained push by a hand made the character flinch again every time a flinch ended** (0.35 s), until
  it fell: each contact frame added to the felt impulse. Since M3 part 3 only the impulse beyond the
  smoothed pressure is a hit (`reactions.pressure_s`): one flinch as the hand lands (`effector_hold_chest`).
- **A capture point compared with the support "now" lets the assist hold anything.** It runs away by
  e^(omega t) while a step is under way; compared now with a 30 cm reach, a 200 N*s push was held by the assist
  with 110% of body weight. Compare where it will be when a step lands (`balance.step_time_s`).
- **A decision that waits lets the assist take back the blow.** The capture point is the whole body's momentum
  and a blow gives it in one step; held for 0.05 s, a 200 N*s blow was undone by the assist (three times the
  body's weight) in three frames. Losing balance is decided at once; only "a step is needed" waits.
- **A foot below the standing threshold is still support.** After a sideways blow the far foot carried 14 to
  30 N, under the 20 N of a standing foot; the support polygon shrank to one foot and a step "was needed".
  Decisions take every foot the floor touches (force above 0).
- **Leg turns must not depend on each leg's load.** Weighting the strategies' turns by load gave a feedback
  loop: the lighter leg turned less, the body rolled onto the other, and under a held push it rocked from foot
  to foot with the assist at 0.43 of body weight.
- **Sideways, turning the ankles' targets after a blow lifted the unloaded foot, whichever way it turned**
  (`balance.ankle_side_gain` was 0, taken out on 28 November 2026). A parallelogram lean (ankles and hips together) did the same.
- **Leaning into a held push needs the ankle targets to tilt.** Moving only the strategies' reference and the
  assist's anchors left the ankle muscles holding the upright pose: the assist carried the whole 40 N push.
- **A filter that lets a blow count as pressure counts its momentum twice.** A blow's momentum is in the
  capture point already. The lean and the decision use the force felt in every frame for
  `reactions.held_push_s` (0.3 s); a shove of 0.1 s is not a held push.
- **A hand held at a point pushes harder the more the body leans into it.** Moving the target 4 cm out lowered
  the force only from 138 to 104 N. Test a lean with a scripted force (`impulse` with `duration_s`).
- **A falling body kept reaching for a placed foot's point** and gained 1.7 J; the controller now lets placed
  feet go (eased) when it falls.
- **A leg's target must never jump, whatever changes under it.** Every change of a foot's point or of the frame
  its leg is solved in glides from what the leg was solved for last (`FFootPlacement::GlidedPoint`,
  `FSwing::StartOffset`), not from where the foot happens to be.
- **A foot that has just landed stands on an edge.** The decision took the edge for the whole support and ordered
  a second step after a good one; while the foot settles (`balance.step_settle_s`) its whole sole counts.
- **Braking a stagger through the planted legs lifts the near foot** when it is strong (`balance.stagger_damping_s`
  0.2 against 0.15): the body rebounded off the new support and stepped again.
- **A body that decides it cannot be saved goes over like a plank.** Until the audit of November 2026 a capture
  point beyond one step's reach meant Falling at once: the muscles let go and the body tipped over its heels
  without having moved a foot, also after an 80 N*s push backward that two steps catch. It now always steps, and
  falls when the pelvis tilts or sinks (`thresholds.fall_*`).
- **The collarbones are trunk, not arm.** In the arms' group, with arms soft enough to give way to a hit
  (40 N*m/rad), each collarbone sagged 10 degrees under its arm and laid the arm against the body.
  `FSandboxBodyTuning::GroupOfBone` puts them with the spine.
- **A step that brings the feet back together after a lunge is not an asked step from a stance**
  (`UpdateRegroup`). Four things kept it from working, each found by reading what else acts on the body, none by
  tuning. The ankle strategy's reference was the middle of the feet: it brought the body back while the weight
  shift took it forward (5 cm of 19), so a shift is now part of that reference. The foot left behind held the
  pelvis 15 cm down for a reach it no longer needed: the body sat on the bent stance leg with its centre of mass
  over the heel; a leg lowers the pelvis only by the share of the weight it carries. Waiting for the body to
  stand over the stance foot took a goal far beyond it (the body went on past the foot): the foot lifts when the
  step will hold, the capture point at landing inside the support to come. And once the foot has landed the
  anchors glide from where the body is, so what was left of the shift counted twice and threw the body off the
  far side.
- **"Not upright" is not "falling to the floor".** A body hung up by one hand took the pose of a fall backward
  and held it for good (119 J of muscle work, a pendulum with its knees at its chest). A body that touches
  nothing of the world and does not come down is held up (`UpdateHeld`, `thresholds.held_*`) and hangs in its
  stance's pose; the state is still called Falling, or Lying once it is still.
- **A body on its toes still has its feet under it.** The support polygon is what touches the floor; with the
  heels 1.5 cm up it is the toes alone, and a capture point under the raised heels counted as outside the
  support: a body hit on the back of the head stepped back twice (the one open cell of the push matrix from part 4
  to the audit). Decisions (`DecisionMarginCm`) take the whole sole of every foot the floor touches.
- **A foot on its toes has a sole polygon of its toes only** (`FSandboxBodyProbe::SupportPolygon` takes what lies
  within `sole_tolerance_cm` of its lowest point). Its middle is 12 cm ahead of the whole sole's: where a foot
  will stand, or the place over a foot, is taken with a tolerance that takes in the whole sole.
- **The idle clip is read from its keys, not from its compressed data** (`FSandboxIdleMotion::Load`): the editor
  builds the compressed data in the background, and a run must not depend on whether that has finished. The
  clip is Epic's content, fetched and not committed, and so is nothing derived from it.
- **"The elbow cannot straighten" was written down and believed for two parts; the joint can.** The stance never
  asked. Before planning a change to the asset for something a joint "cannot" do, ask it for the pose
  (`-Tune "poses.stance.<joint>.swing1_deg=..."`) and look.
- **More grip is not more stability.** With the soles at 0.9 on the floor a blow of 200 N*s on a thigh tripped
  the body where it had stumbled and stood, and after a push sideways it froze on crossed legs, in Stagger, for
  the rest of the run; the push matrix called both "stepped" or "fell" as allowed and passed. And a body with 0.9
  against the floor gets up worse: turning into a clip's first pose and coming onto hands and knees it has to
  slide.
- **A step counted from outside is a foot that left the floor for 0.1 s and stood again 5 cm away, and a
  shuffle is just over that.** As a stepping foot lands, the other one hops 5.0 to 6.1 cm, and the push matrix
  read one recovery step as two: the cells that 32 to 48 solver iterations and most weaker assists "lose" in the
  30 N*s row are that, by the controller's own log (`control.recovery_steps` against `control.steps`). Before a
  failed cell is taken for behaviour, read both. (The push matrix counts a step from 10 cm since the owner's
  decision of 24 November; the run's own record still starts at 5 cm.)
- **Two questions asked of two different supports leave a gap between their answers.** "A step is needed" was
  asked of the whole soles with 4 cm allowed, "the body stands again" of the part of the soles that touches. A
  body on the edges of its feet, 2.4 cm outside the one and 6 cm outside the other, did neither, for good, and
  rested there because the stagger's upright hold on the pelvis (up to 150 N*m: 19 cm of an 80 kg body) carried
  it. An allowance for what a body in motion brings back does not hold for a body at rest; a body at rest with
  its centre of mass off its support is being held by the assist. When a state is never left, write down every
  condition of every way out of it and look for the values that satisfy none (`series.csv` has the three
  margins: `com_margin_cm`, `capture_margin_cm`, `decision_margin_cm`).
- **A run that ends in Stagger is not always stuck:** a step that brings the feet back together is made in
  Stagger, and one that lands a moment before the run's end leaves that state in the result.
- **A push matrix of 160 of 160 can stand on a threshold.** The blow of 30 N*s on the head from behind and to a
  side leaves the capture point just under the 4 cm that call for a step; any small change to the body puts it
  at 4.4 cm, the body steps, and the cell is judged by how its feet shuffle.
- **A glide that is cut short has to be gone on from where it was cut.** `PlaceFoot` without `bFromLast` starts a change of
  frame from the frame the leg was going to, not from the one it was last solved in: 21 cm, 27 degrees of the thigh in one
  frame after a lift. Repaired by `balance.lift_smooth` (on since 26 November 2026; the natural-body track's decision 13 in `docs/decisions.md`).
- **What held the head back from turning was the world.** "A slap does not turn the head because the neck is stiff and the head
  round" was written on 25 November; over necks of 40 down to 1 N*m/rad the turn went from 6 to 15 degrees only. The assist's hold
  on the head (10 N*m/rad, 0.2 s: a damper of 2 N*m*s/rad on 0.02 kg*m2) took most of it. When a figure hardly moves with the
  setting that should move it, list every force on the body, the world's among them.
- **A leg's two-bone placement does not place an arm.** Taken over as it was, the pole put the stance's elbow into its own plane
  in the target's first frame (the arm's target turned 21 degrees in one step), and the hand kept the orientation it hung with, so
  an arm held out asked its wrist for 90 degrees; the wrist pushed on its limit and the hand ended 30 cm from its point with arms
  at 3000 N*m/rad. An arm's bend goes over from the pose's plane with the weight, its hand turns with the forearm, and its shoulder
  and elbow are held to their ranges (`FSandboxLimbTarget::bArm`). Test a placement with stiff muscles first: that is the geometry;
  what the arm's own strength leaves of it is its weight.
- **A hand placed near its own shoulder turns the elbow over.** R2's held arm, pulled in, puts its hand `getup.arm_pull_in_cm` from
  the shoulder toward the holding point (27 November, step 12). Worked out anew every tick, the way turned round as the holding point
  passed the shoulder and the arm's target jumped 160 degrees in a frame; held in the chest's space, it still jumped 148 degrees at 25
  cm once the holding hand followed the arm: the placed hand came near enough to its shoulder for the two-bone placement to turn the
  elbow over. At 35 cm the largest jump is 29 degrees, the clip's own. The suite's `control.pose.target_jump_max_deg` told both; read it
  for every new target that a placement makes, and keep a placed hand well away from its shoulder.
- **A placed arm blended by where its hand is passes its shoulder on the way.** R3's catch (28 November) put each hand at 0.9 of the
  arm's length toward the floor; coming in and going out the placement blends the hand's point between the pose's hand and the target,
  that point passed near the shoulder, and the elbow's target turned over by 170 to 178 degrees in a frame in 3 to 9 of the suite's
  scenarios, the target itself never near the shoulder. Blended by the joints' turns (`FSandboxLimbTarget::bJointBlend`, the guard's) it
  does not, and the arm comes in later on that path. `control.pose.target_step_max_deg` over the whole suite with the switch on tells it;
  the scenarios' own limits did not.
- **An elbow's pole that lies along the arm leaves the bend undefined.** R3's catch sent the elbow "back and out", as a reach's; for a
  hand reaching back and out that is nearly the arm's own line, and the upper arm's target turned over by up to 172 degrees in a frame
  in 22 of 96 falls, none in the suite. The pole is chosen across the line from the shoulder to the target. A placement is measured on
  many directions of the motion it serves (`control.pose.target_step_max_deg` over every run), not on the suite alone.
- **A hinge signed by a carried fallback flips when the carrying rotation is near half a turn.** The two-bone placement signs the
  elbow's (or knee's) hinge against the pose's hinge carried by the least rotation from the pose's upper bone to the solution's; when the
  two point opposite ways that rotation, and the sign, are undefined, and the arm's target turned over by up to 173 degrees (R3's catch
  over the fall's reaching poses). An elbow bends about one axis of its upper arm: for the catch's arm the hinge is that anatomical axis
  (the reference pose's, carried by the upper arm, before; the one across the pole's plane after; `FSandboxLimbTarget::bAnatomicHinge`).
  The first repair, the bend's own axis above a threshold of the bend and the old sign below it, kept a turn-over at the threshold, and it
  reached the guard's arm, which nothing in the suite switches on: a rule for one caller is given to that caller alone.
- **A limb's settings outlive the user that set them.** The animation instance keeps a limb end's pole, ease, hinge and ranges
  (`SetLimbBend`, `SetLimbRanges`) until they are set again; R10's struggle drew a leg up with a pole of its own, and the steps' feet,
  which set none, solved with it after: the body got up and staggered, once fell (28 November). A user that sets a limb's settings for a
  limb whose other users set none forgets them as it lets go (`USandboxAnimInstance::ClearLimbSettings`).
- **A limb's solve blended into a pose by the joints' turns flips when the two are nearly half a turn apart.** R10's struggle drew a hand
  in to 25 cm from its shoulder and a foot to 45 cm from its hip; let go into the protective pose (a forearm over the face), the upper arm's
  target turned by 160 degrees in a frame, a calf's by 152 (28 November, with the struggle on). A pole carried with the trunk did not help;
  drawing in to 45 and 70 cm did. A placement far from the pose it is let go into is measured on its release, not only while it is held.
- **A measure that counts one kind of motion misses another that comes first.** C39 asks for the first change of a target after a command;
  the first motion was recorded at the get-up's start, while the cover had already been let go, in the command's own tick and with no
  reaction at all (28 November). Read a criterion's words against what the code records before tuning toward it.
- **A target let go at a point of the world, or moved to where the hand is, jumps.** A limb target's weight fading over 0.15 s at its
  last point of the world, as the body lay and rolled, turned the arm's target over in the first tick of the fade. Three
  more users of an arm did it in one window (28 November): the offered hand let go from where its hand was (131 degrees), R2's held arm
  let go at a point of the world as a body given up for a drag fell (150), the struggle's leg the same; and a pole worked out again at
  the release (129). Let go from the last target, with the pole kept, carried with the chest until the weight has gone (R3's catch's
  way: `FSandboxHeldArms::PlaceArm`, `FSandboxOffer::ReleaseArm`).
- **A thing worked out at the first event it serves does nothing before it.** R3's palm turn read the palm's axes at the hand's first
  touch of the floor, so the turn was never laid on before the touch, and the palm's angle at the touch was 81 degrees with every share
  of the turn. A measure that does not move with the setting that should move it was the sign (as in the solver's entries).
- **A step that waits can keep a step that is needed from being made.** A regrouping step waits for its weight shift for up to two
  seconds, and nothing looked at balance meanwhile: pushed into a wall, the body stood two seconds on the foot by the wall with the
  capture point 20 to 35 cm outside its support, and fell (L1's fifth film, found in L2 by reading its log). Whatever waits before a
  foot lifts (a regrouping step, a follow, a chosen step) gives way to a needed step in the same tick.
- **A foot that carries half the body's weight cannot be lifted for a step.** A chosen step begun in the tick of the blow came down
  8 cm away and tipped the body to its side; a recovery step works because the body is already going off that foot. A step that is
  not needed takes its weight shift first (0.05 s is enough for a push; a step asked for at rest takes 0.1 to 0.5 s).
- **A step made by a body that has stopped reads as "it just takes a step".** After 40 N·s into the back the pelvis goes 8 cm and
  the legs stop it in 0.13 s, while the foot goes 28 cm ahead: there is nothing for the feet to catch (the owner, 29 November 2026:
  "it should catch its balance with its feet"). No timing of the feet changes that, and a body freed to go with the push (the
  stagger's brake off, the pelvis carried, the second foot at once) takes chains of four to nine steps on today's stiff legs, with
  command jumps over C25's limit. Read the pelvis's travel in the trace before tuning the feet; that look is the soft legs'.
- **A weight shift given up in the middle throws the body.** The pelvis's goal goes back as fast as it came; a follow given up after
  0.6 s made two pushes of 80 N·s into the chest fall. A shift is ended by its step, by a needed step, or left to run out.
- **The follow from crossed legs, and the follow after a scenario's own step, are not follows.** The first has to come round the
  foot it follows (three more steps on a floor that grips); the second moved a foot that the scenario had asked to stay. A rule
  for "the step for balance" names what it does not take: a step across, a step asked for, a regrouping step.
- **The last entry of the step log may be from before a fall.** A regrouping step after a get-up was told to bring a foot to the
  one "that stepped last": a step made 11 s earlier, before the fall. State that a rule reads across time is cleared by a fall.
- **A threshold that equals the test blow stands on its edge.** "A step from 30 N·s" with a threshold of 30: a hand that already
  held the forearm took 0.02 N·s of the blow as pressure, and no step was asked for. The files have 25 for the owner's 30.
- **A sum over a contact adds a press that wavers into a blow** unless it is begun anew after the contact began: only the frames
  that push along are added, and a contact that never ends never resets. The chosen step's and the knee's sums begin anew
  `thresholds.flinch_window_s` after they began (the head's and the belly's, older, do not: read by the independent reading of L2).
- **A pole that points down lies along an arm raised to its own head.** L3's palm on a struck cheek first took the guard's elbow, down:
  for a wrist above its shoulder that is the arm's own line, the bend was undefined, and the upper arm's target turned over by 160 to 178
  degrees in the middle of the hold, with nothing else moving (29 November 2026). The pole is chosen across the line from the shoulder
  to the wrist for the place it serves: forward and out for a hand at the head, out and back for one at the trunk. With it the largest
  step of a target over the head's holds is 16 to 45 degrees.
- **The same side's hand does not reach the side of its own head at the ear's height.** The wrist would be 15 cm from its shoulder and
  the elbow, at its 140 degrees, folds to 18.6 (upper arm 28 cm, forearm 26). Asked for anyway, the arm stands with its elbow above
  the shoulder and its hand over the head. An impulse given at the head's middle has no place of its own on the surface, and the
  middle's height is the ear's: such a blow is held at the jaw's height (7 cm lower, 4 forward), the wrist kept 0.37 of the arm's
  length from the shoulder, and the hand bent at the wrist to lie from there toward the place.
  A fist's place has a place of its own and was not moved: a fist at 160 cm met the side of the head 2.1 cm over its middle, and the
  hand stood over the head with its fingers spread (C41, decision 457). Lowering that place did not help; the elbow up and out, the
  back of the head's elbow, did (`behaviour.palm_head_high_cm`). And a place read at the hit is not where it looks when the palm
  arrives: the blow tilts the head, and a place at the ear's height then looks like the crown.
- **The template's hand is a box 6.5 cm thick with 4.7 of them out of the palm.** A palm that touches a head with that box is seen 3
  cm off it, and the box cannot lie on a round head at all: its far edge met the skull and held the palm's middle 4 to 6 cm away,
  whatever the arm's strength (four, six and eight times: the same 4.3 cm). `Specs/physics/npc_body_palm.json` has a flat hand of
  three capsules in the palm's plane; drawn from the wrist to the reference pose's fingertips they tilt 13 degrees toward the palm (the
  reference pose curls the fingers 28 degrees), so they are drawn to where the straightened fingers end. Measure a hand's shape before
  asking it to touch (`GetDistanceToBody` from 20 cm out of the palm and out of its back).
- **A servo on a target that begins before the limb has arrived adds up the way the limb still has to go.** The palm's target was moved
  by what the palm missed from the tick its weight was whole; the arm was still 30 cm away, the servo ran to its cap in 0.3 s the way of
  the travel, and the hand swung past the head and back. It waits `behaviour.palm_servo_after_s` and is slow (a share of the miss a
  second, not three). And a hand whose heel or fingers touch before its palm's middle does was pressed in until the head went back
  and the trunk arched: contacts between the body's own parts do reach `OnBodyHit` (the other component is the mesh itself), and the
  hold sums what its hand presses with, moves a hand that touches along the surface only and takes one that presses over 20 N back out.
- **A forearm reaches the belly across the trunk's front, not from behind the flank; and two hands side by side lie across each
  other.** With the elbow behind and the fingers down, the forearm met the flank's shape and held the palm 8 cm off the belly at any
  strength; side by side with the fingers toward the middle the two hands lay on each other and neither reached. One palm above the
  other, each hand pointing to the body's middle, the elbow out and back by the side: 3 to 6 cm, and it reads as a held belly. The
  log of the body's own contacts told both (which part of the arm rested on what), where two films and three sweeps had not.
- **A contact between two of the body's own parts is told to both of them.** The palm's press was summed in `OnBodyHit` from either
  side of the pair, so every figure was twice the force and the limit of 20 N acted at 10 (found by a reader who had not written it,
  29 November 2026). Take such a sum from one named side.
- **An orientation held to a joint's range from near half a turn away lands at either end of the range.** L3's palm on a struck
  thigh asked the hand to lie across its own forearm; the aim was 150 degrees and more from where the forearm had the hand, the
  wrist's range held the result at one end in one frame and at the other in the next, and the wrist's target stepped 140 to 154
  degrees with every figure of the hold still good (29 November 2026). Mending the release first, where the time of the step
  seemed to point, moved the step into the hold and mended nothing: read the step's time again after every change. An aim far
  from what the joint can do is faded out before it is held to the range (from 90 degrees, none at 130), and a user that lets a
  limb go takes such a turn out first.

## Falls and the get-up

- **The pose of a fall is for meeting the floor, not for lying on it.** Held until the body was at rest it
  made a stiff shape of the body: knocked over by the head, it stood on its head with its legs in the air for
  a second, and on its back it kept its forearms up. The muscles let go `thresholds.impact_let_go_s` after the
  trunk or the head first meets the floor.
- **A recorded pose for a body in the air is not one for a body that lies.** R3's blend of Epic's reaching poses over the
  whole body, kept on as the body lay, held a leg up in the air at rest (the sample's legs trail a body thrown through the air);
  over the arms only, and let go as the body lies, it did not (27 November). Use a recorded pose for the part it was recorded
  for, and film the rest after the fall, not only the fall.
- **A falling body needs a pose of its own and legs that are let go in time.** Holding the stance, it fell
  straight; with a fall pose but its placed feet released over `poses.blend_s` (0.4 s), a body that fell after a
  step met the floor with straight legs. Placements are released over `poses.fall_blend_s`.
- **"Lying" must not wait for "motionless".** With the old rest thresholds (0.05 m/s for 0.5 s) the fall's pose
  kept the body curled up on its back, rocking, and it came to rest after 3.5 s; lying as soon as it is down and
  nearly still (0.3 m/s, 1 rad/s, 0.2 s) it rests after 1.7 s.
- **The muscles of a falling body do work** (10 to 30 J to fold the legs and put the arms out), so
  `max_energy_gain_j` of a fall is no longer near 0; the falling scenarios allow 40 J. Upright it is still 1 J.
- **Letting a clip run further ahead of the body leaves less room before the body counts as lost.** With the
  pelvis allowed 16 cm of height and 20 cm of floor behind the clip instead of 12, the stand went from 45 to 48 of
  50, and a 30 N*s push that the get-up had ridden out now put the pelvis 31 cm off, past `getup.lost_cm` at 30:
  the suite's `getup_push_weak` caught it. The two limits move together. (historical: the clip-following get-up and its
  lags, removed 27 November 2026; `getup.lost_cm` stays)
- **A clip must not wait without end for what will not come.** A foot that lay across the other leg was 29 cm
  from where the clip's first key had it and off the floor; the clip waited for it through six attempts. Bound every
  wait. (historical: the clip-following get-up and its `getup.foot_wait_s`, removed 27 November 2026)
- **The same clip from the same place fails the same way.** A body that gave a get-up up tried again by the same
  clip, five and six times. The matcher prices the motion just given up and its mirror image (`getup.match_given_up_cm`).
- **A body knocked into a wall often does not fall.** Three of eight blows toward a wall 45 to 90 cm away ended
  with the body on its feet against it. A stand of falls draws such a trial again and says how many it drew.
- **A body appears in its reference pose, the arms out, and brings them down in half a second.** The fingertips
  are 57 cm to either side of its axis, at the height of a chair's back. Put 45 cm from a thing at its side, a
  finger appeared 0.12 cm inside the chair and 0.79 cm inside a wall, and no check said so. A thing beside a body
  is 65 cm away or more; `Tools\getup-stand.ps1` refuses a place where the arms would touch
  (`penetration.spawn_world_cm` of a run shows it: 0.034 is the soles on the floor).
- **A get-up that is given up moves the body.** Each failed attempt shifts it by half a metre; a body that fell at
  a wall 166 cm from the table stood, at the fourth attempt, 30 cm from the table. A fall "at a wall" stays one
  only by distance: the stand has those falls in the room's corner quarters and reports how near each came to
  the furniture.
- **A clip that stays where it was put makes the assist drag the body over the floor.** A body that turns into a
  clip's first pose, rolls over or comes onto hands and knees moves 20 to 35 cm, and the clip waited there for the
  pelvis to be pulled back: half the assist's force went into that, and with a weaker assist the clip waited for
  good. The assist was believed to be lifting a body whose arms were too weak; the log line of the failed attempts said
  otherwise (pelvis 30 cm off over the floor, 4 cm in height). (historical: the clip-following get-up, its assist and
  `getup.pelvis_follow_s`, removed 27 November 2026)
- **An assist that is capped always pulls at its cap,** so its share of body weight measures the caps and not the
  need. Sweep the caps down against the stand and read what fails, not the share.
- **A scenario that starts with a fall is written for where that fall puts the body, and every change to the
  body moves it.** With the stance's elbows 20 degrees straighter the blow of `getup_*` left the body on its back
  instead of half on its side: a scripted hand pressed the empty floor, a get-up took 7.3 s instead of 3.7 and
  ran out of its scenario's time, a pressed body needed two attempts instead of one. "300 N costs a get-up 0.2 s"
  had been that one fall; on 150 falls a third of the bodies stay down under it. What something does to a get-up
  is asked of the stand (`-PressN`, `-Tune`, three seeds), and a single scenario holds only what every fall
  shows.
- **No strength of the body draws a line between a light press and a heavy one.** Its legs lift 600 N as they
  lift 300 N, or neither, by the phase of the clip the press finds it in; stiffer legs spoil the get-up nobody
  hinders. What a press does is a rule on the force the body feels (`getup.hold_force_n`).
- **A clip steps a foot that the body is standing on.** A recording brings a foot forward while its weight is on
  the hands or the other leg; the simulated body's weight is where its own feet, hands and friction put it. With
  the clip's time waiting only for the pelvis, the body stood up leaning like a plank from a foot 45 cm behind where
  the clip had it; made to wait for the feet too, it waited for good, at 16 cm, for a foot that carried 525 N. A
  foot the body stands on is where it is. (historical: the clip-following get-up and `getup.frame_follow_s`, removed 27
  November 2026; the led get-up does not lay the clip over the feet)
- **The assist of a get-up takes back a blow unless it is capped and the body may be lost.** With 500 N on the
  pelvis and `getup.lost_cm` at 45, a 200 N*s blow moved the body 40 cm and the assist had it back in half a second
  with 1.2 times its weight. Capped at 250 N (feet 50 N) and lost at 30 cm, the same blow fells it. (historical: the
  clip-following get-up's assist, removed 27 November 2026; the carry's answer is decision 20, a hit takes authority by its impulse, and the entry
  "Half of a stiff spring still takes a push back" below)
- **A scenario about a fall must keep its body down.** With the get-up on for every body, the fall scenarios and
  the knockdowns would measure "at rest for good" at the end of a get-up. A scenario's body gets up only when its
  file says `"get_up": true`; the session's does by default.
- **A clip made for another skeleton cannot be copied bone by bone, even with the same bone names.** The sample's
  mannequin and the MetaHuman body differ in their reference poses by 4 to 21 degrees a bone, partly in how the
  axes lie and partly in how the limbs are held (upper arm 11.6, forearm 12.8, thigh 4.0 degrees apart in
  direction). `FSandboxClipPose` carries over what each bone has turned from its own reference pose, in the space
  of the whole body, and aligns the segments of arms and legs; a run's `control.clips` has the figures.
- **A recorded get-up asks joints for more than the body's have.** Over the sample's four get-ups: the wrist 73
  degrees beyond its range, the foot 48, the shoulder's twist 43, the hip 29. Asked as recorded, the muscles
  pushed into the limits and the mean pose error was 7 to 12 degrees; with every target held to its joint's range
  (`FSandboxPoseRig::ClampToRange`) it is 3. The wrist is a defect of the model, not of the clip: the forearm's
  turn is in the wrist's twist, the two swings are limited in the forearm's frame, so a hand turned palm down has
  its bending back limited by the 25 degrees meant for the sideways bend.
- **A body whose pose is held from outside must not judge itself.** Carried through a get-up by its pelvis for a
  film, it took itself for fallen as soon as the pelvis was laid down, went limp in the Lying state's muscles,
  and the film showed a standing body with its head and trunk hanging. Nothing failed: a film drops the
  scenario's expectations. While a clip's pose is asked for (`SetClipPose`) the controller decides nothing about
  balance; look at the state log of a run made for looking.
- **A weld gives way to nothing.** A body carried by its pelvis through a get-up on the floor (`pin` with
  `follow_clip`, `raise_cm` 0) is pressed 10 cm into the floor and its joints stretch by 6 cm: its limbs are in
  the way and the weld does not care. And the first move, from standing to lying within `poses.blend_s`, swings
  the legs through the floor even at 60 cm (joints at 160 rad/s for a moment). The rig is for looking at poses in
  the air.
- **The sample's clips log load errors that are not failures.** Each names anim notifies of the sample that were
  not copied (`BP_AnimNotify_FoleyEvent_*`); the keys load. An automation test must not load one: it fails on any
  logged error.
- **A count that starts again whenever there is progress does not bound a wait.** `getup.stall_s` (3 s) counts
  while the clip's time stands still; a body that hovers at the lag lets the clip move on by a frame now and
  then, and an attempt lasted 15.6 s, 13 of them in one pose. A wait is bounded by a total (`getup.wait_s`). When
  a limit "cannot" have been passed, look at when its counter is set back. (historical: found on the clip-following
  get-up, removed 27 November 2026; `getup.wait_s` stays as the bound)
- **A scripted force is felt as a press; a pin is not.** `impulse` with `duration_s` goes through what the body
  feels (`SustainedN`), so a get-up under it is "pressed" or "held down". To keep a body from rising without
  pressing on it, pin it (`getup_wait_bounded`).
- **Muscles that chase a point of the world while the body turns do work, and a fall shows it as energy.** Braced arms sent to
  the floor behind a body falling backward gained 83 J (today's fall 30) in the 0.2 s before a hand touched; more damping on them
  left 48 J and kept a blow's fall from rest for 4 s. The 40 J of a fall (`max_energy_gain_j`) catches it.
- **A reference made for another skeleton lies lower than the floor lets this body lie.** Pulled toward a clip's bodies by springs
  from the world, the lying and sitting body was pressed down with 700 to 980 N of its 784 N of weight (its trunk 4 to 10 cm above
  the targets), and that was most of the "assist". The world never pushes a body down (`FSandboxCarry`): gravity brings it down
  unless the floor holds it. When a share of force is far larger than the job needs, log it body by body with its direction.
- **Capping what the world may lift did not make the legs lift.** With the led get-up's upward cap at half a weight per body the
  stand went from 139 first attempts to 70: the body falls behind its clip and the attempt is lost. A cap is not a controller.
- **"Never pushes down" made for a spring's place still pushes down through its damping.** The carry gives a body above its reference
  the reference at its own height, so its spring never pulls it down; its damping brakes a body that rises faster than its reference,
  and on the stand of 150 that was 0.12 of the body's weight downward on average, up to 1.27 weights in a frame. Found only when the
  world's force was measured by direction (`control.authority`, R2's step 2). A rule about a force's direction is checked on the force
  measured by direction.
- **Half of a stiff spring still takes a push back.** Decision 20's hit takes the carry's share in proportion to the impulse; a push of
  30 N*s left half of a spring of 400 N/m per kg damped near critically, and the push was taken back within a tenth of a second as
  before (the chest 2.4 cm off against 2.1). What a share does is measured by what the body does, not by the share.
- **A pull from the world that gets the body up gets it up against a hand too.** Led, two pressing hands did not slow a get-up and
  one holding hand was torn off, until a press took the pull away in proportion; one hand still does not hold. Every new source of
  force is run against the hold and the press (`getup-stand.ps1 -HoldHands`, `-PressN`) before it is called interactive.
- **An angle averaged across its seam points the other way.** The support frame was the mean of the two feet's turns since the start,
  each from -180 to 180 degrees; a body that got up facing about half round from where it started had its feet at 175 and -175, a frame
  at 0, its stance 65 cm "off", a regroup step that turned it round and a fall (27 November, `getup_laid_front`). It showed only on a
  body laid down facing away, and in 6 of the stand's 150 trials. Average turns by taking each on the first one's side of the seam.
  The gaze had the same seam (a target straight behind swung the head between its limits); search for every angle from `Atan2` or a
  twist that is averaged, clamped or compared.
- **A body spawned turned takes that turn for standing.** The controller's references are the pose it starts in: spawned lying
  (`body.rotation_deg`), the assist held it lying and called it a stagger, or the get-up's clip was laid 40 cm from it. A body to lie
  is laid after its control starts (`body.laid_deg`).
- **A body spawned turned about the vertical was taken to face +y.** The support's frame counted the feet's turn since the start,
  so the turn a body was spawned with was lost, and every reader of the frame (the fall's way, the fall's blend, the stepping strategies'
  forward and sideways, the sway) took the body to face +y: one spawned at yaw 90 and pushed backward over a table was judged to fall
  "left" and lay on it with both arms at the ceiling (11 December 2026, the motions' session). Of 83 scenarios struck by impulses alone
  and turned by 90 degrees, 60 behaved otherwise than unturned and 18 failed. Mended by decision 587 (the frame carries the turn at the
  start: 2 and 1 left). A new reader of a world direction as "the body's forward" takes it from the support's frame, never from +y.
- **A clip's name is not what it begins with.** R2's plan had the body roll from its side to its back or front "by the sample's
  `M_ragdoll_getup_roll_L` and `_R`"; read by the motion library (27 November, `control.motion_library`), both begin with the pelvis
  38 to 47 cm up, 2 m from where they end, and only a foot (or nothing) on the floor: they get a body up out of a dive's roll, not a
  lying body over onto its back. Read a clip's first frames (where its pelvis is, what touches its floor) before a plan rests on it.
- **C27's 70 cm lies on a step of the side clips' pelvis.** On `stand_L` the pelvis stays at about 70 cm for a quarter second while
  the trunk comes up from lying flat, so "the trunk as the pelvis first passes 70 cm" reads 57 degrees on the clip and 63 or 80 on a
  body that follows it to 1 or 2 cm, by which side of 70.0 its pelvis is on (R2's step 8: the matcher laid the pelvis a few cm higher
  and half the L get-ups read 80). A figure taken at a threshold is as steady as the motion is where it crosses it.
- **A recorded "shove" is not a recorded stumble.** The sample's `M_relaxed_ragdoll_shove_stand_*_V` stand 0.6 s, are thrown off their feet
  and end in the air for a ragdoll to take: led to their end they fell the body. Probe a clip's pelvis and feet over its length
  (`docs/recon/r4/clip_stumbles.py probe`) before building on what its name promises (R4's stumbles, 3 December 2026).
- **A clip joined to another by its cost alone may run on for metres.** The jump's stumble fits the run's stop best 1.5 s after its low steps,
  at 4.5 m/s: the body ran off the end of the floor and fell 2 m. Bound a join's time as well as its cost.
- **A clip laid by its pelvis goes off its way by its stance.** The lead turned a clip so that its pelvis faced as the body's; the sample's
  standing pelvis is turned from the character's facing by how its feet stand (the neutral starts' by 15.6 degrees, the left foot 43 cm
  ahead; the relaxed walk's, which the owner took, by 7.7), so every led clip went that far off its way and a step to the left went 15.6
  degrees off (R4's steps every way, 3 December 2026). A clip's facing is +y of its root; the body's is +y of the mesh at Start turned by
  its feet (`balance.clip_lead_lay_facing`, 0 in the files, on decision 552's list of switches at 0). Read the log's "turned by" before trusting where a led clip goes.
- **A foot held where the body stands is dragged by its own leg led elsewhere.** `clip_lead_feet_own` holds a planted foot's carry target
  where the body's foot is; the calf and the thigh above it were still led to where the clip has them, 20 to 40 cm away when the clip's
  stance is not the body's, and pulled the foot along the floor (the neutral starts slid a foot 14 to 25 cm in their first 0.3 s). Move a
  held part's neighbours with it (`clip_lead_legs_own`; it and `clip_lead_feet_own` are 0 in the files, on decision 552's list), or
  the hold holds nothing.
- **A pointer into the controller's map of clips does not live past the next clip read.** `Clips` is a `TMap`; reading another clip
  may move every one in it. The old choice of a get-up kept the pointer of its best clip while it read the others (it never showed:
  every hash is the same with it found again by its path, R2's step 8). Keep a clip's key, and find it again after any read.
  (Again in audit 9, 3 December 2026: `SetClipPose` found the clip that led before `HoldClip` read the next, and a lead that goes on
  from a lead, R4's chained walks, read the old clip's pelvis from freed memory that still held the right bytes, every hash as
  expected; it finds it after the hold now.)
- **A body laid on its side tips onto its back by itself.** R2's roll (27 November, step 9) was first written by intuition, both arms
  forward and the upper knee up, to roll the body onto its front; it rolled it onto its back. Every one of eight changes made one at a
  time from a neutral pose, the neutral pose too, did the same in 0.57 to 0.94 s: this body's round back rocks it backward, and an arm
  thrown forward pushes its shoulder back. A pose to the front had to stop that first (the upper arm across toward the floor in front,
  the upper thigh drawn across), and a pose that came in over 0.9 s instead of 0.4 s was too late for both front rolls. Measure what a
  pose does to a body as it lies, one change at a time (`sweep.ps1 -OneAtATime`), before writing a motion around it.
- **A recording's limbs on its floor lie under this body's floor.** Carried to this body, the sample's get-ups have the hands 9 to 15
  cm under the floor on all fours and a foot 10 to 19 cm under it as it steps (R2's step 10, `FSandboxMotionVariant::FitCm`): the
  skeletons' proportions and this body's shapes differ. The carry's springs never pull down, so the reference's lowered limbs gave
  nothing, the muscles pushed the body up off them, and what the world did push downward (its damping) was 0.14 of the body's weight
  (0.09 with the fit). A reference
  carried from another skeleton is checked against the floor where it touches it, not only where it ends.
- **A body the run lays down is "falling" to the controller at its first tick.** With R3's catch on (28 November), every `getup_roll_*`
  and `getup_drag_*` scenario failed: `body.laid_deg` puts the body down at 0 s, the controller entered Falling at 0.000 s and the catch
  reached out with the arms before the get-up. A behaviour of the fall runs only for a fall that began after the controller's first tick;
  a new behaviour of any state is run on the laid scenarios before it is believed.
- **A fall's way can turn round.** A body that sinks forward and then tips back (a tuning changed in the middle of `tune_live_*`) turned
  its sensed way by 180 degrees in 0.4 s; the catch followed it, its target swept past the shoulder and the elbow's target turned over.
  Whatever is aimed by the way is let go when the way turns far (`fall.catch_turn_deg`), not followed round.
- **The time to impact at a fall's start does not tell a blow from a shove.** The state Falling begins late (the pelvis tilted 35
  degrees or 20 cm down when this was found; 30 and 19.6 cm in the files now, `thresholds.fall_*`): 0.25 to 0.40 s are left for a blow of 200 N*s and for two fists through the chest alike, so "no time to catch"
  by that time curls all of them or none (R3's `fall.curl`). And the forward shove by hand reaches the floor 0.31 s after it becomes a
  fall: no arm of the falling body's strength gets forward in that time. What has to happen earlier belongs to the stagger, before the
  fall.
- **An arm that props a falling body is part of how it comes to rest.** Letting R3's catch go the moment the trunk touched (so that no arm
  stayed out under a lying body) kept the sideways knockdowns from rest for 6.3 s and for good: the near arm held the body on its side,
  and its sudden return to the fall pose rocked it. The catch is let go as the body lies.
- **A get-up clip run backward is not a body lying down.** R10's lowering (28 November) runs the clip back, led as it rose: from a
  standing rise the clip's first frames swing the legs up and hold the body a few centimetres off the floor on the world's pull, the body
  is "held up", and it drops when let go; and an attempt the matcher began late (0.8 to 0.97 s into its clip, a body sitting against a wall
  or the chair) ends its run back sitting, its chest 43 cm up, and the trunk falls (head 2.5 m/s) unless the world's pull is let go
  slowly; run back further, to the clip's own start, the clip's lying place was 40 cm off and the body was lost and dropped (3.1 m/s).
  Measure a reversed motion on the stand's late starts by furniture, not only on bodies laid in the open.
- **A rule of a limb's user meets every other user of that limb.** R2's held arm, answering a hand that took the forearm of a body R10
  lowered, turned the upper arm's target over by 159 degrees in a frame (`protect_phase_lowering_hold`); the C26 scenario of the new
  phase found it, the suite could not. The arbiter of limbs (`FSandboxLimbClaims`, R10's step 3) came after it; a new behaviour that
  moves the body under a held arm is still run with a hold in its phase.
- **A shortcut for the first attempt reaches every attempt after it unless it says otherwise.** The command `get_up` shortened the rest
  before a get-up to the reaction time; the scenarios made for it began one attempt and passed. On the stand of 150 a body by the chair
  failed, and the short rest sent it up again before it lay still, seven times; it never stood (with the usual rest it stood after
  three). A change to when a get-up begins is run on the stand, not on the scenarios that show it.
- **What a body does between its own parts does not move it against a drag.** R10's struggle (28 November) pulled the held arms in and
  dug the free heels in with muscles up to 3000 N*m/rad: the two hands, 300 N each, still dragged the body, which the floor holds back
  with at most its friction (about 540 N); only a yank that brings a grip to 450 N for 0.1 s frees it, and that took torque jumps of 600 to
  1450 N*m (C25's bound 439). Before a behaviour is built to beat a rule of the world (a grip, a drag), work out from the forces whether
  the body can at all.
- **A start blended from the body's own pose moves the target to where a displaced limb is.** The suite's largest target step (102 degrees,
  `command_get_up_held`) was read as two users of one arm; it was the start of a get-up 0.24 s after a hand let go of a forearm it had
  pulled away, the target stepping to where the arm was (no command jump with it). Read the command jump beside a target step before
  calling the step a defect.
- **An arm sent to the floor is an arm taken from the cover.** The fall from a crouch (`fall.crouch`, 28 November) first propped with one
  arm whatever was covered; every figure of the 90 hits while rising improved, and `protect_hit_rising_head` failed: C34 asks both forearms
  on the head within 0.6 s, and the second came after 1.48 s. A new user of a limb is run on the scenarios of every user it takes the limb
  from (here the covers', `protect_hit_rising_*`), not only on the measure it was made for.
- **A body lowered by its clip is not a body that falls.** The same fall applied after an attempt given up afraid (R10's lowering, the clip
  run back) brought the lowered head down faster on the stand with a viewer (1.90, 1.18 and 0.94 m/s at most against 1.86, 0.89 and 0.64).
  What answers a fall is not laid on a motion that was already going down slowly.
- **What the world held, muscles within C25 do not replace.** At `getup.strict_release` 1 the world no longer holds a body felled from its
  knees, and after 120 N*s the head lands at over 3.2 m/s in 13 of 30; the fall from a crouch, a braced neck twice as stiff, a rounder back,
  a doubled catch, a quicker or shorter catch and deeper knees all left 10 or 11. Before tuning a body's own answer to a cost a rule
  brings, measure how much of the cost is the momentum the blow itself gave.
- **A pose laid on a lying body moves only what carries no weight.** The breath is the back's arch and the shoulders' rise at the
  lying body's stiffness (40 N*m/rad for the spine, 6 for the arms): on its back the arms move and it reads as a breath; flat on
  its chest the chest is held down by about 70 N*m at the joint under it and the pose asks 7, and nothing moves, whatever the pose
  (27 tried on 29 November). A stiffer spine did not lift it either, and made a body that lies half on its side slide 5 to 11 cm
  and lose its rest. Before a motion is designed as a pose on a lying body, work out what each joint has to lift, and try it on a
  body that lies flat on its front, flat on its back and half on a side: a blow's fall forward and a shove's do not lie alike.
- **The energy a fall "gains" with strong arms is the arms thrown forward, and it peaks before anything touches.** (When
  arms are made stiffer or faster in a fall; 30 November 2026.) Arms eight times as stiff gained 109 J against a bound of 40,
  read as muscles pushing the body off the floor; `energy.max_gain_t` put the peak 0.12 s into the fall, 0.12 s before the
  hands touched. A cap on the arms' torque bounds it (`fall.catch_max_torque_scale` 0.4: 40 J when this was found; 0.35 in the files now), a softer landing does not.
  Read when the gain peaks before deciding what it is.

- **A scenario that switches settings on for itself films a body that is not today's.** `getup_one_foot_stands` (deleted by decision 584) kept the roll onto the
  front and the pace of before decisions 195 and 196 (its case needs them); filmed as "the body by the chair" for decision 201, both halves
  showed a get-up the owner had already turned down, and the owner judged the film by it ("a wooden body"). Before a scenario's film goes
  to the owner, read its `console` events for `Sandbox.Tune`, or take the case from the stand on today's files.

## Hands, the grab and blows

- **The character's bodies do not answer the visibility channel** (the engine's `Ragdoll` profile ignores
  it). Aim traces go by object type (`ASandboxPawn::TraceAim`).
- **A static mesh component with the engine's basic sphere did not become a simulating body here** (valid
  body, `IsInstanceSimulatingPhysics` false; the cause was not chased). Hands are `USphereComponent`s with a
  mesh attached for looks.
- **A scripted hand goes to a point of the world and slides off a body that moves.** Of the two hands of
  `getup_held` one ends on the floor; "two hands only slow a get-up" was measured on one hand from part 6 on, and
  a threshold set between "one hand" and "two hands" from those runs separated nothing. A hand's sustained push
  also reads above its spring's cap (up to 342 N for 300 N: its weight and the body's push against it). Read
  `effectors.list.<hand>.touched_impulse_ns` before believing which hand pressed on what; a press of a known
  size is a scripted force (`impulse` with `duration_s`).
- **Two bodies that stand for one hand have other shapes, and one put where the other lies is inside what that
  one touched.** A ball where a plate lay flat on the chest is 3 cm in the chest. The hand changes its body only
  where the other has room (`WouldOverlap`), and a grip that closes on something is counted, not made a fist.
- **A hand has to be able to reach the speed a scenario asks for.** With the spring's cap of 300 N a target that
  goes 60 cm at 15 m/s is there and back before the hand has moved: no contact, no impulse, "no tunnelling". A
  sweep of speeds raises the cap (6000 N in M2 and here) and reports the speed the hand reached.
- **A soft part retreats from the hand that comes to hold it.** The head leans back on its neck from an
  arriving hand, and "the hand touched it a moment ago" was false when the grip closed. A grab asks what is
  within reach when the grip closes, not what was touched.
- **A hand jointed to one body still collides with its neighbours, and is caught between them.** Holding
  `spine_02` and pulled toward the head, the hand pressed on `spine_04` and its joint carried 556 N of a 300 N
  hand. A hand that holds something collides with no simulated body until it has let go and lies in none. When a
  joint carries more than the force that is put in, look for what else touches the body it is on.
- **A body that is pushed gives way, and is then out of the reach of the hand that pushed it.** A desktop hand
  that reached into the chest and closed its grip half a second later closed it on air: the body had leant back
  3 cm further than the reach. Close a grip while the hand still presses (`Tools\play.ps1 -Demo -Grab`).
  `palm_close_on_chest` closed its grip 0.45 s after the palm had pushed, and passed because the body swayed back into the
  hand in time; with the jumps' repairs it swayed back 0.1 s later and the grip closed on air. It closes while pressing now.
- **A test for "clear of everything" that leaves a whole actor out leaves out the other hand.** Two hands are
  one actor; a hand that had held something was set back to colliding while it lay inside the other one.
- **What a source decides about an effector belongs in its target.** The desktop's foot was made weak at rest
  by the pawn setting the effector's strength from outside: the recording did not have it, and a replay's foot
  had 1800 N where the session's had 40. The bootstrap's record-and-replay step caught it. The strength is a
  field of `FSandboxEffectorTarget` now, and a number of a recorded target.
- **A body that is made weak while it still moves keeps moving.** The foot came home from a kick at 8 m/s and
  was given its resting 40 N on the frame its target arrived: 40 N*s against 40 N. It keeps its strength for a
  settling time. The same for a target that jumps: a weak body drifts to it through what stands between.
- **A target that leaves at full speed at once makes a held stick trail, not strike.** The hand is thrown
  sideways at 130 m/s^2 and its wrist has 20 N*m: the stick turns back and is drawn past the body lengthwise.
  A swing with a thing in the hand gathers speed (`prop_stick_strike_arm`); the film showed it, the figures
  ("felt 0.7 N*s") did not say why.
- **A count of hits needs a rule for what one hit is.** Summed as the flinch sums and set back at each telling,
  a shove of 200 N*s over nine frames was nine hits; once a stretch of rising force, a hand held at the chest
  was six in six seconds. One contact is one hit, and a blow into a contact another (`FeelFrame`).
- **A hand's force cap is not what limits a punch; its spring is.** The spring asks for stiffness times the gap,
  and a target 15 cm inside a body is 450 N at 3000 N/m: raising the cap to 900, 1200 or 1500 N gave the same
  66 N*s. And a punch's impulse did not grow with its speed at all (50 N*s at 4 and at 8 m/s): it was the time
  the hand pressed. When a figure does not move with a setting, find what else bounds it before raising the
  setting further.
- **A rule that switches at one speed makes an edge of that speed.** A blow for every hand that arrives at
  2 m/s or faster turned a scripted push at 2.5 m/s into a punch (17 to 43 N*s, two steps). A blow's strength is
  graded from none at 2 m/s (`effectors.hand.strike_speed_mps`) to all of it at 4.5 (`strike_full_speed_mps`).
- **A scripted impulse is felt at its body's centre of mass, and the chest's is at the solar plexus.** A zone
  for "the belly" that ended 1 cm above it made every scripted blow on the chest a hit into the belly: 20
  scenarios changed for a rule that was meant to touch three. Before a rule about where a hit lands is believed,
  list where the scripted hits of the suite land by it (`control.max_belly_hit_ns` above 0).
- **What a hand delivers is not what the body counts as a hit.** Of a punch's 112 N*s the body sums 63: what
  goes on pressing is pressure. A threshold on the body's side is set from the body's own figure.
- **A kick that looked right in scenarios was weak in the owner's hands, because the scenarios did not kick as
  the desktop does.** The scripted foot came at 28 degrees, the desktop's from a metre under the camera at 54
  (belly) and 65 (head): a blow from below that lifts a head and does not throw it back. A tool a person uses
  is measured on the path that tool makes (`FSandboxDesktopTargetSource::UpdateFoot`), not on one written
  beside it.
- **A head does not fall to momentum.** Kicked 30 cm through, the body fell from three points of nine on
  the head and not from the six beside them: the foot slides off a small round thing on a soft neck. What a hit on
  the head does is a rule on what the head felt (`reactions.knockdown_head_ns`), as for the belly.
- **A person's hand stops where it sees the surface; a scripted punch does not.** "A punch with weight behind
  it" had its target 15 cm inside the body for a tenth of a second and delivered 77 to 113 N*s; the owner's
  punches in the headset delivered 8 to 34 with the same hands. A strike that a person is to throw is measured
  on a target that stops at the surface and goes back at once (`Saved\Matrix\vr_punch_sweep`).
- **Something added to a target that is going back goes back with it.** A follow-through of 15 or 25 cm beyond
  the hand's target left a jab at 11 N*s to the digit: the target, with its speed backward in the spring's
  damping, took it along. And one held at where the fist landed made a hand that came to push stand still.
  The blow is a least depth along its own way (`USandboxEffectorComponent::Update`).
- **A probe written for a ball is wrong for a plate.** "The middle cannot be nearer a surface than half the
  thickness" holds flat on only; edge on, a plate 2 cm deep has not gone through anything.
- **A hand is one frame behind its target by design.** It is given the place for the start of the coming step
  and is there at the step's end: 2.2 cm at 2 m/s, 8.9 cm at 8 m/s, with the best velocity there is. A gap
  measured at the start of a step has that frame in it; do not tune it away with stiffness. Three times the
  force cap takes 0.2 cm off the gap at 8 m/s, a third less mass or twice the stiffness a centimetre
  (`Tools\swing-lag.ps1 -Tune`). "The cap holds the hand back from 6 m/s" was written from the force the spring
  law asked for and was wrong: a sweep is run before a cause is named.
- **A velocity differenced across a jump of the target is a blow.** 116 cm in a frame reads as 104 m/s; added to
  a speed limit it carried the target over the jump at once. Where a target may jump, the jump is found first
  and no velocity is made of it.
- **A test that strikes at a point of the world is written for the shape that was there.** The slap's path ended 4 cm inside the
  old head; the new, narrower head met it at the end of its path, at 1.4 m/s. And the plate of the open hand reaches 18 cm past the
  hand's own point: held with the fingers forward, it met the face with its rear edge. Change the body and these change with it.
- **An effector pressed at rest against the static world sleeps one substep in six.** The player's capsule held against a table
  read a contact force of 300, 300 and 150 N in turn at no speed: the island slept a substep in every six, with no contact in it
  (the pitfall of the solver's sleep in `CLAUDE.md`). The player's body never sleeps (`USandboxEffectorComponent::Start`); the
  hands are left as they were, and a hand's force held against the floor or a wall may read short the same way.
- **A spring's force cap does not bound what a collision delivers; the mass does.** The player's body of 70 kg on a spring capped
  at 300 N walked into the standing character at 1.4 m/s with 26 N*s into the chest and 43 into the belly over its press, and the
  character doubled over (the rule is made for a fist's blow at 40 N*s). At 10 kg (decision 28) the touch is 6 N*s. And a scenario's
  path that starts at full speed asks a body to accelerate faster than its cap lets it: it fell 23 cm behind and caught up at
  2.4 m/s; a path for a body that a person moves eases in as the person's control does (the stick's 0.2 s).
- **A grip that closes is a press, and a press is a hit by the body's own sum.** Scripted hands that came for the ankles at about 1 m/s and
  closed 1 cm into the foot summed 41 N*s on the leg, over R10's line of 40, and the leg was covered for 3 s (28 November;
  `getup_drag_ankles_crouch` since R10 was switched on, the struggle's ankle drags). A hand that comes to take hold comes slowly and
  closes on the surface; what a person's hand does there is to be seen in the headset.
- **A contact's report comes after the solve: the velocities read in it are the ones the contact left.** A fist that struck a lying
  belly with 43 N·s read -0.23 to 0.14 m/s along its push from its second frame, as slow as a hand held still (1 December 2026,
  decision 199). What came at the body is read as the step begins (`SeeComingThings`), and one contact is judged by how it began.
  And a "knock on the floor" cannot be one: the static world never reaches what the body counts (`OnBodyHit`); the knock that gave
  six rolls up was an upturned table resting on the head. Log what touched (the other component, the impulse's direction) before
  naming a cause.
- **"Open" for one user is not "open" for another.** The offered hand followed the player's hand while its grip was under 0.5; the hand
  closing to take it crossed 0.5 a tick before the grab did (0.4 to 0.6 for the effector), and the arm was let go just before the take.
  Once a hand is chosen, it is followed whatever its grip.

- **The pull a hold feels says where the hand is, not where it goes.** A body that has walked up beside a hand that stopped
  is pulled across its way, along the arm, and R4's walk after a pull read that as a hand that had turned: it left for a recorded
  stop past the hand and the grip was torn. Where the hand goes is the held point's velocity (smoothed over 0.1 s), and a new way
  read from it less than 0.15 s after the turn is 30 degrees short (6 December 2026, `balance.pull_walk`).
- **The visible hand is not only looked at: a thing held by its handle is laid on its knuckles.** "Nothing of the physics changes"
  was true of the hand's mesh until decision 483 laid a stick across the mesh's knuckles; the bare hands of decision 494, 0.89 of the
  gloves, moved every scenario with a stick and felled the body in one at its edge. A new visible hand is laid so that its knuckles
  are where the old ones were (`effectors.hand.mesh_wrist_back_cm`), and the stick scenarios are run against the baseline.

## The session, recordings and the headset

- **`-nohmd` does not stop the OpenXR plugin from creating an OpenXR instance at start-up.** With SteamVR
  as the runtime and no headset on, that call took 26 s per launch and ended in "Instance is not viable".
  So every tool launch through `Invoke-Editor` (`Tools\SandboxTools\Engine.ps1`) passes `-nohmd -DisablePlugins=OpenXR`;
  `pack-check.ps1` and `ship-check.ps1` start the cooked game themselves without `-DisablePlugins=OpenXR` (the first with `-nohmd`); a VR
  run must leave both out. The plugin stays enabled in the `.uproject`.
- **Do not switch anti-aliasing back to TSR for VR.** At the headset's render target it cost 8.5 ms by
  itself and halved the frame rate. Renderer experiments go through `Tools\scenario.ps1 -VR -CVars "a=1,b=2"`,
  and every rendered run records the deciding console variables in `metrics.json` (`renderer`).
- **With a fixed timestep the engine does not limit the frame rate.** An interactive session would run as
  fast as the machine allows. `USandboxPlaySubsystem::HoldFrameRate` waits each frame out off the headset; in a
  headset the runtime paces the frames and `ChooseFrameSteps` (decision 567) reads the clock to make a frame one or two steps. These are
  the places in the session that read the clock (the runner and the queue read it only to measure and to time out); neither decides
  what happens in a step, and both must stay outside simulation code.
- **The suite starts every body before the world's first tick; only the session starts one in a running world.** With AQ-20's split
  (decision 582) a body put back in the middle of a session pushed its muscles in the frame it was made, after its mesh's tick but
  with no pose of the mesh yet: Physics Control warned 38 times and `play.ps1 -Smoke` failed while all 440 scenarios passed with the
  same hashes. `PushToSolver` now pushes only once the mesh has a pose (`bTargetsCached`); a change to the tick's order is checked
  with `play.ps1 -Smoke` as well as the suite.
- **A pause set during a frame takes effect on the next one.** The pawn decides at the end of its tick
  whether the next frame steps. The engine also stops updating the camera of a paused game unless the
  player controller has `bShouldPerformFullTickWhenPaused`, and input actions need `bTriggerWhenPaused`.
- **A session and the scenario that replays it are two runs, not one.** A session's process runs no warm-up
  scenario, and its hands exist from its first frame and are made in another order relative to the body. A
  recording of the hands replayed as a scenario agreed with its session in every figure through the first contact
  and was a frame and 0.27 cm off after it. Hold a replay to its session by figures with limits
  (`Tools\record-replay.ps1`) and to another replay by hashes; "the same hashes as the session" was planned and
  could not be.
- **A recording's first frame belongs to one step of the body's life.** The pawn counts the frames the world
  stepped; the session knows on which of them its character was put into the world; the difference is
  `recording_start_s`. A reset during a recording makes a scenario that cannot end as the session did (the
  session says so in its log).
- **A camera locked to the headset is moved under its parent, so it must have one.** The engine sets the
  camera component's relative transform to the head's pose in tracking space every frame
  (`UCameraComponent::HandleXRCamera`). As the root of the pawn, the camera would carry the pawn to the head's
  place near the world's origin, and the hands' origin with it. The pawn's root is a plain scene component, the
  origin of the play space, and the camera hangs under it.
- **The engine hands a controller's angular velocity over as an axis times rad/s, already in its own axes and
  sense of rotation** (`FOpenXRHMD::GetPoseForTime` negates what OpenXR gives, because the change of axes is a
  reflection): `v = w x r` holds with `FVector::CrossProduct` as it is. Linear velocity and position are scaled
  by the world-to-metres value that is passed in (100 for cm). Read from the engine's source; step 4 in the
  headset is the first measurement.
- **Without a mapping context given to it before the session begins, the OpenXR plugin makes an action of every
  controller key** (`BuildLegacyActions`) and sends them as ordinary key events: that is how the squeeze reaches
  the player's input here (`FSandboxXRControllers::ReadSqueeze`). Such events go through the window's focus, as
  a keyboard's do, and the plugin logs a deprecation warning at every start. (So until decision 568: since then
  `FSandboxXRActions` hands the runtime its mapping before the session begins, `tools.headset.xr_actions` 1; `ReadSqueeze`
  reads keys only where a runtime bound its actions earlier.)
- **OpenXR Toolkit (`XR_APILAYER_MBUCCHIA_toolkit`), an API layer installed on this machine, crashed the session
  in the headset 7 s after its start** (an access violation in its DLL, called from the D3D12 RHI), though M1's
  headset scenarios had run with it. `Invoke-Editor -VR` sets the variable its manifest names
  (`DISABLE_XR_APILAYER_MBUCCHIA_toolkit`) for that process. A crash in the headset whose stack starts in a DLL
  that is not the engine's: list the implicit layers (`HKLM\SOFTWARE\Khronos\OpenXR\1\ApiLayers\Implicit`).
- **A session that has logged its start has not shown that it runs.** The first launch in the headset crashed
  7 s in; the check looked for the start's line, found it, and the owner was told to put the headset on. Look at
  whether the process lives some seconds later (and for a session's own lines after the start).
- **Asked before the pawn has begun to play, the pawn refuses a recording without a word** (it has no hands yet).
  `-Record` from the first frame never recorded from step 1 until it was first used by a person, in the headset.
  The session starts it once the hands exist. A path that only a person takes is run once without one before a
  person's time is spent on it (`Tools\play.ps1 -Record x -Seconds 3`, then `record-replay.ps1 -Recorded x`).
- **The runtime's velocity of a controller is not the velocity of the pose it gives.** On PS VR2 through SteamVR
  the pose is predicted for the time the frame is shown at (about 47 ms ahead) and the velocity trails the motion
  of those poses by about 38 ms, smaller by a quarter. Measured on a recording, by fitting the recorded velocity
  to the difference of the recorded positions at a shift.
- **A controller out of the cameras' sight still has a "valid" pose.** It wandered a metre and a half in five
  seconds with a velocity of zero and jumped back 116 cm in one frame; the hand followed at 13 m/s. A pose that
  is not marked as tracked is followed for a moment only (`tools.headset.estimated_follow_s`, so that a mark
  dropped in a swing does not freeze a punch) and is a loss after that, and a target that jumps is not a motion:
  it is caught up with.
- **The grip of the PS VR2 controllers arrives as the Touch profile's grip axis and reads 0 or 1.**
- **Every second body put into a world that has had one is another body from its third frame on.** In a session
  of takes the pelvis of the first and the third fresh character stands 0.03 cm from where the second's and a
  scenario's stand, with nothing touching them, and standing makes half a centimetre of it within a second: a
  touch then lands a frame earlier and 2.6% harder. Not the hands (swapped, it stays with the take), not the
  first seconds of the process, not the order hands and character are made in. A take replays within limits,
  not to the digit; only a session's first body does that. And a shove that leaves the body 4 cm from a second
  step told two stories from that half centimetre: check a wiring with a touch, not with a shove.
- **A character put into the world in the middle of a frame has half a frame of its own.** The session's reset
  is carried out in the subsystem's tick, after the frame's physics, and a take begins with the next frame.
- **The engine makes a controller's vibration last one frame** (`FOpenXRInput::SetHapticFeedbackValues`: its
  duration is the frame's own), and hands the frequency on as hertz. A vibration that is to go on is asked for
  in every frame; asked for once when its strength changes, a held press is silent after 11 ms. Found by a
  reader of the code, not by a test: nothing here can feel a controller.
- **A session with hard blows is not reproduced by its replay.** `vr_check3` replayed ended 153 cm from where
  the session did, with none of its eight falls; `vr_check2`, with weak punches, to 0.00 cm. What happened in
  such a session is in the session's own log, not in `Tools\recording-report.ps1`, which reads a replay. Nor is one whose
  player's body shoves the character for seconds (`demo_walk`, 26 November): the body's first contact replays to the bone and
  the speed, the outcome 5.5 cm and a flinch apart; `Tools\record-replay.ps1 -Walk` judges the first and only shows the second.
- **A hand carried by a moving play space has the play space's velocity too.** The tracked source gave a hand's target the
  controller's velocity in tracking space alone; with the stick moving the play space at 1.4 m/s, the spring's damping (135 N*s/m)
  would have held every hand 6 cm behind a walk. The play space's velocity is added (`FSandboxPlaySpaceMotion`), and a snap turn,
  which carries a hand 15 to 26 cm in a frame (less than a hand moves in one, so not taken for a jump of the tracking), is told
  as a jump: the hand catches up with its new place instead of being flung through what is near at the speed of a blow.
- **A recording replayed with other hands measures nothing after its first hit.** The body stands elsewhere
  from then on and the recorded hands strike the air (9 hits of 51).
- **The HUD in the headset is one canvas across both eyes.** Text was cut between them and unreadable; the pawn's
  HUD draws nothing in a headset. Text for a person in the headset has to be a thing in the world.
- **A kept recording is of the code that made it.** `Recordings\demo_hands.json` was recorded before a hand had a
  grip and had 0 in every frame; a desktop hand has had a grip of 1 since. Nothing showed it, because an open
  hand that is only drawn collides as a fist does. When a recorded value gets a meaning, look at what the kept
  recordings have in it. And a recording carries what the hands were asked for, not what they could do: a
  session's replay scenario switches on the grab and the open hand's body if its session had them.
- **Two sessions are two seeds.** Each session takes the next number of `Saved\Play\session_seed.txt` as its seed, and since
  audit 10 the standing body draws from it (`life.stir`, `idle_look`, `vary`): one binary gave `demo_hands` two hashes in two
  sessions in a row, and `bench.ps1 -Hashes` named every session tool "changed" on 9 December for a change that moved nothing (the
  scenario files differed in `"seed"` alone). The bench gives each session tool seed 1 now; to hold two sessions of one's own
  against each other, set the counter before each (write 0 into the file and the session takes 1).
- **A zero can change its sign and nothing else.** With the camera under a root, the hands' recorded rotation has
  `0` where it had `-0`; the recording of the session without a person differs from the kept one in those
  characters only, and both replay to the same hashes. Compare recordings by a replay's hashes, not by bytes.
- **A session's hands fly into place before its recording begins, and a body that watches sees it.** The pawn makes the hands
  where it stands, and in the 0.7 s before the recording starts they go to where it starts; the replay puts them there at once.
  A body with gaze turned its head after that flight in the session and not in the replay, and the replay ended 2 cm off. A
  session that records shows the body its hands only while a recording runs. Two causes were believed first and ruled out by
  switching each (the hands seen before the replay's recording, a tuning change at 0 s); one behaviour on at a time found it.

- **A resting effector the player cannot see still presses on what the player walks into.** The headset's kicking foot (decision 84) at
  the desktop's rest, 20 cm ahead of the head and 100 cm under it, pushed on the character all through the made-up headset's walk (1195
  N*s of contact against 80 for the kick alone). In a headset the foot rests inside the player's body (`tools.headset.kick_rest_forward_cm`
  0), whose own object type the effectors pass through.
- **What a reset puts back has to include whatever has moved since the reset was written.** A new take put the character back where it
  started; since FR-42 the player walks, and a player standing there had the character put into their body (7.3 cm off), which threw it
  155 cm. The made-up headset's walk never stood there; a route of its own did (`play.ps1 -Demo -Walk -Room`). A take in a headset puts
  the player back too, and a play space put somewhere at once tells its hands so (`FSandboxPlaySpaceMotion::bPlaced`), or they catch up
  from where they were at 1.5 m/s through what lies between.
- **In a headset, an answer the player cannot see is no answer.** On 29 November the owner pressed X by a standing character and
  "nothing happened": the body had refused `give_hand` (it is a lying body's), the answer was in the log, and the controller buzzed
  as it does for a command taken. A command's answer comes back to the player (`ASandboxPawn::TellCommandAnswer`: two pulses for a
  refusal). Read when: a new command, button or gesture in the headset.
- **A second session with the first one's `-Record` name wrote over the first one's first take** (the same morning; its log had been
  copied aside, the takes `_2` to `_7` have their own folders). `play.ps1` now picks a free name (`<name>_b`) for a person's session.
  Read when: anything that writes under `Saved\Recordings`.
- **DLSS's default preset saved nothing at the headset's size** (11 December 2026, decision 580): at 66.7% the stand's frame at the
  face was 7.84 ms for TAA's 7.98, two features of 3169 x 3230 (one an eye) costing what the fewer pixels saved. Preset E, the plugin's
  convolutional model, `r.NGX.DLSS.Preset=5`, saved 2.1 ms. Read when: an upscaler tried at the headset's size; any "DLSS on" figure.
- **DLSS chooses its mode by the view family's upper bound of the size, not by the size of the frame** (the same day): with the
  project's dynamic resolution, whose upper bound was 1, it chose DLAA and an ensure of the plugin fired at the first smaller frame.
  The bound is now `sandbox.DynamicResolution.MaxPercent`. Read when: a size set any other way than `r.ScreenPercentage` with DLSS on.
- **The render thread's time the runner and `stat unit` show includes its wait for the GPU** (the same day, a trace): a render
  thread "as long as the GPU" is a GPU that holds the frame; its own work was 2 of its 8 ms. Read an Insights trace before
  calling the render thread a bottleneck. Read when: a frame's parts are compared.
- **The editor's binary hitches where a cooked game does not** (the same day): in `frame-budget.ps1`'s view `props` the editor
  had a frame of 69 and then 105 ms in the hands' part of the game thread, the cooked game none over 10.4 ms. A hitch measured in
  the editor is checked in a cooked game (`-Cooked`) before it is worked on. Read when: a hitch in a session or a run.

## PowerShell, scripts and building

- **`Saved\Tools` holds hand-written scripts, not only runs.** `clean-saved.ps1` leaves it alone for that reason; a folder there
  deleted as "a tool's work folder" (decision 595, `likeness`) took the head's measuring scripts the documents cite and the owner's
  answers of 6 December with it; they were rebuilt from the sessions' records, the pictures not. Before deleting anything under
  `Saved\Tools`, list its scripts and text files and search the documents for its paths.
- **A module's private precompiled header takes the place of the engine's shared one.** Includes a file took from the shared one
  without naming them are gone with it: two of the runner's files lost `UPackage` (decision 583). A file builds with its own includes;
  the precompiled headers (`SandboxBodyPCH.h`, `SandboxHarnessPCH.h`, `SandboxMeasurePCH.h`) hold the engine's headers only, so an edit of
  the project's headers does not rebuild them.
- **An object the collector must see stays a `UPROPERTY` of a UObject.** Point 9 moved the controller's two surface materials into
  a part, a plain class, with their `UPROPERTY(Transient)` lines: there the marks mean nothing, and the collector took the materials in
  the scorecard's 60 s stand, which crashed at its end ("Object is not in global object array"). The suite's runs end before the
  collector runs, and every hash stayed the same; only `bench.ps1 -Hashes`, whose tools run longer, found it. They are the
  controller's again (decision 583).
- **A new source file's name is checked against every module's before it is written.** A part named `SandboxBodyStates` overwrote the
  state machine's `.cpp` and shadowed its public header (point 9, step 5); the link failed, and the part was named `SandboxBodyStateFlow`.
- **A `.ps1` file without a byte order mark is read by Windows PowerShell 5.1 in the machine's code page.** (12 December 2026.) A
  script in the scratchpad that called `Tools\film-pair.ps1 -LabelA "сейчас" -LabelB "новое"` wrote the labels as mojibake on the
  film (`Saved\Films\shu_chair43`), and nothing failed; the same call from Git Bash gave the right letters. Call with a label that is
  not ASCII from Git Bash, or write the script with a byte order mark, and look at a frame of the pair.
- **Git Bash turns an argument that begins with `/` into a Windows path.** (2 December 2026.) `-Item
  '/MetaHumanCharacter/Optional/...'` given to a PowerShell script from Git Bash arrived as `C:/Program Files/Git/MetaHumanCharacter/...`;
  the editor found no such asset and the step went on without it (three builds of the MetaHuman with no hair). Set
  `MSYS_NO_PATHCONV=1` before such a call, or call from PowerShell; a script that loads an asset by a path fails when it is not found.
- **`Set-Content -Encoding utf8` in Windows PowerShell 5.1 writes a byte order mark.** A one-line fix of a time in
  `docs/testing.md` by `(Get-Content -Raw).Replace(...) | Set-Content -Encoding utf8` put three bytes before the title (2 December, the
  eighth window), which a markdown anchor or a diff then carries. Edit documents with the editor; if a shell has to, use Python with
  `encoding='utf-8'` and `newline=''`, and look at the first bytes after (`head -c 3 <file> | od -c`).
- **A Windows path in a Python string written through a heredoc can become a control character:** `CLAUDE.md`'s entry on the
  heredoc, which holds it for every part since audit 9 (3 December 2026). Here its first case: `Saved\Recon\w8\films` went into
  `docs/decisions.md` as `w8` and a form feed (2 December 2026); a `\k` only warns.
- **Keep the `AndroidFileServer` plugin disabled in the `.uproject`.** When it is enabled, the editor
  appends a section with a generated `SecurityToken` to `Config/DefaultEngine.ini` on first run, which
  must not be committed.
- **PowerShell variable names do not tell case apart, and a typed parameter converts what is assigned to
  it.** In a script with a `[string]$Metrics` parameter, `$metrics = Read-JsonFile ...` stores the text of
  the object, and every field of it reads as empty. Give locals names no parameter has. (Again on 2 December 2026: a list made
  from a `[string]$Steps` parameter into `$steps` came out as one string, "grow import"; `$stepList` since.)
- **Scripts target Windows PowerShell 5.1.** No `&&`, ternaries or null-coalescing.
- **Moving a file is not a way to take a job from a shared queue.** Windows renames through a handle; two
  processes can each open the file before either renames, both renames succeed, and neither process can then
  read "its" file. About one job in a thousand was run by nobody. A job is taken by writing a marker while a
  lock file is held open for writing (`UScenarioBatchSubsystem::TakeJob`), and a job without a result now prints
  `QUEUE WARNING` and keeps the processes' logs under `Saved\Queue`.
- **A process started with `UseShellExecute = $false` holds its starter's output open.** It inherits the handles of the shell
  that started it; a pool's engine process started that way kept the pipe of `pool.ps1 -Start *> file` open, and the call that
  redirected it returned only when the pool exited on its idle limit, ten minutes later (a build after it "hung" for as long).
  A process meant to outlive its starter is started through the shell (`Start-Process -WindowStyle Hidden`), its environment set
  on this process around the start (`Start-PoolProcess`).
- **PowerShell hash keys do not tell case apart either.** `@{ s = 0; S = 0 }` does not parse, and a script that
  does not parse fails at once: run a new helper once in the foreground before a long batch in the background.
- **A `TUniquePtr` to a type that is only declared does not compile in a `UCLASS`** (C4150 from the generated
  code); `UScenarioBatchSubsystem` owns its log device through a plain pointer.
- **A tool that checks only that its output file exists passes an old file as new.** `Tools\film-pair.ps1` looked for `film.mp4` in a
  folder that is the same on every run; a side whose run failed would have shown the last run's film under the new label, and said OK.
  Delete what a step is to make before it runs, and judge the step by its own verdict (found by the review of 27 November).
- **`@(, @(1, 2), @(3, 4))` is not a list of two pairs in PowerShell.** The comma binds to the first item only and wraps it
  once more; the first pair of every such row was never judged. And `Measure-Object` over the `$null` that an empty
  list becomes reads 0, which is within most limits: say what a figure that is missing means.
- **`git diff > file` in PowerShell 5.1 writes a patch `git apply` refuses.** The redirection writes UTF-8 with a byte-order mark and
  turns every line ending into CRLF; the blobs have LF, and every hunk "does not apply" (`--ignore-whitespace` applies it and turns whole
  files into changes). Write patches with `git diff --output=<file>` (R10, 28 November: the start's patch had to be normalised before the
  R10 diff could be made against a temporary index of the start, `GIT_INDEX_FILE`).
- **A file copied back keeps its old time, and the build calls the binary current.** After a patch was taken back, built, and put on
  again, the files were restored by `Copy-Item` from a backup: their times were older than the binary built from the reverted code, the
  build took 1 s, and the tests ran on the reverted code (62 tests instead of 63; a parser test failed on the new event). Touch restored
  files (`(Get-Item f).LastWriteTime = Get-Date`) and check the test count after such a build.
- **`git diff -- <files> --output=x` writes nothing.** After `--` the option is a path; the patch went to the screen and no file was made
  (28 November). Options before `--`: `git diff --output=x -- <files>`.
- **A new `.cpp` regroups the unity build, and names that two files declared quietly clash.** Two file-scope constants of
  `SandboxCarry.cpp` and `SandboxFingerRig.cpp` hid names of other files once a new file moved them into one group (C4459 as an error,
  28 November). Name file-scope constants after their file (`CarryGravityMps2`).
- **A film pair without `-Tag` is filed under its scenario's name, over any pair made of that scenario before.** The pair of decision 79
  (`protect_hit_rising_trunk`, `getup.strict_release` 0 and 1) wrote over decision 58's (the same scenario, R3 0 and A), which the
  documents still named (28 November, evening; made again). A pair that a decision or a page names is made with a `-Tag` of its own.
- **A switch a script takes and does not use says nothing.** `play.ps1 -Demo -Grab -Shot` ran the demo, printed `PLAY GRAB OK` and made
  no picture: `-Shot` rendered only the self-test (28 November). It refuses now. A new parameter is either used on every path that takes
  it or refused where it is not.
- **A sweep set that switches a value a scenario switches itself measures nothing new and fails `tuning_changes`.** `-Sets
  "behaviour.struggle=1"` on scenarios that set it by their own console event made every run fail; and `-Sets "|"` runs the files twice.
- **A value added to `Config/Tuning` before the build that knows its name makes every run an error.** The sweep of six cells came back
  with no `control` in any `metrics.json` and the reader fell over a missing key; the cause was the next part's names already in
  `body.json` (29 November 2026). Build before running anything after a new name goes into the files, or keep the names out of the
  files until the build has them; a reader of runs prints a run's `error` when it has no metrics.

- **`powershell -File script.ps1 -Name ''` loses the empty string.** A tool that called another with `-Folds ''` got "Missing an
  argument for parameter 'Folds'": the empty argument does not survive the command line. Leave the parameter out and let the
  callee's default stand, or give the callee a word for "none" (4 December 2026, `Tools\lid-close.ps1`).
- **An editor process can stay after `LogExit: Exiting`, its result written.** (4 December 2026.) A bare
  `UnrealEditor.exe -ExecutePythonScript` run from the shell wrote its JSON, closed its log and stayed for ten minutes as a
  process of one thread, holding the shell that waited for it and, by the two sessions' rule, the other session's editor.
  `Stop-Process` ended it. The tools' own editor runs go through `Invoke-Process` with a timeout; a scratch run is watched
  by its result file, not by its exit.
- **The gate's commit check reads the tree as it is while it runs.** (11 December 2026.) It waits for a tree that differs from
  HEAD only before it starts: begun on a clean tree after commit 7423e56, it built that commit and then ran the smoke tier with a
  tuning value written into `Config\Tuning\body.json` after it had begun, which its build did not know: 30 of 31 scenarios "could
  not run", a FAIL of a commit that was sound. A FAIL whose smoke says a name "is not a tuning value" names the tree, not the
  commit; the next commit's check settles it.


## Assets, the MetaHuman, maps and lighting

- **`/Engine/Tutorial/.../TutorialTPP` is not a usable ragdoll.** It explodes when all bodies simulate.
  Use the stock mannequin copied by `Tools\fetch-stock-content.ps1`
  (`/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple`).
- **Physics assets can contain non-rigid constraints.** The stock mannequin has one (`UserConstraint_0`).
  `FSandboxBodyProbe::MaxJointStretchCm` only measures joints with all linear axes locked.
- **Headless runs do not render, so nothing is "recently rendered".** Skeletal meshes must use
  `AlwaysTickPoseAndRefreshBones` and disable update-rate optimisation, as `ASandboxRagdollActor` does.
- **The stock MetaHuman physics asset cannot be simulated as it is.** Three defects, all fixed by the
  generator for `PA_SandboxNPC` and found in the stock `PHYS_SandboxNPC` (scenario `drop_metahuman` drops a stock asset, today the default body's own
  `PHYS_SandboxNPC70W`):
  joint anchors sit 1.5 to 3.6 cm apart on all 15 joints, because they were placed for another body's
  proportions (M1 reported only the worst one, `spine_02`); every joint has an orientation motor that pulls
  it away from the reference pose; and the foot shapes do not lie flat on the floor. See `Specs/README.md`.
  A body that jumps or changes shape in its first frames has one of these; `metrics.json` shows the anchor
  gap and the spawn-pose angles per joint.
- **`FPhysicsAssetUtils::CreateNewBody` switches collision off between the new body and all earlier ones**
  unless `FPhysAssetCreateParams::bDisableCollisionsByDefault` is cleared. The generated NPC asset had every
  one of its 120 pairs off from M1 to M3: no self-collision, a forearm 17 cm inside the chest after a fall.
  The generator's log listed "colliding bodies" from its own plan, not from the asset. Read such a fact
  back from the asset: `penetration.self_collision_pairs` in `metrics.json` is what the run-time asset
  allows (127 for the NPC of 18 bodies, 144 since the head is a body of its own), and a metric that reads exactly 0 in every run is a metric to distrust.
- **Bodies that collide must not overlap in the reference pose.** They push each other apart from the first
  step: with the two thighs colliding (1.4 cm into each other) the standing character's feet turned at
  1.3 rad/s and the assist's load went from 0.05 to 0.22. Such pairs go under `collision.disable` in the
  spec; `penetration.spawn_self_cm` and the check `spawn_pose_clear_of_itself` find them.
- **The engine's joint axes: twist is the frame's X, swing1 its Z, swing2 its Y, and limits are symmetric
  around the parent-side frame.** An asymmetric range needs that frame turned to the middle of the range;
  `FPhysicsAssetGenerator::ComputeJointFrames` does it. The two swings are limited each by itself, as a box,
  not together as an ellipse: the engine's joint solver (the linear one, which every joint uses unless told
  otherwise) takes the turn apart into a twist and a swing and limits the swing's two angles separately
  (`FPBDJointCachedSolver::InitPyramidSwingConstraint`). The project believed in the ellipse from M2 to M3
  part 5, and added the collarbones for it.
- **A soft joint limit of the stock asset is not soft.** Stiffness 50 and damping 5 in the engine's
  acceleration mode hold a joint within 1 to 2.5 degrees of its range in a knockdown; a hard limit holds it
  no better and bounces (46 J gained against 26, rest after 4.0 s against 3.6). What a joint does at the end
  of its range is written in the spec (`"limit"`), not taken from a template without knowing.
- **Regenerating a map discards its baked lighting,** and the bake re-saves the map. So map generation is
  skipped while the map is newer than its spec, and the bake keeps a `.bake.json` stamp beside the map to
  know whether it is current. File times alone cannot tell.
- **The first lighting bake on a machine takes about 90 s, later ones 12 to 17 s** (Preview quality, the
  test room).
- **The MetaHuman's corrective blueprint runs on our body.** "No Animation Blueprints" was read as "none is there", and the
  plan said the skin had no correctives. The assembled mesh brings `ABP_Body_PostProcess` as its post-process blueprint and
  the engine runs it. It sees the pose the muscles are asked for, not the simulated body, and switching it off changes every
  hash by rounding. Ask the bones (`trace.json`, with the mesh's bone names from an editor script) before saying what moves them.
- **Editor Python needs `PythonScriptPlugin` enabled in the `.uproject`.** Without it `-ExecutePythonScript`
  is silently ignored and the editor just sits open.
- **MetaHuman needs the engine option "MetaHuman Creator Core Data"** (Epic Games Launcher, engine tile,
  Options; about 6 GB). Without it the log says "Optional Content folder not found", skin textures are not
  synthesised and the assembled character is incomplete.
- **MetaHuman assembly raises script errors that are not failures.** `build_meta_human` throws "Cannot break
  link ..." for Control Rig graphs in the engine's own face assets even when the assembly succeeds; the
  script judges the build by the assets it produced and reports the message as a warning.
- **A MetaHuman is two skeletal meshes** (body and face) plus a Blueprint that joins them. Loading only the
  body mesh gives a headless character.
- **MetaHuman scripting.** `Tools\metahuman.ps1` runs `Tools\python\metahuman_build.py` in the full editor
  (not a commandlet). The `rig` and `textures` steps call Epic's cloud; the first run opens a browser for an
  Epic sign-in, which a person must complete, and later runs reuse the stored sign-in. Never pass account
  credentials on the command line. The rig state is not exposed to Python; `can_build_meta_human()` is true
  only when the character is both rigged and textured.

- **An element of an `unreal.Array` of structs is a copy in editor Python.** `for c in editor.get_body_constraints(ch): c.is_active =
  True` changed nothing, and `set_body_constraints` was handed the old values without a word: the body came out 178 cm for 168 asked.
  Change the element and put it back (`constraints[i] = c`), and read the result back (`Tools\metahuman.ps1 -Steps body` prints how far
  each measurement is off).
- **A MetaHuman's body changed after its rig is not what the build assembles.** The `rig` step said "already rigged" and the build
  gave the old body to the millimetre. `-Steps unrig,rig,build` (`remove_face_rig`, then the cloud's rig again).
- **A preset MetaHuman comes dressed, and its outfit cuts the body mesh away under it.** Walter's build had no vertex between 70 and
  80 cm nor above 126: the actor shows the body and face meshes only, so the trunk would be a hole. `-Steps bare` takes every wardrobe
  item off before the build. The model's own measurements and the mesh's differ by 1 to 4 cm, and not by a constant: set the targets so
  that the mesh meets the figures (`docs/recon/body70/measure_body.py`).
- **A MetaHuman's clothes come out of its build as a mesh of their own, and the body mesh is cut under them.** (30 November 2026,
  FR-68.) The actor shows only the meshes a scenario names, so the clothes go into `attached_meshes` (`docs/recon/body70/uniform_on.py`);
  they follow the body's bones and collide with nothing, and every hash stays. The clothing's material instances are made again by
  every build: colour them after it (`Tools\metahuman-outfit.ps1 -ColorOnly`). The shared garment assets land in
  `Content/MetaHumans/Common/Optional/Clothing` and are committed with it. A wrapper that sets `SANDBOX_MH_NAME` for an editor script
  aims it at whatever name it holds: dressing a trial copy, the first run dressed nothing only because the call failed before it
  saved; the scripts now refuse the default character unless `-DressDefault` names it.
- **The plugin's conform folds a head it was not made for.** (2 December 2026, head replacement.) `conform` on the freelancer's head
  (a sculpt of 181 thousand vertices, its own topology) folded the nose into a cone and shrank the ears whatever the iterations: the
  face is fitted instead to the MetaHuman's own skin wrapped onto the head in Blender (`Tools\python\head_wrap.py`, deleted by decision 553, git keeps it) and given by
  `import_from_template` with its vertices matched by UVs (`metahuman-head.ps1 -Steps template`). In Python the parameters are spelled
  `match_vertices_by_u_vs` and `unreal.MetaHumanAlignmentOptions.NONE` (not `match_vertices_by_uvs`, not `AlignmentOptions`), and the
  call returns an `unreal.ImportErrorCode`, not an exception. The face rig of the character it was copied from stays on a fitted face
  until it is taken off (`-Steps unrig`): an export or a build shows the old face's rig on the new shape.
- **A face fitted by landmarks and closest points gets its lids wrong without a sign.** (2 December 2026.) The contours of the
  lids meet the lid or the eyeball by chance, and the target's eye openings are holes: the fitted lids were jagged and thin and
  the opening missed the head's by 15 degrees about the eyeball, and only the owner's eye on a close picture saw it. Measure the
  opening about the eyeball's centre on both meshes, and carry the MetaHuman's own lids onto the new eyeball
  (`Tools\python\head_lids.py`, deleted by decision 553, git keeps it).
- **The eye opening about the eyeball's centre is not the one the camera sees.** (2 December 2026.) The MetaHuman's lid edge is
  thick and stands off the eyeball: matched to 0.5 degrees about the centre, the opening seen from the front was a fifth larger than
  the delivery's, taller, with a blunt inner corner, and the face looked less like it. Measure the opening as the front sees it
  (rays straight back, the eyeball before the skin) on both heads (`Tools\python\head_lids.py`, its front pass; deleted by decision 553).
- **A colour map made by a generator can carry a pattern that no normal map shows.** (2 December 2026.) The delivered head's
  BaseColor (made with Meshy AI) has cells some 3 mm across, as of a reptile's skin, with light baked in; at 2048 and from afar
  it reads as skin, close up as scales. Look at a close picture of the colour alone (`head_bake.py colour_detail` softened it; deleted by decision 553, git keeps it).
- **A groom's colour from Blender arrives only per point, in three components, and turned.** (2 December 2026.) Unreal's groom
  builder reads `groom_color` from the points (a value a strand is kept and not used), its Alembic importer reads attributes of
  one, two or three components and drops Blender's colour type (RGBA) without a word, and Blender's Alembic export turns every
  vector attribute from Z up to Y up, (x, y, z) to (x, z, -y): a grey came out black, then yellow. `Tools\python\hair_groom.py`
  writes a float vector a point, turned the other way. To see what arrived, draw the groom with its colour alone.
- **Unreal's hair shading draws a light base colour far lighter.** (2 December 2026.) The base colour is taken as absorption:
  a palette of 0.6 to 0.8 linear drew chalk white under the room's light, and silver grey at a third of it. Judge a hair's
  colour on a film, not by the numbers.
- **An `.abc` imported by script becomes a geometry cache unless the hair's factory is named,** and that factory knows no `.abc`
  without the `AlembicHairImporter` plugin: "Unknown extension 'abc'". The groom's binding is made by
  `unreal.GroomLibrary` (the class's script name, not `GroomBlueprintLibrary`); a rendering group's material slot name is not
  open to Python, and a group without one draws in slot 0.
- **A MetaHuman face posed by our code is posed again by its own post-process blueprint.** (2 December 2026.) The face mesh
  carries an animation blueprint that runs after any instance: the MetaHuman's rig with every control at 0. On a skeletal mesh
  component given our own pose it gave a neutral face in every frame and no sign of why. `SetDisablePostProcessBlueprint(true)` on
  the component (`USandboxFaceRigComponent`).
- **A groom binds only to a skeletal mesh component and is drawn in its asset's materials unless told otherwise.** (2 December
  2026.) A `UGroomComponent` under a poseable mesh is refused (the engine casts its parent to `USkeletalMeshComponent`). And a
  MetaHuman's colour for its brows lives in the material instances its build writes next to the groom, set as overrides in the
  character's blueprint: a groom given only its asset and binding is drawn in the common `MI_Hair`, and any colour set showed no
  change (a red dye found it). `body.attached_grooms` takes the materials by slot.
- **A MetaHuman's haircut is drawn bald from a few metres.** (3 December 2026.) A groom picks its level of detail by the size of the head
  on the screen, and the wardrobe's haircut leaves its far levels empty: the run shoved into the back, filmed from 6 m, showed the
  body bald while every near film had its hair. `FScenarioStage` now asks every groom it attaches for its first level
  (`SetForcedLOD(0)`), as rendered runs already force the body's mesh level (decision 249); drawing only, no hash moves. A film
  from far away is checked for the hair before it is shown.
- **A MetaHuman build leaves the grooms of earlier builds where it writes the new ones.** (2 December 2026.) After four brow styles
  were tried, `Content/MetaHumans/<name>/Grooms` held four bindings, and a tool that took every binding there drew four brows on one
  face. The build step now empties the folder first; an asset a loaded one holds stays, older than the face, and is not taken.
- **An FBX exported from the editor carries seams, LODs and the old normals.** Its skin's vertices are split at every UV seam (weld
  by position before any arithmetic over the surface), LOD 1 to 7 come in the same file (take `_LOD0` only), and an export of a
  fitted face carries the normals of the face it was made from: drawn with them the skin shows patches; clear them
  (`Tools\python\head_look.py`).
- **The Optimized MEDIUM build draws the face at LOD 3.** (2 December 2026.) The built face mesh's LOD 0 has 4067 vertices, its
  skin's material is `head_LOD3` with 2048 textures and a 256 baked normal of the finer LODs: a fold of a few millimetres in the
  fitted shape (the freelancer's temple) shows as a groove, and a texture made at 4096 is baked down to 2048 by the build. A
  face's own textures go in as the character's texture overrides (`metahuman-head.ps1 -Steps skin`) and the build bakes them; the
  built textures and face mesh are read back with `-Steps texout`.
- **A scene capture in an unattended editor renders black.** Pictures of a face for the tracker are rendered in Blender
  (`Tools\python\head_track_render.py`, deleted by decision 553, git keeps it) and read by the editor's tracker, not captured in the editor.
- **The conforming calls refuse a built mesh.** `get_mesh_for_body_conforming_from_template` returns `INVALID_INPUT_DATA` and garbage
  for the assembled body mesh (an optimised LOD 0 of 6 to 8 thousand vertices against the model's 30455), by index and by UVs alike: a
  part of another body (a foot) cannot be put on a preset that way.
- **A photo of a head that is bowed moves every feature that stands forward of the eye corners.** (4 December 2026.) The
  reference photos' head is pitched 6 to 9 degrees by the face finder (`head_photo_landmarks.py`, the transform it
  writes); a camera 10 degrees above the level one gives the same on the head. That alone brings the brows 3 to 4 mm
  nearer the eyes, and the lid's fold and edge about 1 mm: "the brows are 2 to 5 mm higher than on the photos" was read
  from a level picture and was mostly the pitch. Before a height is read against a photo, read the photo's pitch and
  film the head from the camera that gives the same (decision 296). The front photo's own camera was measured later at 5.9 to 6.4 degrees up
  (decisions 418 and 428), and each photo is read from its own measured camera, not from 10 degrees (decision 445).
- **The template step adapts the head's neck to the body's, and a change to the wrap's neck arrives by a quarter.** (4
  December 2026.) A fill of 1.4 cm at the back of the wrap's neck came to 0.2 to 0.4 cm on the built face, with every
  step saying OK: `ImportFromTemplate` fits with `bAdaptNeck` unless `bIsolateHeadFromBody` is set. The face above the jaw
  is not adapted, which is why the ears, the lids and the groove arrived whole. `Tools\metahuman-head.ps1` keeps the head
  apart from the body since (`-IsolateHead` 1). After a change to the wrap, hold the built surface against the wrap where
  the change is (`USandboxGroomStrands`' surface, written by `hair-style.ps1`), not only the pictures (decision 298).
- **A comb laid on skin that faces along it has no direction, and the strands meet in a fan.** (4 December 2026.) The
  top's hair was combed "across", toward the far side; on the far side the skin faces that way, what is left of the comb on
  the skin is small and points at the side's widest place from every side of it, and normalised it drew a fan over the ear
  that passed the owner's look of the whole head and was seen a day later. A direction given in the head's space is turned
  into the side's own before the skin faces along it (`flow.far_side` of `Specs/hair/hairloss_combed.json`); draw the strands
  of each side from the strands file when a comb changes (decision 299).
- **Hair that looks thin is not always few roots, and the hair material's white strands have no place.** (4 December 2026.)
  The back of the head showed skin with 150 to 166 roots a cm2, as many as the top: its strands were 1 cm long and lay flat.
  Measure the density and the length before adding strands. And the MetaHuman's hair material draws a white strand by a seed
  the engine gives each curve in turn: `WhiteAmount` cannot differ between the temple and the back. A colour by place goes in
  by the strand's own colour (the strands file's tone, the material's Ombre), by the group or by a mask at the root's UV
  (decision 299).
- **A table of the hair by x and y is the skin's slope.** (4 December 2026.) The cover of the hair binned by x and y read
  twice as dense at a dark tuft as beside it; most of that was the skin, steep there, a cell holding three times the skin
  of a cell on top. Measure by the skin's own area (`Saved\Tools\likeness\hair_cover.py`). And before a probe's picture
  is read, count which strands it changed at the place in question: three probes of the tuft's cause moved 606 to 1114 of
  the 2877 strands that pass it and left it standing, the change that took it away moved 1933 (decision 300).

- **A MetaHuman built below HIGH has another mesh at its finest level.** `SandboxNPC70`'s face has 5048 triangles of skin in the
  slot `head_LOD3` and no section for the rim of the lids (`cartilage`), the saliva or the lash cards; `SandboxNPC70W`, built at
  HIGH, has 23860 in `head_LOD1` and all of them. A tool that finds a part of the face by its section has to say so when the
  section is not there (`Tools/python/face_probe.py` does) and not take the two heads for the same mesh.
- **A skeletal mesh's section names its material through the level's own table.** Read by the section's `MaterialIndex`, the built
  face's skin came out as "teeth" and every other section one slot off: the finest level has a `LODMaterialMap`
  (`FSkeletalMeshLODInfo`), and that is what the renderer draws by (`USandboxFaceRigComponent::ReadSurface`, 4 December 2026).
- **`MaterialEditingLibrary`'s setters answer false whatever happened.** (4 December 2026, F3.)
  `set_material_instance_texture_parameter_value` set the texture and returned `False`; the tool that trusted the answer
  stopped at the first instance. Read the value back and compare (`Tools/python/face_fold_editor.py`).
- **Pillow makes an RGBA picture larger through its alpha.** (4 December 2026, F3.) `Image.resize` multiplies the colour by
  the alpha first, for any filter but the nearest. Epic's mask texture holds four masks, one a channel: where the alpha's mask
  is 0 the red's came out 0, and the left eye's fold read "no mask" while the right eye's read right. Split the channels and
  resize each (`Tools/python/face_fold.py`).
- **A set of wrinkle maps is one texture behind many masks.** The skin's material lays a set's map on by the sum of that
  set's masks times their weights. A texture made for the blink is also laid on by the brow's raise and the inner squint,
  whose masks reach the same skin: a region's share stays 0 until its own content is in the map (`docs/face.md`, F3).
- **The face's rig names each wrinkle map twice and the skin's material once.** RigLogic has 82 animated maps,
  `head_wm1_normal_head_wm1_blink_L` and `head_cm1_color_head_wm1_blink_L` for each of 41; the material has 41 scalars, by the
  relief's name, and each drives the colour too. Half of the rig's maps finding no scalar is right, and none finding one is the
  error (`face.wrinkle_maps`, decision 305).
- **A build of the character makes its clothes again: the mesh, its slots' materials and the clothing material instances.**
  Whatever a script set on them is gone, and the bought uniform is the outfit's own cloth with a zipped stand collar again.
  `Tools\outfit-style.ps1 -Steps apply` follows every build, as the hair's specs and the lids' fold do (decision 307).
- **A copy of a bought outfit's opaque material told to be masked is still drawn whole.** The undershirt's material has no
  opacity input. Its copy with a mask's texture on that input, the blend mode Masked on the copy and on its instance's
  override, read back as masked by every call, and an all-black mask cut nothing in the picture; a new material made by the
  script, with the same textures, cut at the first try (`own_material` in `Specs/clothes/uniform_emr.json`). Not found why.
  To see whether a mask is in effect at all, give it black and film, before any work on the mask's shape.
- **A MetaHuman package's assets name each other by the path they were made at.** `militaryoutfit2.mhpkg` is a zip with a
  manifest; its files go to that path (`Content/Outfits/MilitaryOutfit2`) by `Tools\metahuman-outfit.ps1 -Package`, and then
  load as they are. The engine's own import puts them wherever it is told, redirects and opens a summary window.
- **A copy of the character built without `Content/HeadImport` has white body skin.** The build takes the skin's textures
  from the import (decision 303 keeps it off the disk between builds). A trial copy that only tries clothes borrows the
  default character's body textures; the default character is built with the import made again (`docs/face.md`, section 5).
- **`Tools\metahuman-outfit.ps1 -Colors` names the parameters of one garment.** A name no material of the clothes has is an
  error by design (decision 264), and the wardrobe's own garment's three names are on no material of the bought uniform: the
  default is empty since decision 307.
- **A bought outfit's light stitches are in its surface and relief textures, not in its colour.** (4 December 2026,
  decision 311.) Light dashes ran along every seam of the repainted jacket. Our colour texture, drawn on the mesh without
  light, had none, and a painter's key that darkened what the source has lighter than its cloth changed 0.03% of the texels
  by more than 10 of 255. The outfit's ORM texture has the threads smoother than the cloth (0.52 against 0.76) with some
  metal, and its normal map has them as ridges: a lamp above draws each stitch. Dulling the surface made them fainter,
  taking the ridges out of the relief removed them (`surface` and its `relief` in `Specs/clothes/uniform_emr.json`). To
  tell colour from light on a garment, draw its texture on the mesh without light before touching the colour.
- **The light lines along a dark garment's hems are the cloth's mirror of the lamp, and a bought material may give no way
  to lower it.** The outfit's materials have no specular input, so the engine's 0.5 stands: on a cloth as dark as the
  camouflage a hem's relief turned to a lamp reads as a white line, and the whole garment as washed. A material of our own
  (`own_material` with `specular`) with the same textures is the same picture at 0.5 and takes the lines out at 0.15, with
  all of the cloth darker and more matte; the owner saw both and kept the outfit's material (decision 311).
- **A patch laid on a garment as its mesh is seen is right only in the pose the mesh is written in.** (4 December 2026,
  decision 313.) The sleeves' panels were rectangles in the side view of the exported jacket, whose arms are out, and
  skewed quadrangles on the standing body, which the owner saw. The garment's pieces lie in the texture as patterns do
  (32 texels a cm along the sleeve, 29 across, square to within 6 degrees), so a rectangle in the texture is one on the
  cloth in every pose (`"lay": "cloth"`). And a pair of pockets is not a mirror pair: the left flap is 0.6 cm further
  out than the right. Measure each piece on the mesh, and film the standing body straight from the side before calling
  a patch's shape done. The same again an hour later (decision 315): the tapes were level in the front view and the
  flaps they lie on are not, which the owner saw at once. What a patch is to be parallel to is the seam of the piece it
  is sewn on, as that seam lies in the texture, not the view's level; and a patch's place on the standing body is read
  off a picture of the standing body (the round patch stood 0.5 cm further out there than on the exported mesh).


- **A lid has two edges, and a figure for "the lids meet" has to say which.** (4 December 2026, F4.) The probe's crossing is
  between the upper lid's lowest point and the lower lid's highest, which on a face with a rim strip are the rims' back
  edges, by the eyeball. What a viewer sees between the lids of a shut eye is bounded by the front edges, 1.4 to 2.7 mm
  apart on a head whose lids "cross" 0.8 mm. A fit that brought the front edges together moved each rim's back edge more than
  its front (they hang on the same joints with other weights) and turned the upper rim out to the viewer: a target on one
  edge of a strip has to hold the other edge too.
- **Before repairing a look, film the MetaHuman's own head in the same state.** The band under the upper lid's edge on the
  shut eye looked like the defect to remove; `SandboxNPC70` has the same band (the lashes lie there), and an hour went into a
  fit that hid it and made the eye worse. `Tools\face-film.ps1 -CharacterB SandboxNPC70` is 30 s.
- **A MetaHuman character made by script has no lashes: its lash type is `NONE`.** The face mesh has the lash cards and their
  material either way, and the build gives them a mask that is black everywhere (`T_Flat_Black_M`), which reads like a build
  that failed or a quality that leaves them out. The type is the character's own setting (`head_model_settings.eyelashes`,
  set through the subsystem's `commit_head_model_settings`), and a build after it draws them. With the character's
  `enable_grooms`, true by default, the build hides the cards (opacity 0) and expects a groom of strands to be attached.
  A build also sets the lash materials' opacity back to 1: `Tools\metahuman-head.ps1 -Steps lashes -LashesSpec` after it.
- **The first frame of a film can be darker all over than the same frame of another run.** The profile's first picture of
  `Tools\face-film.ps1` came out 3 of 255 darker everywhere, the wall behind the head included, against the film of
  before, and the next pictures 0.5, 0.2 and 0: the exposure settling. A difference that is the same on the background as on
  the face is not the face.

- **A set of the wrinkle maps has one difference for all its masks.** The skin's material adds, for each of its three
  sets, one map's difference times the sum of that set's masks, each times its weight. Whatever is put into a set's map
  for one mask is laid on by every other mask of the set that is over 0 there: the fold's opposite, made for the
  blink's mask, was taken out up to four times over by the brows' raise, whose two masks lie over the fold at three
  times the blink's (F7). Before a map gains anything, read every mask of its set over those texels
  (`Tools\python\face_fold.py` does, for the fold), and remember that the rig drives the blink's map by the brows as
  well.
- **A mask picture's channel that no map reads is not empty.** The alpha of `T_head_wm1_msk_04a` is 255 over most of the
  picture; taken for a mask it "lay over the fold at 1.00". Which channels a set reads is in the material's functions
  (`MF_HeadMask_01A` to `03A`: four weights a slice of the array), and the spec names them.
- **The wrinkle maps' colour differences carry the MetaHuman's skin.** Made for the skin the cloud synthesised, on
  another skin their tint is a stain: a green cast on the lower lids in a smile. Their light and dark are the creases'
  and carry over (the spec's `colour_hue`).
- **A texture array is made again by setting its source textures.** `set_editor_property("source_textures", ...)` on a
  `Texture2DArray` runs the engine's own rebuild (`Texture2DArray.cpp`, `PostEditChangeProperty`); a slice of another
  size or format is brought to the common one. **Only the change's notice rebuilds it, and Python gives none for a list
  equal to the one the array has:** a slice imported again under its old name left the array as it was on a second
  apply, which still said "made again" (the review of 4 December). The call now forces the notice
  (`unreal.PropertyAccessChangeNotifyMode.ALWAYS`). A TGA keeps a mask in the alpha as it is; a PNG's importer may fill the
  colour where the alpha is 0.
- **A measure made to justify a change has to be shown to lie on the thing it measures, before the change is built.** (6
  December 2026.) A fresh reader named the fold beside the nose sharper after the cheeks were filled; a measure of the
  fold's depth was written in minutes (a chord along x at five heights), a gentler swell chosen by it, built, checked
  and committed with "the fold's depth is the old head's". An audit that re-derived the figures found the chord lay on
  the hollow of the mouth's corner, not on the fold, and that the figure quoted was the one height that suited: along
  the fold's own line the second swell deepens it no less than the first. Draw where a new measure samples (marks on a
  picture, the line on the mesh) and look at it; print every height, not the best one. On the films the fold's line read
  no darker after either swell: what a reader calls sharper is not always in the picture's lightness either.
- **A place of the face filled beside features that stay deepens the fold between them.** (6 December 2026.) A `swell`
  of `Tools\python\head_local.py` that makes the front of the cheek 0.3 cm fuller, with the lips and the nose untouched,
  made the fold from the nose's wing to the mouth's corner 0.02 to 0.1 cm deeper wherever the swell's edge was put
  (seven trials): moved inward it carries the fold forward and reaches the nose's wing and the mouth's corner, moved
  outward it leaves the fold's bottom and raises its wall. Measure the nearest fold along its own line (the front skin
  as a height field, the deepest point under a chord across the fold) with the outline the swell was made for, and say
  the cost in the decision.
- **A colour made even over a strip also takes the skin's grain out of it.** (6 December 2026.) A `tints` band of
  `Tools\python\head_detail.py` that made a dark line even and kept only what is finer than 2 texels (`even_finer_tx`)
  left a strip smoother than the skin beside it, its grain of 2 to 6 texels 0.86 of the skin's: a reviewer saw it, the
  film's sheet did not. With 4 texels kept the line is as even and the grain stays. And a place's colour is compared
  with a photo only where both are lit, against two places the change does not touch: a box in the shade under the lower
  lip read the photos' chin redder than it is, and a decision followed it (`Saved\Tools\likeness\h6_place.py` reads
  boxes in the texture's own space).
- **The editor cannot save an asset that another session's engine processes have open, and a film made after that shows
  the old asset.** (6 December 2026.) `Tools\hair-style.ps1 -Steps import` ended `HAIR STYLE ERROR: ... cannot save`
  (the log: `Error moving file`) while a third session's eight scenario processes ran; its verdict went through `| tail
  -1` and was not seen, and the films that followed were of the hair before the change. Read an import's verdict line
  before its films are believed (`git status` shows the asset modified), and start an import only when `tasklist` shows
  no `UnrealEditor` process.
- **"The same" read from some of a probe's states is not the same in the others.** (6 December 2026, the lids' hood.)
  The trial's eye opening was held against the head's at open, the two blinks and shut, 0.1 mm at most, and the question
  to the owner said the opening and the blink had not changed. The probe has seven states: in the frown the hood covers
  0.15 mm more of the eye's middle and 0.7 mm toward the outer corner. Compare every state a tool measures before the
  word "unchanged" is written, and name the states the figure is from.
- **A circle fitted to the iris's edge moves when the lids move.** (6 December 2026, the lids against the iris.) The
  iris's circle was fitted to its edge against the white on the rows near its centre; lower lids' edges changed which
  rows show the white, and the fitted centre went down 5 pixels of 69 of radius between two films of eyeballs that, by
  the probe, had not moved: a third of the change being measured. On the head the circle is held at the pupil's centre
  from one film for every film (`Saved\Tools\likeness\iris\lids_at_iris.py`); on a photo it is fitted only from rows no
  lid reaches. Before a figure read off pictures is believed, check a thing the change cannot have moved.
- **A check that reads what the code aims does not say where the eye looks.** (6 December 2026, decision 418.) The
  gaze's tally held the eyes' joints against the way to the viewer and said 0.06 degrees; the pupils, measured on the
  posed eyeballs, pointed 3 to 4 degrees under the viewer, because a MetaHuman's eyeball sits on its joint with the
  pupil under the joint's look. The owner saw it ("как будто куда-то вниз") two days after the gaze was taken. And the
  sheets beside the photos never had the eyes on the camera at all: a person in a photo looks into the lens, a face at
  rest looks where its rest has it. Measure a look on what is seen, the pupil on the posed mesh
  (`Saved\Tools\likeness\iris\gaze_error.py`), and film a face for a likeness with its eyes on the camera. The first
  trial of the fix also turned the eyes sideways to the camera, and the owner saw that at once: a trial changes one
  thing.


- **Geometry Script's Python calls give the mesh back first, and the editor will not delete an asset it has loaded.** (8 December
  2026, `Tools\python\player_hands.py`.) A call that takes a dynamic mesh by reference returns a tuple with that mesh in front of
  what was asked (`get_all_bones_info` gives `(mesh, bones)`; iterated, its first item is the mesh, "no attribute 'name'"); the
  enums' names are the C++ ones in capitals (`MINIMAL_FILL`, not `MINIMAL`). `EditorAssetLibrary.delete_asset` on a mesh made
  earlier in the same process fails in silence and the duplicate under its name then fails: write over the asset in place instead.

<!-- removed: getup.foot_wait_s getup.pelvis_follow_s getup.frame_follow_s balance.ankle_side_gain -->
<!-- not-names: vr_check2 vr_check3 -->

<!-- AQ-32 (10 December 2026): the scripts that needed the deleted delivery went; git keeps them. -->
<!-- removed: Tools/python/head_wrap.py Tools/python/head_lids.py Tools/python/head_bake.py Tools/python/head_likeness.py Tools/python/head_prepare.py Tools/python/head_track_render.py -->

<!-- AQ-27 by decision 584 (11 December 2026): twenty switches at 0 went with their code; their names stay in the record. -->
<!-- removed: life.head_level* life.arm_swing* perception.guard_both perception.guard_near_cm perception.guard_spread_cm perception.guard_up_cm perception.guard_palm_share balance.asked_step_carry balance.asked_step_stance_follow balance.pull_walk_hit_ends balance.glide_loaded_soles balance.lift_by_com balance.lift_com_inside_cm getup.over_surface balance.chosen_step_brake balance.chosen_step_hold balance.chosen_step_hold_back_s balance.ankle_as_torque balance.settle_smooth fall.catch_let_go_at_trunk fall.catch_surface fall.catch_surface_over_floor_cm reactions.lying_flinch reactions.rising_flinch balance.capture_spin_flip behaviour.palm_in_chest fall.catch_hold_fixed reactions.knockdown_head_speed_hands_only guard_both_* getup_on_table_stands getup_over_table_stands getup_one_foot_stands lying_flinch_head_side lying_flinch_not_without_switch -->

<!-- Decision 585 (11 December 2026): the fall's sit switch and the curl went with their code; their names stay in the record. -->
<!-- removed: fall.sit fall.curl fall.curl_below_s fall.curl_from_ns poses.fall_curl poses.fall_curl.* control.fall_run.curled -->
