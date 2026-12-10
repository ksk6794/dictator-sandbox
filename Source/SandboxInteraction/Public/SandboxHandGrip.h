#pragma once

#include "CoreMinimal.h"
#include "SandboxHandRig.h"
#include "SandboxInteractionTuning.h"

class USkeletalMesh;
class UPoseableMeshComponent;
struct FBodyInstance;

/**
 * AQ-16: the hand's grip as arithmetic on its mesh, apart from the physics hand (USandboxEffectorComponent): the hand's rig and skin
 * points, where a handle lies in the fist and how far each finger closes on a held thing. It reads its owner's tuning through TuningOf,
 * which the owner sets as it starts, and moves no body; the held body and the visible hand are passed to the wrap.
 */
struct FSandboxHandGrip
{
	/** The owning hand's tuning and name (for its log lines). */
	const FSandboxEffectorTuning* TuningOf = nullptr;
	FName Id;
	FSandboxHandRig HandRig;
	/** Where the mesh lies on the hand's own frame (by its bones and effectors.hand.mesh_wrist_back_cm, mesh_palm_cm). */
	FTransform HandMeshOnHand = FTransform::Identity;
	/** The hand's skin as points (decision 495): each in its bone's reference frame, with that bone (its largest weight); read from the
	 * mesh's imported model, every SkinPointStep-th vertex; empty where the model is not there. */
	TArray<FVector> SkinLocal;
	TArray<int32> SkinBone;
	/** The finger joint each point moves with (FSandboxHandRig::FingerJointOf), INDEX_NONE for the palm's. */
	TArray<int32> SkinJoint;
	/** For each finger joint (Finger * 3 + Joint), the points that tell its segment's touch: its own, past the joint it turns about. */
	TArray<int32> SkinTellers[15];
	/** Reads SkinLocal and SkinBone from the hand's mesh. */
	void ReadSkinPoints(const USkeletalMesh& Mesh);
	/** Whether a bone is one of the four fingers' joints (it moves as they close). */
	bool IsFingerBone(int32 Bone) const;
	/** How far each finger can close on the held body before it lies in it, 0 to 1 (effectors.hand.mesh_wrap; a query that reads only). */
	void WrapShares(const FBodyInstance* Body, const UPoseableMeshComponent* HandMesh, double Wanted, double OutShares[5]) const;
	/** The same joint by joint (effectors.hand.mesh_wrap_joints): each joint's share, the base joint first. */
	void WrapJoints(const FBodyInstance* Body, const UPoseableMeshComponent* HandMesh, double Wanted, double OutShares[5][3]) const;
	/** Lays the mesh on the hand's frame with its wrist at WristOnHand (HandMeshOnHand). */
	void PlaceHandMesh(const FVector& WristOnHand);
	/** True once LoadHandRig has built HandRig. */
	bool bHandRigBuilt = false;
	/** Where a handle lies in the fist, in the hand's frame (effectors.hand.grab_handle_grip): the point and the line, toward the thumb's
	 * side; false without the hand's bones. */
	bool GripOnHand(FVector& OutPoint, FVector& OutAxis, FVector* OutPalm = nullptr) const;
	/** grab_grip_fit 2 (decision 495): the line, in the hand's frame, that a handle of HalfCm lies along in a tight grip: the four fingers
	 * posed at grab_grip_base_deg and grab_grip_middle_deg, brought together, each finger's place the circle that touches its first two
	 * segments a finger's thickness off the handle, the line through them toward the thumb's side; false without the hand's bones. */
	bool GripInFingers(double HalfCm, FVector& OutPoint, FVector& OutAxis, double& OutBaseDeg, double& OutMiddleDeg) const;
	/** grab_grip_fit 3: the line in the hand, through OutPoint along OutAxis (the hand's frame), that the five fingers close on tightest
	 * as WrapJoints closes them, a handle HalfCm thick round it, with no point of the palm's skin within it and the clearance. Kept by
	 * the handle's thickness to the millimetre (the search poses the fingers some hundred thousand times). */
	bool GripBySearch(double HalfCm, FVector& OutPoint, FVector& OutAxis, double (&OutShares)[5][3]) const;
	/** A line GripBySearch found, in the mesh's space, with how far each finger's joints close on it (shares of a fist). */
	struct FGripLine
	{
		FVector On = FVector::ZeroVector;
		FVector Way = FVector::XAxisVector;
		double Shares[5][3] = {};
	};
	mutable TMap<int32, FGripLine> GripSearchKept;
	/** The four fingers' base and middle angles the held thing's handle was laid for (grab_grip_fit 2), degrees; below 0 none. */
	double FitBaseDeg = -1.0;
	double FitMiddleDeg = -1.0;
	/** The box of the hand posed at Share from open to a fist (the thumb in it or not), in its own frame with the wrist at the origin, grown
	 * by mesh_fit_skin_cm. */
	void HandBox(double Share, bool bWithThumb, FBox& OutBox) const;
	/** The finger joints' angles with each finger at its share (0 open to 1 a fist, eased) of the way, from the effectors.hand.mesh_* angles. */
	FSandboxHandCurls CurlsAt(const double Shares[5]) const;
	/** The same with a share for each joint, the base joint first. */
	FSandboxHandCurls CurlsAtJoints(const double Shares[5][3], double ThumbOutDeg = 0.0) const;
	/** The share of a joint's way from OpenDeg to FistDeg that CurlsAtJoints turns to Deg (the inverse of its easing). */
	static double ShareOfDeg(double Deg, double OpenDeg, double FistDeg);
};

/**
 * AQ-16: the visible hand's fingers: they follow the grip, at most from open to a fist in mesh_close_s, and with mesh_wrap close on a
 * held thing only as far as it leaves them; posed on the mesh every frame. Only what is seen.
 */
struct FSandboxHandVisual
{
	/** What the hand is doing this frame. */
	struct FInputs
	{
		float Grip = 0.0f;
		bool bHolding = false;
		/** For how long a thing taken by its handle is still being drawn into the hand, s. */
		double DrawLeftS = 0.0;
		const FBodyInstance* HeldBody = nullptr;
		FName HeldBone;
	};
	/** Poses HandMesh; bGripLineHeld is let go once the hand holds nothing. */
	void Update(float DeltaTime, const FInputs& In, const FSandboxEffectorTuning& Tuning, const FSandboxHandGrip& Grip, UPoseableMeshComponent* HandMesh,
		TFunctionRef<FTransform()> HandTransform, bool& bGripLineHeld, const double (&GripLineShares)[5][3]);
	/** How far each joint of each finger is closed (the thumb first, the base joint first), 0 open to 1 a fist; it follows the grip over
	 * effectors.hand.mesh_close_s, or what a held body leaves it (effectors.hand.mesh_wrap). Read only by the mesh; -1 before the first pose. */
	double FingerCurls[5][3] = { { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 }, { -1.0, -1.0, -1.0 } };
	/** The grab the fingers last told of (a log line a grab, effectors.hand.mesh_wrap). */
	bool bWrapTold = false;
	/** mesh_wrap_joints: the joints' shares worked out once the thing has come into the hand (grab_draw_s), kept while it is held. */
	double WrapKept[5][3] = {};
	bool bWrapKept = false;
	/** The thumb's base's open angle now, degrees: eased toward grab_grip_thumb_out_deg while the fist holds a handle on a searched line,
	 * back to 0 after, at the fingers' pace. */
	double ThumbOutNowDeg = 0.0;
};
