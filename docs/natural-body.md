# The natural body: requirements and plan

Proposed on 25 November 2026. **Since 26 November 2026 this track's order of work is replaced by the second architecture of the active ragdoll** (decision 8 of [`docs/active-ragdoll.md`](active-ragdoll.md#10-decisions-for-the-owner)): [its section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts) is the one order of work of the project and says where each part below went; the project's status is [`docs/PRD.md`, "Status"](PRD.md#status); the measurements are in [`docs/testing.md`](testing.md). What stays here: the criteria C1 to C26 and C28 to C51 with their human figures (C41 to C51 are the owner's of 29 November 2026, set by eye on films, with the audit's 71 rows beside them; C27, written in [`docs/active-ragdoll.md`, section 6](active-ragdoll.md#6-requirements), is here since 29 November 2026, after C21), as measures; C1 and C2 became budgets of authority. Every figure in a criterion is a proposal for the owner to set unless a decision names it. The parts N1 to N9 below are the designs as written on 25 November, each with a line on where it went; their scenarios and steps are plans, and what was built is in `Scenarios/` and `docs/testing.md`. The same text is the tab "Natural body" of the plan in Claude Docs, kept in step by hand.

The NPC's body is physically honest and stable, but nothing yet measures whether it moves and reacts like a living person. This plan defines what natural means in figures and lays out nine parts, N1 to N9, that take the body there. It is a proposal: every figure in a criterion is for the owner to set.

## Goal and principles

The goal is a body that behaves and reacts as a real one does: to a touch, a blow, a hold and a fall, and to what it sees coming. "Natural" is defined here by seven rules. Each has measures in "Requirements and criteria" and a part that builds it.

| # | Rule | What it means | Built in |
| --- | --- | --- | --- |
| 1 | Every force comes from inside the body | Muscles are torques between two bodies of the character; the floor and whatever touches the body do the rest. The world-space assist is the one exception today, and this track drives it to zero for an upright body. **Superseded on 26 November 2026 by the owner's decision on authority:** a capped, measured pull from the world toward the reference is allowed where a budget says so (0 for a falling or lying body; for an upright one the assist stays, decision 237; the get-up what it takes, then down in R7), and any contact from outside takes it away (`docs/active-ragdoll.md`, sections 5 and 7) | N2, N7; now R4, R7 |
| 2 | Soft by default, stiff on purpose | A relaxed limb gives way to a finger. The body stiffens only when it braces, carries or catches itself | N2, N3 |
| 3 | Mechanics first, then reflex, then intent | For the first tens of milliseconds after a hit it did not see, only passive mechanics act. A reflex follows, a deliberate answer comes last | N4 |
| 4 | The body protects itself | Falling, it reaches for the floor and keeps its head off it. Hit, it guards the place. On the floor, it covers itself while whoever struck it stands over it (27 November 2026) | N6, N5; now R3, R5, and R10 (27 November 2026) |
| 5 | The body perceives | It sees what comes at it and where the player is, and it feels a hold. It looks, and it answers before contact when it has the time | N5 |
| 6 | Never frozen, never the same twice | It breathes and shifts in every state, on the floor too. The same push twice gives two answers of the same kind, not one motion played twice | N7, N9 |
| 7 | Nothing jumps | No target, strength or pose changes in one step. This is a rule of the project already; the track adds its measure | N1 |

**What this track does not loosen.** The rules of `CLAUDE.md` hold as they are:

- The body is simulated and can be interacted with at every moment (FR-18). A clip or a pose is a target for the muscles, and since 26 November also for the authority's springs within a budget; the body is never moved, only pushed.
- The character does not know the pawn. What the body sees reaches it the way a hold does: told by the session or the run, which know both sides.
- Physics timing is fixed and a run repeats. A run with the same seed gives the same hashes, with variation on or off.
- Every number is a tuning value in `Config/Tuning`, with no default in code.
- Every new behaviour sits behind a switch. With the switch off the suite's hashes are those of the baseline. A part that changes the body's base (R4) takes a new baseline and new tables instead (the owner's decision of 26 November; `docs/active-ragdoll.md`, section 7).
- Measuring changes nothing: a new measure is shown to leave every hash as it was before it is used.

**Not in this track, though part of the same goal:** soft tissue (FR-16) and impact audio (FR-15) stay in M5, and the face (FR-23) is a track of its own since 4 December 2026 (decision 304, [`docs/face.md`](face.md)); walking and sitting stay in M4b; health and speech stay after M5. The track gives them one read-only view to work from ("what the body expresses", in N5).

## Where the body is now

What the body did and lacked on 25 November 2026, when this track was proposed, is in
[`docs/history/natural-body-parts.md`](history/natural-body-parts.md#where-the-body-was-on-25-november-2026), moved whole on 29
November 2026. What it does and lacks now is the audit of that day, [below](#the-audit-of-29-november-2026-every-row-what-was-measured-and-where-it-went),
and the status in [`docs/PRD.md`, "Status"](PRD.md#status).

## Requirements and criteria

The track adds nine requirements and 26 criteria (and, on 27 November 2026, thirteen more, C28 to C40, for the owner's FR-44 to FR-55 of `docs/PRD.md`; they are at the end of the criteria). Every limit below is a proposal: the owner sets each figure when its part begins, as for every milestone. "Today" is what the body does on 25 November 2026, as N1's first scorecard measured it (`Saved\Natural\before_track`; `docs/testing.md`, "N1"). Limits changed after measuring: C46's feet fore and aft, 5 cm proposed and 8 cm by the owner's word on L2's films, where 6.5 cm had been measured (decision 125); C51 (decisions 158, 443), C49 (459), C43 (461), C48 (462), C47 (463), C29 (464); C10 and C21 became measures (126, 445).

### Requirements

| ID | Requirement | Priority (proposed) | Part |
| --- | --- | --- | --- |
| FR-24 | The naturalness of the body is measured: every run records how a fall meets the floor, reaction timing, joint effort, stillness, compliance, sway and the likeness of the pose, and a scorecard holds them against the criteria | Must | N1 |
| FR-25 | An upright body is held up by its own joint torques: the world pulls on it with nothing while it stands, flinches or staggers | Must | N2 |
| FR-26 | Each joint has a person's strength, and the body's tone rises when it braces and falls when it relaxes or is dazed | Must | N3 |
| FR-27 | After a hit it did not see, the body moves by mechanics alone, then by reflex, then by intent, at a person's delays | Must | N4 |
| FR-28 | The body sees what moves near it and feels what holds it: it looks, braces before a blow it saw coming, guards, and pulls against a hold | Must | N5 |
| FR-29 | Falling, the body reaches for the floor, brakes with its arms and keeps its head off the floor (this sharpens FR-4) | Must | N6 |
| FR-30 | On the floor the body breathes, settles and stirs, and it gets up without holding a pose (this sharpens FR-5) | Must | N7 |
| FR-31 | The head turns on its neck, and the fingers take a pose that fits what the hand does | Should | N8 |
| FR-32 | Two runs with different seeds differ as two meetings with a person do, and a run repeats from its seed | Should | N9 |

### Criteria

**Forces and stiffness**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C1 | Nothing pulls on an upright body from the world | The assist's force and torque share from the world while standing, flinching and staggering | 0.0062 of body weight and 3.1 N·m standing; up to 0.18 of body weight in a flinch; no force and up to 328 N·m (pelvis, chest and head added up) in a stagger | None | 0. Since 26 November a budget of authority (`docs/active-ragdoll.md`, section 5): 0, with the old upright assist the one recorded exception, a lasting part of the body since decision 237. The scorecard holds the assist itself to 0 and so reads C1 out; the exception is not applied there | N2; now R4 |
| C2 | The get-up is the body's own | The assist's mean force share while getting up | 0.27 of body weight (the led get-up of 26 November: 1.16) | None | 0.10 or less. Since 26 November the get-up's budget of authority, set by the owner and brought down in R7 | N7; now R7 |
| C3 | The ankles are as stiff as a person's | Ankle stiffness of both legs over m·g·h | 2.5 (800 N·m/rad a leg; m·g·h is 637 N·m: the centre of mass stands 0.81 m over the ankles) | 0.64 to 0.91 | 0.6 to 1.0 | N2 |
| C4 | Relaxed joints are soft | Stiffness of the wrist and the neck in the standing tone | 40 and 40 N·m/rad. **Since 7 December 2026 (decision 455):** for a calm upright body the neck 24 (`tone.relaxed.neck.stiffness` 0.6) and the wrist about 5 by its factors (40 × 0.94 × `tone.relaxed.arms.stiffness` 0.5 × `tone.relaxed_joints.hand.stiffness` 0.27), `tone.relaxed_calm_only` 1 | 3 to 4 passive, 19 stiffened (wrist); 24 (neck, a model's fit) | Wrist 10 or less; neck 20 to 30 | N3; now R4 |
| C5 | Each joint is as strong as a man's | Each joint's torque cap against the published peak of its stronger direction (the scorecard reads the largest cap each joint has in the 62 s stand, `control.effort.joints.<j>.cap_nm`: the braced cap, not the calm one of decision 455) | Ankle 250 against 112; hip 250 against 178; elbow 80 against 51; wrist 80 against 25; knee, shoulder, neck and spine fit | The table of peak torques | Within a fifth, or the reason is written down | N3 |
| C6 | Bracing is felt | Displacement under the same push, relaxed over braced, on the chest and the forearm | No tone. 20 N from the front: the chest gives 1.3 cm, the forearm 8.9 cm | The wrist stiffens 5 to 20 times | 2 or more | N3 |
| C7 | No muscle lives at its cap | Share of upright frames in which a muscle is at its cap, in quiet standing and after a push that is recovered | 0 standing; 1.6% at most | None | 5% or less for any joint | N1, N3 |

**Timing**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C8 | Mechanics come first | The run with reactions and the run without are the same until the reflex delay has passed (N4's `react_passive_first`, not built; the scorecard reads the first change of a strength and of a target, `first_strength_change_s`, `first_target_change_s`) | They differ from the frame of the hit | The trunk first moves at 106 ms, the head at 142 ms | Passes | N4 |
| C9 | The reflex comes at a person's delay | `first_target_change_s` after a hit that was not seen | 0.011 s, all of 8 hits | 0.07 to 0.11 s | 0.07 to 0.11 s; a measure since decision 126: the reflex delay is 0 in the files | N4 |
| C10 | The step comes at a person's delay | `step_lift_s` and `step_land_s` after the hit | 0.033 s and 0.30 s (80 N·s on the chest) | Lift 0.24 to 0.33 s; down by 0.44 to 0.58 s | Lift 0.20 s or later; down by 0.58 s. The track's decision 3 (`docs/decisions.md`, the second table). **A measure, not a bound on this body's step, since the owner's decision 126** ("leave it": the step at once, the delays at 0) | N4 |
| C11 | A blow that is seen is met | The struck part's displacement, seen over unseen; how long before the contact the brace began | No difference; no brace before a contact | 0.6 (17 mm against 28 mm); muscles on 65 to 145 ms before | 0.7 or less; 50 ms or more, for a threat in view for 0.35 s | N5 |
| C12 | A gesture is not taken for a blow | `control.perception.false_alarms` over the owner's recordings of ordinary play | Not applicable | None | 0, or accepted one by one | N5 |
| C13 | The body looks | Mean gaze error on a slowly moving hand (`control.perception.gaze_error_mean_deg`); share of quiet time with the gaze on the viewer (N5's `gaze_on_viewer_share`, not built) | No gaze | None | 15 degrees or less; more than half | N5 |

C8 to C10 since 29 November 2026: L2 of the living body tried a person's delays at its end, as a switch of their own, and the owner left them at 0 (decision 126; [`docs/active-ragdoll.md`](active-ragdoll.md#l2-the-legs-the-step-and-the-stance),
decision 103, the owner's choice of that afternoon: the step first; the owner's "almost" on a push of 30 N·s into the chest with them was of the step). C11 to C13 stay with the guard, L7.

**Falling**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C14 | The hands meet the floor first | Share of falls forward and sideways, felled by hand, in which a hand or forearm touches before the trunk and ahead of the chest along the fall (the track's decision 11; `hands_ahead_first`) | 86% of 7 by hand, 80% of 5 by blows; wherever it lands 100% and 80%. The head strikes the floor all the same (C15, C16) | 98% of young adults' sideways falls | 80% or more | N6 |
| C15 | The head stays off the floor | Share of falls by hand in which the head strikes the floor, coming down at 0.5 m/s or more (the track's decision 12; `head_struck`) | Strikes it at 0.5 m/s or more: 67% of 12 by hand, 50% of 8 by blows; touches it at all: 83% and 75% | 11% of young adults' sideways falls | 15% or less | N6 |
| C16 | A head that does land, lands softly | The head's downward speed at the floor, 90th percentile, falls by hand; the same for blows of 200 N·s, reported | 4.5 m/s by hand, 2.8 m/s by blows | 1.7 m/s in a soft backward fall, 3.2 m/s in a hard one | 2.0 m/s or less by hand; under 3.2 m/s for the blows | N6 |
| C17 | A fall still ends as M3 asked | Rest within 3 s, 40 J or less from the body's own muscles, 2 cm or less into the floor | 1.3 to 2.2 s; 5.6 to 25.5 J; 1.2 cm | None | As they are | N6 |

C14 to C17 are R3's gates ([`docs/active-ragdoll.md`, R3](active-ragdoll.md#r3-the-fall-as-the-references-drive-it)). R3 was built
behind switches at 0 and not switched on (decision 58 there; its catch, head, palms and turn are on as L5's landing since
30 November, decision 174, its blend, `fall.blend`, since decision 586): its variant A brings C15 down (by hand 9% of the scorecard's falls
against 55%) but does not meet C16 by hand nor, on a larger set of 96 falls, C14 by hand; the figures are in `docs/testing.md`, "R3".
**Since 29 November 2026** (decisions 100 and 104): the owner saw A beside today's body on seven falls and saw no softening by the
arms, so R3's catch was not switched on then; L5 of the living body builds the landing on the hands anew, with C48 and the owner's look as
its gate and C14 to C17 as its bounds. Falls backward are accepted as they are.

**On the floor and getting up**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C18 | A lying body is alive | `stillness.longest_still_s` while lying (the key read: `stillness.longest_still_by_state_s.lying`) | 5.0 s at most, 3.0 s in the median of 20 falls (runs of 10 s; a limb settles for a second or two first) | People breathe 12 to 20 times a minute | 1.0 s or less. **Since 29 November 2026 (decision 102): by the breath alone, C51; stirring is not asked for** | N7; now L1 |
| C19 | A get-up never holds a pose | `target_still_longest_s` while getting up (the key read: `stillness.target_still_longest_by_state_s.get_up`); share of attempts given up | One pose asked for up to 3.6 s, the body still for up to 2.3 s; 24% (48 of 199) | None | 1.0 s or less; 10% or less | N7; now R2 |
| C20 | It gets up, mostly at once | Share of 50 falls that end standing; of those, at the first attempt; three seeds | 99%; 43, 45 and 44 of 50 | None | 95% or more (M5's figure); 45 or more | N7; now R2 |
| C21 | It takes as long as a person | Median time from the first move to standing, bare floor | 4.7 s in the median of 78 (3.2 to 6.4) | 2.6 to 2.9 s young; 4.2 s median at 20 to 50 years | 2.6 to 4.2 s. **For the body of 70 (FR-67) a measure, no longer a gate, since decision 445:** by the owner's own choices (a man's pace, 382; the turn onto the front, 388) the body on its back stands 5.6 s after its first move, today's reference | N7; now R2 |

C19, C20 and C27 with these limits (C21 a measure since decision 445) are R2's gate since the owner's decision of 26 November 2026 (`docs/active-ragdoll.md`,
decisions 16 and 21); C20's "45 or more" is read as 135 or more of 150 over the three seeds (since then the scorecard reads it as 45 or more on
each seed, the least of the three; `Tools\getup-seeds.ps1` prints the sum and judges each stand's own 90% only, not C20's first attempts); C19 to C21 are read by
`Tools\getup-seeds.ps1` and the scorecard. **Met at R2's gate on 27 November** (decision 52 there; the figures in
[`docs/testing.md`, "R2's gate with everything on"](history/testing-2026-11.md#r2s-gate-with-everything-on-27-november)).

**C27, the get-up's shape** (the "rocket on its launcher" the owner saw; written on 26 November 2026 in `docs/active-ragdoll.md`, section 6, and moved here whole on 29 November 2026). At the moment the pelvis passes 70 cm the trunk is within 45 degrees of upright and the farther foot within 30 cm of the pelvis over the floor. Measure: `control.get_up.rise_trunk_deg` and `rise_feet_cm` of every get-up, read on the stand of 150 on three seeds as the median and for each clip apart (`Tools\getup-seeds.ps1` prints it in R2's gate line). Limits: decisions 16 and 21. People: no figure found (the sample's side get-ups themselves pass 70 cm with the trunk 57 to 63 degrees over, decision 38). Before R1 70 degrees and 37 cm in the median of 150, with R1 60 and 25 (65 of 149 within both); met at R2's gate, 22 degrees and 28 cm in the median and by clip (decision 52; the figures in [`docs/testing.md`, "R2's gate with everything on"](history/testing-2026-11.md#r2s-gate-with-everything-on-27-november)).

**Standing, and from one time to the next**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C22 | It sways as a person does | Speed of the centre of pressure; its side-to-side RMS; `sway.period_s` | 12.9 mm/s; 4.8 mm; a period of 7.6 s (the idle clip) | 9.2 ± 1.6 mm/s; 4.0 ± 1.3 mm | 6 to 12 mm/s; 2 to 6 mm; no period. **The owner's eye, 29 November 2026 (decision 95): the stance looks natural as it is; not pursued** | N9 |
| C23 | No two answers are the same | The pelvis's path after the same 80 N·s push on three seeds; the outcome | Identical | Only a quarter of people even get up the same way | 2 cm or more apart after 2 s; the same outcome | N9 |
| C24 | The outcome tables do not stand on a threshold | The push matrix by the owner's table, the knockdowns and the stand, each on three seeds | Passed without variation; one row is known to sit on a threshold | None | All pass on each seed | N9 |

**Always**

| # | Criterion | Measure | Today | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- |
| C25 | Nothing jumps | `command_jump_max_nm` (a jump told from a fast motion); beside it `target_step_max_deg`, `strength_step_max`, `command_step_max_nm`; in every scenario (the scorecard's: the suite's but `measure_*`, `tune_*` and runs not in active mode) | A jump of 367 N·m; over 100 N·m in 55 of 86 scenarios; 0.1 standing (367 and 55 of 86 are of the reconnaissance's quick report; the report `before_track` has 399 N·m, `docs/testing.md`, the reconnaissance). Of N1's three cases the 28 degrees of the thigh after a lift and the 399 N·m of an ankle are defects; the 127 degrees as a get-up begins ask 2.7 N·m and are as intended | Set after the repair (the track's decision 15), now in R4, which took N2's open steps; until then no larger than the baseline's, 439 N·m since 26 November, held over the suite's whole set by `Tools\suite.ps1 -MaxCommandJumpNm` since decision 443 | N1 on |
| C26 | The body can be interacted with in every new phase (FR-18) | A hit, a push and a hold during the brace, the reach, settling, the roll, the crouch | The get-up has these three scenarios | Each new phase has its three | Every part |

Beside these, each part ends with the owner's look in a session, and the pose's likeness (`pose_prior`) and the time outside a joint's range are reported for every part and must not be worse than before it.

### Criteria added on 27 November 2026 (the owner's FR-44 to FR-55)

The owner's requirements of 27 November 2026 are in `docs/PRD.md`, FR-44 to FR-55, in the owner's words. Their criteria follow, in
the form of those above; every limit is a proposal, and where the owner's decision sets a figure the decision is named
(`docs/active-ragdoll.md`, section 10; decisions 40 to 48 all taken on 27 November 2026). "Part" is where each is built (`docs/active-ragdoll.md`,
section 8, R10 and the notes in R4, R5, R6 and M4b; decision 40). Where no human figure was found the limit is set from the body's own
measurement and the owner's look, and the row says so. The figures are in "Human reference figures", "Protection, pulls and commands".
"Today" in these tables is the state on 28 November 2026, its figures in `docs/testing.md` ("R10" to "C39's slow four"); a metric
marked "proposed" is not built yet.

**Pulled, kicked, lifted and thrown (FR-44 to FR-47)**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C28 | A yanked arm gives way before the body, and a hard yank fells it | `arm_lead_s` (measured since 29 November 2026: `effectors.list.<hand>.grab_lead` and the pull table's line; 0.117 s in the median of the 4 m/s row, the arm ahead in 12 of 12): from the start of a pull on a held wrist or forearm, the time the hand takes to travel 10 cm along the pull, against the time the chest takes to travel 5 cm, and how far the elbow opens toward the pull, both read within the reflex's delay (as measured on 3 December 2026: the held body, whichever the hand holds, 10 cm along the hand's way against the chest's 5 cm, over every held body but the chest in the pull table's fast row; the elbow's opening is not measured, and neither reading is bounded by the reflex's delay) (mechanics first, rule 3; what follows is `docs/active-ragdoll.md`, decisions 19 and 48); the outcome of each pull of the pull table | Not measured; with `reactions.hold_felt` a pulled limb is followed by a step and the arms go out (`Saved\Films\hold_felt.png`); of the grab's 93 pulls 2 fell | Not found | The hand first by 0.05 s or more; the elbow opens by 10 degrees or more toward the pull (set from the body and the owner's look); the pull table's fast row (4 m/s) fells it in the directions a table the owner sets with the pull table names | R4, R5 |
| C29 | Pulled along, the feet keep up | A hand that pulls a standing body by the wrist at 0.5 and 1 m/s for 2 s: the first foot's lift after the pull began (`step_lift_s`), the trunk's lean toward the pull, the largest distance over the floor between the centre of mass and the middle of the support | Not measured as such; of the grab's 93 pulls 57 step, 34 stand and 2 fall (since 29 November the pull table's line reads the first lift and the falls of every held body pulled along the floor at 1 m/s or less; 0.5 m/s is not run and the centre of mass over the support is not read) | After a pull at the waist young adults lift a foot at 0.31 to 0.32 s and mostly take one side step with the leg the pull loads | A lift at 0.20 s or later and by 0.45 s (since decision 464 the first foot off the floor for four frames, a pull at the calf left out, by the median, and none after 0.8 s); no fall at 1 m/s or less; the centre of mass back over the support within 1 s of each landing | R4, R5. Since 6 December 2026 a pulled body is led through the recorded walk of the pull's way (decisions 409 and 432), turned to the hand since 7 December (434, 455); the pull table with `-Enforce`: C29's row 0 of 17 fell (decision 443) |
| C30 | A kick at a leg: a weak one is stood, a strong one fells | The sweep table: the kick at the shin, the calf and the knee from the front, behind, outside and inside, at three speeds; the outcome of each (stood, stepped, fell) and the impulse the leg felt | The kick into the thigh 108 N·s and three to six steps, into the calf 73 to 75 N·s and five steps; none fells | Not found for a standing person (trip studies are of walking) | The owner's table of outcomes (decision 43); the outcome decided by the mechanics, as the push matrix's is | M4 (rest), R4. The sweep table is `Tools\kick-table.ps1`; the sweep of a loaded leg fells from 5 m/s (`reactions.sweep_fell_from_mps` 5, decision 231) |
| C31 | Lifting the body is an effort that shows | Two hands that hold the chest of a standing body and rise 30 cm at 0.3 m/s: the hands' gap to their targets (`hands.csv`), how fast the pelvis rises, the feet's load, the force the grab's joints carry (what the controllers' vibration follows in a session; a scenario has no pawn) | Two hands of 300 N lift a lying body's chest to 34 cm and slip; on a standing body 600 N of 785 leave 185 N on the feet (worked out, not measured) | Not found | The hands 10 cm or more behind their targets while they carry more than half the weight; nothing launches; how much may be lifted is set after measuring 300, 400 and 450 N a hand (decision 46; 300 N kept, decision 487); nothing launches is read as no part over 4 m/s | M4 (rest) |
| C32 | A throw goes where the hands throw | After a swing of both holding hands and the grips opened: the angle between the pelvis's travel over the next 0.5 s and the hands' swing; the outcome by the swing's speed | Not measured | None | Within 30 degrees; the outcome grows with the swing's speed (stood, stepped, fell), as the push matrix's does with the impulse; the scorecard judges it as the travel of the standing throws growing with the swing, out with 300 N hands, kept (decision 487) | M4 (rest), R3 |

**Protection on the floor and the choice (FR-48 to FR-51)**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C33 | A body the player stands over stays down, and one that was rising lowers itself | A body the player has felled or hit within `behaviour.fear_fade_s` (afraid, decision 41), with the player within `behaviour.near_cm`: attempts begun. An attempt under way when the player comes near: the time to its end, and the pelvis's and the head's downward speed as the body goes down (`control.behaviour.begun_near_afraid`, `lowerings`; `Tools\getup-stand.ps1 -Near 70` on three seeds) | Met (R10, `behaviour.fear` and `stay_down` on, decision 67): no attempt begun afraid with the viewer near; 50 turned back within 0.16 s; the head down at 1.86 m/s at most, the pelvis at 0.94 | A simple reaction to something seen takes 213 to 231 ms | No attempt begun while the player is near and the body is afraid (decision 41); an attempt given up within 0.5 s; the head under C16's 2.0 m/s and the pelvis under 1.0 m/s at the floor (set from the body) | R10 |
| C34 | The protective pose covers the place | In the protective pose: the gap from the nearer point of each forearm or hand to the place it protects (the face and the head, the chest and the belly, the groin, a leg); the time from the hit or the threat to the pose (`control.behaviour.covers`: `one_within_s`, `both_within_s`, `gap_left_cm`, `gap_right_cm`) | Met on the floor (R10, `behaviour.protect` on, and `protect_held_leg`, decision 73): the head 0.51 s, the trunk 0.52 to 0.56 s, the groin 0.50 s, a leg 0.17 s lying and 0.56 s kneeling; held 3 s. Upright, the guard raises one forearm before a fist held at the face in 0.5 s (behind `perception.guard` 0) | Not found (covering up is described, not measured) | One forearm within 10 cm of the place within 0.6 s of the hit, both within 15 cm for the head; held for `behaviour.protect_hold_s`; the targets never jump (C25). **Since 29 November 2026 (decisions 98 and 99): the palms touch the place and the head's cover has its elbows together, C43, in place of the 10 and 15 cm**; the rising leg's cover at 0.63 s taken as it is (decision 469) | R10, R5; now L3 |
| C35 | Dragged, it struggles by chance and breaks free by mechanics | On the stand of drags on three seeds (two hands that drag it 2 m by the ankles or the wrists; one hand does not move a lying body): the share of drags in which it struggles (drawn once a drag); of its attempts, the share after which every grip has let go, less the share of the same drags with the struggle off in which the grips let go by themselves; for each grip that came off, the rule that let it go; the time from free to standing (`control.behaviour.struggles`; `drag_lying_*_struggles` and `drag_lying_*_still` on twenty seeds) | With the struggle at 0 (`behaviour.struggle`, built at 0 by decision 72; 1 in the files today): dragged, it lies on its muscles alone (decision 18). With it on: drawn in 9 of 20 drags of each kind; by the ankles every attempt frees the body by the grips' own rule, by the wrists none; 9 of 18 in all; standing 4.6 to 5.8 s after free; within C25 | Not found | Struggles in 40 to 60% of drags (the owner's 50%); 35 to 65% of attempts free it, counted so (decision 44); no grip opened by anything but its own rules; free with the player away, standing in C21's time | R10, R6 |

**Upright protection: the groin, the solar plexus and the face (FR-54, FR-55)**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C36 | Hands near the face are guarded with both arms | A hand held 20 to 30 cm from the face for 0.3 s, still or slow: both forearms before the face; a hand held 60 cm away: nothing; a fast hand: anticipation (C11) | The guard raises one forearm, elbow down, before a fist held 30 cm from the face, in 0.5 s (behind `perception.guard`) | The face's defensive space ends 20 to 40 cm from it; the hand-blink reflex is about 70% larger with the hand inside it | Both forearms within 10 cm of the line from the hand to the face within 0.5 s; nothing for a hand beyond 40 cm (C12's false alarms). **Since 29 November 2026: and it reads as a guard on the film, C50** | R5; now L7 |
| C37 | A moderate hit to the face is held | After a hit on the head from 10 N·s up to the knockdown's 35 N·s with no fall (decision 43): the nearer hand within 10 cm of the struck place, from when to when | Not built | Not found | Within 0.8 s, for 0.5 to 2 s (N4's `react_touch_chest` asks within 1 s and gone after 3). **Since 29 November 2026 (decision 98): C41 in place of the 10 cm and the times: the palm touches, the hand of the blow's side, 2 to 3 s** | R5; now L3 |
| C38 | The groin and the solar plexus: a moderate hit bends the body, a strong one curls it on the floor | Moderate, 40 to 100 N·s by the body's own sum (decision 43): doubled over, both hands within 10 cm of the struck place, no fall. Strong, from 100 N·s: a fall, then lying with the hips and knees flexed 60 degrees or more and the hands at the place | 40 N·s or more into the belly doubles an upright body over for 2 s, the forearms across the belly (`poses.double_over`); a punch fells it by the pelvis's tilt (decision 11, a defect for R4); kicked there, it folds, sits down backward, rolls onto its back with its knees up and its hands at its belly, then lets go; the groin is not told apart from the belly | Not found | Moderate: no fall in `strike_punch_belly_*` and the groin's own scenarios; strong: the curled pose held 2 s or more before it stirs (R6), with no target jump (C25); the scorecard judges the moderate half only, the curl's 2 s is not read. **Since 29 November 2026 (decision 98): the hands as C42 standing and C43 on the floor, in place of the 10 cm** | R4 (decision 11), R5, R10; now L3 |

**Commands and the seated body (FR-52, FR-53)**

| # | Criterion | Measure | Today | People | Proposed limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C39 | A command is taken up in a person's time, then done or refused with a reason | `control.commands`: the time from the command to the first change of a target; done, refused (and why) or interrupted; for `get_up`, C21; for `give_hand`, the hand's gap to the player's nearest open hand; for `jump` (hopping in place until stopped), the feet's height and the hops' rate (`control.commands`: `first_motion_s`, `answer`; `Tools\getup-stand.ps1 -Near 70 -CommandAtS 3` on three seeds) | Met for `get_up`, `stop` and `give_hand` (R10, `behaviour.commands`, `give_hand` and `command_cover_react` on, decisions 67, 71 and 74; by the console, the desktop's U, J and H, the controllers' A, B and X): on 150 lying poses all answer at 0.30 s, 149 standing in the end; the offered arm reaches 0.30 s after the command and comes within 7 to 8 cm of the player's open hand (`command_give_hand_lying`). `jump` is M4b's | A simple reaction to a light 213 to 231 ms; to a spoken word not found. Hopping in place: 2.2 hops a second preferred, 2.0 to 2.9 across studies | The first motion within 0.2 to 1.0 s; give a hand: within 10 cm of the player's hand within 1.5 s; jump (M4b): the feet 5 cm or more off the floor, landing standing, 2.0 to 2.9 hops a second | R10, M4b |
| C40 | Seated, the seat carries the body and the seated verbs end as the owner said | The seat's share of the weight; the head pressed to the table by a hand: on the table while pressed, the body struggling; the chair kicked out: the pelvis on the floor before the trunk, the head's speed at the floor; the table pushed 30 cm toward the body: the chair goes over with it | No seated body | Sitting down in a fall backward makes the impact 18% slower | The seat carries 60% or more of the weight; the three outcomes as written in 45 or more of 50 seated starts; the head under C16's limit | M4b |

**What else holds for them.** C26 grows with them: the protective pose, the abandoned rise, the struggle, the offered hand, the seated
body and the jump are new phases, and each gets a hit, a push and a hold, as the get-up's phases have (`getup_phase_*`). The chances
of FR-50 are drawn from a seed that a scenario names and a session takes from a counter and writes into its recording, so that a run
repeats to its hashes (`CLAUDE.md`; N9's items 1 and 2, brought forward to R10); a scenario with seed 0 draws nothing and takes each
choice's fixed answer, as N9 has 0 mean no variation; the tables with a draw in them are run on three seeds (C23, C24). Every protective pose, the curl and the struggle are the muscles' work: the authority's budget for a body that lies is 0
(`docs/active-ragdoll.md`, section 5), and none of them makes the body kinematic or deaf to a touch (FR-18).

**Scenarios that measure them (proposed, `docs/active-ragdoll.md`, R10, R4, R5 and M4b; R10's built: the `protect_near_*`,
`protect_hit_*`, `drag_lying_*` and `command_*` in `Scenarios/`, the stand of drags and `drag_rising_wrists_falls` and
`escape_then_waits` not made; built for M4 on 28 November: `grab_yank_arm_fast`, `grab_pull_along_wrist`, the three
`grab_throw_*`; C36's are the `guard_graded_*` (the `guard_both_*` went by decision 584); the kicks at the leg are the `legs_kick_*`):** `grab_yank_arm_*`, `grab_pull_along_*`
and the pull table (C28, C29); `kick_leg_*` and the sweep table (C30); `grab_lift_two_hands`, `grab_throw_standing`, `grab_throw_lying`,
`grab_throw_rising` (C31, C32; made 3 December, and on 7 December `grab_lift_two_hands`, `grab_throw_standing_slow` and `_fast`, read by the scorecard);
`protect_near_lying`, `protect_near_rising_sit`, `_knees`, `_rise` (C33); `protect_hit_lying_head`, `_trunk`, `_groin`, `_legs` and the
same while rising (C34); `guard_hands_near_face`, `guard_hand_far_no_alarm` (C36); `strike_slap_face_holds`, `strike_punch_face_holds`
(C37); `strike_punch_groin_bends`, `strike_kick_groin_curls`, `strike_punch_plexus_bends`, `strike_kick_plexus_curls` (C38); the stand of
drags, `Tools\getup-stand.ps1 -Drag 2`, and `drag_lying_ankles_struggles`, `drag_lying_wrists_struggles`, `drag_rising_wrists_falls`,
`escape_then_waits` (C35); `command_get_up_near`, `command_get_up_held`, `command_give_hand_lying`, `command_refused_held` (C39); `seated_head_pressed`,
`seated_chair_kicked`, `seated_table_pushed` (C40).

### Criteria added on 29 November 2026 (the owner's review by eye, FR-56 to FR-61)

The owner looked at 57 films of the body on 29 November 2026 and said of each what reads as a living body and what does not
(`docs/PRD.md`, FR-56 to FR-61, in the owner's words; the figures in [`docs/testing.md`, "The audit against a fuller list of criteria
and the owner's review"](testing.md#the-audit-against-a-fuller-list-of-criteria-and-the-owners-review-29-november-midday)). These are
the rules that came of it. Where the owner named a figure it is the limit; every other figure is a proposal that its part sets with
the owner on a film. C41, C42 and C43 replace the 10 cm of C37, C38 and C34. The gate of each is the owner's yes on a film of two
halves, today's body and the new one (`docs/active-ragdoll.md`, decision 104); the figures bound it. "Part" is a part of the living
body, L1 to L8 ([`docs/active-ragdoll.md`, section 8](active-ragdoll.md#the-living-body-l1-to-l8)).

| # | Criterion | Measure | Today | People | Limit | Part |
| --- | --- | --- | --- | --- | --- | --- |
| C41 | The struck place is held by a palm that touches it, by the hand of the side the blow came from | After a blow the body stands (the head from 10 N·s, C37's range): which hand goes; the gap between the palm and the struck body's surface; from when to when. The same for the back of the head | The hand's body 9.7 to 10.8 cm from the point it is aimed at, which is 9 cm from the head's middle (this measure cannot read 0: the wrist is what is placed; over the suite's holds 7.4 to 10.8 cm), for 1.2 s; after a blow to the jaw from the right the left hand goes; nothing after a blow from behind | The owner's eye | The hand of the blow's side (either hand for a blow from straight ahead or from behind); the palm within 1 cm of the place for 0.6 s or more of the hold, pressing with 60 N or less as it arrives (decision 136, by the films the owner called natural; the run records only the largest press over the hold, not the press on arrival); the hold on the brow, `palm_hit_head_stands`, stays out by the owner's word (decision 511); held 2 to 3 s (the owner's); the back of the head held too, and the head not touched elsewhere on the way (decision 133). **Built at 0 on 29 November 2026 (night), on a body with flat hands:** the hand of the blow's side, the palm's least gap 0.0 to 0.7 cm on the head and within 1 cm for 0.6 to 1.6 s of 2.5, the back of the head 1.2 cm; it presses with 12 to 58 N at most as it arrives (`docs/testing.md`, "L3: the palm on the struck place") | L3: built at 0, films with the owner; on since 30 November (decision 170) |
| C42 | Hands at a struck belly or groin lie on it, the elbows by the body | Doubled over (C38's moderate half): each palm's gap to the trunk's surface at the place; where each elbow is against the wrist it carries and the trunk's side | 9.3 to 10.2 cm from the points the hands are aimed at (4 cm out from the place, 7 cm either side; over the suite's holds 7.8 to 10.2); the elbows turned out and pushed forward (the owner's look) | The owner's eye | The lower palm within 6 cm of the trunk's shape, the upper on the lower; no elbow ahead of its wrist nor further than 15 cm from the trunk's side (decision 136, by the films the owner called noticeably better) **Built at 0 on 29 November 2026 (night), on a body with flat hands:** the forearms across the trunk's front, the palms one above the other, 3.1 to 5.8 cm from the trunk (the lower lies on it, the upper on the lower), the elbows by the sides | L3: built at 0, films with the owner; on since 30 November (decision 170) |
| C43 | On the floor the hands hold the struck place, and the head's cover has its elbows together | C34's covers: each palm's gap to the struck place; for the head, where the forearms are and how far apart the elbows | The trunk 2.6 to 3.0 cm, the groin 8.8, a leg 5.3 and 18.8 (the second hand does not come); the head's cover has both hands behind the head ("as if doing sit-ups") | The owner's eye | The palms on the place for the trunk, the groin and a leg (both hands where both reach); for the head the elbows as close together as they go (the owner's: "a person does much the same, but brings the elbows as close together as possible"; since decision 461 the nearer palm within the row's human figure by place, the trunk 3 cm, the groin 8.8, a leg 5.3, and the elbows 45 cm apart or less, the cover he took in decision 170), the hands where the film of two variants settles them (behind the head as today, or the forearms before the face; corrected on 29 November, afternoon: "before the face" was the plan's reading, not the owner's word); C34's times. **Built at 0 on 29 November 2026 (night), on a body with flat hands:** the palms over the cover: the belly 4.4 and 4.8 cm (one palm on the other; the trunk's shape is not touched, the drawn-up thighs are in the way), the groin 2.5 and 9.9, a thigh 1.2 cm with one hand, in contact 0.93 s. The head's cover is not done (done since, decision 165) | L3: the trunk, the groin and a leg built at 0, films with the owner; the head's cover open then; all on since 30 November (decisions 165 and 170) |
| C44 | Knocked down by a blow to the head, the body on the floor holds its face | After a knockdown (35 N·s or more on the head): both palms on the face, from when, for how long | None: R10's cover answers a hit taken on the floor | The owner's eye | Both palms on the face, kept there (the owner's "and keep them there"); within 1 s of lying and until it gets up (proposal: today the body lies 1.6 to 2.0 s, so how long it lies holding its face is set on the film; that it is done on the floor is the plan's reading) | L3: on since 30 November (`behaviour.knockdown_face` 1, decision 170) |
| C45 | A push into the upper trunk is stepped off | The push matrix by decision 96's table (the owner's choice, and around it the plan's proposal): 10 N·s no step anywhere; 30 N·s into the chest or the upper back one quick step the way of the push; 80 N·s one or two steps; the side, the small of the back and the pelvis no step up to 40 N·s; 200 N·s a fall | 30 N·s stood without a step in 34 of 40 (the chest in 7 of 8); after 30 N·s into the chest the body leans back and returns. **On since 29 November 2026 (decisions 113 and 114):** the chest at 30 N·s stepped off in 8 of 8 with one step for balance and a follow, the foot off the floor 0.11 s after the blow; the matrix 160 of 160 with the row of 30 N·s judged by this table (`Tools\push-matrix.ps1`, whose default it now is); the row of 80 N·s is judged by outcome as before, and by the count the chest takes one or two steps in 4 of 8 pushes, as before L2 | People step from a platform pulse of 0.45 to 0.65 m/s (30 N·s gives the body 0.38) | The owner's: a step from 30 N·s into the upper trunk. The rest of the table is a proposal set on L2's films (decision 96, as marked on 29 November, afternoon); 80 N·s one or two steps a bound since decision 127, left to the soft legs (150). The matrix has no seed and is run once | L2 |
| C46 | After a step the body stays where it went, and its feet come back to a stance | After any recovery step: where the feet end against where they stood; whether the other foot follows; the feet's distance apart and fore and aft at rest, and how long after the last recovery step; the steps after a kick at a leg that it stands | After 80 N·s into the chest the chest goes 32 cm and the body ends 6 cm from where it stood; after a kick under the knee the feet end 38 cm apart and 37 fore and aft, with no regrouping step; after a kick at the shin nine steps in 2 s and no stance 4 s later; a support knee gives to 58 degrees in a sweep. **On since 29 November 2026 (decision 114):** the other foot follows in every film's scenario that steps and the body stays (26 cm back after 30 N·s, 45 after 80); the feet end 0.1 to 2.6 cm from the stance's width and 0.0 to 6.5 cm fore and aft; two steps after the kick at the shin and after the kick under the knee; not met: the sweep from a side (as it was), a support knee to 55 degrees in the sweep from behind | The owner's eye | The other foot follows the stepping one by a half-step and the body does not go back; a thigh struck from the front steps back itself; the feet 26 cm apart, within 4 cm, and within 8 cm fore and aft 2 s after the last recovery step (the stance's own 26.4 cm; decision 125); three steps at most after a kick at a leg that it stands (proposal); no jerk of a leg and no support knee past 35 degrees (proposal, set on the films; 55 passed by the owner in the sweep from behind, decision 118; the knee not judged by the scorecard, which reads the feet at the run's end) | L2 |
| C47 | A struck part moves with the blow in every state | The struck part's travel in the 0.2 s after the same blow (15 N·s on the head, 50 into the trunk from a side) lying, covered and getting up, over a standing body's | Getting up, a hit of 15 N·s takes a quarter of the world's pull (`getup.carry_yield_ns` 60) and the head stays; lying, not measured with a blow a body can move from. **Measured on 30 November (`control.blows`, a blow from a side):** standing the head goes 18 to 19 cm and the trunk 12.6 to 12.9; lying 0.63 to 0.67 and 0.79 to 0.82 of that; covered 0.88 to 0.92 and 0.91 to 0.93; with `reactions.lying_flinch` (deleted since, decision 584) the lying head 0.89 to 0.94; **getting up** (two blows of 15 N·s from a side, of the suite's own runs) the head goes 2.4 and 6.4 cm, 0.13 to 0.34 | The owner's eye: "as when it stands" | 0.4 or more of the standing body's travel (decision 463; 0.7 proposed before, with no human figure, and the owner's eye found the lying head's 0.69 and 0.97 alike, decision 142) | L4 (on the floor with L3, getting up with L6) |
| C48 | Falling forward or to a side, the body lands on both hands, turned to the floor | The knockdowns by blow and by hand, forward, to a side and between: both hands on the floor before the trunk; each elbow's bend at the touch; the chest's turn toward the floor at the touch in a fall to a side; with C15, C16 and C17 | To a side one hand; forward by two hands a hand first and the head at 3.9 to 4.2 m/s in 3 of 3; the elbows bent 63 to 68 degrees (forward), 31 to 41 (to a side) | 98% of young adults' sideways falls land a hand first (C14) | Both hands before the trunk (since decision 462 in a fall within 30 degrees of straight ahead, a hand first to a side or aslant, as the owner took L5's falls and as C14's figure has it); the elbows bent 60 to 100 degrees at the touch (the owner's 80 to 120 between the upper arm and the forearm) and never looking broken; the chest turned 45 degrees or more toward the floor in a fall to a side (proposal); C15 and C16 as they are; 40 J. Falls backward and the fall forward from a blow stay as they are | L5: on since 30 November (decision 174), taken by the owner (183); since 7 December 2026 the shove forward lands with the elbows at 107 to 114 degrees (`fall.catch_reach_forward` 0.65, decisions 439 and 455; 0.75 since decision 467) |
| C49 | A get-up begins without a jerk | In the first second of a get-up: the fastest hand and foot; the largest turn of a target in a frame; with C19 to C21 and C27 on the stand | A hand at 1.4 to 2.6 m/s, 23 to 30 cm in 0.3 s, both elbows from 39 to 88 degrees in 0.2 s; a target turns 30 to 47 degrees in a frame. **Measured on 30 November over 155 get-ups (`control.get_up.first_seconds`):** the fastest hand 2.77 m/s in the median, 5.25 at the 90th percentile; the fastest foot 2.26 and 3.82; a hand goes 33 cm in the first 0.3 s (55 at the 90th); with L6's first trial, `getup.start_order` (0 in the files then, 1 since decision 175), 22 cm (47). **The jerk as a figure (30 November):** over the first 1.2 s of a get-up that begins by a clip a hand's velocity changes by 50 m/s² between two frames in the median (117 at the 90th) and a foot's by 44; with L6's second trial, the gathering over 1.2 s, by 28 and 17, and a hand's fastest is 1.16 m/s for 2.63. A get-up that begins with a roll, nearly half on the stand: 123 m/s² and 3.27 m/s, hardly reached by the trials | The owner's eye | No hand or foot faster than 2.6 m/s in that second at the 90th percentile of the starts, a clip begun after a roll a start of its own (decision 459; 1.0 m/s proposed before, under the human figure); R2's gate unchanged; out at 2.94 m/s and left so for now by the owner's word (decision 472) | L6 |
| C50 | A hand near the face is guarded against, and it reads as a guard | C36's scenarios on film | One forearm, raised: "as if it reaches out to shake hands" | The face's defensive space, 20 to 40 cm (C36) | The owner's yes on the film, with C36 and C12 | L7: the graded guard on in a session that sees since decision 215 (`perception.guard_graded` 1) |
| C51 | A lying body breathes | C18's `stillness.longest_still_s` while lying, with the breath | 7.1 s still without it. **On since 29 November 2026, after 2.5 s (decision 110):** on its back or a side never still for a second once it breathes (0.0 s in the median of 20 falls; 2.4 s at most, the time before the first breath); on its chest, by a pose of its own since the same evening (`behaviour.breath_front`, decision 111), the middle of the back rises 0.8 cm and the shoulders 1.9 cm, and it is still 1.04 s at most between breaths (1.3 to 1.8 s by the first pose, its parts travelling 0.5 cm or less); sitting slumped against furniture it shows almost none (still 6.2 s), which is open | 12 to 20 breaths a minute | The breath as filmed on 29 November (`behaviour.breath` 1; 28 a minute after a fall, settling to 15; decision 102); C18's 1.0 s, and up to 1.9 s for the body of 70 lying on its chest more on its side, which the owner's eye passed (decision 158; written here by decision 443). On its chest "better that the breath be more visible" (the owner, 29 November, decision 110), and of the pose built for it "now it shows and looks natural" (decision 111) | L1: on, on the chest too; since 7 December 2026 deeper just after the body lies (`behaviour.breath_effort_depth` 2, decision 447), and on the front the shins let down once it lies (`life.prone_legs` 2, decision 449), both on by 455; `breath_lying_front` held to 1.1 s still |

**What else holds for them.** C26 grows with them: the hand at a struck place, the step that follows, the landing on the hands, the
gathered start of a get-up and the guard are new phases, and each gets a hit, a push and a hold. All of them but the get-up's start
are the muscles' work at an authority of 0. No target jumps (C25, the baseline's 439 N·m).

### The audit of 29 November 2026: every row, what was measured and where it went

Before the films the body was held against a fuller list of what a living body does, 71 rows, written for the owner on 29 November
2026 from the criteria above and from what they leave out (how the body moves, its answer to a blow by place, how it falls, gets up,
protects itself and lies). The owner's eye then decided which rows are work: a row the eye accepts as the body is today is not built,
whatever the list asked (decision 95). "Met", "partly", "not" and "off" (built, 0 in the files) are the audit's verdicts of 29
November; the figures are in `docs/testing.md`. "Put off" is decision 103: back to the owner after L8's session in the headset. "Accepted": the owner saw it on a film and called it natural as it is. "No work": not built now and not shown to the owner apart. "Dropped": the list's item is not wanted. A row with no word under "The owner's eye" was closed by its figure alone (marked on 29 November, afternoon, after an independent reading of the plan).

| Row | What it asks | Measured | The owner's eye | Goes to |
| --- | --- | --- | --- | --- |
| 0.1 | The weight is always on a support and every force comes from inside | Partly: C1 and C2 as on the scorecard (1.12 body weights from the world getting up) | Not seen | Put off |
| 0.2 | Mass decides what moves | Met | | |
| 0.3 | Free ends lag and overshoot | Met: the head 11 to 13 cm past the chest; a hand starts 0.05 to 0.27 s after the chest | | |
| 0.4 | Soft by default, stiff on purpose | Not: C3 2.5, C4 40 and 40 N·m/rad, no tone | Shown as a trial of soft arms and neck and not judged (the question as put was not clear) | Put off: after L8, the owner's choice of 29 November, afternoon (decision 103) |
| 0.5 | Nothing jumps, nothing rings | Partly: C25 439 N·m | The jerk as a get-up starts | L6; C25 bounds every part |
| 0.6 | Never frozen, never the same twice | Not: still 7.1 s lying; two runs are the same | "It lies well, but motionless" | L1; variation put off |
| 0.7 | It answers at every moment | Met for the phases built | The head does not move when struck getting up or covered | L4; C26 for each new phase |
| 0.8 | Mechanics, then reflex, then balance, then intent | Not: a target changes 0.011 s after a hit, a foot lifts at 0.033 s | With a person's delays a push of 30 N·s is stepped off: "almost" | L2 |
| 1.1 | The stance is not mirrored and the weight goes from leg to leg | Partly: mirrored to a millimetre, 0.47 on the left foot | "All good, it looks natural" | Accepted |
| 1.2 | Hanging arms swing as pendulums | Not: out 31 degrees and back over 3 s with no swing | Not judged (with the trial of soft arms) | Put off with softness |
| 1.3 | A deliberate motion is smooth | No measure | | By the look, in L3 and L6 |
| 1.4 | A motion is prepared (the weight goes over before a step) | Partly | | Put off |
| 1.5 | A turn goes from the eyes down | Partly: the neck alone, 35 degrees | | Put off (M4b turns the body) |
| 1.6 | A foot that carries weight does not slide | Met standing: 0.02 cm in 10 s | | |
| 1.7 | Joints stay in their ranges and meet their ends softly | Met | In a trial the elbows looked as if they would break | A bound of L5 |
| 1.8 | A person's strength | Partly: C5, four caps of eight | | Put off |
| 1.9 | The breath shows and follows effort | Off (lying only); on since 29 November (decision 110) | Chosen from the film | L1 |
| 2.1 | The answer grows with the impulse | Met by M3's table | A step already from 30 N·s into the chest. On since 29 November (decision 114): "yes", and begun 0.11 s after the blow, "at once is better" | L2 (C45): on |
| 2.2 | A blow off the axis turns the body | Met: 4.7 degrees | | |
| 2.3 | A blow that is seen is met | Off in the files | | L7, the guard only (C11's brace waits with the soft body) |
| 2.4 | The body does not return to the pose it had | Not | "It would rather step back than try to return". On since 29 November: after 80 N·s into the chest the other foot follows and the body stays 45 cm back, "yes" | L2 (C46): on |
| 2.5 | Blows add up | Partly: 30 and 30 N·s into the chest 0.4 s apart, no step after the first, two after the second | "More or less; after the first blow a step back with one foot, after the second it may fall, by the blow's strength". A blow to the face followed by one to the belly: "looks natural" (29 November, L1's films). On L2's film (a step back after the first blow, the second taken in that stance): "it must fall", and of the fall then shown, "let us leave it as it is now for the time being": without a fall (decision 113) | L2 (decisions 109 and 113): the step on, no fall |
| 2.6 | The aftermath shows | Partly: the hand 1.2 s at the face | The palm 2 to 3 s on the place | L3 (C41) |
| 2.7 | It turns to a blow it did not see | Met, by the neck | | |
| Place: the face, the jaw | A hand to the place | Met within 10 cm | The wrong hand from the right; the palm must touch. The face from the front at 20 N·s, shown again on 29 November (decision 109): "looks natural, but a half-step back can be made" | L3 (C41); the half-step a proposal for L2's table |
| Place: the back of the head | A hand to the place | Not | "Take hold of the back of the head" | L3 (C41) |
| Place: the chest | A step | Partly | A quick step back, and stay there. On L2's films: "yes" (30 and 80 N·s) | L2 (C45, C46): on |
| Place: the belly, the solar plexus | Doubled over, the hands at the place | Met within 10 cm | The elbows stick out forward; the palms must lie on it | L3 (C42) |
| Place: the groin | The same, the knees together | Partly | As the belly | L3 (C42) |
| Place: the side, the back, the shoulder | Bending to the hurt side, a hand to it | Not | The side, the small of the back and the shoulder look natural; a half-step forward after a push between the shoulder blades | Accepted; the half-step in L2 |
| Place: the forearm, the hand | Withdrawal | Partly | Natural | Accepted |
| Place: the thigh | The leg gives, the weight goes to the other | Not | From outside natural; from the front a half-step back with that leg. As built: the other foot steps back and the struck leg follows it (stepping first, with its muscles weak from the blow, it took seven steps); the owner had not yet looked at that film (his word on it: decision 115, 30 November) | L2 (C46): on under decision 114 |
| Place: the knee, the shin, a sweep | Buckling, a fall from a strong sweep | Not: it stands them; 40 N·s into the thigh from behind bends the knee 7 degrees | The stance is not restored, a "dance of the legs", a knee that gives. The thigh from behind, shown again on 29 November (decision 109): "struck hard right under the knee a living person's leg can buckle, and one can lose one's balance and fall; struck lightly it can buckle too, with a slight loss of balance and no fall" | L2 (C46, and the knee that gives with its fall, FR-64): on under decision 114 (the shin two steps for nine, the stance gathered after the kick under the knee, the knee gives and 70 N·s fells), the films answered by the owner on 30 November (decisions 116 to 121); since decision 455 the knee also folds as it gives (441); the sweep from a side as it was, a support knee still to 55 degrees in the sweep from behind; C30's other kicks and the sweep table stay after L8 |
| 3.1 | It fights for its balance first | Met | | L2 changes when |
| 3.2 | The fall starts passive; the arms are in place by 0.5 to 0.65 s | Not | | L5 |
| 3.3 | Not a plank | Partly: backward the knees fold to 90 degrees, the pelvis at 3.2 to 3.3 m/s | Backward "good" | L5 for falls forward by hand |
| 3.4 | The order of touches by the way of the fall | Partly | Both hands, turned to the floor | L5 (C48) |
| The head | C15, C16 | Not: 50% and 63% of falls, 4.16 m/s by hand | | Bounds of L5 |
| 3.5 | The arms brake and give | Not | "Soften the fall with the arms" | L5 (C48) |
| 3.6 | A knocked-down body falls limp | Not | The knockdown is "good"; the palms to the face on the floor | Dropped; C44 in L3 |
| 3.7 | At furniture it folds over it and takes hold | Partly: it folds over the table and slides to its knees (the head on the tabletop at 3.2 m/s); pushed sideways it leans a thigh on the table's edge and stands; no hand takes hold | The falls onto the table and the chair: "natural". Sideways into the table: "more or less; it would be more natural if it touched the tabletop with both hands; now it is like a flexible spring that sprang back". "The chair and the table should have moved" (29 November, L1's films) | L5: the hands to the surface it falls toward (decision 109, FR-63) |
| 3.8 | The end of a fall | Met | | |
| 3.9 | It falls the way it was sent | Met | | |
| 4.1 | It comes to before it rises | Partly: it lies 1.6 to 2.0 s whatever felled it (`getup.rest_s` 1.5) | "Good", said of each get-up as a whole | Not judged apart; C44 asks how long a knocked-down body lies |
| 4.2 | It decides whether to rise | Met (C33, C39) | | |
| 4.3 | The way up fits how it lies | Partly: two clips and their mirrors | "Good", said of each get-up as a whole | Not judged apart |
| 4.4 | The weight is over a support in every phase | Partly: C27 met, the world carries it | Not seen | Put off |
| 4.5 | The head leads | Met from the back and the front | | |
| 4.6 | No pose is held | Met (C19 to C21) | | |
| 4.7 | Hands and feet that push do not slide | No measure | From a side "it seems to hold on its left arm and left leg" | L6 |
| 4.8 | The end: a step or two, then rest | Met | | |
| 4.9 | A rise that is broken off | Met | The head does not move when struck | L4 (C47) |
| 4.10 | Slower after a hard blow | Not | "Good", said of each get-up as a whole | Not judged apart |
| 5.1 | Before a blow it sees, it braces and draws back | Off in the files | | L7, the guard only (the brace waits with the soft body) |
| 5.2 | The arms come between the threat and the target | Off; one forearm | "As if it reaches out to shake hands" | L7 (C50) |
| 5.3 | A startle runs from the head down | Partly | Not asked | No work |
| 5.4 | It covers the struck place | Met within 10 cm | "The hands must hold on to the body" | L3 (C41 to C43) |
| 5.5 | The floor and the balance first, then the head, then the hurt place | Met by the arbiter of limbs | | The rule L3 and L5 share |
| 5.6 | It turns the hurt side away | Not | Not asked | No work |
| 5.7 | A cover gives under a blow | Met | The struck part should move | L4 (C47) |
| 5.8 | Up fast, down slowly | Partly | Held 2 to 3 s | L3 (C41) |
| 5.9 | Curled up on the floor | Met | The hands apart from the body; the head's cover "as if doing sit-ups" | L3 (C43) |
| 5.10 | It breaks free of a hold | Partly | Not reviewed | The rest of M4 (C28, C29, C35) |
| 6.1 | Everything rests on the floor | Met | | |
| 6.2 | The lying pose is a person's | Not by the list: the fall's pose, mirrored, the knees 42 cm up | "It lies well" | Accepted |
| 6.3 | It mends an awkward lie | Not: sitting slumped against the chair it does not change its pose in 6 s; rolled onto its side by a hand that carried its arm across, it stays as it was left | Both: "natural". Against the chair: "after hard falls pain is worth showing; it looks down, it would be more natural to look at who pushed it" (29 November, L1's films) | Accepted as it lies; the pain shown in L3 (decision 109, FR-62) |
| 6.4 | Alive: breath, small motions, the eyes | Not: still 7.1 s | Breath alone, chosen of four. Switched on on 29 November (decision 110): "the right half looks more alive"; on its chest "better that the breath be more visible", then, of a pose of its own for it, "now it shows and looks natural" (decision 111) | L1 (C51): on |
| 6.5 | A lifted arm comes down braked | Met: 0.33 s for free fall's 0.26 | | |
| 6.6 | Heavy to move | Partly | | No work |
| 6.7 | An answer to a light touch | Partly: none under the covers' thresholds | Not chosen | No work |
| 6.8 | At a wall and furniture | Three falls at a wall and three at the furniture filmed: backward it slides down the wall and sits (the head on the wall at 1.4 m/s); forward the head meets the wall at 1.7 m/s; pushed sideways it leans on the wall, then takes seven steps and falls, the muscles adding 95 J; at the chair the first get-up is given up | The falls: "natural". After them: the pause before the get-up is empty ("show that it hurts, or get up without the pause"); after the face against the wall "take hold of the face with the hands"; at the wall "the legs slid apart, the balance was lost and it fell"; the get-up at the chair "the bottom first, without the hands" (29 November, L1's films) | L2 (the legs at the wall), L3 (the pain), L6 (the pause, the get-up at the chair); decision 109 |

## Human reference figures

These are the published figures the criteria lean on, looked up on 25 November 2026. Most were read in the papers' abstracts, a few in full text; none was measured here. Each is for the people and the conditions named, which are seldom an 80 kg man struck by a hand. They set ranges, not targets to the digit.

### Timing after a disturbance

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| Stretch reflex in the calf, short and medium latency | 42 ms and 72 ms | 9 standing adults, the support tilted | [Schieppati and Nardone 1997](https://pubmed.ncbi.nlm.nih.gov/9379421/) |
| Automatic postural response, muscle onset | 73 to 110 ms, ankle first, then thigh, then trunk | Standing adults, the surface moved | [Horak and Nashner 1986](https://pubmed.ncbi.nlm.nih.gov/3734861/); 80 to 120 ms in [Nashner and Cordo 1981](https://pubmed.ncbi.nlm.nih.gov/7262232/) |
| First force against a fall forward | 91 ms; the fall is braked from 184 to 237 ms | 8 adults released from a forward lean | [Do, Breniere and Brenguier 1982](https://pubmed.ncbi.nlm.nih.gov/7166553/) |
| Foot leaves the floor for a recovery step | 236 to 328 ms | The same release | The same |
| Recovery step: swing, landing, length | Swing 167 ms, down 579 ms after the disturbance, 18% of body height | 20 adults, a platform pulse of 0.45 to 0.6 m/s | [Maki and McIlroy 1999](http://www.cs.cmu.edu/~cga/falling/maki.pdf) |
| The body is passive at the start of a fall | The trunk moves at 106 ms, the head at 142 ms; active movement from about 300 ms of a fall of about 700 ms | Young adults in a harness | [Le Goic et al. 2018](https://pmc.ncbi.nlm.nih.gov/articles/PMC6262780/) |
| Arm muscles after a release into a fall | 120 to 126 ms | 14 young adults | [Borrelli, Creath and Rogers 2020](https://pmc.ncbi.nlm.nih.gov/articles/PMC7054927/) |
| Neck muscle after the head drops | 22 to 25 ms | Supine adults, the head released | [Ito et al. 1995](https://pubmed.ncbi.nlm.nih.gov/8788954/) |
| Simple reaction to something seen | 213 to 231 ms; detection alone 131 ms | 1469 adults, a finger press | [Woods et al. 2015](https://pubmed.ncbi.nlm.nih.gov/25859198/) |
| A hand from the thigh to shoulder height | 279 ms, reaction time not counted | 20 young adults, seated | [DeGoede et al. 2001](https://pubmed.ncbi.nlm.nih.gov/11524453/) |

### Expecting a blow

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| Muscles switched on before an impact that is seen coming | 65 to 145 ms before it | Young adults, a pendulum against the shoulders | [Kanekar and Aruin 2014](https://pmc.ncbi.nlm.nih.gov/articles/PMC3954907/) |
| What expecting it is worth | The centre of mass goes back 17 mm instead of 28 mm; the centre of pressure 28 mm instead of 60 mm | The same kind of impact, seen or not | [Santos, Kanekar and Aruin 2010](https://pubmed.ncbi.nlm.nih.gov/20156693/) |

### Stiffness and strength

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| Ankle stiffness in quiet standing | 64% to 91% of the load stiffness m·g·h; about 290 to 340 N·m/rad a leg | Standing adults, very small disturbances | [Loram and Lakie 2002](https://pubmed.ncbi.nlm.nih.gov/12482906/); [Casadio, Morasso and Sanguineti 2005](https://pubmed.ncbi.nlm.nih.gov/15886131/) |
| Relaxed hip | 75 to 318 N·m/rad | Adults of 21 to 27, upright | [Huang et al. 2020](https://arxiv.org/pdf/1908.07800) |
| Relaxed knee | About 29 to 75 N·m/rad; two sources disagree | 12 adults; quoted from an earlier paper | [Ludvig et al. 2017](https://pmc.ncbi.nlm.nih.gov/articles/PMC6190719/); Huang et al. 2020 |
| Wrist | Passive 3 to 4 N·m/rad; stiffened 19; held by both muscle groups 32; the most 74 | Adults, wrist flexion and extension | [Milner et al. 1995](https://www.hs.mh.tum.de/fileadmin/w00bbr/nd/pdf/MilnerCloutierLegerFranklin_EBR_1995.pdf) |
| Neck | 24 N·m/rad, fitted by a model to videos of falls, not measured on a person | 12 backward falls of older adults who kept the head off the floor | [Kuo et al. 2020](https://pubmed.ncbi.nlm.nih.gov/33019070/) |
| Peak torques, men | Knee extension 247 N·m; hip flexion 156, extension 178; ankle down 112, up 44; shoulder 61 to 83; elbow 47 to 51; wrist flexion 22 to 25, extension 11 | 77 to 91 men of 15 to 83 years, 80 kg, 1.78 m | [Harbo, Brincks and Andersen 2012](https://link.springer.com/doi/10.1007/s00421-011-1975-3) |
| Neck strength, men | Extension 52 N·m, flexion 30, sideways 36, rotation 15 | 11 men, mean age 31 | [Vasavada, Li and Delp 2001](https://pubmed.ncbi.nlm.nih.gov/11568704/) |
| Lower back, extension | 236 to 465 N·m by posture | 56 men | [Graves et al. 1990](https://pubmed.ncbi.nlm.nih.gov/2141187/) |

### Standing still

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| Speed of the centre of pressure, eyes open | 9.2 ± 1.6 mm/s; fore and aft 6.4, side to side 5.2 | 100 young adults | [Błaszczyk and Beck 2023](https://pmc.ncbi.nlm.nih.gov/articles/PMC10170532/) |
| Side-to-side sway of the centre of pressure | 4.0 ± 1.3 mm RMS | 67 young adults, eyes closed, feet 5 cm apart | [Reed et al. 2020](https://pmc.ncbi.nlm.nih.gov/articles/PMC7416949/) |
| Where the sway's power lies | Median frequency 0.15 to 0.5 Hz; 98% below 2 Hz | 20 young adults | [Sozzi, Ghai and Schieppati 2022](https://pmc.ncbi.nlm.nih.gov/articles/PMC9339954/) |

### Falling and getting up

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| When hands and pelvis reach the floor | Wrist at 680 ± 116 ms, pelvis at 715 ± 160 ms; the hands are in place by 530 ms forward, 658 ms sideways | 30 young women | [Robinovitch et al. 2005](https://pubmed.ncbi.nlm.nih.gov/16424287/) |
| How often a hand lands | In 98% of falls, 50 ms before the pelvis | 44 adults of 19 to 26, falls sideways | [Feldman and Robinovitch 2007](https://pubmed.ncbi.nlm.nih.gov/17395188/) |
| Pelvis speed at the floor | 2.45 to 2.95 m/s | Young adults, falls with a turn | [Robinovitch et al. 2003](https://pubmed.ncbi.nlm.nih.gov/12854837/) |
| Wrist speed at the floor | 1.33 m/s forward; 2.0 to 2.3 m/s backward | Young adults | [Tan et al. 2006](https://pubmed.ncbi.nlm.nih.gov/16011836/) |
| Head speed at the floor, falling backward | 1.73 m/s down in a soft landing, 3.23 m/s in a hard one | 8 young adults | [Choi et al. 2017](https://pubmed.ncbi.nlm.nih.gov/28843128/) |
| How often the head lands | 11.4% of 88 falls | Young adults, falls sideways | [Wood et al. 2019](https://pmc.ncbi.nlm.nih.gov/articles/PMC6501264/) |
| What sitting down is worth | Impact speed 18% lower | 23 young women, falls backward | [Robinovitch, Brumer and Maurer 2004](https://pubmed.ncbi.nlm.nih.gov/15275840/) |
| From lying on the back to standing | 2.6 s and 2.9 s in young adults; a median of 4.2 s (3.1 to 6.0) in adults of 20 to 50 | 22 young adults; 14 adults | [Cattuzzo et al. 2020](https://pmc.ncbi.nlm.nih.gov/articles/PMC7460168/); [Schwickert et al. 2016](https://pmc.ncbi.nlm.nih.gov/articles/PMC5017442/) |
| How people get up | Only a quarter of 32 young adults used the same way; the others each differed | 32 young adults | [VanSant 1988](https://pubmed.ncbi.nlm.nih.gov/3340655/) |

### When a person steps

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| A platform pulse of 0.45 to 0.6 m/s | A step in 98% of trials | Young and older adults | [McIlroy and Maki 1996](https://pubmed.ncbi.nlm.nih.gov/8914501/) |
| Largest forward lean caught with one step | 31 to 33 degrees | Young adults, released from a tether | [Thelen et al. 1997](https://pubmed.ncbi.nlm.nih.gov/9008663/); [Wojcik et al. 1999](https://pubmed.ncbi.nlm.nih.gov/10026662/) |
| First and second step | A first step from a belt speed of about 0.65 m/s, a second from about 2.3 m/s (worked out here for 80 kg and 1.78 m from the paper's torques; indicative) | Adults under 45, a treadmill pulse | [Crenshaw and Kaufman 2014](https://pmc.ncbi.nlm.nih.gov/articles/PMC3910088/) |

### Protection, pulls and commands

Looked up on 27 November 2026 for C28 to C40, in the papers' abstracts and in search summaries; no full text was opened, and a figure
quoted by a review is marked so.

| What | Figure | Measured on | Source |
| --- | --- | --- | --- |
| The face's defensive space | Its edge lies 20 to 40 cm from the face, nearer or farther by the person (it tracks trait anxiety) | 15 adults, the hand held 4, 20, 40 and 60 cm from the face | [Sambo and Iannetti 2013](https://pmc.ncbi.nlm.nih.gov/articles/PMC6618504) |
| What a hand near the face does | The blink reflex a shock to the hand gives is about 70% larger with the hand inside that space | Adults | [Sambo, Forster et al. 2012](https://openaccess.city.ac.uk/id/eprint/4567/) |
| Defensive movements | A short startle, then a movement aimed at where the threat is; infants tilt the head back and raise their arms before the face to something that looms | Monkeys; infants (Ball and Tronick 1971, as cited) | [Graziano and Cooke 2006](https://grazianolab.princeton.edu/sites/default/files/graziano/files/neuropsychologia_2006.pdf) |
| Startle | The eye's muscle at about 35 ms and the neck's at about 60 ms after a sound; the head moves at 60 to 120 ms, the shoulders at 100 to 121, the arms at 125 to 195, the legs at 145 to 395 (a compilation whose source is not confirmed: indicative) | Adults | [Physiology News](https://www.physoc.org/?p=87899); [Wikipedia, "Startle response"](https://en.wikipedia.org/wiki/Startle_response) |
| Stepping after a pull at the waist | Young adults mostly take one side step with the leg the pull loads first; older ones cross over and take several | 10 young and 10 older adults, pulled sideways | [Mille et al. 2005](https://pubmed.ncbi.nlm.nih.gov/15890438/) |
| When the foot lifts after a pull | 323 ± 59 ms when the step is drawn out by the pull, 307 ± 50 ms when it is asked for; young adults (quoted by a review, the primary paper not opened) | Young and older adults | [Review of mediolateral perturbations, 2023](https://www.mdpi.com/2076-3417/13/3/1696) |
| Recovering from a trip | The support leg's push-off gains time and holds back the body's forward turn; responses later than 110 ms decide whether the step is shortened or lengthened | 12 young adults tripped while walking | [Pijnappels et al. 2005](https://research.vu.nl/ws/files/43522915/Pijnappels_JoB_2004a.pdf); [Potocanac et al. 2016](https://link.springer.com/article/10.1007/s00221-016-4743-0) |
| Hopping in place | 2.2 hops a second by preference, the same in place and moving forward; 2.0 to 2.9 across studies | Adults | [Farley et al. 1991](https://pubmed.ncbi.nlm.nih.gov/1778902/); [a later review](https://escholarship.org/content/qt8c30v9b1/qt8c30v9b1.pdf) |
| A simple reaction | 213 to 231 ms to something seen (already above, "Timing after a disturbance") | 1469 adults | [Woods et al. 2015](https://pubmed.ncbi.nlm.nih.gov/25859198/) |

### What these say about the body as it is

- **The owner's push table agrees with people.** 30 N·s gives the body 0.38 m/s, 80 N·s gives 1.0 m/s, 200 N·s gives 2.5 m/s. People step from about 0.45 to 0.65 m/s and need a second step from about 2.3 m/s.
- **The body answers about ten times too soon.** 11 ms to the flinch against 70 to 110 ms; a foot lifting within tens of milliseconds against 240 to 330 ms.
- **Its ankles are about three times as stiff as a person's.** 800 N·m/rad a leg, where m·g·h for both legs together is 637 (measured in N1; 785 was assumed when this was written).
- **Its wrist and neck are stiffer than relaxed ones** (40 N·m/rad against 3 to 4 passive at the wrist and 24 at the neck; since
  decision 455 a calm upright body has the neck at 24 and the wrist at about 5, back to about 40 when it braces or reacts), **and its wrist, elbow and ankle are stronger than a man's** (caps of 80, 80 and 250 N·m against 25, 51 and 112; the wrist's and the elbow's 25 and 51 for a calm upright body since decision 455).
- **Its get-up is slower than a young adult's** (4.1 to 5.7 s against 2.6 to 2.9 s) and inside the range of adults up to 50. (These
  are of 25 November; after R2 a get-up took 3.2 s in the median; the body of 70 stands 5.6 s after its first move from its back,
  decision 445.)

### Not found

Fore-and-aft sway amplitude of the centre of pressure; relaxed against braced stiffness of the elbow, the shoulder and the trunk; a directly measured neck stiffness; isometric torques for hip extension, ankle plantarflexion and several others (the table has isokinetic ones); peak joint power; how often the head lands in falls backward of young adults; a head speed that counts as an injury; the latency of a blink or a drawn-back head to something that looms; the largest push held without a step. Where a criterion needs one of these, it is set from the body's own measurement and marked so.

Not found on 27 November 2026, for C28 to C40: how a person covers up when struck lying or kneeling, and how fast; how a person answers a blow to the groin or the solar plexus (how long doubled over, when it fells, how long curled up); how long a person stays down while the one who struck them stands near; how often a person who is dragged struggles, and how often that frees them; how an arm gives to a yank; how an adult's arms rise against something that looms (only infants' and monkeys' were found); the time from a spoken command to a motion; the force with which a man lifts another by the chest (Kumar, Chaffin and Redfern 1988 measured arms' lifting strength; their figures were not read); a standing person's answer to a kick at the shin or a sweep of the leg (trip studies are of walking). The same rule holds for these.

## Order of work and the owner's decisions

The parts are numbered as they were first discussed, by what they give.

**The order of work is no longer here.** Since 26 November 2026 it is [`docs/active-ragdoll.md`, section 8](active-ragdoll.md#8-order-of-work-and-plan-of-parts), with its table of where each part of this track went ([`Where each part of the natural-body track went`](active-ragdoll.md#where-each-part-of-the-natural-body-track-went)). The order this track had (decision 1 of 25 November) is in the table below. Its reason holds in the new order too: walking, sitting and righting a chair (M4b) come after the soft body (R4) and after the authority comes down (R7), so that they are not tuned twice. (Since 29 November 2026 R4 and R7 are put off until after L8, decision 103 of `docs/active-ragdoll.md`; by its decision 106 M4b comes after the soft body and the rest of M4, and whether R7 comes before it is asked after L8's session.
Since 1 December 2026 R7 comes after the soft body and the rest of M4 and before M4b, decision 192; L8 is done, and R4 is under way
since 2 December, decisions 237 and 243.)

**The track's own decisions, 1 to 15** (25 to 26 November 2026; the criteria cite them as "the track's decision N") are in
[`docs/decisions.md`](decisions.md#the-natural-body-tracks-own-decisions) since 29 November 2026, moved whole.

## The parts N1 to N9

The design, the scenarios, the steps and how each part ended are in
[`docs/history/natural-body-parts.md`](history/natural-body-parts.md), moved whole on 29 November 2026 (the owner's choice: they
were three fifths of this file and are history since 26 November). Where each part went is in
[`docs/active-ragdoll.md`, section 8](active-ragdoll.md#where-each-part-of-the-natural-body-track-went).

## How to work on this track

The rules and the cross-cutting pitfalls are in `CLAUDE.md`, the rest of what has bitten in `docs/pitfalls.md` by area, and how an
R part is judged in [`docs/active-ragdoll.md`, section 7](active-ragdoll.md#7-what-this-changes-in-the-rules). Each part also ends
with three to six questions for the owner's session, at the desktop or in the headset.

**Where things are written**

| What | Where |
| --- | --- |
| The order of work, and where each part of this track went | `docs/active-ragdoll.md`, section 8 (since 26 November 2026) |
| The project's status | `docs/PRD.md`, "Status" |
| A part's record and the decisions on it | `docs/history/natural-body-parts.md` (N1 to N9, since 29 November 2026); every decision in `docs/decisions.md` (the track's 1 to 15 in its second table) |
| The criteria and their human figures | This file (C27 too, since 29 November 2026) |
| Measurements | `docs/testing.md`, a section a part |
| New pitfalls, new commands | New pitfalls into their area of `docs/pitfalls.md` (since 26 November) with a line in `CLAUDE.md`; commands into `docs/commands.md` (decision 556) |
| Scenario fields and expectations | `Scenarios/README.md` |
| Tuning names | `Config/Tuning/README.md` |

Commits are made to `main` after every verified step (since the night of 28 November 2026; before it, on the owner's command
only); nothing is pushed.

## Sources

The human figures are linked where they stand, in "Human reference figures". They were gathered on 25 November 2026 by a research pass that read the abstracts, and the full text where it is named there.

**The project, read for this plan:**

- `Config/Tuning/body.json`, `Config/Tuning/poses.json`, `Specs/physics/npc_body.json`
- `Source/SandboxBody/Public/SandboxBodyController.h` and, in its `.cpp`, `Start`, `ApplyPose`, `ChooseFallWay`, `UpdateStrategies`, `UpdatePoseTurns`, `MuscleScale`, `EnterState`, `OnBodyHit`, `FeelFrame`, `UpdateState`, `PushTuningToControls`, `TickComponent`, `UpdateAssistLoad`
- `Source/SandboxBody/Public/SandboxAnimInstance.h`, `SandboxBodyTuning.h`; the runner's per-frame measures in `ScenarioRunnerSubsystem.cpp`
- `docs/PRD.md` (requirements, the active ragdoll's design, M3's gate and known limits, M4, M4b, M5), `Scenarios/README.md`, `docs/testing.md` (the torque caps of M3 part 5)
- The sheets `m3_fall_back`, `m3_getup_back`, `m3_push80_chest_back` and `strike_punch_belly_steps` under `Saved\Films` (the film keeps the scenario's old name; it was `strike_punch_belly_falls` from 26 November, and is `strike_punch_belly_steps` again since 29 November), and their `metrics.json` for the timing of steps

**The engine, read in its source (5.8):**

- `Plugins/Animation/PhysicsControl`: `FPhysicsControlData` has strength, damping, a force and a torque cap and a target velocity share; no term carries weight. The only gravity setting is a body modifier's `GravityMultiplier`
- `FBodyInstance::AddTorqueInRadians`, with substepping, is how a torque is put on one body

**Background that shaped the design, named from memory and not opened for this plan:**

- Torques from virtual forces and from the weight a joint carries, for a simulated biped: Coros, Beaudoin and van de Panne, "Generalized Biped Walking Control" (2010)
- A struck character whose muscles give for a moment and answer after a delay: Zordan and Hodgins, "Motion capture-driven simulations that hit and react" (2002)
- The capture point, SIMBICON and DReCon are in the main plan's sources

**Not chosen, and why.** A controller learned by reinforcement from recorded motion (DReCon and its successors) gives the most natural motion published. It needs hundreds of millions of simulated steps, which Chaos does not give at this project's speed, and it would replace a controller whose every value is named and tunable by one that cannot be read. The middle way stays open: a search over this plan's tuning values against N1's scorecard, on the sweeps that exist.

<!-- removed: tone.daze_* getup.rise getup.fast_rise getup.gather_* measure_drop_flat -->
<!-- planned: guard_hands_near_face guard_hand_far_no_alarm react_touch_chest drag_rising_wrists_falls strike_slap_face_holds strike_punch_face_holds strike_punch_groin_bends strike_kick_groin_curls strike_punch_plexus_bends strike_kick_plexus_curls tune_live_weight_share stand_npc_no_assist gaze_rests_on_viewer fall_forward_hands_first fall_back_sits fall_way_changes getup_rolls_first getup_two_stage_table getup_gathers balance.step_delay_s reactions.intent_delay_s reactions.touch_from_ns reactions.touch_s perception.lean_away_cm fall.reach_share fall.arm_yield_s fall.arm_yield_damping_s fall.head_away_deg fall.turn_deg poses.lie_* tone.resting.* getup.ready_deg getup.clip_roll_left getup.clip_roll_right getup.clip_crouch_* -Drag -Tone -->
<!-- not-names: gaze_on_viewer_share -->

<!-- removed: strike_punch_belly_falls -->

<!-- AQ-27 by decision 584 (11 December 2026): twenty switches at 0 went with their code; their names stay in the record. -->
<!-- removed: life.head_level* life.arm_swing* perception.guard_both perception.guard_near_cm perception.guard_spread_cm perception.guard_up_cm perception.guard_palm_share balance.asked_step_carry balance.asked_step_stance_follow balance.pull_walk_hit_ends balance.glide_loaded_soles balance.lift_by_com balance.lift_com_inside_cm getup.over_surface balance.chosen_step_brake balance.chosen_step_hold balance.chosen_step_hold_back_s balance.ankle_as_torque balance.settle_smooth fall.catch_let_go_at_trunk fall.catch_surface fall.catch_surface_over_floor_cm reactions.lying_flinch reactions.rising_flinch balance.capture_spin_flip behaviour.palm_in_chest fall.catch_hold_fixed reactions.knockdown_head_speed_hands_only guard_both_* getup_on_table_stands getup_over_table_stands getup_one_foot_stands lying_flinch_head_side lying_flinch_not_without_switch -->
