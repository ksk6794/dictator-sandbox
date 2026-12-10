#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.hurt_trunk) and decision 517 (life.hurt_trunk_lying): a hand laid on the struck place of the chest or a shoulder, of
 * a body that stands or, by 517, lies. A hit arms it where the controller feels it. Made always: the other holds read it, and its
 * switches decide inside, as before.
 */
class FSandboxHurtTrunk final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.hurt_trunk"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;

	/**
	 * AQ-14: the one try a hit gives up: no hand may go (bCan false), the blow is older than hurt_trunk_within_s, or a hand has hold of a
	 * lying body (it came to take hold, no blow to nurse).
	 */
	static bool TryLapses(bool bCan, double SinceHitS, double WithinS, bool bLying, bool bHeld) { return !bCan || SinceHitS > WithinS || (bLying && bHeld); }
	/** The hand goes now: in its state, past hurt_trunk_delay_s, and nothing else has the arms or the feet (bBusy). */
	static bool TryNow(bool bInState, double SinceHitS, double DelayS, bool bBusy) { return bInState && SinceHitS >= DelayS && !bBusy; }

	/** The hand out to the struck place (-1 none). */
	int32 Hand() const { return HandSide; }

private:
	/**
	 * The struck place a hand is to go to (none while the bone is None) and when it was struck; the place in the struck body's frame
	 * and the way out of it; the hand out to it (-1 none), until when, whether this hit has had its try, whether this contact's sum has
	 * crossed the threshold, and the draws made.
	 */
	FName StruckBone;
	double AtS = -1.0e9;
	FVector PlaceLocal = FVector::ZeroVector;
	FVector OutLocal = FVector::ZeroVector;
	int32 HandSide = -1;
	double UntilS = -1.0;
	bool bTried = true;
	bool bTold = false;
	/** Decision 517: whether the struck place above is a lying body's, and whether this contact's sum has crossed its line. */
	bool bStruckLying = false;
	bool bStruckLyingTold = false;
	int32 Draws = 0;
};
