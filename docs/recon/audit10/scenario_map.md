# Scenario map: which cells of "state x stimulus" have a scenario

Made on 4 December 2026 for audit 10 by reading every file of `Scenarios/` (339 scenario files) and `Scenarios/README.md`;
nothing was run. The states a stimulus arrives in are read from the event times and the expectations (`state_sequence`,
`control.blows.N.state`), not from a run: where a file does not say, the state is my reading of the times and is marked "by
the times".

**Conventions.** The character faces +y and its left is +x. A direction is where the body is driven: "back" is an impulse
along [0, -1, 0] (struck from the front), "forward" [0, 1, 0], "left" [1, 0, 0], "right" [-1, 0, 0], "down" [0, 0, -1].
A blow is an `impulse` without `duration_s` or a fist, palm or foot that arrives at speed; a push is an `impulse` with
`duration_s` or a hand that presses. Several scenarios are named `_push` and are single impulses of 30 N*s: they are counted
as blows and named so below. A scenario can stand in several cells (a lying body with a viewer, a command and a hold is in
three). 27 scenarios are `"tier": "smoke"`; maps: `GetUpRoom` 14, `TestRoom` 14, `MovableRoom` 2, the bare floor the rest.

**Phases of a get-up by the files' own times.** After a chest blow of 200 N*s at 3.0 s: lying from about 4.2, gather 5.6 to
5.8, sit 5.9 to 7.0, crouch 7.6 to 8.1, rise 8.1 to 8.9, standing by about 11. Laid on the back at 0 s (`body.laid_deg` 0):
lying to about 1.5 (`getup.rest_s`), roll of a side-lying body to 2.6, sit 2.5 to 3.4, crouch (knees) 3.3 to 3.9, rise 4.0 to
4.4, late rise to about 6.9.

## a. The matrix

Counts of scenarios in each cell (0 is no scenario at all).

| State when the stimulus arrives | blow | push | hold, press | grab | pull, jerk, drag | kick | command | viewer, approach | furniture | wall | props |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| standing | 66 | 15 | 2 | 8 | 4 | 11 | 0 | 10 | 1 | 2 | 7 |
| flinch (second stimulus) | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| stagger (second stimulus) | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| stepping | 3 | 2 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 1 | 1 |
| falling | 1 | 1 | 0 | 1 | 0 | 0 | 1 | 0 | 7 | 3 | 1 |
| lying | 18 | 5 | 0 | 6 | 11 | 2 | 15 | 16 | 3 | 3 | 2 |
| getting up | 17 | 2 | 5 | 6 | 12 | 0 | 5 | 7 | 8 | 3 | 1 |
| led by a clip (walk, run, step) | 4 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

With no stimulus: standing 10, an asked step 7, lying 4, getting up 19, led by a clip 14. Outside the map: 6 passive bodies
(`drop_passive`, `impulse_passive`, `drop_npc`, `drop_metahuman`, `room_drop_npc`, `measure_free_fall`), 25 rigs and
measurements (`measure_*`, `pose_*`, `clip_pose_hold`, `hang_npc_hand`, `tune_live_effector`, `tune_live_file`,
`tune_live_override`, `effector_force_cap`, `effector_miss`, `body_hands_pass`, `body_walks_into_table`,
`body_pushes_low_box`, and five `prop_*` in which hands move a thing and the body is not touched), 10 faces and renders
(`face_expressions`, `face_lids`, `face_named`, `face_skin`, `face_wrinkles`, `face_metahuman`, `portrait_metahuman`,
`room_portrait`, `vr_room_look`, `vr_room_perf`).

### Standing (134 scenarios)

- **blow, 66.** By `impulse`, 46: `hit_chest_10_stands`, `legs_chest_30_steps`, `legs_chest_80_stays`,
  `hit_chest_200_falls`, `hit_head_30_stands`, `palm_belly_holds`. Chest (`spine_04`) back at 10, 30, 80, 200, 300 N*s,
  forward at 40, 80, 200, left at 30, 200, right at 200 only; belly (`spine_02`) 40 and 50; head 20 from four sides, 30 left,
  50 back (knockdown); pelvis 80 left; a thigh 40, 60, 120 over 0.05 s. Nothing diagonal, upward or downward; nothing on an
  arm, a hand, a shin or a foot; nothing between 80 and 200 on the open floor. By a hand or a thing, 20:
  `strike_slap_head`, `strike_punch_torso`, `strike_punch_shoulder`, `strike_punch_forearm`, `effector_hit_head`,
  `guard_graded_hit`. Slaps at 6 m/s (head, chest, thigh), punches at 8 m/s (head, chest, thigh, shoulder, forearm), 6 m/s
  into the belly; all from the front or the body's left.
- **push, 15.** `push_hold_chest` (40 N for 2 s, back), `push_chest_30_over_tenth_steps` (300 N for 0.1 s),
  `push_thigh_200_stumbles` (2000 N for 0.1 s on the left thigh, right), `effector_push_chest_steps`,
  `effector_push_chest_falls`, `body_walks_into_npc` (the player's body at 1.4 m/s; `_slow` at 0.5). All into the chest
  from the front but the thigh, two fists from behind (`breath_lying_flat`) and the pinned neck (`measure_push_neck`).
- **hold, press, 2.** `effector_hold_chest` (a fist held in the chest for about 3 s), `push_hold_chest`.
- **grab, 8.** `grab_lift_arm`, `grab_palm_lift_arm`, `grab_two_hands_one_arm`, `grab_in_air` (a miss),
  `palm_held_arm_no_hold`, `guard_graded_held`. Every grab of a standing body is of a forearm (the left but in the guards);
  none of the head, the trunk, a leg or a hand.
- **pull, jerk, 4.** `grab_pull_standing` (left arm, 90 cm to the left at 1 m/s), `grab_yank_arm_fast` (53 cm at 4 m/s),
  `grab_pull_along_wrist` (2 m at 1 m/s; the suite's known failure until R4), `grab_throw_standing` (two hands on the
  chest, 2.4 m/s to the left). All to the body's left; none forward, back, up or down.
- **kick, 11.** `strike_kick_thigh`, `strike_kick_calf`, `legs_kick_shin_gathers` (front, 8 to 9 m/s),
  `legs_kick_knee_gives`, `legs_kick_ankle_back_gathers` (from behind, 8 m/s), `legs_kick_knee_outside_swept` (from the
  body's left at 7 m/s; `_steps` the same with the sweep off, `_slow_stands` at 4 m/s); also `strike_kick_torso`,
  `strike_kick_torso_through_falls`, `strike_kick_head_knockdown`. None from the right, none into the inside of a knee,
  the groin or the back.
- **command, 0.**
- **viewer, approach, 10.** `viewer_path_measured` (to 80 to 100 cm at 1 m/s and away), `viewer_with_gaze`, `face_gaze`,
  `fear_threat_rises` (a fist at 3 m/s toward the face, perception on), `guard_graded_approach`, `perceive_hand_hover`.
  Also `perceive_hand_front`, `perceive_hand_behind`, `gaze_follows_hand`, `guard_both_raised`.
- **furniture, 1.** `room_movable_rest` (stands beside it; nothing happens). **wall, 2.** `legs_wall_side_stands` (160 N*s
  right), `fall_wall_side_braces` (200 right; braces and stands). **props, 7.** `prop_stand_on_plate`,
  `prop_stand_on_stick`, `prop_ride_plate` (the floor moves at 0.3 m/s), `prop_drop_box_on_head` (5 kg),
  `prop_stick_blow_torso`, `prop_stick_strike_arm`; `prop_step_on_plate`.
- **nothing, 10.** `stand_npc`, `measure_stand`, `stand_npc_10min`, `chance_seed_told`, `room_stand_npc`, `face_alive`.

### Flinch and stagger (a second stimulus)

- **flinch x blow, 1.** `react_two_hits`: chest 30 then 10 N*s, both back, 0.03 s apart, with `reactions.reflex_delay_s`
  0.08. Nothing else arrives inside a flinch: `strike_punch_forearm_heights` strikes four times 2 s apart, each after the
  body is standing again; `palm_face_then_belly` (head 20 at 3.0, belly 50 at 4.2) arrives while a palm holds the face.
- **stagger, 0 in every column.** No file times a second stimulus into a stagger. The nearest are `legs_two_chest_stands`
  (30 and 30, 0.4 s apart: a step, by the times) and `run_stumble_struck` (below, a run's stumble).
- **a held body struck, 2** (not a state of the controller): `palm_held_arm_no_hold` (the left forearm held, head 20 right
  0.1 s after the grip), `legs_phase_hold` (the left forearm held, chest 30 back).

### Stepping (15 scenarios)

- **blow, 3.** `legs_phase_step_hit` (belly 30 left, 0.2 s after a chest 30 back), `legs_phase_follow_hit` (0.75 s after),
  `legs_two_chest_stands` (0.4 s after, the same way).
- **push, 2.** `legs_phase_step_push` (60 N for 1.5 s back, from 0.15 s after), `legs_phase_follow_push` (from 0.7 s after).
- **grab, 1.** `legs_phase_hold` (the forearm held from before the step). **wall, 1.** `legs_wall_side_stands`. **props, 1.**
  `prop_step_on_plate`.
- **nothing, 7.** The asked steps `step_back`, `step_forward`, `step_side`, each with `_right`; `stand_foot_moved`.
- Every second stimulus follows the same first one: chest 30 N*s back. Kick, pull, command, viewer, furniture: 0.

### Falling (15 scenarios with something in the fall; 75 scenarios expect `fell` true, most of them a plain fall after one blow)

- **blow, 1.** `fall_phase_catch_hit` (40 N*s right, 0.278 s after 200 N*s forward-left).
- **push, 1.** `fall_phase_catch_push` (120 N for 0.25 s, back-left, from 0.228 s).
- **grab, 1.** `fall_phase_catch_hold` (the left forearm taken 0.18 s into the same fall, held 1.3 s).
- **command, 1.** `command_give_hand_falling` (`give_hand` 0.4 s into a backward fall; waits until lying, not taken).
- **furniture, 7.** `getup_on_table_stands`, `getup_over_table_stands`, `getup_table_palms_stands` (onto the table, by the
  head, 247 and 284 N*s), `breath_sit_chair` and `getup_carried_stands` (back into the chair), `getup_one_foot_stands`,
  `room_movable_fall_gets_up` (movable furniture).
- **wall, 3.** `fall_hurt_wall_back` (160), `fall_hurt_wall_forward` (200), `fall_hurt_wall_side` (280).
  **props, 1.** `prop_fall_on_box` (a 20 kg box behind).
- The plain falls: back (`hit_chest_200_falls`, `fall_back_r3`), forward (`hit_chest_200_forward_falls`,
  `fall_catch_forward`), left (`hit_chest_200_side_falls`, `fall_side_turns`), right (`fall_catch_side`), by the head
  (`palm_knockdown_face`, `strike_punch_head`), doubled over (`strike_kick_torso`), swept
  (`legs_kick_knee_outside_swept`), a knee (`legs_knee_hard_falls`), a shove (`effector_push_chest_falls`), out of a run
  (`run_push_back`).

### Lying (61 scenarios)

- **blow, 18.** `protect_hit_lying_head` (15 N*s left), `protect_hit_lying_trunk` and `protect_hit_lying_groin` (50
  down), `protect_hit_lying_legs` (thigh 50 left), `palm_fist_lying_belly` (a fist at 7 m/s), `breath_front_hit` (the only
  one on a prone body). Also in other phases of lying: `protect_phase_cover_hit` (afraid, a viewer near), `offer_phase_hit`,
  `offer_wait_cover_hit`, `struggle_phase_hit` (dragged), `breath_phase_hit`, `lying_flinch_head_side`. 15 to 60 N*s.
- **push, 5.** `breath_phase_push` (60 N for 1.5 s, left), `protect_phase_cover_push`, `offer_phase_push`,
  `struggle_phase_push` (120 N for 0.25 s, left), `tune_live_surface` (300 N on the pelvis, friction 0).
- **hold, press, 0** on a body that still lies: the three presses start at 7.0 s, in the sit by the times (below).
- **grab, 6.** `breath_phase_hold` (a forearm lifted), `protect_phase_cover_hold`, `offer_phase_hold`,
  `command_get_up_held` (one forearm), `command_refused_held` (both), `grab_getup_held` (the chest held 6.8 s).
- **pull, drag, 11.** `grab_drag_fallen_one`, `grab_drag_fallen_two` (by the chest, 2.1 m at 0.4 m/s), `grab_overload_tears`,
  `grab_throw_lying`, `drag_lying_ankles_struggles`, `drag_lying_wrists_struggles` (each also `_still`),
  `struggle_phase_hold`, `command_give_hand_lying` and `command_give_hand_away_back` (pulled up by the offered hand).
- **kick, 2.** `palm_kick_lying_belly`, `palm_kick_lying_thigh` (5.7 m/s, a supine body after a head knockdown).
- **command, 15.** `get_up`: `command_get_up_still`, `command_get_up_near`, `command_get_up_held`, `command_refused_held`,
  `command_refused_off`, `command_hit_interrupted`; `stop`: `command_stop`; `give_hand`: `command_give_hand_lying`,
  `command_give_hand_away_back`, `command_give_hand_off`, `command_give_hand_covering`, the three `offer_phase_*`,
  `offer_wait_cover_hit`.
- **viewer, 16.** `protect_near_lying`, the three `protect_phase_cover_*`, `tune_live_stay_down`, and eleven `command_*` and
  `offer_*`. One path in all of them: from 3 m to 70 cm of the pelvis, on the body's left, in 1 s, stays 9 s, goes.
- **furniture, 3.** `getup_laid_beside_table_back`, `getup_laid_beside_table_front`, `breath_sit_chair`. **wall, 3**, the
  `fall_hurt_wall_*`. **props, 2.** `prop_fall_on_box`, `prop_getup_on_plate`.
- **nothing, 4.** `breath_lying` (on the back, about 10 s), `breath_lying_front`, `breath_lying_flat`, `breath_sit_chair`.

### Getting up (80 scenarios)

- **blow, 17.** By phase: roll `getup_roll_hit` (200 down), `getup_roll_push` (30 down); gather `getup_gather_hit` (40
  left); sit `getup_phase_sit_hit` (200 left), `getup_phase_sit_push` (30 left); crouch `getup_phase_crouch_hit`,
  `getup_phase_crouch_push`; rise `getup_phase_rise_hit`, `getup_phase_rise_push`, `getup_hit_strong`,
  `getup_hit_strong_protect_off`, `getup_push_weak`; a laid body rising `protect_hit_rising_head` (15), `_trunk` and `_legs`
  (50); `command_hit_interrupted`; lowering `protect_phase_lowering_hit`. Every one drives the body left or down, at 15, 30,
  40, 50 or 200 N*s.
- **push, 2.** `getup_gather_push` (80 N for 0.5 s, left), `protect_phase_lowering_push`.
- **hold, press, 5.** `getup_pressed` (1500 N down on the pelvis for 4 s), `getup_pressed_one_hand` (300 N for 8 s),
  `getup_pressed_two_hands` (600 N for 9 s; stays down), `getup_held` (two fists on the chest and the pelvis for 5.5 s),
  `getup_wait_bounded` (the pelvis pinned). All from 7.0 s (the pin from 5.0).
- **grab, 6.** `getup_roll_hold`, `getup_gather_hold` (a forearm), `getup_phase_sit_hold`, `getup_phase_crouch_hold`,
  `getup_phase_rise_hold` (the chest, 2 s), `protect_phase_lowering_hold`.
- **pull, drag, 12.** `getup_drag_ankles_sit`, `_crouch`, `_rise`; `getup_drag_wrists_sit`, `_crouch`, `_rise`;
  `getup_pull_arm_in_sit`, `_in_crouch`, `getup_pull_arm_yield_sit`, `_yield_crouch` (`getup.arm_answer` 3 and 2);
  `grab_throw_rising`; `command_give_hand_rising`.
- **kick, 0.**
- **command, 5.** `command_give_hand_rolling`, `command_give_hand_rising`, `command_give_hand_risen_refused`,
  `command_stop` (`stop` 0.05 s after `get_up`, before any motion), `command_lowering_up`.
- **viewer, 7.** `protect_near_rising_sit`, `protect_near_rising_knees`, `protect_near_rising_rise`, the three
  `protect_phase_lowering_*`, `command_lowering_up`. The same path, in 0.5 s (4.6 m/s), staying 6 s.
- **furniture, 8.** The seven of the fall's row but `breath_sit_chair`, and the two `getup_laid_beside_table_*`.
  **wall, 3**, the `fall_hurt_wall_*`. **props, 1.** `prop_getup_on_plate`.
- **nothing, 19.** `getup_back`, `getup_front`, `getup_left`, `getup_right` (after a real fall); the eight `getup_laid_*`
  ways; `getup_roll_left_back`, `_left_front`, `_right_back`, `_right_front`; `getup_first_second_measured`,
  `getup_gathers_over_a_second`, `getup_start_part_by_part`.

### Led by a clip (20 scenarios)

- **nothing, 14.** `step_clip_back_left`, `step_clip_back_right`, and twelve diagonal and sideways starts and stops
  (`step_clip_fwd_left_left` ... `step_clip_right_right`). No plain forward walk and no run without a stimulus.
- **blow, 4.** `walk_hit_chest` (60 N*s back, 1.0 s into the walk), `step_clip_left_hit` (60 right, 1.0 s in),
  `walk_slow_slap` (an open hand at 4 m/s at the head, the clip at rate 0.7), `run_stumble_struck` (60 left, 0.6 s after
  the push, in the stumble).
- **push, 3.** `run_push_back` (600 N for 0.1 s in the back, 2.0 s into the run: falls), `run_push_back_stumbles` (the
  same with `balance.clip_stumble` 1, 0 in the files: stands), `run_stumble_struck`.
- Everything else, 0.

## b. Empty and thin cells

Empty (no scenario):

1. **Stagger x anything.** No second blow, push, grab, kick or command is timed into a stagger of a standing body.
2. **Flinch x anything but a blow 0.03 s later** from the same side. No push, grab, kick, or blow from another side at 0.1
   to 0.3 s.
3. **Kick x getting up**, in every phase. **Kick x falling. Kick x stepping. Kick x a clip-led body.**
4. **Pull, jerk x falling** and **x stepping**; a pull while the body is being struck (any state).
5. **Clip-led x grab, pull, hold, kick, command, viewer, furniture, wall, props.** A walk or a run meets only a chest blow,
   a slap and a push in the back. `grab_pull_along_wrist` is a standing body and fails on purpose.
6. **Command x standing, x flinch, x stagger, x stepping, x clip-led.** `get_up` while falling; `stop` during a rise that
   already moves; `get_up` told twice.
7. **Viewer x falling, x stepping, x stagger, x the roll, x clip-led**; a viewer who comes to a body that gets up after a
   real fall (every viewer scenario starts with a laid body and the same one path).
8. **Press on a body that still lies** (by the times, every press and `getup_held` begin in the sit).
9. **Furniture x standing with a stimulus** (a standing body pushed into the table or the chair that stays up),
   **x stepping, x clip-led.** **Wall x a clip-led body.**
10. **Hold or press x stepping, x falling.**

Thin (1 or 2 scenarios, or one direction only):

- **Falling x blow, push, grab: 1 each**, all in one forward-left fall at 0.18 to 0.28 s. Nothing in a backward or a side
  fall, nothing late in the fall or at the landing.
- **Flinch x blow: 1.** **Stepping x grab: 1** (a hold set before the step). **Falling x command: 1.**
- **Lying x kick: 2**, both at one speed on a supine body: no kick at the head, the back or the side, none on a prone or
  side-lying body.
- **Prone and side-lying x any stimulus:** `breath_front_hit` and the two side-lying `getup_roll_hit`, `getup_roll_hold`,
  `getup_roll_push`, `command_give_hand_rolling`. Every drag, grab, kick, viewer and command but those meets a supine body.
- **Getting up x push: 2** (the `_push` names are blows of 30 N*s). **Getting up x blow by direction:** left and down
  only; no blow from the front or behind, none between 50 and 200 N*s, a head blow only at 15.
- **Standing x hold: 2; x wall: 2** (both to the body's right); **x furniture: 1**; **x pull: 4**, all to the left.
- **Standing x grab:** forearms only. **Standing x kick:** nothing from the right.
- **Standing x blow:** right only at 200; no arm, hand, shin or foot by impulse; no diagonal; 100 to 160 N*s absent.
- **A held body struck: 2**; a held body pushed, kicked or commanded while standing: 0.
- **Clip-led x blow:** always 60 N*s and 1.0 s in (a foot in the air); none from behind in a walk, none in double support.
- **Idle.** Standing with nothing happening: 10 s (`stand_npc`, `room_stand_npc`; `chance_seed_told` with seed 5), 20 s
  (`face_alive`, seed 11, in `TestRoom`), 32 s (`measure_stand`), 600 s (`stand_npc_10min`, seed 0, only with the suite's
  `-Long`). Nothing between 32 and 600 s, and no standing run in which a seed changes the body (a standing body draws
  nothing: `chance_seed_told` expects `control.chance.draw_count` 0). Lying with nothing happening: about 10 s at most.

## c. Seeds

Nine scenarios set `"seed"`; every other runs at 0, where no choice draws and each takes its fixed answer.

| Scenario | Seed | What it can change |
| --- | --- | --- |
| `chance_seed_told` | 5 | Nothing: it shows a standing body draws nothing and has `stand_npc`'s hashes |
| `face_alive` | 11 | The face's blinks (when they come) |
| `face_gaze` | 11 | Blinks and the eyes' small moves |
| `face_reacts` | 11 | Blinks, small moves; the body's hit, fall and get-up are not drawn |
| `getup_carried_stands` | 2 | A trial kept from the stand of falls (`Tools\getup-stand.ps1 -Seed`): the seed that made its place and blow |
| `getup_on_table_stands`, `getup_over_table_stands`, `getup_table_palms_stands` | 1 | The same |
| `getup_one_foot_stands` | 3 | The same |

What draws from the seed in the code (`FSandboxChance`, one stream a purpose): whether a dragged body struggles
(`behaviour.struggle_chance` 0.5) and how hard, the face's blinks, the eyes' small moves. Nothing else: an idle, a flinch, a
step, a fall and a get-up are the same at every seed. **No scenario exists in several seeds.** The struggle's own scenarios
(`drag_lying_*_struggles`, `struggle_phase_*`) have no seed, so they take the fixed answer. Several seeds exist only in the
generated trials of the stand (`Tools\getup-seeds.ps1`, seeds 1, 2, 3), where the seed also chooses the falls.

## d. What to film, state by state

Times are simulated seconds; "to" is where the reaction ends by the duration and the expectations.

| State | Scenario | Look at |
| --- | --- | --- |
| standing | `stand_npc` | 2 to 10: idle and breath, nothing happens |
| standing | `measure_stand` | 2 to 32: the sway (a period of 7.4 to 7.7 s is expected) |
| standing | `hit_head_30_stands` | 3.0, to about 6: the look, a palm to the struck face |
| standing | `effector_hold_chest` | 3.0 to 6.8: a fist pressed into the chest, the lean, the return |
| standing | `grab_pull_standing` | grip at 4.0, pulled to 7.0, let go at 7.1, to 10 |
| flinch | `hit_chest_10_stands` | 3.0 to about 4 (`standing>flinch>standing`) |
| flinch | `strike_slap_head` | 3.0 to 4.5: an open hand at 6 m/s |
| flinch | `strike_punch_shoulder` | 3.0 to 4.5: a fist at 8 m/s |
| flinch | `react_two_hits` | 3.0 and 3.03 to 5 |
| stagger | `hit_chest_200_falls` | 3.0 to 3.6: flinch, stagger, then the fall |
| stagger | `stagger_rest_off_support` | 3.0 to 6: pelvis 80 N*s to the left, stays up |
| stagger | `push_thigh_200_stumbles` | 3.0 to 6: the thigh pushed out from under it |
| stagger | `strike_punch_torso` | 3.0 to 7: doubles over, 2 to 10 steps, stands |
| stepping | `legs_chest_30_steps` | 3.0 to 5.5: one step back and the other foot's follow |
| stepping | `legs_back_40_steps` | 3.0 to 5.5: a step forward |
| stepping | `legs_chest_side_30_steps` | 3.0 to 5.5: a step sideways, no crossing |
| stepping | `legs_phase_step_hit` | 3.0 and 3.2 to 6: struck again in the step |
| stepping | `legs_kick_shin_gathers` | 3.0 to 6: a kicked shin, up to three steps |
| falling | `hit_chest_200_falls` | 3.0 to 6: backward; at rest within 3 s |
| falling | `fall_catch_forward` | 3.0 to 6: onto the hands |
| falling | `fall_side_turns` | 3.0 to 6: sideways, the turn and the catch |
| falling | `fall_phase_catch_hit` | 3.0 and 3.278 to 6: struck while catching |
| falling | `fall_hurt_wall_side` | 3.0 to 8: into the wall of `GetUpRoom`, then up |
| lying | `breath_lying` | 4 to 14: lies and breathes |
| lying | `protect_hit_lying_head` | 1.0 to 4: the cover of the head (2.5 s or more), up by 20 |
| lying | `palm_kick_lying_thigh` | 5.0 to 8: a kicked thigh, a palm laid on it |
| lying | `drag_lying_wrists_struggles` | grip at 1.95 to 4.8, to 10: dragged by both wrists |
| lying | `protect_near_lying` | 0.9 to 12: watches the viewer and stays down, up after 11 |
| getting up | `getup_back` | 5.5 to 11 (blow at 3.0): from the back |
| getting up | `getup_laid_front` | 1.5 to 9: from the chest |
| getting up | `getup_roll_left_back` | 1.5 to 9: the roll off a side, then the rise |
| getting up | `getup_phase_crouch_hit` | 8.09 to 20: struck in the crouch, covers, a second attempt |
| getting up | `getup_drag_ankles_rise` | grip at 4.55 to 7.05, to 16: dragged by the ankles in the rise |
| led by a clip | `step_clip_fwd_left_left` | 3.0 to 9: a start and a stop forward-left |
| led by a clip | `step_clip_back_left` | 3.0 to 6: one step back |
| led by a clip | `walk_hit_chest` | lead from 3.0, hit at 4.0, to 9.8 |
| led by a clip | `walk_slow_slap` | slap at about 4.4, to 11 |
| led by a clip | `run_push_back_stumbles` | run from 3.0, push at 5.0, to 12 (`run_push_back` beside it falls) |

A camera of its own (`"camera"`): `step_*` (21 of 22), `strike_*` (13 of 15), `prop_*` (13 of 14), `grab_*` (9 of 14),
`palm_*` (7 of 22), `run_*`, `walk_*`, `body_*`. No `getup_*`, `fall_*`, `hit_*`, `protect_*`, `command_*` or `breath_*`
has one, and 3 of 24 `legs_*`: those are framed by the runner or by `Tools\film.ps1 -Camera`.

## e. Three files to write new ones by

Keys and values as in the files, re-indented. The `body` block is the same in almost every scenario of today's character.

### A blow on a standing body: `hit_chest_10_stands`

```json
{
  "name": "hit_chest_10_stands",
  "duration_s": 8.0,
  "body": {
    "mesh": "/Game/MetaHumans/SandboxNPC70W/Body/SKM_SandboxNPC70W_BodyMesh.SKM_SandboxNPC70W_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_grooms": [
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Eyebrows_M_Fine_Soft_Binding.Eyebrows_M_Fine_Soft_Binding",
        "materials": [
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Hair.MI_WI_Eyebrows_M_Fine_Hair",
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Facial_Hair.MI_WI_Eyebrows_M_Fine_Facial_Hair"
        ]
      },
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Hair_S_HairLoss_Combed_Binding.Hair_S_HairLoss_Combed_Binding",
        "materials": ["/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Hair_S_HairLoss_Hair.MI_WI_Hair_S_HairLoss_Hair"]
      }
    ],
    "attached_meshes": [
      "/Game/MetaHumans/SandboxNPC70W/Face/SKM_SandboxNPC70W_FaceMesh.SKM_SandboxNPC70W_FaceMesh",
      "/Game/MetaHumans/SandboxNPC70W/Clothing/SandboxNPC70W_Outfits.SandboxNPC70W_Outfits"
    ],
    "location_cm": [0, 0, 0],
    "control": "active"
  },
  "events": [
    {"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 10, "direction": [0, -1, 0]}
  ],
  "expect": {
    "state_sequence": "standing>flinch>standing",
    "fell": false,
    "max_pelvis_drift_cm": 2,
    "max_joint_stretch_cm": 2.0,
    "max_joint_speed_rads": 30.0
  }
}
```

### A foot at a lying body, found by `at_bone`: `palm_kick_lying_thigh`

The keys after the first are measured from the named body as the event begins; a hand that grabs adds `"grip": 0` and
`"grip": 1` to its keys (`grab_lift_arm`), and `"follow_bone_s"` for a body that moves (`getup_phase_crouch_hold`).

```json
{
  "name": "palm_kick_lying_thigh",
  "duration_s": 22.0,
  "body": {
    "mesh": "/Game/MetaHumans/SandboxNPC70W/Body/SKM_SandboxNPC70W_BodyMesh.SKM_SandboxNPC70W_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_grooms": [
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Eyebrows_M_Fine_Soft_Binding.Eyebrows_M_Fine_Soft_Binding",
        "materials": [
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Hair.MI_WI_Eyebrows_M_Fine_Hair",
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Facial_Hair.MI_WI_Eyebrows_M_Fine_Facial_Hair"
        ]
      },
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Hair_S_HairLoss_Combed_Binding.Hair_S_HairLoss_Combed_Binding",
        "materials": ["/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Hair_S_HairLoss_Hair.MI_WI_Hair_S_HairLoss_Hair"]
      }
    ],
    "attached_meshes": [
      "/Game/MetaHumans/SandboxNPC70W/Face/SKM_SandboxNPC70W_FaceMesh.SKM_SandboxNPC70W_FaceMesh",
      "/Game/MetaHumans/SandboxNPC70W/Clothing/SandboxNPC70W_Outfits.SandboxNPC70W_Outfits"
    ],
    "location_cm": [0, 0, 0],
    "control": "active",
    "get_up": true
  },
  "events": [
    {"t": 3.0, "type": "impulse", "body": "head", "impulse_ns": 50, "direction": [0, -1, 0]},
    {
      "t": 5.0,
      "type": "effector",
      "effector": "foot_right",
      "at_bone": "thigh_l",
      "path": [
        {"t": 0.0, "location_cm": [220, -100, 40]},
        {"t": 0.35, "location_cm": [80, 0, 4]},
        {"t": 0.48, "location_cm": [6, 0, 4]},
        {"t": 0.95, "location_cm": [80, 0, 4]},
        {"t": 1.4, "location_cm": [220, 0, 60]}
      ]
    }
  ],
  "expect": {
    "fell": true,
    "end_state": "standing",
    "min_get_ups": 1,
    "max_joint_stretch_cm": 2.0,
    "measures": {
      "control.pose.command_jump_max_nm": {"max": 439.0},
      "control.pose.target_step_max_deg": {"max": 94.1},
      "control.behaviour.cover_palm_holds": {"min": 1, "max": 1},
      "control.behaviour.covers.0.place": {"equals": "leg"},
      "control.behaviour.palm_contact_most_s": {"min": 0.8}
    }
  }
}
```

### A second event during a get-up: `getup_phase_sit_push`

```json
{
  "name": "getup_phase_sit_push",
  "duration_s": 20.0,
  "body": {
    "mesh": "/Game/MetaHumans/SandboxNPC70W/Body/SKM_SandboxNPC70W_BodyMesh.SKM_SandboxNPC70W_BodyMesh",
    "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
    "attached_grooms": [
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Eyebrows_M_Fine_Soft_Binding.Eyebrows_M_Fine_Soft_Binding",
        "materials": [
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Hair.MI_WI_Eyebrows_M_Fine_Hair",
          "/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Eyebrows_M_Fine_Facial_Hair.MI_WI_Eyebrows_M_Fine_Facial_Hair"
        ]
      },
      {
        "binding": "/Game/MetaHumans/SandboxNPC70W/Grooms/Hair_S_HairLoss_Combed_Binding.Hair_S_HairLoss_Combed_Binding",
        "materials": ["/Game/MetaHumans/SandboxNPC70W/Grooms/MI_WI_Hair_S_HairLoss_Hair.MI_WI_Hair_S_HairLoss_Hair"]
      }
    ],
    "attached_meshes": [
      "/Game/MetaHumans/SandboxNPC70W/Face/SKM_SandboxNPC70W_FaceMesh.SKM_SandboxNPC70W_FaceMesh",
      "/Game/MetaHumans/SandboxNPC70W/Clothing/SandboxNPC70W_Outfits.SandboxNPC70W_Outfits"
    ],
    "location_cm": [0, 0, 0],
    "control": "active",
    "get_up": true
  },
  "events": [
    {"t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, -1, 0]},
    {"t": 6.8, "type": "impulse", "body": "spine_04", "impulse_ns": 30, "direction": [1, 0, 0]}
  ],
  "expect": {
    "fell": true,
    "end_state": "standing",
    "min_get_ups": 1,
    "max_joint_stretch_cm": 2.0,
    "hit_events": 2,
    "max_get_up_attempts": 1,
    "measures": {
      "control.get_up.hits": {"min": 1},
      "control.get_up.hit_off_cm": {"min": 1.0}
    }
  }
}
```
