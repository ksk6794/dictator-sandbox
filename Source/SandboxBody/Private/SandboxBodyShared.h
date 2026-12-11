#pragma once

#include "CoreMinimal.h"
#include "AnimationRuntime.h"
#include "ReferenceSkeleton.h"
#include "SandboxPoseRig.h"
#include "SandboxLimbClaims.h"
#include "SandboxBodyViews.h"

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

	/** Each arm's bones a hand that holds it may hold (hand, forearm, upper arm; left, right), and the limbs of the claims by side. */
	inline const FName HeldChain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	inline const ESandboxLimb ArmLimbs[2] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm };
	inline const ESandboxLimb LegLimbs[2] = { ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };

	// Whether a limb's holder places the limb itself (a scenario's target, the fall's, the steps', the guard's, the palm's): its
	// target is the limb's, and the struggle, the offer and the held arm leave it alone. (Balance claims only the legs.)
	inline bool PlacesLimbItself(ESandboxLimbUser Holder)
	{
		return Holder == ESandboxLimbUser::Script || Holder == ESandboxLimbUser::Fall || Holder == ESandboxLimbUser::Balance ||
			Holder == ESandboxLimbUser::Guard || Holder == ESandboxLimbUser::Palm;
	}

	/** AQ-14: the step a share moves in a tick to come in or go out over TimeS (all of it at once with TimeS 0). */
	inline double ShareStep(double TimeS, double DeltaTime) { return TimeS > 0.0 ? DeltaTime / TimeS : 1.0; }
	/** A share eased toward its goal over TimeS: up toward 1 while the goal is above it, else down toward 0 (a goal of 0 or 1). */
	inline double EaseShare(double Now, double Goal, double TimeS, double DeltaTime)
	{
		const double Step = ShareStep(TimeS, DeltaTime);
		return Goal > Now ? FMath::Min(Now + Step, 1.0) : FMath::Max(Now - Step, 0.0);
	}
	/** A share eased in over InS while bIn, out over OutS otherwise, within 0 to 1. */
	inline double EaseShareInOut(double Now, bool bIn, double InS, double OutS, double DeltaTime)
	{
		return bIn ? FMath::Min(Now + ShareStep(InS, DeltaTime), 1.0) : FMath::Max(Now - ShareStep(OutS, DeltaTime), 0.0);
	}
	/** A share eased in while bIn, out otherwise, over TimeS, within 0 to 1. */
	inline double EaseShareIn(double Now, bool bIn, double TimeS, double DeltaTime)
	{
		const double Step = ShareStep(TimeS, DeltaTime);
		return FMath::Clamp(Now + (bIn ? Step : -Step), 0.0, 1.0);
	}

	/**
	 * AQ-14: an arm free to lay its palm on the body: its shoulder sensed, the arm not held, its hand free (no fist or catch on it), not the
	 * guard's arm, and no palm of its own on or being let go.
	 */
	inline bool IsArmFreeForPalm(bool bShoulder, bool bArmHeld, bool bHandFree, bool bGuardArm, bool bPalmOn, bool bPalmLetting)
	{
		return bShoulder && !bArmHeld && bHandFree && !bGuardArm && !bPalmOn && !bPalmLetting;
	}

	/**
	 * AQ-14: a lying body on its back, by where the trunk's front points (its z), not by the way it fell (a body rolls): within about 37
	 * degrees of straight up, and, once so (bAlready), until it has turned past about 17 degrees above level.
	 */
	inline bool IsOnBack(double FrontZ, bool bAlready)
	{
		constexpr double FlatZ = 0.6;
		constexpr double TurnedZ = 0.3;
		return FrontZ >= (bAlready ? TurnedZ : FlatZ);
	}

	/** A log at twice its limit cut to its latest Limit entries, before an entry is added (SetLogLimit; 0 keeps all). */
	template <typename T>
	void KeepLatest(TArray<T>& Log, int32 Limit)
	{
		if (Limit > 0 && Log.Num() >= 2 * Limit)
		{
			Log.RemoveAt(0, Log.Num() - Limit, EAllowShrinking::No);
		}
	}

	/** A tolerance that takes in every corner of a sole, however the foot is tilted (FSandboxBodyProbe::SupportPolygon). */
	constexpr double WholeSoleToleranceCm = 30.0;

	/** The Physics Control sets the muscles and the assist's controls are named in (the controller's and its parts'). */
	inline const FName MuscleSet(TEXT("Muscles"));
	inline const FName AssistSet(TEXT("Assist"));

	// The plank, measured (read only): the feet carry the body (0.8 of its weight) while its centre of mass is 5 cm or more outside
	// them, so the world holds it up.
	inline bool IsPlank(const FSandboxBalanceView& Balance, double WeightN)
	{
		return Balance.bValid && Balance.IsSupported() && WeightN > 0.0 &&
			Balance.FootForceN[0] + Balance.FootForceN[1] >= 0.8 * WeightN && Balance.CenterOfMassMarginCm < -5.0;
	}
}
