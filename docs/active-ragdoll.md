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
  reference is given the reference at its own height.
- A share from 0 to 1 scales the springs. It rises by a behaviour's ease, falls by its own clock, goes down in proportion to a
  press or a hold from outside (a press whole at `getup.hold_force_n`; a hold body by body, its chain at once and every body whole
  at `getup.hold_rest_full_n`: R2's step 3, decisions 14 and 31), and in proportion to a hit's impulse, all of it at
  `getup.carry_yield_ns` (decision 20, R2's step 4).
- Budgets (**the owner's decision 2 of 26 November 2026**): standing, flinch, stagger and the fall: 0 (the fall's catch is
  muscles only). Lying: 0. The get-up: whatever it takes now (R1: 1.16 of body weight on average; 1.12 at R2's gate), then down part by part (R7);
  the measure is the mean and the peak of the world's force over the body's weight, as today's `assist_force_share`. Any contact
  from outside takes authority away.
- The world's old assist on an upright body (0.006 of body weight standing, an upright torque of up to 150 N·m in a stagger)
  stays until R4 replaces it with torques of the standing legs. It is the one recorded exception to the budget of 0, measured in
  every run (`assist_force_share` by state), and R4 removes it.

### Why authority and not more honest control, now

The honest ways to follow a recorded get-up are a learned policy or an optimisation of every clip on this body (section 3). Both
are parts of this plan (R7, R8), both are research, and neither is certain. Authority gives a body that moves as the recording
does, stays simulated and answers a touch, today; and it makes the dishonest part one number that later parts reduce. That is
also where both of the owner's references stand, except that they stop simulating during a get-up and this body does not.

## 6. Requirements

These add to FR-24 to FR-32 of `docs/natural-body.md`, which stay.

| ID | Requirement | Priority (proposed) | Part |
| --- | --- | --- | --- |
| FR-33 | The body is led by a whole-body reference under an explicit, capped, measured authority; from R4 on no other force acts on it from the world (until then the old assist on an upright body is the one recorded exception, section 5) | Must | R1, R4 |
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
  behaviour (decision 2: 0 for an upright, falling or lying body, which R4 reaches; the get-up's budget comes down in R7), no
  longer "0 or the part fails".
- **C19 to C21** (the get-up never holds a pose, mostly at once, in a person's time) are R1's and R2's.
- New, **C27: the get-up's shape** (the "rocket on its launcher" the owner saw). At the moment the pelvis passes 70 cm the trunk
  is within 45 degrees of upright and the farther foot within 30 cm of the pelvis over the floor. Measure: `control.get_up.rise_trunk_deg`
  and `rise_feet_cm` of every get-up, read on the stand of 150 on three seeds as the median and for each clip apart
  (`Tools\getup-seeds.ps1` prints it in R2's gate line). Limits: decisions 16 and 21. People: no figure found (the sample's side
  get-ups themselves pass 70 cm with the trunk 57 to 63 degrees over, decision 38). Before R1 70 degrees and 37 cm in the median of 150, with R1 60 and 25 (65 of 149
  within both); met at R2's gate, 22 degrees and 28 cm in the median and by clip (decision 52; the figures in
  [`docs/testing.md`, "R2's gate with everything on"](testing.md#r2s-gate-with-everything-on-27-november)).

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

**The order from 29 November 2026 (decision 105).** Items 1 to 4 and 6 below are done. Next comes **the living body, L1 to L8**
([its plan](#the-living-body-l1-to-l8)), placed by the owner before item 5: the body is made to read as a living one on film, part
by part, each part passed by the owner's look. Then, by the owner's choice of 29 November (afternoon), written as the order to
confirm or change after L8's session in the headset (decision 106): what is left of item 7, the soft body (R4: first the arms and
the neck, with the yanked arm's answer, C28; then the legs, with the pull along, C29, the kick at a leg that fells and the sweep
table, C30, and the new tables); then item 5 (the rest of M4 and its one gate in the headset, where the grab's verbs are judged on
the soft body); then item 9 (M4b) and item 11 (M5). R7 (the authority down) and R9's variation are a question of their own for the
owner after L8. Of items 8 and 10 only what the living body neither took nor dropped is left; [the table below](#the-owners-review-of-29-november-2026-and-where-the-open-parts-went)
says where each open piece went. The items keep their numbers, which other documents cite.

Done before the list: **the player's movement in VR** (FR-42, decisions 24 to 28; built on 26 November 2026, the player's side
only; the owner's look in the headset is to come) and **stage 1 of the faster checks** (`docs/fast-checks.md`, its decisions 9 and
10; 27 November). Of stage 2, SP-6 and SP-4 were built on 28 November (its decisions 12 and 13); its rest comes after the audit, if
the owner wants it (decision 54 put R3 before it).

1. **R2**, the get-up from however the body lies. **Done on 27 November 2026, its gate met on three seeds** (decision 52; R2 below).
2. **R3**, the fall as the references drive it: built behind switches at 0 on 27 to 28 November, not switched on (decision 58, "not
   yet"; `fall.blend` 0, decision 37). Then **R10**, behaviours, protection and commands (decision 40): built to its gate on 28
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
   confirmed under the owner's delegation; `mesh_fit` stays 0); waits for the owner's session in the headset.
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
   until R4. Left of item 5: on the desktop the slap key, the punch's wind-up, the push key and walking (the grab and what moving while
   holding does are there: `play.ps1 -Demo -Grab`), part 4's things in the hand, part 6 in the headset. **Since 29 November 2026 it
   comes after the living body (decision 105) and, by the order written for after L8, after the soft body (decision 106), with
   one gate in the headset.**
6. **The toes, yes or no** (N8 D, decision 8), so that R4's new tables are measured on the asset that stays. **Decided on 29
   November (night) under the owner's delegation: no** (decision 88); the ankle's range goes to R4.
7. **R4**, the soft upright body, with a new baseline and new tables (the pull table and the sweep table among them, decision 40);
   **R8**, the learned controller, as a spike beside it. **Begun on 29 November (night, `docs/recon/window5_plan.md`):** step 1, the
   fall decided by a pose (decision 11), on; C28's lead of the arm measured (`grab_lead`, the pull table's line: 0.117 s); a person's
   neck, wrist and caps by the joints' scales measured and not taken (worse get-ups and rests without the weight's feed-forward); step
   2, a person's relaxed tone while upright only (`tone.upright_only`), built and measured: the neck alone shows nowhere and moves figures
   both ways, the arms cost the falls' head (C16); kept at 0. **Since 29 November 2026:** its delays went to L2, and its new push
   table is the owner's of decision 96; the soft springs, the weight's feed-forward, the tone and the assist as leg torques are put
   off (decision 103), R8 with them. **After L8 they are the first thing (decision 106, to confirm after L8's session):** the arms
   and the neck, then the legs.
8. **R5, R6 and R7** (decisions 3 and 10): reactions from recorded people, life on the floor, authority down; R5's and R6's
   behaviours within R10's choice (decision 40). Brought forward on 29 November (night) while R4's soft body waits for the weight's
   feed-forward: R5's hand to the face after a moderate blow (C37, decision 89, on), both hands to a struck belly (C38, decision 90,
   on) and the curl after a strong blow there (decision 91, on); the two holds' jumps of C25 put right after them (439 N*m again); a
   look at who struck (decision 92, on: the player's head in a session); R6's fallen body that watches the player (decision 93, on); R6's
   breath (C18, built at 0 for the owner's look, with a delay after the body comes to lie, `behaviour.breath_after_s`). **Since 29
   November 2026:** the holds, the guard and the breath went to L3, L7 and L1; the reactions from recorded clips, the settling and
   the stirring are dropped until the owner asks (decisions 95 and 102); R7 is put off (decision 103).
9. **M4b**, the NPC's own actions (walk to a chair and sit, right a chair, get out from under the table), on the soft body and
   led within the budgets R7 leaves (decision 10); it begins with the seated body of FR-53 and takes the commands that are actions
   (FR-52; decision 40). (Since 29 November 2026, decision 106: after the soft body and the rest of M4; whether R7 comes before it
   is asked after L8's session.)
10. **R9**, variation by physics and the gate (its seeds came forward to R10, decision 40). **Since 29 November 2026:** the gate's
    tables are L8's (of them only the stand has a seed while variation is put off); variation is put off (decision 103).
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
| N6, the fall with an aim | The hand target built; the reach kept off by the owner | R3, which replaces the reach once it is switched on (`fall.aim` stays at 0 until the owner's word) |
| N7, life on the floor and the get-up | About 25 variants of the clip-following get-up, none taken | The get-up: R1 and R2 (both done); the authority down: R7; life on the floor: R6. Its question on clips the sample lacks goes to R2 and R6 |
| N8 A, the head; the wrist | The head is the default body; the wrist no-go | Closed; the wrist's asset went in R2's step 0 |
| N8 B, fingers | Built behind `poses.fingers.weight` 0 | Shown in R2 and on since 27 November (decision 53); `splayed` in a fall shown with R3 |
| N8 C, the skin | Looked at: not needed now | M5 |
| N8 D, toes | No-go on 25 November, put off | Decided yes or no before R4 (item 6 above): no, 29 November (decision 88) |
| N9, variation | Not begun | R9: variation from physics, no added noise; C22 to C24 stay as measures. (Decided on 27 November, decision 40: its seed and its streams, items 1 and 2, to R10, for the chances of FR-50) |

### The owner's review of 29 November 2026 and where the open parts went

On 29 November 2026 the owner asked what a natural body is, had the body audited against that list (71 rows: 24 met, 22 in part,
18 not, 4 built and off, 3 with no measure), then looked at 57 films of it and at five trials made by tuning alone, and said of
each what reads as a living body ([the figures](testing.md#the-audit-against-a-fuller-list-of-criteria-and-the-owners-review-29-november-midday);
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
| R3: the catch, the arms' tone on the time to impact, the palms (variant A); the blend of the sample's reaching poses (B); `fall.aim` | Shown: no softening that the eye sees. A trial with strong arms: the right direction to a side, "breaking" elbows forward | **L5** builds the landing anew. R3's switches stay at 0; when L5 is switched on, with the owner's word, those that nothing switched on runs through are taken out, as R2's step 0 took the dead ones out (not all are dead: the catch, the palms and the sit are also the code of the fall from a crouch, which is on; L5, step 7) |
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
| R3 | The fall as the references drive it. **Built behind switches at 0; not switched on** (decision 58) | The hand target (exists) |
| R4 | The soft upright body: feed-forward weight, a person's springs, tone, reflex delays, the assist as leg torques; a new baseline and new tables | - |
| R5 | Reactions from recorded people: the shoved, tackled and taken-down clips as targets after a hit, the hand to the struck place | R2's matcher, R4 |
| R6 | Life on the floor: breath, settling, stirring, struggling when held | R2 |
| R7 | Authority down: clips made feasible on this body offline, forces through the standing legs instead of the world | R1, R2 |
| R8 | A learned controller: a spike that measures what Chaos can train, then go or no-go | R4 |
| R9 | Variation by physics, and the gate: every table on three seeds, the headset session | All |
| R10 | **Since the owner's decision 40 of 27 November 2026, after R3:** behaviours, protection and commands: the choice by priority (FR-40), the player told to the body, staying down and covered, a rise given up, a drag, the struggle by a seeded chance, the commands of a body on the floor. **Built to its gate on 28 November; on but the struggle** (decisions 67 to 74) | R2, R3, N5's perception (exists) |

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

**Results** (26 November; [`docs/testing.md`, "R1: the led get-up"](testing.md#r1-the-led-get-up-26-november-the-second-architecture-docsactive-ragdollmd-behind-getupcarry-at-0-for-the-owners-look)):
the stand of 150 on three seeds 149 standing and 139 at the first attempt (150 and 130 before); a get-up 3.2 s from the first
move with no pause but the muscles' ease (5.0 s, 2.4 of them paused, before); the world gives 1.16 of the body's weight on average,
most of it pulling limbs sideways toward a reference the planted feet and hands are not at (R2's fit and R7's rule that a limb
which carries weight is not pulled); capping what the world may lift cost get-ups. The owner on the videos
(`Saved\Films\r1_back_today`, `r1_back_led`, `r1_front_today`, `r1_front_led`): the led get-ups look natural, the ones before do
not. What it left (one hand torn off a body getting up) R2's step 3 put right; the 19 controls cost 0.087 ms of physics step
([`docs/testing.md`](testing.md#what-the-led-get-ups-19-controls-cost-in-the-physics-step-26-november-the-night-r1s-follow-up)).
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
  [`docs/testing.md`](testing.md#how-long-the-body-lies-by-how-it-fell-27-november-r2s-item-values-only-not-taken)).
- **Done when** (decisions 16 and 21): C19, no pose held longer than 1.0 s and at most 10% of attempts given up; C20, 95% or more
  stand and 135 or more of 150 at the first attempt over the three seeds; C21, a median of 2.6 to 4.2 s from the first move to
  standing; C27 (section 6); one hand slows a get-up and two hold it (decision 13: one hand 20 to 60 of 150 pull free, two at most
  5); the owner's look. **Met** on seeds 1 to 3 with everything on (decision 52;
  [`docs/testing.md`, "R2's gate with everything on"](testing.md#r2s-gate-with-everything-on-27-november)). Written down as
  known: under a press of 300 N more bodies stand than before (98 of 150 against 49), and a body on the table makes its first
  attempt on the table's top (what a body on furniture should do is M4b's).

### R3. The fall as the references drive it

**Since 29 November 2026 (decision 100): not to be switched on.** The owner saw variant A beside today's body and saw no softening
by the arms; [L5](#l5-the-fall-onto-the-hands) builds the landing anew and keeps only the neck's part of this one. What follows is
the record of what was built.

**Built behind switches at 0 on 27 to 28 November 2026 (decision 54); not switched on** (decision 58, "not yet", under the owner's
delegation). The figures of every item and of the variants are in
[`docs/testing.md`, "R3"](testing.md#r3-the-fall-as-the-references-drive-it-items-a-to-f-27-to-28-november-the-night-the-owner-away-decision-54)
and ["R3's decision 58 on the body with R10"](testing.md#r3s-decision-58-on-the-body-with-r10-28-november-1024-to-1045-under-the-owners-delegation);
the videos on https://claude.ai/artifact/Qj8WVh7f3SWzgDeHuWavSZ. The design, with what was built:

- **The way and the time.** Every tick while falling: which way (the centre of mass's velocity and the pelvis's lean) and how
  long until the trunk meets something (height and speed; a sweep along the fall for a wall or furniture). Built as a measure
  (`FSandboxFallSense`, `control.fall.sense`; on, it acts on nothing by itself).
- **The pose is a blend by direction and time to impact** over the sample's nine `M_ragdoll_reach_*` clips and three flails
  (Epic's `BS_Ragdoll_Reach` and `BS_Ragdoll_Flail`), never one pose chosen at the start. Built in part: the sample's four reaching
  poses blended over the arms by the sensed way (`fall.blend` 0; kept at 0 by the owner, to be worked on, decision 37).
- **Catch fall.** Arms are placed in the trunk's frame toward where the floor will come, at low stiffness with damping, a torque
  cap, and they give way when a hand touches (their strength on a curve of the time to impact, as the sample's
  `Ragdoll_UpdatePhysicsStrengthsFromCurves`). They do not chase a point of the world. This is what N6's reach got wrong.
- **Protect the head.** The neck braced and turned away from the floor; chin to chest going backward.
- **Roll up** when there is no time to catch (a blow of 200 N·s): knees and arms in, the back rounded.
- **Sit down** going backward, **turn to a side** when there is time.
- **The fingers** (N8 B, decision 8): `splayed` with the palms to the floor, shown to the owner on this part's videos.
- N6's reach toward a point of the world (`fall.aim` and its values) is replaced by the catch fall and removed once it lands.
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
  `fall.aim` stays until the owner's word.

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
- Real tone levels for anticipation's brace (N5): today every `tone.*` level is 1, so the brace changes no stiffness (left
  until here, decision 12: on today's body the proposed `braced` levels make the forearm 3.4 times stiffer and the chest 1.3,
  and a seen punch moves the chest as far as an unseen one).
- **The fall decided by a pose** (decision 11; **built and on since 29 November, R4's step 1, `thresholds.fall_tilt_by_pose` 0.2**,
  decision 11's row): the pelvis's tilt that makes an upright body Falling
  (`thresholds.fall_tilt_deg`, 35) is measured against the stance, so a pose the body is asked for crosses it. A punch into the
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
- **Gate:** the owner's look in the headset: is it softer, does it still stand, does it read as slower than a person.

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

**Since 29 November 2026 (decision 103): put off** until the owner's word after L8's session in the headset; the world's pull in a
get-up is not something the eye sees. [L4](#l4-a-struck-part-moves-in-every-state) changes one thing of it now: a hit frees the
struck part at once.

- **Feasible clips.** For each get-up clip, an offline search on this body (the job queue, sampling in the manner of SAMCON over
  target offsets and timing) for the version that needs the least authority; the cost is the world's force. Chaos repeats, and the
  queue runs eight processes.
- **Forces through the legs.** What authority asks of the pelvis is given as torques of the legs that stand, bounded by what
  the feet can give (the centre of pressure inside the sole, friction): N2's step 5, for the get-up.
- **Contact-aware leading.** A limb that carries weight is support and is not pulled; only free limbs are led.
- **Gate:** the budget the owner sets (proposed: a mean of 0.5 of body weight or less, then 0.25), with the look unchanged.

### R8. A learned controller (research)

- A spike of two days: how many simulated seconds an hour this machine gives with many bodies in one world, and whether one clip
  can be tracked by a small policy that corrects joint targets (DReCon's form), trained with the engine's Learning Agents or a
  trainer of our own on the job queue.
- Go only if the spike shows a clip tracked with less authority than R7 reaches. Python and its packages need the owner's consent.
- Known costs: every change to the body retrains; a policy cannot be read or tuned by name.

### R9. Variation by physics, and the gate

**Since 29 November 2026 (decisions 103 and 105):** the gate is [L8](#l8-the-gate); variation is put off.

N9 without added noise where physics gives the difference (breath, sway, tone); seeds only for choices among equals. Every
table on three seeds. The headset session with its questions. (Decided on 27 November, decision 40: the seed and its streams come
forward to R10, whose chances of FR-50 are choices among two answers the owner named; R9 uses them.)

### R10. Behaviours, protection and commands (placed after R3 by the owner's decision 40, 27 November 2026)

The owner's FR-48 to FR-52 of `docs/PRD.md` ask the body to choose: to lie covered while the player stands over it or to get up, to
give an attempt up when the player comes near or when it is hit or dragged, to struggle or to lie still, to obey a command. R10 is
FR-40 brought forward and made a Must, built for these behaviours and the ones they compete with.

**Built to its gate on 28 November 2026; its automatic part met** (C33, C34 and C39; C35 only with the struggle on). On in the
files: `behaviour.fear`, `stay_down`, `protect`, `commands` (decision 67), `give_hand` (71), `protect_held_leg` (73),
`command_cover_react` (74); at 0: `behaviour.struggle` (decision 72, the owner's). The steps as built: 1, the player told to the body
(a scenario's `viewer`, the session's head and capsule, a hand's grip, the head in recordings); 2, chance with a seed
(`FSandboxChance`); 3, the arbiter of limbs (`FSandboxLimbClaims`, decision 70); 4, fear; 5, staying down and lowering
(`poses.protect_head`; decisions 59 to 62); 6, the struck place covered (decision 65); 7, the struggle (decision 72); 8, the commands
`get_up`, `stop` and `give_hand` (decisions 68, 69 and 71); 9, FR-18 in every new phase (`protect_phase_*`, `offer_phase_*`,
`struggle_phase_*`); 10, the gate. What each step measured is in
[`docs/testing.md`, from "R10"](testing.md#r10-the-player-told-fear-staying-down-chance-the-head-covered-28-november-0515-to-0630-the-owner-away)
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
for every part; what the owner said is not.

| Part | What the owner will see | Criteria | Depends on | Size |
| --- | --- | --- | --- | --- |
| L1 | A body that lies breathes | C51 | - | A switch |
| L2 | A push into the chest is stepped off, the other foot follows, the body stays where it went and gathers its stance after any stumble; no dance of the legs | C45, C46; C8 to C10 | - | Large: a new baseline and the owner's push table |
| L3 | The hand of the blow's side takes hold of the struck place and its palm lies on it for 2 to 3 s: the face, the back of the head, the belly, the groin; the same on the floor; the face held after a knockdown | C41 to C44 | L2's baseline | Medium; it builds the placement of an arm that L5 and L7 use, and its floor step carries L4's half on the floor |
| L4 | A struck part moves with the blow while the body lies, covers itself or gets up | C47 | L3's covers and its kicks at a lying body. Built in two halves (the owner's choice of 29 November, afternoon): on the floor inside L3's floor step, while getting up with L6 | Small |
| L5 | Falling forward or to a side, the body lands on both hands, turned to the floor | C48, bounded by C14 to C17 | L2 (when balance is lost), L3 (the placement) | Large |
| L6 | A get-up begins without a jerk | C49, bounded by R2's gate | - (the jerk after a leg's cover is the roll's start, taken here); it carries L4's half while getting up, which changes the same get-up | Medium |
| L7 | A hand at the face is guarded against, and it reads as a guard | C50, C36, C11 to C13 | L3 | Medium |
| L8 | The gate: the headset, every table (the stand on three seeds), the documents | All | All | - |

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
of 20 s), 0 in the files. A body that has fallen backward is still for 7.1 s without a break; with the breath no still stretch is left.

**What it does.** `behaviour.breath` 1 with `behaviour.breath_after_s` 1.0, as filmed. The fifth window proposed 2.5 s so that a
fall's rest stays readable: step 2 checks which of the two keeps C17's rest time what it is, and the owner is told if it is not 1.0.

**Must hold.** C17 (the breath must not be read as unrest: with no delay `fall_catch_forward` failed its rest); R2's gate on three
seeds, with the pressed and the held stands (a get-up now starts from a body that breathes, and the matcher reads how it lies);
C25; the covers and the offered hand, over whose poses the breath is laid.

**Risks.** The breath moving the body while a get-up looks at how it lies; a rest that is no longer found by the speed thresholds.
Read first: `docs/pitfalls.md`, falls and the get-up; measuring, runs and tests.

**Steps.** 1, a baseline. 2, the switch, the suite, the scorecard and the stand on three seeds; every scenario with a lying body
moves, and the report names them. 3, the commit. **Done when** C51 is met and the bounds hold: the owner's yes is the film of 29
November.

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). `behaviour.breath_after_s` 1.0, the film's, was never measured: 0 and 2.5 were, and the files hold
0; step 2 measures 1.0 and 2.5 and takes the one that keeps the bounds. The delay counts from the body coming to lie, at rest or
not. The film's scenario has no get-up, and the breath goes on under a cover, where the spine is driven with 200 N·m/rad for the
lying body's 40: both are filmed before the switch. At 0 and at 2.5 the cost fell on the pressed and the held stands (three more
held bodies stay down).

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

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). `PlanStep` aims a step at where the capture point lands and `UpdateStep` steps only in a stagger:
the chosen step needs a rule of its own, not `PlanStep` as it is. "The foot that carries less" is already the last tie of the first
step's choice; a rule for the struck leg is new. The regrouping stops at `balance.regroup_tolerance_cm` 8, looser than C46's 4 and
5 cm. The follow and the anchors lean on the world's assist while "authority 0" binds every part: the assist's share by state is
held to the baseline's (C1). Arms raised by L3 and L7 change step counts (the first hand to the face took a blow's 4 steps to 7,
the hands at the belly 6 to 9), so C45 and C46 are measured again after those parts.

### L3. The hands at the struck place

**The owner:** after a blow to the jaw from the right "it raises its left hand, which looks unnatural; it would be more natural if
it took hold of the struck place with its right palm for 2 to 3 seconds"; the back of the head: "no reaction; it would be more
natural if it took hold of the back of its head with a palm". The belly and the groin: "it turns its elbows out and pushes them
forward away from its body; it should simply bend over and take hold of the belly with its palms". On the floor: "the hands are in
the area of the blow but do not touch the place"; the head's cover: "both hands behind the head looks odd, as if doing sit-ups;
in life a person does much the same, but brings the elbows as close together as possible". After a knockdown: "take hold of the face with the palms and keep them there".
Decisions 98 and 99.

**Today.** `UpdateFaceHold` chooses the hand `behaviour.face_hold_delay_s` (0.15 s) after the hit, by which shoulder is nearer a
point `behaviour.face_hold_reach_cm` (9 cm) from the head's middle on the blow's side; by then the head has swung 15 cm away from the
blow and the far shoulder is the nearer. It leaves out a blow from behind. `UpdateBellyHold` aims the hands
`behaviour.belly_hold_out_cm` (4 cm) out from the place and `behaviour.belly_hold_spread_cm` (7 cm) either side. The covers on the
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

**Found by the reading of 29 November (afternoon), for this part's plan** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"). The hand of the blow's side and the hold of the back of the head are two of the four things taken
out in the night of 29 November against an arm's target that turned 160 degrees in a frame ("The holds' jumps put right"): each is
brought back against that measure, one at a time. The elbows out and forward are the pole `PlaceArm` gives the elbow for these
holds: the elbow's rule is this part's first change. The suite's bounds on a hand's gap and on a count of holds are one-sided and
would still pass with a palm on the place: C41 to C43 need a measure of their own (today's gap is from the hand's body to the point
it is aimed at and cannot read 0). Today's arm misses a placed target by 5.9 to 8.6 cm under its own weight (N2's measure), which a
palm that presses with 20 N at most has to live with. No hold answers a grab of its own arm today. C44's hold has no rule yet for
a command, a new hit or fear, and the body lies only 1.6 to 2.0 s before it gets up.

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

### L5. The fall onto the hands

**The owner:** falling to a side, "a real body would try to soften the fall with its arms: try to turn so as to fall on its front
and on both arms"; forward: "the palms forward to the place of the fall, the elbows at about 80 to 120 degrees". Of R3's catch
beside today's body: "the falls hardly differ; I did not see even an attempt to soften the fall with the arms". Of the trial with
stiff arms: forward and to a side "better already"; to a side "better, but the body should turn a little toward the fall and soften
it with both hands"; forward "the elbows bend very unnaturally: in life one could break one's arms". The falls backward and the
fall forward from a blow are good as they are. Decision 100.

**Today.** The arms hold the fall's pose with a relaxed arm's 40 N·m/rad from the moment the pelvis has tilted 35 degrees
(`thresholds.fall_tilt_deg`); to a side that is 0.43 s after the blow. Forward by two hands a hand touches first and the head still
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
of falls. 6, films of the seven falls of 29 November for the owner. 7, on the owner's yes: on, with `fall.head` (0 today); of R3's
switches those that nothing switched on runs through are taken out (`fall.arm_curve`, `fall.blend`, `fall.turn`, `fall.curl`);
`fall.catch`, `fall.palms` and `fall.sit` are also the code of the fall from a crouch (`fall.crouch`, on), and `fall.aim` gates
its propping arm: they stay until that code is parted from them; the six scenarios of the suite that set R3's switches
(`fall_back_r3`, `fall_catch_forward`, `fall_catch_side`, `fall_phase_catch_hit`, `_hold` and `_push`) are written anew for L5 or
go with them; the baseline, the commit.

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

### L6. The get-up's start

**The owner:** each get-up is good, "but at its start it bends its arms to a right angle at chest level very abruptly, with a jerk:
it looks unnatural, as if an animation is switched on"; "it spreads its arms and legs with a jerk, as if fitting the body to the
get-up's animation"; from a side "the body seems to hold on its left arm and left leg"; after a leg's cover "a jerk as the get-up
begins, and the leg goes up strangely". Decision 101.

**Today.** The pose crosses from the lying one to the clip's first over `getup.start_blend_s` (0.3 s) while the muscles and the
world's pull come up over `getup.ease_s` (0.6 s): from the back both elbows go from 39 to 88 degrees in 0.2 s, a hand travels 23 to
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

### L7. The guard of the face

**The owner:** a hand that hovers at the face: "it does not look like guarding with the arm; rather as if the ragdoll reaches out
its hand to greet". After a fast hand to the face: "it holds its hand at a distance and does not touch the struck place".
Decision 99.

**Today.** `UpdateGuard` raises one forearm, the hand `perception.guard_reach_cm` (30 cm) from the face toward the threat; the
anticipation braces the body 0.08 s before a fast hand lands. The gaze, the anticipation and the guard are 0 in the files and on in a
session with `-Perception`.

**Design.** Both forearms before the face, the palms toward the threat and near the face, not out toward the hand; the head drawn
back and turned a little, the shoulders up; L3's placement. What lands after it is held as C41 has it. Switched on in the files,
with the gaze and the anticipation, only on the owner's yes and with C12's count of false alarms on the owner's recordings.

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
scorecard with C41 to C51 beside C1 to C40. The documents: `docs/PRD.md`'s Status, `CLAUDE.md`, the "Today" of the criteria. Then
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
| The pull table and the sweep table (proposed, M4's rest and R4) | `Tools\grab-pulls.ps1` with an outcome for every pull, judged as the push matrix's are, and C28's and C29's figures; a table of kicks at the shin, the calf and the knee from four sides at three speeds (C30), its outcomes laid beside the owner's table (decision 43) |

## 10. Decisions for the owner

One at a time, the recommended answer first.

| # | Decision | Options |
| --- | --- | --- |
| 1 | The led get-up, after the videos | **Decided on 26 November 2026: (a), on, and R2 next.** Not chosen: (b) off, and the get-up waits for R7 or R8 |
| 2 | Authority as a rule (section 7): the world may pull on the body where a budget says so | **Decided on 26 November 2026: (a), yes, with the budgets of section 5** (0 standing, flinching, staggering, falling and lying; the get-up what it takes now, then down), and any contact from outside takes authority away. Not chosen: (b) only in the get-up; (c) rule 1 stays and the led get-up is a passing exception |
| 3 | The order | **Decided on 26 November 2026: the get-up, the fall, the soft body.** R2 (first the hold by one hand, then the matcher and the fit to the floor), R3, R4, then R5, R6, R7 and R9, with R8 as a spike beside R4. Not chosen: R4 first; R3 first. (Amended on 27 November 2026 by decision 40: R10 after R3.) (Amended on 29 November 2026 by decisions 103 and 105: the living body, L1 to L8, comes before the rest of M4; R4, R7 and R9's variation are put off until after L8.) |
| 4 | New tables with R4 instead of the old gates | **Decided on 26 November 2026: new tables**, measured on the soft body and brought to the owner with videos and a headset session; the body before it stays as a tuning directory. Not chosen: the old tables as gates; the old tables with each lost cell brought one by one. (Since 29 November 2026: the new push table is decision 96's, measured in L2 on today's body; the tables of the soft body wait with R4, decision 103.) |
| 5 | M4's remaining parts and M4b | **Decided on 26 November 2026: after R3.** R2 and R3, then the rest of M4 and its gate in the headset, then R4 and M4b on the soft body. Not chosen: now, beside the track; after R4. (The headset's movement and the player's capsule of part 5 brought forward before R2 by decision 24.) (Amended on 27 November 2026 by decision 40: the rest of M4 comes after R3 and R10.) (Amended on 29 November 2026 by decisions 105 and 106: the rest of M4 comes after the living body and, in the order written for after L8, after the soft body; M4b after both.) |
| 6 | Where the one order of work and the one status are written (the audit of the documents, 26 November) | **Decided on 26 November 2026: the order in section 8 of this document, the status in `docs/PRD.md`, "Status".** `CLAUDE.md`, `docs/natural-body.md`, PRD's sections and the tabs of the plan point there. Not chosen: both in `docs/PRD.md`; both in `CLAUDE.md` |
| 7 | How R2 and R3 are judged before R4 (section 7, rows 4 and 5) | **Decided on 26 November 2026: as section 7 says, for every part R2 to R9.** The push matrix, the knockdowns and the stand on three seeds are run; worse only with a reason written down and a video; done when the owner has seen the video. Not chosen: the old tables as strict gates until R4; strict gates only for what a part does not touch. (Since 29 November 2026, for the parts L1 to L8: decision 104, the owner's yes on a film of two halves; the tables are still run and bound a part as here.) |
| 8 | Where the parts of the natural-body track go | **Decided on 26 November 2026: the table in section 8.** N5 upright to R5 and lying to R6; the fingers shown in R2 and R3; the toes decided before R4. Not chosen: N5 as a part of its own after R4; the fingers and the toes as `docs/natural-body.md` had them. (Amended on 27 November 2026 by decision 40: N5's struggle when lying, the player told to the body and N9's seed go to R10.) |
| 9 | When the dead switches go | **Decided on 26 November 2026: a clean-up commit as R2's step 0** (the list is in R2). Not chosen: only N7's get-up switches then; each R part removing what it replaces |
| 10 | Where R5, R6, R7 and R9 stand against M4b | **Decided on 26 November 2026: R4, R5, R6, R7, then M4b, then R9 and M5.** M4b's actions are led like the get-up, within a budget (`docs/PRD.md`, M4b), and what R7 builds (a limb that carries weight is support and is not pulled; forces through the legs instead of the world) is what sitting down and lifting a chair need: built first, the actions are made within low budgets and not redone. R5's reactions are the product's core, and M4b is judged by how the body answers a push on the way. If R7's offline search of clips runs long, M4b needs only its contact-aware leading and its forces through the legs. Not chosen: R7 after M4b (its actions brought down afterwards); M4b right after R4; every R part, R9 too, before M4b. (Since 29 November 2026: R4 and R7 are put off until after L8, decision 103; by decision 106 M4b comes after the soft body and the rest of M4, and whether R7 comes before it is asked after L8's session.) |
| 11 | A punch into the belly fells the body (`strike_punch_belly_steps` expected a fall) | **Decided on 26 November 2026: a defect, repaired in R4** (R4's "the fall decided by a pose"): the fall comes from the pelvis's tilt threshold that the doubled-over pose crosses, not from lost footing. The scenario is renamed `strike_punch_belly_falls` with its expectations as they are until then. Not chosen: repaired now, before R2, on the body R4 replaces; the fall accepted; nothing. **Repaired in R4's first step (29 November 2026, the night, under the owner's delegation):** `thresholds.fall_tilt_by_pose` 0.2, the tilt allowed beyond the stance's 35 degrees by a fifth of the trunk's forward bend the doubled-over pose asks for now (50 degrees whole: 45 degrees, the figure measured here); the belly punch takes 4 steps and stands, the punch into the chest 6, the kick into the belly and the kick through it still fall (the owner's rule of 25 November); the scenario is `strike_punch_belly_steps` again, `strike_punch_torso` ends standing; figures in `docs/testing.md`, the fifth window's section |
| 12 | Anticipation's brace in a session with `-Perception` changes no stiffness (every `tone.*` level is 1) | **Decided on 26 November 2026: left until R4**, where tone is built on the soft body. On today's legs (800 N·m/rad) a braced trunk does not show: measured by `-Tune`, the chest gives 1.3 times less braced than relaxed, the forearm 3.4 times, and a seen punch moves the chest 16.6 cm against 15.6 unseen (`docs/testing.md`, N3 and N5 of the night of 25 November). Not chosen: braced levels now for the session only; the brace taken out of anticipation until R4. (Since 29 November 2026: tone is put off with the soft body, decision 103; L7's guard is built without the brace, and C11 waits with it.) |
| 13 | "One hand slows a get-up, two hold it", in numbers (R2's first item) | **Decided on 26 November 2026: the criterion of 25 November, on three seeds.** One hand: 20 to 60 of 150 pull free and stand within the 15 s of the hold, the rest after it; two hands: at most 5 of 150; `grab_getup_held`'s grip lasts its 500 frames; the extra time to stand when held is reported. Bounded on both sides: one hand neither holds like two nor is torn off. Not chosen: at most a third with no lower bound and none for two hands; one hand holding like two; decided by a video in the headset |
| 14 | How a hold acts on authority (R2's first item) | **Decided on 26 November 2026: body by body, and the clip slowed by the hold's force.** The held body and its chain to the pelvis are hardly led, the rest are, and the clip's pace goes down in proportion to the force (one hand's 300 N to about a third, 450 N to a stop): the body struggles against the hand instead of freezing (principle 4, locally). The pressed stand is measured with it. Not chosen: the clip waits while held, as on the old path (the pauses the owner called robotic); body by body only (the clip runs away from a held pelvis and the attempt is given up). (Amended on 27 November 2026 by decision 47: under `give_hand` a pull along the clip's way does not slow it.) |
| 15 | Authority's budget in R2 (today a mean of 1.16 of the body's weight, a median of 1.07; peaks within an attempt 2.25 in the median, 3.35 at most) | **Decided on 26 November 2026: no new limit in R2, and no higher than 1.16 without a reason written down**; reported body by body and by direction; bringing it down is R7's (decision 2). A number in R2 would push tuning toward it at the price of first attempts, as capping did in R1. Not chosen: at most 1.0 once the reference is fitted to the floor; 0.5 in R2 |
| 16 | The limits of R2's gate | **Decided on 26 November 2026: as proposed** (R2, "Done when"): C19 1.0 s and 10%; C20 95% and 135 of 150 at the first attempt, the sum of three seeds rather than each (one seed's figure is luck); C21 2.6 to 4.2 s; C27 45 degrees and 30 cm. Not chosen: C21 at a young adult's 2.6 to 2.9 s; limits set after R2's first step |
| 17 | A led get-up whose springs cannot be made goes the old way with only a warning in the log | **Decided on 26 November 2026: a scenario fails, a session says so.** `control.get_up` records whether the get-up was led and why not; a run with `getup.carry` 1 whose get-up was not led is `SCENARIO FAIL` [since 27 November `getup.carry` is gone and every get-up is led: a run whose get-up was not led fails on `get_up_led`]; a session writes it to its log and, on the desktop, on the screen (the headset's HUD draws nothing). Built in R2; it measures, so it keeps every hash. A run must not pass on behaviour it did not ask for. Not chosen: the warning as it is |
| 18 | A hold stronger than the body while it gets up: two hands that drag it along the floor by the ankles or the wrists (measured in the review of the audit: the grips slip within 0.7 to 1.9 s, the world pulls against the hands with 0.9 to 2.8 of the body's weight, the clip runs on, and the body ends standing on one foot at the clip's end for 3 s before it is let go) | **Decided on 26 November 2026: a strong hold fells it.** When a held limb is pulled harder than the body can resist (two hands, a force of the order of `getup.hold_force_n`), the attempt is given up, authority goes to 0 on the whole body at once, the body goes down and is dragged by the limb on its muscles alone (its struggling comes with R6); let go, it gets up again. R2 adds scenarios: dragged by both ankles and by both wrists in each phase of the get-up (sitting up, the crouch, rising), each asking that the grips last the whole pull, that the world gives no force against the hands, that the pelvis travels 1.5 m or more, and that the body gets up afterwards. A person whose legs are pulled from under them goes down and is dragged. Not chosen: struggling in place (decision 14 alone: the clip stops under two hands, the body is hardly dragged and the attempt is given up after `getup.stall_s`); getting up on the free limbs while being dragged. (Amended on 27 November 2026 by decision 40: its struggling comes with R10, by the owner's FR-50.) |
| 19 | The owner's FR-43 (`docs/PRD.md`): pulled by its arms, the arms answer and reach toward the pull, and as an option the ragdoll pulls them toward itself (measured in the review of the audit: pulled by the wrists while getting up, the arms are only drawn straight by force and the grips slip within 1 to 2 s) | **Decided on 26 November 2026: by the body's state, with a switch.** Two answers of a held arm: to yield, its chain's muscles soften and the arm reaches after the player's hand, the body following; and to pull it in, the chain braces, the elbow bends and the body draws the arm toward itself, so the player's hand falls behind its controller and the controller vibrates. Which one is chosen by the body's state (dazed or relaxed: yields; standing and seeing: pulls in), and a tuning value can force either, so that the owner can compare. Built for a body getting up in R2, standing in R5 (with the answer to a hold), lying in R6 (with the struggle). Both answers are human, and a choice by state keeps the body alive. Not chosen: only a switch, built right after R2's step 0; the NPC taking hold of the player's hands itself, a part of its own after R5. (Narrowed on 27 November 2026 by decision 48: the arm gives by the mechanics first; a standing body then yields and its legs follow, and pulls the arm in only when it is braced.) |
| 20 | A hit below `getup.carry_yield_ns` (60 N·s) on a body getting up leaves the world's pull as it was: the world holds the body on its clip against the blow (a push of 30 N·s, `getup_push_weak`: standing 0.29 s later as if nothing had happened); a threshold decides, not the mechanics, as in decision 11. `getup_hit_strong` is felled by its 200 N·s but does not ask for it | **Decided on 26 November 2026: authority goes by the impulse.** A hit takes authority away in proportion to its impulse (none at 0, all of it at `carry_yield_ns`) and it comes back by its own clock, as a press's does; the blow moves the body and the simulation decides what follows (a step, sitting back, a fall). Built in R2. Scenarios: `getup_hit_strong` asks for the fall the blow causes; `getup_push_weak` asks that the push moves the body, filmed for the owner. Principle 4: a hit lets the body go, and the mechanics decide how far. Not chosen: the threshold of 60 kept, only the expectation added to `getup_hit_strong`; every hit above the flinch's 5 N·s taking all the authority at once. (Changed in part on 27 November 2026 by decision 45: the authority still goes by the impulse, and above a line by the place the body itself gives the attempt up and covers the place.) (Since 29 November 2026: decision 101 and L4, a hit frees the struck part of the world's pull at once and whole; the rest of the body keeps this rule.) |
| 21 | C27's limits in R2's gate (decision 16) were set beside "today 22 to 30 degrees and 20 to 26 cm", which are the four `getup_*` (the clips from the back and the front only); on the led stand of 150 the medians are 60 degrees and 25 cm, both limits met in 65 of 149, the side clips at 61 to 63 degrees | **Decided on 26 November 2026: 45 degrees and 30 cm, as the median on the stand of 150 (three seeds) and for each of the four clips apart.** R2 (the fit to the floor, the choice of clip) has to move the get-ups from the sides most. The lean at the start of the rise is the "rocket on its launcher" the owner saw; fitting the gate to what exists would soften the goal. Not chosen: a share of get-ups within both limits (today 65 of 149, aimed at 80% or more); the limits set after R2's first step |
| 22 | `docs/natural-body.md`, decision 14 (25 November: the clip's first pose taken whole as a get-up begins; blending it in did not help the stand) against R2's "The start" (the muscles' and the authority's targets go from the lying pose to the clip over the ease) | **Decided on 26 November 2026: R2's blend.** Decision 14 of the track was made for the clip-following get-up and is replaced: in R2 the start is blended from the lying pose into the clip the matcher chose, whose first pose is near the lying one. Blending in did not help the stand on the old path, but the matcher and the authority change what it meets. A jerk into the first pose is a jump the eye sees. Not chosen: the first pose taken whole and "The start" taken out of R2; a switch and a pair of videos in R2 for the owner's eye |
| 23 | The bootstrap stops at its suite step while `grab_getup_held` fails on purpose until R2, so its later steps (the push matrix, the knockdowns, the stand, the session, the record and replay, the grab demo) do not run by themselves | **Decided on 26 November 2026: a mark "fails on purpose".** A scenario's file may name a `known_failure` (the reason and until when); `Tools\suite.ps1` runs it, prints it as a known failure and does not fail for it, and says so if it passes, for the mark to be taken away (`Scenarios/README.md`). `grab_getup_held` carries it until R2. One known gap must not switch off the checks of everything else. Not chosen: left as it is until R2, the later steps run by hand; a switch of the bootstrap that goes on after a failure |
| 24 | The owner's FR-42 (`docs/PRD.md`, 26 November): in VR the player moves around the room with the stick of the right controller. Today no stick is read for movement, and in a headset the pawn is the middle of the play space, 80 cm from the NPC; the right stick does reach the game (`vr_check3`); the player's body as a capsule exists as `docs/recon/m4_part5_body.patch` | **Decided on 26 November 2026, four answers.** (a) The right stick moves the player smoothly in every direction, relative to where the head looks; the left stick's left and right turn by a snap; both halves of FR-10 kept. (b) Speed in proportion to the stick's tilt up to 1.4 m/s (a walk), with a dead zone and an ease of about 0.2 s; a snap of 30 degrees; no darkening of the view's edges, but a tuning value for it (0: off); all of it in `Config/Tuning/tools.json`, for the owner's first session to judge. (c) The player's body is a capsule with a capped force, from the patch (70 kg, radius 22 cm, half height 80 cm, a spring of 6000 N/m capped at 300 N, as a hand): the stick drives the capsule and the camera follows it; it does not pass through the NPC or the furniture and pushes the NPC no harder than a hand; its hashes checked and a scenario of the capsule walking into a standing NPC. (d) **Now, before R2** (before its step 0), as a small part of its own on the player's side (`SandboxInteraction`; a scenario has no pawn, so the body's hashes stay); the look in the headset when the owner says it is on. Every later look in the headset (FR-41) gains from it: around the body, to a body on the floor, by its legs. Not chosen: (a) both on the right stick, or no snap turn; (b) 1.0 m/s with the edges darkened, or 2.5 m/s and 45 degrees; (c) a capsule against walls and furniture only, or no body until the rest of M4's part 5; (d) after R2, or after R3 with the rest of M4 (decision 5). (Built on 26 November 2026, with decisions 25 to 28.) |
| 25 | The head of a player who walks in the room goes where the capsule cannot (into the NPC or a table): what the view does | **Decided on 26 November 2026: the head goes in, and the view darkens.** The capsule stays outside and pushes with its cap at most; the view darkens as the eyes come within 10 cm of the surface of the NPC or the furniture and is black at the surface and inside (`tools.headset.head_fade_cm`, 0: the head simply goes in), as Half-Life: Alyx does. It is honest and does not make the player sick, and a lean over a body lying on the floor does not darken it. Nothing but the stick, the snap and the player's own head moves the view. Not chosen: the head goes in and nothing darkens (the inside of the mesh is seen); the play space pushed back so that the head never goes in (the view moves while the head does not: what makes players sick, and a lean over a lying body would push the view back) |
| 26 | Where the left stick's snap turn turns about | **Decided on 26 November 2026: about the head.** The head stays where it is in the world and the world turns about it, as nearly every game in a headset does; the body stays where it is. The hands catch up with their new places at `tools.headset.catch_up_speed_mps`, as for a controller found again, and are not flung at the speed of a blow. Not chosen: about the middle of the play space (a player a metre off the middle is carried 52 cm sideways at once, perhaps into the NPC or a table) |
| 27 | The capsule and the stick on the desktop | **Decided on 26 November 2026: the desktop keeps its free camera.** It is a tool: it flies through walls and up, leaves the hands behind, aims the impulse and the drag handle. The desktop's session, its self-test, its demos and their record and replay are as they were. Walking on the desktop stays in M4's part 5, after R3, with the desktop's other verbs. Not chosen: the capsule on the desktop too, WASD moving it and the free flight behind a key; the free camera and a capsule behind a key, two modes |
| 28 | The player's body walked into the standing NPC at the stick's full speed (1.4 m/s): its force cap of 300 N bounds a press, not what a collision delivers, which the mass sets. Measured: 70 kg (the patch's figure) brings 26 N*s into the chest as it touches and 43 N*s into the belly over its press, and the NPC doubles over (the rule made for a fist's blow at 40 N*s) and steps back; 25 kg brings 19 N*s, 10 kg 6 N*s, both stepping back; at 0.5 m/s 70 kg does not double the NPC over | **Decided on 26 November 2026: 10 kg.** A touch while walking is a push of the open hand; the press is still the cap's 300 N, as a hand's; the view does not depend on the body's mass. A body of the NPC that falls onto the player is held up by the cap alone. Not chosen: 25 kg; 70 kg, as decided in 24 (two people colliding while walking, with the doubling over a rule made for a punch) |
| 29 | R2's step 0 removes the wrist's asset (decision 9); the spec field `"limits_in": "child"` (swings limited in the child's frame: a second joint in the asset, the generator's path for it, `FSandboxPoseRig`'s `bInChild` and its unit test) was used by that asset alone | **Decided on 26 November 2026: it goes with the asset.** No asset uses it, the run's hashes are the same, and without its asset the generator's test no longer passes through it: code that nothing checks. A spec that still names it is refused rather than built another way. Not chosen: the asset alone, `limits_in` kept as a possibility of the format |
| 30 | R2's step 2 measured the authority by direction (`control.authority`): on the stand of 150 the world gives 1.16 of the weight, 0.45 up, 0.91 over the floor and **0.12 down** (up to 1.27 weights in a frame on `getup_back`): section 5's "the world never pushes a body down" holds for the springs' place (a body above its reference is given the reference at its own height), not for their damping, which brakes a body that rises faster than its reference | **Taken for the owner, reversible; to confirm (26 November 2026, the night): recorded and not changed in R2's hold or hit steps**; the damping's downward part is taken up with R2's fit to the floor, behind a switch, measured on the stand, because it changes every led get-up and the fit to the floor changes the same forces. Not chosen: taken off now (every led get-up moves while the hold is being judged: two changes in one); left to R7. (Tried on 27 November behind a switch, R2's step 5 in `docs/testing.md`: taking the damping's downward part off threw bodies off the floor and gave up 18.5% of attempts against 10.7%; it brakes the overshoot of the carry's upward springs. Taken out.) **Confirmed under the owner's delegation of 28 November (night):** the damping's downward part stays (taken off, it threw bodies off the floor); bringing the world's whole pull down is R7's |
| 31 | Decision 14's open questions, put by the owner on 26 November with R2's step 3: (a) the clip's pace in proportion to the force or from a threshold; (b) how two hands and a press add up; (c) what the chain to the pelvis is for a leg, an arm and the head; (d) how much "hardly led" is | **Taken for the owner, reversible; to confirm (26 November 2026, the night; chosen by measurement, seed 1 first, then three seeds; `docs/testing.md`, "R2, step 3").** (a) In proportion from 0 (`getup.hold_slow_from_n` 0): one hand's 300 N leaves a third, as decision 14 says. (b) Holds and a press added as vectors (`hold_sum` 0); **the press counts at 0.15 of its force** in the pace (`hold_press_pace`): counted whole, no body of 26 stood under 300 N (10 before), at 0.3 44 of 150, at 0.15 52 of 150 (50 before); a press of 450 N still holds the body down. (c) **The held body, its chain to the pelvis with the pelvis, and everything that hangs from the held body** (`hold_chain` 3), for a leg, an arm and the head alike: the chain to the pelvis alone let 24 of 26 pull free of one hand (23 before), the legs and, above the hand, the neck, the head and the arms drawing the body out. (d) 0 (`hold_chain_share`), **and every body loses the pull in proportion to the holds' pull, all of it at 450 N** (`hold_rest_full_n`, as a press does): without it 13 of 26 pulled free. One hand then 32 of 150, two 2. Each is a setting, so that the owner can compare. Not chosen: a threshold of 100 N or more (a hand's 300 N would leave more than a third); the sizes of the forces added (two hands pulling apart count twice; equal here, both hands pull alike); the chain without the pelvis or the held body alone (25 of 26 pulled free); a falloff along the chain (25 of 26). (Amended on 27 November 2026 by decision 47: under `give_hand` a pull along the clip's way does not slow it.) **Confirmed under the owner's delegation of 28 November (night)**, (a) to (d) as taken; the alternatives never chosen (`getup.hold_chain_falloff`, `hold_sum` 1) are taken out as the audit proposed (decision 87) |
| 32 | Whether R2's hold (`getup.hold_by_body`) is switched on | **Taken for the owner, reversible; to confirm: 0 in the files until the owner has seen its videos** (`Saved\Films\r2s3_hold1_pair`, `r2s3_hold2_pair`), as R1 was. With it on the suite is 132 of 132 (measured, `Saved\Suites\r2s3_on`); `grab_getup_held`'s `known_failure` comes off in the change that puts it at 1. Not chosen: on at once (a body that answers a hand differently, not yet seen by the owner). **Confirmed by the owner on 27 November after the videos: on** (`getup.hold_by_body` 1; the suite 151 of 151, the mark gone, baseline `hold`) |
| 33 | Decision 20 as built (R2's step 4): a push of 30 N*s takes half of the world's pull, and half of the carry's springs (200 N/m per kg, damped near critically) takes the push back within a tenth of a second: `getup_push_weak`'s chest goes 2.4 cm off its target against 2.1, its pelvis as before. Only a push that takes all of the pull is seen (at `carry_yield_ns` 30 the chest goes 16 to 22 cm in the middle of a get-up, the pelvis still as before) | **Taken for the owner, reversible; to confirm: `carry_yield_ns` stays 60, the owner's figure**, and the alternative is filmed beside it (`Saved\Films\r2s4_push_yield_pair`). Not chosen: 30 now (the figure the owner gave is 60; with the switch on, 60 means only "all at"; with it off it is still the threshold that gives an attempt up). **Confirmed under the owner's delegation of 28 November (night): 60 stays** |
| 34 | Decision 20's "comes back by its own clock", and a blow beyond `carry_yield_ns` | **Taken for the owner, reversible; to confirm: `getup.hit_back_s` 0.6 and `getup.hit_overflow` 1** (what a blow takes beyond the whole share is owed: 200 N*s keep the world off for 1.4 s). With the share stopping at 0, a clock of 1.5 s or less let the world put a body hit with 200 N*s back on its feet, and the clocks of 2 and 3 s that let it fall did so on the edge of `lost_cm` (the pelvis 41 and 40 cm off); with the excess owed it falls 0.17 s after the blow at every clock tried (0.4 to 1.0 s). Not chosen: a clock of 2 to 3 s (on the edge; a push's half share then lingers); the threshold kept for blows of 60 or more (decision 20 says the mechanics decide). **Confirmed under the owner's delegation of 28 November (night): 0.6 s and the excess owed**; `getup.hit_overflow`'s 0 branch is folded as the audit proposed (decision 87) |
| 35 | Whether decision 20's rule (`getup.hit_by_impulse`) is switched on | **Taken for the owner, reversible; to confirm: 0 in the files until the owner has seen its videos** (`Saved\Films\r2s4_hit_pair`, `r2s4_push_pair`). With it on every scenario meets its expectations but the copies' `tuning_changes`, which the override by `-Tune` makes 0 (measured, `Saved\Suites\r2s4_on`; 7 with other hashes, each with a hit while led); the copies `getup_hit_strong_yields` and `getup_push_weak_yields` hold its expectations until then, and go when it is switched on, their expectations moving to `getup_hit_strong` and `getup_push_weak`. **Confirmed by the owner on 27 November after the videos: on** (`getup.hit_by_impulse` 1; the copies gone, their expectations in the two scenarios, whose hashes are now the copies' to the bit; the suite 149 of 149, baseline `hit`) |
| 36 | Decision 22 built (R2's step 6, behind `getup.start_blend_s`): the start crosses from the body's own pose to the clip's first pose. On the stand of 150 at 0.3 s it is within the noise of today's (138 first attempts against 139, 11.6% of attempts given up against 10.7%); at 0.6 s 141 and 14.1%; the pose held still at the start (C19) goes; the muscles' target no longer jumps to the clip's first pose | **Taken for the owner, reversible; to confirm: 0 in the files until the owner has seen `Saved\Films\r2s6_start_pair`**; if the blend reads better, 0.3 s (no figure of the stand moves beyond its noise). Not chosen: 0.6 s now (more attempts lost); the blend left unbuilt until the matcher (decision 22 says the matcher's clip, whose first pose is nearer the lying one). Measured again at the night's end: at 0.3 s the largest jump of the muscles' target in the suite's get-ups goes from 105 to 75 degrees, 84 to 34 in `getup_pressed` (`docs/testing.md`, "The whole night read once more"). **Confirmed by the owner on 27 November after the videos: 0.3 s** (the suite 149 of 149, baseline `start`; the stand 150, 140 at the first attempt, 10.2% of attempts given up with the hold and the hit). (Since 29 November 2026: decision 101, the owner sees this start as a jerk; L6.) |
| 37 | R3's blend of the fall's pose by its way (R3's step 2, the night of 26 to 27 November, behind `fall.blend`): over the whole body the sample's reaching poses held a leg in the air after the body lay (they are poses of a body in the air), and the plan's other halves (the flails by the time to impact, the arms' strength on it) were not built in the night | **Taken for the owner, reversible; to confirm: the blend lies over the arms only, by direction only, and goes as the body lies; 0 in the files until the owner has seen `Saved\Films\knockdown_spine_04_000_200_pair`, `_180_200_pair`, `_315_200_pair`, and by hand `Saved\Films\shove_135_pair`, `shove_225_pair`.** With it on: a hand meets the floor first in all eight knockdowns (five today), the head's speed at the floor is lower in three and higher in three; by hand the head strikes in 45% of the falls (55%) at 3.88 m/s (4.16), by blows touching it in 88% (75%) at 3.69 m/s (3.00); every fall by blows rests within 2.12 s, one by hand only after 3.36 s; the falls' own energy at most 19.4 J (14.2 today; the 40 J limit untouched); the stand of 150 stands 150 of 150 but 130 at the first attempt instead of 140 and gives up 20.6% of attempts instead of 14.3% (the bodies lie with their arms elsewhere). Not chosen: the whole body (the legs held up); a share of the written pose (left at 1 to be seen whole; at 0.5 the head is slower than at either end by blows in four of six falls, one fall rests after 3.03 s, the stand 135 at the first attempt: `docs/testing.md`, "R3, step 2"). **Confirmed by the owner on 27 November after the videos: stays 0, to be worked on**: the figures pull both ways (better by hand, worse by blows, the stand and one rest worse); next comes the plan's other half, the arms' strength on the time to impact and their giving way at the touch, then new videos. **Confirmed under the owner's delegation of 28 November (night): stays 0**, with R3 (decision 58). (Closed on 29 November 2026 by decision 100: R3's catch and its blend are not switched on; L5.) |
| 38 | The side clips and C27 (found in the night of 26 to 27 November): the sample's side get-ups rise with the trunk 57 to 63 degrees from upright at 70 cm of pelvis, so C27's 45 degrees cannot be met by following them (67 of 150 meet it); without them a body on its side is rolled to its back or front by the world and gets up by B or F (139 of 150), at 15.6% of attempts given up instead of 10.7% and 1.26 of the weight instead of 1.16 (video `Saved\Films\r2_side_clips_pair`) | **The owner's decision, 27 November: decided with R2's matcher**, nothing changed now: the matcher chooses a roll to the back or the front first (the sample's roll clips) or other clips, and C27 is judged there. Not chosen: the side clips taken out now (more attempts given up, more pull from the world); a limit of its own for a get-up from the side |
| 39 | Which get-ups R2's matcher may choose in its step 8 (the sample has sixteen get-ups, not twenty: stand, crouch, walk and run, each from the back, the front and both sides; only the stand clips end standing in place, the crouch ones in a crouch, the walk and run ones 5 to 8.7 m away) | **The owner's decision, 27 November 2026, before the code: (a), the four stand clips and their mirror images**; the other twelve get-ups and the two rolls read, mirrored and scored for the report only. Not chosen: (b) all sixteen with their mirrors, each ended where its recording first stands; (c) the back and front stand clips with their mirrors only, a body on its side rolled to them by the world until step 9 (measured in step 8 as a variant) |
| 40 | Where the owner's requirements of 27 November (`docs/PRD.md`, FR-44 to FR-55) go, and whether a part of their own is made | **Decided by the owner on 27 November 2026: (a), R10, behaviours, protection and commands, a part of its own after R3 and before the rest of M4**, with the other requirements placed as section 8 says (the player's verbs and their tables in M4's rest, the body's answers in R4 and R5, the seated body first in M4b). It amends decided ones, each named and marked there: decisions 3 and 5 (R10 comes between R3 and the rest of M4), decision 8 (N5's struggle when lying and N9's seed go to R10, not R6 and R9), decision 18's "its struggling comes with R6" (R10), and the steps of M4b in `docs/PRD.md` (a step 0 before the walk); decision 10's place of M4b after R7 stands. Not chosen: (b) R10 after R2 and before R3 (the fall it hands over to is not built); (c) R10 after R4 and before R5 (its poses tuned once, but the most visible requirements wait for the largest part); (d) no part of its own, the choices spread over R5, R6 and M4b (three parts building one choice in one class, cause 7) |
| 41 | The default when two answers meet (the owner's FR-51): a body that one hand hinders as it gets up, or a body that lies covered while the player stands near | **Decided by the owner on 27 November 2026: (a), by fear.** A body the player has hurt is afraid: it lies covered while the player is near; the fear fades over `behaviour.fear_fade_s` (proposed 15 s) from the last hit or threat, whether or not the player stands near (nearness alone does not feed it), and a body that is no longer afraid gets up with the player near, where one hand hinders it (R2); the command `get_up` sets the fear aside at once. A person who was beaten cowers while the one who beat them stands over them and, left alone long enough, tries to rise; both of the owner's answers appear, and a very long `fear_fade_s` is answer (b). Not chosen: (b) covered whenever the player is near, up only once the player has stepped away or on `get_up`; (c) always getting up, as today, and covering only after a hit, the approach mattering only under a command or a tuning value |
| 42 | How a command is given | **Decided by the owner on 27 November 2026: (a).** In a scenario a `command` event and in any session the console (`Sandbox.Command <name>`); on the desktop keys, listed on the screen; in the headset, where no text is read (the owner, 24 November), two or three of the controllers' face buttons for `get_up`, `give_hand` and `stop` now, and the rest by the same buttons once M4b has them; speech later, with the language model of the ideas after M5. Not chosen: (b) speech now (a speech engine to install: the owner's consent, and its answers are not repeatable unless recorded as commands); (c) gestures (a beckoning hand, an open hand held out), whose likeness to blows and holds would have to be measured first (C12) |
| 43 | Where a moderate blow ends and a strong one begins (FR-46, FR-54, FR-55) | **Decided by the owner on 27 November 2026: (a), by the body's own sum of the hit, as the doubling over is counted.** The groin and the solar plexus: moderate from 40 N·s (`reactions.double_over_ns`) to 100 N·s, strong from 100 (a punch with weight behind it sums 53 to 64 by the body, a kick there 80 to 205); the face: moderate from 10 N·s to the knockdown's 35, strong from 35 (`reactions.knockdown_head_ns`); a kick at a leg: no threshold, the mechanics decide, and the sweep table's outcomes are laid beside a table the owner sets after seeing it. Not chosen: (b) "strong" is whatever fells the body by the mechanics, the curl following every fall that began with a blow into the groin or the solar plexus; (c) other figures, set after the films |
| 44 | The two chances of FR-50 ("it may begin to push with its legs, a chance of 50%", "each attempt to break free must have a chance of 50%") against the rules that the body never opens the player's grip and that the mechanics decide | **Decided by the owner on 27 November 2026: (a), the first chance is drawn once a drag, whether it struggles in it; each attempt then has a vigour drawn from a range, and whether it frees the body is the grip's own rules** (45 cm behind for 0.25 s, 450 N for 0.1 s); the range is tuned so that about half of the attempts free it from two hands that drag it at walking pace (one hand does not drag a lying body), counted against the same drags with the struggle off (C35, three seeds). The owner's "each attempt 50%" is then a measured share, not a coin that opens a grip. Not chosen: (b) a coin for each attempt, strong or weak, strong ones made strong enough to free it (the mechanics would decide nothing); (c) the grip opened by a rule of the player's side when the body struggles, a chance in the hand (the hand would decide by the body's state, which the modules' rule forbids) |
| 45 | Which hit gives a get-up up (FR-49: "if it is hit, the attempt to get up is interrupted and it falls again"), against decision 20 (a push of 30 N·s takes half the pull and the get-up goes on, `getup_push_weak`) | **Decided by the owner on 27 November 2026: (a), by the place, by what the struck part sums of one contact** (the head's sum and the belly's exist; one of the same kind for the chest and the legs is new): the head from 10 N·s (a punch does, an open hand's 7 to 9 does not), the trunk, the groin and the legs from 40 N·s (the doubling over's line: a punch with weight behind it and a kick do, a jab and a push of 30 N·s do not). Below it the get-up goes on as decision 20 has it, and `getup_push_weak` keeps its one attempt. It changes decision 20 in part, and says so: the authority still goes by the impulse, but above the line the body itself gives the attempt up (an intent), where decision 20 had only the mechanics decide what follows. Not chosen: (b) every hit above the flinch's 5 N·s (a slap ends every get-up); (c) one line of 20 N·s for every place |
| 46 | What two hands may lift (FR-47: "lift it a little, it must be felt as an effort"): two hands of 300 N give 600 N against the body's 785, so a standing body keeps 185 N on its feet and a lying one comes up to 34 cm and slips | **Decided by the owner on 27 November 2026: (a), measured first in M4's rest** (two hands at 300, 400 and 450 N on the chest of a standing and of a lying body: the feet's load, the rise, the hands' lag, the grip's slips and tears, R2's hold and drag figures), shown as a pair of videos; the figure is then put to the owner with them. Not chosen: (b) 300 N as it is (the body is drawn onto its toes and staggers, it is not lifted off); (c) 450 N a hand when both hold one body, now (it changes R2's two-hand hold and decision 18's drag, measured on the stand). **Measured on 28 November (evening; `docs/testing.md`, "Decision 46 measured"), for the owner:** standing, 300 N a hand raises the body 6.7 cm onto its toes with the hands 43 cm behind (an effort), 400 N lifts it off the floor (28.6 cm, the feet unloaded through the hold), 450 N the same (30.1 cm); lying, 13.7, 20.6 and 20.6 cm; held by two hands no body pulls free at any cap, but the grips tear by themselves 26 times at 450 N (3 at 400, 0 at 300); a drag by the wrists misses a wrist at 400 and 450 (the scripted hands). Recommended from it: 300 N stays (b); a "little" lift that is an effort is what 300 N already gives, and 400 N hangs the body from the hands. Films `Saved\Films\w3_lift_standing\pair.mp4`, `w3_lift_lying\pair.mp4` and https://claude.ai/artifact/TJ2vJpkxX91SnU5azFpEtH. **Taken under the owner's delegation of 28 November (night): (b), 300 N a hand stays**, nothing in the files changes: the body is drawn onto its toes with the hands 43 cm behind (the effort shown by the lag and the vibration, FR-15), 400 N hangs it from the hands and tears grips by themselves on the held stand (3 at 400, 26 at 450); a lift that differs when both hands hold one body is left to R4's softer legs, which change what a pull up does. Not chosen: (a) 400 or 450 N a hand when two hold one body |
| 47 | The offered hand taken and pulled up (FR-52's `give_hand`) against decisions 14 and 31 (a hold slows the get-up's clip by its force, whatever its way) | **Decided by the owner on 27 November 2026: (a), built with R10's `give_hand`: under `give_hand` a pull along the way the clip takes the held body does not slow the clip**, and a pull against it is a hold as today; the rule that any contact from outside takes the world's pull away in proportion (`CLAUDE.md`, decision 2, principle 4) is kept: the player's hand does what the world did, and the body rises on it. Not chosen: (b) as today (the player who helps holds the body back); (c) a helping pull that also leaves the world's pull whole (it would change the rule of authority: two pulls from outside at once) |
| 48 | The owner's FR-44 and FR-45 (standing, the arm "stretches the right way and the body after it", the body "stretches toward where it is pulled") against decision 19 (a held arm yields when the body is dazed or relaxed, and is pulled in when it stands and sees) | **Decided by the owner on 27 November 2026: (a), mechanics first, then a standing body yields.** Within the reflex's delay the arm gives by the mechanics whatever the state (C28 is read there); after it, a standing body yields and its legs follow the pull (FR-45, C29), and it pulls the arm in only when it is braced against the player (afraid, or the hand seen coming); the tuning value that forces either answer stays. It narrows decision 19's "standing and seeing: pulls in" to "standing and braced". Not chosen: (b) decision 19 as it is (a standing body that sees the player pulls in, so the owner's yield shows only in the reflex's delay); (c) always yield standing, the pull-in only by the switch |
| 49 | Whether R2's matcher (`getup.match`, step 8) is switched on before the rest of R2 (`docs/recon/r2_rest_plan.md`). On three seeds against the files: 142 of 150 at the first attempt (140), 9.1% of attempts given up (10.2%), C27 within both limits in 90 of 150 (67), C21's seed medians 2.60 to 2.97 s (3.20), authority 1.18 (1.16), 8 poses held over 1.0 s (5, all at the furniture), one hand 39 of 150 pull free (31), two hands 0, pressed with 300 N 49 stand under it (56); videos `Saved\Films\r2s8_*` | **Decided by the owner on 27 November 2026: (a), on now**, `getup_held`'s hands sent to the body (`at_bone`), a new baseline, every later step built on it and the 1.18 of authority the fit's to bring down or to explain at the gate. Not chosen: (b) left at 0 in the files until R2's gate, the rest built under `-Tune "getup.match=1"` (the baseline would measure a body nobody keeps); (c) off, the rest of R2 built on the old rule |
| 50 | What replaces R2's step 9 (a roll first) for a body on its side, now that the sample's rolls are a dive's (`docs/testing.md`, "R2, step 8"), and with it decision 38's "a roll to the back or the front first, or other clips" | **Decided by the owner on 27 November 2026: (a), the body rolls itself by its muscles** (`docs/recon/r2_rest_plan.md`, step 9), at an authority of 0, by a pose written as joint angles (`poses.roll_to_back`, `roll_to_front`), then the matcher among the back and front clips; the roll's time part of the get-up; the world's roll measured beside it as the fallback, the choice by the videos. Not chosen: (b) the world rolls it: the side clips taken out of the matcher's list, measured in step 8 (143 at the first attempt, 8.0% given up, C27 150 of 150, but C21 2.53 to 2.57 s and authority 1.27); (c) other recorded clips, Mixamo (free with an Adobe account, never committed) or a pack on Fab (price read from its page before buying), days of work and the owner's account |
| 51 | The matcher's window (`getup.match_window_s`, 1 s) against C21's lower limit (2.6 s): a clip started late ends sooner (the ease's 0.6 s and 2.6 s of clip less the start); at a window of 0.5 s C21 is 2.70 s but 12.3 to 13.9% of attempts are given up | **Decided by the owner on 27 November 2026: (a), the window kept at 1 s and C21 judged at the gate** with the roll's time counted from the first move; only if its median is then under 2.6 s, a price on a late start (`getup.match_late_cm_per_s`) swept on three seeds. Not chosen: (b) the window cut to 0.6 s, every get-up at least 2.6 s by construction, at the price of attempts given up; (c) C21's lower limit read below 2.6 s for a body that already lies where the recording is, with the reason written (changes decision 16) |
| 52 | Whether R2's rest is switched on, after the videos (`docs/testing.md`, "R2's gate with everything on"): the roll (`getup.roll`), the price on a late start (`match_late_cm_per_s` 40), the three fits (`fit_surface`, `fit_floor`, `fit_free_z`), the drag (`getup.drag`, decision 18) and the held arm by state (`getup.arm_answer` 1, decision 19). With all of them R2's gate is met on seeds 1 to 3 (7.4% given up, no pose over 1.0 s, 150 and 143, C21 3.20 s, C27 22 deg and 28 cm and by clip, authority 1.12); seeds 4 to 6: 5.0%, one pose at a chair 2.98 s; one hand 31 of 150 pull free, two 0; pressed with 300 N 98 of 150 stand under it (49 today); a body on the table makes its first attempt on the table's top, its legs up in the air (`r2_on_trial40_pair`) | **Decided by the owner on 27 November 2026, after the videos: (a), everything on.** The pressed stand (98 of 150 stand under 300 N) and the first attempt made on the table's top are written down as known; what a body on furniture should do is M4b's. Not chosen (52): (b) everything but the fit to the surface (`fit_surface` 0: the clip on the floor last stood on, as today; measured: 11.2% given up and 2 poses of 2.98 s, the gate not met, `r2_on_nosurf`); (c) nothing yet, the videos looked at again after M4b's furniture |
| 53 | The fingers (decision 8, N8 B: `flat` under a hand that carries weight, shown in R2): whether `poses.fingers.weight` goes to 1. Outside the physics (the bodies' hashes are the same, the bones' are not); with it, rest standing and lying, half a fist in a flinch, spread in a fall, flat under a hand the body rises on; a hand on its edge still has two fingers in the floor. Video `Saved\Films\r2s13_fingers_pair` | **Decided by the owner on 27 November 2026: (a), on** (1 in `Config/Tuning/poses.json`). Not chosen: (b) left at 0, the fingers taken up again in R3 |
| 54 | What comes after R2: stage 2 of the faster checks (decision 11: "stage 2 after R2") or R3 | **Decided by the owner on 27 November 2026, at the start of the evening's autonomous window: R3 now, stage 2 of the faster checks after R3.** It changes the order of decision 11. R3's items in the owner's order: the arms' strength on the time to impact (decision 37's next step), the catch fall, the head kept off the floor, the roll-up when there is no time, sitting down and turning to a side, the fingers spread with the palms to the floor; N6's `fall.aim` stays until the owner's word after the videos. Plan: `docs/recon/r3_plan.md` |
| 55 | R3's values, which the switches would switch on (`docs/testing.md`, "R3": measured on the scorecard's 24 falls, then on every table) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, reversible; to confirm (28 November 2026, the night):** the arms' curve flat until the touch (`arm_far_stiffness` and `arm_brace_stiffness` 1) and soft at it (0.4 of the stiffness, 2.5 times the damping); the catch aimed at a trunk foreseen 70 degrees over, 1.0 along the way for each unit down, at 0.9 of the arm, no catch backward (`catch_back` 0), let go once the way turns 60 degrees (`catch_turn_deg`); the neck 3 times as stiff, the head turned 35 degrees going backward, 50 forward, 35 sideways; the palm bent back by 0.6 of a right angle; a catch begun only while the time to impact is at least the placement's 0.15 s; the catch kept until the body lies (`catch_let_go_at_trunk` 0). Not chosen: a brace near the floor (2.0 to 3.0 from 0.2 or 0.5 s: a hand ahead in the forward falls by hand, 83%, but the head struck in 27% of them, rests of 4.6 s, 41 J); the catch backward (37 to 50 J, over the owner's 40); the palm at 0.8 (no figure better, the wrist nearer its range); the catch let go as the trunk touches (no arm's target turned over on 120 falls, but two sideways knockdowns rested after 6.3 s and never) |
| 56 | How a catching arm is blended in and out: by where the hand is (the hand target's own way) or by the joints' turns (the guard's way) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, reversible; to confirm: by the joints' turns** (`fall.catch_joint_blend` 1). By where the hand is the head struck in 9% of the scorecard's falls by hand (measured before the elbow's anatomical hinge), but the hand passed near its shoulder and the elbow's target turned over by up to 175 degrees in a frame in 3 of 174 scenarios (a target that jumps puts energy in; C25's companion figure); by the joints, with the elbow's pole across the reach and its anatomical hinge (`docs/testing.md`, "R3"), no arm's target step in 120 falls is over 52 degrees (the suite's largest, 88.9, is a get-up's; 102.2 today) and the head strikes in 9% of the scorecard's falls by hand (16% of the 96 more). Not chosen: by where the hand is, until its flips are found and mended (`fall.catch_joint_blend` 0 to look at it); by where the hand is coming in and by the joints going out (measured: the flips came back in three other scenarios) |
| 57 | R3's items d (curl up when there is no time) and e (sit down going backward, turn to a side) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, reversible; to confirm: built behind `fall.curl`, `fall.sit`, `fall.turn` at 0, not proposed.** The sensed time to impact at a fall's first tick is 0.25 to 0.40 s for blows of 200 N*s and for shoves by hand alike, so "no time" does not single the blow out: at 0.3 s only the sideways blows curl (the head 0.18 m/s instead of 0.44, 26.9 J instead of 15.3), at 0.45 s every fall curls and the head strikes in 45% by hand; the sit gained 37 to 49 J (by the legs' give instead, no figure better); the turn needs 0.35 s and a way that leans to a side, and where it ran the head struck more. Measured too, by the owner's words "a blow of 200 N*s": the curl by the blow that felled it (`fall.curl_from_ns` 150): on 41 blows the head struck in 34% (27% with A) and a fall gained 67 J. Videos `Saved\Films\r3_item_curl`, `r3_item_sit`. Not chosen: dropped (the switches cost nothing at 0). (Since 29 November 2026: decision 100; the sit, the curl and the turn are dropped as behaviours and L5 makes its own turn; the sit's code stays, as the fall from a crouch's.) |
| 58 | C14 and C16 by hand with the catch on: the forward shoves by hand (two fists through the back at 4 m/s) throw the body nearly level; it reaches the floor 0.31 s after it becomes a fall, the arms arrive behind the chest (on 96 more falls C14 by hand 44% with A, 61% today; 83% on the scorecard's six, as today) and the face meets the floor at 5 to 6 m/s whatever the arms do | **Taken under the owner's delegation of 28 November (the owner's rule: on only if the head strikes and C14 are better and nothing is worse than the plan's bounds): not yet, R3 stays at 0.** Measured that morning on the body with R10 on (`docs/testing.md`, "R3's decision 58 on the body with R10"): the head strikes less (the scorecard by hand 9% of falls against 55%, by blows 0% against 63%; on 96 more falls by hand 16% against 44%, by blows 29% as without), but C14 by hand is worse on the larger set (44% against 61%; by blows 85% against 62%; the scorecard 83% both), C16 by hand worse (5.38 m/s against 4.16), and with R10's cover A meets the cover after a hit while rising: the catching arm comes first and the trunk is covered after 0.73 s against 0.56 (C34's 0.6 s), the head after 0.60 s, a leg after 1.20 s (1.07), the head down at 2.06 m/s in that fall (2.0); on the stand with a viewer 149 of 150 stand (150). C25, the matrix and the stand on three seeds (150, 144 at the first attempt) within their bounds. Not chosen: A now (C14 by hand and C34 worse); `fall.head` alone, measured as a lighter option (the head strikes in 25% of the 96 against 36%, the covers as without, but C14 by hand 44% and by blows 52% against 62%); B (not measured again; not recommended the night before). Video `Saved\Films\protect_hit_rising_trunk_pair\pair.mp4` (R3 off on the left, A on the right). What would change it: a rule for how the catch and the cover share the arms when a hit fells a kneeling body (R10's arbiter, step 3, whose plan puts the fall first), and arms that answer a shove before the fall begins (R4, R5). **As it was put to the owner (not taken): whether R3 is switched on, as A (`fall.catch`, `fall.arm_curve`, `fall.head`, `fall.palms` 1) or B (A and `fall.blend` 1), with C16 by hand and C14 by hand on the larger set written as known**, or held back until the arms answer earlier. Recommended: **A**, after the videos (https://claude.ai/artifact/Qj8WVh7f3SWzgDeHuWavSZ): the head strikes in 0% of the scorecard's falls by blows (63%) and 9% by hand (55%), 29% and 16% of 96 more (29%, 44%), every figure of the get-up as it was (the press 97, one hand 46, two 0, the stand 150 and 144, no pose held over 0.30 s); B also keeps the head's speed by hand down (0.52 m/s on the scorecard; C14 by hand 72% on 96 falls) but 128 of 150 stand under a press of 300 N (98) and two blows of 160 N*s rest after 5.0 and 6.4 s. The forward dive is the stagger's to answer, before the fall begins (the arms' reaction to a shove while the body still stands: R4's reflexes and R5's reactions). Not chosen: braced arms from the fall's start (C14 by hand 83%, but more head strikes and longer rests, decision 55). **Confirmed under the owner's delegation of 28 November (night): not yet, R3 stays at 0.** The owner's own rule for it (on only if the head strikes and C14 are better and nothing is worse than the plan's bounds) is not met: C14 by hand 44% against 61% on 96 falls, C16 by hand 5.38 against 4.16 m/s, and the cover after a hit while rising later (with decision 83's crouch on, A brings the cover's first forearm after 0.6 s in 30 of 70 hits against 5 without it, window 4). The falls after an attempt given up have the crouch's own soft fall since 83; a standing body's fall waits for arms that answer before the fall begins (R4's reflexes, R5). Not chosen: A now; `fall.head` alone. (Closed on 29 November 2026 by decision 100: not switched on; L5 builds the landing anew.) |
| 59 | How a get-up under way is lowered when the body is afraid and the player comes near (R10, step 5; C33: lowered, not dropped) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, reversible; to confirm (28 November 2026, the owner away; `docs/testing.md`, "R10"):** the get-up's clip runs back, led as it rose, to where the attempt began, at 0.7 of its pace (`behaviour.lower_rate`), its pace turned from forward to back over 0.3 s (`lower_turn_s`) and lowered where the clip's pelvis would come down faster than 0.8 m/s (`lower_max_mps`), then the attempt is given up (`ESandboxGiveUp::Afraid`) and the world's pull let go over 1.5 s (`lower_release_s`); a body that hangs on the world's pull near the floor as it is run back ends there. On the three lowering scenarios the pelvis comes down at 0.14 to 0.90 m/s and the head at 0.82 to 1.17; on the stand of 150 with a viewer 0.94 and 1.86 at most (50 attempts turned back; 1.02 before `lower_max_mps`). Not chosen: the plan's "given up at once, the world let go over `getup.carry_release_s`, the muscles lower it" (measured as the lowering ended by the pelvis's or the chest's height: the head of a kneeling body at 1.4 to 2.9 m/s); run back to the clip's own start (a body that began sitting against the chair was lost, 3.1 m/s); a slower run back (0.4 or 0.5: the rise's pelvis 1.10 to 1.19 m/s, the head up to 2.0) |
| 60 | C33's "an attempt given up within 0.5 s" for a lowered attempt | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** read as turned back within 0.5 s (it stops rising and goes down 0.16 s after the player comes near, `perception.react_s` and a frame); the attempt is given up formally when its lowering ends, 0.6 to 2.5 s later (`control.behaviour.lowerings`). Not chosen: given up within 0.5 s with the body dropped from there (decision 59) |
| 61 | The protective pose (`poses.protect_head`), the sample's poses read first (R10, step 5) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** written as joint angles (both forearms over the face and the head, the knees drawn up, the chin in; the arms of four tried on a pinned body, `Saved\Films\r10_pose_*`), held lying by muscles of its own (spine 200, neck 40, arms 120, legs 200 N*m/rad, damping 0.15 s), in over 0.5 s. The sample's `M_ragdoll_poses_injured` and `_OnGround` read frame by frame have a hand at the face and the other across the chest, or both hands at the face standing bent, not both forearms over a lying head: not used. Not chosen: a clip pack (the owner's, with its price and licence); the lying state's own muscles (arms 6, legs 10 N*m/rad: the pose would not show) |
| 62 | Fear's and staying down's values (R10, steps 4 and 5) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** 0.02 a N*s of a contact's hit (50 N*s fill it), 0.2 a threat, gone in a straight line over 15 s (decision 41's proposal); afraid from 0.2 (a fall by a blow of 200 N*s stays afraid 12 s); near within 120 cm over the floor of the nearest body, no longer near beyond 150; up again `getup.rest_s` after the player has gone. Not chosen: afraid at any fear above 0 (a slap's 0.14 would keep the body down 15 s); near measured from the pelvis alone (a player at the feet of a lying body would be 1.4 m away) |
| 63 | Two users of one arm before the arbiter (step 3): R2's held arm and R10's lowering | **Confirmed by the owner on 28 November 2026** (until step 3's arbiter). **Taken for the owner, to confirm:** while a get-up is lowered the held arm is not answered (it goes with the body; the hand still holds it). Answered, it turned the upper arm's target over by 159 degrees in a frame (`protect_phase_lowering_hold`). Step 3 gives the arm to one of the two by priority. Not chosen: the lowering waits while an arm is held (a hold would keep an afraid body rising) |
| 64 | Who the player is for the body (R10, step 1) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** the head (the camera on the desktop, as section 8 has it; the headset's head) and the player's capsule are viewers; distances over the floor to the nearest body of the character; the session tells the head always (only while a recording runs if it records, as the hands); a recording keeps the head with each frame's targets, all frames or none. Not chosen: the head only while the body perceives (`-Perception`): a behaviour would then depend on a switch of looking |
| 65 | Step 6 now (C34; decision 45's lines: 10 N*s on the head, 40 on the trunk, the groin and the legs) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** `behaviour.protect` covers the struck place for 3 s (`protect_hold_s`, not set by any decision) after a hit on it while lying or rising (the head, the trunk, the groin as the pelvis struck from the front, a leg; each by its own pose), and gives the attempt up; C34 met for the head, the trunk, the groin and a leg struck lying, not for a leg struck kneeling (1.07 s, it falls first); a press of 300 N rising sums 40 N*s too and counts (the body's own sum, as decision 45 says); the world's pull then goes over the get-up's own 0.4 s (a hit takes authority away; a kneeling body falls onto its face before it covers, the head at 1.90 m/s; at 1.5 s 1.83, at 3 s 1.13, measured and not taken). Not chosen: the head alone (built first, 06:20; the other places the same morning); presses left out of the sum (a rule of its own, not decision 45's) |
| 66 | A session's seed (R10, step 2) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** from a counter of the sessions' own in `Saved\Play\session_seed.txt` (1 the first), said in the log and written into the scenario that replays each recording. Not chosen: the clock (never read in simulation code); a seed asked for by `play.ps1` (left for when something draws) |
| 68 | How a command reaches the body before the keys and buttons (R10, step 8 in part; decision 42) | **Confirmed by the owner on 28 November 2026.** **Taken for the owner, to confirm:** the console's `Sandbox.Command get_up\|stop` in any session and as a scenario's `console` event (no event type of its own), and the desktop's keys U and J that send it, told to every body of the world, kept in a session's recording at its frame and replayed; `get_up` refused while the body stands, falls, is held by two hands, is pressed down or held up; an attempt given up or a cover after a hit interrupts it, ended after `command_tries` (3); the first attempt for it waits `command_react_s` (0.3 s, a spoken word) from the command and for the body to lie still `perception.react_s`, later ones rest as always; `stop` ends it; `give_hand` and the controllers' face buttons come next. Not chosen: a `command` event type now (the console event does the same) |
| 67 | Which of R10's switches go on, after the videos (`Saved\Films\r10_staydown_lying`, `r10_staydown_rise`, `r10_protect_hit`, each `pair.mp4`, the switch at 0 on the left) | **Decided by the owner on 28 November 2026: all four on** (`behaviour.fear`, `stay_down`, `protect`, `commands` 1 in `Config/Tuning/body.json`; switched on that morning, `docs/testing.md`, "R10 switched on"). **For the owner (not taken), as it was put:** `behaviour.fear` with `behaviour.stay_down` (C33 met on three seeds; with all three on and no player near, the push matrix and the stand keep every hash and the knockdowns their figures; with them on, a session's desktop camera near a fallen body keeps it down while it is afraid), and `behaviour.protect` (the head, the trunk, the groin, a leg; videos `r10_protect_trunk`, `r10_protect_legs` too), and `behaviour.commands` (the console and the keys U and J; it acts only when told: with it on alone the suite keeps 204 hashes of 205, `command_refused_off` the one that moves, as it must; videos `r10_command_get_up`, `r10_command_lowering_up`, each `film.mp4`). Recommended: all three, after the videos. Nothing is switched on |
| 69 | Which of the controllers' face buttons give the commands in the headset (decision 42: "two or three of the face buttons for get_up, give_hand and stop") | **Taken under the owner's delegation of 28 November (the owner's own proposal for A and B):** the right controller's first face button (A of the Touch profile) `get_up`, its second (B) `stop`, the left controller's first (X) `give_hand`, once a press, through the console command the desktop's keys send (U, J, H), kept in a recording at its frame; the controller pressed buzzes for 0.08 s at 0.5 (`tools.headset.command_buzz_*`) so that a press is felt (no text can be read in the headset). Checked on the made-up headset (`face_buttons_reach_the_body`, the walk's ninth check) and in its replay; the physical buttons on the PS VR2 controllers are SteamVR's binding, to be seen in the owner's session. Not chosen: the triggers (they reach the input but a person curls them while punching); a button held for a time (slower, and nothing to read in the headset); the left controller for stop (the stop has to be at hand right after get_up) |
| 70 | The arbiter of limbs (R10, step 3): how much of it now | **Taken under the owner's delegation of 28 November:** `FSandboxLimbClaims` with the plan's priorities and a scenario's own targets first; every user's ask made from its own state each tick and recorded (`control.behaviour.limbs`); one rule moved into it, decision 63's (the held arm not answered while a get-up is lowered: protection holds the arm); a user that loses its arm to one that places it itself does not write over that one's target (the independent reading's find). Every hash kept (the suite with R3's A on too). Not chosen: every user asking through it at once (the catch, the steps, the guard would each move by rules not yet measured on their own callers, `CLAUDE.md`'s path several features share); the catch and the cover sharing the arms by priority now (R3 is off, decision 58) |
| 71 | `give_hand` (step 8's rest, decision 47): how the body offers its hand, and what a helping pull is | **Taken under the owner's delegation of 28 November:** told to a body that lies, it reaches the arm of the nearer shoulder, `command_react_s` (0.3 s) after the command, for the player's nearest open hand within 90 cm of that shoulder, and keeps to that hand, for 6 s, held by muscles of its own (120 N*m/rad; the lying arm's 6 would not lift it), placed as R3's catch places an arm and let go from its last target with the chest; it does not begin a get-up meanwhile; once a hand takes hold of that arm, it gets up on it `command_react_s` later, still or not, that arm left to the clip and the hand (not answered as a held arm); a hand that pulls within 60 degrees of straight up is a help and does not slow the clip, one that pulls down or along the floor is a hold as ever. The player's hands are told to a body that does not perceive (nothing but `give_hand` reads them then; every hash kept). Behind `behaviour.give_hand`, **switched on for the owner's headset session (1 in the files, 28 November 11:30)**: it acts only when told, every other hash as with it at 0, its scenarios pass (`docs/testing.md`, "R10, step 8's rest"); one line takes it back (`Sandbox.Tune behaviour.give_hand=0`). Not chosen: "along the clip's way" read from the clip's own motion (each clip, each moment; the vertical is what every get-up clip does); the held arm's answer kept for the helping hand (its yield placed the arm by a reach's pole toward a hand 1 m up and turned it over by 156 to 174 degrees, `offer_phase_hold`, `command_give_hand_lying`); the arm reaching in the tick after the command (C39's reaction is 0.2 to 1.0 s) |
| 72 | R10's step 7, the struggle: decision 44 asks that about half of the attempts free the body from two hands that drag it at walking pace, by the grip's own rules (45 cm behind for 0.25 s, 450 N for 0.1 s); built (behind `behaviour.struggle`, 0) and measured, it frees none within C25's bound: two hands of 300 N drag a body the floor holds back with at most its friction (about 540 N), what the muscles do between the body's parts changes neither, and a yank that brings a grip to 450 N needs torque jumps of 600 N*m and more (`docs/testing.md`, "R10, step 7") | **For the owner (not taken):** (a) **recommended**: a grip's own rule eased for a limb that struggles (its 45 cm behind to about 25 for that limb, while the body tells it struggles), the body's torques kept human and the share of attempts that free it tuned on three seeds as decision 44 says; the body tells "struggling" as an event and whoever knows both sides (the run, the session) hands it to the hand, so the modules stay apart; (b) C25's bound lifted for the struggle's yank (a body that frees itself with jumps of 700 to 1450 N*m, 50 to 110 J gained: violent); (c) the struggle as it is: visible resistance (the knees up, the heels in, the arms pulled in) that never frees, the player letting go; (d) weaker player's hands while they drag (then two hands drag a lying body barely or not at all). **Measured again at R10's gate (28 November, 12:50), after decision 73** (a leg a hand takes hold of is no longer covered, so the struggle reaches the legs): on twenty seeds it is drawn in 9 of 20 drags by the ankles and 9 of 20 by the wrists; by the ankles every attempt frees the body (both grips slip by their own rule 0.73 s into the struggle, command jumps up to 225 N*m, within C25; standing 4.6 to 5.8 s later), by the wrists none; 9 of 18 attempts in all, decision 44's half; with it off no grip slips. So a fifth option, **(e), now recommended**: the struggle switched on as it is (`behaviour.struggle` 1): the legs free the body, the arms do not, the torques within C25. Measured on (13:00): drawn in to 25 and 45 cm the limbs turned over by 152 to 162 degrees as they were let go into the protective pose (`command_refused_held`, `getup_drag_ankles_crouch`); drawn in to 45 and 70 cm (now the files' values, the struggle still at 0) no step but a get-up's start's (largest 94 degrees; the files' own 102) and 67 on a thigh as an attempt begins, command jumps up to 287 N*m, the suite passing (but the five that switch it on themselves), 9 of 9 by the ankles and 0 of 9 by the wrists freed on twenty seeds, the stand held by two hands 0 of 150 pulled free (decision 13), 145 standing in the end as with it off; video `Saved\Films\r10_struggle_ankles_pair` (`docs/testing.md`, "The struggle switched on"). One line switches it on (`Sandbox.Tune behaviour.struggle=1`). **Taken under the owner's delegation of 28 November (night): (e), on in the files** (`behaviour.struggle` 1; baseline before `w5_session`, after `w5_d72`). Measured again on the body with decisions 79 and 83 (`docs/testing.md`, the fifth window's section): the suite 220 of 220, eight drags moved and nothing else (the five scenarios that switch it on themselves expect no tuning change now, and the two still drags switch it off themselves, keeping their hashes); the push matrix, the knockdowns by blows and by hand, the 93 pulls, the compliance table and the scorecard as at 0; the stands on three seeds plain, with a viewer, pressed and held by one hand every figure as at 0, held by two hands none pulled free (decision 13's at most 5), 148 of 150 standing in the end against 149 and one grip off by itself against none; on twenty seeds drawn in 9 of 20 drags by the ankles and 9 of 20 by the wrists, by the ankles every attempt frees the body before the hands let go, by the wrists none, the largest command jump 289 N*m (C25's 439). Video `Saved\Films\w5_d72_ankles\pair.mp4` (0 on the left): on the right the legs kick free of the hands and the body rolls and stands. Not chosen: (a) (a grip's rule eased for the limb that struggles: the hand's own rules would then depend on what the body does); (b), (c), (d) as above |
| 73 | A leg covered for a press of the hands that take hold of it (R10's gate, C35; 28 November): two hands that close on the ankles press 40.6 N*s into the feet before their grips close, and the leg was covered for 3 s with every limb the cover's, so a struggle never reached the legs | **Taken under the owner's delegation of 28 November:** `behaviour.protect_held_leg` 1: a leg's cover begins 0.15 s after its hit (`protect_leg_wait_s`) and not at all if a hand takes hold of a leg meanwhile; a leg's cover is let go when a hand takes hold of a leg (only a hold taken since the hit, or since the cover began, answers; a cover begun on another place during the wait keeps the arms; no get-up begins during the wait: the second reading). At 0 every hash kept; on, six scenarios move and no stand's run (`docs/testing.md`), C34 for a leg struck kneeling met (0.56 s instead of 1.07), C25 as before. One line takes it back (`Sandbox.Tune behaviour.protect_held_leg=0`). Not chosen: a grip's own press left out of what is felt (the body does not know a hand from a blow until the grab is told, 0.11 s later); the protect line raised for the legs (a kick at a lying leg would no longer be covered); scripted hands that come slowly (the headset's hands go into what they reach for) |
| 74 | C39's slow four (R10's gate; 28 November): an afraid body told `get_up` with the player near let its cover go in the command's own tick (no reaction), and its first motion was counted only from the get-up, which waited for it to lie still after the cover: 1.11 to 1.74 s in four of the 150 | **Taken under the owner's delegation of 28 November:** `behaviour.command_cover_react` 1: a `get_up` or a `give_hand` lets the protective pose go `command_react_s` (0.3 s) after it is told, and that is the command's first change of a target (C39's own words; `cover_let_go_s`); the wish to stay down itself is set aside at once, so no get-up is turned back for it (the second reading found one turned back again 0.15 s after the command had stopped its lowering). At 0 every hash kept; on, the nine scenarios of commands and offers move (`command_get_up_near`'s get-up begins at 5.27 s instead of 4.97, its window widened to 5.5), the stand with a viewer and `get_up`: 150 of 150 answer in 0.30 s (146 within 1.0 s before), 94 at the first attempt (92), 149 standing in the end (150: one body by the chair stood at 39.0 s and stepped at 39.6, the trial's end). One line takes it back (`Sandbox.Tune behaviour.command_cover_react=0`). Not chosen: the first motion counted from the cover without the reaction (0 s, faster than a person); the rest after the cover shortened (it was put there for a 99-degree target step) |
| 75 | The audit (28 November, the owner away; `docs/recon/audit_plan.md`): how the new check of the documents, `Tools\check-links.ps1`, treats a name that is no longer in the code, Config/Tuning or Scenarios but is right where it is written (a journal's day, a decision, a plan's proposal) | **Taken under the owner's delegation of 28 November:** a document lists such names itself, once, in a comment the checker reads (`<!-- removed: ... -->` for what was taken out, `<!-- planned: ... -->` for what a plan proposes, `<!-- not-names: ... -->` for a word that only looks like a scenario, a recording's or a label's name; wildcards allowed), and a living text that calls such a name live is put right instead; `docs/recon/` is the archive of plans as they were, and only its links and anchors are held. Not chosen: one list of removed names for the whole repo (the owner's task asks that a document name its own); no exemption at all (`docs/testing.md`, the journal, names some 200 values and scenarios of its days that are gone); the archive held whole (every plan names what its own part later took out) |
| 76 | The player's hands (placed by the owner on 28 November after the audit, section 8, item 4): which mesh | **Taken under the owner's delegation of 28 November:** the engine's own XR mannequin hands (`SKM_MannyXR_left`, `SKM_MannyXR_right`, template pack `XRMannequins`: rigged left and right hands with every finger's bones, free with the engine, on this machine), copied by script, their Animation Blueprint left out; the fingers posed by our own C++. Not chosen: the MetaHuman's hands (the skin matches the NPC's, but they are part of a whole body's mesh and would have to be cut out); a hand bought or downloaded (nothing paid without the owner's word, and a third-party licence to read); drawing fingers on the sphere (not a hand) |
| 77 | The audit: where the dated history goes that `docs/PRD.md`'s Status carried | **Taken under the owner's delegation of 28 November:** into the milestone sections of `docs/PRD.md` (M2 to M4 as before, and a new section "R2, R3 and R10 as built (26 to 28 November 2026)" for the parts that cross milestones), with the figures in `docs/testing.md`; Status keeps the state now in a row a milestone or track, what waits for the owner and the body's and the runs' figures. Not chosen: the history deleted (the owner's task keeps it); split between M3 and M4 (the R parts cross them); a history block under Status (Status would grow again) |
| 78 | The audit: which switches of the register (`docs/recon/audit_switches.md`) are taken out, and which switches that are on become the behaviour itself | **Taken under the owner's delegation of 28 November, by the owner's four conditions:** taken out `balance.ankle_side_gain` (made things worse in M3, named by nothing later) and `behaviour.lower_end_cm` (decision 59's heights turned down, confirmed); folded `getup.hold_by_body` and `getup.hit_by_impulse` (switched on by the owner's decisions 32 and 35; their 0 branches, R1's hold and the threshold that gave an attempt up, are the options decisions 14 and 20 turned down). Every hash of `audit_before` kept; all four come back from `c79519c`. Everything else stays, as a candidate with a recommendation where it fails a condition (the register's last section). Not chosen: `fall.catch_back` taken out (it meets the conditions alone, but it belongs to R3's catch, whose decision 58 is open); R10's four switches folded (on by the owner's decision 67, but its videos wait for the owner's look); the switches on under the delegation folded (71, 73, 74: the owner's rule keeps them); `getup.roll`, the fits, the drag and the held arm folded (their 0 branches are named by later parts or better on a criterion) |
| 79 | The two breaches of the authority rule the audit found (`docs/testing.md`, "The audit"): a hit that makes a rising body cover itself gives the attempt up before the hit takes the world's pull, and the pull after an attempt given up afraid fades over `behaviour.lower_release_s` (1.5 s) into Lying, where no hit takes it; with them, the marks of a give-up that may reach the next attempt (the owner's task of 28 November, evening: one switch at 0, measured, a recommendation) | **For the owner (not taken; the switch at 0 in the files, every hash of `audit_before` kept). Recommended: (a).** Built behind `getup.strict_release`: 1, a covering hit takes the pull by its impulse before the attempt is given up (decision 20's arithmetic, `TakeCarryByHit`), a hit takes the pull the same way while it fades after any attempt in any state, and the marks of a give-up are cleared as an attempt begins; 2, also a lying body lets what is left go over `getup.carry_release_s`. Measured (`docs/testing.md`, "The authority after an attempt"): at 1 the world's pull on a body felled by a covering blow goes from peaks of 2.5 to 3.0 body weights in Falling (`getup_hit_strong`, `getup_phase_*_hit`) to none, the covers come 0.07 s sooner, ten scenarios move and two fail on their head's 2.0 m/s alone (2.13 and 2.08 m/s against 1.90 and 1.95: the world had been lowering the body); the viewer's and the command's stands keep every hash, held by one hand 19 of 150 runs move and every figure stays, the stand on three seeds and the scorecard as at 0. At 2 the lowered body's head comes down at 2.36 m/s on seed 1 (1.86 at 0), over C33's 2.0. On 90 hits while rising (five moments, head, chest and thigh, two ways, 15, 50 and 120 N*s; 70 of them covered): at 0 the world holds the body falling from a covering hit with a peak of 2.25 body weights in the median, and the head comes down faster than 2.0 m/s in 44 of 70 already; at 1 the peak is 0.61 in the median (none after the blows of 120 N*s, 0.84 after 50), the head over 2.0 in 52 and over C16's 3.2 for blows in 15 (7 at 0), 13 of them after 120 N*s (the head's median there 3.14 m/s against 2.41); R3's catch reaches these falls: with decision 58's A on as well, the head's median is 1.84 m/s at 0 and 2.06 at 1, over 3.2 in 5 and 10 of 70 (7 and 15 without), every body stands, but the cover comes later (0.59 to 0.87 s in the median, C34's 0.6, the catching arm first, as decision 58 found); `fall.head` alone lowers the median a little (2.17 and 2.36), `fall.curl` not at all. The cost of (a) is the hard landing after a strong blow while rising, which the body's own fall from a crouch is to answer (R3's catch, R6), not the world. Options: (a) 1, those two scenarios held to C16's figure for blows (under 3.2 m/s) instead of the one by hand (2.0); (b) 2, the letter of the rule (a lying body's budget 0), C33's head over its limit until the muscles lower a sitting trunk (R6); (c) 1 with the body's own muscles keeping the head under 2.0: tried by `-Tune` on the two scenarios, the cover's neck at 120 N*m/rad (40) changes nothing (2.09 and 2.11 m/s), its trunk at 400 (200) brings the heads to 1.95 and 1.99 m/s, on the edge of the limit and for every cover, lying too; on the 90 hits the trunk at 400 or 800 and the neck at 120 change nothing (over 3.2 m/s in 15 to 19 of 70): the two scenarios were luck (not taken); (d) left at 0. Videos: `Saved\Films\w3_strict_trunk\pair.mp4`, `w3_strict_strong\pair.mp4`, `w3_strict_hard\pair.mp4` (the hardest of the 90: 120 N*s into the chest kneeling, the head 1.93 against 4.81 m/s; 0 on the left), `w3_strict_hard_r3a\pair.mp4` (the same at 1, without and with A), and https://claude.ai/artifact/TJ2vJpkxX91SnU5azFpEtH. **Taken under the owner's delegation of 28 November (night), with decision 83: (a), level 1 in the files** (`getup.strict_release` 1 and `fall.crouch` 1; the baseline before, `w5_before`; `docs/testing.md`, "The session in the headset made ready"). With both on: the suite 220 of 220, the twelve hits while rising moved and nothing else; the push matrix, the knockdowns (by blows and by hand), the grab's 93 pulls and the compliance table with every run's hashes the same; the scorecard every row the same; the stands on three seeds every figure as at 0 (plain 150 standing, 143 at the first attempt; a viewer at 70 cm 150, 92, none begun afraid, the heads 1.86, 0.89 and 0.64 m/s; pressed by 300 N 149, 91, 34, 32 and 32 stood under it; one hand 149, 33, 11, 12 and 10 pulled free; two hands 149, none). The cost, written: on the 90 hits while rising the head comes down faster than 3.2 m/s in 11 of 70 against 7 at 0, every one after 120 N*s, where the world had held the falling body; the median 2.07 m/s against 2.29, over 2.0 in 36 against 44. Not chosen: (b) (C33's head over 2.0 m/s); (c) (luck); (d), the breach of decision 2 kept; 83 alone (the best heads, 1.96 m/s, 31 and 1, with the world pulling a falling body at up to 2.25 body weights in the median, against decision 2). Video `Saved\Films\w5_d7983_trunk\pair.mp4` (`protect_hit_rising_trunk`, 0 on the left) |
| 80 | The player's visible hands (section 8, item 4, decision 76): how the mesh is laid on the hand and how its fingers are posed | **Taken under the owner's delegation of 28 November:** the XR mannequin's Manny hands copied by `Tools\fetch-stock-content.ps1` (27 files: the two meshes, their skeleton and LOD settings, the materials, Manny's textures; the pack's Animation Blueprint, Blueprint, animations and Quinn's hands left out); laid by their bones, not by numbers read off the asset (`FSandboxHandRig`: along the fingers from the wrist to the middle knuckle, toward the thumb from the little knuckle to the index's), the wrist 4.5 cm behind the hand's centre so that the fingertips are where the plate's front edge is; the fingers posed by our own C++ on a `UPoseableMeshComponent`, each joint about its own hinge (across its segment and the palm's normal; the thumb toward a point in front of the middle knuckle), open 22, 14 and 8 degrees straighter than the mesh's relaxed reference pose, a fist 65, 85 and 55 degrees bent, following the grip over 0.12 s; no collision. Behind `effectors.hand.mesh`, **0 in the files; recommended on for the owner's session** (every hash of the suite the same at 1, 220 runs; `play.ps1 -VR -Tune "effectors.hand.mesh=1,effectors.hand.mesh_wrap=1"`). Not chosen: the pack's own grasp animation as the fist (one side only, mirrored by a table of the pack's, and read through its Animation Blueprint); the reference pose as the open hand (a relaxed half-curl a flat plate does not cover); the thumb bent toward the palm's normal alone (it pointed at the other hand). **Confirmed under the owner's delegation of 28 November (night): on in the files** (`effectors.hand.mesh` 1) for the owner's session in the headset; the suite's 220 hashes those of `w5_before` |
| 81 | Fingers around what a grab holds (section 8, item 4) | **Taken under the owner's delegation of 28 November:** while a hand holds a body each finger closes only as far as it can without its middle and last joints, its tip and the middles between them, as balls of 0.9 cm, lying in the held body (`FBodyInstance::OverlapTest` on that body alone: a query that reads only), found by six halvings; a finger already on the body stays open; told once a grab in the log. Behind `effectors.hand.mesh_wrap`, 0 in the files, recommended on with the mesh (every hash the same with both at 1). A held forearm: the four fingers close to 0.51 to 0.54 of a fist around it, the thumb stays open. Not chosen: the fingers' own bodies (contacts the hand's cap does not bound, section 8's risk); a scene query of the whole world (a finger stops on the held body, not on the floor beside it); the handle of a thing treated apart (the handle is part of the thing's body, and the same query finds it). **Confirmed under the owner's delegation of 28 November (night): on in the files** (`effectors.hand.mesh_wrap` 1), with the mesh |
| 82 | The hand's bodies fitted to the visible hand (section 8, item 4: "the physics of the fist and the palm fitted to the visible hand behind a switch of its own, at 0 first, then measured") | **Taken under the owner's delegation of 28 November: kept at 0, the files' ball and plate stay.** Built behind `effectors.hand.mesh_fit`: the sizes from the mesh's bones as the hand is made (the fist's box with 1 cm of flesh laid on the ball, the ball of its volume; the open hand's box the plate). Measured (`docs/testing.md`, "The player's visible hands"): the fitted ball is 4.61 cm (the files' 4.5), the mesh's fist then lies 0.25 cm from where `mesh_wrist_back_cm` 4.5 puts it, so the fist already fits; the plate becomes 21.3 by 11.1 by 4.6 cm (18 by 9 by 3), and with it 80 of the suite's 220 scenarios move, two fail (`getup_drag_wrists_rise`: scripted hands that close at a point of the world miss the wrists; `grab_pull_standing`: the body falls), the replay of the three takes holds one of three to its session (a first touch on `spine_04` instead of `spine_02`, the changes of state two frames later), the walk's hands fall 10.1 cm behind their targets; the grab's 93 pulls pass (two fall, one before), the hand's lag the same. Not chosen: on now (the hand's shape is what every blow and grab the owner has felt was made with; a new one is for the owner's session in the headset first, and the scripted scenarios are written for the old one, `docs/pitfalls.md`, hands); only the plate lengthened to the open mesh (the same kind of change, measured with the rest). **Confirmed under the owner's delegation of 28 November (night): stays 0** until the owner has felt the visible hand in the headset |
| 83 | The fall from a crouch after an attempt given up (the owner's task of 28 November, late evening; the gap decision 79's measurements found: on 90 hits while rising the head comes down faster than 2.0 m/s in 44 of 70 already at `getup.strict_release` 0, at 1 after 120 N*s at 3.11 m/s in the median, up to 4.8): the body's own soft fall, by its muscles, without the world | **Built under the owner's delegation behind `fall.crouch`, 0 in the files; switching it on is the owner's: recommended (a), on.** A fall that follows an attempt given up to cover a struck place begins R3's fall run whatever R3's switches say, and in it: the head's turn and the braced neck (item c: the chin in going backward), the sit going backward (item e), `poses.fall_crouch` on top of the cover's pose (the back rounded, the chin in, the hips and knees folded), and for a cover of the trunk, the groin or a leg one arm to the floor (item b's catch, a fall backward too, with item f's palm) while the other keeps the cover; a head's cover keeps both forearms (C34 asks both for the head). Measured (`docs/testing.md`, "The fall from a crouch"; `docs/recon/window4/crouch_hits.ps1`): on the 90 hits, the head's speed down in the median, over 2.0 m/s and over 3.2 of 70: at 0 2.29, 44, 7 without it and 1.96, 31, 1 with it (after 120 N*s 2.40 and 6 against 2.03 and 0); at 1 2.48, 52, 15 and 2.07, 36, 11 (after 15 and 50 N*s at 1: 2.81 and 2.22 against 1.90 and 1.67 in the median, none over 3.2; after 120 N*s 3.11 and 13 against 2.84 and 11, the largest 4.81 against 5.34); the cover's first forearm in 0.47 s in the median either way, every body standing, the largest command jump 353 N*m (356; C25's 439); the suite 220 of 220 with it, 12 scenarios moved (every one a hit while rising); the stand with a viewer at 70 cm on three seeds every figure the same; video `Saved\Films\w4_crouch_head\pair.mp4` (50 N*s on the head kneeling: 2.89 against 1.72 m/s), `w4_crouch_trunk\pair.mp4` (50 N*s into the chest from behind: one hand to the floor, the body folds onto its knees and forearms; 2.21 against 1.67 m/s) and `w4_crouch_hard\pair.mp4` (the hardest, at 1: 4.81 against 4.93). Not reached by the muscles: the strong blow at level 1, where only the world held the body: six variants on its 30 hits (the neck braced twice as much, the back rounded 10 degrees more, the catch's cap doubled, a shorter reach, a quicker catch, the hips and knees folded twice as much) and the propping arm's way held after it begins (the catch let go when a kneeling body's way turned) left 10 or 11 over 3.2. Not chosen: (b) one arm to the floor in a head's cover too (measured: `protect_hit_rising_head`'s second forearm came after 1.48 s, C34's 0.6); (c) the same fall after an attempt given up afraid as well (measured on the stand with a viewer: the lowered head came down faster, 1.90, 1.18 and 0.94 m/s against 1.86, 0.89 and 0.64, and one body of 150 did not stand: the lowering is a body let down by its clip, not a fall); (d) left at 0. With decision 79's (a) it makes the cost of level 1 smaller after 15 and 50 N*s and leaves the strong blow's hard landing, which R6's life on the floor and R4's softer body are to answer. Beside decision 58's A on the same hits: A alone gives the head 1.83 m/s in the median and 5 over 3.2 at level 0 but the cover late (0.59 s in the median, 32 of 70 after 0.6 s), the crouch alone 1.96 and 1 with the cover in 0.47 s (5 late): these falls get about A's heads without A's late cover; pressed and held stands on three seeds the same off and on (one hand: 33 and 32 of 150 pulled free). With decision 79's level 1 as well, the suite is 220 of 220: the two scenarios level 1 alone fails on the head's 2.0 m/s pass, `protect_hit_rising_head` at 1.36 m/s (2.13 at 1 alone, 1.90 at 0) and `_trunk` at 1.49 (2.08, 1.95); so 79's (a) and 83's (a) together are recommended. **Taken under the owner's delegation of 28 November (night): (a), on in the files, with decision 79's (a)** (the measurements there) |
| 84 | The kick in the headset by a button (FR-46, M4's rest, part 5; the owner's task: the button under the delegation, the left controller's Y free, A, B and X the commands) | **Taken under the owner's delegation, behind `tools.headset.kick`, 0 in the files:** the desktop's kicking foot (`tools.kick.*`, `effectors.foot`, made last of the headset's effectors so that the others are made as before) rests under the head, `tools.headset.kick_rest_forward_cm` (0) ahead of it, inside the player's body (radius 22 cm); the left controller's second face button (Y on the Touch profile the PS VR2 controllers answer as; Index's B) sends it once a press at what the head looks at (the desktop's line of sight, `TraceAim`), or straight ahead if it looks at nothing, through it and back at the kick's speed; the left controller buzzes as for X. Checked on the made-up headset (`record-replay.ps1 -Walk -Tune "tools.headset.kick=1"`): the stand-in presses Y for six frames before its walk, the foot meets the character's head at 9.16 m/s and fells it, the walk's tenth check `y_kicks` passes, the replay holds 18 of 18 comparisons with the foot's (its first touch, 80 N*s, 9.16 m/s); at 0 the walk has its nine checks and no foot. Not run in the headset (not delegated). Not chosen: the foot where the desktop rests it, 20 cm ahead (measured: it pressed on what the player walked into, 1195 N*s over the walk against 80 with it inside the body); the kick aimed at the nearest leg (the desktop aims by the line of sight, decisions 26 to 28, and a person looks at what they kick); the kick by the stick or by a swing of the controller (the sticks move and turn the player, decision 25; a swing is the hand's). **Confirmed under the owner's delegation of 28 November (night): on in the files** (`tools.headset.kick` 1) for the owner's session; the walk's tenth check `y_kicks` |
| 85 | The pull table as a tool (C28, C29; `docs/PRD.md`, M4's rest: `Tools\grab-pulls.ps1` with an outcome for every pull) | **Taken under the owner's delegation:** every pull's outcome named as the push matrix names a push's (stood; held, a step needed and none taken; stepped, a foot carried `-StepMinCm` 10 cm or more, the controller's own steps whatever their length and its regroups not; fell; shorter hops counted as shuffles), the first foot's lift after the pull began (C29's `step_lift_s`) and the centre of mass's least margin to the support, and a line after the verdict, `PULL TABLE`: the outcomes by speed, C29's rule (no fall in a pull along the floor at `-AlongMaxMps` 1 m/s or less) with the lifts against C29's 0.20 to 0.45 s, and C28's fast row (what fell, by body and direction); the rule fails the run only with `-Enforce`: the table is a measure until R4's body (decision 4), and C28's directions are the owner's to set after seeing it (as decision 43 left the sweep table). Today's body (`docs/testing.md`, "The pull table"): 1 m/s 9 stood and 22 stepped, 2 m/s 11 and 20, 4 m/s 11, 19 and 1 fell (the upper arm pulled back); along the floor at 1 m/s 0 of 17 fell, a foot lifted in 16 at 0.39 s in the median, 8 within 0.20 to 0.45 s. Not chosen: the rule in the verdict now (a table to be set on R4's body would fail or pass by today's); C28's `arm_lead_s` and the elbow's opening now (they need the hand's and the chest's path frame by frame, which no run writes yet). **Confirmed under the owner's delegation of 28 November (night), with C28's directions set:** the table stays a measure (no `-Enforce` in any check) until R4's body, whose new tables it is (decision 4); C28's fast row is judged on every direction the tool pulls (left, front, back, up, down at 4 m/s), and R4 is to show for each of them that the arm gives toward the pull before the trunk follows and that a fall, when it comes, comes from losing the feet, not from a stiff arm levering the trunk; how many of the fast row fall is not fixed beforehand (decision 43 leaves the outcome to the mechanics). Not chosen: only the outward and backward yanks (the directions a person yanks an arm most, but a table that judges two of five leaves the rest unseen); a count of falls set now on today's body (1 of 31). (Since 29 November 2026: R4 is put off until after L8, decision 103; the pull table stays a measure until then.) |
| 86 | A new take in the headset while the player stands where the character is put back (found by the made-up headset's route in the room, `play.ps1 -Demo -Walk -Room`, the fifth window of 28 November: the character put 7.3 cm from the player's body, thrown 155 cm, lying) | **Taken under the owner's delegation of 28 November (night): (a), a take puts the player back where the session first put them**, the head at arm's length before the character and facing it, the hands made anew at their controllers there with no catch-up, the view black at once and clearing evenly over `tools.headset.take_fade_s` (0.3 s): a take begins as the session began. After it the route's player's body is 76 cm from the new character, which stands 0.7 cm from where it was put. Not chosen: (b) put back only when the player's body would lie within reach of the character (a take that sometimes moves the player and sometimes not); (c) the character put back clear of the player (a take whose start depends on where the player walked, and its replay with it); (d) as it was |
| 87 | The audit's candidates for removal (`docs/recon/audit_switches.md`, "What the audit did with it": each the owner's to take out) | **Taken under the owner's delegation of 28 November (night).** Taken out, every hash kept (the files had the kept branch): `getup.hold_chain_falloff` and `getup.hold_sum` (decision 31's alternatives, never chosen, confirmed above; `FSandboxCarry::ChainHolds` lost its falloff and its unit test the falloff's cases), and `getup.hit_overflow`'s 0 branch (decision 34, confirmed above: what a blow takes beyond the whole share is owed, always). Kept, each with its reason: `fall.catch_back` and `fall.aim` with its nine values (decision 58 is "not yet": they go when R3's catch goes on); `fall.curl`, `curl_from_ns`, `sit`, `sit_leg_stiffness`, `turn` (decision 57, the owner's own word; the sit's code is also the fall from a crouch's, decision 83); `getup.rest_per_ns_s`, `rest_max_s` (R6); `perception.anticipate` (R5); R4's set (decided at R4's plan); `states.get_up.assist.*` (tied into the balance assist's code, which R4 replaces with the legs' torques: taken out with it); `behaviour.fear`, `stay_down`, `protect`, `commands` (folded once the owner has seen them in the headset, not before the session that may switch them); the switches on by the owner whose 0 branch a later part names; those on under the delegation (the owner's rule) |
| 88 | The toes, yes or no (section 8, item 6; N8 D, decision 8: decided before R4 so that its new tables are measured on the asset that stays) | **Taken under the owner's delegation of 28 November (night): no, the foot stays one body.** From the measurements of 25 November (`docs/testing.md`, "N8 D brought forward"): the push matrix 157 of 160 with toes against 160, the stand's first attempts 126 of 150 against 132, the clips bend the toes 21 degrees at most, and of the time the body stood off its feet most of what there was to gain came from the ankle's range (wide ankle without toes 1.14 s, toes alone 1.24, both 1.06, today 1.45); and `PA_SandboxNPCToes` is built on the one-piece neck that the head as a body replaced (N8 A), so a yes means a new asset and every table again for a gain the clips hardly ask for. The ankle's range is R4's to look at with its springs. `Specs/physics/npc_body_toes.json` and the `toes` muscle group stay as they are, a candidate for removal. Not chosen: yes, the toes asset rebuilt on today's body first (a day's work before R4 for 21 degrees of toe in the clips); put off again (R4's tables would then be measured on an asset that might change). (Since 29 November 2026: R4 is put off until after L8, decision 103, and the ankle's range with it.) |
| 89 | R5's hand to the face after a moderate blow (C37; the owner's FR-55 "it briefly takes hold of its face"), brought forward from R5 while R4's soft body waits for the weight's feed-forward | **Taken under the owner's delegation of 28 November (night): on** (`behaviour.face_hold` 1; baseline before `w5_r4s1`, after `w5_r5f`): from 10 N*s on the head in one contact, below the knockdown, a body that stays up holds the struck side of its head with the hand of that side for 1.2 s, 0.15 s after the blow; five scenarios move, `effector_hit_head` takes 7 steps instead of 4 (its limit raised to 8), every tool and stand as before (`docs/testing.md`, the fifth window's section). Not chosen: both hands (the guard's two-handed cover is C36's, for hands seen near the face, R5 with `-Perception`); the hand of the far side (a person takes the struck side); left at 0 until R5 (a Must the owner asked for, measured clean). Put right after decision 91: it had brought an arm's target turned 160 degrees in a frame (C25, read run by run); no hold now for a blow from behind, only the nearer hand, the side kept in the world, the elbow about its own axis (15 degrees after; `docs/testing.md`, the holds' jumps). (Since 29 November 2026: decision 98 and L3, the hand of the blow's side, the palm on the place, 2 to 3 s, the back of the head too.) |
| 90 | R5's two hands to the struck belly or groin while doubled over (C38's moderate half; the owner's FR-54 "it bends over and covers the groin or the solar plexus with its hands"), brought forward with 89 | **Taken under the owner's delegation of 28 November (night): on** (`behaviour.belly_hold` 1; baseline before `w5_fix`, after `w5_r5b`): the place the blow met, kept on the struck body, held by both hands 7 cm either side of it from 0.15 s after the doubling until it ends; the belly punch 5 steps and stands, the chest punch 9 (its limit raised to 10), the kicks into the belly still fall; every tool and stand as before (`docs/testing.md`). The strong blow's curl into the foetal position (C38's other half) stays R6's with `fall.curl`. Not chosen: one hand (FR-54 says hands); the hands at the belly's middle whatever was struck (the groin is told from the plexus by where the blow met). Put right after decision 91: it had brought a command jump of 583 N*m at a foot in `strike_punch_torso` (decision 15 bounds C25 at the largest before, 439); in and out over 0.5 s, the elbow about its own axis: 189 N*m. (Since 29 November 2026: decision 98 and L3, the palms on the place, the elbows by the body.) |
| 91 | C38's strong half (FR-54 "at a strong blow it falls and curls into the foetal position, covering the groin or the solar plexus with its hands") | **Taken under the owner's delegation of 28 November (night): on** (`behaviour.belly_curl` 1; baseline before `w5_r5b`, after `w5_r5c`): a blow of 100 N*s or more into the belly or the groin of an upright body that then lies within 4 s begins R10's cover of the trunk (or the groin) as it lies; the kicks into the belly curl on their side with the arms over the trunk and rest after 5.2 to 5.4 s (their limit raised from 3 s: the curl is asked for after the landing); everything else as before. Not chosen: the curl begun in the fall (`fall.curl`, decision 57: it is decided by the time to impact at the fall's start and changes every fall); the cover begun at the blow (the body would cover while it still stands and steps) |
| 92 | R5's "a look at who struck" (section 6, R5), brought forward with 89 to 91: an upright body struck turns its head toward who struck | **Taken under the owner's delegation of 28 November (night): on** (`behaviour.look_at_blow` 1; baseline before `w5_r5d`, after `w5_r5l`): a hit of 8 N*s or more on an upright body turns its head 0.5 s later toward the player's head when one is told within 3 m (a session tells it always), else 120 cm back along the blow from where it landed, at the head's height, for 2 s, at the gaze's pace and within its 35 degrees; it ends when the body leaves the upright states. The suite moves 24 scenarios that strike or push a body that stays up, all pass; every tool, the scorecard (C7 better, 3.1%) and every stand on three seeds as before; the session's five checks pass, the look going to the player's head. Not chosen: 0.3 s after the blow (a push of 30 N*s on the head from the side took two steps, against M3's table); the perceiving gaze for it (it needs `-Perception` and looks at hands, not at who struck); the trunk turned with the head (a person turns it too, but it moves the balance: for R4's soft body) |
| 93 | R6's life on the floor with R10's FR-48 ("it lies while the player stands over it"): a body that lies watches the player | **Taken under the owner's delegation of 28 November (night): on** (`behaviour.watch_lying` 1; baseline before `w5_r5l`, after `w5_r6w`): once it has lain 1 s, a body watches the player's head while one is told within 2.5 m (a session tells it always), through the gaze's pace and bounds, inside a cover as well (the head held 12 degrees otherwise in the cover, toward the player); the head goes back as the body leaves the floor. The suite moves 22 of its 25 scenarios with a viewer, all pass; every tool, the scorecard and every stand on three seeds as before (with a viewer at 70 cm 150 and 93 at the first attempt, 92 at 0); the session's five checks pass, the fallen body watching the player in the walk. Not chosen: the watch only without a cover (the cover would hide the player: a person covering looks out between the arms); a body getting up that watches (the clip leads the head) |
| 94 | When a body on the floor takes `give_hand` (FR-52; the owner's third session in the headset of 29 November: X refused four times in four, the body covering for 3 s after a blow and getting up 0.5 s after it let the cover go) | **Decided by the owner on 29 November 2026 (morning): from the floor at any moment** (`behaviour.offer_turn_back_cm` 50; baseline before `w5_fix4`, after `vr29_offer`): told while it covers a struck place, it offers the hand once the cover is over (`command_give_hand_covering`: reaching at 4.00 s, the cover's end); told while it falls (`command_give_hand_falling`), or while it gets up with its pelvis under 50 cm over the floor (the first 1.4 s of the 3 s clip, before the knees) or in its roll, the get-up is turned back as for fear a reaction after the command (0.3 s, C39), by its clip run back and let down over `lower_release_s` (`command_give_hand_rising`, from 16 cm) or at once in a roll (`command_give_hand_rolling`), and the hand is offered once it lies, its 6 s counted from then; it does not get up by itself while the hand is offered; a new hit while it waits ends the offer (`offer_wait_cover_hit`); refused higher up and while it rises on a hand already taken (getting up; `command_give_hand_risen_refused`). The suite's 225 scenarios keep their hashes; an independent reading's three defects (the release, a second X under a taken hand, the time running while it was lowered) put right before the commit. Not chosen: (b) only while it lies, the cover waited out but a get-up begun refused (half of the session's presses came after the get-up had begun); (c) the hand taken on the way up as well, the body reaching with a free arm while it rises (the arm against the get-up's clip: a part of its own) |
| 95 | What of the fuller list of what a living body does (the audit of 29 November 2026: 71 rows, `docs/natural-body.md`) is work | **Decided by the owner on 29 November 2026, by eye, on 57 films: only what does not read as a living body.** Accepted as they are, with nothing built for them: the stance; the answers to a blow on the side, the small of the back, the shoulder, the forearm, the hand and the outside of a thigh; the falls backward and the fall forward from a blow; the knockdown's fall; the lying pose; the get-up apart from its start (its pause, its two ways up, its last step). Not chosen: building by the list (a stance that shifts its weight, bending toward a struck side, a hand to a struck shoulder, a struck limb drawn back, a limp fall after a knockdown, a person's lying poses, a body that mends an awkward lie, a longer pause after a harder blow). **Marked on 29 November 2026 (afternoon), after the reading of the plan:** the get-up's pause, its two ways up and its last step were not asked about apart (the owner called each get-up good but for its start); and no awkward lie, no fall onto furniture and no fall at a wall was among the films. Those rows of the list are closed without the owner's look, not accepted by it (`docs/natural-body.md`, the audit's table) |
| 96 | From what push a standing body steps (it changes M3's table: 10 and 30 N·s stood, 80 a step, 200 a fall) | **Decided by the owner on 29 November 2026: (a) a step from 30 N·s into the upper trunk**: the chest and the upper back, one quick step the way of the push, one or two from 80 N·s; no step for the side, the small of the back and the pelvis up to 40 N·s; none anywhere at 10; a fall at 200 (C45). Not chosen: (b) a step from 30 N·s anywhere on the trunk; (c) a step only from 80 N·s, with only its return mended. **Marked on 29 November 2026 (afternoon), after the reading of the plan:** the owner's own is the step from 30 N·s into the upper trunk. The rest of the table above is the plan's proposal, set with the owner on L2's films: the upper back with the chest at 30 N·s (the owner saw 40 N·s between the shoulder blades and said "more or less; a small half-step forward would do"); one or two steps at 80 N·s (today's body takes three, of 47, 9 and 45 cm, the third the regrouping step back); no step for the side, the small of the back and the pelvis (seen at 40 N·s, which is no row of the matrix); none at 10 and a fall at 200 as M3 had them (M3's table already let 30 N·s backward and on the head be stepped off). The push matrix, the knockdowns and the pulls have no seed and are run once; the stand is on three seeds |
| 97 | Where the body ends after it steps | **The owner's words of 29 November 2026:** it stays where it went ("after such a push the body would rather step back than try to return to the position before the blow"); the other foot follows the stepping one by a half-step; the feet come back to a stance after any stumble ("let it restore its stance with its feet"); a thigh struck from the front steps back itself; a push between the shoulder blades is answered by a half-step forward (C46). Today the body ends 6 cm from where it stood after 80 N·s into the chest, and a regrouping step is armed only by a stagger or a get-up |
| 98 | The hand at a struck place (C37, C38 and C34 asked for it within 10 cm) | **The owner's words of 29 November 2026: the palm takes hold of the place.** The hand of the side the blow came from; the palm on the body, not near it; 2 to 3 s; the back of the head too; at the belly and the groin the elbows by the body, not turned out and forward; on the floor the same for the trunk, the groin and a leg (C41 to C43, which take the place of the 10 cm). Found with it: the hand is chosen 0.15 s after the hit by where the head is, and the head has swung away by then, so the far hand goes |
| 99 | The knockdown, the head's cover on the floor and the guard | **The owner's words of 29 November 2026:** the knockdown's fall stays as it is (the list's limp fall is dropped); on the floor the body takes its face in both palms and keeps them there (C44); the head's cover has the elbows brought as close together as they go: "in life a person does much the same, but brings the elbows as close together as possible, to protect the head as much as possible" (C43); a hand that hovers at the face is to be guarded against in a way that reads as a guard: today's one raised forearm looks "as if the ragdoll reaches out its hand to greet" (C50). **Corrected on 29 November 2026 (afternoon), against the owner's words as written:** this row had the head's cover as "two forearms before the face, not the hands behind the head"; the owner asked for the elbows, and where the hands are is settled on L3's film of two variants. That the face is held once the body lies is the plan's reading of "take hold of the face with the palms and keep them there" |
| 100 | The fall forward and to a side, and R3's catch (decision 58, "not yet") | **Decided by the owner on 29 November 2026, on films: the body lands on both hands, turned to the floor** (the palms to the place of the fall, the elbows at 80 to 120 degrees; C48); the falls backward and the fall forward from a blow stay. R3's variant A beside today's body on seven falls: "the falls hardly differ; I did not see even an attempt to soften the fall with the arms" (the head had been spared by the neck; the arms have 40 N·m/rad). So **R3's catch is not switched on, and L5 builds the landing anew.** A trial with the arms eight times as stiff: forward and to a side "better already", forward "the elbows bend as if one could break one's arms". Not chosen: A as it is; A made stiffer by tuning (69 to 109 J from the muscles, the head still struck forward) |
| 101 | The get-up | **The owner's words of 29 November 2026:** good but for the jerk as it starts ("as if an animation is switched on": the pose crosses to the clip's first in 0.3 s), which goes (C49); a blow to the head while it rises or lies covered moves the head as it does standing (C47). Not asked to change: the pause before it, the two ways up, the world's pull (1.1 to 1.25 body weights, which the eye does not see) |
| 102 | What a body does while it lies (R6's breath had waited for the owner's look) | **Decided by the owner on 29 November 2026: the breath, as on the film** (`behaviour.breath` 1 with `behaviour.breath_after_s` 1.0; C51). Not chosen: small stirrings; settling after the fall; an answer to a light touch |
| 103 | The time of the body's answer, and what the plan leaves out | **Taken with the plan the owner accepted on 29 November 2026.** A person's delays (`reactions.reflex_delay_s` 0.09, `balance.decision_s` 0.15) are L2's base: the owner saw a push of 30 N·s into the chest with them, stepped off, and said "almost" (the other foot has to follow). Put off until the owner's word after L8's session in the headset, because the eye did not ask for them: the soft springs, the weight's feed-forward, the tone and the assist as leg torques (R4; C1, C3 to C7) with R8's spike, the authority down (R7; C2), variation (R9; C22 to C24), the reactions from recorded clips (R5). Not chosen: R4 whole before anything else. **The soft body's place decided by the owner on 29 November 2026 (afternoon), asked after an independent reading of this plan: (b), all of it after L8's session in the headset, as written here.** Until then it had been written as taken without the owner's choice: the owner had asked when the soft body is made and been given three options. Not chosen: (a) soft arms and neck as a part of their own after L5 and before L8, judged by the hand in L8's session, the legs after L8 (recommended); (c) soft legs inside L2. Known with the choice: the trial of soft arms and neck of 29 November was filmed and not judged (the question as put was not clear to the owner, `docs/testing.md`), so "the eye did not ask" does not hold for softness, which is first judged in a session after L8's; the feel of the grab's verbs (FR-44, FR-45) waits for that session; and soft legs, when they come, tune L2's thresholds again and its films are shown again. **The delays' place decided by the owner on 29 November 2026 (afternoon), on the same reading: (a) the step first, the delays apart.** L2 builds what the owner asked to see (the step from 30 N·s into the chest, the other foot that follows, the body that stays where it went, the stance gathered) with the delays as the files have them; at L2's end they are tried as a switch of their own, with a film of two halves and bounds of their own (the heads in the knockdowns, rest within 3 s, the stand), and stay as they are unless the owner says yes to that film. This amends "L2's base" above. Why: the owner's "almost" was of the step, not of the delay; on the push matrix the delays add no step into the chest; in the knockdowns with them the head meets the floor harder in four falls of eight and softer in two (`docs/testing.md`, "The plan of the living body read by someone who did not write it"); and on 26 November the owner had put them off until the assist is torques of the legs (`docs/natural-body.md`, N4), which is now after L8. Not chosen: (b) the delays as L2's base, tuned first; (c) no delays before the soft body |
| 104 | How a part of the living body is passed | **Taken with the plan the owner accepted on 29 November 2026: by the owner's yes on a film of two halves, today's body and the new one, the words in the picture.** The criteria's figures bound a part and do not pass it, and nothing is switched on without that yes. Why: R3's catch moved the scorecard and not the picture. With it: a test blow comes as a person's does, from a side for a body on the floor (the test blows of the trunk's and the groin's covers go straight into the floor, as thirty scenarios of the suite do to a lying body, and nothing can be seen to move) |
| 105 | The order | **Taken with the plan the owner accepted on 29 November 2026: the living body, L1 to L8, before the rest of M4** (section 8): the breath; the legs, with a new baseline and the owner's push table; the hands at the struck place; a struck part that moves in every state; the fall onto the hands; the get-up's start; the guard; the gate in the headset. Not chosen: the rest of M4 first (the grab's verbs would be judged on a body the owner has just said does not read as alive in these places); R4 first (decision 103). **Amended by the owner on 29 November 2026 (afternoon), after the reading of the plan:** the numbers and what each part builds stay; L4 is built in two halves, the cover that gives on the floor inside L3's floor step and the struck part freed while getting up with L6, so that the films of a body struck lying and the films of the get-up are each shown to the owner once; the fists and kicks at a lying body are made once, as L3's first step. As worked: L1, L2, L3 with L4's half on the floor, L5, L6 with L4's half while getting up, L7, L8. Not chosen: the parts one after another as written (the same films shown twice); L4 whole before L3 |
| 106 | What comes after L8. Decision 105 put the living body before the rest of M4, and decision 103 put the soft body and R7 off, which left a gap: M4b was written "on the soft body and within the budgets R7 leaves", the yanked arm's answer (C28) had gone "to the rest of M4", where it had never been, the pull along failed on purpose "until R4", and a kick at a leg that fells (FR-46) had three places | **Decided by the owner on 29 November 2026 (afternoon), after the reading of the plan, as the order to confirm or change after L8's session in the headset: (a) the soft body first, then the rest of M4.** After L8: R4's arms and neck, with the yanked arm's answer (C28); then its legs, with the pull along (C29), the kick at a leg that fells and the sweep table (C30) and the new tables; then the rest of M4 and its one gate in the headset, where the grab's verbs are judged on the soft body; then M4b; then M5. R7 (the authority down) and R9's variation stay a question of their own after L8. Nothing before L8 rests on this. Not chosen: (b) the rest of M4 first, then the soft body (things in the hand and the desktop's verbs sooner, the grab's verbs judged in the headset twice); (c) no order written, all of it marked "decided after L8's session" |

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

<!-- removed: getup.carry getup.match getup.clip_* getup.rise balance.reach_smooth tone.daze_* balance.swing_foot_n_per_m strike_punch_belly_steps getup_hit_strong_yields getup_push_weak_yields -->
<!-- removed: getup.hold_by_body getup.hit_by_impulse behaviour.lower_end_cm balance.ankle_side_gain -->
<!-- planned: drag_rising_wrists_falls -->
<!-- not-names: stand_up vr_check3 -->
