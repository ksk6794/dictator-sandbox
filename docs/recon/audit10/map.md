# Audit 10: the behaviour map

Made by `make_map.py` from the 80 films of `films_before.json` and the readers' grade tables (`read_before_<group>.md`, and
`read_after_<group>.md` once the films were made and read again at the end of the night). A row a film; the cell is the state
the stimulus arrives in and the stimulus. Grades: 5 taken for a filmed person, 3 believable in passing, 1 plainly a doll; "-" a
film that could not be graded (black, or out of the picture). The readers saw the pictures and `human.md`, not the code.

## By group

| State | films | graded before | mean before | graded after | mean after | fixes that reach it |
| --- | --- | --- | --- | --- | --- | --- |
| standing | 18 | 18 | 2.58 | 0 | - | 1 (the stir), 3 (idle), 4 (command), 5 (variation) |
| standing, then a stagger | 15 | 15 | 2.40 | 0 | - | 1, 5 |
| standing, pushed or held | 9 | 9 | 2.56 | 0 | - | 1, 4 (hold), 5 |
| standing, then a fall | 12 | 10 | 2.70 | 0 | - | 1, 7 (rest pose) |
| lying | 8 | 8 | 2.75 | 0 | - | 6 (cover), 7 (rest pose) |
| getting up | 11 | 11 | 2.55 | 0 | - | 1 (after the rise), 7 |
| led by a clip | 7 | 5 | 2.40 | 0 | - | 1 |
| all | 80 | 76 | 2.56 | 0 | - | |

## By film

| State | Stimulus | Film | Before | After | The reader before | The reader after |
| --- | --- | --- | --- | --- | --- | --- |
| standing | a blow | `hit_chest_10_stands` | 3 | - | The trunk gives and returns as a body does, the hips stay; no start, no look |  |
| standing | a blow | `hit_forearm_20` | 2 | - | The arm is thrown out as a stick and stops dead at the side; nobody looks at it |  |
| standing | a blow | `hit_head_30_stands` | 3 | - | Side bend, the far arm thrown out, a small step, the hand to the struck side are alive; the ear on the shoulder, the stiff salute and the clean reset are not |  |
| standing | a blow | `hit_head_back_25` | 2 | - | The forward lean reads; the chin on the chest, the arm thrown over the top of the head and a man who never looks behind him do not |  |
| standing | a blow | `hit_head_front_25` | 3 | - | The step back on bent knees and the hand to the face are right; the face to the ceiling, the dead arms in the whip and the frozen hand over the eyes are not |  |
| standing | a blow | `hit_shin_30` | 2 | - | A foot is slid back and later put back; the man above it does not notice |  |
| standing | a blow | `react_two_hits` | 3 | - | A believable step back and a regrouping step; hanging arms, no hand to the chest, no look |  |
| standing | a blow | `same_blow_twice` | 2 | - | Each reaction alone is a 3; side by side they are one motion played twice |  |
| standing | a blow | `strike_punch_head` | 3 | - | Sits down into the fall onto a hand, keeps the head off the floor, covers the head: right; falls in the frame of the blow and lies in held poses with whips between |  |
| standing | a blow | `strike_punch_shoulder` | 2 | - | A punch is met with a 3 cm shift and nothing else; the fist beside the shoulder is ignored |  |
| standing | a blow | `strike_slap_head` | 3 | - | The head goes and comes back in a person's time and then turns to the hand: the best look of the group; no hand to the cheek, no wariness of the hand that stays |  |
| standing | a blow | `three_blows` | 2 | - | The first two reactions pass; the third blow lands on a body busy saluting, and one second later nothing has happened |  |
| standing | a command | `command_standing` | 1 | - | Told three things, the body does not so much as turn its head |  |
| standing | a hold, a press | `palm_belly_holds` | 4 | - | Folds at once, both hands to the belly, steps back, stays bent 2 s: nearly a filmed man; the step is too prompt and the end is the neutral pose again |  |
| standing | a viewer near | `viewer_with_gaze` | 3 | - | The head follows what it sees, up and down, alive; under the neck the body is a post |  |
| standing | none | `guard_graded_approach` | 3.5 | - | Hands that rise between the fist and the face with soft half-open fingers and come down when it leaves; in three steps, mirror-like, on a trunk that does not lean or step away |  |
| standing | none | `measure_stand` | 2 | - | It breathes and sways a little; over 30 s the feet, the hips and the fingers never move and the sway is one 7.6 s loop |  |
| standing | none | `stand_dense` | 3 | - | For 4 s a quiet man standing, breath and 1 cm of sway visible; the pose is a mirror, hands held the same on both sides |  |
| standing, then a stagger | a blow | `hit_back_80` | 2 | - | The same motion as the film above |  |
| standing, then a stagger | a blow | `hit_diag_50` | 2 | - | A look and open hands at 4.6 to 5.2; a plank lean with the head thrown back, a late second stagger |  |
| standing, then a stagger | a blow | `legs_back_40_steps` | 3 | - | The nod and the short step forward read as a person; hanging arms, no look back, nothing after |  |
| standing, then a stagger | a blow | `legs_chest_30_steps` | 3 | - | A small believable step back and a second one; the arms never leave the standing pose and from 4.2 on it is a mannequin |  |
| standing, then a stagger | a blow | `legs_chest_side_30_steps` | 3 | - | The near arm lifts, the head tilts, the mouth opens, a side step and a regroup, a look toward the blow at 4.2 to 5.2; the arm is held rigid and the end is the standing pose |  |
| standing, then a stagger | a blow | `legs_phase_step_hit` | 3 | - | Modest and believable in passing, the head turns to the second blow; mirror arms, one arm that rises late and stays |  |
| standing, then a stagger | a blow | `push_chest_80_steps` | 2 | - | The first two strides (heel first, a walking step at 3.55 to 3.7) are good; the foot leaves at once, the arms hang behind, the lunge is frozen |  |
| standing, then a stagger | a blow | `push_thigh_200_stumbles` | 1 | - | A doll: an arm above the shoulder, a cross of arms, the face to the ceiling for over a second |  |
| standing, then a stagger | a blow | `stagger_rest_off_support` | 2 | - | Cross steps, the head turning to the blow with an open mouth; scarecrow arms for a second and a snap back to the pose |  |
| standing, then a stagger | a blow | `stagger_second_blow` | 2 | - | The second reaction is not a copy of the first and the arms differ at 3.8 to 4.0; face to the ceiling, a plank lean, no guard, no hand to the chest |  |
| standing, then a stagger | a blow | `strike_punch_belly_steps` | 3 | - | The fold, the steps back and two seconds bent are right; the feet are too quick, the forearms pass through a tray pose, the straightening is at once |  |
| standing, then a stagger | a blow | `strike_punch_torso` | 4 | - | The fold, the hands on the belly at 0.4 s, two seconds bowed with the feet shifting: a person; the hold is too still and the recovery is at once |  |
| standing, then a stagger | a kick | `legs_kick_knee_gives` | 2 | - | The crouch and the small steps at 3.75 to 4.1; the goose-step leg, no look back |  |
| standing, then a stagger | a kick | `legs_kick_shin_gathers` | 2 | - | The head bows to the leg at once; no snatch, no hop, no hand, no limp, head back at 3.75 |  |
| standing, then a stagger | a kick | `strike_kick_calf` | 2 | - | A copy of the shin film for 0.4 s, then a second stagger from a quiet stand |  |
| standing, pushed or held | a blow | `flinch_then_push` | 3 | - | Alive: the start at 3.2 (shoulders up, head ducked 1 cm, arms pulled in, hands half closed) is the best moment of the group. Not: 2.7 s of the standing pose after it, no glance at the chest |  |
| standing, pushed or held | a grab, a pull | `grab_lift_arm` | 2 | - | Alive: at 4.4 the forearm hangs from the lifted elbow. Not: for 2 s nothing but the held arm knows of the hand; the forearm frozen level; the arm drops into its pose and stops dead |  |
| standing, pushed or held | a grab, a pull | `grab_pull_along_wrist` | 2 | - | Alive: it resists, hips back against the pull. Not: legs together as a prop, a flat dive onto the floor, 3.5 s lying without a move of what can be seen |  |
| standing, pushed or held | a grab, a pull | `grab_pull_standing` | 3 | - | Alive: leans away when the grip pulls, far arm out with open fingers, a crossing step toward the pull with the feet off the floor, a real regrouping step at the end. Not: held 3.3 s without one turn of the head, the scarecrow arm with its fist, feet touching while held |  |
| standing, pushed or held | a grab, a pull | `grab_throw_standing` | 3 | - | Alive: the thrown stagger (4.5 to 4.8) is a running stumble, the rear foot 15 cm off the floor, the head late, no two pictures alike; it stands after 1.7 s with a closing step. Not: 0.9 s of two hands on the chest unanswered; a frozen lunge with the stiff arm; the pose after |  |
| standing, pushed or held | a grab, a pull | `grab_yank_arm_fast` | 2 | - | Alive: the arm straightens and the body goes with the jerk. Not: it hangs tilted 30 degrees on tiptoe and is stood up again without a step; the head lolls; it ends with the feet in a line |  |
| standing, pushed or held | a hold, a press | `effector_hold_chest` | 2 | - | Alive: fingers splay and arms swing back as balance goes (5.0 to 5.3), it recovers. Not: 1.2 s as a statue with a fist in the chest, then a limbo crouch on two bent knees; never a look or a hand to the fist |  |
| standing, pushed or held | a hold, a press | `push_hold_chest` | 3 | - | Alive: leans into the push by the right amount, comes back with one small overshoot and settles in under a second. Not: a board about the ankles, arms, head and fingers one shape in all sixteen pictures |  |
| standing, pushed or held | a hold, a press | `push_side_hold` | 3 | - | Alive: the near arm lifts, the body gives and then leans in. Not: feet and head never move under 60 N for 2 s; a statue from 5.6 on |  |
| standing, then a fall | a blow | `fall_back_300` | 2 | - | Alive: the forearms come over the face at 5 s. Not: thrown stretched out, lands on the shoulders and head with the legs over it, the legs hang in the air for 0.6 s, the arms end flung past the head |  |
| standing, then a fall | a blow | `fall_back_second_hit` | 3 | - | As hit_chest_200_falls, picture for picture; the second blow cannot be seen in it |  |
| standing, then a fall | a blow | `fall_head_120` | 2 | - | Alive: the arms fold over the face and stay. Not: the whole body tips as a plank from a blow to the head, lands on the crown of the head, the legs stay up at 45 degrees, then one pose |  |
| standing, then a fall | a blow | `fall_pelvis_side_200` | 3 | - | Alive: the best first half second of the group (the pelvis goes, the trunk and head lag, the legs come apart, the arms differ), a fall that takes a second, an arm over the head at the end. Not: the tilt over joined feet, the arm straight up, the legs a stick |  |
| standing, then a fall | a blow | `fall_phase_catch_hit` | 3 | - | Alive: he crouches into it (the knees bend at 3.3), the hands land wide with spread fingers, the head is up. Not: the second blow cannot be seen, the same course and the same lie as the plain forward fall |  |
| standing, then a fall | a blow | `hit_chest_120` | 3 | - | Alive: two steps back, the knees give, the trunk comes back over the feet in about 0.7 s. Not: the head lolls back, both forearms stuck out together, a held stride, a second lean with no cause, then at attention with no trace of the blow |  |
| standing, then a fall | a blow | `hit_chest_200_falls` | 3 | - | Alive: the knees fold and he sits into it, the head lifts to look down the body, hands on the belly. Not: a plank over the heels for 0.2 s with no step, no hand behind, the head whips onto the floor, then one pose to the end |  |
| standing, then a fall | a blow | `hit_chest_200_forward_falls` | 3 | - | Alive: the arms lag and then come forward, the hands land first, the elbows give, the head is kept up. Not: no step, a dive with straight legs, the shins held up in the air, the forehead laid down and nothing after |  |
| standing, then a fall | a blow | `hit_chest_200_side_falls` | 2 | - | Alive: the near hand reaches the floor first. Not: a plank from the blow to the floor with the legs pressed together and the arms a T, the face on the floor, both feet in the air, then a body face down that does nothing |  |
| standing, then a fall | a shove by hand | `effector_shove_knockdown_gets_up` | 3 | - | Alive: a step back under the shove, the head lifted at 4.5, the get-up in a person's order and pace (onto the side, the hip, half kneeling by 10.5). Not: the stiff arched lie from 5.0 to 6.5, the sit-up with no hand under it, one arm held out for 1.5 s |  |
| standing, then a fall | a wall | `fall_hurt_wall_side` | - | - | not graded |  |
| standing, then a fall | furniture | `room_movable_fall_gets_up` | - | - | not graded |  |
| lying | a blow | `protect_hit_lying_head` | 3 | - | The hands reach the struck head within half a second and the cover changes once; the feet hang in the air for 2.5 s, the hands then hover, the sit-up is a young man's |  |
| lying | a command | `command_get_up_still` | 3 | - | The stages are a person's (sit, turn onto a hand, half kneel, stand) in 5 s; the sit-up without hands, the wing arm, the quick straightening and the frozen stride are not |  |
| lying | a grab, a pull | `drag_lying_wrists_struggles` | 3 | - | For the 3 s that are seen: the head lifts, the mouth opens, an arm jerks, a hand closes on the glove; the legs are a mannequin's, and the rest is out of the picture |  |
| lying | a kick | `lying_back_kick_head` | 3 | - | The kick stops the get-up and brings a cover and a turn away, which is right; then the stick pose, and the roll back to the kicker's foot |  |
| lying | a kick | `lying_prone_kick_ribs` | 3 | - | The roll onto the side with a hand at the ribs and a hand on the floor is the most human answer of the group; the legs flop up at the kick and the get-up again goes by the back |  |
| lying | a kick | `palm_kick_lying_thigh` | 2 | - | The hands keep to the hurt head through the kick; the kick turns the body over as a log, it lies as a stick, and it rolls onto its back with the legs flung up to get up |  |
| lying | a viewer near | `protect_near_lying` | 2 | - | It covers when someone comes; then it is a statue with head and feet in the air for 8 s that never looks at the one it fears |  |
| lying | none | `breath_lying` | 3 | - | The landing (chin tucked, arms come down over 1.5 s) and the breath are a person's; the 8 s after it are one pose with no hand to the chest and no look |  |
| getting up | a blow | `getup_hit_light_rise` | 2 | - | A punch that leaves no trace: the same film as the undisturbed one |  |
| getting up | a blow | `getup_phase_crouch_hit` | 3 | - | The knock-down, the curled lie and the mirrored way up are the best of the group; the lie is one frozen picture and the stand ends in a stride held two seconds |  |
| getting up | a grab, a pull | `getup_drag_ankles_rise` | 2 | - | Taken by the ankles and dragged without a look or a hand; lies with its forearms up, then rises toward the hands as if nobody were there |  |
| getting up | a hold, a press | `getup_pressed` | 3 | - | Does not rise through the press and curls believably; the curl is a statue, the hands meet in the air, the stand is wide with the arms out; the second way up is welcome |  |
| getting up | a kick | `getup_kicked_rising` | 2 | - | The first cover on the heels is alive; then a limp topple with the legs in the air and two dead seconds |  |
| getting up | none | `getup_back` | 3 | - | The stages and the whole time are a man's; the hands in the air while lying, the pop from the knees and the mannequin at the end are not |  |
| getting up | none | `getup_dense` | 2 | - | At a quarter second a picture the kneel that becomes a stand without a planted foot or a hand is plain; the two small steps after are right |  |
| getting up | none | `getup_laid_back` | 3 | - | As `getup_back`, and in fact the same film |  |
| getting up | none | `getup_laid_front` | 3 | - | The hands to the head and a way up that is the chest's own are alive; shins in the air at the start, hands off the floor before a foot is under the body |  |
| getting up | none | `getup_roll_left_back` | 2 | - | A stick on its side that goes round by its back to play the one rise it knows |  |
| getting up | none | `getup_twice` | 3 | - | The two ways up differ, which is the main thing; the two lies, their waits and first moves are one (the second is half out of the picture) |  |
| led by a clip | a blow | `run_push_back` | - | - | not graded |  |
| led by a clip | a blow | `run_push_back_stumbles` | - | - | not graded |  |
| led by a clip | a blow | `step_clip_left_hit` | 3 | - | Alive: the arms answer unevenly at 4.6, the trunk leans and recovers, a real step brings the feet together at 6.6. Not alive: the feet finish their steps toward the blow, no look at the striker, the base pose for the last 1.2 s. |  |
| led by a clip | a blow | `walk_hit_chest` | 2 | - | The walk looks like a walk and stops in a step. The punch does not look like a punch, and the rest is the fixed sequence with the thrown arm that the slap film has too. |  |
| led by a clip | none | `step_clip_back_left` | 3 | - | A believable step back in passing; a squat held before it, a foot that goes forward again at the end, a forearm carried forward, and it stops in mid-stride (the film ends 1.4 s later). |  |
| led by a clip | none | `step_clip_fwd_left_left` | 2 | - | The step itself has a lifted foot and bending knees; it is made in a crouch and ends as a statue in a straddle with the arms held out for 3.6 s. |  |
| led by a clip | none | `walk_slow_slap` | 2 | - | The walk is good. A hand that slapped him stays by his ear for six seconds and he neither looks nor moves away; then the same late lunge and rock back. |  |
