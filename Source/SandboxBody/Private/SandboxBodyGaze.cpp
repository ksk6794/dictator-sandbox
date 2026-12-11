#include "SandboxBodyGaze.h"
#include "SandboxBodyController.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxCover.h"
#include "SandboxBodyShared.h"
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

using SandboxBodyShared::KeepLatest;

double FSandboxBodyGaze::NearestViewerCm() const
{
	// Over the floor, to the nearest body: a player who stands 60 cm from a body that lies is 60 cm from it, whatever the head's height.
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		if (Thing.Kind != ESandboxSeenKind::Viewer || !Body.Mesh)
		{
			continue;
		}
		for (const FSandboxSensedBody& Each : Body.SensedBodies())
		{
			if (const FSandboxSensedBody* SensedBody = &Each; SensedBody->IsValidBodyInstance())
			{
				const double DistanceCm = FVector::Dist2D(Thing.LocationCm, SensedBody->GetCOMPosition());
				BestCm = BestCm < 0.0 ? DistanceCm : FMath::Min(BestCm, DistanceCm);
			}
		}
	}
	return BestCm;
}


void FSandboxBodyGaze::MeasureViewer()
{
	SANDBOX_SCOPE(MeasureViewer);
	// Read only: what it was told and where its bodies are. What staying down and the get-up decide on is worked out always; the
	// rest is measured for a subscriber only (AQ-13).
	const double ViewerCm = NearestViewerCm();
	Body.Sense.ViewerCm = ViewerCm;
	if (!Body.Telemetry.IsRead())
	{
		return;
	}
	Body.BehaviourView.ViewerLastCm = ViewerCm;
	if (ViewerCm < 0.0)
	{
		return;
	}
	++Body.BehaviourView.ViewerFrames;
	Body.BehaviourView.ViewerMinCm = Body.BehaviourView.ViewerMinCm < 0.0 ? ViewerCm : FMath::Min(Body.BehaviourView.ViewerMinCm, ViewerCm);
	if (Body.ElapsedS >= ViewerSeriesNextS - KINDA_SMALL_NUMBER)
	{
		KeepLatest(Body.BehaviourView.ViewerSeries, Body.Telemetry.LogLimit);
		Body.BehaviourView.ViewerSeries.Add(FVector2D(Body.ElapsedS, ViewerCm));
		ViewerSeriesNextS = Body.ElapsedS + 0.25;
	}
}


void FSandboxBodyGaze::UpdateGaze(double DeltaTime, const FVector& Facing)
{
	SANDBOX_SCOPE(UpdateGaze);
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	const FSandboxSensedBody* Head = Body.SenseBody(Body.Tuning.Rig.Head);
	if (!Head || Body.NeckMeshIndex == INDEX_NONE)
	{
		return;
	}
	const FVector Eye = Head->GetCOMPosition();
	// What it attends to: a threat first, the one nearest its contact; else the nearest thing it has noticed that moves. It stays on a
	// thing for gaze_dwell_s before another may take its place, unless that one is a threat.
	const FSandboxSeen* Threat = nullptr;
	const FSandboxSeen* Mover = nullptr;
	const FSandboxSeen* Current = nullptr;
	double MoverCm = TNumericLimits<double>::Max();
	double ThreatS = TNumericLimits<double>::Max();
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		const USandboxBodyController::FSeenTrack* Track = Body.SeenTracks.FindByPredicate([&Thing](const USandboxBodyController::FSeenTrack& Each) { return Each.Name == Thing.Name; });
		if (!Track || Track->InViewS < Look.NoticeS - KINDA_SMALL_NUMBER)
		{
			continue;
		}
		if (Thing.Name == GazeOn)
		{
			Current = &Thing;
		}
		if (Track->bThreat && (!Threat || Track->TimeToContactS < ThreatS))
		{
			Threat = &Thing;
			ThreatS = Track->TimeToContactS;
		}
		const double DistanceCm = FVector::Dist(Thing.LocationCm, Eye);
		if (Thing.VelocityCmS.Size() >= Look.GazeMoveMps * 100.0 && DistanceCm < MoverCm)
		{
			Mover = &Thing;
			MoverCm = DistanceCm;
		}
	}
	const bool bDwelling = Current && Body.ElapsedS - GazeOnSinceS < Look.GazeDwellS;
	// Only an upright body whose pose is its own looks about: falling, lying, getting up or posed from outside, the head goes back.
	const bool bLooks = Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside();
	// After a threat, the place it is held at (N5 step 3): felt, so looked at whether it was in view or not.
	const FSandboxBodyHold* Held = nullptr;
	if (bLooks && !Threat)
	{
		for (const FSandboxBodyHold& Hold : Body.Sense.Holds)
		{
			// A hold on the head moves with the head: the neck would chase it. The strongest other is looked at.
			if (Body.GroupOf(Hold.Bone) != ESandboxMuscleGroup::Neck && (!Held || Hold.ForceN > Held->ForceN))
			{
				Held = &Hold;
			}
		}
	}
	const FSandboxSeen* Target = !bLooks || Held ? nullptr : Threat ? Threat : bDwelling ? Current : Mover ? Mover : Current;
	const FName TargetName = Held ? Held->Holder : Target ? Target->Name : NAME_None;
	const FVector TargetCm = Held ? Held->PointCm : Target ? Target->LocationCm : FVector::ZeroVector;
	if (TargetName != GazeOn)
	{
		GazeOn = TargetName;
		GazeOnSinceS = Body.ElapsedS;
		++Body.PerceptionView.GazeShifts;
	}
	// The way to it, seen from the chest as the reference pose has it: yaw about up, pitch about the side.
	double GoalYawDeg = 0.0;
	double GoalPitchDeg = 0.0;
	if (Target || Held)
	{
		GazeGoalToward(TargetCm, GoalYawDeg, GoalPitchDeg);
		GazePointCm = TargetCm;
		GazePointAtS = Body.ElapsedS;
		const double ErrorDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | (TargetCm - Eye).GetSafeNormal(), -1.0, 1.0)));
		++Body.PerceptionView.GazeFrames;
		Body.PerceptionView.GazeErrorSumDeg += ErrorDeg;
		if (Held)
		{
			++Body.PerceptionView.GazeHoldFrames;
			Body.PerceptionView.GazeHoldErrorSumDeg += ErrorDeg;
		}
	}
	const bool bAtLimit = FMath::Abs(GoalYawDeg) > Look.GazeMaxYawDeg || FMath::Abs(GoalPitchDeg) > Look.GazeMaxPitchDeg;
	Body.PerceptionView.GazeAtLimitFrames += bAtLimit ? 1 : 0;
	GoalYawDeg = FMath::Clamp(GoalYawDeg, -Look.GazeMaxYawDeg, Look.GazeMaxYawDeg);
	GoalPitchDeg = FMath::Clamp(GoalPitchDeg, -Look.GazeMaxPitchDeg, Look.GazeMaxPitchDeg);
	Body.GazeClaims.Ask(ESandboxGazeUser::Perception, GoalYawDeg, GoalPitchDeg);
}


void FSandboxBodyGaze::AskGazeToward(ESandboxGazeUser User, const FVector& PointCm)
{
	// Decision 435 (life.cover_peek): a covered body's peek is its look let past the gaze's bounds, toward where the player is: a turn
	// of the neck when he stands beside a body on its back, a lift of the head when he stands before one sitting bowed. Here and not in
	// behaviour.watch_lying's look alone, so that a perceiving gaze (a session with -Perception) is let past them as well. (A written
	// pose for the player at the side, the neck turned 40 degrees, turned a sitting body's bowed head sideways.)
	const double Peek = FMath::SmoothStep(0.0, 1.0, Body.Cover->PeekShare);
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	const double MaxYawDeg = FMath::Lerp(Look.GazeMaxYawDeg, FMath::Max(Body.Tuning.Life.CoverPeekYawDeg, Look.GazeMaxYawDeg), Peek);
	const double MaxPitchDeg = FMath::Lerp(Look.GazeMaxPitchDeg, FMath::Max(Body.Tuning.Life.CoverPeekPitchDeg, Look.GazeMaxPitchDeg), Peek);
	if (!Body.GazeClaims.WouldHold(User))
	{
		return;
	}
	double GoalYawDeg = 0.0;
	double GoalPitchDeg = 0.0;
	GazeGoalToward(PointCm, GoalYawDeg, GoalPitchDeg);
	GazePointCm = PointCm;
	GazePointAtS = Body.ElapsedS;
	Body.GazeClaims.Ask(User, FMath::Clamp(GoalYawDeg, -MaxYawDeg, MaxYawDeg), FMath::Clamp(GoalPitchDeg, -MaxPitchDeg, MaxPitchDeg));
}


void FSandboxBodyGaze::ResolveGaze(double DeltaTime)
{
	// (Only the gaze's own pace moves it: one step a tick, whoever asked. A gaze nobody asks for comes back at the same pace, not at
	// once and not never; a holder with no goal leaves it as it is.)
	if (Body.GazeClaims.Holder() == ESandboxGazeUser::None)
	{
		if (Body.GazeYawDeg != 0.0 || Body.GazePitchDeg != 0.0 || GazeYawRateDps != 0.0 || GazePitchRateDps != 0.0)
		{
			StepGaze(DeltaTime, 0.0, 0.0);
		}
	}
	else if (Body.GazeClaims.HasGoal())
	{
		StepGaze(DeltaTime, Body.GazeClaims.YawDeg(), Body.GazeClaims.PitchDeg());
	}
}


bool FSandboxBodyGaze::GetLookPoint(double MaxViewerCm, FVector& OutCm, FName& OutWhat) const
{
	// Fixed: the face may be posed before the controller's tick of a frame or after it, so a turn of the neck two frames of
	// 1/90 s old and a little is still this moment's.
	constexpr double LookFreshS = 0.03;
	static const FName GazeName(TEXT("gaze"));
	static const FName ViewerName(TEXT("viewer"));
	if (GazePointAtS >= 0.0 && Body.ElapsedS - GazePointAtS <= LookFreshS)
	{
		OutCm = GazePointCm;
		OutWhat = GazeName;
		return true;
	}
	const FSandboxSensedBody* Head = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Head) : nullptr;
	if (!Head)
	{
		return false;
	}
	const FVector Eye = Head->GetCOMPosition();
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		const double DistanceCm = FVector::Dist(Thing.LocationCm, Eye);
		if (Thing.Kind == ESandboxSeenKind::Viewer && DistanceCm <= MaxViewerCm && (BestCm < 0.0 || DistanceCm < BestCm))
		{
			BestCm = DistanceCm;
			OutCm = Thing.LocationCm;
		}
	}
	OutWhat = ViewerName;
	if (BestCm < 0.0)
	{
		return false;
	}
	// The player's head, not the capsule under it, which is a viewer too in a headset and nearer to a head that is low: of the
	// viewers that stand where the nearest one does, the highest, as NearestViewer has it (the review of 4 December 2026).
	const FVector Nearest = OutCm;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer && FVector::Dist2D(Thing.LocationCm, Nearest) <= Body.Tuning.Behaviour.LookViewerTogetherCm && Thing.LocationCm.Z > OutCm.Z)
		{
			OutCm = Thing.LocationCm;
		}
	}
	return true;
}


void FSandboxBodyGaze::GazeGoalToward(const FVector& PointCm, double& OutYawDeg, double& OutPitchDeg) const
{
	// Not bounded here: the caller counts a goal beyond the bounds and then clamps it.
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	OutYawDeg = Body.GazeYawDeg;
	OutPitchDeg = Body.GazePitchDeg;
	const FSandboxSensedBody* Head = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Head) : nullptr;
	const FSandboxSensedBody* Chest = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Chest) : nullptr;
	if (!Head || !Chest)
	{
		return;
	}
	const FVector Eye = Head->GetCOMPosition();
	// The way to it, seen from the chest as the reference pose has it: yaw about up, pitch about the side.
	const FVector Way = Body.ChestRefRotation.RotateVector(Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(PointCm - Eye)).GetSafeNormal();
	// Straight above or below the yaw means nothing: the head keeps the yaw it has. Behind the shoulders the angle meets its seam
	// at 180 degrees: a target there is taken whichever way round the head is nearer to, or one straight behind would swing the
	// head from one limit to the other as it crossed the seam (found in the review of 27 November 2026).
	const double YawDeg = FSandboxBodyProbe::GazeYawDeg(FMath::RadiansToDegrees(FMath::Atan2(-Way.X, Way.Y)), Body.GazeYawDeg, Look.GazeHeadShare);
	OutYawDeg = FVector2D(Way.X, Way.Y).Size() > 0.2 ? YawDeg * Look.GazeHeadShare : Body.GazeYawDeg;
	OutPitchDeg = FMath::RadiansToDegrees(FMath::Atan2(Way.Z, FVector2D(Way.X, Way.Y).Size())) * Look.GazeHeadShare;
}


bool FSandboxBodyGaze::NearestViewer(double MaxCm, FVector& OutCm) const
{
	// Over the floor, to the nearest of the body's bodies, as NearestViewerCm measures it.
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		if (Thing.Kind != ESandboxSeenKind::Viewer || !Body.Mesh)
		{
			continue;
		}
		for (const FSandboxSensedBody& Each : Body.SensedBodies())
		{
			if (const FSandboxSensedBody* SensedBody = &Each; SensedBody->IsValidBodyInstance())
			{
				const double DistanceCm = FVector::Dist2D(Thing.LocationCm, SensedBody->GetCOMPosition());
				if (DistanceCm <= MaxCm && (BestCm < 0.0 || DistanceCm < BestCm))
				{
					BestCm = DistanceCm;
					OutCm = Thing.LocationCm;
				}
			}
		}
	}
	if (BestCm < 0.0)
	{
		return false;
	}
	// The point looked at is the player's head: in a headset the player's capsule is a viewer too, standing under the head and told first,
	// and on a near tie its middle, 80 cm below the head, was taken (the fifth window's reading of its claims). Of the viewers that stand
	// where the nearest one does (within behaviour.look_viewer_together_cm over the floor), the highest.
	const FVector Nearest = OutCm;
	for (const FSandboxSeen& Thing : Body.Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer && FVector::Dist2D(Thing.LocationCm, Nearest) <= Body.Tuning.Behaviour.LookViewerTogetherCm && Thing.LocationCm.Z > OutCm.Z)
		{
			OutCm = Thing.LocationCm;
		}
	}
	return true;
}


void FSandboxBodyGaze::StepGaze(double DeltaTime, double GoalYawDeg, double GoalPitchDeg)
{
	// No faster than gaze_speed_dps, and up to that speed and down from it over gaze_rise_s: the neck's target never jumps, and
	// never starts or stops turning in one frame. It slows so as to arrive, not to overshoot.
	const FSandboxPerceptionTuning& Look = Body.Tuning.Perception;
	const double MaxDps = Look.GazeSpeedDps;
	const double Accel = Look.GazeRiseS > 0.0 ? MaxDps / Look.GazeRiseS : TNumericLimits<double>::Max();
	const auto Axis = [&](double& Now, double& Rate, double Goal)
	{
		const double Left = Goal - Now;
		// The speed that stops on the goal with the acceleration there is.
		const double Arrive = FMath::Sign(Left) * FMath::Min(MaxDps, FMath::Sqrt(2.0 * Accel * FMath::Abs(Left)));
		const double Change = Accel * DeltaTime;
		Rate = FMath::Clamp(Arrive, Rate - Change, Rate + Change);
		double Step = Rate * DeltaTime;
		if ((Left >= 0.0 && Step > Left) || (Left <= 0.0 && Step < Left))
		{
			Step = Left;
			Rate = 0.0;
		}
		Now += Step;
	};
	Axis(Body.GazeYawDeg, GazeYawRateDps, GoalYawDeg);
	Axis(Body.GazePitchDeg, GazePitchRateDps, GoalPitchDeg);
}


bool FSandboxBodyGaze::CanLookAtBlow() const
{
	return Body.IsUpright() || (Body.Tuning.Life.RiseHit > 0.5 && Body.States.Now == ESandboxBodyState::GetUp);
}

