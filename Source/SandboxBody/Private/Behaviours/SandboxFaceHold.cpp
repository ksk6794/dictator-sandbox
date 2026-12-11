#include "SandboxFaceHold.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyPalms.h"

#include "SandboxBodyController.h"
#include "SandboxBellyHold.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"

void FSandboxFaceHold::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFaceHold);
	// R5, C37 (behaviour.face_hold): the hand of the side a moderate blow to the face came from goes to that side of the face for
	// face_hold_s, following the head, and lets go from where it last was (never at once). Only an upright body that is not posed from
	// outside, and not on an arm the guard has.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	// A guard on the other arm leaves this one be; a guard never takes this one (UpdateAnticipation), and the start takes no arm that
	// is still placed by anything.
	// (L3: nor while a hand from outside holds the arm that holds, the palm's hold only.)
	const bool bCan = Life.FaceHold > 0.5 && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside() && Head &&
		Head->IsValidBodyInstance() && (HandSide < 0 || Body.GuardSide != HandSide) &&
		(HandSide < 0 || !Body.PalmRun[HandSide].bOn || !Body.PartBodyPalms->IsArmHeld(HandSide));
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	if (DueS >= 0.0 && Body.ElapsedS >= DueS - KINDA_SMALL_NUMBER)
	{
		DueS = -1.0;
		if (bCan && HandSide < 0 && !Body.BellyHold->IsOn() && !FromWay.IsNearlyZero())
		{
			// The struck side of the face, and the hand whose shoulder is nearer to it; not an arm whose placement (a guard let go, a
			// catch) is still fading, which a new point would make jump.
			const FVector Point = Head->GetCOMPosition() + FromWay * Life.FaceHoldReachCm;
			// The nearer hand only (no reach across the face); with the nearer arm busy there is no hold.
			double Nearest = TNumericLimits<double>::Max();
			int32 Chosen = -1;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FSandboxSensedBody* Shoulder = Body.SenseBody(Shoulders[Side]);
				const double Far = Shoulder ? FVector::DistSquared(Shoulder->GetCOMPosition(), Point) : TNumericLimits<double>::Max();
				if (Far < Nearest)
				{
					Nearest = Far;
					Chosen = Side;
				}
			}
			// L3 (behaviour.palm_hold): the hand taken at the hit, by the side the blow came from; with it busy there is no hold.
			const bool bByPalm = Life.PalmHold > 0.5;
			if (bByPalm)
			{
				Chosen = PalmSide;
			}
			// Not a hand placed by anything, now or asked for in this tick (a guard placed earlier in the tick has its goal but no weight
			// yet), nor one being let go.
			if (!Animation || Chosen < 0 || Skeleton.FindBoneIndex(Hands[Chosen]) == INDEX_NONE || !Body.PartBodyPalms->IsHandFree(Chosen))
			{
				Chosen = -1;
			}
			if (Chosen >= 0 && bByPalm && Body.PartBodyPalms->IsArmHeld(Chosen))
			{
				Chosen = -1;
			}
			if (Chosen >= 0)
			{
				HandSide = Chosen;
				UntilS = Body.ElapsedS + (bByPalm ? Life.PalmHoldS : Life.FaceHoldS) * Body.VaryHold();
				bPlaced = false;
				++Body.BehaviourView.FaceHolds;
				Body.BehaviourView.FaceHoldHand = Chosen;
				if (bByPalm)
				{
					Body.PartBodyPalms->StartPalm(Chosen, Body.Tuning.Rig.Head, PointLocal, OutLocal, bBehind);
				}
				UE_LOG(LogSandbox, Display, TEXT("Body controller: holds its face with its %s hand after a hit of %.1f N*s at %.3f s"), HandSide == 0 ? TEXT("left") : TEXT("right"), HitNs, Body.ElapsedS);
			}
		}
	}
	if (HandSide < 0)
	{
		return;
	}
	const int32 End = Skeleton.FindBoneIndex(Hands[HandSide]);
	if (!bCan || Body.ElapsedS >= UntilS || !Animation || End == INDEX_NONE)
	{
		if (Body.PalmRun[HandSide].bOn)
		{
			Body.PartBodyPalms->ReleasePalm(HandSide);
		}
		else if (bPlaced && Animation && End != INDEX_NONE)
		{
			Body.PartBodyPalms->ReleaseHoldHand((Body.PalmRun[HandSide].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), HandSide, PointCm, Life.FaceHoldBlendS);
		}
		HandSide = -1;
		bPlaced = false;
		return;
	}
	if (Body.PalmRun[HandSide].bOn)
	{
		// L3: the palm on the struck place of the head, kept on the head as it moves.
		if (!Body.PartBodyPalms->UpdatePalm(HandSide, DeltaTime))
		{
			Body.PartBodyPalms->ReleasePalm(HandSide);
			HandSide = -1;
			bPlaced = false;
			return;
		}
		bPlaced = true;
		PointCm = Body.PalmRun[HandSide].WristCm;
		// (The hold's older measure, which the suite bounds: the palm's gap takes the place of the hand's distance to its point.)
		if (Body.PalmRun[HandSide].GapCm >= 0.0)
		{
			Body.BehaviourView.FaceHoldGapMinCm = Body.BehaviourView.FaceHoldGapMinCm < 0.0 ? Body.PalmRun[HandSide].GapCm : FMath::Min(Body.BehaviourView.FaceHoldGapMinCm, Body.PalmRun[HandSide].GapCm);
		}
		return;
	}
	// The struck side as the blow came from, level in the world; the point follows the head's middle.
	const FVector Point = Head->GetCOMPosition() + FromWay * Life.FaceHoldReachCm;
	if (!bPlaced)
	{
		// The elbow bent about its own anatomical axis, as R3's catch and the offered hand (see where the hold begins for what was measured).
		// (AQ-12, the night's review: placed only once the claims let it.)
		bPlaced = Body.PartBodyPalms->PlaceArm((Body.PalmRun[HandSide].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), Hands[HandSide], Point, 1.0, Life.FaceHoldBlendS, /*bElbowDown*/ true, /*bAnatomicHinge*/ true);
	}
	else
	{
		Body.PartBodyLimbs->MoveLimb((Body.PalmRun[HandSide].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard), *Animation, End, Point);
	}
	PointCm = Point;
	// Measuring only: how close the hand has come to its point.
	if (const FSandboxSensedBody* HandBody = Body.SenseBody(Hands[HandSide]))
	{
		const double GapCm = FVector::Dist(HandBody->GetCOMPosition(), Point);
		Body.BehaviourView.FaceHoldGapMinCm = Body.BehaviourView.FaceHoldGapMinCm < 0.0 ? GapCm : FMath::Min(Body.BehaviourView.FaceHoldGapMinCm, GapCm);
	}
}

void FSandboxFaceHold::TickStoop(double DeltaTime)
{
	const FSandboxBehaviourTuning& Life = Body.Tuning.Behaviour;
	// (Only a body that stands or flinches and holds no belly: bent on a stagger's steps or on a doubling over it walked twice as
	// many steps, palm_face_then_belly 8 for 4.)
	const bool bStoop = HandSide >= 0 && bPlaced && !Body.BellyHold->IsOn() &&
		(Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch);
	StoopShare = bStoop ? (Life.FaceHoldStoopInS > 0.0 ? FMath::Min(StoopShare + DeltaTime / Life.FaceHoldStoopInS, 1.0) : 1.0)
		: (Life.FaceHoldStoopOutS > 0.0 ? FMath::Max(StoopShare - DeltaTime / Life.FaceHoldStoopOutS, 0.0) : 0.0);
}
