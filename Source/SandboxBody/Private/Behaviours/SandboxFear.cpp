#include "SandboxFear.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::KeepLatest;

void FSandboxFear::Add(double Amount, bool bHit)
{
	// From what is left of it now, to at most 1; it falls from here over fear_fade_s (UpdateFear).
	Update();
	AtLast = Raised(Body.BehaviourView.Fear, Amount);
	LastS = Body.ElapsedS;
	Body.BehaviourView.Fear = AtLast;
	Body.BehaviourView.FearMax = FMath::Max(Body.BehaviourView.FearMax, AtLast);
	// Hits are counted by contact where they are felt (FeelFrame); a threat here.
	if (!bHit)
	{
		++Body.BehaviourView.FearThreats;
	}
}

void FSandboxFear::Update()
{
	SANDBOX_SCOPE(UpdateFear);
	// Read only of its own clock: the fear at its last rise, gone in a straight line over fear_fade_s from then.
	const FSandboxBehaviourTuning& Limits = Body.Tuning.Behaviour;
	if (LastS < 0.0)
	{
		Body.BehaviourView.Fear = 0.0;
		return;
	}
	Body.BehaviourView.Fear = Left(AtLast, Body.ElapsedS - LastS, Limits.FearFadeS, Limits.Fear > 0.5);
	if (Body.BehaviourView.Fear > 0.0 && Body.ElapsedS >= SeriesNextS - KINDA_SMALL_NUMBER)
	{
		KeepLatest(Body.BehaviourView.FearSeries, Body.Telemetry.LogLimit);
		Body.BehaviourView.FearSeries.Add(FVector2D(Body.ElapsedS, Body.BehaviourView.Fear));
		SeriesNextS = Body.ElapsedS + 0.25;
	}
}

double FSandboxFear::Left(double AtLast, double SinceS, double FadeS, bool bOn)
{
	const double Share = FadeS > 0.0 ? FMath::Clamp(1.0 - SinceS / FadeS, 0.0, 1.0) : (SinceS <= KINDA_SMALL_NUMBER ? 1.0 : 0.0);
	return bOn ? AtLast * Share : 0.0;
}
