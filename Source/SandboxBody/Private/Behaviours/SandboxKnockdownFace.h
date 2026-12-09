#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * L3, C44 (behaviour.knockdown_face): the face held by both palms on the floor after a knockdown by the head; and FR-62 (decision 141,
 * behaviour.fall_hurt): the same, or one palm on the place that struck, after the head met the world fast in a fall. A knockdown arms
 * it where the controller feels the blow, the head's meeting with the world where the controller senses it. Made always: the get-up,
 * the covers and the palms read it, and its switches decide where it is armed, as before.
 */
class FSandboxKnockdownFace final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.knockdown_face"); }
	virtual bool IsActive() const override { return bPending || bOn; }
	virtual void Tick(double DeltaTime) override;

	/** Waiting for the body to lie, and holding. */
	bool IsPending() const { return bPending; }
	bool IsOn() const { return bOn; }

private:
	/** Waiting for the body to lie (since when). */
	bool bPending = false;
	double PendingS = -1.0;
	/**
	 * FR-62: the hold was armed by the head meeting the world in a fall, not by a blow; the way the world pushed on the head then, in
	 * the head's own frame; and a fall's hold spent (laid or given up) until the body stands again, so that a bounce of the head does
	 * not arm it anew.
	 */
	bool bByFall = false;
	FVector PushLocal = FVector::ZeroVector;
	bool bHurtSpent = false;
	/** Whether the world pushed on the head in the last tick, and the head's velocity then (cm/s). */
	bool bHeadOnWorld = false;
	FVector HeadWasCmS = FVector::ZeroVector;
	/** The hold that runs: when it began, the nearest a palm has come to the face in it (cm) and when it last came nearer. */
	double BeganS = -1.0;
	double NearestGapCm = -1.0;
	double NearerS = -1.0;
	/** Holding (until when), and which hands it laid. */
	bool bOn = false;
	bool bPalm[2] = { false, false };
	double UntilS = -1.0;
	/** The head's own ways (its face's, its left's and its top's, in the head's bone space, worked out once from the reference pose). */
	bool bWaysSet = false;
	FVector FaceLocal = FVector::ZeroVector;
	FVector LeftLocal = FVector::ZeroVector;
	FVector TopLocal = FVector::ZeroVector;
};
