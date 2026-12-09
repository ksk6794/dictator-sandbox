#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyTuning.h"

struct FReferenceSkeleton;

/**
 * What the controller asks of a bone's name, worked out once (AQ-2): the muscle group, the side, the joint's kind and the few
 * prefixes the tick tells limbs apart by. Each field is the very test the controller made on the name in its tick before
 * (a case-insensitive StartsWith or EndsWith, an exact compare where it compared exactly), so that reading it gives what that
 * test gave.
 */
struct SANDBOXBODY_API FSandboxBoneFacts
{
	ESandboxMuscleGroup Group = ESandboxMuscleGroup::Spine;
	/** 0 for a name that ends in "_l", 1 for one in "_r", -1 for neither. */
	int8 Side = -1;
	/** Index into SandboxJointKinds (FSandboxBodyTuning::JointKindOf), -1 for none. */
	int8 JointKind = -1;
	/** Index into SandboxPoseJoints by the exact name, -1 for none. */
	int8 PoseJoint = -1;
	/** Begins with "hand" or "lowerarm". */
	bool bHandOrForearm = false;
	/** Begins with "spine" or "neck". */
	bool bSpineOrNeck = false;
	/** Begins with "clavicle", "upperarm", "lowerarm" or "hand": a turn ScaleSideTurns scales. */
	bool bArmChain = false;
	/** Begins with "thigh_", "calf_", "foot_" or "ball_". */
	bool bLegSegment = false;
	/** Begins with "foot". */
	bool bFootPrefix = false;
	/** StartPartOf's limb: 1 for "clavicle_" and "upperarm_", 2 for "thigh_", 0 for neither. */
	uint8 StartLimb = 0;
	/** StartPartOf's trunk in a push from a tabletop: 6 for "neck_" and "head", 5 for spine_03 to spine_05, 4 for spine_01 and
	 *  spine_02, 0 for the rest. */
	uint8 StartTrunk = 0;

	/** The facts of a name, from the name: the one definition, which the table is built by. */
	static FSandboxBoneFacts Of(FName Bone);
};

/** The facts of every bone of a mesh's skeleton, by its bone index and by its name (AQ-2). */
class SANDBOXBODY_API FSandboxBoneTable
{
public:
	void Build(const FReferenceSkeleton& Skeleton);
	void Reset();
	bool IsBuilt() const { return !ByBone.IsEmpty(); }

	/** The facts of a bone of the skeleton, or of any other name (worked out from the name then, as before the table). */
	FSandboxBoneFacts Of(FName Bone) const;
	/** The facts of the skeleton's bone at that index; a bone outside it has the facts of no name. */
	FSandboxBoneFacts OfIndex(int32 MeshBoneIndex) const;

	ESandboxMuscleGroup GroupOf(FName Bone) const { return Of(Bone).Group; }
	int32 SideOf(FName Bone) const { return Of(Bone).Side; }

private:
	TArray<FSandboxBoneFacts> ByBone;
	TMap<FName, int32> IndexByName;
	FSandboxBoneFacts NoName;
};
