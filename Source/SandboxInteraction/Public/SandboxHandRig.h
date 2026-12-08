#pragma once

#include "CoreMinimal.h"

/**
 * How far each finger joint is bent from a hand mesh's reference pose, degrees (the player's visible hands, docs/active-ragdoll.md,
 * section 8, item 4). Fingers 0 the thumb, 1 the index, 2 the middle, 3 the ring, 4 the little finger; joints 0 at the knuckle (for the
 * thumb its base, which brings it across the palm), 1 the middle, 2 the tip. A positive angle bends toward the palm.
 */
struct SANDBOXINTERACTION_API FSandboxHandCurls
{
	double Deg[5][3] = {};
	/** How far each finger's knuckle is turned in the palm's plane, about the palm's normal, degrees, before it bends (decision 495: the
	 * fingers brought together); TogetherDeg says how far brings a finger parallel to the middle one. */
	double SpreadDeg[5] = {};
};

/**
 * The fingers of a hand mesh as arithmetic (no Animation Blueprint, no engine object): built from the reference skeleton's names,
 * parents and local poses, it gives the local pose of every bone for a set of curls. Each joint bends about its own hinge: the axis
 * across its segment and the palm's normal, found in the reference pose, so that a positive angle brings the segment toward the palm.
 * It also gives the hand's own frame in the mesh's space, the one every effector is moved in (x along the fingers, z toward the thumb,
 * y = z ^ x; the palm faces -y on a right hand and +y on a left one), so that a mesh is laid on its effector by its bones, not by
 * numbers read off the asset.
 */
class SANDBOXINTERACTION_API FSandboxHandRig
{
public:
	/**
	 * From a reference skeleton: Names, Parents (INDEX_NONE for a root; a parent before its child) and RefLocal, each bone's pose in
	 * its parent's space. bLeft chooses the bones' suffix ("l" or "r": hand_r, index_01_r, ...). False, with the reason, if a bone the hand
	 * needs is missing or the hand's frame cannot be found.
	 */
	bool Build(const TArray<FName>& Names, const TArray<int32>& Parents, const TArray<FTransform>& RefLocal, bool bLeft, FString& OutError);

	bool IsBuilt() const { return bBuilt; }
	/** The hand's own frame in the mesh's space, with its origin at the wrist (the hand bone). */
	const FTransform& GetHandFrame() const { return HandFrame; }
	/** The palm's normal in the mesh's space (the way the palm faces). */
	const FVector& GetPalmNormal() const { return PalmNormal; }
	/** The bone index of a finger's joint, INDEX_NONE if there is none. */
	int32 JointBone(int32 Finger, int32 Joint) const;
	/** The finger joint a bone moves with: the nearest of the fifteen among the bone and its parents (a MetaHuman's helper bones, such
	 * as index_03_half_r, hang from them), as Finger * 3 + Joint; INDEX_NONE for a bone of the palm or the arm. */
	int32 FingerJointOf(int32 Bone) const;
	/** One finger's bones only, posed for Curls in the mesh's space over InOutSpace (the rest of it as it is): the bones that move with
	 * that finger, each from its parent's place in InOutSpace (a finger's search poses it many times; the skeleton has hundreds of bones). */
	void PoseFingerInMesh(const FSandboxHandCurls& Curls, int32 Finger, TArray<FTransform>& InOutSpace) const;
	/** Every bone's local pose for Curls: the reference pose, each finger joint turned about its hinge. */
	void Pose(const FSandboxHandCurls& Curls, TArray<FTransform>& OutLocal) const;
	/** The poses of every bone in the mesh's space for local poses as Pose gives them. */
	void ToMeshSpace(const TArray<FTransform>& Local, TArray<FTransform>& OutMesh) const;
	/** Where a finger's tip is in the mesh's space for those poses: past its last joint by that joint's segment from the joint before. */
	FVector TipInMeshSpace(const TArray<FTransform>& MeshSpace, int32 Finger) const;
	/** The turn of a finger's knuckle in the palm's plane, degrees, that lays it parallel to the middle finger in the reference pose (0 for
	 * the thumb and the middle finger). */
	double TogetherDeg(int32 Finger) const { return bBuilt && Finger >= 0 && Finger < 5 ? Together[Finger] : 0.0; }

	FName BoneName(int32 Bone) const { return Names.IsValidIndex(Bone) ? Names[Bone] : NAME_None; }

private:
	bool bBuilt = false;
	TArray<FName> Names;
	TArray<int32> Parents;
	TArray<FTransform> RefLocal;
	TArray<FTransform> RefMesh;
	int32 Joints[5][3] = {};
	/** Each joint's hinge in its own bone's reference frame. */
	FVector Hinges[5][3];
	/** Each knuckle's axis of its turn in the palm's plane (the palm's normal), in its bone's reference frame, and the turn TogetherDeg. */
	FVector SpreadAxes[5];
	double Together[5] = {};
	/** The bones that move with each finger (its joints and what hangs from them), parents first. */
	TArray<int32> FingerBones[5];
	FTransform HandFrame = FTransform::Identity;
	FVector PalmNormal = FVector::ZeroVector;
};
