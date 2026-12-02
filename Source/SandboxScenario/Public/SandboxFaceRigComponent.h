#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SandboxFaceRigComponent.generated.h"

class FRigInstance;
class UPoseableMeshComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FSharedRigRuntimeContext;

/** One key of a face's expression over a scenario's time: the rig's raw controls (0 to 1) by name. */
struct FSandboxFaceKey
{
	double TimeS = 0.0;
	TMap<FString, double> Controls;
};

/**
 * A MetaHuman face posed by its own rig (RigLogic, from the face mesh's DNA) for what a scenario asks of it: controls such as
 * "CTRL_expressions_jawOpen" keyed over time, linear between keys. The face is a poseable copy of the mesh attached to the body
 * at its origin: every bone the body has is where the body's is, every other bone is the rig's (its neutral pose and what the
 * controls add) or the reference pose. Only for looking at a face (scenarios with "body.face_controls"): it touches no body, no
 * physics and nothing a run measures. In a session or any other scenario the face follows the body as an attached mesh does.
 */
UCLASS()
class SANDBOXSCENARIO_API USandboxFaceRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USandboxFaceRigComponent();
	virtual ~USandboxFaceRigComponent() override;

	/** False with a reason if the mesh has no rig (no DNA) or a control is not the rig's. */
	bool Init(USkeletalMeshComponent* InBody, USkeletalMesh* InFace, const TArray<FSandboxFaceKey>& InKeys, FString& OutError);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** The raw controls' values the keys give at a time. */
	void ControlsAt(double TimeS, TArray<float>& OutValues) const;

private:
	void Pose(double TimeS);

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY()
	TObjectPtr<UPoseableMeshComponent> Face;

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
