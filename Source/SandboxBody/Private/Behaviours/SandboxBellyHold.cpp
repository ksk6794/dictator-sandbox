#include "SandboxBellyHold.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxFaceHold.h"

void FSandboxBellyHold::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateBellyHold);
	// R5, C38 (behaviour.belly_hold): while doubled over after a blow into the belly or the groin, both hands on the struck place, either
	// side of it across the trunk, held on the struck body as it moves; let go from where they were as the doubling ends, the body falls
	// or anything poses it from outside.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FSandboxSensedBody* Struck = Body.SenseBody(StruckBone);
	const bool bCan = Holds(Life.BellyHold > 0.5, Body.IsUpright(), Body.States.Now == ESandboxBodyState::GetUp, Body.IsPosedFromOutside(), Body.GuardSide >= 0,
		Body.FaceHold->Hand() >= 0, Body.ElapsedS < Body.DoubledUntilS) && Struck && Struck->IsValidBodyInstance() && Animation;
	if (!bCan)
	{
		for (int32 Side = 0; Side < 2 && bPlaced && Animation; ++Side)
		{
			if (Body.PalmRun[Side].bOn)
			{
				Body.PartBodyPalms->ReleasePalm(Side);
			}
			else
			{
				Body.PartBodyPalms->ReleaseHoldHand((Body.PalmRun[Side].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), Side, PointCm[Side], Life.BellyHoldBlendS);
			}
		}
		bOn = false;
		bPlaced = false;
		return;
	}
	if (Body.ElapsedS < FromS)
	{
		return;
	}
	// Both hands free first: an arm still being let go by the face hold or the guard waits until its weight has gone (a new point at the
	// weight it has would make its hand's target jump).
	if (!bPlaced && (!Body.PartBodyPalms->IsHandFree(0) || !Body.PartBodyPalms->IsHandFree(1)))
	{
		return;
	}
	// The place on the body's surface, out toward where the blow came from and across the trunk either way, all in the struck body's
	// frame as it is now (level across, square to that way).
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	const FVector Away = StruckNow.TransformVectorNoScale(AwayLocal);
	const FVector Place = StruckNow.TransformPositionNoScale(PlaceLocal) + Away * Life.BellyHoldOutCm;
	FVector Across = FVector::CrossProduct(FVector::UpVector, Away).GetSafeNormal();
	if (Across.IsNearlyZero())
	{
		Across = FVector::CrossProduct(FVector::UpVector, Body.TrunkForward()).GetSafeNormal();
	}
	if (Across.IsNearlyZero())
	{
		return;
	}
	const FVector Points[2] = { Place + Across * Life.BellyHoldSpreadCm, Place - Across * Life.BellyHoldSpreadCm };
	// Each hand takes the point nearer to its own shoulder, chosen once as the hands are placed: chosen again every tick, a body that
	// turned while it held swapped the hands' points (a jump of twice the spread).
	if (!bPlaced)
	{
		const FSandboxSensedBody* Left = Body.SenseBody(Shoulders[0]);
		bSwap = Left && FVector::DistSquared(Left->GetCOMPosition(), Points[1]) < FVector::DistSquared(Left->GetCOMPosition(), Points[0]);
	}
	if (Life.PalmHold > 0.5 && (Body.PartBodyPalms->IsArmHeld(0) || Body.PartBodyPalms->IsArmHeld(1) || (bPlaced && !(Body.PalmRun[0].bOn && Body.PalmRun[1].bOn))))
	{
		// L3: not while a hand from outside holds either arm, before the hands are placed or after (the independent reading of 29
		// November: asked only as they were placed, a grab in the middle of the hold left the held arm at twice its strength); and a
		// hold placed the older way while the palm's switch came on is let go the older way.
		for (int32 Side = 0; Side < 2 && bPlaced; ++Side)
		{
			if (Body.PalmRun[Side].bOn)
			{
				Body.PartBodyPalms->ReleasePalm(Side);
			}
			else
			{
				Body.PartBodyPalms->ReleaseHoldHand((Body.PalmRun[Side].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), Side, PointCm[Side], Life.BellyHoldBlendS);
			}
		}
		Body.PartBodyPalms->ReleasePalm(0);
		Body.PartBodyPalms->ReleasePalm(1);
		bOn = false;
		bPlaced = false;
		return;
	}
	if (Life.PalmHold > 0.5)
	{
		// L3, item 5 (behaviour.palm_hold): both palms on the struck place, each on its own side of it, on the struck body's surface
		// (taken once, as the hands are placed), the elbows back by the body.
		bool bBoth = true;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (!Body.PalmRun[Side].bOn)
			{
				// The trunk's outermost surface there, whichever of its bodies has it (FindTrunkSurface): the belly's own shape lies 9 cm
				// behind the chest's and the pelvis's, and a palm laid on it was held off by those two. The place is kept on that body.
				// One palm above the other (the left the upper), each a little to its own side: side by side with the fingers toward
				// the middle the two hands lay across each other and neither reached the belly.
				const FVector OwnSide = (Points[(Side == 0) == !bSwap ? 0 : 1] - Place).GetSafeNormal();
				FVector Near = Place - Away * Life.BellyHoldOutCm + OwnSide * Life.PalmStackSideCm + FVector::UpVector * (Side == 0 ? Life.PalmStackCm : -Life.PalmStackCm);
				// (behaviour.belly_hold_up_cm: up the trunk, from the pelvis toward the chest as the body is now.)
				if (Life.BellyHoldUpCm > 0.0)
				{
					const FSandboxSensedBody* TrunkLow = Body.SenseBody(Body.Tuning.Rig.Pelvis);
					const FSandboxSensedBody* TrunkHigh = Body.SenseBody(Body.Tuning.Rig.Chest);
					if (TrunkLow && TrunkHigh && TrunkLow->IsValidBodyInstance() && TrunkHigh->IsValidBodyInstance())
					{
						Near += (TrunkHigh->GetCOMPosition() - TrunkLow->GetCOMPosition()).GetSafeNormal() * Life.BellyHoldUpCm;
					}
				}
				FVector On = Near;
				FVector Way = Away;
				FName OnBone = StruckBone;
				const FSandboxSensedBody* OnBody = Struck;
				if (Body.PartBodyPalms->FindTrunkSurface(Near, Away, OnBone, On, Way))
				{
					OnBody = Body.SenseBody(OnBone);
				}
				const FTransform OnNow = OnBody->GetUnrealWorldTransform();
				Body.PartBodyPalms->StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
			}
			bBoth = Body.PartBodyPalms->UpdatePalm(Side, DeltaTime) && bBoth;
			PointCm[Side] = Body.PalmRun[Side].WristCm;
		}
		if (!bPlaced && bBoth)
		{
			++Body.BehaviourView.BellyHolds;
		}
		bPlaced = true;
		if (bBoth)
		{
			// (The hold's older measure: the farther of the two palms' gaps at each moment, at least over the hold.)
			const double Farther = FMath::Max(Body.PalmRun[0].GapCm, Body.PalmRun[1].GapCm);
			if (Body.PalmRun[0].GapCm >= 0.0 && Body.PalmRun[1].GapCm >= 0.0)
			{
				Body.BehaviourView.BellyHoldGapMinCm = Body.BehaviourView.BellyHoldGapMinCm < 0.0 ? Farther : FMath::Min(Body.BehaviourView.BellyHoldGapMinCm, Farther);
			}
			return;
		}
		// A palm that cannot be laid: both hands are let go, and the hold is over.
		Body.PartBodyPalms->ReleasePalm(0);
		Body.PartBodyPalms->ReleasePalm(1);
		bOn = false;
		bPlaced = false;
		return;
	}
	if (bPlaced && (Body.PalmRun[0].bOn || Body.PalmRun[1].bOn))
	{
		// (The palm's switch went off in the middle of a hold by the palms: let go.)
		Body.PartBodyPalms->ReleasePalm(0);
		Body.PartBodyPalms->ReleasePalm(1);
		bOn = false;
		bPlaced = false;
		return;
	}
	// (AQ-12, the night's review: both arms or neither: a hold one of whose arms the claims refuse is begun at a later tick.)
	for (int32 Side = 0; Side < 2 && !bPlaced; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (End != INDEX_NONE && !Body.PartBodyLimbs->MayWriteLimb((Body.PalmRun[Side].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), End, FSandboxLimbClaims::EWrite::Place))
		{
			return;
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (End == INDEX_NONE)
		{
			continue;
		}
		const FVector Point = Points[(Side == 0) == !bSwap ? 0 : 1];
		if (!bPlaced)
		{
			Body.PartBodyPalms->PlaceArm((Body.PalmRun[Side].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), Hands[Side], Point, 1.0, Life.BellyHoldBlendS, /*bElbowDown*/ true, /*bAnatomicHinge*/ true);
		}
		else
		{
			Body.PartBodyLimbs->MoveLimb((Body.PalmRun[Side].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), *Animation, End, Point);
		}
		PointCm[Side] = Point;
	}
	if (!bPlaced)
	{
		++Body.BehaviourView.BellyHolds;
	}
	bPlaced = true;
	// Measuring only: how close both hands have come to their points at once (the farther of the two).
	{
		double FartherCm = 0.0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FSandboxSensedBody* HandBody = Body.SenseBody(Hands[Side]);
			FartherCm = HandBody ? FMath::Max(FartherCm, FVector::Dist(HandBody->GetCOMPosition(), PointCm[Side])) : FartherCm;
		}
		Body.BehaviourView.BellyHoldGapMinCm = Body.BehaviourView.BellyHoldGapMinCm < 0.0 ? FartherCm : FMath::Min(Body.BehaviourView.BellyHoldGapMinCm, FartherCm);
	}
}
