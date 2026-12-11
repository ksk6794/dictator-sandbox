#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SandboxPoseRig.h"
#include "SandboxAnimInstance.generated.h"

/** One bone the animation instance poses: where it comes from and where it goes in the current blend. */
struct FSandboxPosedBone
{
	int32 MeshBoneIndex = INDEX_NONE;
	FQuat From = FQuat::Identity;
	FQuat To = FQuat::Identity;
};

/** A limb whose end the animation instance places at a point by turning its two segments (a leg: thigh, calf, foot). */
struct FSandboxLimbTarget
{
	/** The end bone (the foot), in the mesh's reference skeleton. Its parent and grandparent are the two segments. */
	int32 EndMeshBoneIndex = INDEX_NONE;
	/** Where the end bone's origin should be, world space. */
	FVector WorldLocation = FVector::ZeroVector;
	/** 0 leaves the limb as the pose has it, 1 puts the end on the point. */
	double Weight = 0.0;
	/**
	 * Where the component would be for the pose to be solved in, world space; used when bInFrame is set. The
	 * point is carried into the pose's space through this transform instead of the component's own. A leg
	 * solved in the frame of a pelvis that stands upright at its anchor gives the angles of that posture, so
	 * the muscles pull the body toward it, rather than angles that follow wherever the pelvis is now.
	 */
	bool bInFrame = false;
	FTransform Frame = FTransform::Identity;
	/**
	 * The target given in a bone's own frame (R3's catch, fall.catch_in_chest; 7 December 2026): the point FrameLocal of that bone's
	 * space, carried into the pose's space through where the pose has that bone, not through the component (nor Frame). An arm placed
	 * this way in the frame of the chest gets the turns that put the hand on its point from the chest the body has, whatever the
	 * spine does: through the component the pose's chest was taken for the body's, and a falling body whose trunk lagged its pose
	 * left the hand 10 to 15 cm from its target. INDEX_NONE: by WorldLocation. A new placement or a move of the limb forgets it.
	 */
	int32 FrameMeshBoneIndex = INDEX_NONE;
	FVector FrameLocal = FVector::ZeroVector;
	/**
	 * The end bone keeps the pose's orientation relative to this world rotation instead of relative to the
	 * component; used when bEndInFrame is set. A foot in the air is held level this way, whatever the pelvis does.
	 */
	bool bEndInFrame = false;
	FQuat EndFrame = FQuat::Identity;
	/**
	 * The range of the end's joint (the ankle): the end's orientation is brought into it after it is set. Held
	 * level while the leg reaches out or back, a foot was asked to turn 34 degrees about the shin against a
	 * range of 15; its muscle drove it into the limit and the limit turned the whole leg away from its pose.
	 */
	FSandboxJointLimits EndLimits;
	/**
	 * How much of that (0 to 1): a foot in the air is held to its ankle's range, a foot on the floor is not (the
	 * floor holds it flat; asked to tilt onto its edge, a planted foot was rolled over by its own ankle), and
	 * one that has just landed goes from the one to the other (at once, the ankle flipped the landed foot over).
	 */
	double EndLimitWeight = 0.0;
	/**
	 * The end is put no further from the limb's root than this share of the limb's length (0: as far as it
	 * reaches). A point out of reach straightened the leg at once: a knee that went from 20 degrees to none in
	 * one frame kicked the body off the floor.
	 */
	double ReachShare = 0.0;
	/**
	 * Which way the middle joint goes, in the mesh's space (the character faces +y, its left is +x): a knee forward, an elbow
	 * back and out. And the axis it bends about when the limb is too straight to tell, signed so that a positive turn bends it:
	 * -x for a knee, +x for an elbow.
	 */
	FVector PoleDirection = FVector::YAxisVector;
	FVector HingeFallback = -FVector::XAxisVector;
	/**
	 * An arm (a bend given by SetLimbBend): the plane of the bend comes from the pose's own toward the pole's with the weight,
	 * so that nothing turns in the frame a target is given; and the end turns with the middle (the wrist keeps the pose's bend).
	 */
	bool bArm = false;
	/**
	 * An arm solved for its whole target and blended by its joints' turns (a guard): no hand on its way past the shoulder. The others are
	 * blended by where the hand is, as the hand target and the fall's reach were measured with.
	 */
	bool bJointBlend = false;
	/**
	 * Audit 10 (balance.clip_lead_end_bend): a leg whose knee starts where the pose has it and goes over to the pole's side with
	 * the weight, as an arm's elbow does. For a placement that begins under a pose that is not the body's own (a clip's, whose
	 * knee is turned out): taken to the pole's side at once, the thigh's target turned 23 degrees about the leg in one frame.
	 */
	bool bBendFromPose = false;
	/**
	 * An arm whose elbow's hinge is taken as its anatomical axis: before the placement the axis the reference pose bends it about,
	 * carried by the upper arm; after it the axis across the plane the pole puts the elbow in (R3's catch). Without it the hinge is the
	 * bend's own axis signed against a fallback carried by the least rotation of the upper arm, which turns over near half a turn.
	 */
	bool bAnatomicHinge = false;
	/** An arm whose twist beyond its range is held at the end it was held at in the frame before (balance.arm_twist_hold; ClampToLimits). */
	bool bTwistHold = false;
	/** 1: held at the end it was held at; 2: the arc beyond the range laid over the range (balance.arm_twist_hold). */
	int32 TwistHoldWay = 0;
	/** A joint-blended arm's shoulder turned from the pose to a solution nearly half a turn away by the way nearer the joint's reference (balance.arm_blend_by_reference). */
	bool bBlendByReference = false;
	/**
	 * Such a near half turn by the way on which the elbow keeps highest over the floor (balance.arm_blend_by_lift), in place of the
	 * reference's: of an arm along the side of a body on its back, the way nearer the reference took the elbow down into the floor and the
	 * trunk, and the arm stayed there (the head's cover at some phases of the breath, 2.9 s for 0.55).
	 */
	bool bBlendByLift = false;
	/** An arm's shoulder and elbow are held to these ranges after the placement (not used for a leg). */
	FSandboxJointLimits RootLimits;
	FSandboxJointLimits MiddleLimits;
	/**
	 * An arm's hand turned to lie on a surface (L3's palm on a struck place): the end's own axes AimAlongLocal (along the hand) and
	 * AimPalmLocal (out of the palm), in the bone's space, are turned to the world's AimAlong and AimPalm by the limb's weight, and the
	 * result is held to AimLimits, the wrist's range, against the forearm. Set every tick by the user that holds; any new placement of the
	 * limb forgets it (SetLimbTarget).
	 */
	bool bEndAim = false;
	/** How much of the aim is asked for, 0 to 1, on top of the limb's weight: the user takes the turn out before it lets the limb go. */
	double AimShare = 1.0;
	/** The aim fades from this far from where the forearm has the end, and is none from that far (degrees; none faded when the second is not the larger). */
	double AimFadeFromDeg = 0.0;
	double AimFadeToDeg = 0.0;
	FVector AimAlong = FVector::ZeroVector;
	FVector AimPalm = FVector::ZeroVector;
	FVector AimAlongLocal = FVector::ZeroVector;
	FVector AimPalmLocal = FVector::ZeroVector;
	FSandboxJointLimits AimLimits;
};

/**
 * Worker-thread side of USandboxAnimInstance. Builds the pose the muscles are asked to hold. Everything it
 * needs is copied from the instance in PreUpdate, on the game thread, so evaluation reads no shared state.
 */
struct FSandboxAnimInstanceProxy : public FAnimInstanceProxy
{
	FSandboxAnimInstanceProxy() = default;
	explicit FSandboxAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	/** Places the end of each limb target, after the pose and its turns. */
	void PlaceLimbs(FPoseContext& Output) const;

	TArray<FSandboxPosedBone> Bones;
	TArray<FSandboxPoseBone> Layer;
	double LayerWeight = 0.0;
	TArray<FSandboxPoseTurn> Turns;
	TArray<FSandboxPoseTurn> FingerTurns;
	TArray<FSandboxLimbTarget> Limbs;
	/** How far the blend from From to To has come, eased: 0 to 1. */
	double Weight = 1.0;

	/**
	 * What a joint-blended limb's three blends were made of in the frame before (the root's turn, the middle's and the end's in
	 * their parents' frames: from and to, with the signs that were used), by the limb's end bone, so that a blend goes on the way
	 * it began. A blend of two turns takes the shorter way between them; where a solution passes the turn opposite to the pose's
	 * (a hand pulled in to its shoulder against an arm that lies out), the shorter way becomes the other one, and the blended
	 * turn stepped by the weight's share of a whole turn in one frame (163 degrees at an upper arm, a struggle let go).
	 */
	struct FBlendWay
	{
		int64 Frame = -1;
		FQuat From[3] = { FQuat::Identity, FQuat::Identity, FQuat::Identity };
		FQuat To[3] = { FQuat::Identity, FQuat::Identity, FQuat::Identity };
	};
	mutable TMap<int32, FBlendWay> BlendWays;
	/** The end of its twist's range each placed arm's shoulder and elbow were held at in the frame before, by the arm's end bone (bTwistHold). */
	struct FTwistSides
	{
		int64 Frame = -1;
		double Root = 0.0;
		double Middle = 0.0;
	};
	mutable TMap<int32, FTwistSides> TwistSides;
	/** Counts the frames (PreUpdate), for whether what BlendWays holds is of the frame before. */
	int64 FrameCount = 0;
};

/**
 * The source of the target pose for an active ragdoll. Physics Control takes its muscle targets from the
 * pose the mesh evaluates (see USandboxBodyController), and this is what evaluates it: no Animation
 * Blueprint, no graph. It starts from the reference pose and sets only the bones a pose turns, so with
 * nothing set, or a pose of zeros, the body is asked for exactly what it held before it had an animation
 * instance.
 *
 * Time comes from the mesh's own tick (the fixed simulation step), never from the clock.
 */
UCLASS(Transient, NotBlueprintable)
class SANDBOXBODY_API USandboxAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/**
	 * Goes from the pose the body is asked for now to this one over BlendS seconds, eased in and out. Bones
	 * the new pose does not list keep the target they had. A pose equal to the current target changes
	 * nothing, and in particular does not restart a blend.
	 */
	void SetTargetPose(const TArray<FSandboxPoseBone>& Pose, double BlendS);

	/** The blend's progress, 0 to 1, eased. 1 when no blend is running. */
	double GetBlendWeight() const;

	/**
	 * A pose laid over the base pose from the next evaluation on: these bones go from where the base pose has them
	 * to the rotations given, by Weight (0 the base pose, 1 this one). With no blend of its own: whoever sets it
	 * hands it over every tick and shapes both the pose and the weight over time (a recorded clip that is held or
	 * played, USandboxBodyController::SetClipPose). Turns and limb targets come on top of it as they do on the base
	 * pose. An empty set, or weight 0, is no layer: the evaluation is then exactly what it is without one.
	 */
	void SetLayer(const TArray<FSandboxPoseBone>& InBones, double InWeight)
	{
		Layer = InBones;
		LayerWeight = FMath::Clamp(InWeight, 0.0, 1.0);
	}

	/**
	 * Turns added on top of the pose from the next evaluation on, with no blend: whoever sets them shapes
	 * them over time (a flinch, a lean). Replaces the previous set; an empty set adds nothing.
	 */
	void SetTurns(const TArray<FSandboxPoseTurn>& InTurns) { Turns = InTurns; }

	/** The same for the bones of the fingers, which nothing else turns; kept until the next set. An empty set leaves them as modelled. */
	void SetFingerTurns(const TArray<FSandboxPoseTurn>& InTurns) { FingerTurns = InTurns; }

	/**
	 * R4, the legs (balance.leg_anatomic_hinge; window 8): every leg's knee is placed about its anatomical axis, the reference pose's
	 * hinge carried by the thigh, instead of the bend's own axis signed against the mesh's fallback (FSandboxLimbTarget::bAnatomicHinge).
	 */
	void SetLegAnatomicHinge(bool bOn) { bLegAnatomicHinge = bOn; }

	/** Audit 10's T16 (balance.arm_twist_hold): every placed arm's twist beyond its range held at one end from frame to frame. */
	void SetArmTwistHold(int32 Way) { ArmTwistHold = Way; }

	/** AQ-20's part (balance.arm_blend_by_reference): a placed arm's shoulder turned nearly half a turn by the way nearer its reference. */
	void SetArmBlendByReference(bool bOn) { bArmBlendByReference = bOn; }

	/** The head's cover lying (balance.arm_blend_by_lift): such a near half turn by the way that keeps the elbow highest over the floor. */
	void SetArmBlendByLift(bool bOn) { bArmBlendByLift = bOn; }

	/**
	 * Places the end of a limb at a point (two-bone placement, for a leg), after the pose and its turns. The
	 * end bone keeps the orientation the pose gives it, so a foot set down flat stays flat. The placement's
	 * weight goes from where it is to Weight over BlendS, eased in and out, as poses do: a target that jumped
	 * would have the muscles snap the limb (84 rad/s at the knee). The point itself is taken as given. Weight
	 * 0 lets the limb go back to the pose, and the target is dropped once it is there.
	 */
	void SetLimbTarget(int32 EndMeshBoneIndex, const FVector& WorldLocation, double Weight, double BlendS);

	/** Which way a limb's middle joint goes and its hinge's fallback (FSandboxLimbTarget), for every target of that end from now on. */
	void SetLimbBend(int32 EndMeshBoneIndex, const FVector& PoleDirection, const FVector& HingeFallback, bool bEaseTwice = false, bool bAnatomicHinge = false)
	{
		Bends.Add(EndMeshBoneIndex, TPair<FVector, FVector>(PoleDirection, HingeFallback));
		if (bEaseTwice) { EasedTwice.Add(EndMeshBoneIndex); } else { EasedTwice.Remove(EndMeshBoneIndex); }
		if (bAnatomicHinge) { AnatomicHinge.Add(EndMeshBoneIndex); } else { AnatomicHinge.Remove(EndMeshBoneIndex); }
	}

	/** Whether a leg's knee starts where the pose has it (FSandboxLimbTarget::bBendFromPose), for every target of that end from now on. */
	void SetLimbBendFromPose(int32 EndMeshBoneIndex, bool bOn)
	{
		if (bOn) { BendFromPose.Add(EndMeshBoneIndex); } else { BendFromPose.Remove(EndMeshBoneIndex); }
	}

	/** The weight a limb target is going to (0 once let go), whatever its blend has reached. */
	double GetLimbGoalWeight(int32 EndMeshBoneIndex) const;

	/**
	 * Forgets the bend, the ease, the hinge and the ranges set for a limb end (not the end's own range, SetLimbEndLimits, which stays), so that its next target is solved as one never set was (R10's
	 * struggle drew a leg up with a pole of its own, and the steps' feet, which set none, kept it after: the body staggered and fell).
	 */
	void ClearLimbSettings(int32 EndMeshBoneIndex)
	{
		Bends.Remove(EndMeshBoneIndex);
		EasedTwice.Remove(EndMeshBoneIndex);
		AnatomicHinge.Remove(EndMeshBoneIndex);
		Ranges.Remove(EndMeshBoneIndex);
		BendFromPose.Remove(EndMeshBoneIndex);
	}

	/** The ranges an arm's two segments are held to (FSandboxLimbTarget::RootLimits, MiddleLimits). */
	void SetLimbRanges(int32 EndMeshBoneIndex, const FSandboxJointLimits& Root, const FSandboxJointLimits& Middle) { Ranges.Add(EndMeshBoneIndex, TPair<FSandboxJointLimits, FSandboxJointLimits>(Root, Middle)); }

	/**
	 * Gives a limb target that exists its point in a bone's own frame (FSandboxLimbTarget::FrameMeshBoneIndex): Local in that bone's
	 * space, carried into the pose through where the pose has the bone. Until the next SetLimbTarget with a weight or MoveLimbTarget.
	 */
	void SetLimbBoneFrame(int32 EndMeshBoneIndex, int32 FrameMeshBoneIndex, const FVector& Local);

	/**
	 * Moves the point of a limb target that exists, and sets the frame it is solved in (nullptr: the component
	 * itself), without touching the blend of its weight. Does nothing for a limb that has no target. For a
	 * point that travels (a foot in a step) and a frame that moves with the body, every tick.
	 */
	void MoveLimbTarget(int32 EndMeshBoneIndex, const FVector& WorldLocation, const FTransform* Frame, const FQuat* EndFrame = nullptr,
		double EndLimitWeight = 0.0, double ReachShare = 0.0);

	/** The weight a limb target has now, part way through its blend; 0 without one. */
	double GetLimbWeight(int32 EndMeshBoneIndex) const;

	/**
	 * Turns the end of a limb target that exists to two ways of the world (FSandboxLimbTarget::bEndAim), until the limb is placed anew
	 * or let go. Does nothing for a limb that has no target.
	 */
	void SetLimbEndAim(int32 EndMeshBoneIndex, const FVector& AlongWorld, const FVector& PalmWorld, const FVector& AlongLocal, const FVector& PalmLocal,
		const FSandboxJointLimits& Limits, double Share = 1.0, double FadeFromDeg = 0.0, double FadeToDeg = 0.0);

	/** The range of a limb end's joint, kept for every target of that end from now on (FSandboxLimbTarget::EndLimits). */
	void SetLimbEndLimits(int32 EndMeshBoneIndex, const FSandboxJointLimits& Limits) { EndLimits.Add(EndMeshBoneIndex, Limits); }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	friend struct FSandboxAnimInstanceProxy;

	TArray<FSandboxPosedBone> Bones;
	TArray<FSandboxPoseBone> Layer;
	double LayerWeight = 0.0;
	TArray<FSandboxPoseTurn> Turns;
	TArray<FSandboxPoseTurn> FingerTurns;

	/** A limb target on the game thread, with the blend of its weight. */
	struct FLimbState
	{
		FSandboxLimbTarget Target;
		double FromWeight = 0.0;
		double ToWeight = 0.0;
		double BlendS = 0.0;
		double ElapsedS = 0.0;

		double CurrentWeight() const
		{
			return BlendS <= 0.0 || ElapsedS >= BlendS ? ToWeight : FMath::Lerp(FromWeight, ToWeight, FMath::SmoothStep(0.0, 1.0, ElapsedS / BlendS));
		}
	};
	TArray<FLimbState> LimbStates;
	TMap<int32, FSandboxJointLimits> EndLimits;
	TMap<int32, TPair<FVector, FVector>> Bends;
	/** Arms whose weight is eased a second time (a guard raised quickly); the others keep the limb's own ease. */
	TSet<int32> EasedTwice;
	/** Legs whose knee starts where the pose has it (FSandboxLimbTarget::bBendFromPose). */
	TSet<int32> BendFromPose;
	/** Arms whose elbow's hinge is its anatomical axis (FSandboxLimbTarget::bAnatomicHinge; R3's catch). */
	TSet<int32> AnatomicHinge;
	/** Legs placed about the knee's anatomical axis (SetLegAnatomicHinge). */
	bool bLegAnatomicHinge = false;
	/** Arms whose twist beyond the range is held at one end (SetArmTwistHold). */
	int32 ArmTwistHold = 0;
	/** Arms' shoulders turned nearly half a turn by the way nearer the reference (SetArmBlendByReference). */
	bool bArmBlendByReference = false;
	/** Arms' shoulders turned nearly half a turn by the way that keeps the elbow highest (SetArmBlendByLift). */
	bool bArmBlendByLift = false;
	TMap<int32, TPair<FSandboxJointLimits, FSandboxJointLimits>> Ranges;

	double BlendS = 0.0;
	/** Time since the current blend started. */
	double BlendElapsedS = 0.0;
};
