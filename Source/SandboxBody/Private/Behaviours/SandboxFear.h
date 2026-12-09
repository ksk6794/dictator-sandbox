#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R10, step 4 (behaviour.fear): fear, raised by hits where the controller feels them and by threats it sees, and falling to 0 over
 * fear_fade_s. Made always: its clock runs whenever there is fear left, as before, and IsAfraid reads it through BehaviourView.Fear.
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

private:
	/**
	 * Fear as it was at its last rise and when that was (it falls to 0 over fear_fade_s from then); the largest hit of the contact under
	 * way already counted, so that a contact is counted once by its whole hit; when its series is next written.
	 */
	double AtLast = 0.0;
	double LastS = -1.0;
	double ContactNs = 0.0;
	double SeriesNextS = 0.0;
};
