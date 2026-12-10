#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyShared.h"
#include "SandboxGazeClaims.h"

/**
 * life.supine_arms (decisions 486 and 493): a body that lies on its back lets its arms down at once, the rest pose's arms over the
 * fall's, with muscles of their own while they come down; kept through a get-up begun from it. Not while another use has the arms
 * (a cover, a palm, an offered hand); with life.supine_arms_yield, such a use takes them at once. Made while its switch is on.
 */
class FSandboxSupineArms final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.supine_arms"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	/**
	 * AQ-14: the arms let down: lying on its back (kept so once down) with no other use of the arms, or getting up from a body whose arms
	 * were down.
	 */
	static bool ArmsDown(bool bOn, bool bLying, bool bGettingUp, bool bArmsFree, double FrontZ, bool bWasDown)
	{
		return bOn && ((bLying && bArmsFree && SandboxBodyShared::IsOnBack(FrontZ, bWasDown)) || (bGettingUp && bWasDown));
	}
	/** The let-down arms' own muscles while the body lies, less by a cover's share. */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;

	/** The arms are let down (the pose's arms are the rest pose's). */
	bool IsDown() const { return bDown; }
	/** The share of the arms' own muscles, 0 to 1. */
	double Share() const { return MuscleShare; }

private:
	bool bDown = false;
	/** Since when the arms are let down. */
	double SinceS = -1.0;
	double MuscleShare = 0.0;
	/** Another use (a cover, a palm, an offered hand) has the arms of a body that lies. */
	bool bTaken = false;
};

/**
 * Decision 449 (life.prone_legs): a body come down on its front, falling or lying, lets its fall's hips and knees down at once, so that
 * the shins lie; kept a little further off its front once let down. Made while its switch is on.
 */
class FSandboxProneLegs final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.prone_legs"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	/**
	 * AQ-14 (life.prone_legs): the legs let down on its front (FSandboxLooks::IsProne, kept once down): lying, or with the switch at 1 also
	 * falling (2: only once it lies).
	 */
	static bool LegsDown(double Switch, bool bFalling, bool bLying, double FrontZ, bool bWasDown)
	{
		return Switch > 0.5 && ((bFalling && Switch < 1.5) || bLying) && FSandboxLooks::IsProne(FrontZ, bWasDown);
	}

	/** The legs are let down. */
	bool IsDown() const { return bDown; }

private:
	bool bDown = false;
};
