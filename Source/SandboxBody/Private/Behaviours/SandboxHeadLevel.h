#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.head_level): on its feet, the neck turned against the chest's tilt, so that the head stays level while the trunk
 * leans; eased in and out (life.head_level_in_s, out_s), the world's up followed with the reflex's lag. Made while its switch is over 0.
 */
class FSandboxHeadLevel final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.head_level"); }
	/** Nothing at all while the switch is 0 and nothing of it is left on the neck. */
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	/**
	 * AQ-14 (life.head_level): the head kept level on a body on its feet, its pose its own, with a chest and a neck to read, no guard up and
	 * no wall or push holding it.
	 */
	static bool Levels(double Switch, bool bFeet, bool bPosedFromOutside, bool bChest, bool bNeck, bool bGuard, bool bPushedOrHeld)
	{
		return Switch > 0.0 && bFeet && !bPosedFromOutside && bChest && bNeck && !bGuard && !bPushedOrHeld;
	}
	/** Over how long it comes and goes: in, or out as slowly while still on its feet; at once (head_level_out_s) only off them. */
	static double EaseS(bool bOn, bool bFeet, double InS, double OutS) { return bOn || bFeet ? InS : OutS; }

	/**
	 * The turn it asks of the neck now, in the component's frame of the reference pose (an axis and an angle up to
	 * life.head_level_max_deg); false when it asks none.
	 */
	bool NeckAsk(FVector& OutAxis, double& OutAngle) const;

private:
	/** How much of the levelling is on (0 to 1, eased). */
	double Share = 0.0;
	/** Where the world's up is as the chest sees it, in the component's frame of the reference pose (valid once read). */
	FVector Up = FVector::UpVector;
	bool bRead = false;
};
