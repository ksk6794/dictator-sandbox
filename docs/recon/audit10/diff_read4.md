# Audit 10: the fourth reading of the diff (2ee3004..HEAD)

Read by a reader who did not write it, from the code alone (no journal, no register), nothing built or run.
The diff: three commits, Source/SandboxBody/Private/SandboxBodyController.cpp (the hunk in UpdateState at 11586 to 11605,
UpdateHurtLeg at 14295 to 14298), SandboxBodyTuning.cpp and .h (`life.lead_fall`, the cross-check in Validate at 1493),
the scenario `life_led_walker_felled`, one value in Config/Tuning/body.json. Read with it: SetClipPose (2135 to 2270),
ReleaseClipPose and DropClipLead (2438 to 2507), ClipLeadPace (2745 to 2810), UpdateClipPose and UpdateStumble (2566 to 2672),
UpdateCarry's lead (7600 to 7810), EnterState (8158 to 8166, 8305), the hit's drop (10655 to 10680), UpdateState to 11775,
the tick's order (15702 to 15791), FSandboxClipPose::ReachedBodyAt, FClipLead and IsClipLed in the header.

## Findings

### Certain

1. **The header names a tuning value that does not exist.** Source/SandboxBody/Public/SandboxBodyTuning.h:2222, the comment of
   LeadFall: "sinks past balance.fall_pelvis_drop_cm". The value is `thresholds.fall_pelvis_drop_cm` (SandboxBodyTuning.cpp:523,
   and the hunk reads Tuning.Thresholds). The comment also says "sinks past" without saying under what: it is under the clip's
   pelvis, not under the standing height. Shows to whoever looks the name up. Repair: "whose pelvis is more than
   thresholds.fall_pelvis_drop_cm under where the clip has it".

No certain defect of behaviour was found.

### Likely

None.

### Possible

2. **With `balance.clip_lead_scale` at 0 a lead laid on a body that is low is dropped in its first tick.** SetClipPose lays the
   clip by the feet's height (Shift.Z, 2232) and fits the pelvis only through Scale (2192). With the scale on (the files' 1) the
   clip's pelvis is the body's at the lay to the bit: Shift.Z + ClipPelvis.Z * Scale = feet's middle + BodyHigh. With it at 0
   (21 scenarios tune it so, this one among them) Scale is 1 and the clip's pelvis is the feet's middle plus the clip's own
   height: a body in a lunge, in a crouch or sunk after a hit (a stumble laid by UpdateStumble on a body a hit has just dropped)
   starts with LedDropCm equal to how low it is, and over 19.6 cm the hunk at 11600 drops the lead before the carry has pulled
   once. Also where Scale is clamped (0.5 to 1.5, 2192). A lead begun on a standing body is not touched. Repair if it shows: hold
   the lead to the drop since the lay (keep LedDropCm of the first tick in FClipLead and compare the growth), or do not judge
   before the carry has had `balance.clip_lead_start_blend_s` or poses' blend time.
3. **In a handover between two clips the hunk's height is not the carry's for `balance.clip_lead_cross_s` (0.25 s).** The carry
   adds CrossOff * Left to every goal, the pelvis's included, place with height (7796 to 7803); the hunk reads the new clip alone.
   The error is the two clips' pelvis heights' difference at the handover (same Scale, same Frame.Z, 2167 to 2170), fading: a few
   cm for the sample's walk into its stop, either sign. It narrows or widens the 19.6 cm by that for a quarter of a second; it
   cannot drop a healthy lead unless a chain joins clips whose pelvis heights differ by most of the limit (a walk into a
   stumble's or a crouch's clip by ChainClipPose). Repair: add the pelvis's CrossOff share, or accept and say so in the comment.
4. **One tick decides.** The standing body's rule beside it is one tick as well, but it is held against LowerCm of a wide stance
   (11738); the led one has no allowance and no hold. The carry never pulls down and pulls up with `getup.carry_max_up_weights`
   of 2, so a healthy lead cannot be far under its clip; a hand that presses a led walker 20 cm down for one frame ends the lead
   (the body then judges itself and may well stand). Probably wanted; named because no scenario presses a led body.
5. **A drop on a led body in Flinch ends the flinch.** IsUpright() takes Flinch and Stagger; ReleaseClipPose calls
   EnterState(Standing) for any upright state (2453 to 2457), so the flinch's weakening clock is cut where
   bFlinchWeakeningOver was not set. Every DropClipLead does this, not this hunk alone; it now has one more way in.
6. **The pelvis is found through the assist, not the rig.** 11594 takes the bone from FindPelvisAssist(); a body without assists
   never has its lead dropped by this rule. The standing rule does the same (11731), so the two agree; Tuning.Rig.Pelvis, which
   SetClipPose and UpdateCarry use, would not depend on it. With `balance.clip_lead_assist_off` at 1, as in the scenario, the
   entry must still be in Assists for the rule to work: the scenario's one drop says it is, if that drop is this rule's and
   not the hit's (with a swinging foot the hit does not drop, 10657; without one it does, 10677, and the count would be 1 with
   the rule never run). The expectation of exactly one drop does not tell the two apart; the log line's text does.

## The questions, in order

1. **The same height.** ReachedBodyAt gives the bone's transform in the clip's root space, in cm, as the body can reach it; the
   pelvis's track is the clip's own. The carry's goal is (InClip with its place times Scale) * ClipLead.Frame (7717 to 7718);
   the frame is a turn about the vertical and a shift with unit scale, so TransformPositionNoScale(Location * Scale).Z is that
   goal's height exactly. Of what the carry adds after: LegsOwn goes to calves and thighs only (7726); the upright turn leaves
   the pelvis out (bBelow, 7733); feet_own moves feet only; ShiftCm reaches the pelvis but is level (Toward.Z = 0, 2793);
   the frame's later moves are level (PendingCm, 7675); the start blend is 0 in the files and where a scenario sets it the
   goal runs from the body's own place to the clip's, which are the same height at the lay. Only CrossOff differs (finding 3).
   The body's height is read as the carry reads it (GetUnrealWorldTransform of the bone's body, 7755). So: no steady offset, a
   healthy led walk or run is not dropped, a stumble's lead is held to its own clip's pelvis; the exceptions are 2 and 3.
2. **The time and the clip.** UpdateState (15702) runs before UpdateCarry (15716) and UpdateClipPose (15792, where TimeS
   advances and a chain hands over), so the hunk reads the same ClipHold.TimeS the carry of the tick before aimed at: one tick
   of lag, about 1 cm at a run's pelvis speed. While ClipLeadPace waits the time stands for both. ClipLead.Path is set with
   ClipHold.Path in both branches of SetClipPose (2166, 2262) and IsClipLed() requires them equal, so in a cross-fade it is the
   new clip, which is the one the carry leads by.
3. **Nothing stale after the drop.** LedClip, LedPelvis and LedBody are not used after DropClipLead. ReleaseClipPose sets
   bClipLeadEnding only around its own EnterState. bJudged is computed after the hunk and sees bOutside false. MeasureFallSign
   ran before with the state before, as for every other change of state in UpdateState. The EnterState(Standing) resets the
   assist's anchors to where the body is; the standing rule below reads Pelvis->Target minus LowerCm, so a body 19.6 cm under
   its clip in a long stride may not be 19.6 cm under its own standing height less the stride's allowance: it then is not
   called fallen in this tick, and is judged by the capture point from here on. That is "judges itself", not always "falls in
   this tick" as the comment has it. HitFree is 0 for the carry later in the tick, as at every drop.
4. **UpdateHurtLeg and Validate.** The new term returns before bHurtLegPalmTried is set, so the try is kept for after the
   doubling, which is what the comment says; the hand already out was released by the same test at 14285 before. DoubledUntilS
   starts at -1, so a body never doubled is not held back. The trunk's hand has the same term (14390). In Validate,
   `balance.regroup_shift_max_s` at 0 means "given up at once" in the code (9873), not "no limit", and CheckRange lets 0 in: with
   `life.regroup_shift_min_s` at 0.1 the files are now refused at a max of 0. No scenario, tool or tuning file sets the max
   (searched), and Config/Tuning/README.md says the rule. A run that wants to switch the weight shift off by the max must give
   the min 0 as well; the error text says which two.
5. **The scenario's measures exist.** control.fall.started_t (ScenarioRunnerSubsystem.cpp:4157, 4225), control.clip_lead_drops
   (3981), control.pose.target_jump_max_deg and control.pose.command_jump_max_nm (NaturalMeasures.cpp:1010 to 1013, set under
   control at 3369); each is used by older scenarios the same way. `life.lead_fall` is in Config/Tuning/README.md.

## Not checked

Whether PlaceFoot(Planted) in ReleaseClipPose leaves the body unable to step in the tick of the drop (bCanStep reads
PlacedFeet, which only SetFootTarget's path and two others fill: it looked untouched); the films; any figure.
