#include "SandboxCoverPalms.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxCover.h"
#include "SandboxStruggle.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxKnockdownFace.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::IsTrunkBone;

void FSandboxCoverPalms::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateCoverPalms);
	// L3, item 6 (C43): while a body that lies covers a struck trunk, groin or leg, the palms are laid on the struck place over the
	// cover's pose. Let go with the cover, when the body is no longer lying, for a struggle, a pose from outside or a knockdown's
	// face hold, or when a hand from outside takes a holding arm (an offered hand waits for the cover's end).
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Forearms[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	const bool bHeadPalms = Body.Cover->Struck() == USandboxBodyController::ECoverPlace::Head && Life.CoverHeadPalms > 0.5;
	const bool bHeadStruck = Body.Cover->Struck() == USandboxBodyController::ECoverPlace::Head;
	const bool bCovering = Covering(Life.Protect > 0.5, Life.CoverPalms > 0.5, Body.ElapsedS < Body.Cover->Until(), Body.Cover->IsPosed(), bHeadStruck, bHeadPalms,
		Body.States.Now == ESandboxBodyState::Lying);
	// (Not let go for an offered hand: the offer waits for the cover's end, and the palms go with the cover.)
	const bool bFree = !Body.Struggle->State().bAttempting && !Body.IsPosedFromOutside() && !Body.KnockdownFace->IsOn();
	const FSandboxSensedBody* Struck = Body.SenseBody(PlaceBone);
	if (bWanted && !bOn)
	{
		if (WantLapses(Body.ElapsedS >= Body.Cover->Until(), Body.States.Now == ESandboxBodyState::GetUp, Body.IsUpright(), bHeadStruck, bHeadPalms, Struck && Struck->IsValidBodyInstance()))
		{
			bWanted = false;
		}
		else if (bHeadPalms && Body.ElapsedS >= Body.Cover->Until() - Life.PalmTurnOutS - Life.PalmReleaseS)
		{
			// (Not in the last of the cover, where a head's palms are let go: laid and let go in one tick, the hold was counted and never
			// made; the reading of 30 November, evening.)
			bWanted = false;
		}
		else if (bCovering && bFree && Body.Cover->Share() >= 0.5)
		{
			const FTransform StruckNow = Struck->GetUnrealWorldTransform();
			const FVector Place = StruckNow.TransformPositionNoScale(PointLocal);
			const FVector Out = StruckNow.TransformVectorNoScale(OutLocal).GetSafeNormal();
			FVector Up = FVector::UpVector;
			FVector Front = Out;
			// The trunk's own ways when they can be had; otherwise the world's up and the way out of the place.
			FVector OwnUp;
			FVector OwnFront;
			if (Body.PartBodyPalms->TrunkOwnWays(OwnUp, OwnFront))
			{
				Up = OwnUp;
				Front = OwnFront;
			}
			const FVector LeftWay = -FVector::CrossProduct(Up, Front).GetSafeNormal();
			// Which hands: free, not held, not carrying the body, and within the arm's reach of the place.
			bool bUse[2] = { false, false };
			bool bWait = false;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]);
				const FSandboxSensedBody* Forearm = Body.SenseBody(Forearms[Side]);
				const FSandboxSensedBody* Hand = Body.SenseBody(Side == 0 ? FName(TEXT("hand_l")) : FName(TEXT("hand_r")));
				if (!Shoulder || !Forearm || !Hand || !Shoulder->IsValidBodyInstance() || !Forearm->IsValidBodyInstance() || !Hand->IsValidBodyInstance())
				{
					continue;
				}
				const FVector ShoulderAt = Shoulder->GetUnrealWorldTransform().GetLocation();
				const double ReachCm = FVector::Dist(ShoulderAt, Forearm->GetUnrealWorldTransform().GetLocation()) +
					FVector::Dist(Forearm->GetUnrealWorldTransform().GetLocation(), Hand->GetUnrealWorldTransform().GetLocation()) + Life.PalmAlongCm;
				// Within the arm's reach, short of the straight arm a palm cannot lie flat with (a fixed design constant, decision 261).
				constexpr double ReachShare = 0.95;
				bUse[Side] = !Body.PartBodyPalms->IsArmHeld(Side) && !Body.PartBodyPalms->ArmCarries(Side) && FVector::Dist(ShoulderAt, Place) <= ReachShare * ReachCm;
				// A hand that could come but is still being let go by another hold (the face held after a knockdown) is waited
				// for: the palms are laid together.
				bWait = bWait || (bUse[Side] && !Body.PartBodyPalms->IsHandFree(Side));
			}
			if (bWait || (!bUse[0] && !bUse[1]))
			{
				// (No hand reaches the place yet: a leg drawn up by the cover's pose comes within reach.)
				return;
			}
			const bool bBoth = bUse[0] && bUse[1];
			int32 Laid = 0;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				bPalm[Side] = false;
				if (!bUse[Side])
				{
					continue;
				}
				// Two palms on one place lie one above the other along the trunk's own up (on a leg as well), each a little to
				// its own side; one palm lies on the place itself.
				// (The back of a covered head: side by side, each cover_head_spread_cm to its own side, the palms together.)
				const FVector Near = bHeadPalms ? Place + (bBoth ? (Side == 0 ? LeftWay : -LeftWay) * Life.CoverHeadSpreadCm : FVector::ZeroVector)
					: bBoth ? Place + (Side == 0 ? LeftWay : -LeftWay) * Life.PalmStackSideCm + Up * (Side == 0 ? Life.PalmStackCm : -Life.PalmStackCm) : Place;
				FName OnBone = PlaceBone;
				FVector On;
				FVector Way;
				const bool bFound = IsTrunkBone(PlaceBone) ? Body.PartBodyPalms->FindTrunkSurface(Near, Out, OnBone, On, Way) : Body.PartBodyPalms->FindSurface(*Struck->Engine, Near, Out, On, Way);
				const FSandboxSensedBody* OnBody = bFound ? Body.SenseBody(OnBone) : nullptr;
				if (OnBody && OnBody->IsValidBodyInstance())
				{
					const FTransform OnNow = OnBody->GetUnrealWorldTransform();
					Body.PartBodyPalms->StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false, /*bHeadCover*/ bHeadPalms);
					bPalm[Side] = true;
					++Laid;
				}
			}
			bWanted = false;
			bOn = Laid > 0;
			if (bOn)
			{
				++Body.BehaviourView.CoverPalmHolds;
				Body.BehaviourView.CoverPalmHands = Laid;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: lays %d palm(s) on the struck %s over its cover at %.3f s"), Laid, *PlaceBone.ToString(), Body.ElapsedS);
			}
		}
	}
	if (!bOn)
	{
		return;
	}
	bool bKeep = bCovering && bFree;
	if (bKeep && bHeadPalms && Body.ElapsedS >= Body.Cover->Until() - Life.PalmTurnOutS - Life.PalmReleaseS)
	{
		// The palms of a covered head are let go before the cover is, so that the arms are back in the cover's pose (the hands at the
		// head) as it fades: let go with it, an upper arm raised over the head went toward one by the side and its target turned over
		// by 170 to 179 degrees in a frame.
		bKeep = false;
	}
	if (Body.Telemetry.IsRead() && bKeep && bHeadPalms && bPalm[0] && bPalm[1])
	{
		// Measuring only, for a subscriber (AQ-13): the elbows' distance while both palms hold the back of the head (decision 139: as close as they go).
		const FSandboxSensedBody* LeftFore = Body.SenseBody(Forearms[0]);
		const FSandboxSensedBody* RightFore = Body.SenseBody(Forearms[1]);
		if (LeftFore && RightFore && LeftFore->IsValidBodyInstance() && RightFore->IsValidBodyInstance())
		{
			const double GapCm = FVector::Dist(LeftFore->GetUnrealWorldTransform().GetLocation(), RightFore->GetUnrealWorldTransform().GetLocation());
			const double Before = Body.BehaviourView.CoverHeadBothS;
			Body.BehaviourView.CoverHeadBothS += DeltaTime;
			Body.BehaviourView.CoverHeadElbowGapMeanCm = Before > 0.0 ? (Body.BehaviourView.CoverHeadElbowGapMeanCm * Before + GapCm * DeltaTime) / Body.BehaviourView.CoverHeadBothS : GapCm;
			Body.BehaviourView.CoverHeadElbowGapMinCm = Body.BehaviourView.CoverHeadElbowGapMinCm < 0.0 ? GapCm : FMath::Min(Body.BehaviourView.CoverHeadElbowGapMinCm, GapCm);
		}
	}
	for (int32 Side = 0; Side < 2 && bKeep; ++Side)
	{
		if (bPalm[Side])
		{
			bKeep = !Body.PartBodyPalms->IsArmHeld(Side) && Body.PartBodyPalms->UpdatePalm(Side, DeltaTime);
		}
	}
	if (bKeep)
	{
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bPalm[Side])
		{
			Body.PartBodyPalms->ReleasePalm(Side);
			bPalm[Side] = false;
		}
	}
	bOn = false;
}

void FSandboxCoverPalms::Drop()
{
	bWanted = false;
	// (Palms that lie on an earlier cover's place are let go: the new place is taken when the hands are free.)
	for (int32 Side = 0; Side < 2 && bOn; ++Side)
	{
		if (bPalm[Side])
		{
			Body.PartBodyPalms->ReleasePalm(Side);
			bPalm[Side] = false;
		}
	}
	bOn = false;
}
