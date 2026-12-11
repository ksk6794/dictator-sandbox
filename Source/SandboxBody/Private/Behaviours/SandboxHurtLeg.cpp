#include "SandboxHurtLeg.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxBodyShared.h"
#include "SandboxHurtTrunk.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"
#include "SandboxHoldHand.h"

using SandboxBodyShared::ReferenceArmCm;

void FSandboxHurtLeg::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHurtLeg);
	// Audit 10 (life.hurt_leg): the hand of a kicked thigh's side is laid on the struck place, as a person holds what hurts. The
	// thigh only, and only within the arm's reach: the shin and the knee are a bend of the whole trunk away.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const bool bHurt = Life.HurtLeg > 0.5 && LegSide >= 0 && Body.ElapsedS - AtS < Life.HurtLegS;
	const FSandboxSensedBody* Struck = bHurt && !StruckBone.IsNone() ? Body.SenseBody(StruckBone) : nullptr;
	const bool bCan = bHurt && Life.HurtLegPalmS > 0.0 && Body.Tuning.Behaviour.PalmHold > 0.5 && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside() &&
		Struck && Struck->IsValidBodyInstance();
	// Decision 371 (life.hurt_leg_bend): the trunk bends to the thigh while the hand lies on it. (The wrist of an arm that hangs
	// is at the hip joint's height: an upright body reaches no thigh, and the hand hung beside it with its palm turned back.)
	if (DeltaTime > 0.0)
	{
		const bool bBend = bCan && Life.HurtLegBend > 0.0 && HandSide >= 0;
		BendSide = bBend ? HandSide : BendSide;
		BendShare = bBend ? (Life.HurtLegBendInS > 0.0 ? FMath::Min(BendShare + DeltaTime / Life.HurtLegBendInS, 1.0) : 1.0)
			: (Life.HurtLegBendOutS > 0.0 ? FMath::Max(BendShare - DeltaTime / Life.HurtLegBendOutS, 0.0) : 0.0);
	}
	// The place of the hand: on the thigh's surface, from the bruise up toward the hip until it is within the arm
	// (hurt_leg_reach_share of its length to the wrist, the palm's middle beyond it; the whole arm with the share at 0): a person
	// holds a thigh above the bruise sooner than bend down to it. How far up (a share of the way, HurtLegUpMost at most), the
	// place, its way out of the surface and how far it is from the shoulder; with AtUp from 0 on, the place at that share.
	const auto FindPlace = [this, &Life](const FSandboxSensedBody& Thigh, const FVector& ShoulderCm, int32 Side, double AtUp, double& OutUp, FVector& OutOn, FVector& OutWay, double& OutFarCm)
	{
		constexpr int32 Tries = 7;
		const FTransform ThighNow = Thigh.GetUnrealWorldTransform();
		const FVector BruiseCm = ThighNow.TransformPositionNoScale(PlaceLocal);
		FVector Out = ThighNow.TransformVectorNoScale(OutLocal).GetSafeNormal();
		// Along the thigh's own line, from the hip to the knee, and out of it square to that line. (Out the way the blow came,
		// a kick from below, the place lay 7 cm lower and moved along the thigh as the thigh leaned.)
		static const FName Shins[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
		const FSandboxSensedBody* Shin = Body.SenseBody(Shins[LegSide == 1 ? 1 : 0]);
		const FVector Line = Shin && Shin->IsValidBodyInstance() ? (Shin->GetUnrealWorldTransform().GetLocation() - ThighNow.GetLocation()).GetSafeNormal() : FVector::ZeroVector;
		const double BruiseAlongCm = (BruiseCm - ThighNow.GetLocation()) | Line;
		// (With the share at 0, as it was before decision 371: toward the hip joint, out the way the blow came, and the place
		// inside the thigh held to the reach.)
		const bool bAsBefore = Life.HurtLegReachShare <= 0.0 || Line.IsNearlyZero();
		Out = bAsBefore ? Out : (Out - Line * (Out | Line)).GetSafeNormal();
		if (Life.HurtLegTurn > 0.0 && !Out.IsNearlyZero() && !bAsBefore)
		{
			// Round the thigh from the bruise's side toward the body's own side, where the arm hangs (hurt_leg_turn): the forearm
			// of a hand on the thigh's front has to cross before the belly, and the belly of a trunk that bends is in its way (the
			// lower arm lay against spine_02 and the hand stayed 11 cm to the side of its place).
			FVector Under = FVector::CrossProduct(FVector::UpVector, Body.TrunkForward()).GetSafeNormal() * (Side == 0 ? -1.0 : 1.0);
			Under = Under - Line * (Under | Line);
			Under = (Under - Out * (Under | Out)).GetSafeNormal();
			Out = (Out * (1.0 - Life.HurtLegTurn) + Under * Life.HurtLegTurn).GetSafeNormal();
		}
		const double ReachCm = Body.ArmLengthCm[Side] * (Life.HurtLegReachShare > 0.0 ? Life.HurtLegReachShare : 1.0) + PalmMiddleCm;
		bool bFound = false;
		for (int32 Try = 0; Try <= (AtUp >= 0.0 ? 0 : Tries); ++Try)
		{
			const double Up = AtUp >= 0.0 ? AtUp : UpMost * static_cast<double>(Try) / static_cast<double>(Tries);
			FVector On = BruiseCm;
			FVector Way = Out;
			const FVector Inside = bAsBefore ? FMath::Lerp(BruiseCm, ThighNow.GetLocation(), Up) : ThighNow.GetLocation() + Line * (BruiseAlongCm * (1.0 - Up));
			if (Out.IsNearlyZero() || !Body.PartBodyPalms->FindSurface(*Thigh.Engine, Inside, Out, On, Way))
			{
				if (bAsBefore)
				{
					break;
				}
				continue;
			}
			bFound = true;
			OutUp = Up;
			OutOn = On;
			OutWay = Way;
			OutFarCm = FVector::Dist(ShoulderCm, bAsBefore ? Inside : On);
			if (OutFarCm <= ReachCm)
			{
				break;
			}
		}
		return bFound;
	};
	if (HandSide >= 0)
	{
		// The hand is out: it stays for hurt_leg_palm_s, while the body is on its feet and the palm can be laid.
		const int32 Hand = HandSide;
		const FSandboxSensedBody* HandShoulder = Body.SenseBody(Shoulders[Hand]);
		if (bCan && Life.HurtLegReachShare > 0.0 && Body.PalmRun[Hand].bOn && HandShoulder && HandShoulder->IsValidBodyInstance())
		{
			// The place follows the body: down the thigh as the trunk bends to it, up as the body straightens.
			// Fixed: the place goes the whole of its way along the thigh in half a second.
			constexpr double AlongPerS = UpMost / 0.5;
			const FTransform StruckNow = Struck->GetUnrealWorldTransform();
			double Up = UpShare;
			double FarCm = 0.0;
			FVector On;
			FVector Way;
			if (FindPlace(*Struck, HandShoulder->GetUnrealWorldTransform().GetLocation(), Hand, -1.0, Up, On, Way, FarCm))
			{
				UpShare = FMath::FInterpConstantTo(UpShare, Up, DeltaTime, AlongPerS);
				double Unused = 0.0;
				if (FindPlace(*Struck, HandShoulder->GetUnrealWorldTransform().GetLocation(), Hand, UpShare, Unused, On, Way, FarCm))
				{
					Body.PalmRun[Hand].PointLocal = StruckNow.InverseTransformPositionNoScale(On);
					Body.PalmRun[Hand].OutLocal = StruckNow.InverseTransformVectorNoScale(Way);
				}
				// (Out of a straight arm's reach with the trunk as far down as it goes: counted, and the hand is taken off.)
				const bool bFar = FarCm > Body.ArmLengthCm[Hand] + PalmMiddleCm && (Life.HurtLegBend <= 0.0 || BendShare >= 1.0);
				FarS = bFar ? FarS + DeltaTime : 0.0;
			}
		}
		if (bCan && Body.ElapsedS >= Body.DoubledUntilS && Body.ElapsedS < UntilS && !Body.PartBodyPalms->IsArmHeld(Hand) && Body.PalmRun[Hand].bOn && FarS < FarMostS && Body.PartBodyPalms->UpdatePalm(Hand, DeltaTime))
		{
			Body.BehaviourView.HurtLegPalmS += DeltaTime;
			return;
		}
		Body.PartBodyPalms->ReleasePalm(Hand);
		HandSide = -1;
		return;
	}
	const int32 Side = LegSide;
	// (Nor on a body that is doubled over, as the chest's hand: the hand that is out gives way to the doubling above, and one begun
	// in it was taken off a tick later with its one try spent; the third reading of the night's diff.)
	if (!bCan || bTried || StruckBone != Body.ThighBoneName[Side] || Body.ElapsedS - AtS < Life.HurtLegPalmDelayS || Body.FaceHold->Hand() >= 0 || Body.BellyHold->IsOn() ||
		Body.HoldHand->Hand() >= 0 || Body.HurtTrunk->Hand() >= 0 || Body.Swing.bActive || Body.ElapsedS < Body.DoubledUntilS)
	{
		return;
	}
	// (With the bend: a body that stands. One that still catches its balance has its trunk for that.)
	if (Life.HurtLegBend > 0.0 && Body.States.Now != ESandboxBodyState::Standing)
	{
		return;
	}
	// The hand of that side, once it is free (a guard's or a catch's arm is let go first); one try a hit.
	const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]);
	if (!SandboxBodyShared::IsArmFreeForPalm(Shoulder && Shoulder->IsValidBodyInstance(), Body.PartBodyPalms->IsArmHeld(Side), Body.PartBodyPalms->IsHandFree(Side), Body.GuardSide == Side,
		Body.PalmRun[Side].bOn, Body.PalmRun[Side].bLetting))
	{
		return;
	}
	bTried = true;
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	if (Body.ArmLengthCm[Side] <= 0.0)
	{
		Body.ArmLengthCm[Side] = ReferenceArmCm(Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton(), Hands[Side]);
	}
	UpShare = 0.0;
	FarS = 0.0;
	double FarCm = 0.0;
	FVector On;
	FVector Way;
	// (Without the bend the place has to be within a straight arm now; with it the trunk comes down to the place.)
	if (!FindPlace(*Struck, Shoulder->GetUnrealWorldTransform().GetLocation(), Side, -1.0, UpShare, On, Way, FarCm) ||
		(Life.HurtLegBend <= 0.0 && FarCm > Body.ArmLengthCm[Side] + PalmMiddleCm))
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no hand to the hurt %s at %.3f s (%.0f cm from the shoulder, an arm of %.0f cm)"), *StruckBone.ToString(),
			Body.ElapsedS, FarCm, Body.ArmLengthCm[Side]);
		return;
	}
	Body.PartBodyPalms->StartPalm(Side, StruckBone, StruckNow.InverseTransformPositionNoScale(On), StruckNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	Body.PalmRun[Side].TiltDeg = Life.HurtLegTiltDeg;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s hand on the hurt %s at %.3f s (%.0f cm from the shoulder)"), Side == 0 ? TEXT("left") : TEXT("right"),
		*StruckBone.ToString(), Body.ElapsedS, FarCm);
	if (!Body.PartBodyPalms->UpdatePalm(Side, DeltaTime))
	{
		Body.PartBodyPalms->ReleasePalm(Side);
		return;
	}
	HandSide = Side;
	UntilS = Body.ElapsedS + Life.HurtLegPalmS;
	++Body.BehaviourView.HurtLegPalms;
}

bool FSandboxHurtLeg::IsActive() const
{
	return Body.Tuning.Life.HurtLeg > 0.5 || HandSide >= 0;
}
