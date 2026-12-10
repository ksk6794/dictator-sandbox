#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * R2, step 12 (getup.arm_answer, FR-43): each arm's answer to a hand that holds it while the body gets up by its clip (0 none, 1 it
 * yields, 2 it pulls in), the factor on that arm's muscles, and its hand placed. Made always (an arm being let go goes on with the switch
 * at 0, as before); the offered hand and the struggle read its answers.
 */
class FSandboxHeldArms final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("getup.arm_answer"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;
	/**
	 * AQ-14 (getup.arm_answer): a held arm's answer, 0 none (no hold, or the switch at 0), 1 it yields, 2 it is pulled in: led by a pull
	 * walk it yields; mode 2 yields, 3 pulls in, 1 pulls in when braced and yields otherwise.
	 */
	static int32 JudgeAnswer(bool bHeld, int32 Mode, bool bPullLed, bool bBraced)
	{
		return !bHeld || Mode <= 0 ? 0 : bPullLed ? 1 : Mode == 2 ? 1 : Mode == 3 ? 2 : bBraced ? 2 : 1;
	}

	/** The arm's answer (0 none, 1 it yields, 2 it pulls in). */
	int32 Answer(int32 Side) const { return AnswerOf[Side]; }
	/** R2, step 12 (getup.arm_answer): a held arm that yields is softer, one pulled in stronger (1 for every other muscle: exact). */
	virtual double StrengthScale(FName ChildBone) const override;

private:
	/** A held arm placed as R3's catch places an arm: the pole kept (chosen once, Pole), the anatomical hinge, blended by the joints' turns. */
	void PlaceArm(int32 Side, const FVector& Point, double Weight);

	int32 AnswerOf[2] = { 0, 0 };
	double MuscleScale[2] = { 1.0, 1.0 };
	/** Where a pulled-in hand is held, in the chest's space, as worked out when the pull-in began (fixed: a direction worked out anew each tick flipped as the holding point passed the shoulder). */
	FVector InChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** Where each held arm's hand is placed now: it follows its answer's point over getup.arm_follow_s, from where the hand was, never in a step. */
	FVector Placed[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** A held arm let go: its placed point in the chest's frame, which the fading target follows until its weight has gone. */
	bool bReleasing[2] = { false, false };
	FVector ReleaseInChest[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** The held arm's elbow pole, chosen across the reach as the answer begins and kept to its release (ArmPoleAcross). */
	FVector Pole[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
