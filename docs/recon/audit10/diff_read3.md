# Audit 10, third independent reading of the night's diff (fixes 22 to 24 and the repairs)

Read: `git diff be70ede..HEAD -- Source Config/Tuning/body.json Scenarios` (commits be074c8, 40e0bc4, 3ef2603, 2ee3004), and
around each hunk the functions it is in and what they call: `UpdateStep`, `UpdateRegroup`, `RequestRegroupStep`, `RequestStep`,
`UpdateTone`, `TrunkForward`, `HeadOffTargetDeg`, `StartPalm`, `UpdatePalm`, `ReleasePalm`, `UpdatePalmLetting`, `UpdateHurtLeg`,
`UpdateHurtTrunk`, `UpdateBellyHold`, `UpdateAnticipation`'s guard, `PlaceFoot`, `ReleaseFoot`, `ReleaseClipPose`, the animation
instance's `PlaceLimbs` and `SetLimbEndAim`, `FSandboxChance`, the tuning's visitor and `Validate`, the runner's bounds on
measures. The code only; no account of the changes was read first. Nothing was built or run: every finding is from reading, and
each says how sure it is. Line numbers are HEAD's (2ee3004); the controller is
`Source/SandboxBody/Private/SandboxBodyController.cpp` unless a file is named.

## Findings

### Certain

1. **The hand to a hurt thigh can begin while the body is doubled over, and is taken off in the next tick with its one try
   spent.** Lines 14265 (held: needs `ElapsedS >= DoubledUntilS`, new in this diff) and 14274 to 14275 (begin: no such
   condition; `UpdateHurtTrunk`'s begin has it, line 14368).
   What is wrong: the two halves of `UpdateHurtLeg` disagree. The begin is kept off a doubled body only by `bBellyHoldOn`, and a
   doubling has no belly hold when the guard is up (`GuardSide >= 0` at the blow, line 10915, or raised later, which makes
   `UpdateBellyHold` drop it, line 14577). Then the begin runs: `bHurtLegPalmTried = true`, `StartPalm`, `UpdatePalm`,
   `HurtLegPalmSide = Side`, `++BehaviourView.HurtLegPalms`, the log line "lays its hand"; one tick later the held branch fails on
   the new condition and `ReleasePalm` lets the arm go. The try is spent, so no hand goes to the thigh after the doubling either
   (without the guard the begin only waits, and the hand comes once the doubling ends).
   Shows in: a session with `-Perception`: the guard raised with one arm, a blow of `reactions.double_over_ns` or more into the
   belly, a kick of `life.hurt_leg_from_ns` or more on the other side's thigh within the 2 s of the doubling (either order). The
   metric counts a palm that was never laid.
   Repair: add `|| ElapsedS < DoubledUntilS` to the early return at lines 14274 to 14275 (before the try is marked), as line 14368.

### Likely

2. **`ReleaseFoot` clears the knee's bend-from-pose flag at the moment of release, also when the placement's weight is still
   under 1: the knee's plane then switches in one frame.** Line 8740; the flag is read at
   `Source/SandboxBody/Private/SandboxAnimInstance.cpp:141` and used at `:259` (`bBendFromPose && Weight < 1`: the bend is the
   pose's own mixed with the pole's by the weight). A leg is solved for the whole bend at every weight (only the effector is
   blended by the weight, `:231`), which is why the flag was made.
   What is wrong: the flag is set by `ReleaseClipPose` (a lead's end and every drop of a lead for a hit) for placements that ease
   in over `balance.anchor_follow_s`, 0.5 s. A fall inside that half second (`ReleaseFootTargets`, line 8453) releases the foot
   at a weight w under 1. In the tick before, the bend was (1 - w) of the pose's own and w of the pole's; from the release on it
   is the pole's whole, for the 0.15 s of `poses.fall_blend_s`, then the limb is gone and the pose's own knee is back. Released
   at w = 1 nothing jumps (the mix is the pole's there), which is the case the repair had in mind.
   Shows in: a hit during a led walk that drops the lead and fells the body within 0.5 s (the struck walk with a hard blow): the
   thigh's twist target jumps as the fall begins, by up to the angle between the clip pose's knee plane and the pole's. The size
   was not measured; decision 15's bound on the command jump (C25) is the figure it would move.
   Repair: do not clear in `ReleaseFoot`; clear where a target is given that must not have the flag (the get-up's table step at
   line 4444 and the scenario's foot target, beside `PlaceFoot`, which already sets or clears it), or let the animation instance
   drop the end from `BendFromPose` when the limb's weight has reached 0.

### Possible

3. **The neck reflex's gate has no hold, and the tone rises eight times faster than it falls.** Lines 12460 to 12467. The gate
   is the chest's speed forward over `life.neck_reflex_forward_mps` in this tick. A body shoved from behind that takes steps
   before it falls has a chest that slows at each landing; three or four ticks under 1 m/s with the head off its target bring
   the reflex's stiffness (9 times) most of the way in (`tone.rise_s` 0.05 s), and it leaves over `tone.fall_s` 0.4 s. That is
   the "0.1 s of a stiff neck before the fall" of the comment at line 12478 again, for a fall that comes after a step and not at
   once. The new scenario falls in 0.4 s without a step and does not reach it. Repair, if a film shows it: keep the time the gate
   was last true and hold the reflex off for a time after it (as `LastHeadHitS` with `life.neck_reflex_after_head_hit_s`).
4. **The gate is one direction of a cause that has none.** The comment names the cause as a head tied to a trunk that goes
   down. Forward is gated; a body felled to a side or backward by the same two fists keeps the reflex. Whether those heads
   strike was not in the diff: the knockdowns by hand from the other seven directions are the measurement that says.
5. **`TrunkForward` turns round for a trunk bent past the horizontal.** Line 5121: hips cross (neck minus pelvis). With the neck
   lower than the pelvis the horizontal part points backward, so a body folded that far and tipping forward reads as going
   backward and keeps the reflex. `IsUpright` is the state only (Standing, Flinch, Stagger), so such a body can be "upright".
   Rare: a deep doubling or a bow under a hand. (At exactly horizontal the 2D normal is zero and the gate is off: safe.)
6. **`life.regroup_shift_min_s` is not held against `balance.regroup_shift_max_s`.** `SandboxBodyTuning.cpp:1485` allows 0 to 2;
   the largest wait is tuned separately (2 in the files, range to 10). With the least above the largest no regrouping step that
   is no follow is ever made: line 9850 keeps `bOver` false until the give-up at line 9873, which also sets `RegroupLeft = 0`,
   and the log says the weight did not come over. A sweep that lowers the largest wait would read as "the body never regroups".
   Repair: one cross-check in `Validate` (least no more than largest), as for other pairs.
7. **The least shift reaches every quiet regrouping step, not only the one after a hand let go.** `UpdateRegroup` (line 9454) is
   the only asker with `bFollow` false, but it asks in three situations: after `balance.regroup_wait_s`, soon after a lead's drop
   (`balance.clip_lead_drop_regroup_wait_s`) and soon after a balance step (`life.regroup_soon`). In each, a step whose margin
   was met in the first tick and is not met 0.1 s later (the pelvis has gone on meanwhile) now waits in Stagger up to 2 s and
   may give up with `RegroupLeft = 0`: the feet stay apart. No defect by reading; each of the three was judged by its own
   films and scenarios, and those are what this change is to be measured on.
8. **The chest's hand is taken off by the body's own regrouping step.** Line 14346 (`State == Standing`, was "not Stagger":
   the same for this case). `RequestStep` enters Stagger for a regrouping step (line 9327), and `life.regroup_soon_wait_s` is
   0.1 s: a chest blow that made the body step has the hand begin in the first standing tick after `life.hurt_trunk_delay_s`,
   and the feet's regrouping a tenth of a second later lets it go, the one try spent. Not from this diff, but on its line, and
   more likely since the regrouping step now holds Stagger for at least 0.1 s more. A film of a chest blow of 40 N*s says.
9. **The new scenario's bound on the head's speed fails if the head never touches.** `Scenarios/life_felled_from_behind.json`:
   `control.fall.head_impact_speed_mps` is null without a head touch (`Source/SandboxScenario/Private/NaturalMeasures.cpp:867`)
   and a `max` bound wants a number (`ScenarioRunnerSubsystem.cpp:4522`), so a later change that keeps the head off the floor,
   a better fall, would fail the scenario. `control.fall.head_struck` false already says what is meant. The same bound is in
   `Scenarios/fall_catch_forward.json`. Repair: drop the speed's bound, or keep it knowing it also demands a touch.

## Checked and found fine

- **Units and frames of the gate** (line 12465): `GetUnrealWorldVelocity` is the body's linear velocity in the world, cm/s; the
  value in m/s is scaled by 100; the dot with a zero vector (bodies missing, or the trunk level) is 0 and leaves the reflex as
  before. `TrunkForward`'s sign: for a mesh facing +y the hips' line is -x and the trunk's +z, their cross +y.
- **The gate's reach:** a led walk has no reflex already (`IsPosedFromOutside`); falling, lying and rising bodies are excluded
  by `bOnFeet`; the gate is computed once a tick (the neck's group only) and reads only.
- **The tilt's arithmetic** (lines 13630 to 13637): `Along` and `Out` are unit and square to each other at that point, the two
  aimed directions stay unit and square, the fingers go into the surface and the palm turns with them (a rigid turn about the
  axis across the hand); the same for the left and the right hand (world vectors, mapped by each hand's own local axes).
- **`TiltDeg`'s life:** `StartPalm` makes the hold anew (`Hold = FPalmHold()`, 0 by the header), both callers set it after
  `StartPalm` and before the first `UpdatePalm`, on the side they started (lines 14317 to 14318, 14413 to 14414); it is kept
  while the palm is let go (`UpdatePalmLetting` calls `UpdatePalm` on the same hold) and gone with the hold.
- **`Hold.AlongWorld` and `Hold.PalmWorld`**, which now hold the tilted directions, have one reader, line 14110, which passes
  them with a share of 0 (`SetLimbEndAim` then switches the aim off; the directions are not used). The face's, the belly's, the
  knockdown's, the cover's and the held place's palms have a tilt of 0 and are given the same two vectors as before, bit for
  bit. The wrist's target, the servo and the gap's measure use the untilted `Along` and `Out`, as before.
- **Which pending plans reach line 9850:** only a plan with `bRegroup` (the branch), and with `bFollow` false only the one
  `UpdateRegroup` asks; a chosen step is handled above, an asked step skips the branch. A needed step still takes the plan's
  place during the wait (line 9857, `balance.regroup_always` 1). `Pending.ElapsedS` is counted before the test and starts at 0
  for every plan; the tolerance makes 0.1 s nine ticks. `balance.step_shift_max_s` is not reached by a regrouping step.
- **The guard's new exclusions** (line 12926): the three sides are -1 or a side, the comparison is safe, and the begin of each
  hurt hand already refuses a guarding arm.
- **`DoubledUntilS`** is -1 in the header, so the new conditions are true for a body never doubled; a controller is a new
  object for every character (`Start` refuses a second start), so nothing of a former take is left.
- **The chance's new stream:** added last before `Count`; the arrays are sized by `Count`; a stream's seed mixes the purpose's
  index, so no other stream moved; without a seed the draw is the fixed sequence by `HurtTrunkDraws` (0 in the header).
- **The tuning rule:** the three names are in `VisitValues`, in `Config/Tuning/body.json`, in `Config/Tuning/README.md` and in
  `Validate`'s ranges; the members are 0 in the header as every tuning member is, with no value of their own in C++. No new
  bare constant: the only numbers in the new lines are the unit's 100 and the switches' 0.
- **Determinism:** no wall-clock time; `BendFromPose` is a set that is only asked `Contains`; no new container is iterated to
  decide anything; no member without an initial value.
- **The scenario's shape:** its three measures are written by `FNaturalMeasures` under `control.fall` and are bounded the same
  way in other scenarios; `equals` with a boolean is read by the spec; the fists start 70 cm behind a body that faces +y and
  go 320 cm in 0.8 s, 4 m/s, at the chest's height, and come back above 158 cm, over the lying body.
