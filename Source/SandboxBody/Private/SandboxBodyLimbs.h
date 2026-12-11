#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * The limbs' targets and who may write them (the controller's audit, point 9, the claims of AQ-12): each tick's claims on the hands and
 * feet, a write asked and allowed or refused, the limb moved toward a point, and the elbow's and the knee's pole.
 */
class FSandboxBodyLimbs final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.limbs"); }
	virtual bool IsActive() const override { return true; }

	void UpdateLimbClaims(double DeltaTime);
	/** AQ-12: the claims' answer to a write of the limb whose end is the bone (true for a bone that is no hand or foot). */
	bool ClaimLimbWrite(ESandboxLimbUser User, int32 EndMeshBoneIndex, FSandboxLimbClaims::EWrite Kind);
	/**
	 * AQ-12, the night's review: asked before a user sets a limb up for a write (its bend, its ranges, its aim), whether the write will go
	 * ahead. True with behaviour.limbs_by_claims at 0 and for a write that is not against the claims (nothing counted: the write that follows
	 * is); a write that would be refused is counted and refused here, as the write itself would be.
	 */
	bool MayWriteLimb(ESandboxLimbUser User, int32 EndMeshBoneIndex, FSandboxLimbClaims::EWrite Kind);
	/**
	 * AQ-12: every hand's and foot's target written to the animation instance goes through here or MoveLimb, by its user and with the
	 * name of its writer: the claims count a write against them and refuse it with behaviour.limbs_by_claims at 1 (false then, and
	 * nothing written). Two writers of one hand's or foot's target in one tick (the last one's is the target the muscles get) are
	 * logged, once a pair a run.
	 */
	bool WriteLimbTarget(ESandboxLimbUser User, const TCHAR* Writer, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation, double Weight,
		double BlendS);
	/** AQ-12: a hand's or a foot's target moved by its user (USandboxAnimInstance::MoveLimbTarget), through the claims as a write is. */
	bool MoveLimb(ESandboxLimbUser User, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation, const FTransform* Frame = nullptr,
		const FQuat* EndFrame = nullptr, double EndLimitWeight = 0.0, double ReachShare = 0.0);
	/** AQ-12: the write itself, once the claims have let it go ahead. */
	void WriteLimbTargetClaimed(const TCHAR* Writer, USandboxAnimInstance& Animation, int32 EndMeshBoneIndex, const FVector& WorldLocation, double Weight, double BlendS);
	/** The elbow's pole for an arm placed at a point, as R3's catch chooses it (the mesh's space): across the line from the shoulder. */
	FVector ArmPoleAcross(int32 Side, const FVector& Point) const;

private:
	/** The writer of each hand's and foot's target (left and right hand, left and right foot) and when; the pairs logged. */
	const TCHAR* LimbWriter[4] = { nullptr, nullptr, nullptr, nullptr };
	double LimbWriterAtS[4] = { -1.0, -1.0, -1.0, -1.0 };
	TSet<FString> LimbWritersLogged;
};
