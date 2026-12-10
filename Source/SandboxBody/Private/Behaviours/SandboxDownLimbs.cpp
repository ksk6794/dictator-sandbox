#include "SandboxDownLimbs.h"

#include "SandboxBodyController.h"
#include "SandboxCover.h"
#include "SandboxOffer.h"
#include "SandboxKnockdownFace.h"
#include "SandboxFaceHold.h"
#include "SandboxTiming.h"

bool FSandboxSupineArms::IsActive() const
{
	return Body.Tuning.Life.SupineArms > 0.5 || bDown || MuscleShare > 0.0;
}

void FSandboxSupineArms::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateSupineArms);
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const ESandboxBodyState State = Body.States.Now;
	const double ElapsedS = Body.ElapsedS;
	if (Life.SupineArms > 0.5 || bDown)
	{
		// Fixed, as life.lie_rest reads it: on its back within about 37 degrees of straight up; off it under about 17 degrees.
		constexpr double FlatZ = 0.6;
		constexpr double TurnedZ = 0.3;
		const double FrontZ = Body.TrunkForward().Z;
		// Decision 486: and while no other use has the arms, as life.lie_rest waits (a cover, a palm on the body or being let go, the
		// knockdown's on the face among them and one still to come, a hand offered): each has its own pose, and the fall's is under it as before.
		const bool bArmsFree = !Body.Cover->IsPosed() && Body.Cover->Share() <= 0.0 && !Body.Offer->State().bActive && !Body.PalmRun[0].bOn && !Body.PalmRun[1].bOn &&
			!Body.PalmRun[0].bLetting && !Body.PalmRun[1].bLetting && Body.FaceHold->Hand() < 0 && !Body.KnockdownFace->IsPending();
		bTaken = !bArmsFree;
		const bool bOn = Life.SupineArms > 0.5 &&
			((State == ESandboxBodyState::Lying && bArmsFree && FrontZ >= (bDown ? TurnedZ : FlatZ)) ||
				(State == ESandboxBodyState::GetUp && bDown));
		if (bOn != bDown)
		{
			bDown = bOn;
			SinceS = bOn && State == ESandboxBodyState::Lying ? ElapsedS : SinceS;
			// Eased in, and out for a body that turned off its back; a body that fell again takes its fall's pose as a fall does; one
			// that stands has its stance already (the arms are only for a body that is down).
			if ((State == ESandboxBodyState::Lying || State == ESandboxBodyState::GetUp) && !Body.Cover->IsPosed())
			{
				Body.PoseBlendOverrideS = Life.LieRestBlendS;
				Body.ApplyPose();
				Body.PoseBlendOverrideS = -1.0;
			}
			else if (State == ESandboxBodyState::Falling)
			{
				Body.ApplyPose();
			}
		}
	}
	// Decision 486: the arms let down by muscles of their own while the body lies, in by their share, then the lying body's own again.
	if (bDown || MuscleShare > 0.0)
	{
		const double Goal = bDown && State == ESandboxBodyState::Lying && SinceS >= 0.0 &&
			ElapsedS - SinceS < Life.LieRestBlendS + Life.SupineArmsHoldS ? 1.0 : 0.0;
		const double Step = Life.LieRestBlendS > 0.0 ? DeltaTime / Life.LieRestBlendS : 1.0;
		// (Decision 493, life.supine_arms_yield: taken by a cover, a palm or an offered hand, at once.)
		const bool bYield = Life.SupineArmsYield > 0.5 && bTaken;
		const double Share = State != ESandboxBodyState::Lying || bYield ? 0.0
			: Goal > MuscleShare ? FMath::Min(MuscleShare + Step, 1.0) : FMath::Max(MuscleShare - Step, 0.0);
		if (Share != MuscleShare)
		{
			MuscleShare = Share;
			Body.PushTuningToControls();
		}
	}
	Body.BehaviourView.bArmsSettlingNow = MuscleShare > 0.0;
}

bool FSandboxProneLegs::IsActive() const
{
	return Body.Tuning.Life.ProneLegs > 0.5 || bDown;
}

void FSandboxProneLegs::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateProneLegs);
	if (!IsActive())
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const ESandboxBodyState State = Body.States.Now;
	// Fixed: on its front, the trunk's front within about 37 degrees of straight down (as life.prone_turn): in a fall, landed;
	// once let down, kept to about 27 degrees further, so that a body on the edge does not change its legs by turns (the review).
	constexpr double ProneZ = -0.6;
	constexpr double ProneKeepZ = -0.45;
	// 2: only once the body lies, not in its fall's last moments. Switched off live: the fall's legs again.
	const bool bNowDown = Life.ProneLegs > 0.5 &&
		((State == ESandboxBodyState::Falling && Life.ProneLegs < 1.5) || State == ESandboxBodyState::Lying) &&
		Body.TrunkForward().Z <= (bDown ? ProneKeepZ : ProneZ);
	if (bNowDown != bDown)
	{
		bDown = bNowDown;
		// Decision 482 (behaviour.cover_prone_legs): a body that covers itself changes its cover's legs with this too, and they come
		// over the cover's own blend, as the cover does (a fresh reader of 8 December: over the fall's 0.15 s the thighs' targets went
		// 40 degrees and the knees' 55 in that time).
		const bool bCoverLegs = Body.Cover->IsPosed() && Body.Tuning.Behaviour.CoverProneLegs > 0.0;
		if (bCoverLegs)
		{
			Body.PoseBlendOverrideS = Body.Tuning.Behaviour.ProtectBlendS;
		}
		Body.ApplyPose();
		if (bCoverLegs)
		{
			Body.PoseBlendOverrideS = -1.0;
		}
	}
}

void FSandboxSupineArms::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// Decision 486 (life.supine_arms_*): the arms of a body on its back let down by muscles of their own, in by their share.
	const double SupineArmsShare = Share();
	if (SupineArmsShare > 0.0 && Body.States.Now == ESandboxBodyState::Lying && Group == ESandboxMuscleGroup::Arms)
	{
		const double Settle = SupineArmsShare * (1.0 - FMath::Clamp(Body.Cover->Share(), 0.0, 1.0));
		Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Body.Tuning.Life.SupineArmsNmPerRad, Settle);
		Values.DampingS = FMath::Lerp(Values.DampingS, Body.Tuning.Life.SupineArmsDampingS, Settle);
	}
}
