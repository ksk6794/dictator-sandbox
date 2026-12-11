#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The arms and palms the behaviours ask for (the controller's audit, point 9): an arm placed toward a point, the guard stopped, the surface
 * a palm is laid on (the trunk's or the world's) and the palm's run from its start through its hold to its letting go, the hand that is
 * free or held, and the holds a carry lets go of.
 */
class FSandboxBodyPalms final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.palms"); }
	virtual bool IsActive() const override { return true; }

	/**
	 * An arm's hand placed at a point by a user, as SetFootTarget does, but not one of the placed feet (which keep the body from
	 * stepping). False if the claims refuse the user the arm (behaviour.limbs_by_claims): its bend is not touched then.
	 */
	bool PlaceArm(ESandboxLimbUser User, FName Hand, const FVector& WorldLocation, double Weight, double BlendS, bool bElbowDown = false, bool bAnatomicHinge = false);
	void StopGuard();
	bool IsGradedArmFree(int32 Side) const;
	/** The point of a body's surface that faces FromWay near a point (read only), and the way out of the surface there. */
	bool FindSurface(const FBodyInstance& Body, const FVector& NearCm, const FVector& FromWay, FVector& OutPointCm, FVector& OutWay) const;
	/**
	 * How much stronger the muscles of an arm that lays its palm are (behaviour.palm_arm_strength at the hold's whole weight, 1 with
	 * none: exact), for the muscle whose child bone this is; and whether any arm is so, for the tick's push to the muscles.
	 */
	double PalmArmScale(FName ChildBone) const;
	/** The hold's share in that arm's muscle, 0 to 1 (0 for every other muscle), as PalmArmScale takes it. */
	double PalmArmShare(FName ChildBone) const;
	bool IsPalmArmStrong() const;
	/** Whether a hand from outside holds this arm (its hand, forearm or upper arm). */
	bool IsArmHeld(int32 Side) const;
	void StartPalm(int32 Side, FName Bone, const FVector& PointLocal, const FVector& OutLocal, bool bBehind, bool bHeadCover = false);
	/** Places or moves a palm that was started; false when it cannot be (the hold is then let go by its user). */
	bool UpdatePalm(int32 Side, double DeltaTime);
	/** The trunk's own up and front, from its shoulders and its pelvis (for a body that lies); false if they cannot be told. */
	bool TrunkOwnWays(FVector& OutUp, FVector& OutFront) const;
	/** The trunk's outermost surface near a point, seen from a way: which of its three bodies has it, the point and the way out. */
	bool FindTrunkSurface(const FVector& NearCm, const FVector& FromWay, FName& OutBone, FVector& OutPointCm, FVector& OutWay) const;
	/**
	 * Whether an arm carries the body: the world has pushed on its hand or its forearm with behaviour.palm_carry_n or more within
	 * the last palm_carry_hold_s, or the body lies on its side with this arm under it. Such a hand is not taken for a hold on the
	 * floor; one that only lies there is.
	 */
	bool ArmCarries(int32 Side) const;
	void ReleasePalm(int32 Side);
	void UpdatePalmLetting(double DeltaTime);
	/** Whether a hand is free for a new placement: no weight now and none asked for, and not a hold's hand being let go. */
	bool IsHandFree(int32 Side) const;
	void ReleaseHoldHand(ESandboxLimbUser User, int32 Side, const FVector& PointCm, double BlendS);
	void FramePalm(int32 Side, int32 End, const FVector& WristCm);
	void CarryHoldReleases();

private:
	FVector HoldReleaseLocal[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** behaviour.palm_in_chest: whether the palm's arm was last solved in the chest's frame, and so whether its release is too. */
	bool bPalmFramed[2] = { false, false };
	bool bHoldReleaseFramed[2] = { false, false };
	double HoldReleaseWeight[2] = { 0.0, 0.0 };
	/** AQ-12: the user whose hand is being let go and carried (a palm's, or a hold's at the face or the belly). */
	ESandboxLimbUser HoldReleaseUser[2] = { ESandboxLimbUser::Palm, ESandboxLimbUser::Palm };
};
