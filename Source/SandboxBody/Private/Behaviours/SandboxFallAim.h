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

private:
	void Update(double DeltaTime);
	void Stop();

	/** Whether the hands are sent along the way the body goes down, that way now and the floor's height. */
	bool bFallAiming = false;
	FVector2D FallWayNow = FVector2D::ZeroVector;
	double FallFloorZ = 0.0;
};
