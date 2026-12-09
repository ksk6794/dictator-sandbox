#include "SandboxStir.h"

#include "SandboxBodyController.h"
#include "SandboxBodyStates.h"
#include "SandboxTiming.h"

bool FSandboxStir::IsActive() const
{
	// Nothing at all while the switch is 0 and nothing of it is left on the pose.
	return Body.Tuning.Life.Stir > 0.5 || Show > 0.0;
}

double FSandboxStir::Now() const
{
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	if (Life.Stir <= 0.5 || LastS < 0.0 || Life.StirFadeS <= 0.0)
	{
		return 0.0;
	}
	return AtLast * FMath::Clamp(1.0 - (Body.ElapsedS - LastS) / Life.StirFadeS, 0.0, 1.0);
}

void FSandboxStir::Add(double Amount, bool bAtLeast)
{
	if (Body.Tuning.Life.Stir <= 0.5 || Amount <= 0.0)
	{
		return;
	}
	const double Left = Now();
	AtLast = bAtLeast ? FMath::Max(Left, FMath::Min(Amount, 1.0)) : FMath::Min(Left + Amount, 1.0);
	LastS = Body.ElapsedS;
	Body.BehaviourView.StirMax = FMath::Max(Body.BehaviourView.StirMax, AtLast);
}

void FSandboxStir::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStir);
	if (!IsActive())
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	// What a body that stands and whose pose is its own shows of the stir, eased: never in a step when a hit raises the stir, and
	// going as the body flinches, staggers or leaves its feet (in a stagger the breath's sway of the trunk moved the capture point and
	// with it the steps: of ten scenarios on an edge six changed their outcome; lying the body breathes by behaviour.breath, and a
	// get-up's pose is the clip's).
	const double Goal = Body.States.Now == ESandboxBodyState::Standing && !Body.IsPosedFromOutside() ? Now() : 0.0;
	const double Step = Life.StirInS > 0.0 ? DeltaTime / Life.StirInS : 1.0;
	Show += FMath::Clamp(Goal - Show, -Step, Step);
	Body.BehaviourView.StirShowMax = FMath::Max(Body.BehaviourView.StirShowMax, Show);
	if (Show <= 0.0)
	{
		// Gone: the next breath starts from a breath out.
		Show = 0.0;
		BreathPhase = 0.0;
		return;
	}
	const FSandboxBehaviourTuning& Breath = Body.Tuning.Behaviour;
	const double RatePerMin = Breath.BreathRestPerMin + (Breath.BreathEffortPerMin - Breath.BreathRestPerMin) * Show;
	BreathPhase = FMath::Fmod(BreathPhase + UE_DOUBLE_TWO_PI * RatePerMin / 60.0 * DeltaTime, UE_DOUBLE_TWO_PI);
}

void FSandboxStir::Entered(const FSandboxStateTransition& Transition)
{
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	if (Life.Stir <= 0.5)
	{
		return;
	}
	if (Transition.To == ESandboxBodyState::Stagger && Transition.From != ESandboxBodyState::Stagger)
	{
		Add(Life.StirStagger, false);
	}
	else if (Transition.To == ESandboxBodyState::Falling)
	{
		Add(Life.StirFall, true);
		// Where a blow came from before the fall is not where anyone is after it.
		bLook = false;
	}
	else if (Transition.To == ESandboxBodyState::Standing && Transition.From == ESandboxBodyState::GetUp)
	{
		Add(Life.StirGetUp, true);
	}
}

void FSandboxStir::FeelContact(double HitNs)
{
	// The same hit that raises fear stirs the body (a contact as large as makes a standing body flinch), counted once as its sum grows.
	if (Body.Tuning.Life.Stir > 0.5 && HitNs >= Body.Tuning.Thresholds.FlinchImpulseNs && HitNs > ContactNs)
	{
		Add((HitNs - ContactNs) * Body.Tuning.Life.StirPerNs, false);
		ContactNs = HitNs;
	}
}

void FSandboxStir::RememberBlow(const FVector& PointCm, bool bAtViewer)
{
	LookCm = PointCm;
	bLookAtViewer = bAtViewer;
	bLook = Body.Tuning.Life.Stir > 0.5;
	GlanceDueS = -1.0;
}

bool FSandboxStir::Glance(bool bGazeSteered, FVector& OutPointCm, bool& bOutAtViewer)
{
	if (!bLook)
	{
		return false;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	if (Life.Stir <= 0.5 || Now() < Life.StirGlanceFrom || !Body.IsUpright())
	{
		bLook = false;
		GlanceDueS = -1.0;
	}
	else if (GlanceDueS < 0.0)
	{
		GlanceDueS = Body.ElapsedS + Life.StirGlanceEveryS;
	}
	else if (Body.ElapsedS >= GlanceDueS && !bGazeSteered && !Body.IsPosedFromOutside() && Body.Tuning.Behaviour.LookAtBlow > 0.5)
	{
		OutPointCm = LookCm;
		bOutAtViewer = bLookAtViewer;
		GlanceDueS = -1.0;
		++Body.BehaviourView.StirGlances;
		return true;
	}
	return false;
}

void FSandboxStir::PoseAsks(TArray<FSandboxPoseAsk, TInlineAllocator<2>>& Out) const
{
	if (Show <= 0.0)
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	Out.Add(FSandboxPoseAsk{ &Body.Tuning.Poses.BreathStand, Life.StirBreath * Show * 0.5 * (1.0 - FMath::Cos(BreathPhase)) });
	Out.Add(FSandboxPoseAsk{ &Body.Tuning.Poses.Stoop, Life.StirStoop * Show });
}
