#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxPoseRig.h"

/**
 * R3, step 2 (fall.blend, at 0 in the files): the reaching poses (forward, back, left, right), read once, blended over the fall's arms by
 * the sensed way while Falling, let go while Lying, the get-up's clip taking the layer over. Made always: the tick calls it while its
 * switch is on or a blend is still laid, as before.
 */
class FSandboxFallBlend final : public FSandboxBodyBehaviour
{
	SANDBOX_BODY_FRIENDS

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("fall.blend"); }
	virtual bool IsActive() const override { return bFallBlending; }
	virtual void Tick(double DeltaTime) override {}

	/**
	 * AQ-14: a fall's way over the floor as weights of the body's four ways (forward, back, left, right), each the square of the way's part
	 * along it, summing to 1; false for no way. Forward is the body's own, level and of unit length.
	 */
	static bool WaysOf(const FVector2D& WayOverFloor, const FVector& Forward, double OutWeights[4]);

private:
	/** Lays the blend over the fall's arms while Falling, lets it go while Lying, lets the get-up's clip take the layer over. */
	void Update(double DeltaTime);
	/** The sensed way's weights in the body's frame (forward, back, left, right; summing to 1); false without a sense or a frame. */
	bool WayWeights(double OutWeights[4]) const;

	/** The reaching poses, read once; the blend laid last, which a lying body lets go of. */
	TArray<FSandboxPoseBone> FallBlendPoses[4];
	TArray<FSandboxPoseBone> FallBlendLast;
	bool bFallBlendRead = false;
	bool bFallBlendFailed = false;
	/** Their weights, following the sensed way; the layer's share, coming in over the fall pose's blend time; whether the blend holds the layer now. */
	double FallBlendWeights[4] = { 0.0, 0.0, 0.0, 0.0 };
	double FallBlendIn = 0.0;
	bool bFallBlending = false;
	/**
	 * Decision 585 (fall.blend_free_arms): each blended bone's arm (0 left, 1 right) and each arm's share of the layer, going to 0 over the
	 * fall pose's blend time while a user other than the fall holds the arm (a palm, a cover, a guard) and back while none does.
	 */
	TArray<int32> FallBlendSide;
	double ArmShare[2] = { 1.0, 1.0 };
	/** At fall.blend_free_arms 2: the arms the catch has held in this fall, let go of for the rest of it. */
	bool bCaughtBy[2] = { false, false };
	/** At fall.blend_back 0: the fall (its state's start) seen left as it is for going backward, kept for that fall. */
	double BackPlainFallS = -1.0;
	bool bBackPlainNow = false;
	/** Sets each blended bone's share from its arm's; eases the arms' shares when Ease is above 0. */
	void ShareArms(TArray<FSandboxPoseBone>& Bones, double Ease);
};
