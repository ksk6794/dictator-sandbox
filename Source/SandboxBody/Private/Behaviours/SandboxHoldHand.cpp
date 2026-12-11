#include "SandboxHoldHand.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxBodyShared.h"
#include "SandboxHurtTrunk.h"
#include "SandboxHurtLeg.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"

void FSandboxHoldHand::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHoldHand);
	// Audit 10 (life.hold_hand): held by a hand or pressed for a while, a standing body brings a free hand to the place. The palm is
	// laid on the body's own surface there by the palm's machinery (L3); the hand from outside is in the way, and the palm ends on it.
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	// What has hold of the trunk: of the hands on it the one that pulls hardest, or the place something presses (the last contact's on
	// the trunk, if it is this frame's). The trunk only: a hand sent across to a held arm stopped 23 to 47 cm short of it, half
	// raised (the films of the first build); and chosen among the trunk's own (the independent reading: with the strongest hold of
	// all, two hands on the chest and a forearm took the place in turns).
	FName Bone = NAME_None;
	FVector PointCm = FVector::ZeroVector;
	const FSandboxBodyHold* Strongest = nullptr;
	for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
	{
		if (Body.GroupOf(Hold.Bone) == ESandboxMuscleGroup::Spine && (!Strongest || Hold.ForceN > Strongest->ForceN))
		{
			Strongest = &Hold;
		}
	}
	if (Strongest)
	{
		Bone = Strongest->Bone;
		PointCm = Strongest->PointCm;
	}
	else if (!Body.Sense.Holds.IsEmpty())
	{
		// Held, and not at the trunk: no place.
	}
	else if (Life.PressLookFromN > 0.0 && Body.SustainedContactN.Size() >= Life.PressLookFromN)
	{
		const FSandboxSensedBody* Felt = !Body.FramePointBone.IsNone() && Body.ElapsedS - Body.FramePointS < Body.PressFreshS &&
			Body.GroupOf(Body.FramePointBone) == ESandboxMuscleGroup::Spine ? Body.SenseBody(Body.FramePointBone) : nullptr;
		if (Felt && Felt->IsValidBodyInstance())
		{
			PressBone = Body.FramePointBone;
			PressLocal = Felt->GetUnrealWorldTransform().InverseTransformPositionNoScale(Body.FramePointCm);
		}
		const FSandboxSensedBody* Pressed = PressBone.IsNone() ? nullptr : Body.SenseBody(PressBone);
		if (Pressed && Pressed->IsValidBodyInstance())
		{
			Bone = PressBone;
			PointCm = Pressed->GetUnrealWorldTransform().TransformPositionNoScale(PressLocal);
		}
	}
	else
	{
		PressBone = NAME_None;
	}
	const bool bHeld = !Bone.IsNone();
	// Fixed: a hold or a press that has been gone this long is over. Until then the same one goes on: its hand stays, and it has had
	// its try (cleared at once, a tick with the place on the body's own palm or on an arm let the hand go and sent it again).
	constexpr double OverS = 0.5;
	if (bHeld)
	{
		FeltS = Body.ElapsedS;
		if (SinceS < 0.0)
		{
			SinceS = Body.ElapsedS;
		}
	}
	else if (Body.ElapsedS - FeltS >= OverS)
	{
		SinceS = -1.0;
		bDone = false;
	}
	const bool bStands = Life.HoldHand > 0.5 && Body.Tuning.Behaviour.PalmHold > 0.5 && Body.States.Now == ESandboxBodyState::Standing && Body.IsUpright() && !Body.IsPosedFromOutside();
	const bool bCan = bStands && bHeld;
	if (HandSide >= 0)
	{
		// The hand is out: it stays while the hold does, for hold_hand_s at most, and while the palm can be laid.
		const int32 Side = HandSide;
		if (bStands && Body.ElapsedS - FeltS < OverS && Body.ElapsedS < UntilS && !Body.PartBodyPalms->IsArmHeld(Side) && Body.PalmRun[Side].bOn && Body.PartBodyPalms->UpdatePalm(Side, DeltaTime))
		{
			Body.BehaviourView.HoldHandS += DeltaTime;
			return;
		}
		Body.PartBodyPalms->ReleasePalm(Side);
		HandSide = -1;
		return;
	}
	if (!bCan || bDone || SinceS < 0.0 || Body.ElapsedS - SinceS < Life.HoldHandDelayS || Body.FaceHold->Hand() >= 0 || Body.BellyHold->IsOn() || Body.HurtLeg->Hand() >= 0 ||
		Body.HurtTrunk->Hand() >= 0)
	{
		return;
	}
	const FSandboxSensedBody* Held = Body.SenseBody(Bone);
	if (!Held || !Held->IsValidBodyInstance())
	{
		return;
	}
	// The hand whose shoulder is nearer, if it is free; else the other. Never the arm that is held, nor the guard's.
	bool bFree[2] = { false, false };
	double FarSq[2] = { 0.0, 0.0 };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]);
		const bool bShoulder = Shoulder && Shoulder->IsValidBodyInstance();
		bFree[Side] = SandboxBodyShared::IsArmFreeForPalm(bShoulder, Body.PartBodyPalms->IsArmHeld(Side), Body.PartBodyPalms->IsHandFree(Side), Body.GuardSide == Side, Body.PalmRun[Side].bOn,
			Body.PalmRun[Side].bLetting);
		FarSq[Side] = bFree[Side] ? FVector::DistSquared(Shoulder->GetCOMPosition(), PointCm) : 0.0;
	}
	const int32 Chosen = ChooseHand(bFree, FarSq);
	// One try a hold, whether a hand could go or not.
	bDone = true;
	if (Chosen < 0)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no free hand for %s, held or pressed since %.2f s, at %.3f s"), *Bone.ToString(), SinceS, Body.ElapsedS);
		return;
	}
	// The surface of the held body that faces out of it at the place.
	const FVector Out = (PointCm - Held->GetCOMPosition()).GetSafeNormal();
	FVector On = PointCm;
	FVector Way = Out;
	if (Out.IsNearlyZero() || !Body.PartBodyPalms->FindSurface(*Held->Engine, PointCm, Out, On, Way))
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no surface of %s for a hand at %.3f s"), *Bone.ToString(), Body.ElapsedS);
		return;
	}
	const FTransform HeldNow = Held->GetUnrealWorldTransform();
	Body.PartBodyPalms->StartPalm(Chosen, Bone, HeldNow.InverseTransformPositionNoScale(On), HeldNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	UE_LOG(LogSandbox, Display, TEXT("Body controller: brings its %s hand to %s, held or pressed since %.2f s, at %.3f s"), Chosen == 0 ? TEXT("left") : TEXT("right"), *Bone.ToString(), SinceS, Body.ElapsedS);
	// Counted once it could be laid (the independent reading: counted before, a hand that never came was one that had).
	if (!Body.PartBodyPalms->UpdatePalm(Chosen, DeltaTime))
	{
		Body.PartBodyPalms->ReleasePalm(Chosen);
		return;
	}
	HandSide = Chosen;
	UntilS = Body.ElapsedS + Life.HoldHandS;
	++Body.BehaviourView.HoldHands;
}

bool FSandboxHoldHand::IsActive() const
{
	return Body.Tuning.Life.HoldHand > 0.5 || HandSide >= 0;
}
