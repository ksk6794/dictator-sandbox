#include "SandboxHeldArms.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxPullWalk.h"
#include "SandboxGetUp.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::ArmLimbs;
using SandboxBodyShared::HeldChain;
using SandboxBodyShared::PlacesLimbItself;


void FSandboxHeldArms::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeldArms);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	// Only while a clip leads the body (not in a roll, not standing: R5 and R6 take the standing and the lying body), and only while the
	// arbiter of limbs gives the arm to the hold's answer (R10, step 3). A get-up turned back and lowered asks for every limb as protection,
	// which comes first: the arm that yielded to a hand there had its upper arm's target turn over by 159 degrees in a frame as the body
	// went down under it (protect_phase_lowering_hold), and the held arm goes with the body (decision 63's rule, now the arbiter's).
	const bool bGettingUp = Body.States.Now == ESandboxBodyState::GetUp && !Body.GetUpRunner->State().bRolling && !Body.GetUpRunner->State().Path.IsEmpty();
	// R4, the legs that follow a pull (balance.pull_walk): the arm by which the body is led through a walk yields as well, whatever the
	// answer's mode: led by the wrist, a person's arm goes out to the hand, and the clip's swinging arm held against it tore the grip off.
	const bool bPullLed = Body.PullWalker->State().bActive && Body.States.Now != ESandboxBodyState::GetUp;
	bool bChanged = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxBodyHold* Hold = nullptr;
		// The arm of a hand offered and taken is not answered: the hand helps (give_hand; the same rule in UpdateLimbClaims).
		const bool bHelped = Body.Offer->State().bActive && Body.Offer->State().bTaken && Side == Body.Offer->State().Side;
		if ((bGettingUp || bPullLed) && !bHelped && Body.LimbClaims.WouldHold(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer))
		{
			for (const FSandboxBodyHold& Each : Body.Sense.Holds)
			{
				if (Each.Bone == HeldChain[Side][0] || Each.Bone == HeldChain[Side][1] || Each.Bone == HeldChain[Side][2])
				{
					Hold = &Each;
					break;
				}
			}
		}
		const int32 Mode = FMath::RoundToInt32(Limits.ArmAnswer);
		// Mode 0 (switched off while an arm is held): the arm is let go as for a hold that ends.
		const int32 Answer = JudgeAnswer(Hold != nullptr, Mode, bPullLed, Body.IsBraced());
		const double Scale = Answer == 1 ? Limits.ArmYieldScale : Answer == 2 ? Limits.ArmPullScale : 1.0;
		if (Answer != AnswerOf[Side] || Scale != MuscleScale[Side])
		{
			bChanged = true;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the %s arm %s"), Body.ElapsedS, Side == 0 ? TEXT("left") : TEXT("right"),
				Answer == 1 ? TEXT("yields to the hand that holds it") : Answer == 2 ? TEXT("is pulled in against the hand that holds it") : TEXT("is its own again"));
		}
		// The arm taken by a user that places it itself (a scenario's target, the fall's, the guard's): that user's target is the limb's
		// now, and the hold's answer drops its own without writing over it (the independent reading of the arbiter). Taken by a pose's user
		// (protection's lowering) or let go, the answer eases it back to the pose as before.
		const ESandboxLimbUser Holder = Body.LimbClaims.Holder(ArmLimbs[Side]);
		const bool bTakenByPlacer = PlacesLimbItself(Holder);
		if (Answer == 0)
		{
			const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
			const bool bChest = Chest && Chest->IsValidBodyInstance();
			if (AnswerOf[Side] != 0 && !bTakenByPlacer)
			{
				// Let go over a pose's blend: the clip's arm comes back, never in a step. From where it was placed, carried with the chest
				// until its weight has gone (let go from where the hand was, at that point of the world, it turned the upper arm's target
				// over by 150 degrees in a frame as a get-up given up for a drag went down under it: R10's struggle_phase_hold).
				PlaceArm(Side, Placed[Side], 0.0);
				bReleasing[Side] = bChest;
				if (bChest)
				{
					ReleaseInChest[Side] = Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(Placed[Side]);
				}
			}
			else if (bReleasing[Side])
			{
				USandboxAnimInstance* Animation = Body.AnimInstance();
				const int32 End = Body.Mesh->GetBoneIndex(Hands[Side]);
				// Not once another user has placed the arm (a placer, a hand offered, a struggle).
				const bool bOthers = bTakenByPlacer || (Body.Offer->State().bActive && Body.Offer->State().bPlaced && Body.Offer->State().Side == Side) || Body.Struggle->IsPlaced(Side);
				if (!Animation || !bChest || bOthers || Animation->GetLimbWeight(End) <= 0.0)
				{
					bReleasing[Side] = false;
				}
				else
				{
					Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::HoldAnswer, *Animation, End, Chest->GetUnrealWorldTransform().TransformPositionNoScale(ReleaseInChest[Side]));
				}
			}
		}
		else
		{
			bReleasing[Side] = false;
		}
		if (Answer != 0)
		{
			FVector Target = Hold->PointCm;
			if (Answer == 1)
			{
				// Yield: after the hand that holds it, along its pull.
				Target += Hold->PullN.GetSafeNormal() * Limits.ArmReachCm;
				Body.GetUpView.ArmYieldS += DeltaTime;
			}
			else
			{
				// Pull in: the hand toward its shoulder, the elbow bent; where, is worked out once as the pull-in begins and then held in
				// the chest's space (worked out anew each tick, the way from the shoulder to the holding point turned round as that point
				// passed the shoulder, and the arm's target jumped 160 degrees in a frame).
				const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
				const FTransform ChestNow = Chest && Chest->IsValidBodyInstance() ? Chest->GetUnrealWorldTransform() : FTransform::Identity;
				if (Answer != AnswerOf[Side])
				{
					const FSandboxSensedBody* Shoulder = Body.SenseBody(HeldChain[Side][2]);
					const FVector From = Shoulder && Shoulder->IsValidBodyInstance() ? Body.Mesh->GetBoneLocation(HeldChain[Side][2]) : Hold->PointCm;
					InChest[Side] = ChestNow.InverseTransformPositionNoScale(From + (Hold->PointCm - From).GetSafeNormal() * Limits.ArmPullInCm);
				}
				Target = ChestNow.TransformPositionNoScale(InChest[Side]);
				Body.GetUpView.ArmPullS += DeltaTime;
			}
			// The placed point follows the answer's point over arm_follow_s from where the hand was when the hold began, so that neither
			// the answer's start nor a change of answer (by state, as the body braces or not) moves the target in a step.
			if (AnswerOf[Side] == 0)
			{
				const FSandboxSensedBody* HandBody = Body.SenseBody(Hands[Side]);
				Placed[Side] = HandBody && HandBody->IsValidBodyInstance() ? HandBody->GetCOMPosition() : Target;
			}
			const double Follow = Limits.ArmFollowS > 0.0 ? FMath::Min(DeltaTime / Limits.ArmFollowS, 1.0) : 1.0;
			Placed[Side] += (Target - Placed[Side]) * Follow;
			if (AnswerOf[Side] == 0)
			{
				// Taken in over a pose's blend, then moved where it follows (the blend is not begun again each tick); placed as R3's catch
				// places an arm, its pole chosen across the reach now and kept (a reach's fixed pole lay along the line to a hand that
				// dragged the wrist up and away, and the upper arm's target turned over by 138 degrees in a frame: struggle_phase_hold).
				bReleasing[Side] = false;
				Pole[Side] = Body.PartBodyLimbs->ArmPoleAcross(Side, Target);
				PlaceArm(Side, Placed[Side], 1.0);
			}
			else if (USandboxAnimInstance* Animation = Body.AnimInstance())
			{
				// Decision 392: the kept pole is carried with the reach, the part of it along the reach taken out every tick. (Kept where it
				// was chosen, it came onto the line of a reach that had turned far: a body on its knees dragged forward by the wrists, the
				// upper arm's target turned over by 160 degrees in a frame, getup_drag_wrists_crouch.)
				const FSandboxSensedBody* Upper = Body.SenseBody(HeldChain[Side][2]);
				const FVector Shoulder = Upper && Upper->IsValidBodyInstance() ? Upper->GetUnrealWorldTransform().GetLocation() : Body.Mesh->GetBoneLocation(HeldChain[Side][2]);
				const FVector Reach = Body.Mesh->GetComponentTransform().InverseTransformVectorNoScale(Placed[Side] - Shoulder).GetSafeNormal();
				const FVector Carried = (Pole[Side] - Reach * (Pole[Side] | Reach)).GetSafeNormal();
				if (!Carried.IsNearlyZero() && !Reach.IsNearlyZero())
				{
					Pole[Side] = Carried;
					Animation->SetLimbBend(Body.Mesh->GetBoneIndex(Hands[Side]), Carried, FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
				}
				Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::HoldAnswer, *Animation, Body.Mesh->GetBoneIndex(Hands[Side]), Placed[Side]);
			}
		}
		AnswerOf[Side] = Answer;
		MuscleScale[Side] = Scale;
	}
	if (bChanged)
	{
		Body.PartBodyMuscles->PushTuningToControls();
	}
}

void FSandboxHeldArms::PlaceArm(int32 Side, const FVector& Point, double Weight)
{
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(HeldChain[Side][0]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (!Animation || Root == INDEX_NONE)
	{
		return;
	}
	// (AQ-12, the night's review: an arm the claims refuse is not bent or ranged either.)
	if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::HoldAnswer, End, Weight > 0.0 ? FSandboxLimbClaims::EWrite::Place : FSandboxLimbClaims::EWrite::LetGo))
	{
		return;
	}
	if (Pole[Side].IsNearlyZero())
	{
		Pole[Side] = Body.PartBodyLimbs->ArmPoleAcross(Side, Point);
	}
	Animation->SetLimbBend(End, Pole[Side], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderLimits;
	FSandboxJointLimits ElbowLimits;
	if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
	{
		Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
	}
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::HoldAnswer, TEXT("HeldArms"), *Animation, End, Point, Weight, Body.Tuning.Poses.BlendS);
}

bool FSandboxHeldArms::IsActive() const
{
	return Body.Tuning.GetUp.ArmAnswer > 0.5 || AnswerOf[0] != 0 || AnswerOf[1] != 0 || bReleasing[0] || bReleasing[1];
}

double FSandboxHeldArms::StrengthScale(FName ChildBone) const
{
	static const FName HeldArmBones[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	double Scale = 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (MuscleScale[Side] != 1.0 && (ChildBone == HeldArmBones[Side][0] || ChildBone == HeldArmBones[Side][1] || ChildBone == HeldArmBones[Side][2]))
		{
			Scale = MuscleScale[Side];
		}
	}
	return Scale;
}
