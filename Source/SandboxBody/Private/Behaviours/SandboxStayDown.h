#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R10, step 5 (behaviour.stay_down, decision 41): an afraid body stays down while the player is near, turns a get-up under way back,
 * and waits getup.rest_s after the player went or its fear went down; and the protective pose it lies in then, or after a hit that
 * starts a cover (behaviour.protect), with its muscles, the cover's tiring (life.cover_tire) and its peeks (decision 435). Its tick
 * also measures the cover and watches a lowering (read only), and clears the marks of an attempt given up once the body rises or
 * stands, as before. Made always (the pose and its muscles are let go with the switches at 0).
 */
class FSandboxStayDown final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.stay_down"); }
	virtual bool IsActive() const override { return true; }
	virtual void Tick(double DeltaTime) override;

private:
	/** Whether a viewer is near (with near_margin_cm going out), whether the body wants to stay down, when that last stopped, since when a get-up under way has had it. */
	bool bNear = false;
	bool bWants = false;
	double ReleasedS = -1.0;
	double NearSinceS = -1.0;
};
