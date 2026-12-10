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
	AtLast = Raised(Now, Amount);
	LastS = Body.ElapsedS;
	Now = AtLast;
	Body.BehaviourView.Fear = Now;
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
		Now = 0.0;
		Body.BehaviourView.Fear = Now;
		return;
	}
	Now = Left(AtLast, Body.ElapsedS - LastS, Limits.FearFadeS, Limits.Fear > 0.5);
	Body.BehaviourView.Fear = Now;
	// Its series for a subscriber only (AQ-13).
	if (Body.Telemetry.IsRead() && Body.BehaviourView.Fear > 0.0 && Body.ElapsedS >= SeriesNextS - KINDA_SMALL_NUMBER)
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
