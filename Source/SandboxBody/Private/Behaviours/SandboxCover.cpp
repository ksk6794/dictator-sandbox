#include "SandboxCover.h"
#include "SandboxBodyGaze.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxCarryAim.h"
#include "SandboxGetUp.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxCoverPalms.h"
#include "SandboxKnockdownFace.h"
#include "SandboxFear.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::IsTrunkBone;


void FSandboxCover::Start(USandboxBodyController::ECoverPlace Place, double HitNs, FName Bone, double UnjudgedNs)
{
	static const TCHAR* const PlaceNames[] = { TEXT("head"), TEXT("trunk"), TEXT("groin"), TEXT("leg") };
	const TCHAR* const PlaceName = PlaceNames[static_cast<int32>(Place)];
	FSandboxBehaviourView::FCover& Cover = Body.BehaviourView.Covers.AddDefaulted_GetRef();
	Cover.Place = PlaceName;
	Cover.HitS = Body.ElapsedS;
	Cover.HitNs = HitNs;
	bCovered = true;
	CoverHitS = Body.ElapsedS;
	bLetGoForHold = false;
	StruckPlace = Place;
	StruckBone = Bone;
	UntilS = Body.ElapsedS + Body.Tuning.Behaviour.ProtectHoldS;
	// behaviour.protect_held_leg: the leg holds there are as a leg's cover begins, whichever way it began (the third reading); only one
	// taken since lets the cover go. Read only otherwise.
	if (Place == USandboxBodyController::ECoverPlace::Leg)
	{
		LegHoldsAtCover = LegHoldsNow();
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: hit of %.1f N*s on the %s (%s) at %.2f s while %s: it covers it until %.2f s"),
		HitNs, PlaceName, *Bone.ToString(), Body.ElapsedS, FSandboxBodyTuning::StateName(Body.States.Now), UntilS);
	// L3, C43 (behaviour.cover_palms): the struck place, for the palms to be laid on over the cover's pose: where the blow met the
	// struck body if it was this frame's (an impulse given at the body's middle has none: then the trunk's front, or a leg's), kept on
	// that body. Nothing with the switch at 0.
	Body.CoverPalms->Drop();
	if (Body.Tuning.Behaviour.CoverPalms > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5 && Place == USandboxBodyController::ECoverPlace::Head && Body.Tuning.Behaviour.CoverHeadPalms > 0.5)
	{
		// Decision 139: both palms together on the back of the head, the elbows before the face. The back of the head is the head's
		// surface seen from behind the trunk's own front; not when it faces the floor (the hands would go under the head).
		const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
		FVector Up;
		FVector Front;
		FVector On;
		FVector Out;
		if (Head && Head->IsValidBodyInstance() && Body.PartBodyPalms->TrunkOwnWays(Up, Front) && Body.PartBodyPalms->FindSurface(*Head->Engine, Head->GetCOMPosition(), -Front, On, Out) &&
			Out.Z > -Body.Tuning.Behaviour.CoverHeadFloorShare)
		{
			const FTransform HeadNow = Head->GetUnrealWorldTransform();
			Body.CoverPalms->Want(Body.Tuning.Rig.Head, HeadNow.InverseTransformPositionNoScale(On), HeadNow.InverseTransformVectorNoScale(Out));
		}
	}
	else if (Body.Tuning.Behaviour.CoverPalms > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5 && Place != USandboxBodyController::ECoverPlace::Head)
	{
		const FSandboxSensedBody* Struck = Body.SenseBody(Bone);
		FVector Up;
		FVector Front;
		if (Struck && Struck->IsValidBodyInstance() && Body.PartBodyPalms->TrunkOwnWays(Up, Front))
		{
			const FVector Middle = Struck->GetCOMPosition();
			// (Only a point taken in this tick is this blow's: a leg's cover begins protect_leg_wait_s after its blow, the curl after
			// the body has come to lie.)
			// (0.02 s: the hits of a physics step are felt in the next tick, 1/90 s later.)
			const FVector Near = Body.FrameBone == Bone && Body.ElapsedS - Body.FramePointS < 0.02 ? Body.FramePointCm : Middle;
			FVector Way = FVector::DistSquared(Near, Middle) >= 4.0 ? Near - Middle : Front;
			// behaviour.cover_leg_across: a limb's place without the blow's point is on its side toward the trunk's front across its
			// length (its length the way from its joint to its middle), not at its end (a thigh drawn up points along that front).
			if (Body.Tuning.Behaviour.CoverLegAcross > 0.5 && !IsTrunkBone(Bone) && FVector::DistSquared(Near, Middle) < 4.0)
			{
				const FVector Length = (Middle - Struck->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
				const FVector Across = (Front - Length * (Front | Length)).GetSafeNormal();
				const FVector UpAcross = (Up - Length * (Up | Length)).GetSafeNormal();
				Way = !Across.IsNearlyZero() ? Across : !UpAcross.IsNearlyZero() ? UpAcross : Way;
			}
			FName OnBone = Bone;
			FVector On;
			FVector Out;
			const bool bFound = IsTrunkBone(Bone) ? Body.PartBodyPalms->FindTrunkSurface(Near, Way, OnBone, On, Out) : Body.PartBodyPalms->FindSurface(*Struck->Engine, Near, Way, On, Out);
			const FSandboxSensedBody* OnBody = bFound ? Body.SenseBody(OnBone) : nullptr;
			// Not a place on the trunk's back: the palms would be aimed at it through the trunk (the reach is a distance only).
			if (OnBody && OnBody->IsValidBodyInstance() && (!IsTrunkBone(OnBone) || FVector::DotProduct(Out, Front) > -0.2))
			{
				const FTransform OnNow = OnBody->GetUnrealWorldTransform();
				Body.CoverPalms->Want(OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Out));
			}
		}
	}
	// A get_up in force is interrupted: it protects, then goes on, at most behaviour.command_tries times (an attempt given up for it is
	// counted in GiveUpGetUp).
	if (Body.States.Now != ESandboxBodyState::GetUp)
	{
		Body.InterruptCommand(TEXT("hit"));
	}
	if (Body.States.Now == ESandboxBodyState::GetUp)
	{
		Cover.bGaveUp = true;
		// getup.strict_release (a): the hit takes the world's pull before the attempt is given up, as it would while led (decision 20).
		// Without it the attempt ended inside FeelFrame before the get-up's flinch judged the hit, and the pull faded from its full share
		// over carry_release_s (the audit's reader, 28 November 2026).
		// (Not in a roll: nothing of the world pulls on a body that rolls, UpdateRoll.)
		if (Body.Tuning.GetUp.StrictRelease > 0.5 && Body.IsLed() && !Body.GetUpRunner->State().bRolling && Body.Tuning.GetUp.CarryYieldNs > 0.0 && UnjudgedNs > 0.0)
		{
			Body.CarryAim->TakeByHit(UnjudgedNs, TEXT("as it gives the attempt up to cover itself"), Bone);
		}
		Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::Protect, FString::Printf(TEXT("hit on the %s with %.1f N*s"), PlaceName, HitNs));
		Body.bProtectGivenUp = true;
	}
}

void FSandboxCover::Measure()
{
	// C34 (read only): the gap from the nearer of each side's forearm and hand to the place covered after a hit, while the cover is held
	// (the place's points below); a limb is taken as a ball 4 cm in radius. For a subscriber only (AQ-13).
	if (!Body.Telemetry.IsRead() || Body.BehaviourView.Covers.Num() == 0 || Body.ElapsedS > UntilS)
	{
		return;
	}
	static const FName Limbs[2][2] = { { FName(TEXT("lowerarm_l")), FName(TEXT("hand_l")) }, { FName(TEXT("lowerarm_r")), FName(TEXT("hand_r")) } };
	static const FName Thighs[2] = { FName(TEXT("thigh_l")), FName(TEXT("thigh_r")) };
	static const FName Calves[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
	const FSandboxSensedBody* HeadBody = Body.SenseBody(Body.Tuning.Rig.Head);
	const FSandboxSensedBody* ChestBody = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (!HeadBody || !HeadBody->IsValidBodyInstance() || !ChestBody || !ChestBody->IsValidBodyInstance())
	{
		return;
	}
	// The place as points with a radius: the head's middle; the chest's; the groin, 8 cm forward of between the hip joints (the thighs' origins), 5 cm;
	// a leg, the nearer of the struck side's thigh and calf, 7 cm.
	TArray<FVector, TInlineAllocator<2>> Points;
	double PlaceRadiusCm = 7.0;
	if (StruckPlace == USandboxBodyController::ECoverPlace::Head)
	{
		Points.Add(HeadBody->GetCOMPosition());
		PlaceRadiusCm = Body.Tuning.Perception.HeadRadiusCm;
	}
	else if (StruckPlace == USandboxBodyController::ECoverPlace::Trunk)
	{
		Points.Add(ChestBody->GetCOMPosition());
		PlaceRadiusCm = Body.Tuning.Perception.TrunkRadiusCm;
	}
	else if (StruckPlace == USandboxBodyController::ECoverPlace::Groin)
	{
		// The front of the groin: 8 cm forward of the point between the hip joints, which lies deep in the pelvis (measured there, a hand
		// on the groin read 14 to 16 cm off).
		Points.Add((Body.Mesh->GetBoneLocation(Thighs[0]) + Body.Mesh->GetBoneLocation(Thighs[1])) * 0.5 + Body.TrunkForward() * 8.0);
		PlaceRadiusCm = 5.0;
	}
	else
	{
		const int32 Side = Body.BoneTable.SideOf(StruckBone) == 1 ? 1 : 0;
		for (const FName& Segment : { Thighs[Side], Calves[Side] })
		{
			const FSandboxSensedBody* SegmentBody = Body.SenseBody(Segment);
			if (SegmentBody && SegmentBody->IsValidBodyInstance())
			{
				Points.Add(SegmentBody->GetCOMPosition());
			}
		}
	}
	constexpr double LimbRadiusCm = 4.0;
	FSandboxBehaviourView::FCover& Cover = Body.BehaviourView.Covers.Last();
	double Gaps[2] = { TNumericLimits<double>::Max(), TNumericLimits<double>::Max() };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FName& Limb : Limbs[Side])
		{
			const FSandboxSensedBody* LimbBody = Body.SenseBody(Limb);
			if (LimbBody && LimbBody->IsValidBodyInstance())
			{
				for (const FVector& Point : Points)
				{
					Gaps[Side] = FMath::Min(Gaps[Side], FVector::Dist(LimbBody->GetCOMPosition(), Point) - PlaceRadiusCm - LimbRadiusCm);
				}
			}
		}
		Cover.GapCm[Side] = FMath::Min(Cover.GapCm[Side], Gaps[Side]);
	}
	if (Cover.OneWithinS < 0.0 && FMath::Min(Gaps[0], Gaps[1]) <= 10.0)
	{
		Cover.OneWithinS = Body.ElapsedS - Cover.HitS;
	}
	if (Cover.BothWithinS < 0.0 && FMath::Max(Gaps[0], Gaps[1]) <= 15.0)
	{
		Cover.BothWithinS = Body.ElapsedS - Cover.HitS;
	}
	// The head's fastest way down from 0.1 s after the hit (the hit's own throw left out) while covered: C16's limit at the floor.
	if (Body.ElapsedS - Cover.HitS >= 0.1)
	{
		Cover.HeadDownMps = FMath::Max(Cover.HeadDownMps, -HeadBody->GetUnrealWorldVelocity().Z * 0.01);
	}
}

TArray<FSandboxBodyHold> FSandboxCover::LegHoldsNow() const
{
	TArray<FSandboxBodyHold> Legs;
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		if (Body.GroupOf(Hold.Bone) == ESandboxMuscleGroup::Legs)
		{
			Legs.Add(Hold);
		}
	}
	return Legs;
}

bool FSandboxCover::HasNewLegHold(const TArray<FSandboxBodyHold>& Before) const
{
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		if (Body.GroupOf(Hold.Bone) == ESandboxMuscleGroup::Legs &&
			!Before.ContainsByPredicate([&Hold](const FSandboxBodyHold& Other) { return Other.Holder == Hold.Holder && Other.Bone == Hold.Bone; }))
		{
			return true;
		}
	}
	return false;
}

void FSandboxCover::UpdateHeldLeg()
{
	SANDBOX_SCOPE(UpdateHeldLegCover);
	// R10's gate (behaviour.protect_held_leg; C35): two hands that came for the ankles pressed 40.6 N*s into the feet 0.11 s before their
	// grips closed, and the leg was covered for it (the arms then held every limb, and a struggle never reached the legs). A leg struck
	// waits protect_leg_wait_s: a hand that takes hold of a leg meanwhile made no blow. A leg's cover is let go when a hand takes hold of
	// a leg: the arms cannot cover a leg a hand holds.
	// Only a hold taken since answers, by its hand and its bone: a hand that held an ankle before the other leg was kicked is no sign the
	// kick was a hand (the second reading), and a hand that lets one ankle go and takes the other leg is (the third).
	const bool bProtectOn = Body.Tuning.Behaviour.Protect > 0.5;
	const bool bOn = bProtectOn && Body.Tuning.Behaviour.ProtectHeldLeg > 0.5;
	if (bLegPending)
	{
		if (!bProtectOn)
		{
			// The cover switched off during the wait: nothing is covered, as with it off (the third reading).
			bLegPending = false;
		}
		else if (bOn && HasNewLegHold(LegHoldsAtHit))
		{
			bLegPending = false;
			++Body.BehaviourView.LegCoversWithheld;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a leg struck at %.2f s (%.1f N*s) is taken hold of by %.2f s: not covered"),
				LegHitS, LegHitNs, Body.ElapsedS);
		}
		// Due, or this rule switched off during the wait (then it is covered at once, as with it off).
		else if (Body.ElapsedS >= LegDueS - KINDA_SMALL_NUMBER || !bOn)
		{
			bLegPending = false;
			// A cover begun since the leg was struck (the same blow on another place, or another blow) keeps the arms (the second reading:
			// a head covered meanwhile lost its arms to the leg, and one blow interrupted a command twice). Down or rising was judged at the
			// hit (FeelFrame); now only an upright body is not covered (a get-up given up meanwhile for another reason still is).
			const bool bCoveredSince = bCovered && CoverHitS > LegHitS;
			if (!bCoveredSince && !Body.IsUpright())
			{
				Start(USandboxBodyController::ECoverPlace::Leg, LegHitNs, LegBone);
				// Its times are measured from the hit, the wait included (C34).
				Body.BehaviourView.Covers.Last().HitS = LegHitS;
				CoverHitS = LegHitS;
			}
		}
	}
	if (bOn && StruckPlace == USandboxBodyController::ECoverPlace::Leg && Body.ElapsedS < UntilS && bCovered &&
		!bLetGoForHold && HasNewLegHold(LegHoldsAtCover))
	{
		UntilS = Body.ElapsedS;
		Body.BehaviourView.Covers.Last().LetGoForHoldS = Body.ElapsedS;
		bLetGoForHold = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: a hand takes hold of a covered leg at %.2f s: the cover is let go"), Body.ElapsedS);
	}
}

void FSandboxCover::TickPose(double DeltaTime, bool bPoseWanted, bool bAfraidNear, bool bCommandAside, bool bOfferAside, bool bHeardLater)
{
	const FSandboxBehaviourTuning& Limits = Body.Tuning.Behaviour;
	// The protective pose: lying (or going down from an attempt it gave up afraid or to cover a struck place) while it stays down, or for
	// protect_hold_s after a hit that starts a cover (StartCover: the head, the trunk, the groin, a leg; step 6 in part).
	const bool bDownNow = Body.States.Now == ESandboxBodyState::Lying || (Body.States.Now == ESandboxBodyState::Falling && (Body.bAfraidGivenUp || Body.bProtectGivenUp));
	const bool bCovering = Limits.Protect > 0.5 && Body.ElapsedS < UntilS;
	const bool bPose = HoldsPose(bPoseWanted, bCovering, bDownNow, Body.bHeldUp);
	// Covering after a hit, the struck place's pose; staying down, the head's.
	const USandboxBodyController::ECoverPlace WantedPlace = bCovering ? StruckPlace : USandboxBodyController::ECoverPlace::Head;
	if (bPose != bPosed || (bPose && WantedPlace != PosePlace))
	{
		// C39 (behaviour.command_cover_react): the pose let go, in this tick, for a command heard is that command's first change of a target
		// (not while a hit's cover holds it: the second reading; only when the pose would still be held to stay down but for the command, the
		// body down and not held up: a cover that timed out, a leg taken hold of or a body held up is no answer to it, the third).
		const int32 AsideRecord = Body.bGetUpCommanded ? Body.CommandRecord : Body.Offer->State().bActive ? Body.Offer->State().CommandIndex : INDEX_NONE;
		if (bHeardLater && bPosed && !bPose && !bCovering && bAfraidNear && bDownNow && !Body.bHeldUp && (bCommandAside || bOfferAside) &&
			Body.BehaviourView.Commands.IsValidIndex(AsideRecord) && Body.BehaviourView.Commands[AsideRecord].CoverLetGoS < 0.0)
		{
			Body.BehaviourView.Commands[AsideRecord].CoverLetGoS = Body.ElapsedS;
		}
		bPosed = bPose;
		PosePlace = WantedPlace;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s %s"), Body.ElapsedS, bPose ? TEXT("the body covers itself") : TEXT("the body lets its cover go"));
		Body.PartBodyPose->ApplyPose(Limits.ProtectBlendS);
	}
	if (bPose)
	{
		Body.BehaviourView.ProtectS += DeltaTime;
	}
	// Its muscles come up to hold the pose and go down again over the pose's blend (exact: nothing while the share is 0).
	const double WantedShare = bPose ? 1.0 : 0.0;
	if (PoseShare != WantedShare)
	{
		PoseShare = SandboxBodyShared::EaseShare(PoseShare, WantedShare, Limits.ProtectBlendS, DeltaTime);
		Body.PartBodyMuscles->PushTuningToControls();
	}
	// Audit 10 (life.cover_tire): a cover held with no hit tires: its legs, trunk and neck let go, the arms stay.
	SinceS = !bPose ? -1.0 : SinceS < 0.0 ? Body.ElapsedS : SinceS;
	const double TireGoal = IsTired(Body.Tuning.Life.CoverTire > 0.5, bPose, bCovering, Body.ElapsedS - SinceS, Body.Tuning.Life.CoverTireAfterS) ? 1.0 : 0.0;
	if (TireNow != TireGoal)
	{
		TireNow = SandboxBodyShared::EaseShare(TireNow, TireGoal, Body.Tuning.Life.CoverTireInS, DeltaTime);
		Body.PartBodyMuscles->PushTuningToControls();
	}
	Body.BehaviourView.CoverTireMax = FMath::Max(Body.BehaviourView.CoverTireMax, TireNow);
	Body.BehaviourView.CoverTiredS += TireNow >= 0.5 ? DeltaTime : 0.0;
	// Decision 435 (life.cover_peek): a body that stays down afraid under the head's cover peeks now and then at the one it fears.
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	FVector PeekViewerCm;
	const bool bPeekCan = Life.CoverPeek > 0.5 && bPose && PosePlace == USandboxBodyController::ECoverPlace::Head && !bCovering && bAfraidNear && SinceS >= 0.0 &&
		Body.ElapsedS - SinceS >= Life.CoverPeekAfterS && Body.PartBodyGaze->NearestViewer(Limits.NearCm + Limits.NearMarginCm, PeekViewerCm);
	if (!bPeekCan)
	{
		PeekDueS = -1.0;
		PeekUntilS = -1.0;
	}
	else if (PeekUntilS >= 0.0)
	{
		if (Body.ElapsedS >= PeekUntilS)
		{
			PeekUntilS = -1.0;
			PeekDueS = Body.ElapsedS + FMath::Lerp(Life.CoverPeekEveryMinS, FMath::Max(Life.CoverPeekEveryMaxS, Life.CoverPeekEveryMinS),
				Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::CoverPeek, PeekDraws));
		}
	}
	else if (PeekDueS < 0.0)
	{
		PeekDueS = Body.ElapsedS + Life.CoverPeekEveryMinS * Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::CoverPeek, PeekDraws);
	}
	else if (Body.ElapsedS >= PeekDueS)
	{
		PeekDueS = -1.0;
		PeekUntilS = Body.ElapsedS + Life.CoverPeekS;
		++Body.BehaviourView.CoverPeeks;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the covered body peeks at the player at %.3f s, for %.2f s"), Body.ElapsedS, Life.CoverPeekS);
	}
	const double PeekGoal = PeekUntilS >= 0.0 ? 1.0 : 0.0;
	if (PeekShare != PeekGoal)
	{
		PeekShare = SandboxBodyShared::EaseShare(PeekShare, PeekGoal, Life.CoverPeekInS, DeltaTime);
		Body.PartBodyMuscles->PushTuningToControls();
	}
	Body.BehaviourView.CoverPeekMax = FMath::Max(Body.BehaviourView.CoverPeekMax, PeekShare);
}

void FSandboxCover::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// R10, step 5: a body that covers itself lying holds the pose with the protect_* muscles, in by its share (none at 0: exact).
	if (PoseShare > 0.0)
	{
		const FSandboxBehaviourTuning& Behaviour = Body.Tuning.Behaviour;
		const double Wanted = Group == ESandboxMuscleGroup::Spine ? Behaviour.ProtectSpineNmPerRad : Group == ESandboxMuscleGroup::Neck ? Behaviour.ProtectNeckNmPerRad :
			Group == ESandboxMuscleGroup::Arms ? Behaviour.ProtectArmsNmPerRad : Group == ESandboxMuscleGroup::Legs ? Behaviour.ProtectLegsNmPerRad : -1.0;
		if (Wanted >= 0.0)
		{
			// Audit 10 (life.cover_tire): a tired cover's legs, trunk and neck have less of it (all of it at 0: exact).
			// Decision 435 (life.cover_peek): a peek's neck and trunk are not tired while it peeks.
			const double Peeking = Group == ESandboxMuscleGroup::Neck || Group == ESandboxMuscleGroup::Spine ? PeekShare : 0.0;
			const double Tired = Group == ESandboxMuscleGroup::Arms ? 0.0 : TireNow * Body.Tuning.Life.CoverTireShare * (1.0 - Peeking);
			const double Share = Tired > 0.0 ? PoseShare * (1.0 - Tired) : PoseShare;
			Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Wanted, Share);
			Values.DampingS = FMath::Lerp(Values.DampingS, Behaviour.ProtectDampingS, Share);
		}
	}
}
