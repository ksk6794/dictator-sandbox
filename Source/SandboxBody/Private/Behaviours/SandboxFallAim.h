#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * The fall with an aim (fall.aim, at 0 in the files and to go at the next change of the fall's code, decision 451): the way the body
 * goes down, followed every tick, and the hands sent to the floor along it. Made always: the arms' claims, the tone and the fall's run
 * read whether it aims.
 */
class FSandboxFallAim final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("fall.aim"); }
	virtual bool IsActive() const override { return bFallAiming; }
	virtual void Tick(double DeltaTime) override {}

	bool IsAiming() const { return bFallAiming; }

	/** AQ-14 (fall.aim): the reach wanted while falling, not held up, before the trunk touches, and not backward unless fall.reach_back. */
	static bool Wants(bool bOn, bool bFalling, bool bHeldUp, double TrunkTouchedS, bool bBalanceValid, bool bReachBack, bool bFallsBack)
	{
		return bOn && bFalling && !bHeldUp && TrunkTouchedS < 0.0 && bBalanceValid && (bReachBack || !bFallsBack);
	}
	/** The way the body goes down over the floor: its tilt (0.5 per m/s) and its velocity; false for none. */
	static bool WayOf(const FVector& Up, const FVector& VelocityCmS, FVector2D& OutWay)
	{
		constexpr double LeanPerMps = 0.5;
		OutWay = FVector2D(Up.X, Up.Y) / LeanPerMps + FVector2D(VelocityCmS.X, VelocityCmS.Y) * 0.01;
		return OutWay.Normalize();
	}

private:
	void Update(double DeltaTime);
	void Stop();

	/** Whether the hands are sent along the way the body goes down, that way now and the floor's height. */
	bool bFallAiming = false;
	FVector2D FallWayNow = FVector2D::ZeroVector;
	double FallFloorZ = 0.0;
};
