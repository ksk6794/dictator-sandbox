#include "SandboxLieRest.h"

#include "SandboxBodyController.h"
#include "SandboxCover.h"
#include "SandboxOffer.h"
#include "SandboxFaceHold.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"

void FSandboxLieRest::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateLieRest);
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const double ElapsedS = Body.ElapsedS;
	const bool bLying = Body.States.Now == ESandboxBodyState::Lying;
	// (The independent reading: also no palm on the body or being let go, the knockdown's on the face among them, whose arms the
	// settle's muscles would weaken; no command to get up; no pose from outside.)
	const bool bFree = !Body.Cover->IsPosed() && Body.Cover->Share() <= 0.0 && !Body.bHeldUp && Body.Sense.Holds.IsEmpty() && !Body.Offer->State().bActive &&
		!Body.PalmRun[0].bOn && !Body.PalmRun[1].bOn && !Body.PalmRun[0].bLetting && !Body.PalmRun[1].bLetting && Body.FaceHold->Hand() < 0 &&
		!Body.bGetUpCommanded && !Body.IsPosedFromOutside();
	// Free of them for lie_rest_after_s: a body whose cover was just let go gets up first, if it may.
	FreeSinceS = !bLying || !bFree ? -1.0 : FreeSinceS < 0.0 ? ElapsedS : FreeSinceS;
	const EStep Now = Decide(Life.LieRest > 0.5, bLying, bFree, bPose, ElapsedS - FreeSinceS, Life.LieRestAfterS, Body.TrunkForward().Z,
		Body.States.Now == ESandboxBodyState::GetUp);
	if (Now == EStep::Settle)
	{
		bMirror = Body.IdleDraw(FSandboxChance::EPurpose::LieRest, Draws) >= 0.5;
		bPose = true;
		SinceS = ElapsedS;
		++Body.BehaviourView.LieRests;
		Body.BehaviourView.LieRestWay = TEXT("back");
		Body.BehaviourView.bLieRestMirrored = bMirror;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the lying body settles%s"), ElapsedS, bMirror ? TEXT(" (mirrored)") : TEXT(""));
		Body.ApplyPose(Life.LieRestBlendS);
	}
	else if (Now == EStep::LetGo)
	{
		// A cover, a hold, a hand offered: each has its own pose; the fall's is under them again. And a body rolled off its back.
		bPose = false;
		if (!Body.Cover->IsPosed())
		{
			Body.ApplyPose(Life.LieRestBlendS);
		}
	}
	else if (Now == EStep::LetGoUp)
	{
		bPose = false;
	}
	// Its muscles: up while the limbs are brought there and for lie_rest_hold_s, then the lying body's own again. Only while it lies.
	const double Goal = bPose && bLying && ElapsedS - SinceS < Life.LieRestBlendS + Life.LieRestHoldS ? 1.0 : 0.0;
	if (!bLying)
	{
		MuscleShare = 0.0;
	}
	else if (MuscleShare != Goal)
	{
		const double Step = Life.LieRestBlendS > 0.0 ? DeltaTime / Life.LieRestBlendS : 1.0;
		MuscleShare = Goal > MuscleShare ? FMath::Min(MuscleShare + Step, 1.0) : FMath::Max(MuscleShare - Step, 0.0);
		Body.PushTuningToControls();
	}
	Body.BehaviourView.bLieSettlingNow = MuscleShare > 0.0;
}

void FSandboxLieRest::ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const
{
	// Audit 10 (life.lie_rest): a lying body that settles brings its legs and arms to the rest pose with muscles of its own, in by its share.
	const double LieRestShare = Share();
	if (LieRestShare > 0.0 && Body.States.Now == ESandboxBodyState::Lying && (Group == ESandboxMuscleGroup::Legs || Group == ESandboxMuscleGroup::Arms))
	{
		// (Less by a cover's share: a cover begun while the settle's share goes has its own muscles.)
		const double Settle = LieRestShare * (1.0 - FMath::Clamp(Body.Cover->Share(), 0.0, 1.0));
		const double Wanted = Group == ESandboxMuscleGroup::Legs ? Body.Tuning.Life.LieRestLegsNmPerRad : Body.Tuning.Life.LieRestArmsNmPerRad;
		Values.StiffnessNmPerRad = FMath::Lerp(Values.StiffnessNmPerRad, Wanted, Settle);
		Values.DampingS = FMath::Lerp(Values.DampingS, Body.Tuning.Life.LieRestDampingS, Settle);
	}
}

FSandboxLieRest::EStep FSandboxLieRest::Decide(bool bOn, bool bLying, bool bFree, bool bInPose, double FreeForS, double AfterS, double FrontZ, bool bGettingUp)
{
	// Fixed: on its back is the trunk's front within about 37 degrees of straight up (by where it points, not by the way it fell: a
	// body rolls); a settled body turned past about 17 degrees above level is no longer on it.
	constexpr double FlatZ = 0.6;
	constexpr double TurnedZ = 0.3;
	if (bOn && bLying && bFree && !bInPose && FreeForS >= AfterS)
	{
		return FrontZ >= FlatZ ? EStep::Settle : EStep::None;
	}
	if (bInPose && bLying && (!bFree || FrontZ < TurnedZ))
	{
		return EStep::LetGo;
	}
	if (bInPose && !bLying && !bGettingUp)
	{
		return EStep::LetGoUp;
	}
	return EStep::None;
}
