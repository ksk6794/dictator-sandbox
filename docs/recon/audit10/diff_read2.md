# Audit 10, second independent reading of the night's diff (fixes 17 to 21)

Read: `git diff c77382c..HEAD -- Source Config/Tuning/body.json Config/Tuning/poses.json Scenarios`
(commits b35e14d, adaf9ad, c0b4102, c7ad765, be70ede). The code only, with the source around it for context; no account of
the changes was read first. Nothing was built or run: every finding below is from reading, and each says how sure it is.
Line numbers are those of HEAD (be70ede).

## Findings

### Certain

1. **The set `BendFromPose` is never cleared when the placement it was made for ends; it outlives the lead's end.**
   `Source/SandboxBody/Private/SandboxBodyController.cpp:8637` (the only place that sets or clears it: `PlaceFoot`, and only when
   the foot's placement begins from `EPlacement::None`); `Source/SandboxBody/Public/SandboxAnimInstance.h:235`
   (`ClearLimbSettings` forgets `Bends`, `EasedTwice`, `AnatomicHinge` and `Ranges`, not `BendFromPose`);
   `SandboxBodyController.cpp:8710` (`ReleaseFoot` does not clear it); `Source/SandboxBody/Private/SandboxAnimInstance.cpp:141`
   and `:259` (the flag is read for every leg target of that end at any weight under 1).
   What is wrong: after a lead ends (`ReleaseClipPose`, and `DropClipLead` which calls it) both feet stay in the set until the
   next `PlaceFoot` of that side that starts from `None`. Until then the flag acts on every target of that foot whose weight is
   under 1, which is more than "as a lead ends":
   - the release of that same placement: `ReleaseFoot` (a fall, `ReleaseFootTargets`) eases the weight from 1 to 0, and the
     knee's plane now goes from the pole's side back to the pose's own on the way down. Before the change a leg being let go
     kept the pole's side at every weight. So a fall after a lead (the struck walk: hit, lead dropped, stagger, fall) lets its
     legs go otherwise than a fall with no lead before it, with `balance.clip_lead_end_bend` 1, which is the value in the files;
   - foot targets that do not go through `PlaceFoot`: the get-up's table step (`SandboxBodyController.cpp:4443`-`4444`, which
     calls `ClearLimbSettings` to have "its next target solved as one never set was" and then `SetLimbTarget`), and a
     scenario's foot target (`SetFootTarget`, `:8428`). A body that was led, fell and gets up at the table steps its foot under
     itself with the knee starting from the lying pose's side, not as decision 212's step was measured.
   Scenario in which it shows: a led walk that ends or is dropped by a hit, then a knockdown, then a get-up at the table with
   `getup.table_step` 1; or simply the fall after a dropped lead, against the same fall with `balance.clip_lead_end_bend=0`.
   Repair (minimal): clear the flag where the placement ends and where settings are forgotten: `BendFromPose.Remove(End)` in
   `ClearLimbSettings`, and `Animation->SetLimbBendFromPose(FootBoneIndex[Side], false)` in `ReleaseFoot` (if the blend back to
   the pose's knee on release is wanted, say so in the tuning value's text and measure the falls; if not, make the proxy take
   the flag only while the limb's goal weight is above 0 and its weight is rising).

2. **The hurt trunk's choice of hand draws from the stream of `EPurpose::Vary`, which `DrawVariation` owns.**
   `SandboxBodyController.cpp:14351`-`14352` (`IdleDraw(FSandboxChance::EPurpose::Vary, HurtTrunkDraws)`), against `:5523`
   (`DrawVariation`: five draws of `Vary` at every hit that makes the body flinch).
   What is wrong: with a seed (every session has one, `SandboxPlaySubsystem.cpp:144` and `:288`; the stands' trials have one)
   a hit on the chest's middle takes one value out of the `Vary` stream, and every variation drawn after it (the flinch's size,
   both arms' shares, the delays and the holds of all later hits) is another value than without it. `FSandboxChance`'s own
   contract ("a purpose's draws do not move when another purpose draws") is kept only in the letter. Whether the draw is made
   depends on where the blow landed (within 5 cm of the middle) and on `life.hurt_trunk`, so a film pair with a seed that
   switches `life.hurt_trunk` alone differs after the first such hit in more than that switch ("two runs that differ in two
   things"). With seed 0 it is fine: `Chance.Draw` returns the fixed answer and draws nothing, `HurtTrunkDraws` is its own
   counter (left hand first, then right, by the golden sequence), and `DrawVariation`'s fixed answers do not count.
   Also: the comment of `Vary` in `SandboxChance.h` does not say that a second user draws from it.
   Repair: a purpose of its own at the end of the enum (`HurtTrunk`), with its name in `PurposeName`, as `ArmPull` got.

3. **A scenario's limit was loosened in the commit of fix 18.** `Scenarios/step_clip_left_hit.json:83`:
   `max_joint_limit_violation_deg` from 3.0 to 3.5, in adaf9ad (the knee that starts from the pose). The scenario is the led
   step struck by 60 N*s whose lead is finished and then released, so its feet are placed through `ReleaseClipPose` with
   `bPlacingAfterLead`. The change that was to take a twist out of the leg made a joint of this run go further past its
   range, and the bound was moved instead of the cause being found. This is a fact of the diff, not a judgement of the
   size; whoever owns the bound should see it. It fits finding 5 below (a knee bent the pose's way is a knee asked to bend
   about another axis than its hinge). Repair: run the scenario with `balance.clip_lead_end_bend=0` and 1 and name the joint
   that goes past its range; if it is the knee or the thigh's twist, bound the pose's share of the bend (finding 5).

### Likely

4. **The hand on the struck chest does not give way to a blow that doubles the body over, nor to a face hold.**
   `SandboxBodyController.cpp:14304`-`14316` (the branch "the hand is out" of `UpdateHurtTrunk`): the hand is let go only for
   `!bCan`, a stagger, its time, a held arm, or a palm that cannot be laid. `bBellyHoldOn`, `DoubledUntilS` and
   `FaceHoldDueS` are asked only before the hand goes out (`:14328`).
   What is wrong: the owner's rule for the face is written at `:10896`-`10903` ("a blow that doubles the body over takes the
   hand from a face it holds, and both hands go to the belly once that one is free ... Without it the hand stayed on the face
   of a body that folded under it"). Nothing takes the hand from the chest. `UpdateBellyHold` waits for both hands to be free
   (`:14558`), the chest's hand stays up to `hurt_trunk_s` 2.2 s, then 0.15 s of turn-out and 0.6 s of release, and the
   doubling lasts `reactions.double_over_s` 2.0 s: if the belly blow leaves the body in Flinch (not Stagger, which does end
   the hand), the doubling is over before the hands are free and no hand comes to the belly at all; the body folds with one
   hand held on its chest. The same for a blow to the face while the hand is on the chest: `UpdateFaceHold` takes only the
   hand chosen at the hit and finds it not free (`:14132`), so there is no hand to the face.
   Scenario: 30 N*s on the chest from the front at 3 s, then 45 N*s into the belly from the front at 4.5 s (a combination
   any player throws); film it.
   The hurt thigh's hand and the hold's hand (`UpdateHurtLeg`, `UpdateHoldHand`, earlier fixes of Audit 10) have the same gap.
   Repair: in the three "hand is out" branches let the hand go when `bBellyHoldOn` or `ElapsedS < DoubledUntilS` (and, if the
   owner wants the face first, when `FaceHoldDueS >= 0.0` names that hand).

### Possible

5. **A knee that "starts where the pose has it" has no guard for a leg that is nearly straight.**
   `Source/SandboxBody/Private/SandboxAnimInstance.cpp:259`-`270`. For a leg with `bBendFromPose` the bend's direction is
   `OwnBend * (1 - w) + Bend * w`, where `OwnBend` is the pose's knee taken across the line from the hip to the effector,
   normalised. The comment twelve lines above it says why legs never did this: "a standing leg is almost straight, and its
   knee could sit a hair behind the line from hip to ankle and have the solver fold it backward". A lead ends on a stop
   clip's last pose, which stands on nearly straight legs, so `OwnBend` is then the direction of a millimetre's offset: to
   the side or backward by chance. For the first half of the blend (`balance.anchor_follow_s` 0.5 s) the solver is told to
   bend the knee that way for whatever the target shortens the leg by (the planted point is the foot's own place at floor
   height, and the pelvis of a body just let go by the carry sinks a little), and where `OwnBend` is opposite to `Bend` the
   mix passes through nothing and the plane flips at w = 0.5 in one frame. An arm has the same arithmetic, but an arm at
   rest is bent.
   Shows as: a knee target to the side or behind for a quarter of a second after a lead ends on straight legs; a jump of the
   thigh's target at mid-blend. It may be what moved `step_clip_left_hit` past 3.0 degrees (finding 3).
   Repair: take the pose's share of the bend only by how bent the pose's knee is (the same `KneeStraightSine` to
   `KneeBentSine` ramp that `HingeOf` uses), and none of it where `OwnBend | Bend` is negative.

6. **The first velocity after `ForgetTargets` is taken for a step when the target moves faster than the limit.**
   `Source/SandboxBody/Private/SandboxCarry.cpp:103`. After `ForgetTargets` the first `SetTarget` stores a velocity of zero
   (`:117`), with `bHasVelocity` true. The second compares the true velocity v with that zero: for a body whose reference
   moves faster than `getup.carry_step_mps` (1.5 m/s: a swinging foot or a hand of a walk or a run joined in its middle)
   `|v - 0|` is over the limit, the tick counts as a step and the zero is kept for a second tick. Before the change the
   second tick had the right velocity. The carry's share is still near nothing in those ticks (it comes in over
   `poses.blend_s`), so the effect is small; it also counts steps that were none (`control.behaviour.carry_steps`).
   Repair: do not judge a step against a velocity that was not measured: keep a flag "the stored velocity is a real one"
   (false in the else branch at `:117` and in `ForgetTargets`) and require it in `bStep`.

7. **The event guard may raise the arm whose palm is on the chest** (behind a switch that is 0: `perception.guard` 0,
   `guard_graded` 1 in the files). `SandboxBodyController.cpp:12901`: the guard is refused for the face hold's arm, the belly
   hold, an arm being let go and a catching arm, but not for `PalmRun[GuardWantedSide].bOn`. With `perception.guard=1` and
   `guard_graded=0`, a fist seen coming at the head while the hand lies on the struck chest makes `UpdateGuard` place that
   arm (`PlaceArm`) and, later in the same tick, `UpdateHurtTrunk` move it with `UpdatePalm` (`:14308`): two writers of one
   arm until the palm's time is over. The graded guard, which is the one that is on, asks `PalmRun[Side].bOn`
   (`IsGradedArmFree`, `:13122`) and is fine. The hurt thigh's and the hold's hands have the same gap. Repair: add
   `!PalmRun[GuardWantedSide].bOn` at `:12901`, or let the three hands go for `GuardSide == Hand` as the face hold does.

8. **A pull under way is not ended by a hand that begins to pull hard.** `SandboxBodyController.cpp:3272`: `HeldN <=
   life.arm_pull_max_n` is asked only as a pull begins; `:3259`-`3271` end it only by its time or by the body leaving its
   stand. A hand that holds still for the delay and then drags the arm finds the body pulling against it for up to
   `arm_pull_s` times 1.3, 0.59 s; the comment at `:3264` says a pull against a pulling hand cost three falls of the pull
   table. Repair: end the pull (the same lines as for the state) when `HeldN` goes over the limit by some margin; measure on
   `Tools\grab-pulls.ps1`.

### Small things (no behaviour today)

9. `Source/SandboxBody/Public/SandboxCarry.h` says of `GetSteps` "since Create", but `Create` does not reset `Steps` (the
   carry is created once, so the figure is right today). `BehaviourView.CarrySteps` is read at the top of `UpdateCarry`
   (`SandboxBodyController.cpp:7583`), before that tick's `SetTarget` calls: steps of the run's last tick are not counted.
10. The step limit judges the place's velocity only (`SandboxCarry.cpp:103`): a target whose turn steps without its place
    (a foot's hold flattened, the trunk's upright turn switched) still gives one tick of a spin made across the step.
11. `Start` does not set `ArmPullSinceS`, `ArmPullNextS`, `ArmPullUntilS`, `ArmPullShare`, `ArmPullDraws`, `HurtTrunkDraws`,
    `HurtTrunkPalmUntilS` or `bPlacingAfterLead`, while it does set their neighbours (`HurtLegPalmSide`, `IdleLookDraws`,
    `FallStepDraws`). No defect today: `Start` refuses a second call (`:116`) and every body gets a new controller
    (`SandboxRagdollActor.cpp:79`), so the header's initial values hold. For the day a controller is started twice, add
    them beside `bHurtTrunkTried = true` at `:469`.

## Checked and fine

- **The carry's step limit and a stale velocity for many frames.** No: `bStepped` (`SandboxCarry.cpp:103`-`104`) forbids
  two skips in a row, so a kept velocity is one tick old at most, and the tick after a step takes the velocity whatever it
  is. A target that truly alternates is taken every second tick. With `getup.carry_step_mps` 0 the code is the old one to
  the letter. (But see findings 6 and 10.)
- **`ClipLead.CrossOff` and `CrossFromS`.** Reset with the whole of `ClipLead` at every `SetClipPose` (`:2141`), so each
  handover reads its own offsets; a lead released or dropped leaves them unused until then. The handover tick's target is
  exactly the old target moved on by its velocity (`Left` is 1), the division by `clip_lead_cross_s` is guarded, a carry
  whose targets were forgotten gives no offsets and no cross, and with the value at 0 the block does not run (the one line
  outside the guard, `:7809`, only stores a time). A held foot's own place (`clip_lead_feet_own`) is read anew at the
  handover and the offset carries it over from the old hold.
- **Switches at 0.** `life.arm_pull` 0: `UpdateArmPull` is not called and `AddArmPullTurns` adds nothing while both shares
  are 0; switched off in the middle of a pull, the share comes down over `arm_pull_in_s` (the tick's gate keeps it running).
  `life.hurt_trunk` 0: `FeelFrame` only sets `bHurtTrunkTold`; a hand that is out is let go by the next tick.
  `life.stagger_hands` 0: the old branch. `balance.clip_lead_end_bend` 0: `SetLimbBendFromPose(false)` on an empty set.
  The rewrite of the `else if (bLegAnatomicHinge)` in `SandboxAnimInstance.cpp:139`-`147` is the same logic as before.
- **Two users of one arm, the pull.** A guard lets a held arm go (`UpdateGuard`, `IsGradedArmFree`), every palm refuses a
  held arm at its start and is let go when its arm is taken, `UpdateHeldArms` works only in a get-up (which the pull
  excludes), the hold's hand goes only to the trunk, the fall's catch is not in a standing body, and a limb target laid
  over the pose (a palm being let go, a scenario's hand) covers the pose's turns by its weight. `BuildTurns` resets its
  output, so two held arms do not add the left arm's turns twice.
- **Two users of one arm, the hand to the chest.** It starts only with no hold on the body, no other palm
  (`FaceHoldSide`, `bBellyHoldOn`, `HoldHandSide`, `HurtLegPalmSide`), a free hand (`IsHandFree`: no weight, none asked for,
  not being let go), not the guard's, no step under way; `UpdateHurtLeg` and `UpdateHoldHand` wait for it in turn (the order
  in the tick is hold, pull, thigh, trunk, so two cannot begin in one tick). The fall's catch waits for the arm's weight to
  go (`:1337`). The claim in `UpdateLimbClaims` is made as for the other palms.
- **A palm left on for ever or released twice.** The hand has an end time set as it goes out, the tick calls
  `UpdateHurtTrunk` while a hand is out whatever the switch, and every exit goes through `ReleasePalm`, which does nothing
  to a palm already being let go. A second hit while the hand is out moves only the remembered place, not the palm.
- **An invalid body or a division by zero in the new code.** `Struck`, both shoulders and the struck `Place` are checked
  before use; `arm_pull_in_s` and `clip_lead_cross_s` are guarded; a vertical blow gives no way out and records nothing.
- **Rules.** No wall-clock time; every new number is in `Config/Tuning` with a visitor, a range and no C++ default; the
  fixed constants (`Shortest`, `Longest`, `FrontMost`, `MiddleCm`, `PalmMiddleCm`) are named `constexpr` with a reason;
  `SandboxBody` gained no include of `SandboxInteraction`; nothing moves a body kinematically (poses, limb targets and the
  carry's targets only); the new measures (`arm_pulls`, `hurt_trunk_palms`, `carry_steps`) only count.
- **`EPurpose::ArmPull`.** Added at the end of the enum, with its name; older streams keep their seeds. Both arms share
  one counter and one stream of the same purpose, which is one feature's own.
