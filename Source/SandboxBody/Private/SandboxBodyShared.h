#pragma once

#include "CoreMinimal.h"
#include "AnimationRuntime.h"
#include "ReferenceSkeleton.h"
#include "SandboxPoseRig.h"

/** Small pure helpers the controller and its behaviours share (AQ-11: they were the controller's file's own). */
namespace SandboxBodyShared
{
	/** The arm's length from the reference pose (shoulder to elbow to wrist), cm; 0 without the bones. */
	inline double ReferenceArmCm(const FReferenceSkeleton& Skeleton, FName Hand)
	{
		const int32 End = Skeleton.FindBoneIndex(Hand);
		const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
		const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
		if (Root == INDEX_NONE)
		{
			return 0.0;
		}
		const FVector Shoulder = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Root).GetLocation();
		const FVector Elbow = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Middle).GetLocation();
		const FVector Wrist = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, End).GetLocation();
		return FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist);
	}

	/** The trunk's three bodies are one surface to a palm laid on it: a hand on the belly lies on the pelvis's and the chest's shapes as well. */
	inline bool IsTrunkBone(FName Bone)
	{
		static const FName Trunk[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
		return Bone == Trunk[0] || Bone == Trunk[1] || Bone == Trunk[2];
	}

	// Lays a bone's turn on a list of turns: after the one already there (the product normalised), or as a new entry, normalised
	// first only where the caller asks.
	inline void MergeTurn(TArray<FSandboxPoseTurn>& Turns, int32 Bone, const FQuat& Turn, bool bNormaliseNew = false)
	{
		if (FSandboxPoseTurn* Existing = Turns.FindByPredicate([Bone](const FSandboxPoseTurn& Each) { return Each.MeshBoneIndex == Bone; }))
		{
			Existing->Turn = (Existing->Turn * Turn).GetNormalized();
		}
		else
		{
			Turns.Add(FSandboxPoseTurn{ Bone, bNormaliseNew ? Turn.GetNormalized() : Turn });
		}
	}
}
