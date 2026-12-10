#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * The drag under way and the struggle in it: whether there is one, whether the body struggles, its record in BehaviourView.Struggles,
 * when the next attempt begins, until when this one lasts, its vigour, how long nothing has held it.
 */
struct FSandboxStruggleRun
{
	bool bActive = false;
	bool bStruggles = false;
	bool bAttempting = false;
	int32 Record = INDEX_NONE;
	double NextAttemptS = -1.0;
	double AttemptUntilS = -1.0;
	double Vigour = 0.0;
	double NoHoldS = 0.0;
	/** The way the hands pull it over the floor, a unit vector (zero until they pull with struggle_from_n). */
	FVector DragWay = FVector::ZeroVector;
};

/**
 * R10, step 7 (behaviour.struggle): a lying body that two hands drag over the floor struggles, by chance, its four limbs pulled in by
 * attempts. Made always (a struggle under way ends with the switch at 0, as before); the other holds read it, and the offered hand takes
 * an arm from it (StopReleasing).
 */
class FSandboxStruggle final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("behaviour.struggle"); }
	virtual bool IsActive() const override;
	/** A limb pulled in by muscles of the struggle's, in by its share (the attempt's vigour), its cap up with it. */
	virtual void ShapeMuscle(ESandboxMuscleGroup Group, FName ChildBone, FSandboxMuscleTuning& Values) const override;
	/** Dragged, it struggles by chance. */
	virtual void Tick(double DeltaTime) override;

	/** AQ-14: a lying body pulled by two holds or more with struggle_from_n in all (one hand does not drag a lying body: decisions 18 and 44). */
	static bool PullsLying(bool bLying, int32 Holds, double PullN, double FromN) { return bLying && Holds >= 2 && PullN >= FromN; }
	/** Dragged once so pulled for perception.react_s, while it lies and the switch is on. */
	static bool IsDraggedLying(bool bOn, bool bLying, double PulledS, double ReactS) { return bOn && bLying && PulledS >= ReactS - KINDA_SMALL_NUMBER; }

	const FSandboxStruggleRun& State() const { return Run; }
	/** Whether the struggle has placed this limb (left and right arm, left and right leg). */
	bool IsPlaced(int32 Limb) const { return bPlaced[Limb]; }
	/** The offered hand takes this limb: it is no longer let go by the struggle. */
	void StopReleasing(int32 Limb) { bReleasing[Limb] = false; }

private:
	/** A limb (left and right arm, left and right leg) placed at a point (weight 1) or let go (weight 0); a new pole or the one kept. */
	void PlaceLimb(int32 Limb, const FVector& Point, double Weight, bool bNewPole);

	FSandboxStruggleRun Run;
	/** How long, without a break, two hands or more have pulled the lying body with struggle_from_n or more in all (a drag begins after perception.react_s of it). */
	double PulledS = 0.0;
	/**
	 * The four limbs a struggle pulls in (left and right arm, left and right leg): placed, their pole and last target, let go and carried
	 * with the chest or the pelvis until their weight has gone, and each one's share of the struggle's muscles.
	 */
	bool bPlaced[4] = { false, false, false, false };
	bool bReleasing[4] = { false, false, false, false };
	FVector LimbPole[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	FVector Target[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	FVector ReleaseInFrame[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	double Share[4] = { 0.0, 0.0, 0.0, 0.0 };
};
