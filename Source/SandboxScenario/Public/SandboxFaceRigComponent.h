#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Components/ActorComponent.h"
#include "SandboxFaceRigComponent.generated.h"

class FRigInstance;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FSharedRigRuntimeContext;

/** One key of a face's expression over a scenario's time: the rig's raw controls (0 to 1) by name. */
struct FSandboxFaceKey
{
	double TimeS = 0.0;
	TMap<FString, double> Controls;
};

/** The face's pose for the frame, as each bone's transform relative to its parent (by the mesh's bone index), copied in PreUpdate. */
struct FSandboxFacePoseProxy : public FAnimInstanceProxy
{
	FSandboxFacePoseProxy() = default;
	explicit FSandboxFacePoseProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	TArray<FTransform> Local;
};

/** A native animation instance that gives its mesh the pose USandboxFaceRigComponent worked out (no Animation Blueprint). */
UCLASS(Transient)
class SANDBOXSCENARIO_API USandboxFacePoseInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Each bone's transform relative to its parent, by the mesh's bone index; empty: the reference pose. */
	TArray<FTransform> Local;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};

/**
 * A MetaHuman face posed by its own rig (RigLogic, from the face mesh's DNA) for what a scenario asks of it: controls such as
 * "CTRL_expressions_jawOpen" keyed over time, linear between keys. The face is a copy of the mesh attached to the body at its
 * origin, a skeletal mesh posed through USandboxFacePoseInstance (so that a groom binds to it as to any face): every bone the body has is where the body's is, every other bone is the rig's (its neutral pose and what the
 * controls add) or the reference pose. Every attached face with a rig is posed by one (FScenarioStage::SpawnBody), at rest with
 * the tuning's face.* controls and a scenario's "body.face_controls" added to them (decision 278): it touches no body, no physics
 * and nothing a run measures (the bones hash is the body mesh's).
 */
UCLASS()
class SANDBOXSCENARIO_API USandboxFaceRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USandboxFaceRigComponent();
	virtual ~USandboxFaceRigComponent() override;

	/** Whether a mesh has a rig this component can pose it by (a MetaHuman face's DNA). */
	static bool HasRig(USkeletalMesh* InFace);

	/** False with a reason if the mesh has no rig (no DNA) or a control is not the rig's. */
	bool Init(USkeletalMeshComponent* InBody, USkeletalMesh* InFace, const TArray<FSandboxFaceKey>& InKeys, FString& OutError);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The raw controls' values the keys give at a time. */
	void ControlsAt(double TimeS, TArray<float>& OutValues) const;

	/** The posed face, for what attaches to it (a groom). */
	USkeletalMeshComponent* GetFace() const { return Face; }

private:
	void Pose(double TimeS);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Face;

	TSharedPtr<FSharedRigRuntimeContext> Rig;
	FRigInstance* Instance = nullptr;
	/** Per key, per raw control of the rig: its value (unset controls 0). */
	TArray<TArray<float>> KeyValues;
	TArray<double> KeyTimes;
	/** Per bone of the face: the body's bone of that name, or INDEX_NONE. */
	TArray<int32> BodyBone;
	/** Per bone of the face: the rig's joint of that name, or INDEX_NONE. */
	TArray<int32> RigJoint;
	double StartS = -1.0;
};
