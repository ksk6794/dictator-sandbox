#include "SandboxHurtTrunk.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyPose.h"

#include "SandboxBodyController.h"
#include "SandboxCover.h"
#include "SandboxStruggle.h"
#include "SandboxOffer.h"
#include "SandboxCoverPalms.h"
#include "SandboxKnockdownFace.h"
#include "SandboxBodyShared.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"
#include "SandboxHoldHand.h"
#include "SandboxHurtLeg.h"

using SandboxBodyShared::IsTrunkBone;
using SandboxBodyShared::ReferenceArmCm;

void FSandboxHurtTrunk::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHurtTrunk);
	// Audit 10 (life.hurt_trunk): once it stands again, a body struck on the chest or a shoulder from the front lays a hand on the
	// place, as a person holds what hurts; by the palm's machinery (L3), as the hurt thigh's hand.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const FSandboxSensedBody* Struck = StruckBone.IsNone() ? nullptr : Body.SenseBody(StruckBone);
	// Decision 517 (life.hurt_trunk_lying): a lying body's struck place is held while it lies, no cover, struggle or held face has the
	// arms, and no cover has begun since (the cover takes the place: its own palms lie on it).
	const bool bLying = bStruckLying;
	const ESandboxBodyState HoldState = bLying ? ESandboxBodyState::Lying : ESandboxBodyState::Standing;
	const bool bLyingFree = !bLying || ((Body.Tuning.Behaviour.Protect <= 0.5 || Body.ElapsedS >= Body.Cover->Until()) && Body.Cover->Share() <= 0.0 && !Body.CoverPalms->IsOn() &&
		!Body.KnockdownFace->IsOn() && !Body.Struggle->State().bAttempting && !Body.Offer->State().bActive && !Body.bGetUpCommanded);
	const bool bCan = (bLying ? Life.HurtTrunkLying > 0.5 && Body.States.Now == ESandboxBodyState::Lying : Life.HurtTrunk > 0.5 && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp) &&
		Body.Tuning.Behaviour.PalmHold > 0.5 && !Body.IsPosedFromOutside() && bLyingFree && Struck && Struck->IsValidBodyInstance();
	if (HandSide >= 0)
	{
		// The hand is out: it stays for hurt_trunk_s, while the body is on its feet, no balance asks for the arm and the palm can be laid.
		const int32 Hand = HandSide;
		// (Standing only: a new hit's flinch takes it off, so that the hands are free for a struck face or belly; the second reading.)
		if (bCan && Body.States.Now == HoldState && Body.ElapsedS >= Body.DoubledUntilS && Body.ElapsedS < UntilS && !Body.PartBodyPalms->IsArmHeld(Hand) && Body.PalmRun[Hand].bOn &&
			Body.PartBodyPalms->UpdatePalm(Hand, DeltaTime))
		{
			Body.BehaviourView.HurtTrunkPalmS += DeltaTime;
			return;
		}
		Body.PartBodyPalms->ReleasePalm(Hand);
		HandSide = -1;
		return;
	}
	// One try a hit, within hurt_trunk_within_s of it (a hand that comes to a blow long past is no answer to it), on a body that
	// stands: one that catches its balance has its arms for that.
	if (bTried)
	{
		return;
	}
	// (Decision 517: a lying body that a hand has hold of gives the try up: the hand that came to take hold is no blow to nurse, and
	// a hold has the body's answer of its own.)
	if (TryLapses(bCan, Body.ElapsedS - AtS, Life.HurtTrunkWithinS, bLying, !Body.Sense.Holds.IsEmpty()))
	{
		bTried = true;
		return;
	}
	const bool bBusy = Body.FaceHold->Hand() >= 0 || Body.BellyHold->IsOn() || Body.HoldHand->Hand() >= 0 || Body.HurtLeg->Hand() >= 0 || Body.Swing.bActive ||
		!Body.Sense.Holds.IsEmpty() || Body.ElapsedS < Body.DoubledUntilS;
	if (!TryNow(Body.States.Now == HoldState, Body.ElapsedS - AtS, Life.HurtTrunkDelayS, bBusy))
	{
		return;
	}
	bTried = true;
	// Which hand: across from a struck shoulder; for the chest the hand across from the side struck, and for its middle either,
	// by the run's chance.
	const int32 StruckSide = Body.BoneTable.SideOf(StruckBone);
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	FVector PointCm = StruckNow.TransformPositionNoScale(PlaceLocal);
	const FVector Out = StruckNow.TransformVectorNoScale(OutLocal).GetSafeNormal();
	const FSandboxSensedBody* Left = Body.SenseBody(Shoulders[0]);
	const FSandboxSensedBody* Right = Body.SenseBody(Shoulders[1]);
	if (!Left || !Right || !Left->IsValidBodyInstance() || !Right->IsValidBodyInstance())
	{
		return;
	}
	const FVector LeftCm = Left->GetUnrealWorldTransform().GetLocation();
	const FVector RightCm = Right->GetUnrealWorldTransform().GetLocation();
	// Fixed: within this of the line between the shoulders' middle the chest's "middle" is struck.
	constexpr double MiddleCm = 5.0;
	const double Across = (PointCm - (LeftCm + RightCm) * 0.5) | (LeftCm - RightCm).GetSafeNormal();
	int32 Side = StruckSide == 0 ? 1 : StruckSide == 1 ? 0 : Across > MiddleCm ? 1 : Across < -MiddleCm ? 0 :
		Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::HurtTrunk, Draws) < 0.5 ? 0 : 1;
	// Decision 517: a lying body does not send the arm it lies on (as the cover's palms and the held face do not); the other, if free of it.
	if (bLying && Body.PartBodyPalms->ArmCarries(Side))
	{
		if (Body.PartBodyPalms->ArmCarries(1 - Side))
		{
			bTried = true;
			return;
		}
		Side = 1 - Side;
	}
	if (Body.PartBodyPalms->IsArmHeld(Side) || !Body.PartBodyPalms->IsHandFree(Side) || Body.GuardSide == Side || Body.PalmRun[Side].bOn || Body.PalmRun[Side].bLetting)
	{
		return;
	}
	if (Body.ArmLengthCm[Side] <= 0.0)
	{
		Body.ArmLengthCm[Side] = ReferenceArmCm(Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton(), Hands[Side]);
	}
	// Fixed: the palm's middle beyond the wrist, as for the hurt thigh.
	// (The palm ends about 5 cm from the chest at its middle, 2 to 3 cm of air, as the thigh's does: two readers of the films saw a
	// hand that hovers. A place moved across the chest and down, 34 cm from the shoulder for 26, left the gap as it was: it is not
	// the elbow's fold. Open.)
	constexpr double PalmMiddleCm = 6.0;
	const double FarCm = FVector::Dist(Side == 0 ? LeftCm : RightCm, PointCm);
	FVector On = PointCm;
	FVector Way = Out;
	// Decision 517: a lying body's belly or chest is one surface with the trunk's other bodies, as for the cover's palms (on the struck
	// body's own shape alone the hand on a lying belly stayed 4 cm over it).
	FName OnBone = StruckBone;
	const bool bFound = FarCm <= Body.ArmLengthCm[Side] + PalmMiddleCm && !Out.IsNearlyZero() && (bLying && IsTrunkBone(StruckBone) ? Body.PartBodyPalms->FindTrunkSurface(PointCm, Out, OnBone, On, Way) : Body.PartBodyPalms->FindSurface(*Struck->Engine, PointCm, Out, On, Way));
	const FSandboxSensedBody* OnBody = bFound ? Body.SenseBody(OnBone) : nullptr;
	if (!OnBody || !OnBody->IsValidBodyInstance())
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no hand to the struck %s at %.3f s (%.0f cm from the shoulder)"), *StruckBone.ToString(), Body.ElapsedS, FarCm);
		return;
	}
	const FTransform OnNow = OnBody->GetUnrealWorldTransform();
	Body.PartBodyPalms->StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	Body.PalmRun[Side].TiltDeg = Body.Tuning.Life.HurtPalmTiltDeg;
	// Decision 372 (life.hurt_trunk_elbow_*): the elbow out before the chest. (Down and back by the side, the palm's own way for
	// a place under the shoulder, the forearm came round the chest's corner and lay against it, 351 contacts in 2.2 s, and the
	// hand stood on past the corner, its palm 3 to 5 cm from the chest: the owner's "held near the place, at a distance".)
	Body.PalmRun[Side].PoleOwn = FVector(Life.HurtTrunkElbowOut, Life.HurtTrunkElbowFore, -Life.HurtTrunkElbowDown);
	UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s hand on the struck %s at %.3f s (%.0f cm from the shoulder%s)"), Side == 0 ? TEXT("left") : TEXT("right"),
		*StruckBone.ToString(), Body.ElapsedS, FarCm, bLying ? TEXT(", lying") : TEXT(""));
	if (!Body.PartBodyPalms->UpdatePalm(Side, DeltaTime))
	{
		Body.PartBodyPalms->ReleasePalm(Side);
		return;
	}
	HandSide = Side;
	UntilS = Body.ElapsedS + Life.HurtTrunkS;
	++Body.BehaviourView.HurtTrunkPalms;
}

bool FSandboxHurtTrunk::IsActive() const
{
	return Body.Tuning.Life.HurtTrunk > 0.5 || Body.Tuning.Life.HurtTrunkLying > 0.5 || HandSide >= 0;
}
