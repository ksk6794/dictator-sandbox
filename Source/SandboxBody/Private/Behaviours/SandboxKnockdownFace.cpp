#include "SandboxKnockdownFace.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxCover.h"
#include "SandboxStruggle.h"
#include "SandboxOffer.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"

void FSandboxKnockdownFace::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateKnockdownFace);
	// L3, item 7 (C44): a body felled by a blow to its head lays both palms on its face once it lies, each on its own half of the
	// face, and keeps them there for knockdown_face_s; the get-up waits for it (CanBeginGetUp). Let go when the time is up, when the
	// body is no longer lying, when a cover or an offered hand takes the arms, or when a hand from outside takes one.
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	const bool bLies = Body.States.Now == ESandboxBodyState::Lying;
	// (A command heard, get_up or give_hand, ends the hold at once: the get-up would else wait for the hold with nothing told to
	// whoever commanded; the second reading of 29 November.)
	const bool bFree = !Body.Cover->IsPosed() && Body.ElapsedS >= Body.Cover->Until() && !Body.Offer->State().bActive && !Body.bGetUpCommanded && !Body.Struggle->State().bAttempting && !Body.IsPosedFromOutside() &&
		Head && Head->IsValidBodyInstance();
	if (!bWaysSet && Head)
	{
		// The head's own ways from the reference pose, where the mesh faces +y, its left is +x and its top +z.
		bWaysSet = true;
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Bone = Skeleton.FindBoneIndex(Body.Tuning.Rig.Head);
		if (Bone != INDEX_NONE)
		{
			const FQuat Ref = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Bone).GetRotation();
			FaceLocal = Ref.UnrotateVector(FVector::YAxisVector);
			LeftLocal = Ref.UnrotateVector(FVector::XAxisVector);
			TopLocal = Ref.UnrotateVector(FVector::ZAxisVector);
		}
	}
	if (bPending)
	{
		if (PendingLapses(Life.KnockdownFace > 0.5, Body.ElapsedS - PendingS, Life.KnockdownFaceWaitS, Body.States.Now == ESandboxBodyState::GetUp, Body.IsUpright()))
		{
			bPending = false;
		}
		// (After the later of the two, the body lying and the blow: a head that strikes while the body already lies waits too.)
		else if (bLies && bFree && Body.ElapsedS - FMath::Max(Body.States.EnteredS, PendingS) >= Life.KnockdownFaceAfterS && !FaceLocal.IsNearlyZero() &&
			(Body.PartBodyPalms->IsHandFree(0) || Body.PartBodyPalms->IsArmHeld(0) || Body.PartBodyPalms->ArmCarries(0)) && (Body.PartBodyPalms->IsHandFree(1) || Body.PartBodyPalms->IsArmHeld(1) || Body.PartBodyPalms->ArmCarries(1)))
		{
			const FTransform HeadNow = Head->GetUnrealWorldTransform();
			const FVector Face = HeadNow.GetRotation().RotateVector(FaceLocal);
			const FVector Left = HeadNow.GetRotation().RotateVector(LeftLocal);
			const FVector Top = HeadNow.GetRotation().RotateVector(TopLocal);
			// FR-62 (decision 141, behaviour.fall_hurt_side): after a fall the place is the side of the head that can be reached: not one
			// that faces the floor, nor the one the world struck it from (a face against a wall). The face, if it is free, with both palms
			// as after a knockdown; else the free side or the back of the head with the one hand whose shoulder is nearer, held as the
			// other palms are. (The face alone, against a wall or face down the hands could not come to it: 33 to 47 cm away.)
			int32 FallSide = -1;
			if (bByFall && Life.FallHurtSide > 0.5)
			{
				bHurtSpent = true;
				const FVector Struck = HeadNow.GetRotation().RotateVector(PushLocal);
				const FVector Ways[4] = { Face, -Face, Left, -Left };
				const auto Free = [&Struck](const FVector& Way) { return Way.Z > -0.5 && (Struck.IsNearlyZero() || FVector::DotProduct(Way, -Struck) < 0.5); };
				if (!Free(Face))
				{
					double Best = TNumericLimits<double>::Max();
					FVector BestOn = FVector::ZeroVector;
					FVector BestOut = FVector::ZeroVector;
					int32 BestWay = -1;
					for (int32 Way = 1; Way < 4; ++Way)
					{
						FVector On;
						FVector Out;
						if (!Free(Ways[Way]) || !Body.PartBodyPalms->FindSurface(*Head->Engine, Head->GetCOMPosition(), Ways[Way], On, Out))
						{
							continue;
						}
						for (int32 Side = 0; Side < 2; ++Side)
						{
							const FSandboxSensedBody* Shoulder = Body.SenseBody(Side == 0 ? FName(TEXT("upperarm_l")) : FName(TEXT("upperarm_r")));
							if (!Shoulder || !Shoulder->IsValidBodyInstance() || !Body.PartBodyPalms->IsHandFree(Side) || Body.PartBodyPalms->IsArmHeld(Side) || Body.PartBodyPalms->ArmCarries(Side))
							{
								continue;
							}
							const double Far = FVector::Dist(Shoulder->GetUnrealWorldTransform().GetLocation(), On);
							if (Far < Best)
							{
								Best = Far;
								FallSide = Side;
								BestOn = On;
								BestOut = Out;
								BestWay = Way;
							}
						}
					}
					if (FallSide < 0)
					{
						UE_LOG(LogSandbox, Display, TEXT("Body controller: no side of its head can be reached by a free hand at %.3f s: it holds nothing"), Body.ElapsedS);
					}
					if (FallSide >= 0)
					{
						bPalm[0] = FallSide == 0;
						bPalm[1] = FallSide == 1;
						Body.PartBodyPalms->StartPalm(FallSide, Body.Tuning.Rig.Head, HeadNow.InverseTransformPositionNoScale(BestOn), HeadNow.InverseTransformVectorNoScale(BestOut), /*bBehind*/ BestWay == 1);
					}
					else
					{
						// No side can be reached: nothing is held, and the get-up waits no longer.
						bPending = false;
					}
				}
			}
			if (FallSide >= 0)
			{
				bPending = false;
				bOn = true;
				UntilS = Body.ElapsedS + Life.KnockdownFaceS;
				++Body.BehaviourView.KnockdownFaceHolds;
				++Body.BehaviourView.FallHurtSideHolds;
				BeganS = Body.ElapsedS;
				NearestGapCm = TNumericLimits<double>::Max();
				NearerS = Body.ElapsedS;
				Body.BehaviourView.KnockdownFaceFromS = Body.ElapsedS;
				Body.BehaviourView.KnockdownFaceToS = Body.ElapsedS;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: holds the side of its head it can reach with its %s palm at %.3f s (its head met the world at %.3f s)"),
					FallSide == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS, PendingS);
			}
			// Not a face that lies to the floor: the hands cannot come between.
			else if (bPending && Face.Z > -0.5)
			{
				// A hand of an arm the body lies on, or that a hand from outside holds, is not taken (the second reading: lying
				// on its side the body was asked for the arm under it, 11 cm short for 2.5 s at twice its strength); one palm
				// is a hold too.
				int32 Laid = 0;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FVector OwnSide = Side == 0 ? Left : -Left;
					FVector On;
					FVector Way;
					bPalm[Side] = Body.PartBodyPalms->IsHandFree(Side) && !Body.PartBodyPalms->IsArmHeld(Side) && !Body.PartBodyPalms->ArmCarries(Side) &&
						Body.PartBodyPalms->FindSurface(*Head->Engine, Head->GetCOMPosition() + Face * 4.0 - Top * 3.0 + OwnSide * Life.KnockdownFaceSpreadCm, Face + OwnSide * 0.4, On, Way);
					if (bPalm[Side])
					{
						Body.PartBodyPalms->StartPalm(Side, Body.Tuning.Rig.Head, HeadNow.InverseTransformPositionNoScale(On), HeadNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
						++Laid;
					}
				}
				if (Laid > 0)
				{
					bPending = false;
					bOn = true;
					UntilS = Body.ElapsedS + Life.KnockdownFaceS;
					++Body.BehaviourView.KnockdownFaceHolds;
					BeganS = Body.ElapsedS;
					NearestGapCm = TNumericLimits<double>::Max();
					NearerS = Body.ElapsedS;
					Body.BehaviourView.KnockdownFaceFromS = Body.ElapsedS;
					Body.BehaviourView.KnockdownFaceToS = Body.ElapsedS;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: holds its face with both palms on the floor at %.3f s (knocked down at %.3f s)"), Body.ElapsedS, PendingS);
				}
			}
		}
	}
	if (!bOn)
	{
		return;
	}
	bool bKeep = bLies && bFree && Body.ElapsedS < UntilS && Life.KnockdownFace > 0.5;
	double NearestCm = TNumericLimits<double>::Max();
	for (int32 Side = 0; Side < 2 && bKeep; ++Side)
	{
		if (bPalm[Side])
		{
			bKeep = !Body.PartBodyPalms->IsArmHeld(Side) && Body.PartBodyPalms->UpdatePalm(Side, DeltaTime);
			NearestCm = Body.PalmRun[Side].GapCm >= 0.0 ? FMath::Min(NearestCm, Body.PalmRun[Side].GapCm) : NearestCm;
		}
	}
	// A hold whose palms cannot come to the face is given up (the body lies against a wall or over furniture), and the get-up
	// waits no longer: no palm has ever been near in this hold, and none has come nearer for a while or the time to arrive is
	// over. (By the nearest any palm has come, not by this tick's gap: a palm that arrived and was nudged off for a tick is no
	// reason; the fourth reading.)
	if (NearestCm < NearestGapCm)
	{
		NearestGapCm = NearestCm;
		NearerS = Body.ElapsedS;
	}
	if (bKeep && PalmsNeverCame(NearestGapCm, Life.KnockdownFaceGiveUpCm, Body.ElapsedS - NearerS, Life.KnockdownFaceGiveUpS, Body.ElapsedS - BeganS,
		Life.KnockdownFaceReachS))
	{
		bKeep = false;
		++Body.BehaviourView.KnockdownFaceGivenUp;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: gives up holding its face at %.3f s: no palm came within %.0f cm of it (the nearest %.1f cm)"),
			Body.ElapsedS, Life.KnockdownFaceGiveUpCm, NearestGapCm < TNumericLimits<double>::Max() ? NearestGapCm : -1.0);
	}
	if (bKeep)
	{
		Body.BehaviourView.KnockdownFaceToS = Body.ElapsedS;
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
