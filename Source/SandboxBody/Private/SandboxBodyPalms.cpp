#include "SandboxBodyPalms.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyController.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxPerception.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxStruggle.h"
#include "Behaviours/SandboxOffer.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxBellyHold.h"
#include "Behaviours/SandboxFaceHold.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsControlComponent.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Chaos/PBDCollisionConstraints.h"
#include "Chaos/RigidParticles.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "SandboxCore.h"
#include "SandboxParamStore.h"
#include "SandboxShapes.h"
#include "SandboxTiming.h"
#include "SandboxUnits.h"

using SandboxBodyShared::IsTrunkBone;

bool FSandboxBodyPalms::PlaceArm(ESandboxLimbUser User, FName Hand, const FVector& WorldLocation, double Weight, double BlendS, bool bElbowDown, bool bAnatomicHinge)
{
	USandboxAnimInstance* Animation = Body.bStarted ? Body.AnimInstance() : nullptr;
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Hand);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (!Animation || Root == INDEX_NONE)
	{
		return false;
	}
	// AQ-12: asked of the claims first, so that a refused user does not bend another's arm either.
	if (!Body.PartBodyLimbs->ClaimLimbWrite(User, End, Weight > 0.0 ? FSandboxLimbClaims::EWrite::Place : FSandboxLimbClaims::EWrite::LetGo))
	{
		return false;
	}
	const bool bLeft = Body.BoneTable.SideOf(Hand) == 0;
	// A reach bends the elbow back and out; a guard keeps it down, so that the forearm stands before the face.
	Animation->SetLimbBend(End, bElbowDown ? FVector(bLeft ? 0.3 : -0.3, 0.2, -1.0).GetSafeNormal() : FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector::XAxisVector,
		/*bEaseTwice*/ bElbowDown, bAnatomicHinge);
	FSandboxJointLimits Shoulder;
	FSandboxJointLimits Elbow;
	if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), Shoulder) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), Elbow))
	{
		Animation->SetLimbRanges(End, Shoulder, Elbow);
	}
	Body.PartBodyLimbs->WriteLimbTargetClaimed(TEXT("PlaceArm"), *Animation, End, WorldLocation, Weight, BlendS);
	return true;
}


void FSandboxBodyPalms::StopGuard()
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	if (Body.GuardSide >= 0 && Body.Perceiver->bGuardPlaced)
	{
		// Let go at its last point. (Carried with the chest as the holds' hands are, the side counted as being let go and a new threat on it
		// within guard_blend_s got no raised arm, where the guard rises again 0.15 s after it: taken back, the fifth window's last reading.
		// A guarding body that falls keeps this hand up there for the blend; perception only.)
		if (USandboxAnimInstance* Animation = Body.AnimInstance())
		{
			const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Body.GuardSide]);
			if (End != INDEX_NONE)
			{
				Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Guard, TEXT("StopGuard"), *Animation, End, Body.Perceiver->GuardPointCm, 0.0, Body.Tuning.Perception.GuardBlendS);
			}
		}
	}
	// L7 (perception.guard_both): the second arm let go the same way.
	if (Body.GuardSecond >= 0 && Body.bGuardSecondPlaced)
	{
		if (USandboxAnimInstance* Animation = Body.AnimInstance())
		{
			const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Body.GuardSecond]);
			if (End != INDEX_NONE)
			{
				Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Guard, TEXT("StopGuard"), *Animation, End, Body.GuardSecondPointCm, 0.0, Body.Tuning.Perception.GuardBlendS);
			}
		}
	}
	Body.GuardSecond = -1;
	Body.bGuardSecondPlaced = false;
	Body.bGuardSecondBlocked = false;
	Body.Perceiver->GuardTowardCm = FVector::ZeroVector;
	Body.GuardSide = -1;
	Body.Perceiver->GuardOn = NAME_None;
	Body.Perceiver->bGuardPlaced = false;
}


bool FSandboxBodyPalms::IsGradedArmFree(int32 Side) const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	if (End == INDEX_NONE)
	{
		return false;
	}
	// Its own placement aside, nothing else places the arm (a hold of the face or the belly, a palm, a catch, a hand offered, the event
	// guard, a palm on a tabletop, a hand that holds it, the protective pose), and the hand is not let go from another's hold.
	const bool bOwn = Body.bGradedPlaced[Side];
	const bool bOthers = !bOwn && (Animation->GetLimbWeight(End) > 0.0 || Animation->GetLimbGoalWeight(End) > 0.0);
	return !bOthers && !IsArmHeld(Side) && Side != Body.FaceHold->HandSide && !Body.BellyHold->bOn && !Body.PalmRun[Side].bOn && !Body.PalmRun[Side].bLetting &&
		!Body.bHoldReleasing[Side] && !(Body.FallRunner->Run.bActive && Body.FallRunner->Run.bCatching[Side]) && !(Body.Offer->Run.bActive && Body.Offer->Run.Side == Side) && Body.GuardSide != Side &&
		Body.GuardSecond != Side && !Body.TablePalms->Run.bPlaced[Side] && !Body.TablePalms->Run.bReleasing[Side] && !Body.Cover->bPosed;
}


bool FSandboxBodyPalms::FindSurface(const FBodyInstance& SensedBody, const FVector& NearCm, const FVector& FromWay, FVector& OutPointCm, FVector& OutWay) const
{
	// From a point 30 cm out toward where the blow came from, the nearest point of the body's shapes: the surface as the blow met it,
	// also for an impulse given at the body's middle (10 cm behind the head's centre of mass is still inside the head). Read only.
	const FVector Outside = NearCm + FromWay.GetSafeNormal() * 30.0;
	FVector On = NearCm;
	const float Far = SandboxShapes::DistanceToBody(SensedBody, Outside, On);
	if (Far > UE_KINDA_SMALL_NUMBER)
	{
		OutPointCm = On;
		OutWay = (Outside - On).GetSafeNormal();
		return !OutWay.IsNearlyZero();
	}
	return false;
}


double FSandboxBodyPalms::PalmArmScale(FName ChildBone) const
{
	// (A body that lies holds its arms with about a seventh of a standing body's spring, 6 N*m/rad for 40: at twice that, an arm of a body slumped against a wall
	// could not lift its hand to its head, 21 cm short; FR-62, decision 171.)
	const double Strength = Body.States.Now == ESandboxBodyState::Lying && Body.Tuning.Behaviour.PalmArmStrengthLying > 0.0 ? Body.Tuning.Behaviour.PalmArmStrengthLying
		: Body.Tuning.Behaviour.PalmArmStrength;
	return 1.0 + (Strength - 1.0) * PalmArmShare(ChildBone);
}


double FSandboxBodyPalms::PalmArmShare(FName ChildBone) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((Body.PalmRun[Side].bPlaced || Body.bPalmAimCarried[Side]) && (ChildBone == Chain[Side][0] || ChildBone == Chain[Side][1] || ChildBone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = Body.AnimInstance();
			const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			const double Weight = End != INDEX_NONE ? FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 0.0;
			// (Not over a cover's pose, whose arms have the cover's own strength, three times the body's: twice that pressed
			// the palms on a covered belly with 107 to 125 N.)
			// (By the cover's share, not its flag: the flag goes as the cover ends, in the tick the palms are let go, while the
			// cover's strength still fades for protect_blend_s; the second reading.)
			// (And by all of it: switched at the share's end, the arm gained 40% in a tick, 0.34 s into being let go; the third reading.)
			return Weight * (1.0 - FMath::Clamp(Body.Cover->PoseShare, 0.0, 1.0));
		}
	}
	return 0.0;
}


bool FSandboxBodyPalms::IsPalmArmStrong() const
{
	return Body.PalmRun[0].bPlaced || Body.PalmRun[1].bPlaced || Body.bPalmAimCarried[0] || Body.bPalmAimCarried[1] || Body.bPalmArmWasStrong;
}


bool FSandboxBodyPalms::IsArmHeld(int32 Side) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (const FSandboxBodyHold& Each : Body.Sense.Holds)
	{
		if (Each.Bone == Chain[Side][0] || Each.Bone == Chain[Side][1] || Each.Bone == Chain[Side][2])
		{
			return true;
		}
	}
	return false;
}


void FSandboxBodyPalms::StartPalm(int32 Side, FName Bone, const FVector& PointLocal, const FVector& OutLocal, bool bBehind, bool bHeadCover)
{
	USandboxBodyController::FPalmHold& Hold = Body.PalmRun[Side];
	Hold = USandboxBodyController::FPalmHold();
	Hold.bOn = true;
	Hold.bBehind = bBehind;
	Hold.bHeadCover = bHeadCover;
	Hold.Bone = Bone;
	Hold.PointLocal = PointLocal;
	Hold.OutLocal = OutLocal;
}


bool FSandboxBodyPalms::UpdatePalm(int32 Side, double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePalm);
	// L3, item 1: the palm's middle on a point of the struck body's surface, facing it. The wrist is what the placement moves, so its
	// target is the place, a little inside the surface, less the hand's length to the palm's middle along the surface and the hand's
	// thickness out of it; the hand is turned to lie that way; and the target is moved slowly by what the palm still misses (the arm
	// sags under its own weight).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	USandboxBodyController::FPalmHold& Hold = Body.PalmRun[Side];
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
	const FSandboxSensedBody* Struck = Body.SenseBody(Hold.Bone);
	const FSandboxSensedBody* Hand = Body.SenseBody(Hands[Side]);
	const FSandboxSensedBody* Upper = Body.SenseBody(Uppers[Side]);
	const FSandboxSensedBody* Lower = Body.SenseBody(Lowers[Side]);
	Body.PartBodyPose->SetPalmAxes();
	if ((!Hold.bOn && !Hold.bLetting) || !Animation || End == INDEX_NONE || !Struck || !Struck->IsValidBodyInstance() || !Hand || !Hand->IsValidBodyInstance() ||
		!Upper || !Upper->IsValidBodyInstance() || !Lower || !Lower->IsValidBodyInstance() || Body.PalmLocal[Side].IsNearlyZero())
	{
		return false;
	}
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	const FVector Out = StruckNow.TransformVectorNoScale(Hold.OutLocal).GetSafeNormal();
	const FVector Goal = StruckNow.TransformPositionNoScale(Hold.PointLocal) - Out * Life.PalmPressCm;
	// The hand lies along the forearm's way over the surface: from about where the elbow will be (below and a little behind the
	// shoulder; up and out for the back of the head) toward the place, less its part out of the surface.
	const FVector Shoulder = Upper->GetUnrealWorldTransform().GetLocation();
	const double UpperCm = FVector::Dist(Shoulder, Lower->GetUnrealWorldTransform().GetLocation());
	// The trunk's own up and forward: the world's for a body that is upright (as it was measured), the body's own for one that
	// lies (from the pelvis to between the shoulders, and square to the line of the shoulders).
	FVector UpWay = FVector::UpVector;
	FVector Ahead = Body.TrunkForward();
	if (!Body.IsUpright())
	{
		const FSandboxSensedBody* Other = Body.SenseBody(Uppers[1 - Side]);
		const FSandboxSensedBody* Hips = Body.SenseBody(FName(TEXT("pelvis")));
		if (Other && Other->IsValidBodyInstance() && Hips && Hips->IsValidBodyInstance())
		{
			const FVector OtherShoulder = Other->GetUnrealWorldTransform().GetLocation();
			const FVector Along = ((Shoulder + OtherShoulder) * 0.5 - Hips->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector ToRight = (Side == 0 ? OtherShoulder - Shoulder : Shoulder - OtherShoulder).GetSafeNormal();
			const FVector Front = FVector::CrossProduct(ToRight, Along).GetSafeNormal();
			if (!Along.IsNearlyZero() && !Front.IsNearlyZero())
			{
				UpWay = Along;
				Ahead = Front;
			}
		}
	}
	const FVector Outward = FVector::CrossProduct(UpWay, Ahead).GetSafeNormal() * (Side == 0 ? -1.0 : 1.0);
	if (!Hold.bPlaced)
	{
		Hold.bHigh = FVector::DotProduct(Goal - Shoulder, UpWay) > 0.0;
	}
	// (A place above the shoulder is reached from before the chest and below: the palm on a struck cheek has its wrist by the chin
	// and its fingers toward the ear. Reached from below the shoulder, the wrist would be 15 cm from it, a fold the elbow cannot make.)
	// (The back of the head: out, up and forward by behaviour.palm_behind_elbow_*; decision 133: up and out, the forearm lay across the
	// back of the head and the fingers stood out past the far ear.)
	// (A covered head's elbows: in the trunk's own frame, which for a body that lies is not the mesh's: given in the mesh's, the elbows of
	// a body on its back went out to the sides of the head, not up before the face.)
	const FVector HeadElbowWay = (Outward * Life.PalmHeadElbowOut + UpWay * Life.PalmHeadElbowUp + Ahead * Life.PalmHeadElbowFore).GetSafeNormal();
	const FVector ElbowAbout = Shoulder + (Hold.bHeadCover ? HeadElbowWay
		: Hold.bBehind ? (Outward * Life.PalmBehindElbowOut + UpWay * Life.PalmBehindElbowUp + Ahead * Life.PalmBehindElbowFore).GetSafeNormal()
		: Hold.bHigh ? Outward * 0.3 - UpWay * 0.5 + Ahead * 0.7 : Outward * 0.1 - UpWay * 0.3 - Ahead * 0.5) * UpperCm;
	// (A place below the shoulder, on the trunk: the forearm lies across the trunk's front and the hand points to the body's middle,
	// a little down. Pointed down, with the elbow behind, the forearm met the flank and held the palm 8 cm off the belly.)
	// (Only on the trunk: on a limb, a struck thigh, the hand lies along its own forearm's way, as on the head.)
	FVector Along = Hold.bHeadCover || Hold.bBehind || Hold.bHigh || !IsTrunkBone(Hold.Bone) ? Goal - ElbowAbout : -Outward - UpWay * 0.25;
	Along = (Along - Out * (Along | Out)).GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		Along = (UpWay - Out * (UpWay | Out)).GetSafeNormal();
	}
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return false;
	}
	const FTransform HandNow = Hand->GetUnrealWorldTransform();
	const FVector PalmWay = HandNow.GetRotation().RotateVector(Body.PalmLocal[Side]);
	const FVector PalmLine = HandNow.TransformPositionNoScale(Body.HandAlongLocal[Side] * Life.PalmAlongCm);
	if (Body.HandThickCm[Side] < 0.0)
	{
		// The hand's own thickness at the palm's middle, from its shape, once: 20 cm out of the palm and back to the nearest point of it.
		FVector OnHand;
		const float Far = SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + PalmWay * 20.0, OnHand);
		Body.HandThickCm[Side] = Far > 0.0f ? FMath::Clamp(20.0 - static_cast<double>(Far), 0.0, 5.0) : 1.5;
		{
			FVector Unused;
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the %s hand's shape at the palm's middle: %.1f cm out of the palm, %.1f cm out of its back; %.1f cm beyond the palm's middle along the hand"),
				Side == 0 ? TEXT("left") : TEXT("right"), 20.0 - Far, 20.0 - SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine - PalmWay * 20.0, Unused),
				30.0 - SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + HandNow.GetRotation().RotateVector(Body.HandAlongLocal[Side]) * 30.0, Unused));
		}
		FSandboxPoseRig::ReadJointLimits(Body.Mesh, Hands[Side], Body.PalmWristLimits[Side]);
	}
	const double ThickCm = Body.HandThickCm[Side];
	// Where the palm's middle is now, on the hand's surface, and how far from the struck body's (0 inside it or on it).
	const FVector PalmNow = PalmLine + PalmWay * ThickCm;
	FVector OnStruck;
	float GapCm = SandboxShapes::DistanceToBody(*Struck->Engine, PalmNow, OnStruck);
	if (IsTrunkBone(Hold.Bone))
	{
		static const FName Trunk[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
		for (const FName& Each : Trunk)
		{
			const FSandboxSensedBody* SensedBody = Body.SenseBody(Each);
			const float EachGap = SensedBody && SensedBody->IsValidBodyInstance() && Each != Hold.Bone ? SandboxShapes::DistanceToBody(*SensedBody->Engine, PalmNow, OnStruck) : -1.0f;
			GapCm = EachGap >= 0.0f && (GapCm < 0.0f || EachGap < GapCm) ? EachGap : GapCm;
		}
	}
	if (Hold.bPlaced && Hold.FullS < 0.0 && Animation->GetLimbWeight(End) >= 0.999)
	{
		Hold.FullS = Body.ElapsedS;
	}
	// What the hand's body presses on the struck body with (the frame's contacts, summed by OnBodyHit), smoothed over a tenth of a second.
	const bool bContact = Hold.FrameNs > 0.0;
	// (A hand that lies on the other hand of the same hold has arrived as well: it is moved in no further.)
	const bool bOnHand = Hold.FrameHandNs > 0.0;
	{
		const double Follow = DeltaTime > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / 0.1) : 1.0;
		Hold.PressN += ((DeltaTime > 0.0 ? Hold.FrameNs / DeltaTime : 0.0) - Hold.PressN) * Follow;
		Hold.FrameNs = 0.0;
		Hold.FrameHandNs = 0.0;
	}
	// The rest of L3 (decision 133): the palm comes to a point palm_approach_cm out of the surface first, and goes in from there once it
	// is near that point (or palm_approach_max_s after its weight is whole, or as soon as the hand touches the struck body).
	const bool bApproach = Life.PalmApproachCm > 0.0;
	if (bApproach && Hold.bPlaced && Hold.ApproachShare > 0.0)
	{
		if (Hold.ApproachInFromS < 0.0)
		{
			const FVector OutThere = Goal + Out * (Life.PalmPressCm + Life.PalmApproachCm);
			if (bContact || (Hold.FullS >= 0.0 && (FVector::Dist(PalmNow, OutThere) <= Life.PalmApproachNearCm || Body.ElapsedS - Hold.FullS >= Life.PalmApproachMaxS)))
			{
				Hold.ApproachInFromS = Body.ElapsedS;
			}
		}
		if (Hold.ApproachInFromS >= 0.0)
		{
			const double InShare = Life.PalmApproachInS > 0.0 ? FMath::Clamp((Body.ElapsedS - Hold.ApproachInFromS) / Life.PalmApproachInS, 0.0, 1.0) : 1.0;
			Hold.ApproachShare = 1.0 - FMath::SmoothStep(0.0, 1.0, InShare);
		}
	}
	const double ApproachOutCm = bApproach ? Life.PalmApproachCm * Hold.ApproachShare : 0.0;
	// Whether the hand is still on the struck body's own frame (it has come as far as its target takes it): the servo adds up only then.
	// (Added up while the arm still travelled, it took the way the arm had yet to go, 7 to 10 cm, and pressed 36 N when the hand came.)
	const bool bHandStill = Life.PalmSeekStillCmPerS <= 0.0 ||
		(Hand->GetUnrealWorldVelocity() - Struck->Engine->GetUnrealWorldVelocityAtPoint(PalmNow)).Size() <= Life.PalmSeekStillCmPerS;
	if (Hold.bPlaced && Life.PalmServoPerS > 0.0 && Hold.FullS >= 0.0 && Body.ElapsedS - Hold.FullS >= Life.PalmServoAfterS && bApproach && Hold.ApproachShare > 0.0 && bHandStill)
	{
		// While it comes to the point out there, the servo takes what the palm misses of that point, all of it: what the pose leaves
		// between the target and the hand (its trunk is not the body's, and the arm sags) is the same out there and on the place.
		const FVector Miss = Goal + Out * ApproachOutCm - PalmNow;
		const FVector Servo = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Miss * FMath::Min(Life.PalmServoPerS * DeltaTime, 1.0);
		Hold.ServoLocal = StruckNow.InverseTransformVectorNoScale(Servo.GetClampedToMaxSize(Life.PalmServoMaxCm));
	}
	else if (Hold.bPlaced && Life.PalmServoPerS > 0.0 && Hold.FullS >= 0.0 && Body.ElapsedS - Hold.FullS >= Life.PalmServoAfterS && (!bApproach || Hold.ApproachShare <= 0.0))
	{
		FVector Miss = Goal - PalmNow;
		const bool bSeek = Life.PalmSeekCmPerS > 0.0;
		if (bSeek || bContact || bOnHand || (GapCm >= 0.0f && GapCm <= 0.2f))
		{
			// A hand that touches is moved along the surface only: pressed no harder for what is left of the way in (its heel or its
			// fingers meet a round head before the palm's middle does).
			Miss -= Out * (Miss | Out);
		}
		if (bSeek && (bContact || bOnHand || Hold.PressN >= Life.PalmPressMinN || !bHandStill))
		{
			// (Nor while the hand still travels: the miss along the surface added up the way the arm had yet to go, as the press did;
			// the reading of 30 November, evening.)
			// Held by contact: a hand that touches stays where it touches. (Moved along the surface by what its palm's middle
			// missed, the target went on along the head while the hand held on by its edge, 10 to 16 cm, and the hand slid off.)
			Miss = FVector::ZeroVector;
		}
		FVector Servo = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Miss * FMath::Min(Life.PalmServoPerS * DeltaTime, 1.0);
		if (Hold.PressN > Life.PalmPressMaxN)
		{
			// And one that presses too hard is taken back out.
			Servo += Out * Life.PalmEaseCmPerS * DeltaTime;
		}
		else if (bSeek && Hold.PressN < Life.PalmPressMinN && !bOnHand && bHandStill)
		{
			// Held by contact (decision 140): a hand that presses too little, or not at all, is moved in until it presses; the arm
			// sags and the head sways, and a palm put at a point by the place rested off it (the back of the head, 1.1 cm; the thigh).
			Servo -= Out * Life.PalmSeekCmPerS * DeltaTime;
		}
		Hold.ServoLocal = StruckNow.InverseTransformVectorNoScale(Servo.GetClampedToMaxSize(Life.PalmServoMaxCm));
	}
	const FVector Moved = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Out * ApproachOutCm;
	FVector Wrist = Goal - Along * Life.PalmAlongCm + Out * ThickCm + Moved;
	{
		// Never nearer its own shoulder than the elbow can fold to (palm_reach_min_share of the arm's length): out along the line
		// from the shoulder. The hand then bends at the wrist to reach the place: it lies from that wrist toward the place, over
		// the surface, and the wrist is put where such a hand begins (twice: the second wrist is again a little too near).
		const double ArmCm = UpperCm + FVector::Dist(Lower->GetUnrealWorldTransform().GetLocation(), HandNow.GetLocation());
		const double LeastCm = Life.PalmReachMinShare * ArmCm;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FVector FromShoulder = Wrist - Shoulder;
			if (FromShoulder.SizeSquared() >= LeastCm * LeastCm || FromShoulder.IsNearlyZero())
			{
				break;
			}
			Wrist = Shoulder + FromShoulder.GetSafeNormal() * LeastCm;
			FVector Bent = Goal + Out * ThickCm + Moved - Wrist;
			Bent = (Bent - Out * (Bent | Out)).GetSafeNormal();
			if (Bent.IsNearlyZero())
			{
				break;
			}
			Along = Bent;
			if (Pass == 0)
			{
				Wrist = Goal - Along * Life.PalmAlongCm + Out * ThickCm + Moved;
			}
		}
	}
	// AQ-12 (behaviour.limbs_by_claims): a palm refused its arm (a fall's catch still eases out of it) is laid at a later tick; it
	// neither bends nor aims another user's arm meanwhile.
	if (!Hold.bPlaced && !Body.PartBodyLimbs->ClaimLimbWrite(ESandboxLimbUser::Palm, End, FSandboxLimbClaims::EWrite::Place))
	{
		return true;
	}
	if (!Hold.bPlaced)
	{
		// Solved for the whole target and blended by the joints' turns, the elbow about its own axis (the guard's and the catch's ways:
		// no hand on its way past the shoulder, no hinge turned over); the elbow down and back by the trunk, or up and out.
		// The pole has to lie across the line from the shoulder to the wrist: for a wrist above its shoulder "down" is along that
		// line, the bend was undefined and the upper arm's target turned over by 160 to 178 degrees in the middle of a hold of the
		// cheek. So the elbow of a hand at the head goes forward before the chest, that of a hand at the trunk back by the side.
		const bool bLeft = Side == 0;
		const FVector Pole = !Hold.PoleOwn.IsNearlyZero() ? FVector(bLeft ? Hold.PoleOwn.X : -Hold.PoleOwn.X, Hold.PoleOwn.Y, Hold.PoleOwn.Z)
			: Hold.bHeadCover ? Body.Mesh->GetComponentTransform().InverseTransformVectorNoScale(HeadElbowWay)
			: Hold.bBehind ? FVector(bLeft ? Life.PalmBehindElbowOut : -Life.PalmBehindElbowOut, Life.PalmBehindElbowFore, Life.PalmBehindElbowUp)
			: Hold.bHigh ? FVector(bLeft ? Life.PalmElbowOut : -Life.PalmElbowOut, Life.PalmElbowFore, -1.0)
			: FVector(bLeft ? Life.PalmElbowLowOut : -Life.PalmElbowLowOut, -Life.PalmElbowBack, -Life.PalmElbowLowDown);
		Animation->SetLimbBend(End, Pole.GetSafeNormal(), FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
		FSandboxJointLimits ShoulderRange;
		FSandboxJointLimits ElbowRange;
		if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Lowers[Side], ElbowRange))
		{
			Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
		}
		Body.PartBodyLimbs->WriteLimbTargetClaimed(TEXT("UpdatePalm"), *Animation, End, Wrist, 1.0, Life.PalmBlendS);
		Hold.bPlaced = true;
		FramePalm(Side, End, Wrist);
		++Body.BehaviourView.PalmHolds;
		const FSandboxSensedBody* PlaceBody = Body.SenseBody(Hold.Bone);
		const FVector FromMiddle = PlaceBody ? Goal - PlaceBody->GetCOMPosition() : FVector::ZeroVector;
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: lays its %s palm on %s at %.3f s (the wrist %.1f cm from its shoulder, the hand %.1f cm thick, the palm %.1f cm from the place, the place %s cm from the body's middle%s)"),
			bLeft ? TEXT("left") : TEXT("right"), *Hold.Bone.ToString(), Body.ElapsedS, FVector::Dist(Wrist, Shoulder), ThickCm, FVector::Dist(PalmNow, Goal),
			*FromMiddle.ToCompactString(), Hold.bHigh ? TEXT(", high") : TEXT(""));
	}
	else if (Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Palm, *Animation, End, Wrist))
	{
		FramePalm(Side, End, Wrist);
	}
	else
	{
		// (AQ-12, the night's review: a move the claims refuse neither frames nor aims another user's arm.)
		return true;
	}
	// Audit 10 (life.hurt_palm_tilt_deg, asked by the hands on a struck thigh or chest): the hand aimed into the surface, fingers
	// first. (The forearm lies on the trunk or beside the thigh and a hand held flat in its line is 3 to 4 cm of air from the place:
	// two readers of the films saw a hand that hovers. A person's wrist bends and the palm lies down.)
	FVector AimAlong = Along;
	FVector AimPalm = -Out;
	if (Hold.TiltDeg > 0.0)
	{
		const double Tilt = FMath::DegreesToRadians(Hold.TiltDeg);
		AimAlong = (Along * FMath::Cos(Tilt) - Out * FMath::Sin(Tilt)).GetSafeNormal();
		AimPalm = -(Out * FMath::Cos(Tilt) + Along * FMath::Sin(Tilt)).GetSafeNormal();
	}
	Animation->SetLimbEndAim(End, AimAlong, AimPalm, Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], Hold.AimShare, Life.PalmAimFadeFromDeg, Life.PalmAimFadeToDeg);
	Hold.WristCm = Wrist;
	Hold.AlongWorld = AimAlong;
	Hold.PalmWorld = AimPalm;
	if (Hold.bLetting)
	{
		return true;
	}
	// Measuring only.
	if (GapCm >= 0.0f)
	{
		Body.BehaviourView.PalmGapMinCm[Side] = Body.BehaviourView.PalmGapMinCm[Side] < 0.0 ? GapCm : FMath::Min(Body.BehaviourView.PalmGapMinCm[Side], static_cast<double>(GapCm));
		Body.BehaviourView.PalmTouchS[Side] += GapCm <= 1.0f ? DeltaTime : 0.0;
	}
	Hold.GapCm = GapCm;
	Body.BehaviourView.PalmHeldS[Side] += DeltaTime;
	Body.BehaviourView.PalmContactS[Side] += bContact ? DeltaTime : 0.0;
	Body.BehaviourView.PalmPressMaxN[Side] = FMath::Max(Body.BehaviourView.PalmPressMaxN[Side], Hold.PressN);
	return true;
}


bool FSandboxBodyPalms::TrunkOwnWays(FVector& OutUp, FVector& OutFront) const
{
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxSensedBody* Left = Body.SenseBody(Shoulders[0]);
	const FSandboxSensedBody* Right = Body.SenseBody(Shoulders[1]);
	const FSandboxSensedBody* Hips = Body.SenseBody(FName(TEXT("pelvis")));
	if (!Left || !Left->IsValidBodyInstance() || !Right || !Right->IsValidBodyInstance() || !Hips || !Hips->IsValidBodyInstance())
	{
		return false;
	}
	const FVector LeftAt = Left->GetUnrealWorldTransform().GetLocation();
	const FVector RightAt = Right->GetUnrealWorldTransform().GetLocation();
	OutUp = ((LeftAt + RightAt) * 0.5 - Hips->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
	OutFront = FVector::CrossProduct((RightAt - LeftAt).GetSafeNormal(), OutUp).GetSafeNormal();
	return !OutUp.IsNearlyZero() && !OutFront.IsNearlyZero();
}


bool FSandboxBodyPalms::FindTrunkSurface(const FVector& NearCm, const FVector& FromWay, FName& OutBone, FVector& OutPointCm, FVector& OutWay) const
{
	// Whichever of the trunk's bodies has the outermost surface there (FindSurface looks from 30 cm out along the way: the nearest
	// to there is the outermost).
	static const FName TrunkBones[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
	double Least = TNumericLimits<double>::Max();
	for (const FName& Each : TrunkBones)
	{
		const FSandboxSensedBody* SensedBody = Body.SenseBody(Each);
		FVector EachOn;
		FVector EachWay;
		if (SensedBody && SensedBody->IsValidBodyInstance() && FindSurface(*SensedBody->Engine, NearCm, FromWay, EachOn, EachWay))
		{
			const double Far = FVector::DistSquared(NearCm + FromWay.GetSafeNormal() * 30.0, EachOn);
			if (Far < Least)
			{
				Least = Far;
				OutBone = Each;
				OutPointCm = EachOn;
				OutWay = EachWay;
			}
		}
	}
	return Least < TNumericLimits<double>::Max();
}


bool FSandboxBodyPalms::ArmCarries(int32 Side) const
{
	// The arm under a body that lies on its side: its shoulder is the lower by behaviour.palm_under_arm_cm or more. (The world does not push on such a
	// hand, the trunk lies on the arm: asked for anyway, its palm stayed 11 cm from the face for the whole hold.)
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxSensedBody* Own = Body.SenseBody(Shoulders[Side]);
	const FSandboxSensedBody* Other = Body.SenseBody(Shoulders[1 - Side]);
	if (Own && Other && Own->IsValidBodyInstance() && Other->IsValidBodyInstance() && !Body.IsUpright() &&
		Own->GetUnrealWorldTransform().GetLocation().Z < Other->GetUnrealWorldTransform().GetLocation().Z - Body.Tuning.Behaviour.PalmUnderArmCm)
	{
		return true;
	}
	// By how hard the world pushes on its hand or forearm (a hand that only lies on the floor is pushed on with its own weight
	// and may be taken; after a fall backward at a wall both hands lay so, and nothing was held), and for a while after the
	// last such tick (one tick's force dips while the body bounces: the fourth reading of 29 November). Kept by the tick.
	return Body.ElapsedS - Body.ArmCarriedS[Side] <= Body.Tuning.Behaviour.PalmCarryHoldS;
}


void FSandboxBodyPalms::ReleasePalm(int32 Side)
{
	// The hold is over for its user from here; the hand's turn is taken out first, then the arm is let go (UpdatePalmLetting).
	USandboxBodyController::FPalmHold& Hold = Body.PalmRun[Side];
	if (Hold.bPlaced && !Hold.bLetting)
	{
		Hold.bOn = false;
		Hold.bLetting = true;
		return;
	}
	if (!Hold.bLetting)
	{
		Hold = USandboxBodyController::FPalmHold();
	}
}


void FSandboxBodyPalms::UpdatePalmLetting(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePalmLetting);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		USandboxBodyController::FPalmHold& Hold = Body.PalmRun[Side];
		if (!Hold.bLetting)
		{
			continue;
		}
		Hold.AimShare = Body.Tuning.Behaviour.PalmTurnOutS > 0.0 ? FMath::Max(Hold.AimShare - DeltaTime / Body.Tuning.Behaviour.PalmTurnOutS, 0.0) : 0.0;
		if (Hold.AimShare > 0.0 && UpdatePalm(Side, DeltaTime))
		{
			continue;
		}
		// Nothing of the turn is left on the limb as it is let go (a limb let go keeps its aim: USandboxAnimInstance::SetLimbTarget).
		USandboxAnimInstance* Animation = Body.AnimInstance();
		static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
		if (End != INDEX_NONE)
		{
			Animation->SetLimbEndAim(End, Hold.AlongWorld, Hold.PalmWorld, Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], 0.0);
		}
		// behaviour.palm_lower_lying: a body that lies takes a hand from above its chest down onto its trunk first, and lets it go from
		// there (let go from the face, the arm went to its pose by its joints' angles: the hand rose into the air on the way).
		const FSandboxSensedBody* LowPelvis = Body.SenseBody(Body.Tuning.Rig.Pelvis);
		const FSandboxSensedBody* LowChest = Body.SenseBody(Body.Tuning.Rig.Chest);
		// Only on its back (as life.supine_arms reads it: the trunk's front 17 degrees or more over level; on its front the trunk's front
		// is the floor) and with the arm the body's own: no cover under way or asked for (the cover's pose takes the arms: the two together
		// turned the arm 99.6 degrees in a tick), no hand from outside on it, no offered hand, command, struggle or pose from outside (each
		// of which lets the hold go for an arm it wants now: the review of 8 December). Any of them during the way down lets go at once.
		constexpr double LowerFrontZ = 0.3;
		const bool bLowerable = Body.Tuning.Behaviour.PalmLowerLying > 0.5 && Body.Tuning.Behaviour.PalmLowerS > 0.0 && Body.States.Now == ESandboxBodyState::Lying &&
			End != INDEX_NONE && LowPelvis && LowChest && LowPelvis->IsValidBodyInstance() && LowChest->IsValidBodyInstance() &&
			Body.TrunkForward().Z >= LowerFrontZ && Body.ElapsedS >= Body.Cover->UntilS && !Body.Cover->bPosed && !IsArmHeld(Side) && !Body.Offer->Run.bActive &&
			!Body.bGetUpCommanded && !Body.Struggle->Run.bAttempting && !Body.IsPosedFromOutside();
		if (bLowerable)
		{
			const FVector PelvisCm = LowPelvis->GetCOMPosition();
			const FVector ChestCm = LowChest->GetCOMPosition();
			const FTransform ChestFrame = LowChest->GetUnrealWorldTransform();
			const FVector Along = (ChestCm - PelvisCm).GetSafeNormal();
			if (Hold.LowerS < 0.0 && FVector::DotProduct(Hold.WristCm - ChestCm, Along) > 0.0)
			{
				// Where the way down begins is kept in the chest's frame: left at a point of the world, a body that slid under it dragged the
				// start of the way behind it (the review of 8 December).
				Hold.LowerS = 0.0;
				Hold.LowerFromCm = ChestFrame.InverseTransformPositionNoScale(Hold.WristCm);
			}
			if (Hold.LowerS >= 0.0)
			{
				Hold.LowerS += DeltaTime;
				const FVector Front = Body.TrunkForward();
				FVector Out = FVector::CrossProduct(Along, Front).GetSafeNormal();
				// To the hand's own side of the trunk (the cross product's sign is the body's, not the side's: taken from the hand's shoulder).
				static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
				if (const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]))
				{
					if (FVector::DotProduct(Shoulder->GetCOMPosition() - ChestCm, Out) < 0.0)
					{
						Out = -Out;
					}
				}
				const FVector Onto = (PelvisCm + ChestCm) * 0.5 + Front * Body.Tuning.Behaviour.PalmLowerOutCm + Out * Body.Tuning.Behaviour.PalmLowerSideCm;
				const double Share = FMath::Clamp(Hold.LowerS / Body.Tuning.Behaviour.PalmLowerS, 0.0, 1.0);
				Hold.WristCm = FMath::Lerp(ChestFrame.TransformPositionNoScale(Hold.LowerFromCm), Onto, FMath::SmoothStep(0.0, 1.0, Share));
				// The point moved, the weight's blend left as the palm had it (a palm let go before its blend was whole is not raised to its
				// whole weight in a tick).
				Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Palm, *Animation, End, Hold.WristCm);
				if (Share < 1.0)
				{
					continue;
				}
			}
		}
		// Let go slowly from the last target, carried with the chest (ReleaseHoldHand); the arm's strength goes with its weight
		// (bPalmAimCarried: a palm's arm being let go, until CarryHoldReleases sees its weight gone).
		ReleaseHoldHand(ESandboxLimbUser::Palm, Side, Hold.WristCm, Body.Tuning.Behaviour.PalmReleaseS);
		Body.bPalmAimCarried[Side] = Body.bHoldReleasing[Side];
		bPalmFramed[Side] = false;
		Hold = USandboxBodyController::FPalmHold();
	}
}


bool FSandboxBodyPalms::IsHandFree(int32 Side) const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	return End != INDEX_NONE && !Body.bHoldReleasing[Side] && Animation->GetLimbWeight(End) <= 0.0 && Animation->GetLimbGoalWeight(End) <= 0.0;
}


void FSandboxBodyPalms::ReleaseHoldHand(ESandboxLimbUser User, int32 Side, const FVector& PointCm, double BlendS)
{
	// Let go from where it was, and from then on carried with the chest while its weight goes (CarryHoldReleases): left at a point of the
	// world, a hand let go as the body fell was held up there for the blend.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	if (End == INDEX_NONE)
	{
		return;
	}
	if (!Body.PartBodyLimbs->WriteLimbTarget(User, TEXT("ReleaseHoldHand"), *Animation, End, PointCm, 0.0, BlendS))
	{
		return;
	}
	HoldReleaseUser[Side] = User;
	const FSandboxSensedBody* Carrier = Body.SenseBody(Body.Tuning.Rig.Chest);
	bHoldReleaseFramed[Side] = false;
	if (Carrier && Carrier->IsValidBodyInstance())
	{
		Body.bHoldReleasing[Side] = true;
		HoldReleaseLocal[Side] = Carrier->GetUnrealWorldTransform().InverseTransformPositionNoScale(PointCm);
		HoldReleaseWeight[Side] = Animation->GetLimbWeight(End);
		// A palm solved in the chest's frame is let go in it (from another frame its target would jump as the weight began to go).
		if (bPalmFramed[Side])
		{
			bHoldReleaseFramed[Side] = true;
			Animation->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), HoldReleaseLocal[Side]);
		}
	}
	bPalmFramed[Side] = false;
}


void FSandboxBodyPalms::FramePalm(int32 Side, int32 End, const FVector& WristCm)
{
	// behaviour.palm_in_chest: the wrist in the chest's own space, solved from the chest the pose has (after the call that set the target,
	// which takes the frame away).
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	bPalmFramed[Side] = Body.Tuning.Behaviour.PalmInChest > 0.5 && Animation && Chest && Chest->IsValidBodyInstance();
	if (bPalmFramed[Side])
	{
		Animation->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(WristCm));
	}
}


void FSandboxBodyPalms::CarryHoldReleases()
{
	// As R3's released catch: carried with the chest until its weight has gone, unless another placement has taken the hand (its goal is a
	// weight again, or its weight rose).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Carrier = Body.SenseBody(Body.Tuning.Rig.Chest);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!Body.bHoldReleasing[Side])
		{
			continue;
		}
		const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
		const double WeightNow = End != INDEX_NONE ? Animation->GetLimbWeight(End) : 0.0;
		if (End == INDEX_NONE || WeightNow <= 0.0 || WeightNow > HoldReleaseWeight[Side] + 1.0e-6 || Animation->GetLimbGoalWeight(End) > 0.0 ||
			!Carrier || !Carrier->IsValidBodyInstance())
		{
			Body.bHoldReleasing[Side] = false;
			bHoldReleaseFramed[Side] = false;
			Body.bPalmAimCarried[Side] = false;
			continue;
		}
		HoldReleaseWeight[Side] = WeightNow;
		Body.PartBodyLimbs->MoveLimb(HoldReleaseUser[Side], *Animation, End, Carrier->GetUnrealWorldTransform().TransformPositionNoScale(HoldReleaseLocal[Side]));
		if (bHoldReleaseFramed[Side])
		{
			Animation->SetLimbBoneFrame(End, Body.Mesh->GetBoneIndex(Body.Tuning.Rig.Chest), HoldReleaseLocal[Side]);
		}
	}
}

