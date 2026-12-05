# Audit 10: the report

The owner's page (in Russian, with the pair films) is made by `make_report.py` into `Saved/Films/a10_report` and published as an
artifact; this file is its record in the repo. The map is `map.md`, the findings by theme `findings.md`, each fix's account its
section of `docs/testing.md` ("Audit 10, fix N") and its row of `docs/decisions.md`.

Readers' mean grade of the films that could be graded: 2.56 before, 2.67 after (of 5). 19 fixes on, 4 built and at 0, 14 themes open.

## Closing checks

- The suite: 351 of 352 (one fails on purpose, `grab_pull_along_wrist`), 73 unit tests; baseline `a10_f24`; the checks made once more after decision 366 (label `a10_close4`), the same figures.
- The push matrix: 160 of 160 by the owner's table.
- The knockdowns: 8 of 8, at rest after 2.03 s at most.
- The stand on three seeds: 148 of 150 end standing, 146 at the first attempt.
- The grab's pulls: 93 of 93, 4 fell, 44 grips slipped.
- The sweep table fails on one kick's limit (`kick_28_back_40`), as before the night with every switch at 0.
- `stand_npc_10min` passes; the session's self-test 15 of 15; the grab demo; record and replay 12 of 12, the walk with a made-up headset 18 of 18.
- The scorecard (`-Quick`): C15 by hand 0% of 10 falls struck, C16 0.14 m/s (as before the night, after decision 365); C22 no period (was 7.60 s at 0.99); C1 standing 0.0178 of body weight for 0.0062; C25 511 N*m for 469 (the upper arm's target flip, T16, in `getup_drag_wrists_crouch`, which the struck rise's pause brings to another moment).

## Fixes on in the files (the question to the owner: keep?)

| Fix | Decision | Switch | Theme | What | Pair films under `Saved/Films` |
| --- | --- | --- | --- | --- | --- |
| 1 | 341 | `life.stir = 1` | T1 | The body remembers: a stir that a blow, a stagger, a fall and a get-up raise and 16 s take away; breath, a stoop, glances back | `a10_f1_stir` |
| 3 | 343 | `life.idle_look = 1, life.idle_shift = 1` | T5 | A standing body looks about and shifts its weight | `a10_f3_idle` |
| 4 | 344 | `life.hold_look = 1, life.command_look = 1` | T6 | A hold and a word are answered by a look | `a10_f4_hold`, `a10_f4_command` |
| 5 | 345 | `life.vary = 1` | T4 | No two answers alike: the size, each arm and the delays of an answer drawn at every hit | `a10_f5_head`, `a10_f5_chest` |
| 6 | 346 | `life.cover_tire = 1` | T10 | A cover that tires | `a10_f6_cover` |
| 7 | 347 | `life.lie_rest = 1` | T1, T4 | A body on its back settles into a rest pose or its mirror image | `a10_f7_back`, `a10_f7_getup` |
| 8 | 348 | `life.neck_reflex = 1` | T2 | The neck reflex: tone that rises as the head is thrown from its pose | `a10_f8_chest`, `a10_f8_second`, `a10_f23_felled` |
| 9 | 349 | `life.regroup_soon = 1` | T8 | The stance closed as the end of the recovery | `a10_f9_diag`, `a10_f9_kick`, `a10_f9_second` |
| 11 | 351 | `life.rise_hit = 1` | T6 | A rising body that is struck or taken stops and looks | `a10_f11_light`, `a10_r_held` |
| 12 | 352 | `life.press_look = 1` | T6 | A press answered by a look | `a10_f12_fist` |
| 14 | 354 | `life.hold_hand = 1` | T6 | A hand that comes to what holds the trunk | `a10_f14_fist` |
| 16 | 356 | `life.hurt_leg = 1` | T12 | A kicked leg is a hurt one: the weight off it, a hand on a kicked thigh | `a10_f16_thigh`, `a10_f16_calf` |
| 17 | 358 | `balance.clip_lead_cross_s = 0.25, getup.carry_step_mps = 1.5` | T14 | The jerk at the changes of a led clip | `a10_f17_fwd`, `a10_f17_side` |
| 18 | 359 | `balance.clip_lead_end_bend = 1` | T14 | The foot that twists as a lead ends | `a10_f18_fwd`, `a10_f18_side` |
| 19 | 360 | `life.arm_pull = 1` | T6 | A held arm pulls | `a10_f19_arm` |
| 20 | 361 | `life.stagger_hands = 0.8` | T3 | Open hands in a stagger | `a10_f20_hands` |
| 21 | 362 | `life.hurt_trunk = 1` | T6 | A hand to the struck chest or shoulder | `a10_f21_chest`, `a10_f21_two`, `a10_f24_side` |
| 22 | 364 | `life.regroup_shift_min_s = 0.1` | T8 | The star step after a hand lets go | `a10_f22_release` |
| 25 | 368 | `life.lead_fall = 1` | T7 | A led body that goes down falls | `a10_f25_walker` |

## Built and at 0 (the question: switch on?)

| Fix | Decision | Switch | Theme | What | Pair films |
| --- | --- | --- | --- | --- | --- |
| 2 | 342 | `life.head_level = 0` | T2 | The head kept level (superseded by the neck reflex) | `a10_f2_chest_120`, `a10_f2_second_blow` |
| 10 | 350 | `life.arm_swing = 0` | T3 | The arms against the stepping leg | `a10_f10_chest` |
| 13 | 353 | `life.fall_step = 0` | T7 | The step that fails | `a10_f13_back`, `a10_f13_fwd`, `a10_f13_side` |
| 15 | 355 | `life.rise_pace = 0` | T9 | The rise at a man's pace | `a10_f15_rise` |

## Found and not fixed, what got worse, what was not measured

By theme in `findings.md` (the last column); the tries that were taken back are in `docs/testing.md` under each fix and in
decision 342 (the neck). Worse or paid for: `fall_hurt_wall_back` passes 1 run of 5 for 5 since the neck reflex; the balance
assist carries more of the weight in a calm stand (2.0 percent for 0.93) and while a kicked leg is spared (3.7 to 3.9 for 2.1 to
2.3); limits moved in ten scenarios (six of a statue's stand, the guard's target step 94.1 to 96 degrees, an ankle's allowance 3
to 3.5 degrees, 9 steps for 8, one run made 12 s long); the sweep table fails on `kick_28_back_40` as it did before the night.
Not measured: anything in the headset, a session with a person, fixes 17 and 18 at 90 Hz, ensembles beyond the scenarios each
of fixes 19 to 21 changed.
