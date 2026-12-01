# The seventh unattended window, 30 November to 1 December 2026 (the owner away, full delegation)

Start 21:17:44 (`date`), the end 07:17:44 on 1 December; from about 06:15 only the close. The clock is read at every change of
stage and written here, from `date` only.

The owner's task (30 November, evening, after FR-62 went on): ten hours fully on my own, in the order of `docs/active-ragdoll.md`,
section 8: L5 (the fall onto both hands, turned to the floor; the tabletop, FR-63 and decision 146; the pose at a wall, decision
153; decision 143's start), then L6 (the get-up without its starting jerk, every get-up, the roll's start among them, decisions
137 and 145) with L4's half while getting up, then L7 (the guard) if time is left. L8 (the headset) is the owner's session and is
not touched. Every choice is mine (decision 151), each a row of `docs/decisions.md`. Switched on in the files under the owner's
delegation (as decision 114) only what is at once (1) clearly more natural on my own film, (2) passes the suite and every table
(`Tools\checks.ps1 -What suite,matrix,knockdowns,seeds,grabs,natural_quick`), (3) holds C25 at 439 N·m or less; each such switch a
commit and a baseline of its own; anything doubtful stays at 0. In the morning: one page with every film of the window, under each
what is left, what is right, where to look and "годится?", and a mark on what is already on.

Not delegated, as always: the headset (no `-VR`, SteamVR not touched), a push, purchases. Nine engine processes at most; the pool
stopped before `checks.ps1`.

Start: commit `6822b3e`, the tree clean, the suite 290 of 291 (`grab_pull_along_wrist` fails on purpose until R4), 68 unit tests,
the bootstrap 16 of 16, baseline `fr62_on`, the last decision 172.

## Stages

| Stage | What | Read of `docs/pitfalls.md` |
| --- | --- | --- |
| 1 | L5 on the new body: decision 143's two trials measured again (they were made on the body before FR-66), brought within the bounds (40 J, C25, the shove forward), the turn and the second hand to a side, the palm flat; films; on under the delegation only if all three conditions hold | falls and the get-up; hands, the grab and blows; muscles, poses and the standing body; measuring, runs and tests |
| 2 | L5's hands on surfaces: the tabletop (FR-63, decision 146: a body over the table pushes off it), the wall (decision 153); behind switches, films | the same |
| 3 | L6: decision 145's gathering over 1.2 s made to fit (the ten scenarios, the two target steps, the head lowered fast in a cover), the roll's start, L4's half while getting up (a hit frees the struck part of the world's pull); R2's gate on three seeds; films | falls and the get-up; the solver |
| 4 | L7: the guard anew, both forearms before the face; films; at 0 | hands, the grab and blows; muscles, poses and the standing body |
| Close | an independent reading of the window's diff (code, not my account), the bootstrap, Status, `CLAUDE.md`, the memory, the plan document's tabs (PRD, Decisions, from `062f19d`, rows 170 on) by a background agent, the morning page, the prompt for the next session | - |

## L5's plan (stage 1)

**What is built.** Decision 143 took the first trial's values (R3's catch, `fall.catch`, `arm_curve`, `head`, `palms` 1, the arms
four times as stiff while they travel, three times at the touch, their torque capped at 0.4, the reach 0.75 of the arm, the blend
0.08 s) as L5's start, and the second trial's turn (`fall.turn`, `turn_side_fall`, `ready` 1, the run begun at the sign) as its
direction for a fall to a side. Both were measured on the body before FR-66 (the MetaHuman of 168 cm, 80 kg, switched on by
decision 160); the falls are called sooner since FR-67 (`thresholds.fall_tilt_deg` 30 for 35), which the first trial's notes say
it stands on. So: (1) measure both again on today's body on the scorecard's 16 knockdowns and on the 53 falls of the wider set;
(2) what is out of bounds is worked on by what the runs show (the energy over 40 J of the falls by hand; the shove forward made
worse by the run begun at the sign; no hand before the pelvis in a fall to a side); (3) the far arm's placement across the chest
(the pole from the chest's turn), if the turn alone does not bring the second hand; (4) the palm flat on the floor on the flat
hands (decision 129: the body's hands are flat since 30 November).

**Scenarios and figures.** The scorecard's falls (`Tools\natural.ps1 -Quick`): C14 (80% or more: a hand first and ahead of the
chest; today 40%), C15 (15% or less, the head strikes), C16 (2.0 m/s by hand, under 3.2 by blows), C17 (rest 3 s, 40 J, 2 cm);
C48 on the seven falls of 29 November (both hands before the trunk, the elbows 60 to 100 degrees at the touch, the chest turned 45
degrees or more in a fall to a side); C25 over the whole suite (439 N·m); the 53 falls of the wider set
(`docs/recon/living/l5_wide.py`); the push matrix, the knockdowns, the stand on three seeds, the pulls. R3's six scenarios that set
its switches for themselves (`fall_back_r3`, `fall_catch_forward`, `fall_catch_side`, `fall_phase_catch_hit`, `_hold`, `_push`) are
written anew or kept by what they then show.

**What a hit, a push and a grab do in the new phase** (the arms reaching for the floor and the landing on them):

| In the phase | A hit | A push | A grab |
| --- | --- | --- | --- |
| The arms reach (the run begun, no touch yet) | Felt as in any fall: the struck part gives, the authority is 0 already (Falling), the catch's aim follows the sensed way, so a blow that turns the fall turns the arms (more than `fall.catch_turn_deg` lets the arm go); counted, `control.fall` `hits_while_catching` | The same, the way follows the push; a push held while the body is still upright (the run begun at the sign) is the legs' and the arms' together: the run is let go if the body stands | A held arm is not caught (the catch does not begin on an arm with another placement, R2's held arm among them); `held_while_catching` counted; a grab of the trunk holds the body up, `bHeldUp` ends the run |
| A hand on the floor (the touch) | The arm's target is held in the chest's frame; the arm gives at the touch by `arm_touch_stiffness`; a hit moves the body over the propped arm | The same | As above |
| On the hands (the trunk landed) | Lying's rules (the cover, L3's palms) after the catch is let go over `poses.fall_blend_s` | Lying's | Lying's; a grab of the propping arm is R2's held arm once the run is let go |

The scenarios that hold it: `fall_phase_catch_hit`, `_hold`, `_push` (R3's), rewritten for whatever L5 switches.

**Risks.** The energy (strong arms add it before anything touches); a turn that brings the head down (the first turn trial cost two
head strikes); the shove forward (decision 58: it is called a fall late, and the run begun at the sign made it worse); an elbow that
looks broken although it is within its range; the arbiter (an arm sent to the floor is an arm taken from the cover: the crouch's
lesson); single-seed fall rows that flip with any change of the stance (judge on 53 falls and the scorecard together, not on six).

## Journal

- 21:17 the window begins. Read: `CLAUDE.md`, the memory, `docs/active-ragdoll.md` section 8 (L4 to L8), decisions 100, 101,
  137, 140 to 146, 151, 153, 164 to 172, the criteria C14 to C17, C25, C41 to C51, `docs/testing.md` on L5 (step 1, the first
  trial, items 1 and 4) and on L6 (steps 1 and 2, the jerk as a figure), the area "falls and the get-up" of `docs/pitfalls.md`.
- 21:25 the scorecard's falls three ways on today's files (`Saved\Natural\w7_today`, `w7_cand`, `w7_turn`): today, decision
  143's first trial, the first trial with the second's turn and the run begun at the sign.
- 21:25 to 21:55 decision 143's trials measured again on the new body (88 falls a setting, `Saved\Recon\w7\falls`); the stiff
  arms are the energy; the falls backward changed by both trials; `fall.back_plain`, `fall.turn_head`, `fall.far_arm_forward`
  (tried, 0); the ninth reading's findings on `fall.ready` put right. 21:55 commit `ab5807c` (all at 0, every hash).
- 21:55 to 22:21 the hands further ahead (`catch_ahead` 2), the arms 3 and the cap 0.35: C14 to C17 within on the scorecard; the
  switch renamed `fall.plain_falls` and widened to the head and the knockdown; the suite with the values on, the six tools:
  all pass but the stand's 133 first attempts. 22:21 commit `422c56e` (at 0; decision 173).
- 22:21 to 22:40 FR-63's `getup.over_surface` built at 0 (no attempt reached it on the stand); the stand on seeds 4 to 6 (140 and
  140): **L5 switched on** (decision 174), baseline `l5_on`, 63 scenarios with falls moved.

## L6's plan (stage 3)

**What is built.** Decision 145's second trial is L6's direction (`getup.start_order` 1 with `getup.ease_s` and
`getup.start_order_s` 1.2: the start crossed part by part, the trunk and head, then the arms, then the legs, over 1.2 s with the
clip's clock waiting while the muscles come up). It was measured on the body before FR-66 and FR-67 (`getup.rate` 0.75 since): it is
measured again on today's files (L5 on). Then what kept it off: the scenarios timed to today's get-up (put right one by one by what
each shows, as decision 160's edge scenarios were), the two large steps of a target that its later timing meets (a held arm that
yields, decision 47's, and the crouch fall's propping arm let go as its way turns), the head lowered a little fast in a cover while
rising. Then the roll's start (nearly half of the stand's get-ups, twice as abrupt; decision 137: "absolutely all"), then L4's half
while getting up (a hit frees the struck part of the world's pull).

**Scenarios and figures.** `control.get_up.first_seconds` (a hand's and a foot's fastest and their largest change of velocity
between two frames over the first 0.6 and 1.2 s; `docs/recon/living/l6_jerk_read.py`) on the stand's get-ups by how they begin (a
clip, a roll); R2's gate on six seeds (135 of 150 first, 10% given up at most, no pose held over 1 s, 2.6 to 4.2 s to standing, C27);
the pressed and the held stands; the suite; C25.

**What a hit, a push and a grab do in the new phase** (the gathering, the first 1.2 s of a get-up):

| In the gathering | A hit | A push | A grab |
| --- | --- | --- | --- |
| The parts crossing to the clip's first pose, the clip's clock waiting | As in any get-up: decision 20's hit takes the carry's share by its impulse (with L4's half: the struck part freed of the pull at once), a hit on the head over `behaviour.protect_from_head_ns` gives the attempt up to cover | A press holds the clip as it holds it now (the carry's share by the press) | A held arm yields or pulls in (R2's held arm, `getup.arm_answer`), a drag by two hands gives the attempt up (`getup.drag`) |

**Risks.** Every change to the get-up's pauses has cost R2's gate (N7, R2); the gathering is an order of the parts, not a slower
cross of the whole pose. Scripts timed to today's phases. Read: falls and the get-up; the solver.

## Journal, continued
- 22:47 L6 begun: decision 145's second trial measured again on today's files with every table.
- 22:47 to 23:02 L6's gathering measured again (it halves the clips' jerk, not the rolls'), nine scenarios moved, every table: **on** (decision 175), baseline `l6_on`; C21 4.7 s for 4.1 written for the owner.
- 23:02 to 23:28 the roll's start (`getup.start_order_roll`, three roll poses by tuning) and L4's half while getting up (`getup.hit_frees_part`, `reactions.rising_flinch`): built, measured, nothing on (the films small, one scenario fails with L4).
- 23:31 to 23:41 L7: `perception.guard_both` built, three scenarios, on in the files (decision 176; it acts only in a session with -Perception), baseline `l7_guard`.
- 23:43 to 00:02 the window's code read by an independent agent: nine findings put right; with the ready phase judged by the state the body braces on the wall it is struck toward (200 N*s) and stays up; FR-62's wall-side scenario at 280; every table; baseline `w7_fix`.
- 00:02 to 00:11 the roll threshold 60 for 50 (decision 177): fewer rolls, the stand's jerk about halved, attempts as today; every table; baseline `l6_roll60`.
- 00:12 to 00:21 `fall.catch_thing` (at 0) and the second hand to a side measured: together with the trunk at 200 N*s, not before it.
- 00:27 corrected: C14 by blows on the values as switched on is 71% of 7, not the 100% of 5 written from an earlier set (the commits 422c56e and fa51395 say 100%).
- 00:30 to 00:36 the morning page published (https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX); the gathering over 1.0 s tried (not kept); the elbows at the touch measured (C48).
- 00:42 to 00:50 the second independent reading (the code since 6a74663): six findings put right, one on the switched-on path; every hash, the stand as before.
- 00:56 to 01:13 FR-63: the table's given-up attempts read (a body bent over the edge, its clip on the floor); `getup.over_surface` measured from the floor under the pelvis takes them: 43 of 48 table falls at the first attempt for 32; every table; **on** (decision 178), baseline `fr63_over`.
- 01:15 to 01:18 three scenarios of a hit, a push and a hold in the gathering (C26); the page's version 2 with FR-63's film.
- 01:37 to 01:51 the fall forward from a blow put back as it was (decision 179, `fall.plain_blow_ns` 100), baseline `plain_blow`; `fall.catch_reach_forward` at 0.75 (0.65 tried: elbows in range, C14 by hand 80%).
- 01:53 to 02:05 the third independent reading (five findings put right) and the body lying on the tabletop: `getup.over_feet_cm` 95, **on** (decision 180), baseline `fr63_ontable`.
- 02:27 to 02:31 every table on the final files (`Saved\Checks\w7_final`); C12 on the owner's recordings (127 false alarms of 341 threats); the stand on six seeds 286 first of 300.
- 02:07 to 02:10 the bootstrap, 16 of 16; the plan document's tabs (PRD, Decisions, Active ragdoll 2) brought in step with `e405317` by a background agent.
- 02:11 to 02:17 L4's half while getting up: a part a hand holds gets its pull back; with it on the whole suite passes; left at 0 (the film small).
- 02:20 to 02:24 a shorter rest before a get-up (no gain) and the second hand after the first's touch (no time): neither kept.
- 02:33 to 02:46 the roll's pose: C fails the rolls to the front in the files; the thigh's turn at -25 rolls and softens the foot, hard to see: at 0.
- 02:46 the page's version 6 (what to try in the headset); the memory.
- 02:50 C12: 273 of the 341 threats are a hand held near the head; the files unchanged.
- 02:51 the fourth independent reading (the whole window's diff, the switched-on paths where they meet) begun; the journal written at 02:51.
- 02:53 to 02:55 the get-up at a wall looked at: on the final files the 24 wall falls of three seeds and the fall forward into a wall all stand at the first attempt; a check of the clip's end against the wall built, never triggered, taken out.
- 02:56 to 02:56 the knockdowns by two hands (`Tools\knockdowns.ps1 -ByHand`): 8 of 8 with the window's files (at rest within 2.18 s, 37.4 J at most, the bound 40), 8 of 8 without (1.68 s, 29.7 J).
- 02:51 to 03:07 the fourth independent reading: four findings put right (the guard's second arm goes to the catch; the plain fall decided again as the fall is called; the over-surface window to 2.3 s; fall_back_r3 tests R3 again); every table; baseline `w7_close`.
- 03:11 to 03:13 the palm turned toward the floor further (`fall.palm_share` 0.67, the wrist's limit, for 0.6): the palm's angle to the floor at the touch 75 degrees in the median for 78 (89 palms), the falls' table as before (one forward fall less with a hand first): no gain to show, left at 0.6.
- 03:19 the knockdowns by two hands read row by row: the 37.4 J is the fall to the right (90 degrees), where without the window's files the head met the floor at 4.04 m/s and with them a hand is first and the head comes down at 0.15 m/s: the gain is the bracing arm's work, under the bound of 40 J; nothing to put right.
- 03:23 to 03:30 the bootstrap after the fourth reading's code: its first run failed at the documents' check (a value tried and taken out named in backquotes in `docs/testing.md`, committed without the check: put right); again: 16 of 16 in 181 s.
- 03:31 to 03:32 `fall.catch_reach_forward` 0.65 and 0.7 again on the 80 falls (`Saved\Sweeps\w7_reach`): the elbows of shoves by hand at the touch 66 and 59 degrees bent in the median for 56 (blows 86 to 87 in all three), one forward fall fewer with a hand first (21 of 28 for 22), the slowest rest 3.72 s for 3.21 at 0.65: not clearly better, 0.75 kept.
- 03:33 to 03:33 repeatability under load: `fall_wall_side_braces`, `getup_gather_hit` and `getup_on_table_stands` 30 times each, eight processes side by side (`Saved\Sweeps\w7_rep90`): one pair of hashes each, 90 of 90; and `guard_both_hit`, `fall_ready_begins_at_sign`, `fall_catch_forward` the same way (`w7_rep90b`): 90 of 90.
- 03:35 to 04:06 L6: an upright body at its clip's end on one foot has stood (`getup.stood_one_foot_s` 0.5): found by the stand's given-up attempts, filmed, every table, switched on under the delegation (decision 181); baseline `w7_onefoot`.
- 04:09 the morning page's version 9: decision 181's two films (17 and 18) and its line.
- 04:10 the stand's attempts still given up read (13 on the fixed falls): at the table on seed 2 (trials 35, 40) the head lies under the tabletop and the clip lifts the trunk into it from below, the legs in the air: getting out from under the table is M4b's, left. 
- 04:12 to 04:32 L6: a body the carry holds is not held up (`getup.held_up_carry` 1): found by the stand's given-up attempts, filmed, every table and the held stand, switched on under the delegation (decision 182); baseline `w7_carried`.
- 04:34 the morning page's version 10: decision 182's two films (19 and 20).
- 04:36 to 04:48 the fifth reading (decisions 181 and 182): three findings put right (a body a hand holds or its clip lowers is held up as before; one foot's time counted without a break); every table; seeds 4 to 6 the same way; baseline `w7_final`.
- 04:49 to 04:53 the bootstrap on the window's last code: 16 of 16 in 203 s.
- 04:53 the 8 attempts still given up on the fixed falls are all at the table and the chair (the head under the tabletop, the legs caught): M4b's.
- 04:55 the stand with a viewer at 70 cm (`-Near 70`, `Saved\Matrix\getup_seeds\w7_near_final`) on the last files: 150 of 150, 113 at the first attempt (110 before decisions 181 and 182, 117 without the window); no body begins afraid.
- 04:58 to 05:06 the pressed stand with 181 and 182: 138 stand while pressed for 119, all of it 181's: upright pressed bodies that fell from standing now stay up (filmed); kept on.
- 05:07 to 05:11 the stand held by one hand with 181 and 182 and without (`w7_hold1_final`, `w7_hold1_off182`): the same, 146 of 150 end standing, 30 pulled free and stood, 34 at the first attempt for 33.
- 05:13 to 05:12 how often the carry lifts the whole body: 30 of 150 get-ups, at 2.0 s of the clip in the median (read only); written as R7's question in Status.
- 05:15 to 05:34 the carry eased while it holds the body in the air (`getup.lift_cap_share`, at 0, every hash of `w7_final`): 8 lifts of 150 for 30 at 0.9, the stand the same, every table; a small difference on the film: left at 0 for R7.
- 05:34 to 05:38 the bootstrap on the last code: 16 of 16 in 190 s; the lift limiter's code given to a reader.
- 05:39 repeatability under load: `getup_one_foot_stands` and `getup_carried_stands` 30 times each, eight processes side by side (`Saved\Sweeps\w7_rep60`): one pair of hashes each, 60 of 60.
- 05:38 to 05:49 the lift limiter read: no defect; a gap added (`getup.lift_release_share` 0.8, at 0 every hash of `w7_final`), every table at 0.9 again; then the close.
- 05:50 to 05:53 the bootstrap on the window's last code: 16 of 16 in 193 s. The window's work ends here; the close done (Status, CLAUDE.md, memory, the plan's tabs, the page's version 12).
