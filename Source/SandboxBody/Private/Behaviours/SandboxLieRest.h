#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.lie_rest): a body that has lain on its back for a while, free of covers, holds, hands offered and palms, settles into
 * the rest pose (or its mirror image, by a draw), with muscles of its own while its limbs are brought there; a get-up rises from that
 * pose. Made always, not only while its switch is on: how long the body has lain free is counted with the switch at 0 too, and a
 * switch turned on in a run reads it (made then, it would count from then).
 */
class FSandboxLieRest final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.lie_rest"); }
	virtual bool IsActive() const override { return true; }
	virtual void Tick(double DeltaTime) override;
	/** The settle's own muscles of the legs and arms while the body lies, less by a cover's share. */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;

	/** The body lies (or rises) in the rest pose, and whether as its mirror image. */
	bool IsPoseOn() const { return bPose; }
	bool IsMirrored() const { return bMirror; }
	/** The share of the settle's own muscles, 0 to 1. */
	double Share() const { return MuscleShare; }

	/** AQ-14: what the lie rest does this tick. */
	enum class EStep : uint8
	{
		None,
		/** On its back, free for lie_rest_after_s: it settles into the rest pose. */
		Settle,
		/** Lying in it, no longer free or rolled off its back: the pose let go. */
		LetGo,
		/** Up again (not getting up): the pose forgotten. */
		LetGoUp,
	};
	/**
	 * The decision as arithmetic, on what the tick measured: the switch, lying, free of covers, holds, hands and palms, in the pose
	 * already, how long free against lie_rest_after_s, how far the trunk's front points up (its z), getting up.
	 */
	static EStep Decide(bool bOn, bool bLying, bool bFree, bool bInPose, double FreeForS, double AfterS, double FrontZ, bool bGettingUp);

private:
	bool bPose = false;
	bool bMirror = false;
	/** Since when it lies in the rest pose. */
	double SinceS = -1.0;
	double MuscleShare = 0.0;
	int32 Draws = 0;
	/** Since when nothing has held the body from settling (no cover, no hold, no hand offered, no palm); -1 while something does. */
	double FreeSinceS = -1.0;
};
