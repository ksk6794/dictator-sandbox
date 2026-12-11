#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyController.h"
#include "SandboxBodyBehaviour.h"

/**
 * Where the feet are put (the controller's audit, point 9): a foot's target and the frames it is taken in, the placements laid each tick
 * with their glide and lowering, the flat foot, the feet anchored where they stand or let go, the stance's error, the step asked from
 * outside and the foot a pull walk moves. The controller's SetFootTarget and RequestStep forward to it.
 */
class FSandboxBodyFeet final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("body.feet"); }
	virtual bool IsActive() const override { return true; }

	bool SetFootTarget(FName Foot, const FVector& WorldLocation, double Weight, FString& OutError, double BlendS);
	/** Lets every placed foot go back to the pose, eased out. */
	void ReleaseFootTargets();
	FTransform FrameTransform(USandboxBodyController::EFrame Frame, int32 Side, bool bLowered = true) const;
	/**
	 * How long an anchor takes to glide from one point to another over the floor: balance.anchor_follow_s, or
	 * longer, so that a body pulled along keeps its capture point (v / omega ahead of it) within
	 * balance.anchor_room_share of the way from the glide's end to the edge of the support, along the glide. bLoadedSoles: the
	 * support is the soles that carry weight (decision 201, the glide that ends a get-up).
	 */
	double GlideSeconds(const FVector& From, const FVector& To, bool bLoadedSoles = false) const;
	/** How far an upright frame's pelvis has to come down for a leg to reach Foot with balance.leg_extension_max of its length, cm. */
	double LoweringFor(const FTransform& Frame, int32 Leg, const FVector& Foot) const;
	void UpdateLowering(double DeltaTime);
	/**
	 * Puts a foot under the controller's placement (or changes its frame), easing in what changes over BlendS.
	 * From names the frame the change starts from when it is not the one the foot is in now; bFromLast starts it
	 * from the frame the leg was last solved in, held where it was (for a change that moves the frames themselves,
	 * as the anchors' jump to the body when it stands again).
	 */
	void PlaceFoot(int32 Side, USandboxBodyController::EPlacement Mode, const FVector& Point, USandboxBodyController::EFrame Frame, double BlendS, const USandboxBodyController::EFrame* From = nullptr, bool bFromLast = false);
	/**
	 * The point a leg holds a foot at that stands where it is: over the floor where its bone is, at the height its
	 * bone has standing flat on the floor. (Taken from the bone as it was, with the heels up after a push forward the
	 * stance leg held its foot 1.5 cm above the floor for most of a second.)
	 */
	FVector FlatFootPoint(int32 Side) const;
	/** Anchors a foot's assist (or both, INDEX_NONE) where the foot stands now, flat on the floor (FlatFootTransform). */
	void AnchorFeet(int32 Side);
	/**
	 * Where the assist plants a foot that stands where it is now: over the floor where its bone is, turned only
	 * about the vertical, flat, at the height its bone had over the floor at Start. A foot on its toe or edge is
	 * not to be held so (the pelvis's anchor and the next step's height are taken from the feet's anchors).
	 */
	FTransform FlatFootTransform(const USandboxBodyController::FAssist& Assist) const;
	/** Lets a foot of the controller's go back to the pose, eased out. */
	void ReleaseFoot(int32 Side, double BlendS);
	/** Hands every placement its point and frame for this tick. */
	void UpdatePlacements(double DeltaTime);
	bool RequestStep(FName Foot, const FVector& WorldTarget, FString& OutError);
	/** The right foot's place from where the stance would have it beside the left one; the feet's places and the stance's vector with it (world, cm). */
	FVector StanceError(FVector OutFootAt[2], FVector& OutStance) const;
	void UpdatePullFoot();

private:
};
