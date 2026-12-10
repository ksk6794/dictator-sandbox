#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R5, C38 (behaviour.belly_hold; FR-54): both hands on the struck belly or groin while doubled over, by the palms with L3
 * (behaviour.palm_hold). A blow that doubles the body over arms it where the controller feels it. Made always: every user of the arms
 * reads whether it is on, and its switch decides where it is armed, as before.
 */
class FSandboxBellyHold final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.belly_hold"); }
	virtual bool IsActive() const override { return bOn; }
	virtual void Tick(double DeltaTime) override;
	/**
	 * AQ-14 (behaviour.belly_hold): the hold of a struck belly while the body is doubled over: upright and not getting up, its pose its own,
	 * no guard up and no hand on the face.
	 */
	static bool Holds(bool bOn, bool bUpright, bool bGettingUp, bool bPosedFromOutside, bool bGuard, bool bFaceHeld, bool bDoubled)
	{
		return bOn && bUpright && !bGettingUp && !bPosedFromOutside && !bGuard && !bFaceHeld && bDoubled;
	}

	/** The hold is on (armed by a doubling over, until it lets go). */
	bool IsOn() const { return bOn; }
	/** Its palms are on the place. */
	bool IsPlaced() const { return bPlaced; }

private:
	/** Whether on and placed. */
	bool bOn = false;
	bool bPlaced = false;
	/** The struck body, the place on it and the way the blow came from (both in its frame, so that they turn with it). */
	FName StruckBone;
	FVector PlaceLocal = FVector::ZeroVector;
	FVector AwayLocal = FVector::ZeroVector;
	/** When the hands go. */
	double FromS = -1.0;
	/** Whether the left hand takes the second point (chosen once, as the hands are placed), and where each was last. */
	bool bSwap = false;
	FVector PointCm[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
