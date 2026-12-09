#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

struct FSandboxPoseTurn;

/**
 * Audit 10 (life.arm_pull): a standing body pulls an arm a hand holds in, now and then, against a hand that holds and not one that
 * pulls; its turns are laid over the pose's. Made always (its switch decides inside, and an arm being let hang again goes on with the
 * switch at 0, as before).
 */
class FSandboxArmPull final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.arm_pull"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	/** The turns of the arms that pull, over the pose's. */
	void AddTurns(TArray<FSandboxPoseTurn>& Turns) const;

private:
	/**
	 * For each arm (left, right), since when a hand has held it (-1: none does), when the next pull begins, until when the pull under
	 * way lasts (-1: none), the share of the pose now, 0 to 1; and the draws made.
	 */
	double SinceS[2] = { -1.0, -1.0 };
	double NextS[2] = { 0.0, 0.0 };
	double UntilS[2] = { -1.0, -1.0 };
	double Share[2] = { 0.0, 0.0 };
	int32 Draws = 0;
};
