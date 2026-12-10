#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.stir): a body that was struck, staggered, fell or got up a moment ago is stirred, and the stir fades over
 * life.stir_fade_s. An upright body whose pose is its own shows it, eased: it breathes with its chest and shoulders and stands a
 * little bent; and while stirred it glances now and then toward where the last blow came from. AQ-11's first behaviour.
 */
class FSandboxStir final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.stir"); }
	virtual bool IsActive() const override;
	/** The shown stir eased toward what is left of it, and its breath. */
	virtual void Tick(double DeltaTime) override;
	/** A stagger, a fall and a get-up that ends standing stir the body. */
	virtual void Entered(const FSandboxStateTransition& Transition) override;

	/** The stir left now: at its last rise, gone in a straight line over stir_fade_s from then (read only of its own clock). */
	double Now() const;
	/** Added to what is left of it (a hit, a stagger), or raised to at least this much (a fall, a get-up). */
	void Add(double Amount, bool bAtLeast);

	/** AQ-14: the stir left of AtLast SinceS after its last rise, gone in a straight line over FadeS (above 0). */
	static double Left(double AtLast, double SinceS, double FadeS) { return AtLast * FMath::Clamp(1.0 - SinceS / FadeS, 0.0, 1.0); }
	/** A rise: to at least Amount (within 1), or by Amount from what is left (to at most 1). */
	static double Raised(double Left, double Amount, bool bAtLeast) { return bAtLeast ? FMath::Max(Left, FMath::Min(Amount, 1.0)) : FMath::Min(Left + Amount, 1.0); }
	/** Breaths a minute as much of the stir shows: from the rest's rate to the effort's. */
	static double BreathPerMin(double RestPerMin, double EffortPerMin, double Show) { return RestPerMin + (EffortPerMin - RestPerMin) * Show; }

	/** A new contact: what it has counted of the contact felt begins again. */
	void NewContact() { ContactNs = 0.0; }
	/** The contact's hit so far: what it adds over what was counted stirs the body, once it is a hit. */
	void FeelContact(double HitNs);
	/** Where a blow looked at came from, for the glances back. */
	void RememberBlow(const FVector& PointCm, bool bAtViewer);
	/** Whether glances back at the last blow are on (the idle look waits for them). */
	bool IsLooking() const { return bLook; }
	/**
	 * The glance back, with the look at a blow free (none due): true when one is to begin now, with where it looks. The stirred body's
	 * glances end as the stir falls under stir_glance_from or the body leaves its feet.
	 */
	bool Glance(bool bGazeSteered, FVector& OutPointCm, bool& bOutAtViewer);

	/** What it lays over an upright body's pose: the standing breath and the stoop, by the stir shown (nothing while none is). */
	void PoseAsks(TArray<FSandboxPoseAsk, TInlineAllocator<2>>& Out) const;

private:
	/** The stir at its last rise and when that was; what of the contact felt now it has counted. */
	double AtLast = 0.0;
	double LastS = -1.0;
	double ContactNs = 0.0;
	/** How much of the stir an upright body shows now (0 to 1, eased), and where in its breath that body is (radians). */
	double Show = 0.0;
	double BreathPhase = 0.0;
	/** When the next glance back at the last blow is due, where that blow came from, and whether the glances are on. */
	double GlanceDueS = -1.0;
	FVector LookCm = FVector::ZeroVector;
	bool bLookAtViewer = false;
	bool bLook = false;
};
