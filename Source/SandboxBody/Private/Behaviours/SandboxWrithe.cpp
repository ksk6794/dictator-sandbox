#include "SandboxWrithe.h"

#include "SandboxBodyController.h"
#include "SandboxBodyShared.h"
#include "SandboxPoseRig.h"
#include "SandboxBodyMuscles.h"
#include "SandboxCore.h"

bool FSandboxWrithe::IsActive() const
{
	return Body.Tuning.Life.Writhe > 0.5 || WeightNow > 0.0;
}

void FSandboxWrithe::Tick(double DeltaTime)
{
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const ESandboxBodyState State = Body.States.Now;
	const double StepS = LastS >= 0.0 ? FMath::Max(Body.ElapsedS - LastS, 0.0) : 0.0;
	LastS = Body.ElapsedS;
	// The blow that felled it: the largest felt within the second before while the body went down (as the fall's run reads it).
	if (State == ESandboxBodyState::Falling || State == ESandboxBodyState::Lying)
	{
		if (Body.RecentHitPeakS >= 0.0 && Body.ElapsedS - Body.RecentHitPeakS <= 1.0 && State == ESandboxBodyState::Falling)
		{
			FellNs = FMath::Max(FellNs, Body.RecentHitNs);
		}
	}
	else if (Body.IsUpright())
	{
		FellNs = 0.0;
		bDone = false;
	}
	// On, once it has lain writhe_after_s after a fall by writhe_from_ns or more, for writhe_s; not while something else has the body (a
	// pose from outside, a hold, a command to get up).
	const double LainS = State == ESandboxBodyState::Lying ? Body.ElapsedS - Body.States.EnteredS : -1.0;
	const bool bFree = !Body.IsPosedFromOutside() && Body.Sense.Holds.IsEmpty() && !Body.bHeldUp && !Body.bGetUpCommanded;
	// On its back only (life.lie_rest's reading), and over once it has rolled off it: rocked on, it rolled onto its side and front, and
	// its get-up then began from a roll with a jerk (C49) and the rest came 1 s later with 70 J gained (C17).
	bOnBack = State == ESandboxBodyState::Lying && SandboxBodyShared::IsOnBack(Body.TrunkForward().Z, bOnBack);
	if (WeightNow > 0.0 && !bOnBack)
	{
		bDone = true;
	}
	const bool bOn = Life.Writhe > 0.5 && !bDone && FellNs >= Life.WritheFromNs && LainS >= Life.WritheAfterS && LainS < Life.WritheAfterS + Life.WritheS && bFree && bOnBack;
	if (State == ESandboxBodyState::Lying && LainS >= Life.WritheAfterS + Life.WritheS)
	{
		bDone = true;
	}
	const double Was = WeightNow;
	WeightNow = State != ESandboxBodyState::Lying ? 0.0 : SandboxBodyShared::EaseShare(WeightNow, bOn ? 1.0 : 0.0, Life.WritheBlendS, StepS);
	if (WeightNow > 0.0 && Life.WrithePeriodS > 0.0)
	{
		Phase = FMath::Fmod(Phase + UE_DOUBLE_TWO_PI * StepS / Life.WrithePeriodS, UE_DOUBLE_TWO_PI);
	}
	else if (WeightNow <= 0.0)
	{
		Phase = 0.0;
	}
	if (Was <= 0.0 && WeightNow > 0.0)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the body writhes (felled by %.1f N*s)"), Body.ElapsedS, FellNs);
	}
	if ((Was > 0.0) != (WeightNow > 0.0) || (WeightNow > 0.0 && WeightNow != Was))
	{
		Body.PartBodyMuscles->PushTuningToControls();
	}
}

void FSandboxWrithe::BuildTurns(TArray<FSandboxPoseTurn>& OutTurns) const
{
	if (WeightNow <= 0.0)
	{
		return;
	}
	// To one side and back to the other: the pose by the half of the rocking it is in, its mirror by the other half.
	const double Side = FMath::Sin(Phase);
	const double Eased = FMath::SmoothStep(0.0, 1.0, WeightNow);
	Body.PoseRig.BuildTurns(Body.Tuning.Poses.Writhe, Eased * (0.5 + 0.5 * Side), OutTurns);
	TArray<FSandboxPoseTurn> Other;
	Body.PoseRig.BuildTurns(FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.Writhe), Eased * (0.5 - 0.5 * Side), Other);
	for (const FSandboxPoseTurn& Each : Other)
	{
		FSandboxPoseTurn* Same = OutTurns.FindByPredicate([&Each](const FSandboxPoseTurn& Turn) { return Turn.MeshBoneIndex == Each.MeshBoneIndex; });
		if (Same)
		{
			Same->Turn = (Same->Turn * Each.Turn).GetNormalized();
		}
		else
		{
			OutTurns.Add(Each);
		}
	}
}

void FSandboxWrithe::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// Its own muscles on the trunk and the legs, by its weight (the lying body's legs, 10 N*m/rad, do not lift a thigh).
	if (WeightNow <= 0.0 || Body.States.Now != ESandboxBodyState::Lying)
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	if (Group == ESandboxMuscleGroup::Legs)
	{
		Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Life.WritheLegsNmPerRad, WeightNow);
		Values.DampingS = FMath::Lerp(Values.DampingS, Life.WritheDampingS, WeightNow);
	}
	else if (Group == ESandboxMuscleGroup::Spine)
	{
		Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Life.WritheSpineNmPerRad, WeightNow);
		Values.DampingS = FMath::Lerp(Values.DampingS, Life.WritheDampingS, WeightNow);
	}
}
