#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R10, step 4 (behaviour.fear): fear, raised by hits where the controller feels them and by threats it sees, and falling to 0 over
 * fear_fade_s. Made always: its clock runs whenever there is fear left, as before, and IsAfraid reads it through Level (AQ-13; BehaviourView.Fear
 * is its copy for whoever measures).
 */
class FSandboxFear final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.fear"); }
	virtual bool IsActive() const override { return LastS >= 0.0; }
	virtual void Tick(double DeltaTime) override { Update(); }

	/** Fear raised by an amount, from what is left of it now, to at most 1; a hit, or a threat (counted here). */
	void Add(double Amount, bool bHit);
	/** Read only of its own clock: the fear at its last rise, gone in a straight line over fear_fade_s from then. */
	void Update();
	/** The fear now, 0 to 1, as Add or Update last worked it out. */
	double Level() const { return Now; }

	/** AQ-14, the decision as arithmetic: a rise of fear, from what is left of it now by Amount, to at most 1. */
	static double Raised(double Now, double Amount) { return FMath::Min(Now + Amount, 1.0); }
	/**
	 * The fear left of AtLast, SinceS after its last rise: gone in a straight line over FadeS (with FadeS 0, all of it in the tick of
	 * the rise and none after); none with its switch off.
	 */
	static double Left(double AtLast, double SinceS, double FadeS, bool bOn);

private:
	/**
	 * Fear as it was at its last rise and when that was (it falls to 0 over fear_fade_s from then); the largest hit of the contact under
	 * way already counted, so that a contact is counted once by its whole hit; when its series is next written.
	 */
	double AtLast = 0.0;
	double LastS = -1.0;
	/** The fear now (Level). */
	double Now = 0.0;
	double ContactNs = 0.0;
	double SeriesNextS = 0.0;
};
