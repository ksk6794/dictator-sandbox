#include "SandboxCover.h"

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
	FSandboxBehaviourView::FCover& Cover = Body.BehaviourView.Covers.AddDefaulted_GetRef();
	Cover.Place = PlaceNames[static_cast<int32>(Place)];
	Cover.HitS = Body.ElapsedS;
	Cover.HitNs = HitNs;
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
		HitNs, *Cover.Place, *Bone.ToString(), Body.ElapsedS, FSandboxBodyTuning::StateName(Body.States.Now), UntilS);
	// L3, C43 (behaviour.cover_palms): the struck place, for the palms to be laid on over the cover's pose: where the blow met the
	// struck body if it was this frame's (an impulse given at the body's middle has none: then the trunk's front, or a leg's), kept on
	// that body. Nothing with the switch at 0.
	Body.CoverPalms->bWanted = false;
	// (Palms that lie on an earlier cover's place are let go: the new place is taken when the hands are free.)
	for (int32 Side = 0; Side < 2 && Body.CoverPalms->bOn; ++Side)
	{
		if (Body.CoverPalms->bPalm[Side])
		{
			Body.ReleasePalm(Side);
			Body.CoverPalms->bPalm[Side] = false;
		}
	}
	Body.CoverPalms->bOn = false;
	if (Body.Tuning.Behaviour.CoverPalms > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5 && Place == USandboxBodyController::ECoverPlace::Head && Body.Tuning.Behaviour.CoverHeadPalms > 0.5)
	{
		// Decision 139: both palms together on the back of the head, the elbows before the face. The back of the head is the head's
		// surface seen from behind the trunk's own front; not when it faces the floor (the hands would go under the head).
		const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
		FVector Up;
		FVector Front;
		FVector On;
		FVector Out;
		if (Head && Head->IsValidBodyInstance() && Body.TrunkOwnWays(Up, Front) && Body.FindSurface(*Head->Engine, Head->GetCOMPosition(), -Front, On, Out) &&
			Out.Z > -Body.Tuning.Behaviour.CoverHeadFloorShare)
		{
			const FTransform HeadNow = Head->GetUnrealWorldTransform();
			Body.CoverPalms->PlaceBone = Body.Tuning.Rig.Head;
			Body.CoverPalms->PointLocal = HeadNow.InverseTransformPositionNoScale(On);
			Body.CoverPalms->OutLocal = HeadNow.InverseTransformVectorNoScale(Out);
			Body.CoverPalms->bWanted = true;
		}
	}
	else if (Body.Tuning.Behaviour.CoverPalms > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5 && Place != USandboxBodyController::ECoverPlace::Head)
	{
		const FSandboxSensedBody* Struck = Body.SenseBody(Bone);
		FVector Up;
		FVector Front;
		if (Struck && Struck->IsValidBodyInstance() && Body.TrunkOwnWays(Up, Front))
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
			const bool bFound = IsTrunkBone(Bone) ? Body.FindTrunkSurface(Near, Way, OnBone, On, Out) : Body.FindSurface(*Struck->Engine, Near, Way, On, Out);
			const FSandboxSensedBody* OnBody = bFound ? Body.SenseBody(OnBone) : nullptr;
			// Not a place on the trunk's back: the palms would be aimed at it through the trunk (the reach is a distance only).
			if (OnBody && OnBody->IsValidBodyInstance() && (!IsTrunkBone(OnBone) || FVector::DotProduct(Out, Front) > -0.2))
			{
				const FTransform OnNow = OnBody->GetUnrealWorldTransform();
				Body.CoverPalms->PlaceBone = OnBone;
				Body.CoverPalms->PointLocal = OnNow.InverseTransformPositionNoScale(On);
				Body.CoverPalms->OutLocal = OnNow.InverseTransformVectorNoScale(Out);
				Body.CoverPalms->bWanted = true;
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
		Body.GiveUpGetUp(ESandboxGiveUp::Protect, FString::Printf(TEXT("hit on the %s with %.1f N*s"), *Cover.Place, HitNs));
		Body.bProtectGivenUp = true;
	}
}

void FSandboxCover::Measure()
{
	// C34 (read only): the gap from the nearer of each side's forearm and hand to the place covered after a hit, while the cover is held
	// (the place's points below); a limb is taken as a ball 4 cm in radius.
	if (Body.BehaviourView.Covers.Num() == 0 || Body.ElapsedS > UntilS)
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
			const bool bCoveredSince = Body.BehaviourView.Covers.Num() > 0 && Body.BehaviourView.Covers.Last().HitS > LegHitS;
			if (!bCoveredSince && !Body.IsUpright())
			{
				Start(USandboxBodyController::ECoverPlace::Leg, LegHitNs, LegBone);
				// Its times are measured from the hit, the wait included (C34).
				Body.BehaviourView.Covers.Last().HitS = LegHitS;
			}
		}
	}
	if (bOn && StruckPlace == USandboxBodyController::ECoverPlace::Leg && Body.ElapsedS < UntilS && Body.BehaviourView.Covers.Num() > 0 &&
		Body.BehaviourView.Covers.Last().LetGoForHoldS < 0.0 && HasNewLegHold(LegHoldsAtCover))
	{
		UntilS = Body.ElapsedS;
		Body.BehaviourView.Covers.Last().LetGoForHoldS = Body.ElapsedS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: a hand takes hold of a covered leg at %.2f s: the cover is let go"), Body.ElapsedS);
	}
}
