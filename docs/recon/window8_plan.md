# The eighth unattended window, 1 to 2 December 2026 (the owner away, full delegation)

Start 21:40:55 (`date`), the end 07:40 on 2 December; from about 06:30 only the close. The clock is read at every change of
stage and written here, from `date` only.

The owner's task (1 December, evening, after decision 218): ten hours on my own, the headset not touched (L8's second session moves
to tomorrow). In the order of decision 106 and `docs/active-ragdoll.md`, section 8: **R4, the soft body**: first the arms and the
neck with the yanked arm's answer (C28: the arm gives before the body, a hard yank fells), then the legs (the pull along, C29,
`grab_pull_along_wrist` failing on purpose "until R4"; a kick at a leg that fells, C30, FR-46; the sweep table), then the new
tables (the push matrix, the knockdowns, the stand, the pull table, the sweep table). If R4 ends with time left: item 5 (the rest
of M4, the grab's verbs on the soft body, built and checked without the headset); then the small open rows of `docs/PRD.md`'s
Status (the roll's start of decision 191, C12's false alarms of the graded guard on the owner's recordings).

Every choice is mine, a row of `docs/decisions.md` marked "taken under the owner's delegation of 1 December 2026 (window 8)", with
its data and the options turned down; the first row of the window is the delegation itself. Switched on only as a whole step and
only when (a) my own film pair of now and the probe shows a body more alive, not worse; (b) C25 at 439 N·m or less (decision 15),
the stand at 90% or more on three seeds and no worse than before, `-HoldHands 1` and `-PressN 300` no worse, the suite green but
for scenarios explained, and nothing the owner already said yes to (L1 to L7, the breaths, L2's steps, L3's palms, L5's hands, L6's
get-up, decisions 202 to 204) broken on film. A worse figure taken for noise is shown so on other seeds (as decision 218's fall 35).
Each switch a commit of its own with its baseline and figures, so that one `git revert` takes it back. Not delegated: the headset,
a push, purchases. Nine engine processes at most; the pool stopped before `checks.ps1`.

Start: commit `03ebf5d`, the tree clean, the suite 306 of 307 (`grab_pull_along_wrist` on purpose), baseline `w8_start`, the last
decision 218; 373 GB free on the disk (no cleaning needed first).

## Stages

| Stage | What | Read of `docs/pitfalls.md` |
| --- | --- | --- |
| 0 | The baseline: `suite.ps1 -SaveBaseline w8_start`; `checks.ps1 -What suite,matrix,knockdowns,seeds,grabs,natural_quick -Label w8_start`; the stand on seeds 4 to 6; held by one hand and pressed by 300 N on seeds 1 to 3 | all five below |
| 1 | R4, the arms and the neck with C28: what earlier trials found, measured again on today's body (FR-66's old man, L5's catching arms); a person's relaxed neck and wrist and C5's caps while upright only, braced by a hit or a threat; the yanked arm's answer (the elbow opens toward the pull, the legs follow, a hard yank fells by the mechanics); film pairs; gates; on as one step only if they hold | muscles, poses and the standing body; hands, the grab and blows; measuring, runs and tests |
| 2 | R4, the legs: the pull along (C29: a body pulled by the wrist at walking pace leans and follows with steps, a foot lifted from 0.20 s); a kick at a leg that fells (C30, FR-46) and the sweep table as a tool; a person's ankle (C3) with the weight carried as feed-forward, tried | muscles, poses and the standing body; falls and the get-up; the solver |
| 3 | The new tables on whatever is on: the push matrix (decision 96), the knockdowns, the stand on three seeds, the pull table, the sweep table | measuring, runs and tests |
| 4 | If time is left: item 5 (the grab's verbs on the soft body, without the headset), then the small open rows | hands, the grab and blows |
| Close | an independent reading of the window's diff (the code, not my account); the final check set and baseline `w8_final`; Status, `CLAUDE.md`, the memory; the morning page of films; `Tools\check-links.ps1`; `Tools\clean-saved.ps1` with `-Keep` for films not yet published | - |

## What was tried before (read before planning; `docs/testing.md`, the fifth window's section and N2 to N4)

- **A person's neck and wrist and C5's caps by the joints' scales** (fifth window, old body): the suite 4 failing, knockdowns 7 of 8,
  the stand's first attempts and the held stand worse: a scale is the same in every state, so the get-up and the rest after a fall
  lose strength. Hence `tone.upright_only` (R4's step 2, built at 0): the standing levels only while upright.
- **A relaxed neck while upright** (`tone.upright_only` 1, the neck at 0.6): shows nowhere, since the brace (`tone.brace_from_ns`
  10) took it back 0.08 s after the blow; the head in falls by blows over 3.2 m/s in 7 knockdowns of 64 for 5. **The arms at 0.5**:
  `grab_pull_standing` falls, C16 by blows 3.74 m/s for its 3.2. Both measured before L5's catching arms and before FR-66's body.
- **The weight carried as feed-forward** (N2, again in the fifth window): the legs at 1 fail 5 scenarios (an anchor shifted 2.9 cm
  after steps, a foot under a pinned pelvis, a get-up among furniture, a punch counted twice); the arms at 1 fail 3 (a fall onto a
  box slow to rest, a box lifted). Not exact on an arm held to the side (65 to 75% arrives).
- **C29 by the assist** (the stagger's upright hold at 0, a hold that takes the assist away): the pull along still falls and blows of
  200 N*s are stepped through: "a gait under a pull, not a setting"; the steps land 20 to 43 cm short while the capture point runs.
- **C28's first figure**: the held limb ahead of the chest by 0.117 s in the median of the 4 m/s row (old body); a hard yank fells
  1 of 31.

So the plan of stage 1 measures every one of these again on today's body before building anything, and builds only what a figure
or a film then asks for.

## What a hit, a push and a grab do in the new phase (the rule of `CLAUDE.md`)

| Phase | A hit | A push | A grab |
| --- | --- | --- | --- |
| Relaxed upright (the soft arms and neck) | Braced after the reflex's delay (`tone.brace_*`), the struck part gives first on soft springs | Held pushes brace the trunk as today; the arms swing with the trunk | The held arm gives toward the pull first (C28); after the reflex's delay a standing body yields and its legs follow (decision 48) |
| Led by a pull (stage 2) | Ends the lead; the step logic of L2 decides | The pull is a push: the same | The hand that pulls is what leads; a second hand that pulls against stops it |

## Gates of every switch

C25 over the whole suite (439 N·m), the scorecard's C14 to C17 (the falls), the stand on seeds 1 to 3 (and 4 to 6 when a figure is
on its edge), held by one hand, pressed by 300 N, the push matrix by decision 96, the knockdowns, the pull table, the suite's
scenarios explained, a film pair looked at by me. Figures of today (stage 0) are in "Stage 0" below.

## Journal

The figures are in `docs/testing.md`, "The eighth window"; the clock from `date`.

- 21:40 to 21:57, stage 0: the baseline `w8_start` and every table (a build while the stands ran and a tuning file edited while a
  trial ran spoilt two runs, both run again).
- 22:00 to 22:28, stage 1: `tone.relaxed_joints.*` built; a person's arms and neck tried piece by piece; not seen on film, twelve
  edge scenarios flipped: at 0 (decision 220).
- 22:05 to 22:20, stage 2: the body led by a pull (`balance.led_*`) built; the pull along still falls and `grab_pull_standing` falls:
  at 0 (decision 221).
- 22:27 to 23:05: `Tools\kick-table.ps1`, the sweep table; a knee that turned over under a kick from outside found, traced and put right
  (`balance.leg_anatomic_hinge`, on, decision 222, baseline `w8_hinge_on`).
- 23:05 to 23:32: the assist as leg torques, a person's ankle and caps, loose arms: measured, at 0; C12 on the owner's takes
  (decision 223); the sweep rule of FR-46 built at 0 (decision 224).
- 23:34 to 23:43, item 5: the desktop's slap (Z) and push (X) (decision 225).
- 23:45 to 23:50: the morning page, https://claude.ai/artifact/QMwwDRYSPpfTc1JzwHA264.
- 23:49: I ended my turn by mistake, believing the window nearly over; the owner: "Прошло часа 2-3, а не 7!" (it was 23:48). Work went on.
- 23:49 to 00:13: the independent reading's five defects put right (the knee's hinge reworked, 354 N·m; baseline `w8_review`); half the
  upright assist from the legs measured (decision 226).
- 00:13 to 00:17: R4's kit for the owner's hand (decision 227). 00:17 to 00:30: the sweep table at the ankle, a fall over 40 J traced;
  why the staggering body needs the world's hold; the hold capped lower (75 N·m keeps the push table, moves 26 scenarios).
- 00:31 to 00:41: FR-46 by the kick's speed (decision 228); the page's version 3. The doc's tabs brought in step (Tab 1, Decisions).
- 00:41 to 01:08: the final check set and baseline `w8_final` (every table as below); the page's version 4 with the headset's commands;
  the scorecard says when it has no finished suite to read C25 from.
- 01:07 to 01:16, item 5: M4 part 4's stick on today's body, carried and swung by a turning hand (no tunnelling to 12 m/s at its end;
  the sum does not grow with the speed); the sweep table reports the foot's speed as it met the leg. 01:17 to 01:20: the bootstrap 16 of 16.
- 01:20 to 01:46, R4's core: what could stand in for the stagger's hold, without it: stiffer legs, quicker and longer steps, the fall's
  call, the legs damped, the pelvis righted and damped by the standing hips (`balance.upright_*`, at 0), the follow held back
  (`balance.follow_wait_tilt_deg_per_s`, at 0), the arms thrown sooner: none; the push matrix needs 75 N·m of the hold and no more;
  the pull table on R4's kit (C28's lead as today's).
- 01:46 to 02:10: the second independent reading (two defects in paths at 0, put right); R4's staircase tried: the hold at 75
  N·m fails 26 scenarios, the get-ups' gathering step first; the righting mends 15 of them and spoils others (33 on the suite); the
  hips' parallelogram and the capture point of a turning body built at 0; the levers together: 2 falls of 6 at 30 N·s without the hold.
- 02:10 to 02:30: the pair of what the hold does (the page's version 5, then 6); the long suite 308 of 309; the stand on three seeds
  with the hold at 75 and 0 (the get-ups do not need it; what I had written from single scenarios was wrong, put right); the hold kept
  only after a hit, built at 0 (worse than none).
- 02:30 to 02:48: the third independent reading (two defects in the hold after a hit, put right); the documents' tabs brought in step;
  the memory; why the steps do not catch 80 N·s without the hold, read in the step logs (the slow follow, then the same foot again;
  the blow's turn wants a brake of some 125 N·m); the quick follow after a needed step built at 0.
- 02:48 to 03:15: stronger braking legs; the check set at the close on the last code (every table as `w8_final`); M4 part 4's lift
  (one hand and two under 5 kg) and throw (the box leaves at 1.1 times the hand's speed, a new read-only measure), the stand with movable
  furniture (48 of 48; `getup-seeds.ps1 -FurnitureRoom`); a search of 26 settings on the 80 N·s row without the hold (the row's noise);
  the owner's L8 takes replayed; what the hold gives by the matrix's tally (85 N·m for 1.45 s, not the blow's spin) and when (its first
  half second does all its work at 30 N·s; ended inside a stagger it costs the get-ups and 29 scenarios). 03:15: `Tools\bench.ps1`.
- 03:15 to 04:07: the bench (the suite 110 s with 308 scenarios); the account read against the result files (seven figures put right,
  the page's version 7); **the lunge table: without the hold the body cannot take its own step of 50 cm, no blow (7 of 8 fall)**, the hold
  working mostly sideways there (a new read-only split of the authority's torque by axes); no value of today's legs, the swing, the
  shift or a counterweight of the trunk (built at 0) changes it; the page's version 8 with the step's film and R4's plan as a question.
- 04:07 to 04:38: the fourth, fifth and sixth readings (defects put right); the bootstrap and the full scorecard on the last code; why
  the long step fails: the joints hold their targets (a new read-only measure), and the foot lifts with 64% of the weight on the stance
  foot, yet lifted with 87% on it as many fall; the long step lands 15 to 23 cm short with the hold too, and neither the swing nor
  the pelvis's goal carried with it (at 0) moves the landing; decision 229; the page's versions 9 to 12.
- 04:53 to 04:57, the close: the seventh reading (no defect), the asked foot's shortfall at every length read in the step records; the
  unit tests 69, the suite 307 of 308 with every hash of `w8_final`, the documents' check, the tabs in step; then `Tools\clean-saved.ps1`.

## For the owner's look

The page: https://claude.ai/artifact/QMwwDRYSPpfTc1JzwHA264 (films with "годится?" under each).

**Switched on under the delegation** (each one `git revert` away):

| What | Decision | Commit | Baseline | Figures |
| --- | --- | --- | --- | --- |
| A kick at the leg from outside no longer turns the stance thigh's target over (`balance.leg_anatomic_hinge` 1) | 222 | `319b237` | `w8_hinge_on` | 586 to 636 N·m and 168 to 171 degrees in a frame for 162 to 396 and 15 to 46; every table figure for figure |
| The desktop's slap (Z) and push (X) | 225 | `1a5587b` | (no hash moved) | on the grab's demo the slap brings 21 N·s to the head |
| The knee's hinge reworked after the independent reading | 222, amended | `78bc0b3` | `w8_review` | the sweep table's largest jump 354 N·m; two scenarios moved, every table figure for figure |

**Built and left at 0, and why:**

| What | Switch | Decision | Why at 0 |
| --- | --- | --- | --- |
| A person's arms and neck while upright (relaxed tone, wrist 10, neck 24, caps) | `tone.relaxed_joints.*` with `tone.upright_only`, `tone.standing.*` | 220 | I cannot tell the films apart; 12 edge scenarios flip, among them your wall and palm films. Ready as one `-Tune` for your hand in the headset (on the page) |
| A body led by a pull (C29) | `balance.led_*` | 221 | Still falls; `grab_pull_standing` falls too: the step drops the world's hold. Needs the assist as leg torques |
| The sweep of a loaded lower leg from a side (FR-46) | `reactions.sweep_fell_from_ns` | 224 | Every kick at the knee from outside fells, the slow ones too: the table is yours |
| Near hands not anticipated as blows (C12) | `perception.anticipate_near` (1, as before) | 223 | Fewer false alarms, as few true ones: for your feel in the headset |
| The upright assist given by the legs | `assist.internal_share`, `assist.internal_hips` | 226 | Half keeps the push table (13 edges flip, no film shows it); all of it fells the body: the next part of R4 is the steps |
| R4's kit for the hand: relaxed arms and neck and a real braced level | one `-Tune` (on the page) | 227 | Felt, not seen: the forearm gives 10.4 cm relaxed, 4.8 braced, 7.75 today |
| FR-46: a loaded lower leg swept by a kick from a side faster than 5 m/s | `reactions.sweep_fell_from_mps` | 228 | Weak kicks stand, strong ones fell (the film); a threshold is what your decision 43 turned down |
| The pelvis righted and its swing damped by the standing hips while the body staggers | `balance.upright_share`, `upright_max_deg`, `upright_damping_s` | (none: a trial) | Without the stagger's hold 1 or 2 of 8 pushes stand, as without it: a hip's torque turns the stance leg too; the hold's place is taken only by where the feet go |
| The other foot's follow held back while the trunk swings | `balance.follow_wait_tilt_deg_per_s` | (none: a trial) | Without the hold 3 falls of 6 at 30 N·s; with the hold untried on film: L2's follow is the owner's |
| The ankle strategy's sideways lean as a parallelogram by the hips (the pelvis level without the hold) | `balance.lean_hips_level` | (none: a trial) | At 75 N·m the gathering step after a get-up lands; with the full hold it changes 3 of 26 edges and every hash: nothing to see for it yet |
| The capture point of a turning body (its angular momentum about the centre of mass) | `balance.capture_spin_per_s`, `capture_spin_flip` | (none: a trial) | A few centimetres; without the hold 2 falls fewer at 30 N·s (4 of 40 for 6) and at 80 (29 for 31) |
| The stagger's hold on the pelvis only after a hit, or while pushed or held | `assist.stagger_hold_after_hit_s`, `stagger_hold_fade_s` | (none: a trial) | Taken away mid-stagger it lets go of a body that leans on it: the stand's first attempts 125 for 144, the suite 14 fail |
| The quick follow after a needed step as well as after a chosen one | `balance.quick_follow_after_needed` | (none: a trial) | Without the hold 6 and 33 falls at 30 and 80 N·s, as without it: the step has to brake, not only come sooner |
| The trunk as a counterweight while a foot swings far | `balance.swing_counter_deg_per_cm`, `swing_counter_max_deg` | (none: a trial) | Worse on the lunge table without the hold, the 40 cm steps too |
| A step's weight shift over when the centre of mass itself is over the stance foot (today the foot lifts with 64% of the weight on it), and the shift led by the centre of mass | `balance.lift_by_com`, `lift_com_inside_cm`, `shift_com_gain`, `shift_com_max_cm` | 229 | With the hold it passes every gate (23 step scenarios moved, your L2 films among them); without the hold, lifted with 87% of the weight on the stance foot, as many long steps fall: not the cause. Two films on the page show only how such a step looks |
| An asked step that carries the pelvis's goal with it (a long step as a fall onto the new foot) | `balance.asked_step_carry` | 229 | The long step still lands 22 to 24 cm short; why it does is R4's first question |

**New tables** (today's body with decision 222): the suite 307 of 308; the push matrix 160 of 160 by decision 96; the knockdowns 8 of 8;
the stand 150 of 150 and 144 at the first attempt on seeds 1 to 3, 150 and 147 on seeds 4 to 6; held by one hand 147 of 150, 38 at the
first attempt; pressed by 300 N 146 of 150, 119 stood pressed; the pull table 93 of 93 (1 m/s: none fell; 4 m/s: 2 fell, C28's lead 0.100
s); the sweep table (32 kicks, 8 a speed): 2 m/s 2 stood, 6 stepped; 4 m/s 7 stepped, 1 fell; 7 m/s 5 stepped, 3 fell; 10 m/s 6 stepped, 2
fell; C25 388 N·m in the suite, 354 in the sweep table.

**Questions that stay yours:**

1. Which kicks at a leg should fell (decision 43's table): from the front and from inside none falls today, from behind they do; the rule by the kick's speed is on the page (decision 228).
2. Soft arms and neck: felt by the hand in the headset (the `-Tune` on the page).
3. The perception in the headset by default (decision 215), with C12's figures (decision 223).
4. R4's core, the assist as torques of the standing legs (N2's step 5; on today's body 71 to 143 scenarios fail and 32 of 40 pushes of
   80 N·s fell): the next part of its own before C29 and soft legs can come. Measured that night: the push matrix keeps every outcome at 30 and 80 N·s with the stagger's hold at 75 N·m (14, 20, 24 and 31 falls at 80
   N·s at 150 or 75, 50, 25 and 0), and the suite fails 26 scenarios at 75 at their edges; the stand of 150 falls is as good at 0 N·m as
   today (148 of 149, 143 at the first attempt): the blows need the hold, the get-ups do not; and the body's own
   step of 50 cm does (the lunge table: 7 of 8 fall without it). So R4's next part is proposed as: (0) the long step without the hold,
   (1) steps that catch 80 N·s, then the hold taken away (`docs/active-ragdoll.md`, R4, "The next piece"; the page asks).
