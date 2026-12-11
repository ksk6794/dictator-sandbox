#include "SandboxPerception.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyGaze.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyPose.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxOffer.h"
#include "SandboxStruggle.h"
#include "SandboxHeldArms.h"
#include "SandboxFaceHold.h"
#include "SandboxBellyHold.h"
#include "SandboxFear.h"
#include "SandboxHoldHand.h"
#include "SandboxHurtLeg.h"
#include "SandboxHurtTrunk.h"
#include "SandboxBodyShared.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::ReferenceArmCm;


void FSandboxPerception::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePerception);
	// It reads the bodies and what it is told, and writes only its own account: measuring changes nothing.
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	Body.PerceptionView.bOn = true;
	++Body.PerceptionView.TellFrames;
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	const FSandboxSensedBody* Trunk = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (!Head || !Head->IsValidBodyInstance() || !Trunk || !Trunk->IsValidBodyInstance())
	{
		return;
	}
	const FTransform HeadNow = Head->GetUnrealWorldTransform();
	const FVector Facing = HeadNow.GetRotation().RotateVector(Body.HeadForwardLocal);
	const double CosHalf = FMath::Cos(FMath::DegreesToRadians(Look.ViewHalfAngleDeg));
	const struct { const FSandboxSensedBody* Sensed; FName Name; double RadiusCm; bool bHead; } Parts[] = {
		{ Head, Body.Tuning.Rig.Head, Look.HeadRadiusCm, true }, { Trunk, Body.Tuning.Rig.Chest, Look.TrunkRadiusCm, false } };
	TArray<USandboxBodyController::FSeenTrack> Next;
	Next.Reserve(Body.Sense.Seen.Num());
	bool bAnyInView = false;
	// Decision 203 (perception.guard_graded): the nearest fist the body has noticed, its gap to the face (read only).
	Body.GradedFistGapCm = -1.0;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer)
		{
			continue;
		}
		const USandboxBodyController::FSeenTrack* Before = Body.SeenTracks.FindByPredicate([&Thing](const USandboxBodyController::FSeenTrack& Track) { return Track.Name == Thing.Name; });
		USandboxBodyController::FSeenTrack Track = Before ? *Before : USandboxBodyController::FSeenTrack{ Thing.Name };
		const FVector To = Thing.LocationCm - Head->GetCOMPosition();
		const bool bInView = !To.IsNearlyZero() && (To.GetSafeNormal() | Facing) >= CosHalf;
		bAnyInView = bAnyInView || bInView;
		Track.InViewS = bInView ? Track.InViewS + DeltaTime : 0.0;
		const bool bNoticed = bInView && Track.InViewS >= Look.NoticeS - KINDA_SMALL_NUMBER;
		if (bNoticed && !Track.bNoticed)
		{
			++Body.PerceptionView.Noticed;
		}
		Track.bNoticed = Track.bNoticed || bNoticed;
		if (Track.bNoticed && Thing.Kind == ESandboxSeenKind::Hand && Thing.Grip >= Look.GuardFistGrip)
		{
			const double FistGapCm = FMath::Max((Thing.LocationCm - Head->GetCOMPosition()).Size() - Look.HeadRadiusCm -
				(Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm), 0.0);
			Body.GradedFistGapCm = Body.GradedFistGapCm < 0.0 ? FistGapCm : FMath::Min(Body.GradedFistGapCm, FistGapCm);
		}
		// A threat: closing on the head or the trunk fast, with little time left, or held near the face. Only what is noticed.
		bool bThreat = false;
		FSandboxThreatEvent Worst;
		Worst.TimeToContactS = TNumericLimits<double>::Max();
		for (const auto& Part : Parts)
		{
			const FVector Gap = Thing.LocationCm - Part.Sensed->GetCOMPosition();
			const double DistanceCm = Gap.Size();
			const double GapCm = DistanceCm - Part.RadiusCm - (Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm);
			const double ClosingCmS = DistanceCm > 1.0 ? -((Thing.VelocityCmS - Part.Sensed->GetUnrealWorldVelocity()) | Gap) / DistanceCm : 0.0;
			// At the speed it closes with now. (With the gain of that speed counted in, from one frame to the next, a hand that had just
			// started read 0.09 s for 0.22: the start's jolt is no measure of what follows.)
			const double TimeS = ClosingCmS > 0.0 ? FMath::Max(GapCm, 0.0) / ClosingCmS : TNumericLimits<double>::Max();
			// On a course that meets the part: the nearest the two come, at the speed they close with now, within their sizes. (Asked of
			// the closing speed alone, a hand that would pass half a metre from the head counted.)
			const FVector Relative = Thing.VelocityCmS - Part.Sensed->GetUnrealWorldVelocity();
			const double RelativeSq = Relative.SizeSquared();
			const double Along = RelativeSq > 1.0 ? FMath::Max(-(Gap | Relative) / RelativeSq, 0.0) : 0.0;
			const double MissCm = (Gap + Relative * Along).Size() - Part.RadiusCm - (Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm);
			const bool bOnCourse = MissCm <= 0.0;
			const bool bComing = bOnCourse && ClosingCmS >= Look.ThreatSpeedMps * 100.0 && TimeS <= Look.ThreatTimeS;
			// Once a threat, it stays one while it still closes in twice the time: a speed or a time on its threshold made one hand many threats.
			constexpr double KeptTimes = 2.0;
			const bool bStill = Track.bThreat && bOnCourse && ClosingCmS > 0.0 && TimeS <= KeptTimes * Look.ThreatTimeS;
			const bool bNear = Part.bHead && GapCm <= Look.ThreatNearCm;
			if (bNoticed && (bComing || bStill || bNear) && (!bThreat || TimeS < Worst.TimeToContactS))
			{
				bThreat = true;
				Worst.Part = Part.Name;
				Worst.TimeToContactS = TimeS;
				Worst.GapCm = GapCm;
				Worst.ClosingMps = ClosingCmS * 0.01;
				Worst.bNear = !bComing && !bStill;
			}
		}
		Track.TimeToContactS = bThreat ? Worst.TimeToContactS : TNumericLimits<double>::Max();
		if (bThreat && !Track.bThreat)
		{
			Worst.Name = Thing.Name;
			Worst.TimeS = Body.ElapsedS;
			Body.PerceptionView.Threats.Add(Worst);
			// R10, step 4 (behaviour.fear): each threat seen raises fear.
			if (Body.Tuning.Behaviour.Fear > 0.5)
			{
				Body.Fear->Add(Body.Tuning.Behaviour.FearPerThreat, false);
			}
			// Decision 518 (perception.guard_things): a thing thrown at the head raises the event guard though the graded guard answers fists.
			const bool bEventGuard = Look.GuardGraded <= 0.5 || (Look.GuardThings > 0.5 && Thing.Kind == ESandboxSeenKind::Thing);
			if (Look.Guard > 0.5 && bEventGuard && Worst.Part == Body.Tuning.Rig.Head && (Worst.bNear || Worst.TimeToContactS >= Look.GuardTimeS) && Body.GuardSide < 0 &&
				(!Worst.bNear || Look.AnticipateNear > 0.5) &&
				Look.Anticipate > 0.5 && AnticipateDueS < 0.0 && Body.ElapsedS >= AnticipateUntilS)
			{
				// Only with an anticipation that falls due: the guard rises with it, or not at all (left over, it rose later for another threat).
				// The near arm: the threat's side of the chest (the mesh's left is +x).
				const FVector Across = Trunk->GetUnrealWorldTransform().GetRotation().UnrotateVector(Thing.LocationCm - Trunk->GetCOMPosition());
				const FVector Side = Body.ChestRefRotation.RotateVector(Across);
				GuardWantedSide = Side.X >= 0.0 ? 0 : 1;
				GuardWantedOn = Thing.Name;
			}
			// C12 (perception.anticipate_near): a hand only near the face, not coming at it, is anticipated as a blow only at 1.
			const bool bAnticipates = Look.Anticipate > 0.5 && (!Worst.bNear || Look.AnticipateNear > 0.5);
			if (bAnticipates && AnticipateDueS < 0.0 && Body.ElapsedS >= AnticipateUntilS)
			{
				AnticipateDueS = Body.ElapsedS + Look.ReactS;
			}
			else if (bAnticipates && AnticipateFromS >= 0.0 && Body.ElapsedS < AnticipateUntilS)
			{
				// Another threat while it holds: it holds on, rather than letting go before that one lands.
				AnticipateUntilS = FMath::Max(AnticipateUntilS, Body.ElapsedS + Look.ReactS + Look.AnticipateHoldS);
				AnticipatePoseUntilS = FMath::Max(AnticipatePoseUntilS, AnticipateUntilS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: %s is a threat to %s at %.3f s (%.2f s to the contact, %.1f cm, %.2f m/s%s)"), *Thing.Name.ToString(), *Worst.Part.ToString(),
				Body.ElapsedS, Worst.TimeToContactS < 1.0e6 ? Worst.TimeToContactS : -1.0, Worst.GapCm, Worst.ClosingMps, Worst.bNear ? TEXT(", near the face") : TEXT(""));
			Track.bNearOnly = Worst.bNear;
		}
		else if (bThreat && Track.bNearOnly && !Worst.bNear)
		{
			// C12 (perception.anticipate_near 0): a hand that was only near the face and now comes at it is anticipated as it begins to come.
			Track.bNearOnly = false;
			if (Look.Anticipate > 0.5 && Look.AnticipateNear <= 0.5 && AnticipateDueS < 0.0 && Body.ElapsedS >= AnticipateUntilS)
			{
				AnticipateDueS = Body.ElapsedS + Look.ReactS;
			}
			else if (Look.Anticipate > 0.5 && Look.AnticipateNear <= 0.5 && AnticipateFromS >= 0.0 && Body.ElapsedS < AnticipateUntilS)
			{
				// Another that comes while one holds: it holds on, as at a threat's onset.
				AnticipateUntilS = FMath::Max(AnticipateUntilS, Body.ElapsedS + Look.ReactS + Look.AnticipateHoldS);
				AnticipatePoseUntilS = FMath::Max(AnticipatePoseUntilS, AnticipateUntilS);
			}
		}
		Track.bNearOnly = Track.bNearOnly && bThreat;
		Track.bThreat = bThreat;
		Next.Add(Track);
	}
	Body.SeenTracks = MoveTemp(Next);
	if (bAnyInView)
	{
		++Body.PerceptionView.SeenFrames;
	}
	if (Look.Gaze > 0.5)
	{
		Body.PartBodyGaze->UpdateGaze(DeltaTime, Facing);
	}
}

void FSandboxPerception::TickAnticipation(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateAnticipation);
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	// Due: unless the blow has landed already (too late), or the body is no longer upright, it braces and draws its head in.
	if (AnticipateDueS >= 0.0 && Body.ElapsedS >= AnticipateDueS - KINDA_SMALL_NUMBER)
	{
		const double ThreatS = AnticipateDueS - Look.ReactS;
		AnticipateDueS = -1.0;
		if (Braces(Body.LastHitS, ThreatS, Body.IsUpright(), Body.States.Now == ESandboxBodyState::GetUp, bAnticipationJudged))
		{
			AnticipateFromS = Body.ElapsedS;
			AnticipateUntilS = Body.ElapsedS + Look.AnticipateHoldS;
			AnticipatePoseUntilS = AnticipateUntilS;
			bAnticipationJudged = false;
			++Body.PerceptionView.Anticipations;
			// Not an arm that holds the face or the belly (R5's C37, C38): the hand stays where it holds; nor one they are letting go.
			// Nor an arm that a fall's run begun at the sign (fall.ready) catches with: both would write its target (the ninth reading).
			if (GuardWantedSide >= 0 && Body.GuardSide < 0 && GuardWantedSide != Body.FaceHold->Hand() && !Body.BellyHold->IsOn() && !Body.bHoldReleasing[GuardWantedSide] && !Body.PalmRun[GuardWantedSide].bLetting &&
				GuardWantedSide != Body.HoldHand->Hand() && GuardWantedSide != Body.HurtLeg->Hand() && GuardWantedSide != Body.HurtTrunk->Hand() &&
				!(Body.FallRunner->State().bActive && Body.FallRunner->State().bCatching[GuardWantedSide]))
			{
				Body.GuardSide = GuardWantedSide;
				GuardOn = GuardWantedOn;
				GuardUntilS = Body.ElapsedS + Look.GuardHoldS;
				GuardPointCm = FVector::ZeroVector;
				bGuardPlaced = false;
				++Body.PerceptionView.Guards;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: raises its %s arm against %s at %.3f s"), Body.GuardSide == 0 ? TEXT("left") : TEXT("right"), *GuardOn.ToString(), Body.ElapsedS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: braces for what it sees coming at %.3f s"), Body.ElapsedS);
		}
		// The arm a threat to the head asked for is raised now or not at all.
		GuardWantedSide = -1;
	}
	// What followed: a contact (and how long after the brace), or none within a second (a false alarm).
	if (!bAnticipationJudged && AnticipateFromS >= 0.0)
	{
		const EFollowed What = Followed(Body.LastHitS, AnticipateFromS, Body.ElapsedS);
		if (What == EFollowed::Contact)
		{
			Body.PerceptionView.AnticipationLeadSumS += Body.LastHitS - AnticipateFromS;
			++Body.PerceptionView.AnticipationLeads;
			bAnticipationJudged = true;
			// The brace and the pose hold on through the contact; with the hit's flinch the pose is taken as the larger of the two (UpdatePoseTurns).
		}
		else if (What == EFollowed::FalseAlarm)
		{
			++Body.PerceptionView.FalseAlarms;
			bAnticipationJudged = true;
		}
	}
	if (Body.GuardSide >= 0)
	{
		TickGuard();
	}
	// The pose: in over anticipate_pose_s while it holds, out again after; never in one step.
	const bool bHolding = AnticipateFromS >= 0.0 && Body.ElapsedS < AnticipatePoseUntilS && Body.IsUpright();
	AnticipateWeight = SandboxBodyShared::EaseShareIn(AnticipateWeight, bHolding, Look.AnticipatePoseS, DeltaTime);
	if (!bHolding && AnticipateWeight <= 0.0 && bAnticipationJudged && Body.ElapsedS >= AnticipateUntilS)
	{
		AnticipateFromS = -1.0;
	}
}

void FSandboxPerception::TickGuard()
{
	SANDBOX_SCOPE(UpdateGuard);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	const FSandboxSeen* Thing = Body.Sense.Seen.FindByPredicate([this](const FSandboxSeen& Each) { return Each.Name == GuardOn; });
	if (Body.ElapsedS >= GuardUntilS || !Body.IsUpright() || Body.States.Now == ESandboxBodyState::GetUp || Body.IsPosedFromOutside() || !Head || (!Thing && !bGuardPlaced))
	{
		Body.PartBodyPalms->StopGuard();
		return;
	}
	// Toward the threat as it is now, guard_reach_cm from the face; where it was last if it is no longer told.
	const FVector Face = Head->GetCOMPosition();
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (Look.GuardBoth > 0.5)
	{
		// L7: both forearms before the face, the palms to the threat, by the threat's way from the face (kept when it is no longer told).
		if (Thing)
		{
			GuardTowardCm = (Thing->LocationCm - Face).GetSafeNormal();
		}
		const FVector Toward = GuardTowardCm.IsNearlyZero() ? FVector(0.0, 1.0, 0.0) : GuardTowardCm;
		FVector Left = FVector::CrossProduct(Toward, FVector::UpVector).GetSafeNormal();
		Left = Left.IsNearlyZero() ? FVector(1.0, 0.0, 0.0) : Left;
		const auto PointOf = [&](int32 Side) { return Face + Toward * Look.GuardNearCm + Left * (Side == 0 ? Look.GuardSpreadCm : -Look.GuardSpreadCm) + FVector::UpVector * Look.GuardUpCm; };
		// A guarding arm that a hand takes hold of is let go to that hand (R2's held arm answers it): the second at once, the first with
		// the whole guard. (A guard that held its arm against the hand that holds it would pull against the hand.)
		if (Body.GuardSecond >= 0 && Body.PartBodyPalms->IsArmHeld(Body.GuardSecond))
		{
			if (Body.bGuardSecondPlaced && Animation)
			{
				const int32 Held = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Body.GuardSecond]);
				if (Held != INDEX_NONE)
				{
					Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Guard, TEXT("GuardSecondRelease"), *Animation, Held, Body.GuardSecondPointCm, 0.0, Look.GuardBlendS);
				}
			}
			++Body.PerceptionView.GuardArmsHeld;
			Body.GuardSecond = -1;
			Body.bGuardSecondPlaced = false;
			Body.bGuardSecondBlocked = true;
		}
		if (Body.PartBodyPalms->IsArmHeld(Body.GuardSide))
		{
			++Body.PerceptionView.GuardArmsHeld;
			Body.PartBodyPalms->StopGuard();
			return;
		}
		// The second arm, if nothing else has it (a hold, a palm, a catch, a hand that holds it).
		const int32 Other = 1 - Body.GuardSide;
		if (Body.GuardSecond < 0 && !Body.bGuardSecondBlocked && Body.PartBodyPalms->IsHandFree(Other) && !Body.PartBodyPalms->IsArmHeld(Other) && Other != Body.FaceHold->Hand() && !Body.BellyHold->IsOn() && !Body.PalmRun[Other].bLetting &&
			!Body.bHoldReleasing[Other] && !(Body.FallRunner->State().bActive && Body.FallRunner->State().bCatching[Other]))
		{
			Body.GuardSecond = Other;
			Body.bGuardSecondPlaced = false;
			++Body.PerceptionView.GuardsBoth;
		}
		Body.PartBodyPose->SetPalmAxes();
		for (const int32 Side : { Body.GuardSide, Body.GuardSecond })
		{
			if (Side < 0 || !Animation)
			{
				continue;
			}
			const int32 Each = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
			const FVector Point = PointOf(Side);
			bool& bPlaced = Side == Body.GuardSide ? bGuardPlaced : Body.bGuardSecondPlaced;
			// (AQ-12, the night's review: an arm the claims refuse is not counted as placed, and its hand is not aimed.)
			bool bWrote = false;
			if (!bPlaced)
			{
				bWrote = Body.PartBodyPalms->PlaceArm(ESandboxLimbUser::Guard, Hands[Side], Point, 1.0, Look.GuardBlendS, /*bElbowDown*/ true);
				if (bWrote)
				{
					FSandboxPoseRig::ReadJointLimits(Body.Mesh, Hands[Side], Body.PalmWristLimits[Side]);
					bPlaced = true;
				}
			}
			else if (Each != INDEX_NONE)
			{
				bWrote = Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Guard, *Animation, Each, Point);
			}
			if (bWrote && Each != INDEX_NONE && !Body.PalmLocal[Side].IsNearlyZero())
			{
				Animation->SetLimbEndAim(Each, FVector::UpVector, Toward, Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], Look.GuardPalmShare);
			}
			(Side == Body.GuardSide ? GuardPointCm : Body.GuardSecondPointCm) = Point;
		}
		return;
	}
	const FVector Point = Thing ? Face + (Thing->LocationCm - Face).GetSafeNormal() * Look.GuardReachCm : GuardPointCm;
	const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Body.GuardSide]);
	if (!bGuardPlaced)
	{
		// (AQ-12, the night's review: placed only once the claims let it.)
		bGuardPlaced = Body.PartBodyPalms->PlaceArm(ESandboxLimbUser::Guard, Hands[Body.GuardSide], Point, 1.0, Look.GuardBlendS, /*bElbowDown*/ true);
	}
	else if (Animation && End != INDEX_NONE)
	{
		Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Guard, *Animation, End, Point);
	}
	GuardPointCm = Point;
}

void FSandboxPerception::TickGradedGuard(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateGradedGuard);
	// Decision 203 (decision 187): "better by the distance: with a fist about 50 cm from the face the hands are as if ready, raised a little
	// nearer the chest; with the fist close the hands are before the face, something like an opened, relaxed fist". Both arms, by the nearest
	// fist's gap to the face, along the trunk's own front: the hands never go toward the fist (the event guard "reached its fingers forward").
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
	if (!Animation || !Head || !Head->IsValidBodyInstance() || !Chest || !Chest->IsValidBodyInstance())
	{
		return;
	}
	const bool bOn = Look.GuardGraded > 0.5 && Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside();
	const double GapCm = Body.GradedFistGapCm;
	if (GapCm >= 0.0)
	{
		Body.PerceptionView.GradedFistMinCm = Body.PerceptionView.GradedFistMinCm < 0.0 ? GapCm : FMath::Min(Body.PerceptionView.GradedFistMinCm, GapCm);
	}
	// Ready from far to near, before the face from its own far to near (1 nearer still).
	const double ReadyWanted = bOn && GapCm >= 0.0 ? 1.0 - FMath::SmoothStep(Look.GuardReadyNearCm, Look.GuardReadyFarCm, GapCm) : 0.0;
	const double FaceWanted = bOn && GapCm >= 0.0 ? 1.0 - FMath::SmoothStep(Look.GuardFaceNearCm, Look.GuardFaceFarCm, GapCm) : 0.0;
	// The trunk's own ways: its front over the floor (across the line of the shoulders and the trunk's line: the hips' line, TrunkForward's,
	// swung round in a step and turned the hands' targets over by 173 degrees), the world's up, and its left.
	const FSandboxSensedBody* Hips = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	FVector Front = Hips && Hips->IsValidBodyInstance() ? FVector::CrossProduct(Body.Mesh->GetBoneLocation(FName(TEXT("upperarm_r"))) - Body.Mesh->GetBoneLocation(FName(TEXT("upperarm_l"))),
		Chest->GetUnrealWorldTransform().GetLocation() - Hips->GetUnrealWorldTransform().GetLocation()) : Body.TrunkForward();
	Front.Z = 0.0;
	Front = Front.GetSafeNormal();
	if (Front.IsNearlyZero())
	{
		return;
	}
	// (Unreal's axes: front cross up is the left, as the event guard has it.)
	const FVector Left = FVector::CrossProduct(Front, FVector::UpVector).GetSafeNormal();
	Body.PartBodyPose->SetPalmAxes();
	bool bReady = false;
	bool bFace = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
		if (End == INDEX_NONE)
		{
			continue;
		}
		if (Body.bGradedReleasing[Side])
		{
			// Being let go: forgotten once its weight has gone (unless another user has placed the arm since: its settings are that user's).
			if (Animation->GetLimbWeight(End) <= 0.0 || Animation->GetLimbGoalWeight(End) > 0.0)
			{
				if (Animation->GetLimbGoalWeight(End) <= 0.0)
				{
					Animation->ClearLimbSettings(End);
				}
				Body.bGradedReleasing[Side] = false;
			}
			continue;
		}
		// An arm that something else has taken is that user's from this tick: its levels go to nothing, its limb is not touched.
		if (!Body.PartBodyPalms->IsGradedArmFree(Side))
		{
			Body.GradedReady[Side] = 0.0;
			Body.GradedFace[Side] = 0.0;
			if (Body.bGradedPlaced[Side])
			{
				Body.bGradedPlaced[Side] = false;
				++Body.PerceptionView.GuardArmsHeld;
			}
			continue;
		}
		// Up quickly, down slowly, never in one step.
		const auto Ease = [&](double& Level, double Wanted)
		{
			const double TimeS = Wanted > Level ? Look.GuardRiseS : Look.GuardFallS;
			Level += (Wanted - Level) * (TimeS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / TimeS) : 1.0);
			Level = FMath::Clamp(Level, 0.0, 1.0);
		};
		Ease(Body.GradedReady[Side], ReadyWanted);
		Ease(Body.GradedFace[Side], FaceWanted);
		const double Weight = FMath::Max(Body.GradedReady[Side], Body.GradedFace[Side]);
		const double Out = Side == 0 ? 1.0 : -1.0;
		const FVector ReadyPoint = Chest->GetCOMPosition() + Front * Look.GuardReadyForeCm + FVector::UpVector * Look.GuardReadyUpCm + Left * (Out * Look.GuardReadySpreadCm);
		// Before the face: at the face's height, but ahead of the chest, not of the head (a head thrown back by a blow put the point above and
		// behind the shoulder, and the upper arm's target turned over by 173 degrees).
		const FVector ChestAt = Chest->GetCOMPosition();
		const FVector FacePoint = FVector(ChestAt.X, ChestAt.Y, Head->GetCOMPosition().Z) + Front * Look.GuardFaceForeCm - FVector::UpVector * Look.GuardFaceDownCm +
			Left * (Out * Look.GuardFaceSpreadCm);
		// The hand rises from where it hangs (kept in the chest's frame from the moment the guard took the arm) toward the ready point and
		// on before the face, the placement whole: weighted in part between the hanging arm and the raised one, the arm swung forward and
		// out first, "reaching" again.
		if (!Body.bGradedPlaced[Side] && Weight > Look.GuardGradedStart)
		{
			// (AQ-12, the night's review: an arm another user holds is not bent for the guard, nor counted as raised; asked again next tick.)
			if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Guard, End, FSandboxLimbClaims::EWrite::Place))
			{
				continue;
			}
			const FSandboxSensedBody* HandBody = Body.SenseBody(Hands[Side]);
			const FVector HandAt = HandBody && HandBody->IsValidBodyInstance() ? HandBody->GetUnrealWorldTransform().GetLocation() : ReadyPoint;
			const FSandboxSensedBody* HipsAt = Body.SenseBody(Body.Tuning.Rig.Pelvis);
			Body.GradedRestLocal[Side] = (HipsAt && HipsAt->IsValidBodyInstance() ? HipsAt->GetUnrealWorldTransform() : Chest->GetUnrealWorldTransform()).InverseTransformPositionNoScale(HandAt);
			Body.PartBodyPalms->PlaceArm(ESandboxLimbUser::Guard, Hands[Side], HandAt, 1.0, Look.GuardRiseS, /*bElbowDown*/ true);
			// The elbow back, down and a little out, across the line to the hand wherever it is: the guard's "down" lies along that line for a
			// hand that hangs below its shoulder, the bend was undefined, and the lowered hand was thrown out to the side.
			Animation->SetLimbBend(End, FVector(Side == 0 ? Look.GuardElbowOut : -Look.GuardElbowOut, -Look.GuardElbowBack, -Look.GuardElbowDown).GetSafeNormal(),
				FVector::XAxisVector, /*bEaseTwice*/ true);
			FSandboxPoseRig::ReadJointLimits(Body.Mesh, Hands[Side], Body.PalmWristLimits[Side]);
			Body.bGradedPlaced[Side] = true;
			Body.GradedPointCm[Side] = HandAt;
		}
		// Where the hand hangs: where it hung as the guard took the arm, in the pelvis's frame (the pose's own hang: let go anywhere else, the
		// arm swung out on its way back to the pose; kept in the chest's frame, it went forward as the trunk turned to the fist and the lowered
		// arm reached toward it). Before the arm is taken, from the shoulder straight down, a little ahead and out.
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FName Upper = Skeleton.GetBoneName(Skeleton.GetParentIndex(Skeleton.GetParentIndex(End)));
		const double ArmCm = ReferenceArmCm(Skeleton, Hands[Side]);
		const FTransform HipsNow = Hips && Hips->IsValidBodyInstance() ? Hips->GetUnrealWorldTransform() : Chest->GetUnrealWorldTransform();
		const FVector RestPoint = Look.GuardRestKept > 0.5 && Body.bGradedPlaced[Side] ? HipsNow.TransformPositionNoScale(Body.GradedRestLocal[Side]) :
			Body.Mesh->GetBoneLocation(Upper) - FVector::UpVector * (ArmCm * Look.GuardRestArmShare) + Front * Look.GuardRestForeCm + Left * (Out * Look.GuardRestOutCm);
		const FVector Point = FMath::Lerp(FMath::Lerp(RestPoint, ReadyPoint, FMath::Clamp(Weight, 0.0, 1.0)), FacePoint, FMath::Clamp(Body.GradedFace[Side], 0.0, 1.0));
		if (!Body.bGradedPlaced[Side])
		{
			Body.GradedReady[Side] = Weight > 0.0 ? Body.GradedReady[Side] : 0.0;
			continue;
		}
		// (Both levels under the start: they ease toward nothing and never reach it, and an arm asked for nothing more stayed held out.)
		if (Weight <= Look.GuardGradedStart)
		{
			// Back where it hangs: let go from there over the fall's time (over the rise's 0.1 s the arm swung out to the side and back), its
			// settings forgotten once its weight has gone.
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Guard, TEXT("GradedGuard"), *Animation, End, RestPoint, 0.0, Look.GuardFallS);
			Body.bGradedPlaced[Side] = false;
			Body.bGradedReleasing[Side] = true;
			Body.GradedReady[Side] = 0.0;
			Body.GradedFace[Side] = 0.0;
			continue;
		}
		const bool bMoved = Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Guard, *Animation, End, Point);
		// The palm toward the face's middle and the fingers up as the hand comes before the face (not toward the fist).
		if (bMoved && !Body.PalmLocal[Side].IsNearlyZero())
		{
			const FVector PalmWay = (-Front * 0.5 - Left * (Out * 0.85)).GetSafeNormal();
			Animation->SetLimbEndAim(End, FVector::UpVector, PalmWay, Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], Look.GuardGradedPalmShare * Body.GradedFace[Side],
				Body.Tuning.Behaviour.PalmAimFadeFromDeg, Body.Tuning.Behaviour.PalmAimFadeToDeg);
		}
		Body.GradedPointCm[Side] = Point;
		bReady = bReady || Body.GradedReady[Side] >= 0.5;
		bFace = bFace || Body.GradedFace[Side] >= 0.5;
	}
	Body.PerceptionView.GradedReadyS += bReady ? DeltaTime : 0.0;
	Body.PerceptionView.GradedFaceS += bFace ? DeltaTime : 0.0;
}
