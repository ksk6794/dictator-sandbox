#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.hurt_leg): the hand of a kicked thigh's side laid on the struck place, and the trunk bent toward it. A hit arms it
 * where the controller feels it. Made always: the idle life and the other holds read it, and its switch decides inside, as before.
 */
class FSandboxHurtLeg final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.hurt_leg"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;

	/** The leg a hit hurt (-1 none), and the hand out to it (-1 none). */
	int32 Leg() const { return LegSide; }
	int32 Hand() const { return HandSide; }
	/** When the hit hurt it. */
	double StruckAtS() const { return AtS; }

private:
	/**
	 * The leg a hit hurt (-1 none) and when; the struck body, the place in its frame and the way out of it (against the blow); the
	 * hand out to it (-1 none), until when, and whether this hit has had its try.
	 */
	int32 LegSide = -1;
	double AtS = -1.0e9;
	FName StruckBone;
	FVector PlaceLocal = FVector::ZeroVector;
	FVector OutLocal = FVector::ZeroVector;
	int32 HandSide = -1;
	double UntilS = -1.0;
	bool bTried = false;
	/** Fixed: the palm's middle beyond the wrist, cm, and how far up the thigh, toward the hip, the hand's place may be taken (a share of the way from the bruise). */
	static constexpr double PalmMiddleCm = 6.0;
	static constexpr double UpMost = 0.7;
	/** Fixed: a hand whose place has been out of a straight arm's reach for this long is taken off (it would hover). s. */
	static constexpr double FarMostS = 0.3;
	/** How far up the thigh from the bruise, toward the hip, the hand's place has been taken (a share of that way), and for how long it has been out of the arm's reach. */
	double UpShare = 0.0;
	double FarS = 0.0;
	/** How much of the trunk's bend to a hurt thigh is on, 0 to 1 (life.hurt_leg_bend_in_s, _out_s). */
	double BendShare = 0.0;
	/** The side the trunk is bent to (the hand's; kept while the bend goes out). */
	int32 BendSide = 0;
	/** Whether this contact's sum has crossed life.hurt_leg_from_ns already (as bLookContactTold for the look). */
	bool bTold = false;
};
