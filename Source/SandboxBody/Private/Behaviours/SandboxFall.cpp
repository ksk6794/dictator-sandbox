#include "SandboxFall.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyProbe.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxCover.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::MergeTurn;
using SandboxBodyShared::ReferenceArmCm;


void FSandboxFall::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallRun);
	// R3 (docs/recon/r3_plan.md): every item behind a switch of its own (fall.arm_curve, catch, head, curl, sit, turn), or begun by
	// fall.crouch's fall from a crouch; fall.palms acts only in a run already begun. With all of them 0 nothing here reaches the body.
	const FSandboxFallAimTuning& Fall = Body.Tuning.FallAim;
	// Audit 10 (life.fall_step): the step that fails, begun at a fall's first tick and let go as the body lies (kept lying, it was
	// another lying pose under the palms, the covers and the get-up: 18 scenarios of the suite failed). Not a body the run laid down
	// or spawned in the air (as below), nor one that hangs or is posed from outside.
	{
		const bool bDown = Body.States.Now == ESandboxBodyState::Falling || Body.States.Now == ESandboxBodyState::Lying;
		if (!bDown)
		{
			Body.bFallStep = false;
			Body.bFallStepTried = false;
		}
		else if (Body.States.Now == ESandboxBodyState::Falling && !Body.bFallStepTried)
		{
			Body.bFallStepTried = true;
			if (FallStepBegins(Body.Tuning.Life.FallStep > 0.5, Body.States.EnteredS, Body.bFallFromFeet, Body.bHeldUp, Body.IsPosedFromOutside(), Body.Cover->IsPosed()))
			{
				Body.bFallStep = true;
				// The leg that was in the air as the fall began, if a step was under way (0 the left); else by the run's chance.
				Body.bFallStepMirror = Body.FallSwingSide >= 0 ? Body.FallSwingSide == 1 : Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::FallStep, Body.FallStepDraws) >= 0.5;
				++Body.BehaviourView.FallSteps;
			}
		}
		if (Body.bFallStep && FallStepEnds(Body.States.Now == ESandboxBodyState::Falling, Body.Cover->IsPosed(), Body.bHeldUp, Body.IsPosedFromOutside()))
		{
			Body.bFallStep = false;
		}
		Body.FallStepShare = SandboxBodyShared::EaseShareInOut(Body.FallStepShare, Body.bFallStep, Body.Tuning.Life.FallStepInS, Body.Tuning.Life.FallStepOutS, DeltaTime);
	}
	// L5 (fall.ready; the ninth reading's first finding): while a run begun at the sign still stands on its legs, a touch is not the
	// fall's: a forearm that brushes a wall or a tabletop as the body steps neither counts as a hand on the floor nor holds the aim.
	// (By the state alone, the run's own flag not asked: in the tick a run begins at the sign it is the ready phase already, and in the
	// tick the state leaves Falling the run's touches are its own; the independent reading of the seventh window.)
	const bool bReadyPhase = Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Run.bTouchFrame[Side] && Run.bActive && Run.TouchS[Side] < 0.0 && !bReadyPhase)
		{
			Run.TouchS[Side] = Body.ElapsedS;
			// Item f, measured (read only): how the palm meets the floor, 0 flat on it.
			Body.PartBodyPose->SetPalmAxes();
			const FSandboxSensedBody* Hand = Body.HandMeshIndex[Side] != INDEX_NONE ? Body.SenseBody(Body.Mesh->GetBoneName(Body.HandMeshIndex[Side])) : nullptr;
			if (Hand && Hand->IsValidBodyInstance() && !Body.PalmLocal[Side].IsNearlyZero())
			{
				const FVector Palm = Hand->GetUnrealWorldTransform().GetRotation().RotateVector(Body.PalmLocal[Side]);
				Run.PalmToFloorDeg[Side] = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Palm | -FVector::UpVector, -1.0, 1.0)));
			}
			// L5, C48 (read only): the elbow's bend at the touch, from where the shoulder, the elbow and the wrist are (0 straight).
			{
				static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
				static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
				const FSandboxSensedBody* UpperBody = Body.SenseBody(Uppers[Side]);
				const FSandboxSensedBody* LowerBody = Body.SenseBody(Lowers[Side]);
				if (UpperBody && UpperBody->IsValidBodyInstance() && LowerBody && LowerBody->IsValidBodyInstance() && Hand && Hand->IsValidBodyInstance())
				{
					const FVector Shoulder = UpperBody->GetUnrealWorldTransform().GetLocation();
					const FVector Elbow = LowerBody->GetUnrealWorldTransform().GetLocation();
					const FVector Wrist = Hand->GetUnrealWorldTransform().GetLocation();
					const FVector Up = (Elbow - Shoulder).GetSafeNormal();
					const FVector Fore = (Wrist - Elbow).GetSafeNormal();
					Run.ElbowAtTouchDeg[Side] = !Up.IsNearlyZero() && !Fore.IsNearlyZero() ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up | Fore, -1.0, 1.0))) : -1.0;
				}
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s hand meets the world at %.3f s, %.3f s into the fall, its palm %.0f degrees from the floor's"),
				Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS, Body.ElapsedS - Run.StartS, Run.PalmToFloorDeg[Side]);
		}
		Run.bTouchFrame[Side] = false;
	}
	// An arm being let go is carried with the chest until its weight has gone, unless another placement has taken its hand (its weight
	// rises again).
	if (Run.bReleasing[0] || Run.bReleasing[1])
	{
		static const FName ReleasedHands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		USandboxAnimInstance* Released = Body.AnimInstance();
		const FSandboxSensedBody* Carrier = Body.SenseBody(Body.Tuning.Rig.Chest);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(ReleasedHands[Side]);
			const double WeightNow = Released && End != INDEX_NONE ? Released->GetLimbWeight(End) : 0.0;
			if (!Run.bReleasing[Side])
			{
				continue;
			}
			// Another placement has taken the hand when its goal is a weight again, or (taken at a weight held flat) the weight rose.
			if (WeightNow <= 0.0 || WeightNow > Run.ReleaseWeight[Side] + 1.0e-6 || Released->GetLimbGoalWeight(End) > 0.0 || !Carrier ||
				!Carrier->IsValidBodyInstance())
			{
				Run.bReleasing[Side] = false;
				continue;
			}
			Run.ReleaseWeight[Side] = WeightNow;
			Run.CatchPoint[Side] = Carrier->GetUnrealWorldTransform().TransformPositionNoScale(Run.CatchLocal[Side]);
			Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Fall, *Released, End, Run.CatchPoint[Side]);
			// (fall.catch_in_chest: let go in the frame it was solved in, or its turns would step to the component's.)
			if (Run.bCatchInChest[Side])
			{
				Released->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), Run.CatchLocal[Side]);
			}
		}
	}
	// fall.crouch: a fall that follows an attempt given up to cover a struck place (the last give-up's own kind, bGaveUpToCover: the mark
	// bProtectGivenUp can outlive its attempt) begins a run of its own, whatever R3's switches say; every other fall is as without it. Not
	// an attempt given up afraid: its body is let down by its clip run back, and the fall's turns on it brought the lowered head down
	// faster (1.90, 1.18 and 0.94 m/s at most on three seeds against 1.86, 0.89 and 0.64; the fourth window's journal).
	const bool bCrouchFall = Fall.Crouch > 0.5 && Body.bProtectGivenUp && Body.bGaveUpToCover;
	const bool bAny = Fall.ArmCurve > 0.5 || Fall.Catch > 0.5 || Fall.Head > 0.5 || Fall.Curl > 0.5 || Fall.Sit > 0.5 || Fall.Turn > 0.5 || bCrouchFall;
	// A fall that begins at the controller's very first tick is a body the run put down (body.laid_deg) or spawned in the air: it did
	// not fall from anything it stood on, and nothing of R3 is done for it (with R3 on, the laid bodies of getup_roll_* reached out).
	// L5, item 1 (fall.ready): or the sign of a fall has come and the body still staggers: the run begins there, the legs still trying,
	// and goes on into the fall; a body that stands after all lets it go as any run is let go.
	const bool bFalling = bAny && (Body.States.Now == ESandboxBodyState::Falling || Body.PartBodySupport->IsFallReady()) && Body.States.EnteredS > 0.0 && !Body.bHeldUp && !Body.IsPosedFromOutside() && Body.Sense.Balance.bValid;
	if (!bFalling)
	{
		if (Run.bActive)
		{
			End();
		}
		// What is laid on the pose goes over the fall pose's blend, never in a step.
		const double OutStep = Body.Tuning.Poses.FallBlendS > 0.0 ? DeltaTime / Body.Tuning.Poses.FallBlendS : 1.0;
		Run.HeadShare = FMath::Max(Run.HeadShare - OutStep, 0.0);
		Run.SitShare = FMath::Max(Run.SitShare - OutStep, 0.0);
		Run.TurnShare = FMath::Max(Run.TurnShare - OutStep, 0.0);
		Run.CrouchShare = FMath::Max(Run.CrouchShare - OutStep, 0.0);
		Run.PalmIn[0] = FMath::Max(Run.PalmIn[0] - OutStep, 0.0);
		Run.PalmIn[1] = FMath::Max(Run.PalmIn[1] - OutStep, 0.0);
		return;
	}
	if (!Run.bActive)
	{
		// The run begins at the fall's first sensed tick: the time to impact then decides the curl and the turn, once.
		if (!Body.Sense.FallSense.bValid)
		{
			return;
		}
		Run.bActive = true;
		Run.StartS = Body.ElapsedS;
		Run.StartTimeToImpactS = Body.Sense.FallSense.TimeToImpactS;
		Run.Way = Body.Sense.FallSense.Way;
		Run.bAimHeld = false;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			Run.TouchS[Side] = -1.0;
			Run.bCatching[Side] = false;
			Run.bCatchDropped[Side] = false;
			Run.bCatchSurface[Side] = false;
			Run.PalmToFloorDeg[Side] = -1.0;
			Run.ElbowAtTouchDeg[Side] = -1.0;
			Run.ReachGapStartCm[Side] = -1.0;
			Run.ReachGapMinCm[Side] = -1.0;
			Run.ReachGapEndCm[Side] = -1.0;
			Run.ReachStartS[Side] = -1.0;
			Run.ReachEndS[Side] = -1.0;
		}
		Run.bThing = false;
		// The palms' axes before the first catch turns a hand (item f) or a touch is measured.
		Body.PartBodyPose->SetPalmAxes();
		++Run.Count;
		// A run begun at the sign (fall.ready) sets the fall's measures back here: EnterState(Falling) leaves them to a run that goes on
		// into the fall (the independent reading of the seventh window: a fall after a stood sign carried the last one's arms caught).
		if (Body.States.Now != ESandboxBodyState::Falling)
		{
			Run.HitsWhileCatching = 0;
			Run.bHeldWhileCatching = false;
			Run.LastHitSeenS = Body.LastHitS;
			Run.ArmsCaught = 0;
		}
		// The arm the guard holds as the fall begins stays the guard's (and goes with the guard's own release) for the whole fall, as N6's
		// reach left it; taken by the catch a tick later, its point and its elbow's pole jumped.
		// (L7, perception.guard_both: the second guarding arm goes to the catch, let go over the catch's own blend: with both arms the
		// guard's a guarded body that was felled caught with neither; the fourth reading.)
		if (Body.GuardSecond >= 0)
		{
			if (Body.bGuardSecondPlaced)
			{
				static const FName GuardHands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
				if (USandboxAnimInstance* Released = Body.AnimInstance())
				{
					const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(GuardHands[Body.GuardSecond]);
					if (End != INDEX_NONE)
					{
						Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Guard, TEXT("FallGuardRelease"), *Released, End, Body.GuardSecondPointCm, 0.0, Fall.CatchBlendS);
					}
				}
			}
			Body.GuardSecond = -1;
			Body.bGuardSecondPlaced = false;
			Body.bGuardSecondBlocked = true;
		}
		Run.SkipSide = Body.GuardSide;
		// A run that begins again while what the last one laid on the pose still shows (a body held up for a moment) takes the way's
		// weights and the turn's side as they are: begun anew, the head's turn and the twist jumped.
		const bool bShowing = Run.HeadShare > 0.0 || Run.TurnShare > 0.0;
		double Start[4];
		const bool bWeights = Body.FallWayWeights(Run.Way, Start);
		for (int32 Index = 0; Index < 4 && !bShowing; ++Index)
		{
			Run.Weights[Index] = bWeights ? Start[Index] : (Index == 1 ? 1.0 : 0.0);
		}
		// (The struck part's sum within the second before, as FellByNs is taken when the fall is called: a run begun at the sign is earlier.)
		// (By the largest hit's own time: a chain of light hits after an old blow does not carry the blow along; the third reading.)
		const double FelledNowNs = Body.RecentHitPeakS >= 0.0 && Body.ElapsedS - Body.RecentHitPeakS <= 1.0 ? Body.RecentHitNs : 0.0;
		// fall.plain_falls: a fall mostly backward as it begins, the fall of a knockdown by the head, or one mostly forward after a blow of
		// plain_blow_ns or more, keeps today's arms, neck and
		// head and no turn (the owner: the falls backward "stay as they are"; L5's plan leaves the knockdown too); decided once, as the
		// turn's side is. (Not for a fall from a crouch, whose own run it is.)
		Run.bPlainFall = Fall.PlainFalls > 0.5 && !bCrouchFall && (Run.Weights[1] >= Fall.PlainBackShare || (Body.KnockdownFallS >= 0.0 && Body.KnockdownFallS == Body.States.EnteredS) ||
			(Fall.PlainBlowNs > 0.0 && Run.Weights[0] >= Fall.PlainForwardShare && FelledNowNs >= Fall.PlainBlowNs));
		Run.bPlainDecidedFalling = Body.States.Now == ESandboxBodyState::Falling;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's run: the last hit %.1f N*s, %s"), FelledNowNs, Run.bPlainFall ? TEXT("a fall left as it is") : TEXT("L5's"));
		// No time to catch, or (fall.curl_from_ns) a hit hard enough that a person would not try: the hit that felled it (FellByNs, the
		// struck part's sum within the second before the fall).
		Run.bCurl = Fall.Curl > 0.5 && (Body.Sense.FallSense.TimeToImpactS < Fall.CurlBelowS || (Fall.CurlFromNs > 0.0 && Body.FellByNs >= Fall.CurlFromNs));
		// fall.crouch: the arm that props is chosen once, and the other keeps the cover (the catch skips it). Not curled: a crouch's fall
		// is the curl's own shape with a hand down.
		Run.bCrouch = bCrouchFall;
		Run.CrouchPropSide = -1;
		if (Run.bCrouch)
		{
			Run.bCurl = false;
			Run.CrouchPropSide = ChooseCrouchPropSide();
			// The guard's arm stays the guard's: the other props.
			if (Run.CrouchPropSide >= 0 && (Run.SkipSide == 0 || Run.SkipSide == 1))
			{
				Run.CrouchPropSide = 1 - Run.SkipSide;
			}
			if (Run.CrouchPropSide >= 0)
			{
				Run.SkipSide = 1 - Run.CrouchPropSide;
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a fall from a crouch at %.3f s after an attempt given up to cover itself: %s"), Body.ElapsedS,
				Run.CrouchPropSide == 0 ? TEXT("the left arm props, the other covers") :
				Run.CrouchPropSide == 1 ? TEXT("the right arm props, the other covers") : TEXT("both arms cover the head"));
		}
		// A fall backward or forward with the time turns toward the side its way leans to (none for a way straight back or ahead, or
		// leaning to a side by less than fall.turn_side_min of the way's weight).
		if (Run.TurnShare <= 0.0)
		{
			Run.TurnSide = 0;
			// L5, item 4 (fall.turn_side_fall): a fall to a side turns too, its chest toward the floor: the twist of a fall forward
			// that leans to that side (the other twist, a fall backward's, laid the body on its side with its chest to the room:
			// filmed both ways on 30 November).
			const bool bAlong = Run.Weights[0] + Run.Weights[1] >= 0.5;
			if (Fall.Turn > 0.5 && !Run.bCurl && !Run.bPlainFall && Body.Sense.FallSense.TimeToImpactS >= Fall.TurnMinS && (bAlong || Fall.TurnSideFall > 0.5) &&
				FMath::Abs(Run.Weights[2] - Run.Weights[3]) >= Fall.TurnSideMin)
			{
				Run.TurnSide = Run.Weights[2] > Run.Weights[3] ? 1 : -1;
				Run.bTurnForward = !bAlong || Run.Weights[0] > Run.Weights[1];
			}
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: R3's fall at %.3f s, %.3f s to the impact (forward %.2f, back %.2f, left %.2f, right %.2f)%s%s"), Body.ElapsedS,
			Body.Sense.FallSense.TimeToImpactS, Run.Weights[0], Run.Weights[1], Run.Weights[2], Run.Weights[3], Run.bCurl ? TEXT(", curls up") : TEXT(""),
			Run.TurnSide > 0 ? TEXT(", turns to its left") : Run.TurnSide < 0 ? TEXT(", turns to its right") : TEXT(""));
		// The fall's pose asked for again whenever the curl is on, so that a run begun anew that does not curl lets the last one's curl go
		// (the same pose asked again changes nothing: SetTargetPose).
		if (Fall.Curl > 0.5)
		{
			Body.PartBodyPose->ApplyPose();
		}
	}
	else if (Body.Sense.FallSense.bValid && !Run.bAimHeld)
	{
		// The way the catch is aimed by follows the sensed way until it is held.
		const double Follow = Fall.CatchFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Fall.CatchFollowS) : 1.0;
		const FVector2D Next = (Run.Way + (Body.Sense.FallSense.Way - Run.Way) * Follow).GetSafeNormal();
		if (!Next.IsNearlyZero())
		{
			Run.Way = Next;
		}
	}
	// (fall.ready: a run begun at the sign decides the plain fall again in its first tick of the fall, by the way the fall then has,
	// once; a fall that is plain by then lets the catch go and the turn ease out, one that no longer is takes L5's; the fourth reading.)
	if (Run.bActive && !Run.bPlainDecidedFalling && Body.States.Now == ESandboxBodyState::Falling && Fall.PlainFalls > 0.5 && !Run.bCrouch)
	{
		Run.bPlainDecidedFalling = true;
		const bool bWasPlain = Run.bPlainFall;
		const double FelledThenNs = Body.RecentHitPeakS >= 0.0 && Body.ElapsedS - Body.RecentHitPeakS <= 1.0 ? Body.RecentHitNs : 0.0;
		Run.bPlainFall = Run.Weights[1] >= Fall.PlainBackShare || (Body.KnockdownFallS >= 0.0 && Body.KnockdownFallS >= Run.StartS) ||
			(Fall.PlainBlowNs > 0.0 && Run.Weights[0] >= Fall.PlainForwardShare && FelledThenNs >= Fall.PlainBlowNs);
		if (Run.bPlainFall != bWasPlain)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's run, decided again as the fall is called at %.3f s: %s"), Body.ElapsedS,
				Run.bPlainFall ? TEXT("a fall left as it is") : TEXT("L5's"));
		}
	}
	const bool bTouched = Run.TouchS[0] >= 0.0 || Run.TouchS[1] >= 0.0 || Body.TrunkTouchedS >= 0.0;
	// (fall.catch_hold_fixed: by a sensed impact with the floor or a thing that stays; a thing that moves, the fist that felled the body
	// and goes on along the chest's way, read as an impact at once.)
	const bool bSensedHolds = Body.Sense.FallSense.bValid && Body.Sense.FallSense.TimeToImpactS < Fall.CatchHoldS && (Fall.CatchHoldFixed <= 0.5 || !Body.Sense.FallSense.bOther || Body.Sense.FallSense.bOtherFixed);
	Run.bAimHeld = Run.bAimHeld || (!bReadyPhase && (bTouched || bSensedHolds));
	// A catch begins only while its placement can still come in before the impact (catch_blend_s; begun later, in a fall whose way
	// turned from backward to a side 0.26 s in, the arm reached under a body already landing and its target turned over).
	// (AQ-20's part, fall.catch_least_s: a catch may begin with less time than its blend, which it keeps; below.)
	const bool bTimeToCatch = !Run.bAimHeld && Body.Sense.FallSense.bValid && Body.Sense.FallSense.TimeToImpactS >= Fall.CatchLeastS;
	double Goal[4];
	if (Body.FallWayWeights(Run.Way, Goal))
	{
		const double Follow = Fall.HeadFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Fall.HeadFollowS) : 1.0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Run.Weights[Index] += (Goal[Index] - Run.Weights[Index]) * Follow;
		}
	}
	// The head's turn, the sit and the turn come in over their own times (in, never in a step).
	const auto Ease = [DeltaTime](double& Share, bool bIn, double InS)
	{
		Share = SandboxBodyShared::EaseShareIn(Share, bIn, InS, DeltaTime);
	};
	Ease(Run.HeadShare, (Fall.Head > 0.5 && !Run.bPlainFall) || Run.bCrouch, Body.Tuning.Poses.FallBlendS);
	// (The sit is the legs': not while they still step, in a run begun at the sign.)
	Ease(Run.SitShare, (Fall.Sit > 0.5 || Run.bCrouch) && !Run.bCurl && Run.Weights[1] >= Fall.SitFrom && Body.States.Now == ESandboxBodyState::Falling, Fall.SitBlendS);
	Ease(Run.TurnShare, Fall.Turn > 0.5 && Run.TurnSide != 0 && !Run.bPlainFall, Fall.TurnBlendS);
	Ease(Run.CrouchShare, Run.bCrouch, Fall.CrouchBlendS);

	// Item b, the catch: each arm placed in the chest's frame toward where the floor will be.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	// In a fall from a crouch only its propping arm catches (none when both cover the head), whatever fall.catch says; a head's cover begun
	// during the fall (a blow on the head as it goes down) takes the propping arm back to the head (the independent reading).
	const bool bHeadCoverNow = Body.Tuning.Behaviour.Protect > 0.5 && Body.ElapsedS < Body.Cover->Until() && Body.Cover->Struck() == USandboxBodyController::ECoverPlace::Head;
	const bool bCatchOn = Run.bCrouch ? Run.CrouchPropSide >= 0 && !bHeadCoverNow : Fall.Catch > 0.5 && !Run.bPlainFall;
	const bool bCatch = bCatchOn && !Run.bCurl && Animation && Chest && Chest->IsValidBodyInstance() &&
		!(Fall.CatchLetGoAtTrunk > 0.5 && Body.TrunkTouchedS >= 0.0);
	// Whether a catch may begin (a fall backward has the written pose's arms) is not whether one goes on: a catch under
	// way goes on, or is let go (the way turned round, the catch switched off), never left on a point of the world. (A fall forward left
	// to the written pose's arms too was measured and taken out: docs/testing.md, "R3", the forward catch.) A crouch's propping hand goes
	// behind it too: a person sitting back puts a hand down behind the hips.
	// Decision 200 (fall.ready_catch_sign): while the body still stands on its legs, a catch begins only while the sign still holds: a
	// body its step had caught after a blow toward a wall threw its other arm up to a catch it never needed as the run's way turned.
	const bool bSignHolds = !bReadyPhase || Fall.ReadyCatchSign <= 0.5 ||
		(Body.Sense.Balance.bValid && Body.Sense.Balance.IsSupported() && Body.PartBodySupport->FallSignMarginCm() <= -Fall.SignOutsideCm);
	const bool bMayBegin = (Run.Weights[1] < 0.5 || Run.bCrouch) && bSignHolds;
	bool bAnyCatching = false;
	if (!bCatch)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Run.bCatching[Side])
			{
				// From where the target is now in the chest's frame (the point last put was a tick old), or that point without a chest.
				const bool bChest = Chest && Chest->IsValidBodyInstance();
				ReleaseCatch(Side, bChest ? Chest->GetUnrealWorldTransform().TransformPositionNoScale(Run.CatchLocal[Side]) : Run.CatchPoint[Side]);
				Run.bCatching[Side] = false;
				Run.bCatchDropped[Side] = true;
			}
		}
	}
	else
	{
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FTransform ChestNow = Chest->GetUnrealWorldTransform();
		const FVector UpLocal = Body.ChestRefRotation.UnrotateVector(FVector::UpVector);
		const FVector FloorLocal = FSandboxBodyProbe::CatchDirectionLocal(ChestNow.GetRotation(), UpLocal, Run.Way,
			Fall.CatchTiltDeg + (Fall.CatchTiltForwardDeg - Fall.CatchTiltDeg) * FMath::Clamp(Run.Weights[0], 0.0, 1.0), Fall.CatchAhead);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
			const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
			const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
			const FSandboxSensedBody* Upper = Root != INDEX_NONE ? Body.SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
			if (Root == INDEX_NONE || !Upper || !Upper->IsValidBodyInstance() || Side == Run.SkipSide)
			{
				continue;
			}
			if (Body.ArmLengthCm[Side] <= 0.0)
			{
				Body.ArmLengthCm[Side] = ReferenceArmCm(Skeleton, Hands[Side]);
			}
			// The far arm of a fall to a side: the floor's direction from it crosses the trunk, and it keeps the fall pose's arm. And a catch
			// begins only with the time for it: under catch_hold_s its target would be held at once (a body pressed down as it got up,
			// dropped head first: the arm swung to a target it could not reach and its elbow's target turned over).
			// Nor on a hand whose limb another placement still holds (the guard's, R2's held arm, the last catch's, easing out): taken over,
			// its point jumped.
			const FVector Outward = Body.ChestRefRotation.UnrotateVector(FVector(Side == 0 ? 1.0 : -1.0, 0.0, 0.0));
			// L5 (fall.far_arm_forward): the far arm, whose way to the floor crosses the trunk, reaches forward and down before the chest
			// instead, along the floor's direction with its part across the shoulders taken out and the chest's forward added, so that
			// it never crosses the trunk (an arm across the chest has no plane to bend in) and is on the floor before the face as the
			// chest turns to it. 0: the floor's direction for both arms (R3's).
			FVector ArmFloor = FloorLocal;
			if (Fall.FarArmForward > 0.0 && (FloorLocal | Outward) < 0.0)
			{
				const FVector ForwardLocal = Body.ChestRefRotation.UnrotateVector(FVector(0.0, 1.0, 0.0));
				const FVector Along = (FloorLocal - Outward * (FloorLocal | Outward) + ForwardLocal * Fall.FarArmForward).GetSafeNormal();
				ArmFloor = Along.IsNearlyZero() ? FloorLocal : Along;
			}
			if (!Run.bCatching[Side] && (!bMayBegin || (ArmFloor | Outward) < -Fall.CatchAcross || !bTimeToCatch || Run.bCatchDropped[Side] ||
				Animation->GetLimbWeight(End) > 0.0 || Body.bHoldReleasing[Side] || Body.PalmRun[Side].bLetting || Side == Body.FaceHold->Hand() || (Body.BellyHold->IsOn() && Body.BellyHold->IsPlaced())))
			{
				continue;
			}
			// A fall that turns its way round (a body that sinks forward and then tips back): the arm aimed the first way is let go to the
			// fall's pose for the rest of this fall. (Followed round, its target swept past the shoulder and the elbow's turned over.)
			if (Run.bCatching[Side] && FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(Run.Way, Run.CatchWay[Side]), -1.0, 1.0))) > Fall.CatchTurnDeg)
			{
				ReleaseCatch(Side, ChestNow.TransformPositionNoScale(Run.CatchLocal[Side]));
				Run.bCatching[Side] = false;
				Run.bCatchDropped[Side] = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s arm lets the catch go at %.3f s: the fall's way turned more than %.0f degrees"),
					Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS, Fall.CatchTurnDeg);
				continue;
			}
			// Once a hand has touched, or the impact is near, its target stays where it is in the chest's frame.
			if (!Run.bCatching[Side] || (!Run.bAimHeld && Run.TouchS[Side] < 0.0))
			{
				const FVector ShoulderLocal = ChestNow.InverseTransformPositionNoScale(Upper->GetUnrealWorldTransform().GetLocation());
				// (L5, C48: nearer the shoulder as the way is forward, fall.catch_reach_forward, so that the elbows are bent at the touch.)
				const double ReachShare = Fall.CatchReach + (Fall.CatchReachForward - Fall.CatchReach) * FMath::Clamp(Run.Weights[0], 0.0, 1.0);
				double ReachCm = ReachShare * Body.ArmLengthCm[Side];
				// L5, FR-63 (fall.catch_surface; decision 146 and 153): the hand stops at the first thing on its way to the floor, a
				// tabletop or a wall, its palm on it, as a person's does (a hand sent through a table to the floor hung over its far
				// edge and the head met the tabletop). A trace from the shoulder along the arm's way, the character left out; read
				// only. The palm's middle is put on the surface: the wrist stops short of it by the hand's half length.
				if (Fall.CatchSurface > 0.5 && Body.GetWorld())
				{
					const FVector From = Upper->GetUnrealWorldTransform().GetLocation();
					const FVector Way = ChestNow.TransformVectorNoScale(ArmFloor).GetSafeNormal();
					FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxCatchSurface), false, Body.GetOwner());
					FCollisionObjectQueryParams Objects;
					Objects.AddObjectTypesToQuery(ECC_WorldStatic);
					Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
					Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
					FHitResult Hit;
					if (!Way.IsNearlyZero() && Body.GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Way * Body.ArmLengthCm[Side], Objects, Query) &&
						Hit.ImpactPoint.Z > Body.LastSupportHeightCm + Fall.CatchSurfaceOverFloorCm)
					{
						ReachCm = FMath::Clamp(Hit.Distance - Fall.CatchSurfaceHandCm, 5.0, ReachCm);
						Run.bCatchSurface[Side] = true;
					}
				}
				Run.CatchLocal[Side] = ShoulderLocal + ArmFloor * ReachCm;
				// L5, FR-63 (fall.catch_thing; decisions 146 and 153): the trunk is about to meet a thing, not the floor (a tabletop, a
				// wall): each hand goes to that thing's surface where the trunk will meet it, a shoulder's width to its own side, its palm
				// on it, as far as the arm reaches toward it (the fall brings the rest). Read from the fall's own sweep.
				if (Fall.CatchThing > 0.5 && !Run.bThing && Body.Sense.FallSense.bValid && Body.Sense.FallSense.bOther && Body.Sense.FallSense.bOtherFixed && !Body.Sense.FallSense.OtherNormal.IsNearlyZero())
				{
					Run.bThing = true;
					Run.ThingPointCm = Body.Sense.FallSense.OtherPointCm;
					Run.ThingNormal = Body.Sense.FallSense.OtherNormal.GetSafeNormal();
				}
				if (Fall.CatchThing > 0.5 && Run.bThing)
				{
					const FVector Normal = Run.ThingNormal;
					// To its own side across the surface: the arm's outward, or the chest's up where the outward lies along the normal (a
					// wall beside the falling body).
					FVector Across = ChestNow.GetRotation().RotateVector(Outward);
					Across = Across - Normal * (Across | Normal);
					if (Across.SizeSquared() < 0.1)
					{
						const FVector ChestUp = ChestNow.GetRotation().RotateVector(Body.ChestRefRotation.UnrotateVector(FVector::UpVector));
						Across = (ChestUp - Normal * (ChestUp | Normal)) * (Side == 0 ? 1.0 : -1.0);
					}
					Across = Across.GetSafeNormal();
					const FVector ShoulderWorld = Upper->GetUnrealWorldTransform().GetLocation();
					const FVector OnThing = Run.ThingPointCm + Normal * Fall.CatchSurfaceHandCm + Across * Fall.CatchThingSpreadCm;
					const FVector Reach = OnThing - ShoulderWorld;
					// Not through the trunk: an arm whose way to the thing crosses the chest keeps the floor's aim (and the far arm's rule).
					if ((ChestNow.InverseTransformVectorNoScale(Reach).GetSafeNormal() | Outward) >= -Fall.CatchAcross)
					{
						const double MostCm = ReachShare * Body.ArmLengthCm[Side];
						const FVector Point = ShoulderWorld + (Reach.Size() > MostCm ? Reach.GetSafeNormal() * MostCm : Reach);
						Run.CatchLocal[Side] = ChestNow.InverseTransformPositionNoScale(Point);
						Run.bCatchSurface[Side] = true;
					}
				}
			}
			const FVector Point = ChestNow.TransformPositionNoScale(Run.CatchLocal[Side]);
			Run.CatchPoint[Side] = Point;
			if (!Run.bCatching[Side])
			{
				// (AQ-12, the night's review: an arm a scenario's own target holds is not bent, ranged or framed for the catch.)
				if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Fall, End, FSandboxLimbClaims::EWrite::Place))
				{
					continue;
				}
				// Where the elbow goes (the mesh's space): back and out, as a reach's (for a hand reaching forward, its part across the arm is
				// out and down), unless that lies nearly along the line from the shoulder to the target; then out and down, or out and up,
				// whichever lies more across it; only the part across the line. (Back and out for a hand reaching back and out lay along the
				// arm: the plane of the bend was all but undefined and the upper arm's target turned over by up to 172 degrees in a frame in
				// 22 of 96 falls.)
				// (ArmPoleAcross: the upper arm is the hand's grandparent, upperarm_l or upperarm_r.)
				const bool bLeft = Side == 0;
				const FVector Pole = Body.PartBodyLimbs->ArmPoleAcross(Side, Point);
				// Blended by the joints' turns, as the guard's arm (FSandboxLimbTarget::bJointBlend), coming in and going: blended by where
				// the hand is, the hand passed near its shoulder and the elbow's target turned over, up to 175 degrees in a frame, in 3 of 174
				// scenarios (the head struck in fewer falls by hand that way: docs/testing.md, "R3").
				Run.bCatchJoint[Side] = Fall.CatchJointBlend > 0.5;
				// The elbow's anatomical hinge for a joint-blended arm only: blended by where the hand is, at a weight near 0 the solution
				// has to give back the pose, and its hinge before and after would differ by the pose's own bend (third reading).
				Animation->SetLimbBend(End, Pole, FVector::XAxisVector, /*bEaseTwice*/ Run.bCatchJoint[Side], /*bAnatomicHinge*/ Run.bCatchJoint[Side]);
				Run.CatchPole[Side] = Pole;
				++Run.ArmsCaught;
				FSandboxJointLimits ShoulderLimits;
				FSandboxJointLimits ElbowLimits;
				if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
				{
					Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
				}
				// (fall.catch_least_s: a catch begun with less than catch_blend_s to the impact still comes in over catch_blend_s, after
				// the impact if it must. Brought in over the time left, 0.05 s, the arm thrown at the wall jerked the body over in two of
				// five nudges and broke C25's limit in one; at its own pace the body stood in all five.)
				Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Fall, TEXT("FallCatch"), *Animation, End, Point, 1.0, Fall.CatchBlendS);
				Run.bCatchInChest[Side] = Fall.CatchInChest > 0.5;
				if (Run.bCatchInChest[Side])
				{
					Animation->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), Run.CatchLocal[Side]);
				}
				Run.bCatching[Side] = true;
				Run.CatchWay[Side] = Run.Way;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s arm catches at %.3f s (the floor at %.2f, %.2f, %.2f in the chest's frame)%s"),
					bLeft ? TEXT("left") : TEXT("right"), Body.ElapsedS, FloorLocal.X, FloorLocal.Y, FloorLocal.Z, Run.bCatchSurface[Side] ? TEXT(", on a surface on its way") : TEXT(""));
			}
			else
			{
				if (Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Fall, *Animation, End, Point) && Run.bCatchInChest[Side])
				{
					Animation->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), Run.CatchLocal[Side]);
				}
			}
			bAnyCatching = true;
		}
	}
	// C26, measured (read only): what reached the body while an arm reached for the floor (caught, and neither a hand nor the trunk
	// had met it yet); kept for the whole Falling state (EnterState), so that a run begun again after a hold does not forget it.
	if (bAnyCatching && !bTouched)
	{
		if (Body.LastHitS >= 0.0 && Body.LastHitS != Run.LastHitSeenS && Body.LastHitS >= Run.StartS)
		{
			++Run.HitsWhileCatching;
		}
		Run.bHeldWhileCatching = Run.bHeldWhileCatching || Body.Sense.Holds.Num() > 0;
	}
	Run.LastHitSeenS = Body.LastHitS;
	// The arm's reach, measured (read only; 7 December 2026, C48's misses): how far each catching wrist is from its target, from the
	// catch's start until its own hand or the trunk meets the world or the catch is let go.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Run.ReachEndS[Side] >= 0.0)
		{
			continue;
		}
		if (Run.bCatching[Side])
		{
			const FSandboxSensedBody* Hand = Body.SenseBody(Hands[Side]);
			if (Hand && Hand->IsValidBodyInstance())
			{
				const double GapCm = FVector::Dist(Hand->GetUnrealWorldTransform().GetLocation(), Run.CatchPoint[Side]);
				if (Run.ReachStartS[Side] < 0.0)
				{
					Run.ReachStartS[Side] = Body.ElapsedS;
					Run.ReachGapStartCm[Side] = GapCm;
					Run.ReachGapMinCm[Side] = GapCm;
				}
				Run.ReachGapMinCm[Side] = FMath::Min(Run.ReachGapMinCm[Side], GapCm);
				Run.ReachGapEndCm[Side] = GapCm;
				Run.ReachTargetEndZ[Side] = Run.CatchPoint[Side].Z;
				Run.ReachWristEndZ[Side] = Hand->GetUnrealWorldTransform().GetLocation().Z;
			}
		}
		if (Run.ReachStartS[Side] >= 0.0 && (!Run.bCatching[Side] || Run.TouchS[Side] >= 0.0 || Body.TrunkTouchedS >= 0.0))
		{
			Run.ReachEndS[Side] = Body.ElapsedS;
		}
	}
	// Item f: the palm's turn comes in with each catching arm, and goes once it does not catch.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bPalm = (Fall.Palms > 0.5 || Run.bCrouch) && Run.bCatching[Side];
		const double Step = bPalm ? (Fall.CatchBlendS > 0.0 ? DeltaTime / Fall.CatchBlendS : 1.0) : (Body.Tuning.Poses.FallBlendS > 0.0 ? -DeltaTime / Body.Tuning.Poses.FallBlendS : -1.0);
		Run.PalmIn[Side] = FMath::Clamp(Run.PalmIn[Side] + Step, 0.0, 1.0);
	}
	const double CapScale = bAnyCatching ? Fall.CatchMaxTorqueScale : 1.0;
	if (CapScale != ArmCapScale)
	{
		ArmCapScale = CapScale;
		Body.PartBodyMuscles->PushTuningToControls();
	}
}

void FSandboxFall::End()
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (Run.bCatching[Side] && Animation && End != INDEX_NONE)
		{
			// Let go over the fall pose's blend, from where the target is now (where it was last put, without a chest to carry it). (Let go
			// more slowly as the body lies, the slow tips after blows of 160 N*s rested later still: docs/testing.md, "R3".)
			const FVector Point = Chest && Chest->IsValidBodyInstance() ? Chest->GetUnrealWorldTransform().TransformPositionNoScale(Run.CatchLocal[Side]) : Run.CatchPoint[Side];
			ReleaseCatch(Side, Point);
		}
		Run.bCatching[Side] = false;
	}
	Run.bActive = false;
	Run.bCrouch = false;
	// A run that ends while the body still falls (held up, posed from outside, the switches turned off) lets its curl go: the fall's pose.
	if (Run.bCurl && Body.States.Now == ESandboxBodyState::Falling)
	{
		Body.PartBodyPose->ApplyPose();
	}
	if (ArmCapScale != 1.0)
	{
		ArmCapScale = 1.0;
		Body.PartBodyMuscles->PushTuningToControls();
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: R3's fall ends at %.3f s (hands at %.3f and %.3f s)"), Body.ElapsedS, Run.TouchS[0], Run.TouchS[1]);
}

void FSandboxFall::ReleaseCatch(int32 Side, const FVector& Point)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
	if (!Animation || End == INDEX_NONE)
	{
		return;
	}
	// Let go by the joints' turns, as the guard's arm is (FSandboxLimbTarget::bJointBlend): blended by where the hand is, the hand passed
	// near its shoulder on its way back to the fall's pose and the elbow's target turned over, 170 to 178 degrees in a frame. The blend
	// and the hinge stay as the catch began (a change of fall.catch_joint_blend in the middle of one does not change them half way through
	// the weight), and the weight goes down from where it is (1 once the catch has come in, less when it is let go sooner).
	Animation->SetLimbBend(End, Run.CatchPole[Side], FVector::XAxisVector, /*bEaseTwice*/ Run.bCatchJoint[Side], /*bAnatomicHinge*/ Run.bCatchJoint[Side]);
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Fall, TEXT("FallCatchRelease"), *Animation, End, Point, 0.0, Body.Tuning.Poses.FallBlendS);
	Run.bReleasing[Side] = true;
	Run.ReleaseWeight[Side] = Animation->GetLimbWeight(End);
}

void FSandboxFall::AddTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	const FSandboxFallAimTuning& Fall = Body.Tuning.FallAim;
	const auto Merge = [&Turns](const FSandboxPoseTurn& Each) { MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn); };
	// Item c: the head's own joint turned away from the floor by the way, in the component's frame made one of the head's own (as the gaze).
	if (Run.HeadShare > 0.0 && Body.NeckMeshIndex != INDEX_NONE)
	{
		const double Share = FMath::SmoothStep(0.0, 1.0, Run.HeadShare);
		// Pitch up is the head back (as the gaze's); a roll about the front tips the head's top toward the body's left.
		double PitchDeg = (Fall.HeadForwardDeg * Run.Weights[0] - Fall.HeadBackDeg * Run.Weights[1]) * Share;
		// L5 (fall.turn_head): a fall to a side that turns its chest to the floor comes down as a fall forward does, and the head is
		// raised as in one, by the turn's share of the way's side weight.
		if (Fall.TurnHead > 0.5 && Run.TurnSide != 0 && Run.bTurnForward && Run.TurnShare > 0.0)
		{
			PitchDeg += Fall.HeadForwardDeg * (Run.Weights[2] + Run.Weights[3]) * FMath::SmoothStep(0.0, 1.0, Run.TurnShare) * Share;
		}
		const double RollDeg = Fall.HeadSideDeg * (Run.Weights[3] - Run.Weights[2]) * Share;
		const FQuat InComponent = (FQuat(FVector::XAxisVector, FMath::DegreesToRadians(PitchDeg)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(RollDeg))).GetNormalized();
		Merge(FSandboxPoseTurn{ Body.NeckMeshIndex, (Body.NeckRefRotation.Inverse() * InComponent * Body.NeckRefRotation).GetNormalized() });
	}
	// Item f: each catching hand bent back at the wrist, the palm turned from where it faces toward where the fingers point, so that
	// with the arm pointing at the floor the palm faces it (fall.palm_share of a right angle).
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Run.PalmIn[Side] > 0.0 && Body.HandMeshIndex[Side] != INDEX_NONE)
		{
			const FVector Axis = FVector::CrossProduct(Body.PalmLocal[Side], Body.HandAlongLocal[Side]).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const double Angle = UE_DOUBLE_HALF_PI * Fall.PalmShare * FMath::SmoothStep(0.0, 1.0, Run.PalmIn[Side]);
				Merge(FSandboxPoseTurn{ Body.HandMeshIndex[Side], FQuat(Axis, Angle) });
			}
		}
	}
	// Item e: sitting down going backward, and the turn toward a side. (BuildTurns empties what it is handed.)
	TArray<FSandboxPoseTurn> Drawn;
	if (Run.SitShare > 0.0)
	{
		Body.PoseRig.BuildTurns(Body.Tuning.Poses.FallSit, FMath::SmoothStep(0.0, 1.0, Run.SitShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	// Audit 10 (life.fall_step): the leg thrown out, over the fall's pose of the same way.
	if (Body.FallStepShare > 0.0)
	{
		const bool bSide = Body.FallWay == USandboxBodyController::EFallWay::Left || Body.FallWay == USandboxBodyController::EFallWay::Right;
		const FSandboxPose& Written = Body.FallWay == USandboxBodyController::EFallWay::Back ? Body.Tuning.Poses.FallStepBack : Body.FallWay == USandboxBodyController::EFallWay::Forward ? Body.Tuning.Poses.FallStepForward : Body.Tuning.Poses.FallStepSide;
		const bool bMirror = bSide ? Body.FallWay == USandboxBodyController::EFallWay::Right : Body.bFallStepMirror;
		Body.PoseRig.BuildTurns(bMirror ? FSandboxPoseTuning::Mirrored(Written) : Written, FMath::SmoothStep(0.0, 1.0, Body.FallStepShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	// fall.crouch: the back rounded, the chin in, the hips and knees folded, on top of the cover's pose.
	if (Run.CrouchShare > 0.0)
	{
		Body.PoseRig.BuildTurns(Body.Tuning.Poses.FallCrouch, FMath::SmoothStep(0.0, 1.0, Run.CrouchShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	if (Run.TurnShare > 0.0 && Run.TurnSide != 0)
	{
		// To land on the side the way leans to, the chest twists that side's shoulder along the way: back going backward, forward going
		// forward, the opposite twists (poses.fall_turn is written for a fall backward that leans to the left).
		const FSandboxPose Mirror = FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.FallTurn);
		const int32 Twist = Run.bTurnForward ? -Run.TurnSide : Run.TurnSide;
		Body.PoseRig.BuildTurns(Twist > 0 ? Body.Tuning.Poses.FallTurn : Mirror, FMath::SmoothStep(0.0, 1.0, Run.TurnShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
}

int32 FSandboxFall::ChooseCrouchPropSide() const
{
	// The head is covered with both forearms (C34: both within 15 cm in 0.6 s): no arm props; nor without a cover in force.
	// (Measured with one arm to the floor in a head's cover too: protect_hit_rising_head had its second forearm there after 1.48 s.)
	const bool bCovering = Body.Tuning.Behaviour.Protect > 0.5 && Body.ElapsedS < Body.Cover->Until();
	if (!bCovering || Body.Cover->Struck() == USandboxBodyController::ECoverPlace::Head)
	{
		return -1;
	}
	if (Body.Cover->Struck() == USandboxBodyController::ECoverPlace::Leg)
	{
		return Body.BoneTable.SideOf(Body.Cover->StruckBoneName()) == 1 ? 0 : 1;
	}
	// The way's left weight is [2], its right [3] (FallWayWeights).
	constexpr double SideMin = 0.1;
	if (Run.Weights[2] - Run.Weights[3] >= SideMin)
	{
		return 0;
	}
	if (Run.Weights[3] - Run.Weights[2] >= SideMin)
	{
		return 1;
	}
	// Straight back or ahead: the hand farther from the chest props (the trunk's and the groin's covers keep the nearer).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxSensedBody* Place = Body.SenseBody(Body.Tuning.Rig.Chest);
	const FSandboxSensedBody* Left = Body.SenseBody(Hands[0]);
	const FSandboxSensedBody* Right = Body.SenseBody(Hands[1]);
	if (!Place || !Place->IsValidBodyInstance() || !Left || !Left->IsValidBodyInstance() || !Right || !Right->IsValidBodyInstance())
	{
		return 1;
	}
	const FVector At = Place->GetCOMPosition();
	return FVector::DistSquared(Left->GetCOMPosition(), At) > FVector::DistSquared(Right->GetCOMPosition(), At) ? 0 : 1;
}
