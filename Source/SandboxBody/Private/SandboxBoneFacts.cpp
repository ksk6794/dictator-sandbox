#include "SandboxBoneFacts.h"

#include "ReferenceSkeleton.h"

FSandboxBoneFacts FSandboxBoneFacts::Of(FName Bone)
{
	// The tests the controller made on the name in its tick before AQ-2, each as it made it: FString's StartsWith, EndsWith and ==
	// ignore case; the pose's joints were compared exactly (FCString::Strcmp).
	FSandboxBoneFacts Facts;
	const FString Name = Bone.ToString();
	Facts.Group = FSandboxBodyTuning::GroupOfBone(Bone);
	Facts.Side = Name.EndsWith(TEXT("_l")) ? 0 : Name.EndsWith(TEXT("_r")) ? 1 : -1;
	Facts.JointKind = static_cast<int8>(FSandboxBodyTuning::JointKindOf(Bone));
	for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
	{
		if (FCString::Strcmp(SandboxPoseJoints[Joint], *Name) == 0)
		{
			Facts.PoseJoint = static_cast<int8>(Joint);
			break;
		}
	}
	Facts.bHandOrForearm = Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("lowerarm"));
	Facts.bSpineOrNeck = Name.StartsWith(TEXT("spine")) || Name.StartsWith(TEXT("neck"));
	Facts.bArmChain = Name.StartsWith(TEXT("clavicle")) || Name.StartsWith(TEXT("upperarm")) || Name.StartsWith(TEXT("lowerarm")) || Name.StartsWith(TEXT("hand"));
	Facts.bLegSegment = Name.StartsWith(TEXT("thigh_")) || Name.StartsWith(TEXT("calf_")) || Name.StartsWith(TEXT("foot_")) || Name.StartsWith(TEXT("ball_"));
	Facts.bFootPrefix = Name.StartsWith(TEXT("foot"));
	Facts.StartLimb = Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("upperarm_")) ? 1 : Name.StartsWith(TEXT("thigh_")) ? 2 : 0;
	Facts.StartTrunk = Name.StartsWith(TEXT("neck_")) || Name == TEXT("head") ? 6 :
		Name == TEXT("spine_03") || Name == TEXT("spine_04") || Name == TEXT("spine_05") ? 5 :
		Name == TEXT("spine_01") || Name == TEXT("spine_02") ? 4 : 0;
	return Facts;
}

void FSandboxBoneTable::Build(const FReferenceSkeleton& Skeleton)
{
	Reset();
	const int32 Count = Skeleton.GetNum();
	ByBone.Reserve(Count);
	IndexByName.Reserve(Count);
	for (int32 Bone = 0; Bone < Count; ++Bone)
	{
		const FName Name = Skeleton.GetBoneName(Bone);
		ByBone.Add(FSandboxBoneFacts::Of(Name));
		IndexByName.Add(Name, Bone);
	}
	NoName = FSandboxBoneFacts::Of(NAME_None);
}

void FSandboxBoneTable::Reset()
{
	ByBone.Reset();
	IndexByName.Reset();
	NoName = FSandboxBoneFacts::Of(NAME_None);
}

FSandboxBoneFacts FSandboxBoneTable::Of(FName Bone) const
{
	if (const int32* Index = IndexByName.Find(Bone))
	{
		return ByBone[*Index];
	}
	return Bone.IsNone() ? NoName : FSandboxBoneFacts::Of(Bone);
}

FSandboxBoneFacts FSandboxBoneTable::OfIndex(int32 MeshBoneIndex) const
{
	return ByBone.IsValidIndex(MeshBoneIndex) ? ByBone[MeshBoneIndex] : NoName;
}
