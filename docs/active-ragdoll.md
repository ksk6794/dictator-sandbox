# Active ragdoll, second architecture: audit, causes, design and plan

Written on 26 November 2026 on the owner's request: the NPC's motion reads as mechanical, and the body is to be rebuilt as a
hybrid active ragdoll in the spirit of NaturalMotion's Euphoria, where animation states what the body intends and the simulation
decides what happens. This document is the audit of what existed on 26 November, the causes found, the design that follows and
the plan of parts R1 to R10. It keeps the criteria and the measures of [`docs/natural-body.md`](natural-body.md) (the natural-body
track, N1 to N9) and replaces that track's order of work and two of its rules; what it changes is listed in section 7. Every figure
in a criterion is a proposal for the owner to set unless a decision of section 10 sets it. The same text is the tab "Active ragdoll
2" of the plan in Claude Docs (without the diagram of section 5), kept in step by hand.

**Where things are.** [Section 8](#8-order-of-work-and-plan-of-parts) is the one order of work of the project: what comes in what
order, where each part stands in a line, and where each part of the natural-body track went. The decisions are in
[section 10](#10-decisions-for-the-owner); the project's status is [`docs/PRD.md`, "Status"](PRD.md#status); the measurements are in
[`docs/testing.md`](testing.md). The owner's requirements of 27 November 2026 (FR-44 to FR-55 of `docs/PRD.md`) brought part R10
(decision 40) and the criteria C28 to C40 of
[`docs/natural-body.md`](natural-body.md#criteria-added-on-27-november-2026-the-owners-fr-44-to-fr-55). The owner's review of 29
November 2026 (57 films of the body held against a fuller list of what a living body does; FR-56 to FR-61) brought the parts L1 to
L8, [the living body](#the-living-body-l1-to-l8), which come next in the order (decisions 95 to 105), and the criteria C41 to C51.

## 1. Audit: what exists

As it was on 26 November 2026, when this was written (the body today: `CLAUDE.md`, "Layout"; its state:
[`docs/PRD.md`, "Status"](PRD.md#status)). In short:

| Layer | What exists | Verdict |
| --- | --- | --- |
| Model | 19 bodies (the head its own since 26 November), 80 kg by de Leva's fractions, clinical joint ranges, self-collision, friction by measurement | Sound. Kept |
| Solver set-up | Chaos, 90 Hz in 2 substeps, 64 position iterations on the body, determinism mode, the rebuild kept in step | Sound. Kept |
| Actuation | One spring-damper per joint through Physics Control in force mode, four groups; a "balance assist": springs from the world on pelvis, chest, head and feet | Two jobs on one spring, and a hand from the world. Causes 1 and 2 |
| Target pose | A native animation instance: a stance, three fall poses, a flinch offset, an idle loop, four get-up clips carried over from another skeleton, two-bone placement of legs and arms | Too little motion, chosen by switches. Cause 3 |
| Behaviour | One controller class of about 5800 lines: states Standing, Flinch, Stagger, Falling, Lying, GetUp; capture-point balance with recovery steps; reactions by thresholds | The balance is good. The rest is a state machine that answers at once and the same way. Causes 4 and 5 |
| Tests and tools | 127 scenarios with hashes, push matrix, knockdowns, the stand of 150 falls, grab pulls, sweeps, films, overlays, the scorecard of 26 criteria | The strongest part of the project. Kept, and its gates are re-based. Cause 6 |

What the owner sees (25 and 26 November, in the headset and on videos): the hands and the grab are right; standing and stepping
are accepted; a slap turns the head since the head is its own body; **the get-up is "several clips glued together with pauses"
and ends "like a plank, like a rocket raised on its launcher"**; a lying body is dead; reactions are not noticed or read as
robotic.

What was tried on the natural-body track in two days, and how each ended:

| Part | What was built | Outcome |
| --- | --- | --- |
| N2 | Weight carried by joint torques; the assist as torques of the legs; repairs of target jumps | The torque arrives whole when asked of the drive, but with it on 14 scenarios and the push matrix fail. Four jump repairs are on |
| N3 | Muscles joint by joint, a tone, a brace, a daze | Neutral values only: a man's joint strengths cost the stand 3 to 11 first attempts |
| N4 | Mechanics first: a reflex delay | Off: the world's assist holds the waiting body, the matrix loses 4 to 7 cells |
| N6 | Arms that reach for the floor | Off: the head strikes less (55% to 18%), but the arms add up to 83 J and falls rest after 4 s |
| N5 | Perception, gaze, anticipation, a guarding arm | In the session behind a flag; the gaze is seen, the brace is not |
| N7 | About 25 variants of the clip-following get-up | None changed what the eye sees. Every cut in pauses costs first attempts |

Nine behaviours sit in the tree behind switches at 0. That pattern is itself a finding (cause 6).

## 2. The causes

These are causes, not symptoms: each explains several of the failures above, and each is a property of the design, not of a value.

**Cause 1. One spring does two jobs.** A joint's spring both carries the body's weight and tracks the pose. Weight is carried
only through the spring's error, so the stiffness must be high where weight is carried: legs 800 and spine 600 N·m/rad, two and a
half to three times a person's (C3). A body on stiff springs moves as one piece and returns like a machine. Softness (N3), reflex
delays (N4) and soft catching arms (N6) all need the springs low, and none could be had while the springs hold the body up.

**Cause 2. The root has no actuator, and nothing plans the contacts.** Six of the body's degrees of freedom (where the pelvis is
and how it is turned) can be changed only by what the floor pushes back. Tracking a clip joint by joint says nothing about those
pushes. So the root drifts from the clip, and the design answered with a spring from the world on the pelvis and the feet, and
with a clip that waits. The waits are the pauses; the pelvis pulled upright over feet that friction held is the plank. The clips
were recorded on another body and are *played*, not simulated, in the sample they come from (section 3): nobody ever made them
feasible for a simulated body. No value of clip-following removes this (26 November: 25 variants).

**Cause 3. There is too little motion in the body.** What makes motion read as human is detail, and detail comes from recorded
people or from a learned controller. The body has one stance, three fall poses, one flinch offset and four clips, each chosen
once by a rule. 224 clips of Epic's sample lie on disk (reaches in nine directions, flails, ways of lying, rolls, sixteen get-ups,
people shoved, tackled and taken down) and are used only as a yardstick (`pose_prior`).

**Cause 4. Decisions are instant and discrete.** The flinch begins 11 ms after a hit and a step is decided in 30 ms, ten times
sooner than a person (C8 to C10). States switch poses; the same input gives the same answer to the digit.

**Cause 5. Limbs chase points of the world with stiff springs.** Arms sent to the floor behind a turning body do work on it
(83 J). Euphoria's catch-fall does the opposite: arms placed in the trunk's frame toward where the floor will come, soft, with
damping, that buckle on contact.

**Cause 6. The gates were cut around the stiff body.** The push matrix (160 of 160 by a table), the first-attempt count of the
stand and "the same hashes with the switch off" were all tuned on the body of causes 1 and 2. Every structural change misses one
of them by a little and is switched off. And the gates measure outcomes, not the look: on 26 November the plank's measure fell by
35% and the owner saw no change. A design cannot be replaced while each step must beat the old design at the old design's own
tables.

**Cause 7. One class holds everything.** Balance, steps, reactions, the fall, the get-up, perception and the assist share one
controller and one set of springs. A change to one moves the scenarios of the others (14 at a time with the weight torques).

## 3. What others do

Gathered on 26 November 2026. "Read" means read in a source that day; "local" means read on this machine in the engine's source or
in the sample's files; "recalled" means known from the literature and not opened again.

| System | How it works | Source |
| --- | --- | --- |
| Euphoria (GTA IV and V, Red Dead Redemption) | Every joint a spring-damper with stiffness and strength set per limb and over time. Small behaviours run side by side and are arbitrated by priority: body balance, stagger and fall, brace for impact, catch fall, body roll-up, foetal, arms windmill, teeter, high fall, injured on ground, writhe, head look. The balancer places feet from the centre of mass and reports failure; a fall behaviour follows. **The get-up is not simulated:** once the body is down and slow the game blends from the ragdoll's pose into a get-up animation chosen by pose | The behaviour list is read (GTA V's message names); the mechanism and the hand-over are recalled |
| Epic's Game Animation Sample for 5.8, `SandboxCharacter_Mover_Ragdoll` | A powered ragdoll through the Physics Control component and a Physics Control Asset (`PCA_SandboxCharacter`: limbs, sets `ParentSpace_Arms`, `ParentSpace_Legs`, `Worldspace_Feet`, `Worldspace_Pelvis`, profiles `PhysicalAnimation` and `Ragdoll`). While falling, the joint motors track blend spaces (`BS_Ragdoll_Reach` by the direction of impact, `BS_Ragdoll_Flail`), with strengths for arms, head, legs and torso set from curves by the time to impact, and gravity scaled. On the ground: poses and an automatic roll. **The get-up is animation:** a chooser with a pose-search column (`CHT_GetUpMontages`, schema `PSS_Ragdoll` on pelvis, feet and hands) picks one of four montages by the ragdoll's pose and blends out of physics. There is no balance | Local: the sample's assets and Blueprint function names |
| The engine, 5.8 | Physics Control is a released plugin: spring-dampers with force caps, target velocities, control profiles, body modifiers; new in 5.8, drive targets held to joint limits. No term carries weight. No balance controller, no support polygon. Control Rig Physics (beta) runs its own solver inside a rig, apart from the world's. Learning Agents is experimental and has no physics character example. Pose Search is released | Local |
| Research without learning | SIMBICON and "Generalized Biped Walking Control" (Coros 2010): pose tracking, foot placement on an inverted pendulum, forces wanted on the centre of mass turned into torques of the stance leg, weight compensated by feed-forward torques. "Dynamic response for motion capture animation" (Zordan 2005): simulate through the impact, search recorded motion for the best way back, blend. SAMCON (Liu 2010): offline sampling of target offsets until the simulated body reproduces a contact-rich clip such as a roll or a get-up | Recalled |
| Research with learning | DeepMimic, AMP, PHC, MaskedMimic: policies trained by reinforcement that track recorded motion with no outside forces; PHC recovers from falls. They train in GPU simulators with thousands of bodies for days. DReCon (Ubisoft): motion matching gives the target, a policy corrects the joint targets. "Learning to Get Up" (Tao 2022): natural get-ups are slow and statically stable at many moments | Read in part. No shipped game with any of them was found. One public report of Learning Agents on a Chaos ragdoll: a week to a walk |
| Plugins on Fab | Wrappers of physical animation with profile blends and montage recovery. None balances, steps or gets up by simulation | Read |

Three facts decide the design:

1. **No shipped system gets a body up by simulation.** Rockstar and Epic both hand the get-up to animation chosen by pose. The
   owner's reference therefore does not have what this project spent 26 November trying to tune.
2. **Both references drive the fall the way N6 planned and did not finish:** a blend by direction and time to impact, soft limbs,
   strengths on a schedule.
3. **The honest alternative exists only in research,** and needs either a learned policy or an offline optimisation of each clip
   on this body.

## 4. Principles of the new design

1. **Always simulated.** Every body of the character is a simulated rigid body at every moment, collides with everything and
   answers every touch. Nothing is kinematic and nothing is played back. This is FR-18 and it stays.
2. **Animation is intent.** A recorded motion or a pose is what the body tries to do. How hard it may try is a number.
3. **Authority is explicit, bounded and measured.** Besides its muscles the body may be pulled toward its reference by springs
   from the world on every body, each capped at a multiple of that body's own weight. That pull is called authority. It has a
   budget for each behaviour, it is reported in every run, and the plan drives it down. It replaces the "balance assist", which was
   the same thing unnamed, on two bodies, without a budget.
4. **A contact from outside takes authority away.** A hit lets the body go at once; a press or a hold takes the pull away in
   proportion; authority returns by its own clock. What a blow does is decided by the simulation, never by the reference.
5. **Soft by default, stiff on purpose.** Weight is carried by a feed-forward torque, not by error; springs are a person's; tone
   rises to brace and falls to relax.
6. **Motion comes from people.** Poses and clips are picked from a library by the body's physical state (how it lies, how it
   moves, what touches the floor), not by a state's name.
7. **Behaviours are small, parallel and own limbs.** As in Euphoria: each writes targets, tone and authority for the limbs it
   owns, by priority, and reports success or failure.
8. **Variation comes from physics.** No noise is added to make runs differ. The same push on a body that breathes, sways and
   stands a little differently gives a different motion; a run still repeats from its recording.
9. **The look decides.** A behaviour is offered to the owner as a video beside the one before it. Figures guard against
   regressions; they do not vote on naturalness.

## 5. Target architecture

```mermaid
flowchart TD
    subgraph Sense
        S1[Body state: bodies, contacts, support, capture point]
        S2[What is felt: hits, pressure, holds]
        S3[What is seen: hands, things, the viewer]
        S4[What is asked: commands, told by the session or the run]
    end
    subgraph Decide
        B[Behaviours, by priority, owning limbs:\nbalance, step, brace, catch fall, roll up, protect head,\non ground, get up, flinch, reach to pain, gaze, guard, answer a hold,\ncover a place, stay down, struggle, a command]
    end
    subgraph Intend
        L[Motion library: clips and poses with features and contact marks]
        M[Matcher: the nearest motion to the body's physical state]
        R[Reference body: a whole-body pose with a root in the world,\nplus procedural changes: limb targets, look, lean]
    end
    subgraph Act
        A1[Muscles: joint springs, a person's stiffness and strength, tone]
        A2[Feed-forward: the weight each joint carries]
        A3[Authority: springs from the world to the reference, capped per body, budgeted]
    end
    P[Chaos: the simulated body and the world]
    Sense --> Decide
    Decide --> M
    L --> M --> R
    Decide --> R
    R --> A1
    R --> A3
    Decide -- tone, budgets --> A1
    Decide -- budgets --> A3
    A2 --> A1
    A1 --> P
    A3 --> P
    P --> Sense
```

### Layers

| Layer | Responsibility | Classes (new in bold) |
| --- | --- | --- |
| Sense | The body's state and what it feels and sees, read only | `FSandboxBodyProbe`, `FeelFrame`, `UpdatePerception` (kept) |
| Motion library | Clips carried to this body with their contact marks, poses, features for matching; built from text lists, never committed where it is Epic's content | `FSandboxClipPose`, `FSandboxPosePrior` (kept), **`FSandboxMotionLibrary`** |
| Matcher | The clip and the time in it nearest to the body: the pelvis's up direction and height, the places of hands and feet in the pelvis's heading frame, their velocities, what touches the floor | **`FSandboxMotionMatcher`** |
| Reference body | One whole-body pose with a root in the world, each frame: a clip at a time in a frame of the world, blended from where the body is, with limb targets and turns laid on top; fitted to the floor | **`FSandboxReference`**; `USandboxAnimInstance` (kept, fed from it) |
| Muscles | Joint springs with a person's stiffness and caps, a tone, the weight as feed-forward | The controller's muscles, `FSandboxWeightTorques` (kept) |
| Authority | A capped spring from the world on every body toward the reference, with a share per limb; its load reported | **`FSandboxCarry`** (built in R1) |
| Behaviours | Small classes with one interface: what they want (limb targets, tone, authority, a reference), whether they succeed | **`ISandboxBehaviour`**, one class each; the balance and the step are moved out of the controller as they are |
| Supervisor | Which behaviours run, by the body's physical state; budgets of authority; hand-overs | `USandboxBodyController`, cut down to this |

### Authority, exactly

- One spring per body, from the world, on the body's centre of mass, toward where the reference has that body; stiffness, damping
  and caps are per kilogram of the body, so a hand and a pelvis follow alike. The caps are in weights of the body
  (`carry_max_weights` over the floor, `carry_max_up_weights` upward). **The world never pushes a body down:** a body above its
  reference is given the reference at its own height. (As built, 3 December 2026: that is the spring; its damping still slows a
  body that rises faster than its reference, `SandboxCarry.h`.)
- A share from 0 to 1 scales the springs. It rises by a behaviour's ease, falls by its own clock, goes down in proportion to a
  press or a hold from outside (a press whole at `getup.hold_force_n`; a hold body by body, its chain at once and every body whole
  at `getup.hold_rest_full_n`: R2's step 3, decisions 14 and 31), and in proportion to a hit's impulse, all of it at
  `getup.carry_yield_ns` (decision 20, R2's step 4).
- Budgets (**the owner's decision 2 of 26 November 2026**): standing, flinch, stagger and the fall: 0 (the fall's catch is
  muscles only). Lying: 0. The get-up: whatever it takes now (R1: 1.16 of body weight on average; 1.12 at R2's gate), then down part by part (R7);
  the measure is the mean and the peak of the world's force over the body's weight, as today's `assist_force_share`. Any contact
  from outside takes authority away. (As built, 3 December 2026: after a get-up the share comes down over `getup.carry_release_s`
  in the state that follows, standing or falling; a standing body led through a clip, decision 245, is the second exception. A hit
  of 20 N*s or more ends the lead in that tick, decision 266, the step under way finished first by what the hit leaves, 275, and a
  led body that goes down falls, 368; a fall or a stagger ends it too; a pull walk a hand drives goes on to its stop, 442.)
- The world's old assist on an upright body (0.006 of body weight standing, an upright torque of up to 150 N·m in a stagger)
  stays until R4 replaces it with torques of the standing legs. It is the one recorded exception to the budget of 0, measured in
  every run (`assist_force_share` by state), and R4 was to remove it. **Since decision 237 (2 December 2026) it stays:** without it the body
  cannot take its own step of half a metre (the eighth window), and the owner chose to keep it as a lasting part of the body, capped
  and measured, and to work on what the eye sees. (Its caps, 3 December 2026: 150 N·m on the pelvis in a stagger and the get-up's
  own; a standing body's assist has no cap in the files, and a flinch keeps its upright springs and the feet's vertical ones.)

### Why authority and not more honest control, now

The honest ways to follow a recorded get-up are a learned policy or an optimisation of every clip on this body (section 3). Both
are parts of this plan (R7, R8), both are research, and neither is certain. Authority gives a body that moves as the recording
does, stays simulated and answers a touch, today; and it makes the dishonest part one number that later parts reduce. That is
also where both of the owner's references stand, except that they stop simulating during a get-up and this body does not.

## 6. Requirements

These add to FR-24 to FR-32 of `docs/natural-body.md`, which stay.

| ID | Requirement | Priority (proposed) | Part |
| --- | --- | --- | --- |
| FR-33 | The body is led by a whole-body reference under an explicit, capped, measured authority; from R4 on no other force acts on it from the world (until then the old assist on an upright body is the one recorded exception, section 5; since decision 237 the assist stays past R4, and a clip's lead, decision 245, is a second exception) | Must | R1, R4 |
| FR-34 | A get-up runs at the recording's pace with no pause in a pose, from however the body lies, and can be interrupted by a touch at every moment | Must | R1, R2 |
| FR-35 | Motion is picked from a library by the body's physical state; no pose is chosen by a state's name alone | Must | R2, R3, R5 |
| FR-36 | A fall is driven as the references do it: a blend by direction and time to impact, arms placed in the trunk's frame that give way on contact, the head kept off the floor, a roll-up when there is no time to catch | Must | R3 |
| FR-37 | An upright body is soft: a person's joint stiffness with the weight carried by feed-forward torques, tone that rises and falls, reflexes at a person's delays | Must | R4 |
| FR-38 | A hit is answered by the struck part first and the rest of the body through its joints; the reaction's pose comes from recorded people where a recording exists | Should | R5 |
| FR-39 | Authority in a get-up comes down to a budget set by the owner | Should | R7 |
| FR-40 | Behaviours are separate classes that own limbs by priority; the controller only supervises | Must since 27 November 2026, for the owner's FR-48 to FR-52 (decision 40; Should before) | R10 (decision 40; R6 before), and each part moves what it touches |
| FR-41 | Every part is shown to the owner as a video beside the body before it, on the desktop and in the headset | Must | Every part |

The owner's requirements of 27 November 2026, FR-44 to FR-55, are in `docs/PRD.md` in the owner's words; where each is built is
in section 8 (decision 40); their criteria are C28 to C40 of `docs/natural-body.md`.

Criteria: C1 to C26 of `docs/natural-body.md` stay as measures. Three change their role:

- **C1 and C2** (nothing pulls on the body from the world) become the authority budgets of section 5, set by the owner per
  behaviour (decision 2: 0 for an upright, falling or lying body, which R4 was to reach; for an upright body the assist stays since
  decision 237, capped and measured, section 5; the get-up's budget comes down in R7), no
  longer "0 or the part fails".
- **C19 to C21** (the get-up never holds a pose, mostly at once, in a person's time) are R1's and R2's.
- New, **C27: the get-up's shape** (the "rocket on its launcher" the owner saw): as the pelvis passes 70 cm the trunk is within
  45 degrees of upright and the farther foot within 30 cm of the pelvis over the floor. Its measure, limits and figures are with
  the other criteria in [`docs/natural-body.md`](natural-body.md#requirements-and-criteria) since 29 November 2026 (moved whole);
  met at R2's gate (decision 52).

**Since 29 November 2026.** The owner's requirements of that day are FR-56 to FR-61 of `docs/PRD.md`, their criteria C41 to C51 of
`docs/natural-body.md`, their parts L1 to L8 (section 8). In the table above: FR-36 is replaced by FR-58 and decision 100 (R3's
catch is not switched on; L5 builds the landing); FR-37 and what is left of FR-33 wait with R4, and FR-39 with R7 (decision 103,
the owner's choice: after L8); FR-38's recorded reactions are dropped until the owner asks (decision 95); FR-41 is, for the parts
L1 to L8, a film of two halves for each part and the headset at L8 (decision 104).

## 7. What this changes in the rules

| Rule today | Change | Why |
| --- | --- | --- |
| Rule 1 of `docs/natural-body.md`: every force comes from inside the body, the assist is driven to zero | Authority is allowed where a budget says so, and is measured | Section 3: no reference meets rule 1 in a get-up; 26 November |
| "A recorded clip is a target for the muscles, not a motion of the body" (`CLAUDE.md`) | A clip is a target for the muscles and for the authority's springs. The body is still never moved, only pushed | The same |
| Every new behaviour keeps every scenario's hashes with its switch off | Kept for switches. But a part that changes the body's base (R4) takes a **new baseline and new tables**, measured on the new body, instead of having to pass the old ones | Cause 6 |
| The push matrix's table and the stand's first-attempt count gate every part | They are reported for every part. They gate only "no worse without a reason written down" | Cause 6 |
| A part is done when its scenarios pass | And when the owner has seen its video beside the one before | Principle 9 |

Rows 1 to 3 were decided with decisions 2 and 4 of section 10, rows 4 and 5 with decision 7, for every part R2 to R9: the push
matrix, the knockdowns and the stand on three seeds (standing and first attempts) are run for every part, a cell or a count that
gets worse is allowed only with its reason written down and a video shown to the owner, and a part is done once the owner has seen
its video beside the body before it.

**Since 29 November 2026, for the parts L1 to L8** (decisions 104 and 105): a part stays behind a switch until the owner's yes on a
film of two halves; the push matrix, the knockdowns and the stand are still run for every part, and a cell or a count that gets
worse still needs its reason written down; L2 takes the new push table (decision 96) on today's body, and the new baseline of row 3
waits with R4 (decision 103). "Commits on the owner's command" below has been, since the night of 28 November, a commit after every
verified step.

Unchanged: fixed physics timing and determinism; text as the source of truth; tuning in `Config/Tuning` with no defaults in code;
no Blueprint logic and no Animation Blueprints (Epic's sample is read for its design and its clips, its Blueprints are not used);
the body does not know the pawn; measuring changes nothing; commits on the owner's command.

## 8. Order of work and plan of parts

### The order of work

This is the one order of work of the whole project (the owner's decisions 3, 5 and 6 of 26 November 2026, amended by decisions 40
and 54, and by decision 105 of 29 November). Every other document points here; what each part did, with its figures, is in [`docs/PRD.md`, "Status"](PRD.md#status) and
[`docs/testing.md`](testing.md).

**Now (12 December 2026): L1 to L8 were done on 1 December (L8, decision 193); the architecture audit's plan is built (stages A
to D, decisions 541 to 584; but for AQ-32's acceptance, PRD Status; AQ-24's table by decision 594); R4 went on, on the new structure** (decisions 573 to 577, 590; what of it is on is listed at the end of
[R4](#r4-the-soft-upright-body)). **The next part is FR-63, a get-up of the body's own at furniture** (decision 595 (5), 12
December): pushing off the furniture with the hands, moving clear of it with the legs, then the get-up as usual, behind a switch
with a film of two halves; it replaces the get-up by a surface deleted by decision 584. The owner's answers of 12 December are on
(588, 589, 591 by 595; R4's way 2, 590, stays at 0 until there are clips of a step that catches the balance), and of the five
Morphix motions two are on and two at 0 with their work written (596; [`docs/decisions-today.md`, "Open"](decisions-today.md#open)).
Where each part stands is in [`docs/PRD.md`, Status](PRD.md#status).

**The order from 29 November 2026 (decision 105).** Items 1 to 4 and 6 below are done. Next comes **the living body, L1 to L8** (later: done on 1 December, decision 193)
([its plan](#the-living-body-l1-to-l8)), placed by the owner before item 5: the body is made to read as a living one on film, part
by part, each part passed by the owner's look. Then, by the owner's choice of 29 November (afternoon), written as the order to
confirm or change after L8's session in the headset (decision 106; confirmed: decision 192 placed R7 after the soft body, and R4 began on 2 December, decision 237): what is left of item 7, the soft body (R4: first the arms and
the neck, with the yanked arm's answer, C28; then the legs, with the pull along, C29, the kick at a leg that fells and the sweep
table, C30, and the new tables); then item 5 (the rest of M4 and its one gate in the headset, where the grab's verbs are judged on
the soft body); then item 9 (M4b) and item 11 (M5). R7 (the authority down) comes after the soft body and the rest of M4 and before item 9 (decision 192, 1 December); R9's
variation is work since the owner's decision 147, after L8 (its first piece, audit 10's `life.vary`, is kept). Of items 8 and 10 only what the living body neither took nor dropped is left; [the table below](#the-owners-review-of-29-november-2026-and-where-the-open-parts-went)
says where each open piece went. The items keep their numbers, which other documents cite.

**The face, from 4 December 2026 (decision 304).** The owner turned to the face's expressions that day: a track of its own beside
the list, planned in [`docs/face.md`](face.md) (parts F1 to F14: the lids' two defects first, then the expressions; FR-23, which
item 11 held as "simple expressions", is widened to it). It touches no body and moves no hash. R4's next step by decision 245, the
stumbles, was taken up again on 5 December (decision 394: a stumble within the lead, built at 0) and turned back by the owner on its film (decision 395: the fall looks more natural); the pull along (C29, item 7's legs that follow a pull) was built at 0 on 6 December (decision 409: `balance.pull_walk`, a pulled body led through the recorded walk of the pull's way) and switched on by the owner's yes the same day (decision 432); F13 (the hands' gestures of two photos) is the body's work and is placed by the owner when
it comes.

Done before the list: **the player's movement in VR** (FR-42, decisions 24 to 28; built on 26 November 2026, the player's side
only; the owner's look in the headset is to come) and **stage 1 of the faster checks** (`docs/fast-checks.md`, its decisions 9 and
10; 27 November). Of stage 2, SP-6 and SP-4 were built on 28 November (its decisions 12 and 13); its rest comes after the audit, if
the owner wants it (decision 54 put R3 before it).

1. **R2**, the get-up from however the body lies. **Done on 27 November 2026, its gate met on three seeds** (decision 52; R2 below).
2. **R3**, the fall as the references drive it: built behind switches at 0 on 27 to 28 November, not switched on (decision 58, "not
   yet"; `fall.blend` 0, decision 37, on since decision 586); its catch, head, palms and turn on as L5's landing since 30 November (decision 174). Then **R10**, behaviours, protection and commands (decision 40): built to its gate on 28
   November, its automatic part met; fear, staying down, the covers, the commands, `give_hand` and decisions 73 and 74 on, the
   struggle on since 29 November (decision 72 (e), under the owner's delegation). Waits for the owner's look at the videos
   (https://claude.ai/artifact/Ht7A6SiqFvMbtuLc6wcda2) and the headset at M4's gate.
3. **The audit** (placed by the owner on 28 November, after R10 and before the rest of M4), **done on 28 November 2026** (decisions
   75 to 78; commits `0ad1441`, `4a4b873`): the documents held against each other and against the code (`CLAUDE.md`, `docs/PRD.md`,
   this file, `docs/natural-body.md`, `docs/testing.md` and the memory); `docs/PRD.md`'s Status cut down to the state now; the repeats
   in `docs/pitfalls.md`; a register of the switches at 0 (taking any out is the owner's decision, as R2's step 0 was); dead code and
   tuning values; an independent reading of the code since the last review; what the tools of `Tools\` do twice. Every hash kept. Its
   two breaches of the authority rule built behind `getup.strict_release` at 0 that evening (decision 79, for the owner).
4. **The player's hands** (placed by the owner on 28 November, after the audit and before the rest of M4; `docs/PRD.md`, M4, part 2):
   visible hands, a left and a right with fingers, instead of the sphere and the plate. The fingers' poses in C++, without an
   Animation Blueprint: the open palm, the fist, and a blend between them by the grip's axis. With a grab the fingers close around
   the body or the thing held: each finger bends until it touches (a scene query, which changes nothing), and on a thing with a
   handle the fingers go on the handle. The physics of the fist and the palm fitted to the visible hand behind a switch of its own,
   at 0 first, then measured: the blows (the strike scenarios, the push matrix, `Tools\swing-lag.ps1`), `Tools\grab-pulls.ps1` and
   `Tools\record-replay.ps1` (`-Takes`, `-Walk`). Checked without the headset by pictures and films (`Tools\play.ps1 -Demo -Grab`,
   `-Demo -Walk`, `-Shot`), then in the owner's session in the headset. **The mesh:** the hands of the engine's own XR mannequins
   (`SKM_MannyXR_left` and `SKM_MannyXR_right` of the template pack `XRMannequins`, in `Templates\TemplateResources\Standard` of the
   engine install: rigged, with every finger's bones, free with the engine), copied by script as `Tools\fetch-stock-content.ps1`
   copies the stock mannequin, their Animation Blueprint left out; the MetaHuman's own hands are the other way (the skin matches the
   NPC's, but they are part of a whole body's mesh and would have to be cut out by script). Nothing paid without the owner's word.
   **Risks:** the pack's assets refer to each other by their package paths, so the copy has to land where they expect it or be
   redirected; the open plate reaches 18 cm past the hand's point, and a hand of another shape moves every blow and grab that the
   suite strikes at a point of the world (`docs/pitfalls.md`, hands); a finger that closes on a body is a press (a grip that closes is
   summed as a hit, decision 73); the fingers' bodies, if any, add contacts the hand's cap does not bound. **Built on 28 November 2026
   (evening), behind switches at 0** (decisions 80 to 82; `docs/recon/window3_plan.md`): the copy lands at `/Game/XRMannequins` and
   needs no redirection; the mesh on each hand (`effectors.hand.mesh`, no collision, every hash the same at 1), the fingers around a
   grab by a query that reads only (`mesh_wrap`, no finger bodies), the bodies fitted to the mesh (`mesh_fit`, measured and kept at 0:
   it moves 80 scenarios and the replays' limits). `play.ps1 -Demo -Shot` makes no picture (it refuses now); the pictures and films are
   of scenarios (`docs/recon/window3/hands_*.json`). The mesh and the wrap on in the files since 29 November (decisions 80 and 81
   confirmed under the owner's delegation; `mesh_fit` stays 0); waits for the owner's session in the headset (later: `effectors.hand.mesh` 2, a person's bare hands cut from the
   first MetaHuman by `Tools\player-hands.ps1`, decision 494).
5. **The rest of M4 and its gate in the headset** (`docs/PRD.md`, M4): part 2 closed, the rest of part 4 (things in the hand),
   part 5 (the desktop's verbs and locomotion; the headset's movement and the capsule were built first, above), part 6 (the review in
   the headset, which sees R10 too); with the owner's FR-44 to FR-47 (decision 40): the yank, the pull along, the kick at a leg,
   the two-handed lift and the throw, and the pull table and the sweep table made from them. **Begun on 28 November 2026 (late
   evening, `docs/recon/window4_plan.md`):** the kick in the headset by the left controller's Y, `tools.headset.kick`, on since 29
   November (decision 84), the pull table as a tool (`Tools\grab-pulls.ps1`, decision 85), the yank, the pull along and the throws standing and
   lying as scenarios outside the suite (`docs/recon/window4/m4/`: pulled along 2 m at 1 m/s by the wrist, today's body falls, C29 for R4); with
   them, outside M4, the fall from a crouch after an attempt given up that decision 79's measurements found, `fall.crouch`, on since 29
   November with decision 79's level 1 (decision 83). **The fifth window (29 November, night, `docs/recon/window5_plan.md`):** the
   headset's movement checked without a person in the room with the table (`play.ps1 -Demo -Walk -Room`), a take in the headset that puts
   the player back (decision 86), the session's set switched on; the yank, the pull along and the throws standing, lying and
   rising in the suite, a hand that holds counted as an input of the energy watch (the throws' 40 J), the pull along failing on purpose
   until R4 (later: the pull walk on, decision 432). Left of item 5: part 4's things in the hand, part 6 in the headset (later:
   of part 4, the bat, the grip on a handle, throws by physics, a thing's bounce and roll, a thing taken again and caught, the wrist's
   turn and a thing passed from hand to hand, decisions 495 to 500, and thrown things that hurt, 501 to 506, all on by the owner's
   word or delegation on 8 December; part 4 stays open in PRD Status until M4's gate). (On the desktop the slap on Z and the push on X held
   are on since decision 225; the punch's wind-up and walking are not built, by that decision and decision 451.) **Since 29 November 2026 it
   comes after the living body (decision 105) and, by the order written for after L8, after the soft body (decision 106), with
   one gate in the headset.**
6. **The toes, yes or no** (N8 D, decision 8), so that R4's new tables are measured on the asset that stays. **Decided on 29
   November (night) under the owner's delegation: no** (decision 88); the ankle's range goes to R4.
7. **R4**, the soft upright body, with a new baseline and new tables (the pull table and the sweep table among them, decision 40);
   **R8**, the learned controller, as a spike beside it. **Begun on 29 November (night, `docs/recon/window5_plan.md`):** step 1, the
   fall decided by a pose (decision 11), on; C28's lead of the arm measured (`grab_lead`, the pull table's line: 0.117 s); a person's
   neck, wrist and caps by the joints' scales measured and not taken (worse get-ups and rests without the weight's feed-forward); step
   2, a person's relaxed tone while upright only (`tone.upright_only`), built and measured: the neck alone shows nowhere and moves figures
   both ways, the arms cost the falls' head (C16); kept at 0 (later on, with the relaxed arms and neck held while the body is calm,
   decisions 232, 440 and 455). **Since 29 November 2026:** its delays went to L2, and its new push
   table is the owner's of decision 96; the soft springs, the weight's feed-forward, the tone and the assist as leg torques are put
   off (decision 103), R8 with them. **After L8 they are the first thing (decision 106, to confirm after L8's session):** the arms
   and the neck, then the legs. **Under way since 2 December 2026** (decisions 237 and 243): what is on is at the end of
   [R4](#r4-the-soft-upright-body) (paused on 9 December by decision 541, on again from 10 December on the new structure,
   decisions 573 to 577 and 590).
8. **R5, R6 and R7** (decisions 3 and 10): reactions from recorded people, life on the floor, authority down; R5's and R6's
   behaviours within R10's choice (decision 40). Brought forward on 29 November (night) while R4's soft body waits for the weight's
   feed-forward: R5's hand to the face after a moderate blow (C37, decision 89, on), both hands to a struck belly (C38, decision 90,
   on) and the curl after a strong blow there (decision 91, on); the two holds' jumps of C25 put right after them (439 N*m again); a
   look at who struck (decision 92, on: the player's head in a session); R6's fallen body that watches the player (decision 93, on); R6's
   breath (C18, built at 0 for the owner's look, with a delay after the body comes to lie, `behaviour.breath_after_s`). **Since 29
   November 2026:** the holds, the guard and the breath went to L3, L7 and L1; the reactions from recorded clips, the settling and
   the stirring are dropped until the owner asks (decisions 95 and 102); R7 is put off (decision 103), and since 1 December placed
   after the soft body and the rest of M4, before M4b (decision 192); its first try, the carry's spring lowered, measured and not
   taken (decision 516, 8 December).
9. **M4b**, the NPC's own actions (walk to a chair and sit, right a chair, get out from under the table), on the soft body and
   led within the budgets R7 leaves (decision 10); it begins with the seated body of FR-53 and takes the commands that are actions
   (FR-52; decision 40). (Since 29 November 2026, decision 106: after the soft body and the rest of M4; R7 comes before it, decision
   192.)
10. **R9**, variation by physics and the gate (its seeds came forward to R10, decision 40). **Since 29 November 2026:** the gate's
    tables are L8's (of them only the stand has a seed while variation is put off); variation is put off (decision 103). **Since
    30 November** it is work, no longer a question (decision 147, the owner: "yes, variation is needed"), after L8; its first piece is
    audit 10's answer to a hit that differs by the run's chance, `life.vary`, kept by the owner (decisions 345 and 369).
11. **M5**, polish and the soak.

### The owner's new requirements of 27 November 2026 in this order (decision 40, decided the same day)

The owner's requirements of 27 November (`docs/PRD.md`, FR-44 to FR-55) are mostly about **what the body chooses to do**: protect
itself or get up, struggle or lie still, obey a command or not. No part of the list above chooses: the controller switches its states
by thresholds (causes 4 and 7), FR-40 (behaviours that own limbs by priority) was a Should for R6, and R5, R6 and M4b would each have
added rules of their own to one class. Proposed, and taken by the owner on 27 November (decision 40, (a)); the list above has it,
and the table is numbered as the list (the audit, item 3, and the player's hands, item 4, were placed after it):

| Order | What | The owner's requirements it takes |
| --- | --- | --- |
| 1, 2 | R2, R3, as they are | - |
| **2, after R3** | **R10, behaviours, protection and commands** (below): the choice by priority (FR-40, made a Must), the player told to the body, fear, staying down and covered while the player stands over it, a rise given up and taken up again, a hit's place covered on the floor and while rising, a drag that ends an attempt, the struggle with its chances drawn from a seed, the commands `get_up`, `give_hand` and `stop` | FR-48 to FR-51; FR-52 in part |
| 5 | The rest of M4, with the player's new verbs: the yank and the pull along (the grab), the kick at a leg (and the kick in the headset by a button), the two-handed lift whose effort shows, the throw; the pull table and the sweep table made; the gate in the headset sees R10 too | FR-44 to FR-47 (the player's side and the tables) |
| 6, 7 | The toes; R4, whose new tables take the pull table and the sweep table, whose soft arm gives to a yank, whose legs follow a pull at a person's delays, and whose fall decided by a pose (decision 11) lets a moderate blow into the groin or the solar plexus bend the body without felling it | FR-44 to FR-46 (the body's answer); FR-54 in part |
| 8 | R5, within R10's choice: the face guarded with both arms, a moderate hit to the face held, the groin and the solar plexus covered, the yanked arm's answer standing (decisions 19 and 48); R6 within it: the curled body and the covered body breathe and stir; R7 | FR-54, FR-55; FR-44 |
| 9 | M4b, which begins with the seated body (the NPC starts in the chair; the seat as support; the three seated verbs), then walks and sits, and takes the commands that are actions: jump, sit down, stand up, come here | FR-52 (the actions), FR-53 |
| 10, 11 | R9 (its seeds came forward to R10), M5 | - |

Why this place for R10: the choices the owner named are between the get-up (R2) and the fall (R3) and what the body does on the
floor, so R10 comes after them; it needs no soft body (its poses are the muscles' work at an authority of 0, and what changes with R4
is their strength, measured again with R4's new tables, decision 4); and M4's gate in the headset then sees the body protect itself.
Not chosen: R10 after R2 and before R3 (the fall it hands over to is not yet built); after R4 (one tuning of the poses,
but the owner's most visible requirements wait for R4, the largest part); no part of its own, spread into R5, R6 and M4b (three parts
building one choice, cause 7 again). The notes in R4, R5, R6, R9 and below say what each part takes; the places are decided, the
designs are proposals until each part's plan.

### Where each part of the natural-body track went

Decision 8 of 26 November 2026. The criteria C1 to C26 of `docs/natural-body.md` stay as measures (section 6 says which change
their role); its order of work is replaced by the list above.

| Part of `docs/natural-body.md` | State on 26 November | Goes to |
| --- | --- | --- |
| N1, the measures and the scorecard | Done | Closed; the measuring base of every R part |
| N2, weight carried by the joints | Four jump repairs on; the weight torques built and not usable yet | R4 (the weight as feed-forward, a person's springs, the assist as leg torques; the jumps left and C25's limit) and R7 (forces through the legs in a get-up) |
| N3, muscle tone | Joint scales and four tone levels built, all neutral | R4. The daze is dropped (measured to do nothing; removed in R2's step 0) |
| N4, the order and timing of reactions | The reflex's delay built, off (put off by the owner) | R4 (mechanics first, a person's delays); the hand to the struck place, R5. Its question of delays against the push table is answered by R4's new tables |
| N5, perception | Steps 1, 2 and 4 built, part of 3 and 5; in the session with `-Perception` | Upright (gaze, anticipation, the guard, the answer to a hold, the expression view, the viewer in recordings): R5. Lying (struggling when held): R6. Its question on the eyes stays open until R5. (Decided on 27 November, decision 40: the player told to the body, the viewer in recordings and the struggle to R10) |
| N6, the fall with an aim | The hand target built; the reach kept off by the owner | R3, which replaces the reach once it is switched on (`fall.aim` and `fall.catch_back` deleted with their code, decision 552) |
| N7, life on the floor and the get-up | About 25 variants of the clip-following get-up, none taken | The get-up: R1 and R2 (both done); the authority down: R7; life on the floor: R6. Its question on clips the sample lacks goes to R2 and R6 |
| N8 A, the head; the wrist | The head is the default body; the wrist no-go | Closed; the wrist's asset went in R2's step 0 |
| N8 B, fingers | Built behind `poses.fingers.weight` 0 | Shown in R2 and on since 27 November (decision 53); `splayed` in a fall shown with R3 |
| N8 C, the skin | Looked at: not needed now | M5 |
| N8 D, toes | No-go on 25 November, put off | Decided yes or no before R4 (item 6 above): no, 29 November (decision 88) |
| N9, variation | Not begun | R9: variation from physics, no added noise; C22 to C24 stay as measures. (Decided on 27 November, decision 40: its seed and its streams, items 1 and 2, to R10, for the chances of FR-50) |

### The owner's review of 29 November 2026 and where the open parts went

On 29 November 2026 the owner asked what a natural body is, had the body audited against that list (71 rows: 24 met, 22 in part,
18 not, 4 built and off, 3 with no measure), then looked at 57 films of it and at five trials made by tuning alone, and said of
each what reads as a living body ([the figures](history/testing-2026-11.md#the-audit-against-a-fuller-list-of-criteria-and-the-owners-review-29-november-midday);
[the list, row by row](natural-body.md#the-audit-of-29-november-2026-every-row-what-was-measured-and-where-it-went); the owner's
words as FR-56 to FR-61 of `docs/PRD.md`; decisions 95 to 105). Three things came of it that bind the plan.

- **The eye decides what is work** (decision 95). The stance, the answers to a blow on the side, the small of the back, the
  shoulder, the forearm, the hand and the outside of a thigh, the falls backward, the knockdown's fall, the lying pose and the
  get-up apart from its start look natural to the owner as they are, and nothing of the list is built for them.
- **A figure that moves is not a picture that changes** (decision 104). R3's catch brought the head's strikes down on the
  scorecard; shown beside today's body on seven falls, it made no difference the owner could see: its arms have a relaxed arm's
  40 N·m/rad, and the head had been spared by the neck. No part of the living body is switched on without the owner's yes on a
  film of two halves, and a criterion bounds a part without passing it.
- **What the owner asked for is concrete** (decisions 96 to 102; C41 to C51 of `docs/natural-body.md`): a push into the chest is
  stepped off and the body stays where it went, its feet gathered; the hand of the blow's side takes hold of the struck place and
  its palm lies on it for 2 to 3 s; a struck part moves with the blow in every state; falling forward or to a side the body lands
  on both hands, turned to the floor; a get-up starts without a jerk; a hand at the face is guarded against in a way that reads
  as a guard; a body that lies breathes.

Where each piece that was open on 28 November went. "Put off" is decision 103: back to the owner after L8's session in the headset.

| Open piece | What the review made of it | Goes to |
| --- | --- | --- |
| R3: the catch, the arms' tone on the time to impact, the palms (variant A); the blend of the sample's reaching poses (B); `fall.aim` | Shown: no softening that the eye sees. A trial with strong arms: the right direction to a side, "breaking" elbows forward | **L5** builds the landing anew. R3's switches stay at 0 (later its catch, head, palms and turn went on with L5, decision 174, its blend by decision 586, and `fall.aim` was deleted, decision 552); when L5 is switched on, with the owner's word, those that nothing switched on runs through are taken out, as R2's step 0 took the dead ones out (not all are dead: the catch, the palms and the sit are also the code of the fall from a crouch, which is on; L5, step 7) |
| R3: the head kept off the floor (`fall.head`) | What spared the head in the trials | Kept, inside L5 |
| R3: the sit, the curl, the turn (decision 57, not proposed) | Falls backward are good as they are; the turn does not run in a fall to a side | Dropped; L5 makes its own turn toward the floor |
| R4: a person's delays (N4; C8 to C10) | A push of 30 N·s with them is stepped off: "almost", said of the step | **L2**, at its end and as a switch of their own (decision 103, the owner's choice of 29 November, afternoon) |
| R4: new tables | The owner's push table (decision 96) | **L2**; the knockdowns, the stand and the grab's pulls are measured again on its baseline |
| R4: the soft springs, the weight as feed-forward, the tone, the caps, the assist as leg torques (C1, C3 to C7); R8's spike beside it | Soft arms and neck were filmed as a trial and not judged (the question as put was not clear to the owner); softness is felt by the hand, in the headset | Put off: all of it after L8, the owner's choice of 29 November, afternoon (decision 103); the first thing after L8 (decision 106) |
| R4: a kick at a leg that fells (C30), the pull along (C29, `grab_pull_along_wrist` failing on purpose) | The owner did not speak of whether a kick should fell: what was faulted is how the legs end. FR-46 stands (a medium or a strong kick fells) | The legs' part of it in **L2** (C46); the pull along is run again at L2's end and keeps its mark if it still falls; the pull along, a kick that fells and the sweep table go with the soft legs, after L8 (decision 106) |
| R5: the hand to the face, both hands to the belly, the curl (decisions 89 to 91) | The wrong hand, the palm apart from the body, the elbows out | **L3** |
| R5: a look at who struck (decision 92); R6: the body that watches the player (decision 93) | Not objected to | As they are |
| R5: the reactions from recorded people (the sample's shoved and tackled clips through the matcher) | The places they would serve look natural already | Dropped until the owner asks |
| R5 and N5: the guard, the anticipation, the gaze (0 in the files, on with `-Perception`) | The guard reads as an offered hand | **L7** |
| R5: the answer to a hold and to a yanked arm (C28; decisions 19 and 48) | Not reviewed | With the soft arms, first after L8 (decision 106); it had been R4's and R5's, never M4's |
| R6: the breath (C18) | Chosen by the owner from a film | **L1** |
| R6: settling, stirring, lying longer after a harder fall | "It lies well"; the breath alone was chosen of four | Dropped until the owner asks (decision 102) |
| R7: the authority down (C2) | The world's pull in a get-up is not seen | Put off. **L4** changes one thing of it now: a hit frees the struck part at once |
| R9: variation (C22 to C24) | The stance looks natural as it is | Put off |
| R9: the gate | - | **L8** |
| R2: the get-up's start (`getup.start_blend_s`, decision 36) | A jerk the owner sees in every get-up | **L6** |

### The parts

The order of the R parts themselves is by what the owner sees first. The parts of the living body, L1 to L8, have their own table
[below](#the-living-body-l1-to-l8).

| Part | What it gives | Depends on |
| --- | --- | --- |
| R1 | The led get-up: the whole body under authority follows the clip at its pace. **On since 26 November; the only get-up since 27 November** (its switch `getup.carry` and the clip-following path taken out with R2's rest) | - |
| R2 | The get-up from however the body lies: a matcher over the four stand clips and their mirrors (decision 39), a roll by the body's own muscles from a side (decision 50), the reference fitted to the surface and the floor, the blend from the lying pose. **Done on 27 November, its gate met** | R1 |
| R3 | The fall as the references drive it. **Built behind switches at 0; not switched on** (decision 58); its catch, head, palms and turn on as L5's landing since 30 November (decision 174); `fall.blend` on since 586; `aim`, `curl` and `sit` deleted (552, 585) | The hand target (exists) |
| R4 | The soft upright body: feed-forward weight, a person's springs, tone, reflex delays, the assist as leg torques; a new baseline and new tables. **Under way since 2 December 2026** (decisions 237 and 243): the stagger's hold kept, steps and walks from recorded motion; what is on is listed at the end of its section | - |
| R5 | Reactions from recorded people: the shoved, tackled and taken-down clips as targets after a hit, the hand to the struck place | R2's matcher, R4 |
| R6 | Life on the floor: breath, settling, stirring, struggling when held | R2 |
| R7 | Authority down: clips made feasible on this body offline, forces through the standing legs instead of the world | R1, R2 |
| R8 | A learned controller: a spike that measures what Chaos can train, then go or no-go | R4 |
| R9 | Variation by physics, and the gate: every table on three seeds, the headset session | All |
| R10 | **Since the owner's decision 40 of 27 November 2026, after R3:** behaviours, protection and commands: the choice by priority (FR-40), the player told to the body, staying down and covered, a rise given up, a drag, the struggle by a seeded chance, the commands of a body on the floor. **Built to its gate on 28 November; on** (decisions 67 to 74; the struggle since 29 November, decision 72 (e)) | R2, R3, N5's perception (exists) |

### R1. The led get-up (built and switched on on 26 November)

**Design.** `FSandboxCarry` (`SandboxBody`): one world-space control per body, made the first time a led get-up begins, so a run
without it has no such constraint. While getting up (led, the only get-up since R2's rest): every body's target is where the clip has it
(`FSandboxClipPose::ReachedBodyAt`: the pose asked of the muscles, chained on this body's proportions) in the clip's frame of the
world; the reference's velocity goes with the target, so the damping does not drag; the clip runs at `getup.rate` and stops only
while the muscles come up, for a press that holds the body down (`getup.hold_force_n`, as before) and at its end until the body
is upright on both feet, an attempt that stands still for `getup.stall_s` being given up; the clip is not laid over the feet; the
old assist on pelvis and feet is off. The share comes up with `getup.ease_s`, goes over `carry_release_s` after the get-up, goes
down in proportion to a press or a hold, and on a hit (all of it at `carry_yield_ns`; in proportion to the impulse since R2's
step 4). A pelvis more than `getup.lost_cm` from the clip gives it up (something is in the way). The world's force is added to the
assist's share, and a line of the log four times a second says what the world gives and to which bodies.

**Values** (`Config/Tuning/body.json`, `getup.carry_*`): 400 N/m and 4 N·m/rad per kg, damping 0.1 s, caps of 2 weights over
the floor and upward and 4 N·m per kg of each body, release 0.4 s, yield at 60 N·s.

**Results** (26 November; [`docs/testing.md`, "R1: the led get-up"](history/testing-2026-11.md#r1-the-led-get-up-26-november-the-second-architecture-docsactive-ragdollmd-behind-getupcarry-at-0-for-the-owners-look)):
the stand of 150 on three seeds 149 standing and 139 at the first attempt (150 and 130 before); a get-up 3.2 s from the first
move with no pause but the muscles' ease (5.0 s, 2.4 of them paused, before); the world gives 1.16 of the body's weight on average,
most of it pulling limbs sideways toward a reference the planted feet and hands are not at (R2's fit and R7's rule that a limb
which carries weight is not pulled); capping what the world may lift cost get-ups. The owner on the videos
(`Saved\Films\r1_back_today`, `r1_back_led`, `r1_front_today`, `r1_front_led`): the led get-ups look natural, the ones before do
not. What it left (one hand torn off a body getting up) R2's step 3 put right; the 19 controls cost 0.087 ms of physics step
([`docs/testing.md`](history/testing-2026-11.md#what-the-led-get-ups-19-controls-cost-in-the-physics-step-26-november-the-night-r1s-follow-up)).
Not run since: a session with a person, the headset.

### R2. The get-up from however the body lies

**Done on 27 November 2026; its gate met on three seeds** (decision 52). Every switch named below is 1 in the files. What each
step built and measured is in [`docs/testing.md`](testing.md), from "R2, step 0" to "R2's rest finished".

- **Step 0, the clean-up** (decisions 9 and 29; 26 November): the dead switches went, code and values: N7's get-up (`getup.rise`,
  `fast_rise`, `slow_from`, `rate_follow_s`, `progress_*`, `reached_feet`, `gather_*`, `end_one_foot`, with N7's own rise and its two
  metrics), N2's variants not taken (`balance.reach_smooth`, `stagger_brake_follow_s`, `lift_frame_s`), N3's daze (`tone.daze_*`),
  `balance.swing_foot_n_per_m` (the rule stays in the code: the world gives a swinging foot no pull), the overrides of `assist.head`
  that repeated their base value, the wrist's asset (`npc_body_wrist.json`, `PA_SandboxNPCWrist`) and the spec field `limits_in`
  only it used. Every hash kept.
- **Step 2, a get-up that was not led is said** (decision 17): `control.get_up.led_attempts`, `not_led_attempts` and `not_led`; a
  run whose get-up was not led fails on `get_up_led`; a session says so in its log and on the desktop's HUD; the overlay draws the
  carry's pull. `control.authority`: what the world gives, by state, by body while getting up and by direction (decision 15; its
  damping's downward part, decision 30).
- **Step 3, the hold by one hand** (decisions 13, 14, 31 and 32; its switch, `getup.hold_by_body`, folded into the behaviour in the
  audit of 28 November 2026, decision 78): a hold takes the pull off its chain at
  once (the held body, the bodies to the pelvis and the pelvis, and everything that hangs from the held body), every body loses it
  in proportion to the holds' pull (all at `getup.hold_rest_full_n`, 450 N), and the clip's pace goes down with the force (300 N: a
  third, 450 N: a stop; a press counts at `hold_press_pace`, 0.15, of its force). Under `give_hand` a pull along the clip's way does
  not slow it (decision 47). `grab_getup_held` passes with it.
- **Step 4, a hit takes authority by its impulse** (decisions 20 and 33 to 35; its switch, `getup.hit_by_impulse`, folded in the
  audit, decision 78): every hit while led takes
  `impulse / carry_yield_ns` of the pull, which comes back over `hit_back_s`, and a blow beyond `carry_yield_ns` keeps it off for its
  excess (`hit_overflow`); the mechanics decide what follows. Above R10's line by the place the body itself gives the attempt up and
  covers the place (decision 45).
- **Step 5**, the carry's damping kept from pushing down: tried and taken out (decision 30).
- **Step 6, the start** (decisions 22 and 36; `getup.start_blend_s` 0.3): the muscles' and the authority's targets go from the lying
  pose to the clip's over the ease, instead of the clip's first pose taken whole.
- **Step 7, eight ways of lying** (`body.laid_deg`; `getup_laid_*`): a get-up asked at the first attempt from the back, the front,
  both sides and the four ways between, and beside the table; they found the support frame averaging the feet's turns across 180
  degrees, put right without a switch.
- **Step 8, the motion library and the matcher** (decisions 39 and 49): `FSandboxMotionLibrary` reads `Specs/motion_library.json`
  (the sample's sixteen get-ups and two rolls, each also as its mirror image; nothing of Epic's is committed), with what the matcher
  compares at every key and the contacts each clip makes with its floor; `FSandboxMotionMatcher` lays the first second of the four
  stand clips and their mirrors on the lying body by its pelvis, trunk, hands, elbows, feet and knees and their lean
  (`getup.match_*`) and gives `StartGetUp` a clip, a time in it and a frame of the world. The sample's rolls are a dive's, not a
  lying body's, so they are not used.
- **Step 9, the roll by the body's own muscles** (decisions 38 and 50; `getup.roll`, `poses.roll_to_back`, `roll_to_front`): a body on
  its side rolls onto its back or front at an authority of 0, then the matcher chooses among the back and front clips; a price on a
  late start keeps C21 (decision 51; `getup.match_late_cm_per_s`).
- **Step 10, the fit** (`getup.fit_surface`, `fit_floor`, `fit_free_z`): the clip laid on what the pelvis lies on, the reference
  raised so that what the recording has on its floor lies on it with this body's shapes, and no vertical pull on a body that touches.
- **Step 11, the drag** (decision 18; `getup.drag`): a pull of `getup.drag_force_n` or a pelvis moved faster than `drag_mps` for
  `drag_s` gives the attempt up and the world lets go; it lies and is dragged on its muscles alone. Every attempt given up goes
  through `GiveUpGetUp` with its kind, and `CanBeginGetUp` says what holds one back (for R10).
- **Step 12, the held arm** (decisions 19 and 48; `getup.arm_answer`): yields or is pulled in by the body's state.
- **Step 13, the fingers** (decision 53; `poses.fingers.weight` 1): `flat` under a hand that carries weight.
- **R2's rest finished** (27 November): a scripted hand that follows a body (`follow_bone_s`) for the drags and holds in the later
  phases; the clip-following path taken out with `getup.carry`, `getup.match`, the four `getup.clip_*` and that path's values: a
  get-up whose carry cannot be made is given up (`not_led`) and the body stays down. Every hash kept (baseline `r2final`).
- **Scenarios:** `getup_laid_*`, `getup_roll_*`, `getup_phase_*` (a hit, a push and a hold as it sits up, in the crouch and as it
  rises: C26), `getup_drag_ankles_*` and `getup_drag_wrists_*` in the same three phases, `getup_pull_arm_*`, `getup_pressed*`,
  `getup_held`, `grab_getup_held`, `getup_hit_strong` (the fall its blow causes) and `getup_push_weak` (its push moves the body).
- **Left at 0:** how long the body lies by how it fell (`getup.rest_per_ns_s`, `rest_max_s`: measured, not taken;
  [`docs/testing.md`](history/testing-2026-11.md#how-long-the-body-lies-by-how-it-fell-27-november-r2s-item-values-only-not-taken)).
- **Done when** (decisions 16 and 21): C19, no pose held longer than 1.0 s and at most 10% of attempts given up; C20, 95% or more
  stand and 135 or more of 150 at the first attempt over the three seeds; C21, a median of 2.6 to 4.2 s from the first move to
  standing; C27 (section 6); one hand slows a get-up and two hold it (decision 13: one hand 20 to 60 of 150 pull free, two at most
  5); the owner's look. **Met** on seeds 1 to 3 with everything on (decision 52;
  [`docs/testing.md`, "R2's gate with everything on"](history/testing-2026-11.md#r2s-gate-with-everything-on-27-november)). Written down as
  known: under a press of 300 N more bodies stand than before (98 of 150 against 49), and a body on the table makes its first
  attempt on the table's top (what a body on furniture should do is M4b's).

### R3. The fall as the references drive it

**Since 29 November 2026 (decision 100): not to be switched on as R3;** its catch, head, palms and turn are on as L5's landing
since 30 November (decision 174); `fall.blend` went on on 11 December (decision 586), and `aim`, `curl` and `sit` were deleted with their code (552, 585). The owner saw variant A beside today's body and saw no softening
by the arms; [L5](#l5-the-fall-onto-the-hands) builds the landing anew and keeps only the neck's part of this one. What follows is
the record of what was built.

**Built behind switches at 0 on 27 to 28 November 2026 (decision 54); not switched on** (decision 58, "not yet", under the owner's
delegation). The figures of every item and of the variants are in
[`docs/testing.md`, "R3"](history/testing-2026-11.md#r3-the-fall-as-the-references-drive-it-items-a-to-f-27-to-28-november-the-night-the-owner-away-decision-54)
and ["R3's decision 58 on the body with R10"](history/testing-2026-11.md#r3s-decision-58-on-the-body-with-r10-28-november-1024-to-1045-under-the-owners-delegation);
the videos on https://claude.ai/artifact/Qj8WVh7f3SWzgDeHuWavSZ. The design, with what was built:

- **The way and the time.** Every tick while falling: which way (the centre of mass's velocity and the pelvis's lean) and how
  long until the trunk meets something (height and speed; a sweep along the fall for a wall or furniture). Built as a measure
  (`FSandboxFallSense`, `control.fall.sense`; on, it acts on nothing by itself).
- **The pose is a blend by direction and time to impact** over the sample's nine `M_ragdoll_reach_*` clips and three flails
  (Epic's `BS_Ragdoll_Reach` and `BS_Ragdoll_Flail`), never one pose chosen at the start. Built in part: the sample's four reaching
  poses blended over the arms by the sensed way (`fall.blend`; kept at 0 by the owner, decision 37, then refitted and on by his yes, decision 586).
- **Catch fall.** Arms are placed in the trunk's frame toward where the floor will come, at low stiffness with damping, a torque
  cap, and they give way when a hand touches (their strength on a curve of the time to impact, as the sample's
  `Ragdoll_UpdatePhysicsStrengthsFromCurves`). They do not chase a point of the world. This is what N6's reach got wrong.
- **Protect the head.** The neck braced and turned away from the floor; chin to chest going backward.
- **Roll up** when there is no time to catch (a blow of 200 N·s): knees and arms in, the back rounded.
- **Sit down** going backward, **turn to a side** when there is time.
- **The fingers** (N8 B, decision 8): `splayed` with the palms to the floor, shown to the owner on this part's videos.
- N6's reach toward a point of the world (`fall.aim` and its values) was replaced by the catch fall and removed (decision 552).
- **Gates:** C14 to C17 by blow and by hand; a fall still rests within 3 s and adds at most 40 J; the three scenarios of C26.
- **As built, every item behind its own switch at 0** (values: decisions 55 and 56): a, the arms' tone on the time to impact
  (`fall.arm_curve`); b, the catch (`fall.catch`: the arms placed in the chest's frame toward where the floor will be, blended by
  their joints' turns, `fall.catch_joint_blend`, a fall backward left to the written pose's arms, let go when the fall turns its way
  round); c, the head kept off the floor (`fall.head`); d, the curl (`fall.curl`) and e, the sit and the turn (`fall.sit`,
  `fall.turn`), built and measured, **not proposed** (decision 57); f, the palms (`fall.palms`). Variant A is a, b, c and f; B is
  A and `fall.blend`. The three scenarios of C26 are `fall_phase_catch_hit`, `_push` and `_hold`; `fall_catch_*` switch the catch on
  themselves.
- **Where it stands:** A brings the head's strikes down (decision 58 has the figures) but does not meet C16 by hand nor, on the
  larger set of falls, C14 by hand: the forward shoves by hand throw the body nearly level and it reaches the floor 0.31 s after it
  falls; with R10's cover on, A's catching arm comes before the cover after a hit while rising (C34). What would change it: a rule
  for how the catch and the cover share the arms (R10's arbiter) and arms that answer a shove before the fall begins (R4, R5).
  `fall.aim` and `fall.catch_back` went out with their code (decision 552), the curl and the sit too (585).

### R4. The soft upright body

**Since 29 November 2026 (decisions 96 and 103):** the delays and the new push table went to [L2](#l2-the-legs-the-step-and-the-stance);
the rest of this part (the soft springs, the weight's feed-forward, the tone, the caps, the assist as leg torques) is put off until
the owner's word after L8's session in the headset. By decision 106 it is then the first thing: the arms and the neck (with C28),
then the legs (with C29, C30 and the new tables), before the rest of M4.

One part, one new baseline, because every table moves with it.

- The weight as feed-forward through the drives' targets (N2's finding: asked of the drive, the torque arrives whole).
- Springs swept down to a person's (C3, C4), caps to a person's (C5), with the legs' balance strategies as torques.
- Tone (N3): relaxed arms and neck standing, braced on a hit or a threat, limp at an impact.
- Mechanics first (N4): the reflex and the step at a person's delays.
- The assist on an upright body as torques of the standing legs (N2 step 5), so that no force from the world is left there.
- N2's jumps that are left sorted into defects and jumps by design, and C25's limit set (`docs/natural-body.md`, decision 15;
  until then no part raises the baseline of 439 N·m).
- Real tone levels for anticipation's brace (N5): today every `tone.*` level is 1 but `relaxed` (since decision 455 the arms 0.5,
  the neck 0.6 and the hand's joints 0.27 for a calm upright body), so the brace only takes a relaxed body back to its full springs (left
  until here, decision 12: on today's body the proposed `braced` levels make the forearm 3.4 times stiffer and the chest 1.3,
  and a seen punch moves the chest as far as an unseen one).
- **The fall decided by a pose** (decision 11; **built and on since 29 November, R4's step 1, `thresholds.fall_tilt_by_pose` 0.2**,
  decision 11's row): the pelvis's tilt that makes an upright body Falling
  (`thresholds.fall_tilt_deg`, 35 then, 30 since FR-67) is measured against the stance, so a pose the body is asked for crosses it. A punch into the
  belly doubles the body over, the pelvis tilts 36.9 degrees, and it falls; at 45 the same punch is stepped off and the body
  stands (`docs/testing.md`, checks after the audit; videos `Saved\Films\belly_punch_side`, `belly_punch_side_tilt45`). The tilt is
  judged against the pose asked of the muscles; every scenario that doubles over (`strike_punch_belly_falls`, `strike_punch_torso`,
  the kicks into the belly) is run again, and the owner's rule of 25 November is the gate: a punch into the belly doubles over and
  steps, a kick there fells.
- Before this part: the toes, yes or no (N8 D), so that the new tables are measured on the asset that stays: no (decision 88);
  the ankle's range is this part's.
- **New tables.** The push matrix's table, the knockdown thresholds and the stand are measured again on this body and put to
  the owner as the new tables. The old body stays available as a tuning directory (`-TuningDir`) for comparison.
- **The owner's requirements of 27 November** (decision 40; `docs/PRD.md`, FR-44 to FR-46, FR-54): the arm that is yanked
  gives toward the pull before the trunk follows (C28: a person's arm springs and a relaxed tone, not a wooden arm); a body pulled
  along leans toward the pull and its feet catch up at a person's delays (C29: a foot lifted from 0.20 s, the waist pull's 0.31 to
  0.32 s); a kick at a leg is stood when weak and fells when strong by the mechanics (C30). The pull table and the sweep table made in
  M4's rest are new tables of this part with the push matrix's. "The fall decided by a pose" above is what lets a moderate blow into the
  groin or the solar plexus bend the body without felling it (C38).
- **What the fifth window found for the rest of this part** (`docs/testing.md`, the fifth window's section): the weight carried as
  feed-forward on today's body fails the same scenarios as N2's of 25 November (the legs five: the anchor's shift after steps, the foot
  placed under a pinned pelvis, a get-up among furniture, a punch counted twice; the arms three: a fall onto a box slow to rest, a box's
  lift); a person's neck while upright (`tone.upright_only`, built) shows nowhere because the brace takes it back at a hit, and relaxed
  arms raise the head's speed at the floor in falls by blows (C16); C29's pull along lands its steps 20 to 43 cm short while the
  capture point runs away, and a larger tilt allowed only moves the fall to the pelvis's height: a gait under a pull, not a setting;
  the largest command jumps under a person's hands (516 to 680 N*m in the owner's recordings, the same with the window's switches off)
  are at step landings, with the swing's stiffness already eased in and out. R7's authority comes down only after this part (the carry's
  caps at 1.5 and 1.0 body weights cost first attempts and the get-up's form).
- **What the eighth window found** (1 to 2 December 2026, under the owner's delegation; `docs/testing.md`, "The eighth window"; decisions
  220 to 227). On today's body (FR-66's old man, with L1 to L7 on): a person's relaxed neck, wrist, arms and caps while upright
  (`tone.relaxed_joints.*`) and a real braced level cannot be told apart on film and flip a dozen edge scenarios; felt by the hand they
  are the forearm's 10.4 cm to 20 N relaxed, 4.8 braced (7.75 today): one `-Tune` for the owner's session in the headset (decision 227).
  The weight carried as feed-forward and a person's ankle (C3) and caps (C5) fail 10 to 26 scenarios. The core is the world's hold on a
  staggering pelvis (up to 150 N·m; C1's 285 N·m in a stagger): without it a push of 30 N·s into the chest tilts the pelvis to 30
  degrees with the centre of mass still over the support, and the falls are real (a higher fall threshold does not save them); given by
  the legs instead (`assist.internal_share`, by the floor's shifted push, or by the stance hip alone, `assist.internal_hips` 2) every way
  falls, because a sole answers some 90 N·m and today's steps are placed for a body held upright. Capped at 75 N·m the hold keeps the
  push table but moves 26 scenarios of the suite, L2's steps first. The pull along (C29) and a pull of a standing body need the same
  thing: a led step makes the body stagger, and the stagger is where the hold is. **So the next part of R4 is the steps themselves**:
  steps that catch a body nobody holds up, with the hold brought down step by step (150, 100, 75, 50, 0) and L2's films and the push
  table shown again at each; the soft springs and the tone come after it, on the owner's hand. Tried that night on eight pushes, pulls
  and kicks without the hold, none standing in for it (2 of 8 stand without it, 8 with it): legs three times as stiff, steps quicker and
  longer, a wider margin, the fall's call at 50 or 70 degrees, the legs damped, and the trunk kept upright and damped in the world by the
  standing hips (`balance.upright_share`, `upright_damping_s`, at 0): without the hold the trunk swings back over the hips and then
  forward, and a hip's torque turns the stance leg as much as the pelvis. The capture point the steps aim at is already SIMBICON's
  feedback on where the centre of mass is and how fast it goes; its other half, the trunk held in the world by the stance hip, is the
  righting tried. The push matrix needs 75 N·m of the hold and no more (every outcome at 30 and 80 N·s as at 150, and 2 of 40 step off 200 N·s for 7; at 50, 25 and 0 the falls at 80 N·s go
  14, 20, 24, 31; `docs/testing.md`, "How much of the hold the push matrix needs"), and without it the other foot's follow step costs half
  the falls at 30 N·s. The arms thrown sooner and the follow held back while the trunk swings (`balance.follow_wait_tilt_deg_per_s`, at 0) are
  small levers (at most three falls of six). At 75 N·m the suite fails 26 scenarios at their edges, but the stand of 150 falls on
  three seeds ends standing without the hold as with it (148 of 149 and 143 at the first attempt at 0 N·m, 150 and 144 today; the
  first attempts move by ten with any change of the hold, 134 at 75 N·m): the get-ups do not need it, the blows do (the push matrix's
  80 N·s, the punches into the trunk). Keeping the hold only for a stagger a blow began (`assist.stagger_hold_after_hit_s`, at 0) is
  worse than none: taken away mid-stagger it lets go of a body that leans on it (125 at the first attempt). So the staircase is the
  hold taken down as a whole, with the blows' steps made to catch first. What they lack, read in the step logs: after a step that
  caught 80 N·s the other foot begins a slow follow, gives it up 0.28 s later and the same foot steps again. And what the hold gives,
  by the push matrix's own tally, is not the blow's spin (some 38 N·m·s at 80 N·s) but the weight's: 85 N·m on average for the
  stagger's 1.45 s (137 N·m·s), as much as the body's weight some 11 cm off where its feet push. So the next piece is steps that put the feet
  under the centre of mass within a few tenths of a second (the quick follow after a needed step, `balance.quick_follow_after_needed`,
  shorter steps, longer braking and a search of 26 settings tried without the hold: none). The hold's first half second does all its work at
  30 N·s and more than half at 80 (21 falls for 31 without it), but a hold that ends inside a stagger costs the get-ups' first attempts
  (125 of 150 for 144) and 29 scenarios: a staircase in time is no shortcut either. For those, two pieces built at 0: the ankle strategy's sideways lean as a
  parallelogram by the hips (`balance.lean_hips_level`: the weight shift before a step no longer needs the hold to keep the pelvis
  level; at 75 N·m the gathering step after a get-up then lands, and a second step still fails), and the capture point of a turning
  body (`balance.capture_spin_per_s`, from its angular momentum about the centre of mass). With every small lever together the falls
  at 30 N·s go from 6 to 2 without the hold, and none at 50 N·m; at 80 N·s they stay where they were. Found on the way and put right: a stance knee's target that turned over under a kick from outside (decision 222);
  measured: the sweep table of C30 (`Tools\kick-table.ps1`), C12 on the owner's takes (decision 223).
- **R4's way on, the owner's decision 237 (2 December 2026):** the hold stays; first (1) what the eye sees with it: the swing that
  lands where and when it was aimed, the head steady in a step (`reactions.head_steady_damping`, decision 234), the relaxed arms and neck
  (decision 232), the body led by a pull (decision 233), the hold's strength lowered where no film shows it; then (2) steps, stumbles
  and staggers from recorded motion, as the get-up's clips, targets of the muscles within a carry's budget. The piece below, the hold
  taken away, is withdrawn (decision 236: "without the hold the step is no good at all"); it is kept as the record of what was found.
- **The next piece, proposed at the end of the eighth window (withdrawn by decision 237):** steps that catch a blow with the
  stagger's hold at 0. *Known:* without the hold the body cannot take its own step of half a metre, no blow at all (the lunge table,
  `docs/recon/w8/lunges.py`: 7 and 6 of 8 fall at 50 and 58 cm, none with the hold; steps of 20 cm with a swing of 0.9 s stand), the
  trunk falling toward the lifted foot as the body goes over onto the new one (the hold's torque there is mostly sideways, in 18 of
  the 24 steps, `control.authority...torque_y_mean_nm`), while every joint follows its target as well as with the hold
  (`control.pose.stagger_errors`: the targets fail, not the muscles; no value of today's legs, swing, shift, lowering or a
  counterweight of the trunk changes it); the foot lifts with only 64% of the weight on the stance foot, but lifted with 87% on it
  (`balance.lift_by_com`, `shift_com_gain`, at 0; `lift_by_com` deleted with its code, decision 584) as many fall: the long step fails in its swing and landing, the foot coming down
  15 to 23 cm short of a 50 or 58 cm target with the hold or without (L2's short steps land 1 to 3 cm off), every fall after it, and
  neither a higher, slower or quicker swing nor the pelvis's goal carried with the step (`balance.asked_step_carry`, at 0; deleted with its code, decision 584) moves the
  landing: the asked foot comes down at about 0.7 of its length at 40 cm as at 58, after 0.33 s of a swing asked to take 0.5 (so
  not a hip's limit, which would stop only the long ones); a swing that ends at its time and place is the first piece, and the long
  step comes first,
  before any blow, as a plan of its own. And
  the pelvis is 16 to 18 degrees over by the first step's landing (0.29 s) after 80 N·s;
  at the landing the point-mass capture point is inside the new support, so the other foot begins a slow follow and the same foot has to
  step again; the hold gives some 85 N·m for 1.45 s, its first half second most of its work. *To try, in order, each by `-Tune` on the
  push matrix with the hold at 0:* (1) the first step aimed by where the body will be when the foot lands, with the trunk's turn in it,
  and the second step planned with the first, not after its landing (two steps as one plan, as a person's backward run); (2) the planted
  foot's push as a brake planned for that time (how hard, from the body's speed and turn), not the pelvis's target moved behind by a
  gain; (3) the arms swung against the turn with their own budget; and before them (0) the body's own long step carried without the
  hold (how the weight goes over onto the new foot). *Measured by:* the lunge table with the hold at 0 (today 0, 7 and 6 of 8 fall at
  40, 50 and 58 cm), the push matrix with the hold at 0 (today 6 and 31
  falls at 30 and 80 N·s; with the hold 0 and 14), the stand on three seeds (150 and 144 at the first attempt), the suite. *Gate to
  take the hold away:* the matrix at 0 N·m no worse than today's at 150 by decision 96's table, the stand no worse, and the owner's
  yes on films of L2's steps.
- **Gate:** the owner's look in the headset: is it softer, does it still stand, does it read as slower than a person.
- **On, 2 to 7 December 2026** (values in [`docs/decisions-today.md`](decisions-today.md), section 5): steps and walks led from
  recorded motion (decisions 243, 245, 248); a hit of 20 N·s or more ends a lead, its step finished first, and a led body that goes
  down falls (266, 275, 368); the pull walk (409, on by 432), turned to the hand (434, 436; on by 455), which goes on under a hit
  while the hand drives it (442; 450 turned back by 455); the relaxed arms and neck held while the body reacts (232, 440; on by 455);
  the knee that folds under a kick from behind (441, answering 116; on by 455); a placed arm's twist held within its range (446; on
  by 455); since 11 December the step bound's five values (573, 575, 576; on by 577). Turned back and not offered again: a stumble
  after a shove into a runner's back (268, 395). Built at 0 and not to be switched on: a push walked off by the recorded walk
  (`balance.push_walk`, 590; decision 96's one step fails; it needs push-recovery clips).
- **What the night of 10 to 11 December 2026 found** (under the owner's delegation; decisions 573 to 576; `docs/testing.md`, "R4 after
  the review" and the sections after it). *The step bound at 80 N\*s* (two steps into the chest or the pelvis, one at 30 N*s on the
  head): five values at 0 (the allowance after a caught step, the regrouping share after a narrow one, a farther regroup soon, a
  hanging following foot set down) bring the push matrix on three seeds from 12 of 48 cells over to 1, on two seeds not chosen on from
  4 of 32 to 1, with every table, the stand and the scorecard as the files and the owner's recorded sessions within chance; films
  `Saved\Films\r4_pair`, `r4_pair2`, on by his yes (decision 577). What is left over is a first step across behind the other foot, cut to the reach,
  when the other foot cannot step at all. *The hold brought down*: the set does not let the stagger's hold come down (falls at 80
  N*s 42 at 150 N*m, 49 at 75); at 75 the suite fails 18 (26 in the eighth window), of them five falls no value moves (both punches
  into the trunk, the bat, the stick, the wall's brace): the first step lands with the capture point 10 to 16 cm out, the second, cut
  by the reach, never lands. The body also leaves the floor in a stagger, both feet up for up to 0.26 s in half the pushes at 80 N*s,
  the stance foot loaded to two body weights as the push comes; with no foot down only the world's hold can turn the trunk. None of a
  higher fall's tilt, the tilt counted against a doubled-over pose, a longer or quicker step, the trunk righted or damped by the hips,
  the hold given by the legs, a slower pelvis or softer legs in a stagger takes the hold's place. *Next, in order:* (1) the stance foot
  kept on the floor through a stagger's first step (the push taken by the stance knee and ankle, not a leap); (2) the two steps planned
  as one when the first is cut to the reach (item (1) of the eighth window's list); then the hold at 100 and 75 measured again. (Later: the night of 11 to 12 December took way 2 instead, `balance.push_walk` built at
  0 and not to be switched on, decision 590; R4's twelve switches at 0 are to be decided first in its plan, 584.) **Where R4 stands,
  12 December:** items (1) and (2) above are not taken up, way 2 waits for clips of a step that catches the balance (595 (4)), and
  the twelve switches at 0 (the nine `balance.clip_lead_*`, `own_lead_unload_first`, `lean_hips_level`,
  `quick_follow_after_needed`) are not yet decided; R4's next step is not set: FR-63 comes first (595 (5)), and the owner places
  R4's next step.

### R5. Reactions from recorded people

**Since 29 November 2026 (decisions 95, 98 and 99):** the hand at the struck place is [L3](#l3-the-hands-at-the-struck-place) and the
guard [L7](#l7-the-guard-of-the-face); the reactions from recorded clips are dropped until the owner asks (the places they would
serve look natural to the owner as they are); the answer to a hold and to a yanked arm goes with the soft arms, after L8
(decision 106).

- After a hit the struck part gives way by mechanics (R4). After the reflex delay, the matcher looks among the sample's shoved,
  tackled and taken-down clips (the victims' takes, `*_V`) for the moment nearest to the body's state, and that clip leads the
  muscles with no authority: Zordan's method with the body never leaving the simulation.
- The hand to the struck place, doubling over held at the place that was hit, a look at who struck.
- **N5 for an upright body** (decision 8; `docs/natural-body.md`, N5): the gaze, anticipation and the guard that exist behind
  switches, the answer to a hold (leaning against it, looking at it, the held chain braced, the free hand to the holder; a held arm
  that yields and reaches after the hand or is pulled in, by the body's state, decision 19), the expression view, the viewer in recordings, and N5's questions for the headset. N5's question of eyes and blinking brought
  forward from M5 is put to the owner here.
- **The owner's requirements of 27 November** (decision 40; `docs/PRD.md`, FR-44, FR-54, FR-55), as behaviours of R10's
  choice: the player's hands within the face's defensive space (20 to 40 cm) are guarded with both forearms, not one (C36); a moderate
  hit to the face (10 to 35 N·s by the head's sum, decision 43), with no fall, is held by a hand for a second or so (C37); a moderate
  hit into the groin or the solar plexus (40 to 100 N·s by the body's sum) doubles
  the body over with both hands at the place, the groin told apart from the belly along the trunk's line (`reactions.double_over_from`
  and a new edge), and a strong one, from 100 N·s, fells it into R10's curl (C38; decision 43). A yanked or pulled arm gives
  by the mechanics first, within the reflex's delay, whatever the body's state (C28, R4's soft arm); after that a standing body yields
  and its legs follow, and pulls the arm in only when it is braced against the player (decision 48, which narrows decision 19).
- **Gate:** the owner's look; C8 to C13; C36 to C38.

### R6. Life on the floor

**Since 29 November 2026 (decision 102):** the breath is [L1](#l1-breath-on-the-floor), chosen by the owner from a film; settling,
stirring and a longer lie after a harder fall are dropped until the owner asks ("it lies well").

N7's items 1 to 4 and 9 as written there: breath, settling into a way of lying (the sample's ground poses through the matcher),
stirring, lying longer after a harder fall, struggling when held (with N5's answer to a hold for a lying body; a held arm that
yields or is pulled in, decision 19; dragged by a limb on its muscles alone, decision 18). (Decided on 27 November, decision 40: the
struggle when dragged is R10's, built first; R6 brings breath, settling and stirring into the protective pose, the curl after a strong
blow into the groin or the solar plexus (C38) and the body that lies covered while the player stands over it, as behaviours of R10's
choice.)

### R7. Authority down

**Since 1 December 2026 (decision 192): after the soft body and the rest of M4, before M4b** (put off on 29 November by decision
103 until the owner's word after L8's session in the headset; his word placed it); the world's pull in a
get-up is not something the eye sees. [L4](#l4-a-struck-part-moves-in-every-state) changes one thing of it now: a hit frees the
struck part at once.

- **Feasible clips.** For each get-up clip, an offline search on this body (the job queue, sampling in the manner of SAMCON over
  target offsets and timing) for the version that needs the least authority; the cost is the world's force. Chaos repeats, and the
  queue runs eight processes.
- **Forces through the legs.** What authority asks of the pelvis is given as torques of the legs that stand, bounded by what
  the feet can give (the centre of pressure inside the sole, friction): N2's step 5, for the get-up.
- **Contact-aware leading.** A limb that carries weight is support and is not pulled; only free limbs are led.
- **Gate:** the budget the owner sets (proposed: a mean of 0.5 of body weight or less, then 0.25), with the look unchanged.
- **First try, 8 December 2026 night (decision 516):** the carry's spring and caps lowered on the stand bring the pull from 0.76 of
  body weight to 0.52 with the look unchanged, but a body pressed with 300 N or held by one hand no longer rises (decisions 14 and 31
  want it to rise slowly): the pull comes down only with the body's own strength in its place, the forces through the legs above.

### R8. A learned controller (research)

- A spike of two days: how many simulated seconds an hour this machine gives with many bodies in one world, and whether one clip
  can be tracked by a small policy that corrects joint targets (DReCon's form), trained with the engine's Learning Agents or a
  trainer of our own on the job queue.
- Go only if the spike shows a clip tracked with less authority than R7 reaches. Python and its packages need the owner's consent.
- Known costs: every change to the body retrains; a policy cannot be read or tuned by name.

### R9. Variation by physics, and the gate

**Since 29 November 2026 (decisions 103 and 105):** the gate is [L8](#l8-the-gate); variation is put off. **Since 30 November 2026 (decision 147):** variation is
needed, by the owner's word; it comes after L8, with the order decision 106 sets there, unless the owner brings it forward.

N9 without added noise where physics gives the difference (breath, sway, tone); seeds only for choices among equals. Every
table on three seeds. The headset session with its questions. (Decided on 27 November, decision 40: the seed and its streams come
forward to R10, whose chances of FR-50 are choices among two answers the owner named; R9 uses them.)

### R10. Behaviours, protection and commands (placed after R3 by the owner's decision 40, 27 November 2026)

The owner's FR-48 to FR-52 of `docs/PRD.md` ask the body to choose: to lie covered while the player stands over it or to get up, to
give an attempt up when the player comes near or when it is hit or dragged, to struggle or to lie still, to obey a command. R10 is
FR-40 brought forward and made a Must, built for these behaviours and the ones they compete with.

**Built to its gate on 28 November 2026; its automatic part met** (C33, C34 and C39; C35 only with the struggle on). On in the
files: `behaviour.fear`, `stay_down`, `protect`, `commands` (decision 67), `give_hand` (71), `protect_held_leg` (73),
`command_cover_react` (74); `behaviour.struggle` at 0 then, on since 29 November (decision 72 (e)); since 7 December 2026 a body
that stays down covered now and then looks at the player, and one sitting against the chair at who pushed it (`life.cover_peek`,
decisions 435 and 437, on by 455). The steps as built: 1, the player told to the body
(a scenario's `viewer`, the session's head and capsule, a hand's grip, the head in recordings); 2, chance with a seed
(`FSandboxChance`); 3, the arbiter of limbs (`FSandboxLimbClaims`, decision 70); 4, fear; 5, staying down and lowering
(`poses.protect_head`; decisions 59 to 62); 6, the struck place covered (decision 65); 7, the struggle (decision 72); 8, the commands
`get_up`, `stop` and `give_hand` (decisions 68, 69 and 71); 9, FR-18 in every new phase (`protect_phase_*`, `offer_phase_*`,
`struggle_phase_*`); 10, the gate. What each step measured is in
[`docs/testing.md`, from "R10"](history/testing-2026-11.md#r10-the-player-told-fear-staying-down-chance-the-head-covered-28-november-0515-to-0630-the-owner-away)
to "The second reading". Left for the owner: the videos (https://claude.ai/artifact/Ht7A6SiqFvMbtuLc6wcda2), decision 72, the headset
at M4's gate. The design below is as it was planned; where the build differs, a bracketed note says so.

- **The choice.** `ISandboxBehaviour` (principle 7): each behaviour says what it wants (a pose or limb targets for the limbs it asks for,
  tone, an authority budget, a reference) and whether it succeeds; a supervisor in the controller grants the limbs (the legs, the trunk,
  each arm, the head and neck) by priority every tick, and a behaviour that loses a limb lets it go over the pose's blend, never in a step
  (rule 7 of `docs/natural-body.md`). Priorities, highest first: (1) the fall (R3: the catch, the head kept off the floor); (2) balance and
  the steps of an upright body; (3) protection after a hit, at the struck place, for `behaviour.protect_hold_s`; (4) the guard against a
  seen threat, the face first; (5) the answer to a hold (yield or pull in, decisions 19 and 48; struggling when dragged); (6) a command; (7) the
  disposition's default (decision 41: lie covered while the player stands over a body that is afraid, get up when it is calm); (8) idle
  life (gaze, breath, stirring; R6). What exists moves in only where R10 needs it: the get-up's start and its being given up, the guard,
  the doubling over, the gaze; the balance and the step move with R4 ("each part moves what it touches"). With every new switch at 0
  every hash is kept.
- **Who the player is, for the body.** Told by the session or the run every frame, as holds and things are (`TellSeen`;
  `ESandboxSeenKind::Viewer`, told since step 1): the hands, the foot, the held things and, in a headset, the head and the
  player's body (the capsule); on the desktop the camera counts as the head. A hand is told with its grip (a fist or open), so that an
  open hand held out is not taken for a fist. A scenario has a `"viewer"` (a place or a path), and a recording keeps the head frame by
  frame (N5's item 6, brought here); a recording made before has no viewer and its replay says so.
- **Fear.** One number, read only by the choice: it rises with each hit the body takes from something that moves, by its impulse, and
  with each threat seen (N5: a hand that closes fast, a fist held at the face); it falls over `behaviour.fear_fade_s` from the last hit
  or threat, whether or not the player stands near. The player's nearness does not raise it; it decides only whether an afraid body stays
  down. `control.behaviour` records it frame by frame with the behaviour that holds each limb.
- **On the floor and getting up (FR-48, FR-49, FR-51).** A lying body that is afraid (`behaviour.fear_stay_down`) while the player is
  within `behaviour.near_cm` does not begin a get-up; it takes the protective pose and watches (the gaze). A get-up under way is given up
  when that becomes true: after its reaction to what it sees (`perception.react_s`, 0.15 s today), the authority goes over
  `getup.carry_release_s` as for any attempt given up and the muscles lower the body into the protective pose; it is lowered, not dropped
  (C33). [As built, the get-up's clip is run back to where it began, decision 59.] It begins again once the player is farther than
  `near_cm` and `behaviour.near_margin_cm` (so that the line is not crossed back and forth) or its fear is down, after
  `getup.rest_s`. A hit at or above `behaviour.protect_from_ns` for its place (`protect_from_head_ns` for the head; decision 45: what the
  struck part sums of one contact, as the head's and the belly's sums are counted today; a sum of the same kind for the chest and the legs
  is new) while it lies or gets up gives the attempt up and covers the struck place. Its own landing is no such hit: contacts with the
  static world are told apart, as the fall's touches are. The covers: the head (both forearms over the head, the knees drawn up), the trunk (the arms across the chest
  or the belly, the knees up, onto a side), the groin (the hands at the groin, the hips and knees flexed), a leg (the knees drawn in, a
  hand to the struck leg) (C34). A hold that drags the body (the pelvis moved by the holds faster than `getup.drag_mps` for
  `getup.drag_s`, or a pull of `getup.drag_force_n`, decision 18; built in R2's step 11) gives any attempt up and keeps the body from beginning one until it
  is free; a hold that only keeps it in place is a hindrance, struggled against by R2's slowed clip.
- **The struggle (FR-50).** A lying body is dragged by two hands; one does not move it (`grab_drag_fallen_one`: 6 cm, then the grip
  slips). As a drag begins the body draws once whether it struggles in this drag (`behaviour.struggle_chance`, 0.5); if it does, it
  makes an attempt every `behaviour.struggle_every_s`, each with a vigour drawn from `behaviour.struggle_vigour_min` to 1: it pulls the
  held limb in, pushes against the floor with its free legs and twists away, its tone braced in proportion. Whether an attempt frees it
  is the mechanics' (decision 44): a hand's grip lets go by its own rules (left 45 cm behind its target for 0.25 s, or 450 N for 0.1 s);
  the body never opens a grip and knows nothing of the hand (`CLAUDE.md`, the modules). The vigour's range is tuned so that about half of
  the attempts free the body from two hands that drag it at walking pace, counted against the same drags with the struggle off (grips
  also slip with no struggle, and those are not the body's). A hand that holds passes through simulated bodies (`docs/pitfalls.md`,
  "Hands, the grab and blows"), so a kick at it does nothing: what frees the body is the held limb pulled in and the body moving away.
  Whether the body's muscles can bring 450 N or 45 cm against a hand is measured first (a risk). Free, it gets up by the rule above (C35).
  [As built and measured: by the ankles every attempt frees the body, by the wrists none, 9 of 18 in all; switching it on is
  decision 72's.]
- **Chance with a seed.** The draws come from one `FRandomStream` per purpose, made from the run's seed and the purpose's index, drawn
  only when a choice is made (N9's items 1 and 2, brought forward from R9): the same seed gives the same hashes, and a run without the
  behaviour draws nothing. A scenario names its `"seed"`; with 0, when it names none, nothing is drawn and each choice takes its fixed
  answer (it struggles, at its full vigour), so N9's meaning of 0 holds: no variation, the same run every time. A session takes
  a seed from a counter of its own, never the clock, writes it into its log and its recording, and the scenario that replays it has it.
  The stand's `-Seed` is handed to every trial as its scenario's `"seed"`, so that three seeds draw three ways.
  Principle 8 holds: no noise is added; a draw chooses between two answers the owner named, and what each does is the physics'. The
  tables with draws are run on three seeds (C23, C24).
- **Commands (FR-51, FR-52).** A command is told to the body by whoever knows the player, the session or the run, as a hold is
  (`TellCommand`); a scenario has a `command` event [as built, a `console` event with `Sandbox.Command`, decision 68], and a recording keeps the commands with their frames, so that a replay repeats. What
  decides a command stays outside the body (`docs/PRD.md`, "Rules that keep it simple": it only asks the controller, and in a scenario its
  answers are recorded); the controller answers each with accepted, done, refused (and why: held, pressed, falling, unable) or
  interrupted, in `control.commands` and its events (C39). R10 builds the commands of a body on the floor: **`get_up`** (it sets the
  disposition aside: it gets up with the player near, one hand hinders it as R2 built and two hold it, a hit of `protect_from_ns`
  interrupts it and it protects, then goes on while the command holds, at most `behaviour.command_tries` times); **`give_hand`** (lying or
  sitting, the nearer hand reaches toward the player's nearest open hand within reach, by N6's hand target, and stays held out until it is
  taken or `behaviour.offer_s` has gone; standing, the same at chest height; taken and pulled up, the get-up begins and the pull helps it,
  decision 47); and **`stop`** (ends the command in force). Jumping and the commands that are actions of M4b (sit down, stand up from the
  chair, come here, step back, turn round) are M4b's. A person gives a command by a key on the desktop (listed on the screen), by
  the controllers' face buttons in the headset (`get_up`, `give_hand`, `stop` first), and by the console in any session (decision 42).
- **Poses.** The protective poses are the muscles' targets at an authority of 0 (section 5: lying, 0). The sample has no recording of a
  person who covers up; its `M_ragdoll_poses_injured` (seven injured states on the floor) and `_OnGround` are read first, frame by frame,
  for what each is (`docs/pitfalls.md`: a clip's name is not what it begins with) and used where one fits; the rest are written as joint
  angles in `Config/Tuning/poses.json`, as `poses.double_over` is (`docs/natural-body.md`, decision 10). A clip pack is the owner's
  decision with its price and licence (Mixamo is free with an Adobe account; its files may not be given away, so like Epic's they would be
  fetched and never committed).
- **The cases where two answers meet.** Each with its rule by default and what a command changes; the owner named the first and asked
  for the others:

  | Case | By default (decision 41) | What a command changes |
  | --- | --- | --- |
  | One hand hinders a get-up, and the body protects itself from a player who stands near (FR-51) | A body the player has hurt is afraid: it lies covered while the player is near; its fear fades over `fear_fade_s` from the last hit, whether or not the player is near, and one that is no longer afraid gets up with the player near, where one hand slows it and two hold it (R2) | `get_up`: up at once with the player near, hindered by one hand, held by two; a hit of `protect_from_ns` interrupts it, it covers, and goes on |
  | A hand that holds, and a drag (FR-50) | A hold that keeps the body in place is hindrance (R2's slowed clip); one that moves the pelvis faster than `drag_mps` for `drag_s`, or pulls with `getup.hold_force_n`, is a drag: the attempt is given up (decision 18), it lies and may struggle | `get_up` waits while it is dragged and begins once it is free |
  | `give_hand`, and the guard against a hand near the face | A hand within 30 cm of the face for 0.3 s is guarded (C36); a fast hand is a threat (N5) | Under `give_hand` a slow open hand within reach is the one it reaches for, even near the face; a fist or a fast hand is still guarded: protection comes before a command |
  | Held by two hands, lifted or thrown (FR-47) | A holding hand is a hold, not a threat: the body answers the hold (decision 19) and its free hand goes to the holder's wrist (R5); a hand that strikes is a hit; thrown and falling, the fall's own protection (R3), never the guard | No command is taken while it is off its feet or held up (refused: held) |
  | A seated body that the player comes up to (FR-53) | What it sees decides: from behind, outside `perception.view_half_angle_deg`, nothing; from the front, the guard as standing; a head pressed to the table is a hold: the hands push on the table and it struggles | `stand_up` (M4b) is refused while the head is held |
  | Hit while in the air | Falling comes first: no guard and no cover until it lies; then the struck place is covered | - |
  | Hit again and again under a command | Each hit of `protect_from_ns` interrupts it; after `command_tries` the command is given up and said | `stop` ends it |
  | Doubled over at the groin or the solar plexus, and a hand near the face | The hand nearer the face goes to it, the other stays at the struck place; the latest pain keeps its hand for `protect_hold_s` | - |
  | Struggling, and a hit while dragged | Protection first for `protect_hold_s`; then the struggle may be drawn again | - |
  | Free of a drag, and the player near (FR-50) | Covered while the player is near and it is afraid; up once the player has stepped away | `get_up`: up at once |
  | The offered hand taken and pulled, and R2's hold (a hold slows the clip by its force, whatever its way, decisions 14 and 31) | - | Under `give_hand` a pull along the clip's way does not slow the clip; it still takes the world's pull away in proportion, as every contact does, so the player's hand does what the world did (decision 47) |
  | `jump` (M4b) while held, pressed, lying or within reach of furniture | Refused, with its reason | - |

- **FR-18 in every new phase (C26).** The protective pose, the abandoned rise, the struggle and the offered hand each get a hit, a push
  and a hold, as the get-up's phases have (`getup_phase_*`).
- **Scenarios:** `protect_near_lying` (a viewer stands 60 cm from a body that lies: no attempt in 10 s; the viewer leaves: standing in
  C21's time); `protect_near_rising_sit`, `_knees`, `_rise` (the viewer comes near as it sits up, kneels, rises: the attempt given up within
  0.5 s, the head under C16's limit); `protect_hit_lying_head`, `_trunk`, `_groin`, `_legs` and `protect_hit_rising_*` (C34);
  `drag_lying_ankles_struggles` and `drag_lying_wrists_struggles` on three seeds, `drag_rising_wrists_falls`, `escape_then_waits` (free with
  the viewer near: covered; the viewer gone: up) (C35); `command_get_up_near`, `command_get_up_held` (one hand slows it, R2's figures),
  `command_give_hand_lying` (the hand within 10 cm of the viewer's open hand within 1.5 s), `command_refused_held` (C39); a `tune_live_*`
  for each switch. The stand gains a viewer (`-Near <cm>`: one that stands by every fallen body for a time and goes) and drags
  (`-Drag 2`: two hands that drag it 2 m by the ankles or the wrists, each drag run again with the struggle off to count the grips that
  slip by themselves), on three seeds. [As built: the stand has `-Near` and `-CommandAtS`, not `-Drag`; the drags are
  `drag_lying_*_struggles` and `drag_lying_*_still`, measured on twenty seeds; `drag_rising_wrists_falls` and `escape_then_waits`
  were not made (R2's `getup_drag_*` drag a rising body); `tune_live_protect` and `tune_live_stay_down` are the live switches'
  scenarios.]
- **Done when:** C33 to C35 and C39 for its commands, on three seeds where a draw is made; the push matrix, the knockdowns and the stand
  as section 7 says (with the switches at 0 every hash; with them on, the scenarios with a viewer, a drag or a command move, and so do
  those with a hit at or above `protect_from_ns` while getting up: `getup_hit_strong`, the `getup_phase_*_hit` and the stand's trials with
  a blow, each named in the part's report); the owner's look on videos and in the headset at M4's gate.
- **Depends on:** R2 (the get-up it gives up and takes up again), R3 (the fall it hands over to), N5's perception (exists), N6's hand
  target (exists). Not on R4: the choice needs no soft body; its poses' strengths are tuned again with R4's new tables (decision 4).

### The living body, L1 to L8

The plan after the owner's review of 29 November 2026 (parts A to H in that conversation). Its goal is the project's: a body that
looks and moves as a living person and can be interacted with at every moment. Each part is one thing the owner asked to see, and
the order is meant to build nothing twice; the tables are cheap and are run again after every part (found by the reading of 29
November: L3 and L7 raise arms on the step counts L2 has just set, and L1, L4, L5 and L6 each move the stand). The designs below are proposals until each part's own plan, as
for every part; what the owner said is not. A part's "**Today.**" is the body of 29 November 2026, when the part was planned. (Later: the functions it names now live in the
behaviours and parts of decisions 546 and 583; their old names survive as trace scopes.)

| Part | What the owner will see | Criteria | Depends on | Size |
| --- | --- | --- | --- | --- |
| L1 | A body that lies breathes | C51 | - | **Done on 29 November:** on (decision 110), on the chest by a pose of its own (decision 111); since 7 December 2026 the breath deeper just after the fall, a body on its front turning its face to a side and letting its shins down (decisions 447 to 449, on by 455) |
| L2 | A push into the chest is stepped off, the other foot follows, the body stays where it went and gathers its stance after any stumble; no dance of the legs | C45, C46; C8 to C10 | - | **Built and on since 29 November (night):** the owner's yes on the films of the chest and the face (decision 113), switched on under the owner's delegation (decision 114), baseline `l2_legs`; eight films waited for the owner's look, answered on 30 November (decisions 115 to 127); the delays (step 8) tried and left at 0, with a film of their own; since 7 December 2026 the knee that gives also folds (decision 441, on by 455) |
| L3 | The hand of the blow's side takes hold of the struck place and its palm lies on it for 2 to 3 s: the face, the back of the head, the belly, the groin; the same on the floor; the face held after a knockdown | C41 to C44 | L2's baseline | Medium; it builds the placement of an arm that L5 and L7 use, and its floor step carries L4's half on the floor. **Begun on 29 November (night), nothing on:** the palm on a surface built behind `behaviour.palm_hold` for the head, the back of the head, the belly and the groin of a body that stays up; six films wait for the owner; it needs flat hands, a change of the body that is the owner's to decide; the floor and the knockdown not yet. **Done: on since 30 November** (decision 170: `palm_hold`, `palm_hold_behind`, `cover_palms`, `cover_head_palms`, `knockdown_face` at 1) |
| L4 | A struck part moves with the blow while the body lies, covers itself or gets up | C47 | L3's covers and its kicks at a lying body. Built in two halves (the owner's choice of 29 November, afternoon): on the floor inside L3's floor step, while getting up with L6 | Small. **Done:** on the floor `reactions.lying_flinch` left at 0 (decision 142: the palm held by contact instead, L3; deleted with its code, decision 584); while getting up on, `getup.hit_frees_part` 1 (decision 190) |
| L5 | Falling forward or to a side, the body lands on both hands, turned to the floor | C48, bounded by C14 to C17 | L2 (when balance is lost), L3 (the placement) | Large. **On since 30 November (night), under the delegation (decision 174):** decision 143's trials with the falls backward and the knockdown left as they are; C15 to C17 within, C14 100% by hand and 71% by blows; to a side the second hand comes with the trunk, not before it; the tabletop and a body over it not done. **Taken by the owner on 1 December (decision 183)**, the body that braces on a wall too (184: its quick arm swing in the recovery to go); a hand aimed at the tabletop or the wall on (191); since 7 December 2026 the forward catch's reach 0.65, the elbows bent 107 to 114 degrees at the touch (decision 439, on by 455) |
| L6 | A get-up begins without a jerk | C49, bounded by R2's gate | - (the jerk after a leg's cover is the roll's start, taken here); it carries L4's half while getting up, which changes the same get-up | Medium. **On since 30 November (night), under the delegation (decisions 175, 177):** the gathering over 1.2 s, and no roll for a body within 30 degrees of its back or front; the jerk about halved; the roll's own pose and L4's half while getting up built at 0; and on 1 December (night) an upright body on one foot at its clip's end has stood and one its carry lifts is not taken for one held up (decisions 181, 182: the stand 150 of 150, 147 at the first attempt). **Taken by the owner on 1 December (decisions 183, 186)**; open: a sway after standing by the chair, knees and a foot that move in a body only to stand, the roll's start (186, 189: the smaller roll pose not taken); L4's half while getting up on (190); FR-63's get-up from the table turned back (185: it has to lean on the tabletop with its hands) |
| L7 | A hand at the face is guarded against, and it reads as a guard | C50, C36, C11 to C13 | L3 | Medium. Both forearms before the face were on for the session that sees under the delegation (decision 176) and **turned back by the owner's no on 1 December (decision 187)**: "it reaches its fingers forward"; to be made again as a guard graded by the threat's distance: ready, raised near the chest, at about 50 cm; the forearms before the face with loose half-closed hands when the fist is near. Whether the perception goes on in the files is the owner's. **Done:** the graded guard built and on (`perception.guard_graded` 1, decision 215), in a session with `-Perception` |
| L8 | The gate: the headset, every table (the stand on three seeds), the documents | All | All | **Done:** the owner's session in the headset on 1 December (decision 193) |

**Why this order.** L1 costs a switch and shows at once. L2 changes when the body steps, and with that every table and every
baseline, so it comes before anything measured on them; what it leaves is the base of L3 to L7. L3 builds one way to lay a palm on
a body with a natural elbow, and the landing of L5 and the guard of L7 are that same placement with another target, so it is built
once. L4 can only be judged with L3's covers and with a blow that a lying body can move from, so its half on the floor is built
inside L3's floor step and shown on the same films; its half while getting up changes the get-up, as L6 does, and is built with
L6 (the owner's choice of 29 November, afternoon: the films of a body struck lying and the films of the get-up are each shown
once). The parts as they are worked: L1, L2, L3 with L4's half on the floor, L5, L6 with L4's half while getting up, L7, L8. L5
starts from the loss of balance
that L2 decides. L6 moves the stand; L7, switched on in the files with the gaze and the anticipation, moves every scenario with a
hand near the face and, through fear, the stands with a viewer.

**What binds every part**, beside the rules of `CLAUDE.md`:

- **Behind a switch at 0 until the owner's yes** (decision 104). With the switch at 0 every hash is the baseline's. L2 alone takes
  a new baseline and new tables when it is switched on, as R4 was to (decision 4); the body before it stays as a tuning directory.
- **The gate is a film of two halves**, today's body on the left and the new one on the right, the words in the picture
  (`Tools\film-pair.ps1` with `-LabelA` and `-LabelB`), put on one page for the owner. Then the criterion's figures, then the
  switch, the baseline and the commit.
- **It can be interacted with at every moment** (FR-18). Every new phase gets a hit, a push and a hold as scenarios of the suite
  (C26): the hand at a struck place, the step that follows, the landing on the hands, the gathered start, the guard. A part's
  plan first says, in a table, what a hit, a push and a grab each do in its new phase (the rule of `CLAUDE.md`: every state has to
  say it), and the scenarios hold the body to that. Found by the reading of 29 November: no hold, cover or guard answers a grab of
  its own arm today.
- **Earlier figures are not trusted blindly** (the owner, 29 November 2026: "there is no need to trust blindly the values derived
  and written down earlier"). A limit, a threshold or a tuning value written before a part is measured again on today's body before
  it judges or shapes that part, and is changed, with the reason written down, when the film says otherwise.
- **Authority 0.** All of it but the get-up's start is the muscles' work; L4 takes authority away and no part adds any.
- **Bounds for all:** no command jump over the baseline's 439 N·m (C25), 40 J from the muscles in a fall and rest within 3 s
  (C17), the stand on three seeds (C19 to C21, C27), the suite, a run that repeats to its hashes.
- **A test blow comes as a person's does**: from a side for a body on the floor, by a fist or a foot, not an impulse into the floor.
- **The owner's figures are limits; the other figures of C41 to C51 are proposals** that the part sets with the owner on its film.

**Instruments the parts share**, each made once:

| Instrument | State | Made in |
| --- | --- | --- |
| The audit's films: 20 blows by place, 16 falls and the two knockdowns by the head, the get-ups, the lying body, the covers, each with the same camera and times, so that they are the left half of every pair (55 by the script; the 57 the documents count have two more that are in no script) | `docs/recon/living/make_films.py` (the scenario files and the list go to `Saved\Recon\living`) | Exists |
| Every body's place in every frame, from a film's or a run's trace with `checkpoint_interval_s` of a frame | `docs/recon/living/measure.py`. A figure that becomes an expectation of the suite is moved into the runner's measures, read only and shown to leave the hashes | The part whose criterion it is |
| Which hand went, the palm's gap to the struck body's surface, from when to when | Not in the runner: today's gaps are to a point off the body | L3 |
| Fists and kicks at a body on the floor, from a side | Not made: the suite's blows at a lying body are impulses, thirty of them straight down into the floor (the trunk's and the groin's covers among them) | L3, its first step, made once for L3's floor step and for both halves of L4 |
| Where the feet end, the stance at rest, the steps after a kick | From the trace | L2 |
| A struck part's travel by state | From the trace | L4 |
| Both hands first, the elbows at the touch, the chest's turn | `control.fall` has every touch; the angles from the trace | L5 |
| The fastest hand and foot in a get-up's first second | From the trace | L6 |

### L1. Breath on the floor

**The owner:** "It lies well, but motionless." Of the breath, small stirrings, settling after the fall and an answer to a light
touch the owner chose the breath alone, as on the film (decision 102).

**Today.** Built in the fifth window as R6's breath (`behaviour.breath`, the pose `breath` of `Config/Tuning/poses.json`, laid on the
lying pose in `USandboxBodyController::UpdatePoseTurns`: 28 breaths a minute just after a fall, settling to 15 with a time constant
of 20 s), 0 in the files (on since decision 110). A body that has fallen backward is still for 7.1 s without a break; with the breath no still stretch is left.

**What it does.** `behaviour.breath` 1 with `behaviour.breath_after_s` 1.0, as filmed. The fifth window proposed 2.5 s so that a
fall's rest stays readable: step 2 checks which of the two keeps C17's rest time what it is, and the owner is told if it is not 1.0.

**Must hold.** C17 (the breath must not be read as unrest: with no delay `fall_catch_forward` failed its rest); R2's gate on three
seeds, with the pressed and the held stands (a get-up now starts from a body that breathes, and the matcher reads how it lies);
C25; the covers and the offered hand, over whose poses the breath is laid.

**Risks.** The breath moving the body while a get-up looks at how it lies; a rest that is no longer found by the speed thresholds.
Read first: `docs/pitfalls.md`, falls and the get-up; measuring, runs and tests.

**Steps.** 0, with the part's first run of the engine (decision 108): the films of the audit's rows that were closed without the
owner's look, as one set, about ten, one question each, natural or not: a fall onto the table and onto the chair, a fall at a
wall, an awkward lie, two blows one after the other, and again the two films the owner did not speak of (the face from the front
at 20 N·s, the thigh from behind). What the owner calls unnatural is placed in the plan before L5; the rest is closed by the
owner's word. 1, a baseline. 2, the switch, the suite, the scorecard and the stand on three seeds; every scenario with a lying body
moves, and the report names them. 3, the commit. **Done when** C51 is met and the bounds hold: the owner's yes is the film of 29
November.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). `behaviour.breath_after_s` 1.0, the film's, was never measured: 0 and 2.5 were, and the files hold
0; step 2 measures 1.0 and 2.5 and takes the one that keeps the bounds. The delay counts from the body coming to lie, at rest or
not. The film's scenario has no get-up, and the breath goes on under a cover, where the spine is driven with 200 N·m/rad for the
lying body's 40: both are filmed before the switch. At 0 and at 2.5 the cost fell on the pressed and the held stands (three more
held bodies stay down).

**Step 0, done on 29 November (decision 109; `docs/testing.md`, "L1, step 0").** Twelve films, one question each. The falls at
the table, the chair and a wall and both awkward lies are natural to the owner as they are. What is not is placed under L2 (the
legs at a wall, a blow that follows another, the knee that gives), L3 (pain shown after a hard fall or a knock), L5 (the hands
on the tabletop) and L6 (the empty pause before a get-up, the get-up at the chair), each as a dated note at the part's end.

**Steps 1 to 3, done on 29 November: the breath is on (decision 110; `docs/testing.md`, "L1: the breath of a lying body switched
on"; baseline `l1_breath`).** `behaviour.breath` 1 with `behaviour.breath_after_s` 2.5, not the film's 1.0: at 1.0 the breath
comes in before the usual get-up begins and costs four first attempts on the stand, C19 and two scenarios of the suite; at 2.5
the suite (235 of 236 with five scenarios of a body that lies and breathes, struck, pushed and held), the stand (150 of 150, 142
at the first attempt), C17, C19 and C25 are as without it, and the breath shows on a body that stays down. The owner's yes on
two films of two halves: the get-up out of a body that breathes ("the right half looks more alive; the get-up is no worse")
and the breath under a cover ("the breath looks natural"). Its cost: held by one hand, 293 of 300 bodies end standing on six
seeds for 298.

**Step 4, done on 29 November: the breath of a body on its chest is on (decision 111; `docs/testing.md`, "L1: the breath of a
body on its chest"; baseline `l1_front`).** A body whose front looks at the floor breathes by `poses.breath_front`, the chest bent
forward, which raises the middle of the back between the pelvis and the chest that the floor holds (0.8 cm, the shoulders 1.9 cm,
the head on the floor); the pose is chosen by how the body lies (`behaviour.breath_front` 1; none of it while the trunk's front
looks less than 20 degrees below level, all from 45), so on its back and on a side the body breathes as before, every hash the
same. The owner on two films of two halves: flat on its chest "now it shows and looks natural", half on a side "yes". The
bounds as with the breath alone. **Left open, not put to the owner** (later: `behaviour.breath_sit` on, decision 217): a body that sits slumped against a chair shows almost no
breath with either pose (still 6.2 s; its front is level and the back's arch moves nothing of it): to be shown with the next
films of a body at furniture (L3's of the floor, or L5's). **L1 is done.** What the step started from:

*The breath of a body on its chest, as planned before it was built* (the owner on a third film, 29 November: "better that the breath be more
visible"; the owner's choice: a step of its own right after the switch, with its own film and its own yes). On its chest the
body's parts travel 0.5 cm or less with a breath and it is still for 1.3 to 1.8 s between breaths (C51 asks 1.0 s): the breath
is the shoulders' rise and the back's arch, and the body lies on both. Tuning alone does not give it: of 27 poses the best raise
the back of a body that lies half on its side and nod its head 2 to 5 cm, and none moves a body that lies flat; with the lying
spine as strong as under a cover the flat body's back rises 0.5 cm and the other body slides over the floor. A body flat on its
chest has its chest held down by its weight (about 70 N·m at the joint under it; a breath asks 7 of a lying spine). So: a pose
of the breath chosen by how the body lies, the middle of the back rising for a body on its chest, with what drives it bounded
so that the body neither slides nor loses its rest; behind a switch of its own at 0; `breath_lying_front` holds the chest to
today's 1.79 s by a limit of 2.0 until then. Must hold: what the switch held (C17, C19, C25, R2's gate with the pressed and the
held stands), and a body on its back as the owner accepted it.

### L2. The legs: the step and the stance

**The owner:** after 30 N·s into the chest "a quick step back, as if trying to keep its balance"; after 80 N·s "a step back: after
such a push the body would rather step back than try to return to where it was" (the owner named the right foot); of the trial of
the step at 30 N·s, "almost, but instead of restoring the position it had before the blow, the right foot too can make a half-step
back after the left"; a half-step forward after a push between the shoulder
blades; a half-step back with the struck leg after a blow to the thigh from the front. After a kick under the knee: "the legs are
left apart; let it restore its stance with its feet". A sweep from a side: a leg that jerks up and down; from behind: the other knee
that gives. A kick at the shin: "a dance of the legs, and the legs apart at the end". Decisions 96 and 97.

**Today.** 30 N·s into the chest: no step, the body leans and returns (seven directions of eight in the push matrix; the push
straight back is stepped off when struck at 2 s and not at 3 s, the film's time: it stands on a threshold). 80 N·s: three steps of
47, 9 and 45 cm, the third the regrouping step back to its place, so the body ends 6 cm from where it stood although its chest went
32 cm. A foot lifts 0.033 s after a blow and a target changes after 0.011 s (C9, C10). After a kick
under the knee the feet end 38 cm apart and 37 fore and aft, and no regrouping step comes, because one is armed only by a
stagger or a get-up; after a kick at the shin nine steps in 2 s, and no stance 4 s later; in
a sweep from behind the support knee gives to 58 degrees.

**Design.**

1. **A step that is chosen, not only needed.** A blow of 30 N·s or more on the chest or the upper back asks for one step the way of
   the push even while the capture point is inside the support; the side, the small of the back and the pelvis keep today's rule
   (`IsStepNeeded`, `UpdateStep`, the step planned by `PlanStep` as a recovery step is).
2. **Which foot.** The struck leg for a blow to a thigh; otherwise the foot that carries less. The owner named the right foot
   for 80 N·s into the chest: shown on the film.
3. **The follow.** After a recovery step the other foot comes beside the stepping one at the stance's width, a half-step
   (`UpdateRegroup`), and the assist's anchors follow the body to where it went (`FollowSupport`): today the regrouping and the
   anchors' glide bring the body back.
4. **A stance after any stumble.** Regrouping is armed whenever the feet rest off the stance, whatever state the body came from.
5. **The kicks at a leg.** At most three steps after a kick it stands; the support leg holds in a sweep; the jerk found and taken
   out. A kick that fells (C30's table) is not this part's.
6. **The tables.** The push matrix judged by decision 96's table, run once (it has no seed; the stand is on three seeds; of the
   table only the step from 30 N·s into the upper trunk is the owner's own, the rest a proposal set on the films); the cells the
   owner did not name
   (the chest from a side at 30 N·s, the head) are reported and shown, not judged. The knockdowns, the stand and the grab's pulls
   are measured again on the new baseline. `grab_pull_along_wrist`, which fails on purpose, is run again at the end and keeps its
   mark if the body still falls.
7. **A person's delays, apart and last** (the owner's choice of 29 November, afternoon; decision 103). Items 1 to 6 are built and
   shown with the delays as the files have them (N4, built: `reactions.reflex_delay_s` 0, the mechanics-only window of `FeelFrame`;
   `balance.decision_s` 0.03). Then the delays are tried as a switch of their own on L2's new baseline: tuned on the matrix and the
   knockdowns, with a film of two halves and bounds of their own (the head's speed at the floor in the knockdowns, rest within 3 s,
   the stand, the suite, C25). The trial of 29 November at 0.09 and 0.15 s added no step into the chest on the matrix (the one push
   stepped off with them is stepped off without them too), brought the head to the floor at 4.4 m/s in the two falls forward and to
   a side (2.8 and 3.0 without) and left two of eight knockdowns to rest after more than 3 s (`docs/testing.md`, "The plan of the
   living body read by someone who did not write it"). They stay as they are unless the owner says yes to that film.

**Scenarios and measures.** The audit's blows (the chest at 30 and 80 N·s, between the shoulder blades, the thigh from the front,
the four kicks) become scenarios of the suite with what C45 and C46 ask; a hit, a push and a hold during the step that follows;
`stand_npc_10min` (no step may come of nothing).

**Must hold.** The knockdowns rest within 3 s; R2's gate (135 of 150 at the first attempt); C7; C25; the recordings of a person's
hands still replay to their limits (`Tools\record-replay.ps1`).

**Risks.** N4's finding of 26 November, "not met, off": with the delay a body that is not corrected for 0.09 s falls where it stood
before; the stagger's torque from the world (287 N·m on the scorecard of 29 November; C1's row has the earlier 328) is what holds it
meanwhile. A chosen step that itself tips the body. A
follow that walks the body across the room: one follow a recovery step. Every expectation of the suite that names a step count.
Read first: muscles, poses and the standing body; the solver; measuring, runs and tests.

**Steps.** 0, the part's plan and a baseline. 1, the measures (where the feet end, the stance at rest) and the scenarios. 2, the
chosen step and its foot. 3, the follow and the anchors. 4, the stance after any stumble. 5, the kicks. 6, the tables (the stand
on three seeds) and the films for the owner: the chest at 30 and at 80 N·s, the back, the thigh, the four kicks. 7, on the owner's yes: the
switches on, the new baseline and tables, the suite's expectations, the commit. 8, the delays as a switch of their own on that
baseline: tuned, their bounds measured, a film of two halves for the owner; on only by the owner's yes, with a baseline and a
commit of their own.

**Done when** the owner says yes to the films, C45 holds and C46 on the films' scenarios. The delays are passed, or left as they
are, by their own film.

**As built (29 November 2026, evening and night; decisions 112 to 114; `docs/testing.md`, "L2: the legs, the step and the
stance" and "L2 switched on").** Items 1 to 6 are on in the files, switched on under the owner's delegation with five films
answered and eight waiting for the owner's look (`docs/recon/window6_plan.md`; later answered on 30 November, decisions 115 to 127). *The chosen step* is a rule of its own beside the
needed one: asked for by one contact's sum (25 N·s on the trunk above its middle, 17 on the face from the front), begun 0.055 s
after the blow so that a needed step comes first, the weight shifted for 0.05 s, the foot off the floor at 0.11 s, planned by
`PlanStep` with a least move, never across the other foot. *Which foot:* the right, straight ahead or back (the owner's word);
the struck leg only below the knee (a struck thigh that stepped first took seven steps: the other foot steps and the struck leg
follows). *The follow* is a regrouping step asked for in the same stagger by the foot that did not step, aimed where the first
foot stands in every tick; the anchors then glide to where the feet are. *The stance after any stumble:* a regrouping step is
allowed after any flinch, gives way to a needed step, and is not asked of a body that a wall, a table or a push holds; the
wall's film stands. *The kicks:* two steps after the shin and after the kick under the knee; the sweep from a side is as it
was (the foot that hangs for half a second is the far one; stepped at once it cost a command jump of 583 N·m), and the support
knee in the sweep from behind still bends to 55 degrees. *The knee* (FR-64, decision 112): the struck leg's hip and knee are
weak for a time that grows with the blow, and 70 N·s there fells the body by a rule, as the head's 35 does (by its weight alone
it did not fall). *The tables:* the matrix 160 of 160 with its row of 30 N·s judged by decision 96's table, now the tool's default (the row of 80
N·s by outcome as before; eleven pushes into the back of a thigh fall by the knee's rule, which reaches the thigh's middle). **Left to the soft legs by
the owner's choice (decision 113):** a body that goes with the push and catches its balance with its feet; today's legs stop
the pelvis 8 cm after 40 N·s, and freed they take chains of steps. **Item 7, the delays,** tried on this baseline and left at 0 (`docs/testing.md`, "L2, step 8"): with a reflex after 0.09 s and a decision after 0.15 s the foot lifts 0.18 s after the blow, but the chosen step is lost to the needed one, the kicks at the legs are no longer stepped off and one knockdown of eight comes to rest after 3.22 s, with L2 off as well; the owner's "at once is better" stands until the owner looks at the film.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). `PlanStep` aims a step at where the capture point lands and `UpdateStep` steps only in a stagger:
the chosen step needs a rule of its own, not `PlanStep` as it is. "The foot that carries less" is already the last tie of the first
step's choice; a rule for the struck leg is new. The regrouping stops at `balance.regroup_tolerance_cm` 8, looser than C46's 4 and
5 cm. The follow and the anchors lean on the world's assist while "authority 0" binds every part: the assist's share by state is
held to the baseline's (C1). Arms raised by L3 and L7 change step counts (the first hand to the face took a blow's 4 steps to 7,
the hands at the belly 6 to 9), so C45 and C46 are measured again after those parts.

**Found by the owner's look at L1's films (29 November, decision 109), for this part's plan** (`docs/testing.md`, "L1, step 0";
FR-64). Three things the owner called unnatural are the legs'. *The wall:* pushed sideways into a wall 75 cm away with 200 N·s the
body leans on it and stands, and 1.5 s later the regrouping step is asked for with the wall against its side: seven steps in 2.4 s,
a fall, and 95 J from the muscles (the limit of a fall is 40); "the legs slid apart, the balance was lost and it fell". A stance
gathered beside a thing that holds the body is a case of item 4 (`l1_wall_side`, the film's scenario, becomes one of L2's). *Two
blows:* after 30 N·s into the chest "a step back with one foot", and after a second 0.4 s later "it may fall; better decided by
the blow's strength": today no step after the first and two after the second (`l1_two_chest`); after 20 N·s into the face "a
half-step back can be made". Both are proposals for decision 96's table, set on L2's films. *The knee:* "struck hard right under
the knee a living person's leg can buckle, and one can lose one's balance and fall; struck lightly it can buckle too, with a slight
loss of balance and no fall"; today 40 N·s into the thigh from behind bends the knee 7 degrees and no step comes. The knee that
gives, and the fall from a hard blow under it, are item 5's now (the plan's placement, for the owner to correct: decision 106 had
put every kick that fells after L8; C30's other kicks and the sweep table stay there).

### L3. The hands at the struck place

**The owner:** after a blow to the jaw from the right "it raises its left hand, which looks unnatural; it would be more natural if
it took hold of the struck place with its right palm for 2 to 3 seconds"; the back of the head: "no reaction; it would be more
natural if it took hold of the back of its head with a palm". The belly and the groin: "it turns its elbows out and pushes them
forward away from its body; it should simply bend over and take hold of the belly with its palms". On the floor: "the hands are in
the area of the blow but do not touch the place"; the head's cover: "both hands behind the head looks odd, as if doing sit-ups;
in life a person does much the same, but brings the elbows as close together as possible". After a knockdown: "take hold of the face with the palms and keep them there".
Decisions 98 and 99.

**Today.** `UpdateFaceHold` chooses the hand `behaviour.face_hold_delay_s` (0.15 s) after the hit, by which shoulder is nearer a
point `behaviour.face_hold_reach_cm` (8.6 cm) from the head's middle on the blow's side; by then the head has swung 15 cm away from the
blow and the far shoulder is the nearer. It leaves out a blow from behind. `UpdateBellyHold` aims the hands
`behaviour.belly_hold_out_cm` (4 cm) out from the place and `behaviour.belly_hold_spread_cm` (6.8 cm) either side. The covers on the
floor are whole poses (`StartCover`), so the hands are where the pose has them. Every arm is placed by its wrist
(`USandboxBodyController::PlaceArm`, `FSandboxLimbTarget`).

**Design.**

1. **A palm on a surface.** One placement for every hold: the target is a point on the struck body's surface (the nearest point of
   its shape to where the blow landed, read only), the palm's middle is laid on it facing it, the fingers flat, the elbow below and
   behind its wrist by the trunk, and the arm soft enough to rest there (20 N at most). Settled by the reading of 29 November: the
   hands and the forearms do collide with the head, the trunk, the pelvis and the thighs (no such pair is taken out in
   `Specs/physics/npc_body.json`), so the palm rests by contact.
2. **A palm on its own body is not a hit.** A contact between two bodies of the character must not be felt as a blow. It is not
   today: `OnBodyHit` leaves out a contact with the character's own mesh.
3. **The side** is taken at the hit, from the blow's way in the trunk's frame; for a blow from straight ahead or from behind,
   either hand. The back of the head is held too.
4. **Held 2 to 3 s**, in over a quarter of a second, let go slowly.
5. **The belly and the groin**, doubled over: the hold owns both arms while it lasts (the doubled-over pose bends the elbows its own
   way), the palms on the place, the elbows by the body.
6. **On the floor:** the palms placed on the struck place over the cover's pose for the trunk, the groin and a leg; for the head
   the elbows drawn as close together as they go, which is what the owner asked. Where the hands are is not the owner's word: two
   variants are filmed, the hands behind the head as today with the elbows brought together before the face, and the forearms
   before the face.
7. **After a knockdown:** a blow that fells the body by its head arms a cover of the face for when the body lies, as a strong blow
   into the belly arms the curl (decision 91); it is kept until the get-up begins.

**Scenarios and measures.** The first step makes fists and kicks at a body on the floor, from a side, in place of the impulses of
`protect_hit_lying_trunk` and `protect_hit_lying_groin` (decision 104). The audit's blows to the face, the jaw from either side, the
back of the head, the belly and the groin become scenarios of the suite; the runner tells which hand went, the palm's gap and how
long (C41 to C44). A hit, a push and a hold while the hand holds.

**Must hold.** The order of limbs: the floor and the balance first, then the head, then the struck place; a hand that carries
weight is not taken. Neither rule is in the arbiter today (`FSandboxLimbClaims` knows the script, the fall, the balance,
protection, the guard, the answer to a hold, a command and the disposition; the face hold, the belly hold and the guard all ask as
the guard, and the holds keep out of each other's way by conditions written by hand): this part adds them. C25: the holds' jumps
were put right in the fifth window by taking out the two things this part brings back (below). C45 and C46 on L2's baseline.

**Risks.** A palm that presses pushes the head it holds. An elbow whose target turns over in a frame (decision 56): the hand of
the blow's side and the hold of the back of the head were taken out for it. The back of the head out of the same shoulder's reach.
Read first: hands, the grab and blows; muscles, poses and the standing body.

**Steps.** 0, the plan and a baseline on L2's. 1, the fists and kicks at a lying body, from a side, made once for this part and
for L4; the measures. 2, the placement, on the face. 3, the side, the back of the head, the time. 4, the belly and the groin. 5,
the floor: the trunk, the groin, a leg, the head's cover, and with them L4's half on the floor (a covered part that gives to the
blow, C47 lying and covered), so that the films of a body struck lying are shown to the owner once. 6, the face after a knockdown. 7, a film of each place for the owner. 8, on the owner's yes: on, the baseline, the commit.

**Done when** the owner says yes to each place and C41 to C44 hold.

**As built so far (29 November 2026, night; `docs/testing.md`, "L3: the palm on the struck place"; nothing switched on).** Steps 0
and 2 to 4 for a body that stays up, behind `behaviour.palm_hold` and `behaviour.palm_hold_behind`: one placement for every hold
(`UpdatePalm`: the place kept on the struck body's surface, the wrist's target worked out from it, the hand turned to lie on it
by a new end aim of an arm's placement, the elbow's pole across the arm's line, the arm twice as strong while it holds, a slow
servo that stops pressing once the hand touches); the hand of the blow's side taken at the hit; the back of the head, the elbow
up and out; both palms across the belly or the groin, one above the other; a blow that doubles the body over takes the hand
from the face. *Settled against the plan's first item:* the palm does not rest by contact with today's hand, whose shape is the
template's box, 4.7 cm out of the palm; a flat hand (`Specs/physics/npc_body_palm.json`) does, and with it six scenarios of 254
fail and C25's bound is broken, so the hands are the owner's decision before this part can be switched on. **The body since 30 November 2026** (decision 129, weighing as today's hand, after row 30's rule, decision 130: the largest jump 407 N·m). *The order of limbs*
in the arbiter ("Must hold") is not yet added: the face's and the belly's holds still ask as the guard, the face held after a
knockdown and the palms over a cover as the cover. *Not built:* step 1's fists and kicks at a
lying body, the floor (step 5 with L4's half), a place hurt by the body's own fall (FR-62). *Step 6, the face after a knockdown,*
was built the same evening behind `behaviour.knockdown_face` (0): both palms on the face 0.3 s after the body lies, for 2.5 s,
the get-up waiting for it. *Of step 5, the floor,* the palms over a cover of the trunk, the groin and a leg are built behind
`behaviour.cover_palms` (0); the head's cover is filmed in two variants by tuning its pose (the elbows together with the hands behind the head, and the
forearms before the face; the pose in the files is today's until the owner chooses); the fists and kicks from a side are trials
only, and L4's half is not built. *FR-62, a head hurt by the body's own fall,* is begun behind `behaviour.fall_hurt` (0): the
trigger is right (a head that meets the world at 1.4 m/s or more) and the hold it arms, the knockdown's, does not answer the
owner's falls at a wall, where the hands cannot come to the face. (Later: all on, `palm_hold`, `palm_hold_behind`, `knockdown_face`,
`cover_palms`, `cover_head_palms` by decision 170 and `fall_hurt` by 172; the palms a limb user of their own above the cover and the
guard, decision 140.)

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). The hand of the blow's side and the hold of the back of the head are two of the four things taken
out in the night of 29 November against an arm's target that turned 160 degrees in a frame ("The holds' jumps put right"): each is
brought back against that measure, one at a time. The elbows out and forward are the pole `PlaceArm` gives the elbow for these
holds: the elbow's rule is this part's first change. The suite's bounds on a hand's gap and on a count of holds are one-sided and
would still pass with a palm on the place: C41 to C43 need a measure of their own (today's gap is from the hand's body to the point
it is aimed at and cannot read 0). Today's arm misses a placed target by 5.9 to 8.6 cm under its own weight (N2's measure), which a
palm that presses with 20 N at most has to live with. No hold answers a grab of its own arm today. C44's hold has no rule yet for
a command, a new hit or fear, and the body lies only 1.6 to 2.0 s before it gets up.

**Found by the owner's look at L1's films (29 November, decision 109), for this part's plan** (`docs/testing.md`, "L1, step 0";
FR-62). The place the hands take hold of is also one the world struck. After the face against a wall (the head at 1.7 m/s): "the
more natural reaction is to take hold of the face with the hands, to show pain"; after a fall backward at a wall (the head on the
wall at 1.4 m/s): "between 'fell' and 'began to get up' there is a pause; it should show that it hurts, or get up without that
pause"; of the body left sitting against the chair: "after hard falls, too, pain is worth showing; it looks down, it would be more
natural to look at who pushed it". So the floor step holds a place hurt by the body's own fall as it holds one hurt by a blow:
the controller is told of the world's contacts as of a hand's (`OnBodyHit`; `control.fall` has every touch and its speed), and
which touch is hard enough is set on the films (a proposal: the head at 1.4 m/s or more; the pelvis of a fall backward was not
named). The pause it fills is L6's to shorten where nothing is shown. The film of the body against the chair had no viewer: decision
93's watch is shown on that pose, with a viewer, among this part's films of the floor. A blow to the face followed by one to the
belly (the hand to the face, then both to the belly) the owner called natural as it is.

### L4. A struck part moves in every state

**The owner:** struck on the head while getting up, and while lying covered, "the head seems not to move; it would be more natural
if the head behaved as it does when the ragdoll stands"; of the trunk on the floor: "the body should react to the blow somehow".
Decision 101.

**Today.** While it gets up every body of the character, the head among them, is pulled to the clip by a spring from the world
(`FSandboxCarry`), and a hit takes `impulse / getup.carry_yield_ns` of the whole body's share (`TakeCarryByHit`): 15 N·s take a
quarter, and the head stays. Under a cover the muscles hold a pose with 40 to 200 N·m/rad, no more than a standing body's but for
the arms; and a lying body has no flinch at all, neither its give nor the weakening of the struck group. Thirty scenarios of the
suite strike a lying body with an impulse straight down into the floor, the trunk's and the groin's covers among them.

**Design.** A hit frees the struck body and the bodies next to it of the world's pull at once and whole, and gives it back over
`getup.hit_back_s`; the rest of the body keeps today's rule. Under a cover the struck group gives as it does in a flinch
(`reactions.flinch_weakening` for `reactions.flinch_recovery_s`). This makes the authority rule ("any contact from outside takes authority away: a hit
at once") true part by part.

**Scenarios and measures.** C47 with L3's fists and kicks: the head struck lying, covered and getting up, the trunk struck from a
side on the floor, each beside the same blow on a standing body.

**Must hold.** R2's hit (decisions 20 and 35) and the get-up's scenarios with a hit; the first attempts of the stand with hits.

**Risks.** More attempts lost to a blow: by the rule that is the blow's doing, and decision 79's 90 hits while rising say how many
(the stand has no hits). What the world held, muscles within C25 do not replace: the head's speed at the floor after a hit while
rising is a bound. Read first: falls and the get-up; the solver.

**Steps**, in two halves since the owner's choice of 29 November, afternoon (decision 105 as amended); the part keeps its number,
its criterion and its switch. On the floor: the measure lying and covered, and the cover that gives, are L3's step 5 and are
shown on L3's films of a body struck lying. While getting up: the measure and the struck part freed are a step of L6 and are shown
with L6's films, the head struck while it rises among them. Each half goes on, on the owner's yes, with the part that carries it.
**Done when** the owner has said yes to both halves and C47 holds.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). A blow of 15 N·s on the head of a rising body is over `behaviour.protect_from_head_ns` (10): the
attempt is given up to cover, the body falls from its crouch with its neck braced three times (`fall.head_stiffness`), and from
then the world's pull only fades. So "the head stays" has three causes and the freed part answers one of them: C47's blows are
chosen and read with that. `getup.hit_back_s` (0.6) gives the pull back already, and the carry already has a share body by body,
which a hold uses. A press's onset and a grip that closes are hits by the body's own sum, so the pressed and the held stands are
run with this part.

**As built so far (30 November 2026, night; `docs/testing.md`, "L4's half on the floor, begun"; nothing switched on).** The measure: a run
lists every blow with the struck body's travel in the 0.2 s after it (`control.blows`). By it a blow from a side moves a lying body
already: the trunk 0.8 of a standing body's travel, a covered head 0.9, an uncovered lying head 0.65. The cover that gives is built
behind `reactions.lying_flinch` (0; later left at 0 by decision 142 and deleted with its code, 584): a lying body's struck group weakens and its struck part gives as a standing body's does in a flinch;
the head's travel rises to 0.9 and over, and on the films the halves are hard to tell apart. The owner's words of the trunk were said of blows
straight into the floor; of the head they were said of this very blow from a side (`au_cover_head`: the uncovered lying head's 0.65), so the question is whether the half with the switch reads as a head that reacts.

### L5. The fall onto the hands

**The owner:** falling to a side, "a real body would try to soften the fall with its arms: try to turn so as to fall on its front
and on both arms"; forward: "the palms forward to the place of the fall, the elbows at about 80 to 120 degrees". Of R3's catch
beside today's body: "the falls hardly differ; I did not see even an attempt to soften the fall with the arms". Of the trial with
stiff arms: forward and to a side "better already"; to a side "better, but the body should turn a little toward the fall and soften
it with both hands"; forward "the elbows bend very unnaturally: in life one could break one's arms". The falls backward and the
fall forward from a blow are good as they are. Decision 100.

**Today.** The arms hold the fall's pose with a relaxed arm's 40 N·m/rad from the moment the pelvis has tilted 35 degrees
(`thresholds.fall_tilt_deg`; 30 since FR-67); to a side that is 0.43 s after the blow. Forward by two hands a hand touches first and the head still
meets the floor at 3.9 to 4.2 m/s. R3's catch aims the same weak arms and spares the head by the neck (`fall.head`). In the trial,
arms eight times as stiff held the trunk off the floor for 0.4 s more and added 69 to 109 J.

**Design.**

1. **From the loss of balance, not from the tilt.** A sign that a step will not save the body, before the pelvis tilts; from
   then the arms make ready while the legs still try, so that a fall that is saved costs nothing. The controller has no such sign
   today: its nearest one, the capture point beyond a step's reach, answers by stepping at once and has called lost pushes that two
   or three steps caught, and the fall's way and time are sensed only once the body is Falling. Step 1 builds the sign and
   measures it before anything rests on it.
2. **Arms that take the body.** Both hands go to where the floor will be along the way of the fall (L3's placement, the floor its
   surface; the way and the time are sensed already, `FSandboxFallSense`): strong and fast while they travel, the elbows bent 60
   to 100 degrees and turned out and back, then giving at the touch as a brake, with a person's torque (C5) as their cap, which is
   what keeps the muscles' work within 40 J.
3. **The palm** flat on the floor without the wrist forced back.
4. **The turn.** In a fall to a side and between, the chest turns toward the floor from the first moment and the far arm comes
   across. R3's turn is for another fall and is not used.
5. **The head** held off the floor by the neck, as `fall.head` does.
6. **Left alone:** the falls backward, the fall forward from a blow (the model: the forearms land, the head stays off), the
   knockdown, the fall from a crouch (`fall.crouch`).
7. **The arbiter:** the floor first. A catching arm is not taken for a cover or a hold until the trunk has landed (R3's catch came
   before R10's cover and made it late).

**Scenarios and measures.** The 16 knockdowns by blow and by hand, the scorecard's falls and R3's 96 more
(`docs/recon/r3/falls.py`): C48, C14 to C17, the muscles' work, C25. A hit, a push and a hold while the arms reach.

**Must hold.** R2's gate (the body now lies on its hands more often, and the matcher starts from that); the push matrix's falls.

**Risks.** Decision 58's finding: a shove forward by two hands throws the body nearly level and it reaches the floor 0.31 s after
it is called a fall, so everything rests on item 1. Strong arms that add energy. A turn that brings the head down. An elbow that
looks broken although it is within its range: the look decides. Read first: falls and the get-up; hands, the grab and blows; the
solver.

**Steps.** 0, the plan and a baseline. 1, the earlier moment, as a measure. 2, the arms on the fall forward by two hands, the worst
case and the one the owner called breaking. 3, the turn and the second hand, to a side. 4, between. 5, the bounds on the three sets
of falls. 6, films of the seven falls of 29 November for the owner. 7, on the owner's yes: on, with `fall.head` (0 then, on since decision 174); of R3's
switches those that nothing switched on runs through are taken out (`fall.arm_curve`, `fall.blend`, `fall.turn`, `fall.curl`);
`fall.catch`, `fall.palms` and `fall.sit` are also the code of the fall from a crouch (`fall.crouch`, on), and `fall.aim` gates
its propping arm: they stay until that code is parted from them; the six scenarios of the suite that set R3's switches
(`fall_back_r3`, `fall_catch_forward`, `fall_catch_side`, `fall_phase_catch_hit`, `_hold` and `_push`) are written anew for L5 or
go with them; the baseline, the commit. (Not done when L5 went on, decision 174: `fall.arm_curve` and `fall.turn` are L5's own;
decision 451, answer 24, names `fall.aim` and `fall.catch_back` to go at the next change of the fall's code. Later: `fall.aim` and
`fall.catch_back` deleted with their code, decision 552; `fall.curl` and `fall.sit` deleted, 585; `fall.blend` on, 586.)

**Done when** the owner says yes to the seven falls, C48 holds, and C15 and C16 are no worse than today.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). The trial the owner called better changed six values, not the arms' stiffness alone
(`docs/recon/living/make_strong.py`), and it added 69 to 109 J: that a person's torque as the cap keeps the muscles' work within
40 J is this part's to show. C48's 60 to 100 degrees holds today's 63 to 68 and not all of the 88 to 102 of the fall the owner
called better: the limit is set again on the film. The bound on the head is written three ways (C14 to C17; C15 and C16 as they
are; no worse than today, which is 50% and 63% of falls against C15's 15%): the part's plan says which. An arm that props a falling
body is part of how it comes to rest, and an arm sent to the floor is an arm taken from the cover (`docs/pitfalls.md`, falls and
the get-up): item 7's rule is measured on both. R3's 96 more falls are read by `docs/recon/r3/falls.py`; the command that makes
them is not kept there.

**Found by the owner's look at L1's films (29 November, decision 109), for this part's plan** (`docs/testing.md`, "L1, step 0";
FR-63). The falls onto the table, onto the chair and at a wall the owner called natural as they are, and they are not rebuilt.
One thing is this part's: pushed sideways into the table (200 N·s, the table 70 cm away) the body leans a thigh on its edge and
stands, and "it would be more natural if it touched the tabletop with both hands; now it is like a flexible spring that sprang
back from the sideways blow against the table". The placement of the hands therefore takes the surface the body is falling toward,
a tabletop or a wall as the floor (what the fall senses of things beside the floor is read in the code in this part's plan), and `l1_table_side` is one of this part's films beside
the seven falls. "The chair and the table should have moved under such a blow": the room of the films has them fixed
(`Specs/rooms/getup_room.json`); this part's films at furniture are made in the room whose table and chair have mass
(`Specs/rooms/movable_room.json`, 30 and 5 kg).

**As built so far (30 November 2026, night; `docs/testing.md`, "L5, step 1"; nothing acts on it).** Step 1, the earlier moment as a measure:
the capture point 60 cm or more outside the support for 0.03 s while the body flinches or staggers (`fall.sign_outside_cm`, `fall.sign_hold_s`;
`control.fall.sign`). After a blow of 200 N·s it comes 0.33 to 0.39 s before the fall is called (all 27 falls of the knockdowns and the push
matrix), and 7 of 141 runs that stood had it. After a shove by two hands it comes 0.02 to 0.04 s before the fall is called, which is 0.16 to 0.22 s
after the first touch: item 1 does not answer the plan's worst case, and step 2 has to find that time in the felt push or in the arms' speed.
*A first trial of items 2 and 5 by tuning alone* (`docs/testing.md`, "L5, a first trial by tuning alone"; seven films with the owner): R3's catch
with arms four times as stiff while they travel and their torque capped at 0.4 of today's, about a person's. The energy the stiff arms added was
the arms thrown forward, and the cap bounds it: 3 to 42 J over the scorecard's falls (20 to 40 on the seven filmed; four of the eleven falls by hand are just over the bound of 40, at 40.1 to 42.2). On the 16 knockdowns C14, C15, C16 and C17 are all within their limits for the first
time (the head strikes in 9% of the falls by hand for 55%, at 1.06 m/s for 4.16); the push matrix, the stand on three seeds (139 first attempts for
143) and C25 hold. Not in it: the turn and the second hand to a side (item 4), the flat palm (item 3), a tabletop. *Item 4 begun* behind `fall.turn_side_fall` (0; later on with L5's landing, decisions 173 and 174): a
fall to a side turns its chest to the floor by a fall forward's twist and rolls onto its front; by the pose alone the far hand still comes
after the trunk and two more heads strike, so it is not offered: its time has to come from beginning at step 1's sign. *Item 1 begun* behind `fall.ready` (0; later on, decisions 173 and 174): the fall's run begins at the sign,
the legs still stepping. In a fall to a side the near arm's early start does not bring it to the floor sooner (a hand cannot touch before
the shoulder is within an arm's length of the floor); with the turn the far hand is on the floor 0.07 s after the pelvis for 0.29 s, and
the shove forward is worse (the head at 2.7 m/s for 1.1): mixed, not offered. The sign's use is the time it buys the turn.

### L6. The get-up's start

**The owner:** each get-up is good, "but at its start it bends its arms to a right angle at chest level very abruptly, with a jerk:
it looks unnatural, as if an animation is switched on"; "it spreads its arms and legs with a jerk, as if fitting the body to the
get-up's animation"; from a side "the body seems to hold on its left arm and left leg"; after a leg's cover "a jerk as the get-up
begins, and the leg goes up strangely". Decision 101.

**Today.** The pose crosses from the lying one to the clip's first over `getup.start_blend_s` (0.3 s) while the muscles and the
world's pull come up over `getup.ease_s` (0.6 s; 1.2 since decision 175): from the back both elbows go from 39 to 88 degrees in 0.2 s, a hand travels 23 to
30 cm at up to 2.6 m/s, a target turns 30 to 47 degrees in a frame. From a side the clip is taken 0.77 s in, the pelvis 14 cm from
where the clip has it.

**Design.** The body gathers itself over about a second, part by part and in a person's order: the head and the look (it watches
the player already), then the arms to their first places, then the legs; each limb has its own crossing, no hand or foot goes
faster than 1 m/s, and the clip's clock waits while the body gathers, as it waits while the muscles come up. The start from a side
is looked at by itself.

**Must hold.** R2's gate on 150 falls: 135 at the first attempt, 10% of attempts given up at most, no pose held over 1 s (the
gathering must be a motion), 2.6 to 4.2 s from the first move to standing, C27.

**Risks.** The lesson of N7 and R2: every change to the get-up's pauses has cost the gate (`getup.start_blend_s` at 0.6 gave 141
at the first attempt, no fewer than without, but 14.1% of attempts given up for 10.7%, over C19's 10%). So the gathering is an
order of the limbs, not a slower crossing of the whole pose. Read first: falls and the get-up.

**Steps.** 0, the plan and a baseline. 1, the measure. 2, the order of the limbs and the bounded speed. 3, the start from a side,
and the roll's. 4, L4's half while getting up: a hit frees the struck part of the world's pull (its measure, C47 getting up;
decision 79's 90 hits while rising). 5, the stand on three seeds, with the pressed and the held stands. 6, films for the owner:
the three get-ups and the head struck while it rises. 7, on the owner's yes: on, the baseline, the commit.

**Done when** the owner sees no jerk, C49 holds and R2's gate is met.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). The start after a leg's cover is the roll onto the front (`UpdateRoll`, with no clip and no start
blend), whose pose lifts the upper leg: this part takes the roll's start too. A gathering of a second with the clip's clock
waiting is longer than the 0.6 s start that cost the gate above, so the gathering is measured against R2's gate from its first
step, not at the end; nothing blends limb by limb today (one share crosses the whole pose). C49's 30 to 47 degrees in a frame were
measured on 27 November, before the matcher, and are the step to the body's own pose at no strength, not the jerk. A person's hand
goes from the thigh to the shoulder in 279 ms (`docs/natural-body.md`), about 2 m/s, so C49's 1.0 m/s is set again on the film,
and a second added to today's 3.2 s is held against C21's 4.2. The body watches the player only while it lies: the watch is let go
as the get-up begins.

**As built so far (30 November 2026, night; `docs/testing.md`, "L6, step 1").** Step 1, the measure: a run lists the first second of every
get-up (`control.get_up.first_seconds`: the fastest hand and foot, a hand's travel in 0.3 s). Over 155 get-ups of the stand a hand goes 2.77 m/s
in the median and 5.25 at the 90th percentile, 33 cm in the first 0.3 s; none is under C49's proposed 1.0 m/s, which the clip's own rise
passes: the figure is set on the film and by the first 0.3 s. *Step 2, a first trial, behind `getup.start_order` (0, later on by decision 175;
`docs/testing.md`, "L6, step 2"):* the start crosses part by part, the trunk and the head, then the arms, then the legs, each by
its own share, the whole over the 0.6 s the muscles take to come up, so no get-up is longer. A hand goes 22 cm in the first 0.3 s
for 33 (the median of 155 get-ups); R2's gate holds on six seeds (300 of 300 stand, 285 at the first attempt for 284, 4 to 6% of
attempts given up for 6 to 7); pressed with 300 N 95 of 150 stand under the press, as today. **A measure was made for the jerk itself (the largest change of a hand's velocity between two frames, over the first 0.6 s and
the first 1.2 s). By it, of the get-ups that begin by a clip the first trial softens the first 0.6 s and over 1.2 s is today's (51
m/s² for 50): it moves the jerk later. A second trial, the design above as written,** the same order of the parts over 1.2 s with
the clip's clock waiting as long (`getup.ease_s` and `getup.start_order_s` 1.2), about halves it over its whole start: a hand's 28
m/s² for 50 and 1.16 m/s for 2.63, a foot's 17 for 44 and 0.75 m/s for 2.18; not from the front, where a hand still reaches 5.3
m/s inside the gathering. A get-up takes 3.8 s for 3.2 (the bound 4.2); on six seeds 300 of 300 stand, 283 first for 284, 5
to 7% given up, and one pose is held 2.98 s on seeds 1 to 3 where today has none. **And nearly half of the stand's get-ups begin
with a roll, whose start is more than twice as abrupt (a hand 123 m/s²) and which the trials hardly reach: step 3, the roll's
start, is the larger half of the jerk.**
Six films with the owner (`docs/testing.md`, "L6: the jerk as a figure"). The second trial was not ready to switch on (later on, decision 175): with it ten
scenarios of the suite fail (most are scripts timed to today's get-up) and an upper arm's target steps 139 and 167 degrees in two
get-ups that are held or struck. Not in either: the
start from a side and the roll's, a bound on a limb's speed. Found on the way: half of all attempts given up on the stand are given up at
their first tick, the pelvis beyond `getup.lost_cm` from every start the matcher may choose: bodies that fell onto the table (seven of 300 falls; six hang over the tabletop with their feet on the floor; M4's support from a thing, FR-63; not this part).

**Found by the owner's look at L1's films (29 November, decision 109), for this part's plan** (`docs/testing.md`, "L1, step 0";
FR-62, FR-63). The jerk was seen again in every get-up of the films ("the same jerk as everywhere"). Two things are new. *The
pause:* the body lies 1.5 to 2.9 s between the fall and the get-up, with nothing in it: "it should show that it hurts, or get up
without that pause". What is shown is L3's; where nothing is shown, the rest before a get-up (`getup.rest_s` 1.5) is tried
shorter, on a film of two halves and on the stand (pitfalls, falls and the get-up: a short rest sent a body up again before it
lay still, seven times). *The get-up at the chair:* sitting against the chair the body gave its first attempt up ("the body is
held up"), and the second "looks unnatural: the bottom rose first, and it somehow rose without the help of its hands; it would be
more natural to help itself with its hands". That is a clip begun 0.8 s in, by the matcher, for a body that sits: the order of the
limbs at a start that is not the clip's first frame, and hands that push on the floor or on the thing, are this part's, with the
film `l1_chair_back` as its left half. Decision 95 had accepted the get-up apart from its start on films of the open floor; the
chair is where that no longer holds.

### L7. The guard of the face

**The owner:** a hand that hovers at the face: "it does not look like guarding with the arm; rather as if the ragdoll reaches out
its hand to greet". After a fast hand to the face: "it holds its hand at a distance and does not touch the struck place".
Decision 99.

**Today.** `UpdateGuard` raises one forearm, the hand `perception.guard_reach_cm` (30 cm) from the face toward the threat; the
anticipation braces the body 0.08 s before a fast hand lands. The gaze, the anticipation and the guard are 0 in the files and on in a
session with `-Perception`.

**Design.** Both forearms before the face, the palms toward the threat and near the face, not out toward the hand; the head drawn
back and turned a little, the shoulders up; L3's placement. What lands after it is held as C41 has it. Switched on in the files,
with the gaze and the anticipation, only on the owner's yes and with C12's count of false alarms on the owner's recordings. (Later:
both forearms built, decision 176, turned back by the owner, 187, and deleted with their code, 584; the guard graded by distance on,
`perception.guard_graded` 1, 215.)

**Must hold.** C12; C36; the arbiter (a guarding arm is not taken by a hold, nor a holding arm by the guard); with the three
switches on in the files, every scenario with a hand near the face, the stands with a viewer (a threat that is seen adds fear,
C33), C45 and C46 (a raised arm changes step counts).

**Risks.** A guard that rises at a gesture. A hand placed near its own shoulder turns the elbow over. Read first: hands, the grab
and blows; muscles, poses and the standing body.

**Steps.** 0, the plan and a baseline. 1, the guard anew. 2, films of the hovering hand and the fast hand for the owner. 3, on the
owner's yes: on, in the files or for the session only as the owner says; the baseline, the commit.

**Done when** the owner says it reads as a guard, with C36 and C12.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). The film of the hovering hand is `perceive_hand_hover`, which expects no threat: the guard filmed
there is a false alarm by C12's own measure, and the part's plan says from where a hand is guarded against. The brace changes no
stiffness (every tone level is 1; decision 12), so C11 waits with the soft body and this part is the guard alone. C12 "on the
owner's recordings" replays hands that were recorded against another body. What a hit on the guarding forearms and a grab of one
do is not written anywhere yet.

### L8. The gate

The owner's session in the headset, with a page of what to try and what should happen, as for the sessions of 29 November. Every
table on the last baseline: the push matrix by decision 96, the knockdowns and the grab's pulls (they have no seed and are run
once) and the stand on three seeds. The
scorecard with C41 to C51 beside C1 to C40 (done on 7 December 2026: `Tools\natural.ps1` has a row for each of C1 to C51, those
past C26 read from its own set, the latest whole suite and the latest tables; a row whose limit is the owner's eye or a film says
`-` with what can be measured). The documents: `docs/PRD.md`'s Status, `CLAUDE.md`, the "Today" of the criteria. Then
the owner's word on what was put off (decision 103): the order written by decision 106 (the soft body, then the rest of M4, M4b
and M5) is confirmed or changed; the authority down, variation, the reactions from recorded clips and the rows of the audit marked
"no work" are asked apart.

## 9. Tests and diagnostics

What exists stays and is the base: scenarios with hashes, the suite, baselines, sweeps, the push matrix, the knockdowns, the
stand on three seeds, grab pulls, films and videos, overlays, the scorecard. Added by this plan:

| What | How |
| --- | --- |
| Authority in every run | `control.get_up.assist_force_share_*` counts it today; `control.authority` by state, by body while getting up and by direction (up, over the floor, down), mean and peak in weights (R2's step 2, 26 November 2026) |
| The led get-up on the stand | `Tools\getup-stand.ps1`, `Tools\getup-seeds.ps1` (the led get-up is the only one since 27 November); with `-PressN` and `-HoldHands` |
| The get-up's shape | C27 from `rise_trunk_deg` and `rise_feet_cm`, on the stand |
| Videos side by side | `Tools\film.ps1 -Video` of the same scenario with and without a part, same camera; the pair in one command, `Tools\film-pair.ps1` (made in R2's step 3, 26 November 2026) |
| A matcher's choice | The unit test `DictatorSandbox.Body.Motion.Matcher`; the stand's clip of every fall and C27 by clip (`Tools\getup-seeds.ps1`) |
| The overlay | Proposed, not built: a layer that draws the reference body as a wire figure beside the simulated one, and the authority's forces as arrows (the `assist` layer draws the carry's pull) |
| Performance | The suite's physics step per scenario; the led get-up's 19 controls cost 0.087 ms a frame (measured in R1's follow-up) |
| The choice in every run (R10) | `control.behaviour`: fear, and which behaviour holds each limb, frame by frame (`limbs`), the lowerings, the covers, the offers and the struggles; `control.commands`: every command with its answer; the draws with their purpose and seed |
| Protection and commands on many falls (R10) | `Tools\getup-stand.ps1 -Near <cm>` (a viewer by every fallen body for a time, then gone) and `-CommandAtS <s>` (`get_up` told), on three seeds by `Tools\getup-seeds.ps1`; the drags by scenarios on twenty seeds (`-Drag` was proposed, not built) |
| The pull table and the sweep table (built in M4's rest and R4) | `Tools\grab-pulls.ps1` with an outcome for every pull, judged as the push matrix's are, and C28's and C29's figures (its `PULL TABLE` line; judged with `-Enforce` in the check set since decision 443); `Tools\kick-table.ps1`, kicks at the shin, the calf and the knee from four sides at three speeds (C30), its outcomes laid beside the owner's table and judged by none (decision 43) |

## 10. Decisions for the owner

The decisions, 1 to 114 on 29 November 2026, are in [`docs/decisions.md`](decisions.md#the-register) since that day (the owner's
choice: the table was half of this file). It was moved whole, no row reworded, and a new decision is written there. Where a
document or a comment in the code says "`docs/active-ragdoll.md`, decision N" or "section 10", it means that register.

<!-- removed: getup.hold_chain_falloff getup.hold_sum getup.hit_overflow hit_overflow strike_punch_belly_falls -->

The owner's statement of the goal with these answers (26 November): the ragdoll is to look and move naturally, as a living
person, and it must be possible to interact with it at every moment. Both halves bind every part: a behaviour that looks right
and cannot be touched is not done, and neither is one that answers every touch and moves like a machine.

## Sources

- The project: `docs/natural-body.md`, `docs/testing.md` (the sections of 25 and 26 November), `CLAUDE.md`,
  `Source/SandboxBody` (`UpdateGetUp`, `StartGetUp`, `PushTuningToControls`, `UpdateAssistLoad`, `FSandboxClipPose`).
- The engine, read locally: `Engine/Plugins/Animation/PhysicsControl` (`PhysicsControlComponentImpl.cpp`: how a control's target
  and velocity reach the constraint), the Chaos joint solver's drives.
- Epic's Game Animation Sample on this machine: the asset and function names of `SandboxCharacter_Mover_Ragdoll`,
  `PCA_SandboxCharacter`, `CHT_GetUpMontages`, `PSS_Ragdoll`, the ragdoll and interaction clips.
- Euphoria's behaviour names: the public wrapper of GTA V's messages
  (https://nitanmarcel.github.io/shvdn-docs.github.io/class_g_t_a_1_1_natural_motion_1_1_euphoria.html).
- "Learning to Get Up", Tao et al. 2022 (https://arxiv.org/abs/2205.00307); PHC (https://github.com/ZhengyiLuo/PHC); DReCon
  (https://montreal.ubisoft.com/en/drecon-data-driven-responsive-control-of-physics-based-characters/); a report of Learning
  Agents on a Chaos ragdoll (https://www.neuralvfx.com/reinforcement-learning/learning-to-walk-with-unreal-learning-agents/).
- Recalled and not opened: Coros 2010, Zordan 2005, Liu 2010 (SAMCON), SIMBICON, DeepMimic, AMP.

<!-- removed: getup.carry getup.match getup.clip_* getup.rise balance.reach_smooth tone.daze_* balance.swing_foot_n_per_m getup_hit_strong_yields getup_push_weak_yields -->
<!-- removed: getup.hold_by_body getup.hit_by_impulse behaviour.lower_end_cm balance.ankle_side_gain -->
<!-- planned: drag_rising_wrists_falls -->
<!-- not-names: stand_up vr_check3 -->

<!-- AQ-27 (10 December 2026): the switches the owner turned back went with their code; their names stay in the record. -->
<!-- removed: fall.aim fall.reach_* fall.arm_reach_* fall.arm_yield_* fall.hand_height_cm fall.way_follow_s fall.catch_back balance.clip_stumble* run_push_back_stumbles run_stumble_* -->

<!-- AQ-27 by decision 584 (11 December 2026): twenty switches at 0 went with their code; their names stay in the record. -->
<!-- removed: life.head_level* life.arm_swing* perception.guard_both perception.guard_near_cm perception.guard_spread_cm perception.guard_up_cm perception.guard_palm_share balance.asked_step_carry balance.asked_step_stance_follow balance.pull_walk_hit_ends balance.glide_loaded_soles balance.lift_by_com balance.lift_com_inside_cm getup.over_surface balance.chosen_step_brake balance.chosen_step_hold balance.chosen_step_hold_back_s balance.ankle_as_torque balance.settle_smooth fall.catch_let_go_at_trunk fall.catch_surface fall.catch_surface_over_floor_cm reactions.lying_flinch reactions.rising_flinch balance.capture_spin_flip behaviour.palm_in_chest fall.catch_hold_fixed reactions.knockdown_head_speed_hands_only guard_both_* getup_on_table_stands getup_over_table_stands getup_one_foot_stands lying_flinch_head_side lying_flinch_not_without_switch -->

<!-- Decision 585 (11 December 2026): the fall's sit switch and the curl went with their code; their names stay in the record. -->
<!-- removed: fall.sit fall.curl fall.curl_below_s fall.curl_from_ns poses.fall_curl poses.fall_curl.* control.fall_run.curled -->
