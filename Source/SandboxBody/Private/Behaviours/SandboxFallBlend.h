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
	friend class USandboxBodyController;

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
};
