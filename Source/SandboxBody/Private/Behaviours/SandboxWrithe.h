#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

struct FSandboxPoseTurn;

/**
 * The Morphix comparison (11 December 2026, life.writhe): a body felled by a hard blow does not lie still like a log at once. Lying,
 * it draws its knees up and curls, rocking slowly from one side to the other (poses.writhe and its mirror, in turn), for life.writhe_s,
 * with muscles of its own on the trunk and the legs (the lying body's own are too weak to lift a leg); then it eases out to the lying
 * body's own. Made while its switch is on; nothing of it while the body stands.
 */
class FSandboxWrithe final : public FSandboxBodyBehaviour
{
	SANDBOX_BODY_FRIENDS

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.writhe"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;

	/** How much of the writhe is on, 0 to 1. */
	double Weight() const { return WeightNow; }
	/** Its turns now (the pose to one side and its mirror, by the rocking's phase and the weight). */
	void BuildTurns(TArray<FSandboxPoseTurn>& OutTurns) const;

private:
	/** The largest blow felt while the body went down in this fall (N*s); 0 once it is upright again. */
	double FellNs = 0.0;
	double WeightNow = 0.0;
	/** The rocking's phase, radians, and its own clock's last tick. */
	double Phase = 0.0;
	double LastS = -1.0;
	/** Whether this lie has had its writhe already (it comes once a fall). */
	bool bDone = false;
	/** Whether it lies on its back (with the reading's own hysteresis). */
	bool bOnBack = false;
};
