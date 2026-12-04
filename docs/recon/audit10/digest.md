# Audit 10: reading digest (4 December 2026)

Read from `docs/PRD.md` (Status, States), `docs/active-ragdoll.md` (sections 5 and 8), `docs/natural-body.md`, `docs/pitfalls.md`, `docs/decisions.md`, `Config/Tuning`, `Scenarios/README.md`, the film tools and the memory files. Values are `body.json` as read today; "(NNN)" is a decision number. The audit's frame (the owner, 4 December): earlier yeses on looks are not limits; the engineering rules and "interactable at every moment" stay; no jerks, no plank, no doll, no loss of balance on level ground.

## 1. Body states and what drives each

Common: 19 bodies, 18 joints, 80 kg, all dynamic in every state. Muscles are Physics Control joint springs toward `USandboxAnimInstance`'s target pose (`muscles.<group>.stiffness_nm_per_rad`, `damping_s`, `max_torque_nm`: spine 600/300, neck 40/50, arms 40/80, legs 800/250; a state's own values under `states.<state>.*`, inherited from the base only). Poses are joint angles in `Config/Tuning/poses.json`. A hit arrives by `OnBodyHit`, split into hit and pressure by `FeelFrame` (`reactions.hit_by_speed`: none at 0.5 m/s, whole from 1.0). Limbs placed over the pose (`PlaceArm`, `SetFootTarget`, `FSandboxLimbTarget`) are granted by `FSandboxLimbClaims`.

- **Standing.** Idle pose plus recorded idle motion (`FSandboxIdleMotion`); world assist springs on pelvis, chest and feet (`assist.*`: pelvis 1500 N/m and 60 N·m/rad, no caps); ankle and hip strategies (`UpdateStrategies`; `balance.ankle_*`, `hip_*`); `FollowSupport` moves the anchors; the neck damped 4 times while calm (`reactions.head_steady_damping`). Leaves on a hit of `thresholds.flinch_impulse_ns` 5; the capture point past `balance.recoverable_cm` 4 for `decision_s` 0.03; pelvis drop or tilt (`thresholds.fall_pelvis_drop_cm` 19.6, `fall_tilt_deg` 30 against the asked pose, `fall_tilt_by_pose`); knockdown rules (`reactions.knockdown_head_ns` 35, `knockdown_head_from_mps` 8, `knee_fell_from_ns` 70, `sweep_fell_from_mps` 5).
- **Flinch.** The struck group weakened (`reactions.flinch_weakening` 0.3 for `flinch_recovery_s` 0.35), a give added to the pose (`flinch_give_deg` 15, full at `flinch_pose_full_ns` 30). On top: doubling over (`reactions.double_over_*`, from 40 N·s), the palm on the struck place (`UpdatePalm`, `UpdateFaceHold`, `UpdateBellyHold`; `behaviour.palm_*`, `palm_hold_s` 2.5), the look at who struck, the knee that gives (`KneeGiveScale`, `reactions.knee_give_*`).
- **Stagger.** Recovery steps to where the capture point will be (`IsStepNeeded`, `UpdateStep`, `PlanStep`; `balance.step_reach_cm` 58.4, `step_time_s` 0.25, `step_lift_cm` 7.8, `swing_*`); planted legs brake (`stagger_damping_s`); the world's hold on the pelvis, 1000 N·m/rad capped at 150 N·m (`states.stagger.assist.pelvis.*`; lasting, 237). Ends with the centre of mass over the support, both feet down, slower than `recover_speed_mps` 0.2.
- **Step (L2).** A chosen step (`ChosenStepPlace`) by one contact's sum of `balance.chosen_step_from_ns` 25 on the upper trunk (17 on the face), begun `chosen_step_wait_s` 0.055 after the blow, the foot off the floor at 0.11 s, the right foot when straight (`straight_step_foot` 2); the other foot's follow (`UpdateFollow`, `follow_*`); the stance gathered after any flinch (`RequestRegroupStep`, `regroup_*`: wait 0.6 s, tolerance 8 cm), not for a body a wall or a push holds (`IsPushedOrHeld`); anchors glide to the new support in `settle_follow_s` 0.25.
- **Falling.** No assist; `states.falling.muscles` (spine 200, arms 40, legs 200). `SenseFall`, `UpdateFallBlend`, `UpdateFallAim`. L5's landing begins at the sign (capture point `fall.sign_outside_cm` 60 outside for `sign_hold_s` 0.03; `fall.ready`) while the legs still step: the catch (`fall.catch*`, arms 3 times stiffer while they travel, cap `catch_max_torque_scale` 0.35), the neck (`fall.head`), the turn to the floor (`fall.turn`, `turn_side_fall`, `turn_head`), `palms`, `catch_thing`. Falls backward, head knockdowns and falls forward felled by `plain_blow_ns` 100 or more stay plain (`fall.plain_falls`). `fall.crouch`: the fall from an attempt given up. To Lying `thresholds.impact_let_go_s` 0.5 after the trunk or head met the floor, or at rest for `rest_time_s` 0.2.
- **Lying.** Limp (`states.lying.muscles`: spine 40, neck 10, arms 6, legs 10), authority 0. Breath (`UpdatePoseTurns`; `behaviour.breath*`), covers (`StartCover`, `UpdateCoverPalms`; `behaviour.protect_*`: from 40 N·s, the head 10, held 3 s), `UpdateKnockdownFace`, `UpdateFear`, `UpdateStayDown` (`near_cm` 120), `UpdateOffer`, `UpdateStruggle`, `UpdateDrag`. To GetUp after `getup.rest_s` 1.5 at rest, if `CanBeginGetUp` (a scenario's body only with `"get_up": true`).
- **GetUp** (`StartGetUp`, `UpdateGetUp`). A body with its hips' line `roll_side_deg` 60 or more off level rolls first (`UpdateRoll`: staged, onto the back, `roll_s` 4.5); `FSandboxMotionMatcher` (`getup.match_*`) chooses clip, time and frame from `Specs/motion_library.json`; gathered part by part over `start_order_s` 1.2, knees first; the clip at `getup.rate` 0.5; `FSandboxCarry` pulls every body (`getup.carry_*`: 400 N/m per kg, caps 2 weights, `lift_cap_share` 0.9, `carry_release_s` 0.4). A press or hold slows it; a hit takes the pull by its impulse, all at `carry_yield_ns` 60 (`TakeCarryByHit`, `hit_frees_part`). Given up through `GiveUpGetUp` (`ESandboxGiveUp`: `lost_cm` 40, `stall_s` 3, drag, fear, cover). A gathering step follows nearly every get-up.
- **Clip-led walk, run, step (R4).** A scenario's `clip_pose` event with `"lead"` (`SetClipPose`, `LeadShare`): `FSandboxClipPose` targets plus the carry. The lead's look is not in the files: each scenario sets `getup.carry_*` (8000 N/m per kg) and `balance.clip_lead_*` by a `console` event (copy `walk_hit_chest`, `run_push_back`, `walk_slow_slap`, `step_clip_*`). In the files: a hit of `clip_lead_drop_ns` 20 ends the lead (`clip_lead_yield`), a hit mid-step is finished through the recorded stop (`clip_lead_finish*`), the after-drop rules `clip_lead_drop_*`.

## 2. Switches (`body.json`)

**On.**

| Group | Switches at their values | What they give |
| --- | --- | --- |
| `behaviour` | `fear`, `stay_down`, `protect`, `protect_held_leg`, `commands`, `command_cover_react`, `give_hand`, `struggle` (all 1) | R10: afraid body stays down and covered near the player, covers a struck place, obeys `get_up`, `stop`, `give_hand`, struggles when dragged |
| `behaviour` | `breath`, `breath_front`, `breath_sit` 1 (`breath_after_s` 2.5) | Breath lying, on the chest, slumped sitting (110, 111, 217) |
| `behaviour` | `face_hold`, `belly_hold`, `belly_curl`, `palm_hold`, `palm_hold_behind`, `cover_palms`, `cover_head_palms`, `knockdown_face`, `fall_hurt`, `fall_hurt_side` 1 | L3: palm on the struck place, both palms on belly or groin, curl after 100 N·s, face held after a knockdown, palm on a head hurt by the fall (170, 172) |
| `behaviour` | `look_at_blow`, `watch_lying` 1 | Looks at who struck; lying, watches the player (92, 93) |
| `fall` | `arm_curve`, `catch`, `catch_joint_blend`, `head`, `turn`, `turn_side_fall`, `turn_head`, `palms`, `ready`, `ready_catch_sign`, `plain_falls`, `catch_thing`, `crouch` 1; `catch_ahead` 2 | L5's landing on the hands (174, 183, 191, 207) |
| `thresholds` | `fall_tilt_by_pose` 0.2 | Fall tilt judged against the asked pose (11) |
| `balance` | `chosen_step`, `chosen_step_push`, `chosen_step_again`, `follow_step`, `follow_quick_catch`, `regroup_always`, `leg_step`, `leg_anatomic_hinge`, `lift_smooth`, `release_smooth` 1; `straight_step_foot` 2 | L2's legs; `chosen_step_brake` and `chosen_step_hold` are 0 on purpose (the body goes with the push, 148) |
| `balance` | `clip_lead_yield`, `clip_lead_assist_off`, `clip_lead_finish`, `clip_lead_finish_to_stop` 1 | R4: a hit takes a lead; a struck step finished (266, 275) |
| `reactions` | `hit_by_speed`, `knee_give`, `thing_support`, `hold_felt` 1; `head_steady_damping` 4; `sweep_fell_from_mps` 5; `knockdown_head_from_mps` 8 | 206, 112, 238, 231, 240 |
| `getup` | `roll`, `roll_staged`, `start_order`, `start_knees_first`, `ease_damping_floor`, `hit_frees_part`, `strict_release`, `held_up_carry`, `fit_surface`, `fit_floor`, `fit_free_z`, `drag`, `arm_answer`, `table_palms`, `table_step`, `table_legs` 1; `roll_way` 2; `rate` 0.5; `lift_cap_share` 0.9 | R2, L6, 195 to 197, 213 |
| `perception` | `enabled`, `guard_graded`, `anticipate_near` 1 | Act only with a scenario's `body.perception` or `play.ps1 -Perception` (215) |

**At 0 (off).**

| Switch | Recorded reason |
| --- | --- |
| `perception.gaze`, `anticipate`, `guard` | Session-only: 127 false alarms of 341 threats on the owner's recordings (C12) |
| `perception.guard_both` | The owner's no (187): "reaches its fingers forward" |
| `fall.aim`, `fall.blend` | N6's reach replaced; reaching poses left a leg in the air (37, 100) |
| `fall.curl`, `fall.sit` | Built, not proposed (57) |
| `fall.far_arm_forward`, `fall.catch_surface`, `fall.catch_back`, `fall.catch_let_go_at_trunk` | More heads strike; no catch ever met a surface; falls backward stay; no rest |
| `tone.upright_only`, `tone.relaxed_joints.*` (all 1, neutral) | Soft arms and neck: no film shows them, twelve edge scenarios flip (220); the owner's yes once those are put right (232) |
| `tone.brace_from_ns`; every `tone.<level>.*` is 1 | A brace changes no stiffness (12) |
| `muscles.*.weight_share`, `balance.ankle_as_torque` | Weight feed-forward fails 10 to 26 scenarios |
| `assist.internal_share`, `internal_hips`, `stagger_hold_after_hit_s` | Hold given by the legs fells the body (226); hold after a hit only is worse than none |
| `balance.upright_share`, `upright_damping_s`, `follow_wait_tilt_deg_per_s`, `lean_hips_level`, `capture_spin_per_s`, `quick_follow_after_needed`, `swing_counter_deg_per_cm`, `lift_by_com`, `shift_com_gain` | Eighth window's levers against the hold: none stands in for it |
| `balance.asked_step_carry` | The owner's no (242): "very crooked" |
| `balance.chosen_step_carry`, `chosen_step_hold_back_s` | Chains of steps on stiff legs |
| `balance.led_from_n` | Body led by a pull still falls (221); yes pending scenarios (233) |
| `balance.clip_stumble` | The owner's no (268) |
| `balance.clip_lead_*`: `lay_facing`, `lay_pelvis`, `legs_own`, `lay_by_stance`, `feet_own`, `feet_held`, `foot_ik`, `unload_share`, `unload_first`, `start_blend_s`, `touch_mps`, `trunk_upright`, `anchor_s` | Set by each led scenario itself (248, 267) |
| `balance.settle_smooth`, `glide_loaded_soles` | "Off until understood"; the owner's no (208) |
| `reactions.reflex_delay_s` | A person's delays lose the chosen step; "at once is better" |
| `reactions.lying_flinch`, `rising_flinch` | Halves cannot be told apart on film |
| `reactions.second_blow_within_s`, `sweep_fell_from_ns` | The owner: "without a fall"; the sum does not tell weak from strong (224) |
| `getup.over_surface` | The owner's no (185) |
| `getup.start_order_roll`, `keep_risen_stance_cm`, `rest_per_ns_s` | 22.5% of attempts given up; the owner's no (208); measured, not taken |

## 3. Known open defects and unnatural looks already recorded

Decisions by number; else `docs/PRD.md` Status or `docs/active-ragdoll.md` section 8.

- The head jerks one frame (about 600 deg/s) at the change from a start clip to its stop, with or without a hit (memory `next-session.md`; not found in the docs).
- After a get-up: a sway by the chair, and knees and a foot that move in a body only to stand (the gathering step; clips end some 28 cm from the stance) (186, 201; both remedies turned down, 208).
- Left "to the soft legs", which decision 237 then replaced by recorded motion: a kick under the knee throws the leg forward instead of folding the knee (116, 151); up to four steps after 80 N·s into the chest, five into the pelvis (150); the lean from the ankles in a stagger after a step back (153).
- A sweep from a side: the far foot hangs half a second; from behind the support knee bends to 55 degrees (L2 as built).
- Recorded as put right since, worth a second look: the push into the back caught by the feet (148), two blows both seen (149), the half-crouch after a step (115, 152), the pose against a wall (122; the arm's brace, 183, its swing, 207).
- Falling to a side the second hand lands with the trunk, not before it (C48); elbows of the shove forward straighter than 80 to 120 degrees (Status, seventh window).
- A fall after a kick at the ankle gains 65.6 J (40 allowed): catching arms thrown up after a deep lunge (Status, eighth window).
- The roll's start: the smaller pose read "like a doll" (189); the roll onto the front not taken (195).
- The carry lifts the body clear of the floor for a moment in 8 get-ups of 150 (R7's question).
- A get-up takes 6.4 s (people 2.6 to 4.2), by the owner's "1.5 times slower" (196); pressed by 300 N, 121 stand under the press for 138.
- By the chair: "the bottom rose first, without the help of its hands" (L6's note; unsure whether changed since).
- The empty pause between fall and get-up, 1.5 to 2.9 s; pain is shown only for a head hurt at 1.4 m/s or more (`behaviour.fall_hurt`).
- Stumbles are not built (the sample has none from the front, a side or at a walk's pace); the body does not walk by itself (M4b).
- `grab_pull_along_wrist` fails on purpose (C29); `kick_28_back_40` fails as known (257).
- An arm misses a placed target by 5.9 to 8.6 cm under its own weight. No hold, cover or guard answers a grab of its own arm.
- No variation: the same push gives the same motion (C23; needed by the owner's word, 147).

## 4. Things tried and turned back or failed

| Mechanism | Why it failed | Where |
| --- | --- | --- |
| Clip-following get-up, about 25 variants | Endless waits, dragging; the eye saw no change | N7; replaced by R1 |
| R3's catch with relaxed arms (40 N·m/rad) | Figures improved, "falls hardly differ" | 58, 100, 104 |
| Arms 8 times as stiff in a fall | 69 to 109 J; "one could break one's arms" | L5's trial |
| Body freed to go with the push (`chosen_step_carry`, quick follow) on stiff legs | Chains of 4 to 9 steps, a fall at 80 N·s, C25 broken | 123; `testing.md`, L2 |
| A struck thigh steps first; a swept far foot stepped at once | Seven steps; a command jump of 583 N·m | L2 as built |
| A person's delays (reflex 0.09 s, decision 0.15 s) | Chosen step lost, kicks not stepped off, rest over 3 s | `testing.md`, "L2, step 8" |
| A second blow within the stagger fells | The owner: "without a fall" | `second_blow_within_s` |
| The stagger's hold removed, stepped down, in time, or given by the legs; legs 3 times stiffer, quicker and longer steps, 26 settings | 6 and 31 falls at 30 and 80 N·s; no own step of half a metre; "like a zombie" | 226, 236, 237; "The eighth window" |
| Asked long step with the pelvis carried | Foot lands at 0.7 of its length; "very crooked" | 241, 242 |
| Led walk scaled and loosely held; then firm along the floor, little upward | "Legs not in step with the travel"; "on tiptoe, dragging" | 244, 246 (near-exact lead taken, 248) |
| Stumble led again after a shove | "Breaks off the fall and runs on" | 268 |
| Struck step: no fall's sign alone; stance closed sooner; finished on muscles alone | Unsteady, head tips; pulled back 13 degrees; fell 3 to 10 of 10 | 269, 272, 273 |
| Soft arms and neck, weight feed-forward, a person's ankle and caps | Not seen on film; 10 to 26 scenarios fail; relaxed arms raise the head's speed at the floor | 220; fifth and eighth windows |
| Guard with one forearm; with both forearms | "Reaches out to greet"; "reaches its fingers forward" | 99, 187 |
| Get-up from the table without hands; palms alone; wrists; whole-body push; stiff legs | "Pushed off with its body"; fell off; "missile on its launcher"; "wooden legs" | 185, 209 to 212 |
| No gathering step after a get-up; glide over the loaded sole | "Legs apart; now was better"; "a wooden body" | 208 |
| `getup.start_blend_s` 0.6; a shorter `rest_s`; `start_order_roll`; smaller roll pose | 14.1% given up; body sent up before it lay still; 22.5% given up; "like a doll" | L6; pitfalls; 189 |
| Carry capped at 1.5 or 1.0 weights; its lift at half a weight | Cost first attempts and the form; 139 first attempts to 70 | R4's fifth window; pitfalls |
| `breath_after_s` 1.0; a stiffer spine for the prone breath | Four first attempts lost; nothing lifted | L1 |
| `lying_flinch`, `rising_flinch`; `fall.far_arm_forward`; `fall.catch_surface`; `palm_approach_cm` | No visible gain, or worse | README rows; 164 |
| Sweep felled by the kick's sum; a body led by a pull | Does not tell weak from strong; still falls | 224, 221 |
| Toes; the wrist asset; hand bodies fitted to the mesh | No-go; moves 80 scenarios | 88, 82 |

Also (`docs/pitfalls.md`): a stronger stagger brake (rebound), falling at once beyond a step's reach (a plank), soles' friction 0.9 (trips), shove clips as stumbles (fell), braced arms behind a backward fall (83 J).

## 5. The owner's own words

- **Stance:** "all good, looks natural" [«выглядит естественно»]. After a get-up: "if it is only to stand, it moves its knees and lifts a foot".
- **Blows:** natural as they are: the side, the small of the back, the shoulder, the forearm, the hand, the outside of a thigh, the face then the belly. In a step the head "wobbles a lot" [«сильно болтается голова»].
- **Steps:** chest 30 N·s: "a quick step back, as if trying to keep its balance" [«быстрый шаг назад»]; 80 N·s: "would rather step back than return to where it was"; the foot at once: "at once is better" [«сразу лучше»]. Into the back: "now it just makes a step; it should catch its balance with its feet" [«ловить равновесие ногами»], the second foot "much faster". Kicks: "a dance of the legs, legs apart at the end" [«танец ног»]; "let it restore its stance". Two blows: "the second push is not even seen". Long step: "very crooked, legs splay, the body wobbles". Without the hold: "walks like a zombie". Led walk: "legs' motion not in step with the travel"; "on tiptoe, dragging"; then "looks natural". Struck step: "the head tips over"; "pulled back a little".
- **Falls:** backward and the knockdown: good. Sideways and forward: "a real body would try to soften the fall with its arms, turn to fall on its front and on both arms" [«смягчить падение руками»]; "palms forward to the place of the fall, elbows at about 80 to 120 degrees". At a table: "like a flexible spring that sprang back; should touch the tabletop with both hands"; "the chair and the table should have moved". Toward a wall: "swings an arm up fast: too much".
- **Lying:** "lies well, but motionless" [«Лежит хорошо, но неподвижно»]; the breath alone chosen. A struck lying head "seems not to react; it should move as when it stands".
- **Get-up:** "bends its arms abruptly, with a jerk, as if an animation is switched on" [«активируется анимация»]. Rolls: "too abrupt and fast, 2 to 3 times slower". "The bottom rose first, without the help of its hands." "A wooden body! A living body does not get up like that!" [«деревянное тело»].
- **Arms:** jaw from the right: "raises its left hand; take hold of the struck place with the right palm for 2 to 3 seconds". Belly: "turns its elbows out and pushes them forward; simply bend over and take hold of the belly with the palms". Floor: "hands are in the area of the blow but do not touch". Head's cover: "as if doing sit-ups; bring the elbows as close together as possible". Nape: "on the way the hand catches the head: crooked".
- **Guard:** "as if it reaches out its hand to greet"; wanted: at about 50 cm the hands "at the ready" near the chest, near the fist the forearms before the face, palms "like a loose unclenched fist" [«разжатого расслабленного кулака»].
- **Pain:** after a hard fall or knock "take hold of the face with the hands, show pain" [«показать боль»]; "look at who pushed it", not down.
- **Pauses:** "between 'fell' and 'began to get up' there is a pause: it should show that it hurts, or get up without that pause".
- **General:** "no need to trust blindly the values derived and written down earlier" [«Не нужно слепо доверять»].

## 6. Criteria C1..C51

"Today" is `docs/natural-body.md`'s figure (mostly 25 to 30 November) unless "now": then `docs/PRD.md`, Status. A criterion bounds a part and never passes it (104); C25's 439 N·m bounds every part.

| id | Measures | Human figure | Today | Owner's eye |
| --- | --- | --- | --- | --- |
| C1 | World's force on an upright body | none | 0.0062 of weight standing; stagger hold to 150 N·m | not seen; hold stays (237) |
| C2 | Assist share getting up | none | led get-up 1.16 of weight | not seen; put off |
| C3 | Ankle stiffness over m·g·h | 0.64 to 0.91 | 2.5 | soft trial not judged |
| C4 | Wrist, neck stiffness | wrist 3 to 4 (19 stiffened), neck 24 N·m/rad | 40 and 40 | as C3 |
| C5 | Torque caps | published peaks | ankle 250 for 112, elbow 80 for 51, wrist 80 for 25 | no word |
| C6 | Relaxed over braced give | 5 to 20 times | no tone | not judged |
| C7 | Frames at a muscle's cap | none | 1.6% at most | no word |
| C8 | Mechanics first | trunk 106 ms, head 142 ms | same frame | "almost" |
| C9 | `first_target_change_s` | 0.07 to 0.11 s | 0.011 s | as C8 |
| C10 | `step_lift_s`, `step_land_s` | 0.24 to 0.33 s; 0.44 to 0.58 s | chosen step lifts at 0.11 s | "at once is better" |
| C11 | Seen blow: brace lead | 65 to 145 ms | no brace | no word |
| C12 | `control.perception.false_alarms` | none | 127 of 341 on recordings | no word |
| C13 | Gaze error | none | session-only | no word |
| C14 | Hand ahead first | 98% | now 100% by hand, 71% by blows | wants both hands, turned |
| C15 | Head struck | 11% | now none (30% and 25%) | no word |
| C16 | Head's speed at the floor | 1.7 soft, 3.2 hard m/s | now 0.15 and 0.36 m/s | no word |
| C17 | Rest, muscles' energy in a fall | none (bounds 3 s, 40 J) | 1.3 to 2.2 s, 5.6 to 25.5 J (25 Nov) | no word |
| C18 | Longest stillness lying | 12 to 20 breaths a minute | breath on | "motionless" before |
| C19 | Pose held; attempts given up | none (limits 1.0 s, 10%) | met at R2's gate | get-ups "good" |
| C20 | Stand's falls ending standing | none | 149 of 150, 142 first | as C19 |
| C21 | Median time to standing | 2.6 to 4.2 s | now 6.4 s | asked slower (196) |
| C22 | Sway | 9.2 ± 1.6 mm/s, 4.0 ± 1.3 mm | 12.9 mm/s, 4.8 mm | "natural as it is" |
| C23 | Same push, three seeds: paths differ | a quarter rise the same way | identical | put off; needed (147) |
| C24 | Outcome tables on three seeds | none | pass, no variation | put off |
| C25 | `command_jump_max_nm` | none | now 388 | jerks |
| C26 | Hit, push, hold in every phase | none | scenarios per phase | head unmoved rising |
| C27 | `rise_trunk_deg`, `rise_feet_cm` | none | 22 degrees, 28 cm | "missile" before R1 |
| C28 | `arm_lead_s` | not found | 0.117 s | not reviewed |
| C29 | Pulled along | lift 0.31 to 0.32 s | falls (known failure) | not reviewed |
| C30 | Sweep table | not found | 6 of 32 fell; rule at 5 m/s | "dance of the legs" |
| C31 | Two hands lift the chest | not found | 600 N of 785, worked out | not shown |
| C32 | Throw's direction | none | not measured | not shown |
| C33 | Stays down near the player | 213 to 231 ms | met | no word |
| C34 | Covers: gap, time | not found | met on the floor | "hands must hold the body" |
| C35 | Struggles | not found | on; 9 of 18 free | not reviewed |
| C36 | Both forearms before a near hand | defensive space 20 to 40 cm | graded guard, session-only | see C50 |
| C37 | Hand at a struck face (10 to 35 N·s) | not found | on (89), by C41's palm | wrong hand before L3 |
| C38 | Groin, plexus: doubles over (40 N·s) or curls (100) | not found | on (90, 91) | elbows out before L3 |
| C39 | Commands | 213 to 231 ms | answer at 0.30 s | no word |
| C40 | Seated body | impact 18% slower | no seated body | not shown |
| C41 | Palm on the struck place, blow's-side hand, 2 to 3 s | owner | gap 0.0 to 0.7 cm, on (170) | "natural" |
| C42 | Palms on belly, elbows by the body | owner | 3.1 to 5.8 cm from trunk | "noticeably better" |
| C43 | Floor covers; elbows together | owner | on (165, 170); figure unsure | "sit-ups" before |
| C44 | Face held after a knockdown | owner | on (170) | asked for |
| C45 | Push matrix, decision 96 | step from 0.45 to 0.65 m/s | 160 of 160 | "yes" |
| C46 | Stays where it stepped, feet gathered | owner | 26 cm back at 30 N·s | "yes"; side sweep open |
| C47 | Struck part's travel over standing | "as when it stands" | lying 0.63 to 0.82; rising head 8 to 9 cm (standing 18) | wanted |
| C48 | Both hands, turned | 98% | to a side the second hand late | L5 taken (183) |
| C49 | Get-up's first second | owner | hand 38 to 47 m/s² for 78 to 93 | "the jerk is gone"; rolls slowed |
| C50 | Guard reads as a guard | 20 to 40 cm | graded by the fist's distance, session-only | yes to 215's films |
| C51 | Lying body breathes | 12 to 20 a minute | slumped still 2.0 s for 6.9 | "looks natural" |

Figure passed, look wrong: covers within 10 cm (wrong hand, elbows out), R3's catch, the head unmoved in a get-up. Figure failed, look accepted: the sway, the lying pose, falls backward, the knockdown.

## 7. Pitfalls most relevant to changing body behaviour

Beside the entries at the end of `CLAUDE.md`.

**Solver**
- Keep `pose_velocity_share` 0: damped against a target's speed, a target jump is a blow (600 J). Only `balance.swing_pose_velocity_share` follows.
- `FQuat::Slerp` between two moving turns flips at 180 degrees: use `FSandboxAnimInstanceProxy::FBlendWay`.
- `AddTorqueInRadians` is no muscle torque (1.6 to 1.7 times over): turn the drive's target by torque over stiffness.

**Measuring, runs and tests**
- `Sandbox.Tune` takes all values or none: one out of range and the run goes on untuned, said only in the log.
- Running processes reload `Config/Tuning` every 30 frames: edit it with no engine process running.
- Suite failures under a setting do not measure a behaviour: use the stand, the matrix and the tables on three seeds. Eight knockdowns are no measure: `knockdowns.ps1 -Directions 24 -Impulses "160,240"`.
- In a two-half film strike with `impulse`: a hand's blow differs between the halves (71.7 against 69.4 N·s).
- A scenario that tunes itself by `console` films another body than the files': read its events.
- A criterion can be met by the wrong motion ("a hand before the trunk" 100%, the head struck): film it.

**Muscles, poses and the standing body**
- A placed arm's elbow turns over 160 to 178 degrees in a frame when the hand or its blend path nears the shoulder or the pole lies along the arm: pole across the shoulder-target line, `FSandboxLimbTarget::bJointBlend`; read `control.pose.target_step_max_deg` and C25 run by run over the whole suite.
- A limb let go at a world point jumps 129 to 150 degrees: let go from the last target, pole kept.
- Limb settings (`SetLimbBend`, `SetLimbRanges`) outlive their user: `USandboxAnimInstance::ClearLimbSettings`.
- Anything added to the target pose fades by its own clock, not with a state.
- Whatever waits before a foot lifts yields to a needed step in the same tick (else 2 s on one foot, a fall).
- A raised arm changes step counts (a hand to the face: 4 steps to 7): measure C45 and C46 again.
- Anything that changes the standing stance moves every table.

**Falls and the get-up**
- A scenario that begins with a fall depends on where it lands: ask the stand on three seeds (`-PressN`, `-HoldHands` too).
- A body laid by `body.laid_deg` is Falling at its first tick: run new fall behaviours on `getup_laid_*` and `getup_roll_*`.
- Every change to the get-up's pauses has cost first attempts: judge on 150 falls, by clip.
- Stiffer catching arms gain energy before they touch: `energy.max_gain_t`, `fall.catch_max_torque_scale`.
- A new user of a limb is run on every other user's scenarios (`protect_hit_rising_*`).
- A breach of authority shows in `control.authority` by state.
- A clip's name is not its content: probe its pelvis and feet.

**Hands, the grab and blows**
- A scripted `impulse` acts at the centre of mass (the chest's at the solar plexus). A scripted hand goes to a world point and slides off a moving body: read `effectors.list.<hand>.touched_impulse_ns`.
- The body counts 63 N·s of a punch's 112 as a hit: set thresholds from its own figure. A grip that closes is summed as a hit.

## 8. Scenario file format cheat-sheet

`Scenarios/<name>.json`; `name` equals the file name. Checked against `Source/SandboxScenario/Private/ScenarioSpec.cpp`.

**Top level:** `name`, `duration_s` (required); `seed` (whole number; 0, the default, draws nothing); `tier` (`"smoke"`); `known_failure`, `known_failure_checks`; `map` (`/Game/Generated/Maps/TestRoom`, `GetUpRoom`, `MovableRoom`; none: a bare floor); `fixed_fps` (90); `checkpoint_interval_s` (0.5; a frame's for a full `trace.json`); `settle_s` (2); `end_when_standing_s`; `camera` `{"location_cm","look_at_cm","fov_deg"}`; `props` `[{"name","size_cm","mass_kg","location_cm","rotation_deg","handle_cm"}]` (or `"boxes":[{"center_cm","size_cm"}]`); `recording`, `recording_start_s`; `comment` (ignored). No tuning field: `-Tune` or a `console` event.

**`body`:** `mesh` (required), `physics_asset`, `attached_meshes`, `attached_grooms` (copy from `stand_npc.json`; without them no face, hair or clothes); `control` `"passive"` (default) or `"active"`; `location_cm` (the feet; z 0 for an active body), `rotation_deg` `[pitch,yaw,roll]`; `get_up` (false); `perception` (false); `simulate` (true); `laid_deg` (0 back, 90 right side, 180 front, -90 left side), `laid_height_cm`; `face_controls`, `face_probe`.

**Events** (`"t"` in seconds, `"type"`):
- `impulse`: `body`, `impulse_ns`, `direction`, optional `duration_s` (a push). `{"t":3,"type":"impulse","body":"spine_04","impulse_ns":60,"duration_s":0.1,"direction":[0,-1,0]}`
- `effector`: `effector` (`hand_left`, `hand_right`, `foot_left`, `foot_right`, `body`), `path` of keys `t`, `location_cm`, `rotation_deg`, `grip` (1 fist, 0 open); optional `at_bone`, `follow_bone_s`. `{"t":3,"type":"effector","effector":"hand_right","path":[{"t":0,"location_cm":[0,70,128]},{"t":0.25,"location_cm":[0,8,128]}]}`
- `viewer` (the player's head): `path`, optional `at_bone`. `{"t":2,"type":"viewer","path":[{"t":0,"location_cm":[0,300,165]},{"t":2,"location_cm":[0,100,165]}]}`
- `clip_pose`: `clip`, `time_s`; optional `rate`, `lead` (0 to 1), `then` `{"clip","leave_s","from_s"}`, `release_at_end`; `{"release":true}` lets go. `{"t":3,"type":"clip_pose","clip":"/Game/Characters/UEFN_Mannequin/Animations/Walk/M_Relaxed_Walk_Start_F_Lfoot","time_s":0,"rate":1,"lead":1,"release_at_end":true}`
- `pin`: `{"t":0,"type":"pin","body":"pelvis","lock_rotation":true}` (also `follow_clip`, `raise_cm`).
- `step`: `{"t":3,"type":"step","body":"foot_l","offset_cm":[0,-25,0]}`
- `foot_target`, `hand_target`: `{"t":3,"type":"foot_target","body":"foot_l","offset_cm":[0,10,12],"weight":1}`
- `tone`: `{"t":3,"type":"tone","level":"braced","duration_s":2}` (`limp`, `relaxed`, `ready`, `braced`).
- `console`: `{"t":0,"type":"console","command":"Sandbox.Tune perception.gaze=1"}`; also `Sandbox.Command get_up|stop|give_hand`, `Sandbox.Face <name> [seconds]`.
- `edit_tuning_file`: `{"t":4,"type":"edit_tuning_file","values":{"muscles.legs.stiffness_nm_per_rad":0}}`
- `prop_move`: `{"t":3,"type":"prop_move","prop":"plate","velocity_mps":[0.3,0,0],"duration_s":8,"ramp_s":1}`
- No grab event: a hand grabs when its `grip` closes within reach of a body.

**`expect`** (what is omitted is unchecked): `measures` (any `metrics.json` path with `min`, `max` or `equals`: `{"control.pose.command_jump_max_nm":{"max":439}}`); `fell`, `min_fall_time_s`, `end_state`, `state_sequence` (`"standing>flinch>standing"`), `max_flinches`; `rest_within_s`, `max_rest_after_fall_s`, `max_energy_gain_j`; `max_joint_stretch_cm`, `max_joint_limit_violation_deg`, `max_joint_speed_rads`; `max_pelvis_drift_cm`, `min_pelvis_drift_cm`, `min_head_height_cm`, `max_settled_speed_mps`, `max_assist_force_share_mean`; `max_pose_error_mean_deg`; `max_body_penetration_cm`, `max_self_penetration_cm`; `min_steps`, `max_steps`, `min_recovery_steps`, `max_recovery_steps`, `min_follow_steps`, `max_feet_apart_error_cm`, `max_feet_fore_aft_cm`, `max_support_knee_deg`; exact counts `hit_events`, `grab_events`, `double_overs`, `knockdowns`, `tuning_changes`, `effector_strikes`, `effector_grabs`; `min_effector_impulse_ns`, `max_effector_force_n`, `min_felt_impulse_ns`; `min_prop_travel_cm`; `min_get_ups`, `max_get_ups`, `min_get_up_attempts`, `max_get_up_attempts`. (The README lists more of the same families.)

**Outputs:** `Saved\Scenarios\<name>\`: `metrics.json` (`pass`, `checks`, `metrics`, `control`, `energy`, `hashes`), `trace.json`, `series.csv` (every frame), `hands.csv`, `run.log`. `control.events` lists `hit`, `state`, `double_over`, `grab`, `release`.

**Gotchas:** an unknown event `type` or `expect` name is a parse error; any other misspelt key is ignored in silence. The unrotated body faces +y, its left is +x: a blow into the chest is `[0,-1,0]`. Targets are physics bodies (`pelvis`, `spine_02`, `spine_04`, `head`, `upperarm_l`, `lowerarm_l`, `hand_l`, `thigh_l`, `calf_l`, `foot_l`; `_r`). An event that cannot act fails the run. Without `"get_up": true` a fallen body stays down. `"perception": true` alone changes nothing (`perception.gaze`, `anticipate`, `guard` are 0). `clip_pose` without a lead switches balance off: pin the body. An effector path is the target's way, not the hand's; with `at_bone` the keys after the first are offsets from that body's centre of mass, read once as the event begins (`follow_bone_s`: read again every frame for that long). Events for an active body (`clip_pose`, `foot_target`, `hand_target`, `tone`, `edit_tuning_file`) fail a passive one.

```json
{ "name": "hit_chest_example", "duration_s": 10.0, "seed": 1,
  "body": { "mesh": "/Game/MetaHumans/SandboxNPC70W/Body/SKM_SandboxNPC70W_BodyMesh.SKM_SandboxNPC70W_BodyMesh",
            "physics_asset": "/Game/Generated/Physics/PA_SandboxNPC.PA_SandboxNPC",
            "location_cm": [0, 0, 0], "control": "active", "get_up": true },
  "events": [ { "t": 3.0, "type": "impulse", "body": "spine_04", "impulse_ns": 200, "direction": [0, -1, 0] } ],
  "expect": { "fell": true, "max_joint_stretch_cm": 2.0 } }
```

## 9. Tools cheat-sheet for filming

**`Tools\film.ps1`** (a sheet of pictures; expectations dropped): `-Name <scenario>` or `"a,b"` (several, each tagged by its name), `-File <path.json>`, `-Tag`, `-Films <list.json>`; `-Times "3.0,3.1,..."` or `-Around 3.0 -Span 0.6 -Every 0.033` (the strip starts 0.1 s before `-Around`: its start, not its middle; a frame is 1/90 s); `-Video`, `-VideoFps`; `-Camera side|front|back|quarter` or `"x,y,z;x,y,z"` (location; look-at, cm) with an optional `;fov`; `-Events <file.json>` (replaces the scenario's events); `-Duration`; `-Tune "name=value,..."`; `-TuningDir`; `-Overlay all`; `-CropW 0.6 -Cols 6 -TileH 400`; `-Labels`; `-Parallel`. Cameras: side `420,0,105`, front `0,420,105`, back `0,-420,105`, quarter `300,300,120`, each looking at `0,0,95`. A lying body wants a camera about 3 m away aimed at the floor.

`-Films`: a JSON array; each object takes any of `name`, `file`, `tag`, `times`, `around`, `span`, `every`, `camera`, `events`, `duration`, `tune`, `tuning_dir`, `labels`, `video`, `video_fps`, `crop_w`, `cols`, `tile_h`; what it leaves out is the call's value.

```json
[ { "name": "hit_chest_200_falls", "tag": "a10_fall_before", "around": 3.0, "span": 3.0, "video": true },
  { "name": "hit_chest_200_falls", "tag": "a10_fall_after", "around": 3.0, "span": 3.0, "video": true,
    "tune": "fall.turn_side_fall=0", "camera": "quarter" } ]
```

Output: `Saved\Films\<tag>\sheet.png`, `shot_<t>.png`, `film.mp4` with `-Video`, the scenario copy `<tag>.json` and the run's results. Prints the run's verdict and `FILM OK`. Up to four rendered processes; never loop over calls.

**`Tools\film-pair.ps1`** (two halves, same camera and times): `-Name` or `-File`, `-Tag` (default `<scenario>_pair`; letters, digits, `_`, `-`, `.`), `-Around 3.0 -Span 3.0 -Every 0.033`, `-Camera`, `-TuneA`, `-TuneB`, `-TuningDirA`, `-TuningDirB`, `-LabelA`, `-LabelB` (burnt into each half; a colon, quote, backslash or percent becomes a space), `-Overlay`, `-Duration`. Needs ffmpeg. Drops `end_when_standing_s`. Output: `Saved\Films\<tag>\pair.mp4`, each side in `<tag>_a` and `<tag>_b`; prints `FILM PAIR OK`. An untagged pair of the same scenario writes over the last.

**Seeds:** the scenario's top-level `"seed"`; it feeds the struggle's chance and the face's blinks, and with 0 nothing is drawn and every choice takes its fixed answer. Neither film tool has a seed parameter: put it in the file (`-File` a copy). The stand's `-Seed` becomes every trial's `"seed"`. A film that compares set moments of the face gives `face.blink=0` by `-Tune`.

**Before and after a code change:** a pair needs both behaviours in one build: put the fix behind a named switch and film `-TuneA "x=0" -TuneB "x=1"`, or film the before under its own `-Tag` before building.
