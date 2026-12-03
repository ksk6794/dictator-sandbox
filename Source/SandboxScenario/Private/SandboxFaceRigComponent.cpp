#include "SandboxFaceRigComponent.h"

#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "DNA.h"
#include "DNAAsset.h"
#include "DNAAssetUserData.h"
#include "DNAReader.h"
#include "Engine/SkeletalMesh.h"
#include "RigInstance.h"
#include "RigLogic.h"
#include "SharedRigRuntimeContext.h"

namespace
{
	// RigLogic's joint outputs: translation (3), rotation as a quaternion (4), scale (3), as FAnimNode_RigLogic reads them.
	constexpr int32 AttrsPerJoint = 10;

	FString CurveName(const FString& Control)
	{
		// The rig names a raw control "CTRL_expressions.jawOpen"; an animation's curve for it is "CTRL_expressions_jawOpen".
		return Control.Replace(TEXT("."), TEXT("_"));
	}
}

USandboxFaceRigComponent::USandboxFaceRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

USandboxFaceRigComponent::~USandboxFaceRigComponent()
{
	delete Instance;
}

bool USandboxFaceRigComponent::HasRig(USkeletalMesh* InFace)
{
	if (!InFace)
	{
		return false;
	}
	if (const UDNAAssetUserData* UserData = InFace->GetAssetUserData<UDNAAssetUserData>())
	{
		return UserData->DNAAsset != nullptr;
	}
	return InFace->GetAssetUserData<UDNAAsset>() != nullptr;
}

bool USandboxFaceRigComponent::Init(USkeletalMeshComponent* InBody, USkeletalMesh* InFace, const TArray<FSandboxFaceKey>& InKeys,
	FString& OutError)
{
	if (!InBody || !InFace || InKeys.IsEmpty())
	{
		OutError = TEXT("face rig: a body, a face mesh and at least one key are needed");
		return false;
	}
	if (const UDNAAssetUserData* UserData = InFace->GetAssetUserData<UDNAAssetUserData>())
	{
		if (UserData->DNAAsset)
		{
			Rig = UserData->DNAAsset->GetRigRuntimeContext();
		}
	}
	else if (UDNAAsset* Legacy = InFace->GetAssetUserData<UDNAAsset>())
	{
		Rig = Legacy->GetRigRuntimeContext();
	}
	if (!Rig.IsValid() || !Rig->RigLogic.IsValid() || !Rig->DNAReader.IsValid())
	{
		OutError = FString::Printf(TEXT("face rig: %s has no rig (no DNA, or its rig is not made)"), *InFace->GetName());
		return false;
	}
	const IDNAReader& Reader = *Rig->DNAReader;

	TMap<FString, int32> ControlIndex;
	for (uint16 Index = 0; Index < Reader.GetRawControlCount(); ++Index)
	{
		ControlIndex.Add(CurveName(Reader.GetRawControlName(Index)), Index);
	}
	TArray<FSandboxFaceKey> Keys = InKeys;
	Keys.StableSort([](const FSandboxFaceKey& A, const FSandboxFaceKey& B) { return A.TimeS < B.TimeS; });
	for (const FSandboxFaceKey& Key : Keys)
	{
		TArray<float>& Values = KeyValues.AddDefaulted_GetRef();
		Values.Init(0.0f, Reader.GetRawControlCount());
		for (const TPair<FString, double>& Control : Key.Controls)
		{
			const int32* Index = ControlIndex.Find(CurveName(Control.Key));
			if (!Index)
			{
				// Name the rig's controls that share the last word asked for, to find the right one.
				FString Word = CurveName(Control.Key);
				int32 Underscore = INDEX_NONE;
				if (Word.FindLastChar(TEXT('_'), Underscore))
				{
					Word = Word.RightChop(Underscore + 1);
				}
				TArray<FString> Like;
				for (const TPair<FString, int32>& Known : ControlIndex)
				{
					if (Known.Key.Contains(Word.Left(5)) && Like.Num() < 40)
					{
						Like.Add(Known.Key);
					}
				}
				OutError = FString::Printf(TEXT("face rig: '%s' is not a control of %s's rig (%d controls; like it: %s)"), *Control.Key,
					*InFace->GetName(), ControlIndex.Num(), *FString::Join(Like, TEXT(", ")));
				return false;
			}
			Values[*Index] = FMath::Clamp(static_cast<float>(Control.Value), 0.0f, 1.0f);
		}
		KeyTimes.Add(Key.TimeS);
	}

	Body = InBody;
	Face = NewObject<USkeletalMeshComponent>(GetOwner());
	Face->SetupAttachment(InBody);
	Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Face->SetGenerateOverlapEvents(false);
	Face->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Face->bEnableUpdateRateOptimizations = false;
	Face->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	// The MetaHuman face's own post-process blueprint (its rig with every control at 0) would pose it again, neutral.
	Face->SetDisablePostProcessBlueprint(true);
	Face->RegisterComponent();
	Face->SetSkeletalMeshAsset(InFace);
	Face->SetAnimInstanceClass(USandboxFacePoseInstance::StaticClass());
	// The face's pose is worked out in this component's tick, after the body's: the face evaluates after both.
	Face->AddTickPrerequisiteComponent(this);

	const FReferenceSkeleton& FaceBones = InFace->GetRefSkeleton();
	const FReferenceSkeleton& BodyBones = InBody->GetSkeletalMeshAsset()->GetRefSkeleton();
	TMap<FName, int32> JointIndex;
	for (uint16 Index = 0; Index < Reader.GetJointCount(); ++Index)
	{
		JointIndex.Add(FName(*Reader.GetJointName(Index)), Index);
	}
	BodyBone.Init(INDEX_NONE, FaceBones.GetNum());
	RigJoint.Init(INDEX_NONE, FaceBones.GetNum());
	for (int32 Bone = 0; Bone < FaceBones.GetNum(); ++Bone)
	{
		const FName Name = FaceBones.GetBoneName(Bone);
		BodyBone[Bone] = BodyBones.FindBoneIndex(Name);
		if (const int32* Joint = JointIndex.Find(Name))
		{
			RigJoint[Bone] = *Joint;
		}
	}

	delete Instance;
	Instance = new FRigInstance(Rig->RigLogic.Get());
	Instance->SetLOD(0);
	AddTickPrerequisiteComponent(InBody);
	Pose(0.0);
	return true;
}

void USandboxFaceRigComponent::ControlsAt(double TimeS, TArray<float>& OutValues) const
{
	OutValues = KeyValues[0];
	if (TimeS <= KeyTimes[0])
	{
		return;
	}
	for (int32 Key = 1; Key < KeyTimes.Num(); ++Key)
	{
		if (TimeS < KeyTimes[Key])
		{
			const double Alpha = (TimeS - KeyTimes[Key - 1]) / FMath::Max(KeyTimes[Key] - KeyTimes[Key - 1], 1e-6);
			for (int32 Index = 0; Index < OutValues.Num(); ++Index)
			{
				OutValues[Index] = FMath::Lerp(KeyValues[Key - 1][Index], KeyValues[Key][Index], static_cast<float>(Alpha));
			}
			return;
		}
	}
	OutValues = KeyValues.Last();
}

void USandboxFaceRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const double Now = GetWorld()->GetTimeSeconds();
	if (StartS < 0.0)
	{
		StartS = Now;
	}
	Pose(Now - StartS);
}

void USandboxFaceRigComponent::Pose(double TimeS)
{
	if (!Face || !Body || !Instance)
	{
		return;
	}
	TArray<float> Values;
	ControlsAt(TimeS, Values);
	TArrayView<float> Raw = Instance->GetRawControlValues();
	for (int32 Index = 0; Index < Raw.Num() && Index < Values.Num(); ++Index)
	{
		Raw[Index] = Values[Index];
	}
	FRigLogic& Logic = *Rig->RigLogic;
	Logic.CalculateMLControls(Instance);
	Logic.CalculateRBFControls(Instance);
	Logic.CalculatePSDControls(Instance);
	Logic.CalculateJoints(Instance);
	const TArrayView<const float> Delta = Instance->GetJointOutputs();
	const TArrayView<const float> Neutral = Logic.GetNeutralJointValues();

	USandboxFacePoseInstance* Anim = Cast<USandboxFacePoseInstance>(Face->GetAnimInstance());
	if (!Anim)
	{
		return;
	}
	const FReferenceSkeleton& FaceBones = Face->GetSkinnedAsset()->GetRefSkeleton();
	const TArray<FTransform>& RefPose = FaceBones.GetRefBonePose();
	const TArray<FTransform>& BodySpace = Body->GetComponentSpaceTransforms();
	TArray<FTransform> Space;
	Space.SetNum(FaceBones.GetNum());
	TArray<FTransform>& Local = Anim->Local;
	Local.SetNum(FaceBones.GetNum());
	for (int32 Bone = 0; Bone < FaceBones.GetNum(); ++Bone)
	{
		const int32 Parent = FaceBones.GetParentIndex(Bone);
		const FTransform ParentSpace = Parent == INDEX_NONE ? FTransform::Identity : Space[Parent];
		if (BodyBone[Bone] != INDEX_NONE && BodySpace.IsValidIndex(BodyBone[Bone]))
		{
			Space[Bone] = BodySpace[BodyBone[Bone]];
			Local[Bone] = Space[Bone].GetRelativeTransform(ParentSpace);
			continue;
		}
		if (RigJoint[Bone] != INDEX_NONE && (RigJoint[Bone] + 1) * AttrsPerJoint <= Neutral.Num())
		{
			const float* N = Neutral.GetData() + RigJoint[Bone] * AttrsPerJoint;
			const float* D = Delta.GetData() + RigJoint[Bone] * AttrsPerJoint;
			Local[Bone] = FTransform(FQuat(N[3], N[4], N[5], N[6]) * FQuat(D[3], D[4], D[5], D[6]),
				FVector(N[0] + D[0], N[1] + D[1], N[2] + D[2]), FVector(N[7] + D[7], N[8] + D[8], N[9] + D[9]));
		}
		else
		{
			Local[Bone] = RefPose[Bone];
		}
		Space[Bone] = Local[Bone] * ParentSpace;
	}
}

void FSandboxFacePoseProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const USandboxFacePoseInstance* Instance = Cast<USandboxFacePoseInstance>(InAnimInstance))
	{
		Local = Instance->Local;
	}
}

bool FSandboxFacePoseProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose();
	const FBoneContainer& Container = Output.Pose.GetBoneContainer();
	for (int32 Bone = 0; Bone < Local.Num(); ++Bone)
	{
		const FCompactPoseBoneIndex Index = Container.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bone));
		if (Index != INDEX_NONE)
		{
			Output.Pose[Index] = Local[Bone];
		}
	}
	return true;
}

FAnimInstanceProxy* USandboxFacePoseInstance::CreateAnimInstanceProxy()
{
	return new FSandboxFacePoseProxy(this);
}

void USandboxFacePoseInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}
