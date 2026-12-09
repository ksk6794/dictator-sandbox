#include "ScenarioStage.h"

#include "SandboxPropComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicMesh/MeshNormals.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UDynamicMesh.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "IXRTrackingSystem.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "SandboxBodyController.h"
#include "SandboxBodyTuning.h"
#include "SandboxCore.h"
#include "SandboxDynamicResolution.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxFaceRigComponent.h"
#include "SandboxInteractionTuning.h"
#include "SandboxJson.h"
#include "SandboxParamStore.h"
#include "SandboxShapes.h"
#include "SandboxRagdollActor.h"
#include "ScenarioSpec.h"
#include "StereoRendering.h"

namespace
{
	// How the character's parts cast the lamp's shadow, a choice of drawing alone. 0: each part of its own (the body, the face,
	// the clothes and each groom: five projections an eye). 1: the parts as one group, one projection. 2: as 1, and the grooms
	// cast none. Read once, when a body is made. docs/headset-performance.md.
	TAutoConsoleVariable<int32> CVarCharacterShadow(TEXT("sandbox.CharacterShadow"), 0,
		TEXT("0: every part of the character casts its own shadow; 1: the parts as one group; 2: as 1, the grooms cast none."));

	/**
	 * The face at rest (the tuning's face.*, decision 278) added to every key of a face's controls, each control within the rig's
	 * 0 to 1: the eyes turned up and the upper lids raised, on both sides. And the tuning's shares of the rig's wrinkle maps
	 * (face.wrinkle_*, F1 of docs/face.md).
	 */
	/**
	 * The correctives Specs/face/lid_close.json has for a face mesh, by its name (F4 of docs/face.md); none for a face the spec
	 * does not name. {"faces": {"<mesh>": [{"control": ..., "keys": [{"at": 1.0, "joints": {"<joint>": [x, y, z]}}]}]}}.
	 */
	/** The named expressions of Specs/face/expressions.json and their layers (F6 of docs/face.md). */
	bool LoadFaceExpressions(TArray<FString>& OutLayers, TMap<FString, FSandboxFaceExpression>& OutExpressions, FString& OutError)
	{
		const FString File = FPaths::Combine(FPaths::ProjectDir(), TEXT("Specs"), TEXT("face"), TEXT("expressions.json"));
		TSharedPtr<FJsonObject> Root;
		if (!SandboxJson::LoadObject(File, Root, OutError))
		{
			return false;
		}
		const TSharedPtr<FJsonObject>* Expressions = nullptr;
		if (!Root->TryGetStringArrayField(TEXT("layers"), OutLayers) || OutLayers.IsEmpty() || !Root->TryGetObjectField(TEXT("expressions"), Expressions))
		{
			OutError = FString::Printf(TEXT("'%s' needs \"layers\", names in order, and \"expressions\""), *File);
			return false;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Named : (*Expressions)->Values)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			const TSharedPtr<FJsonObject>* Controls = nullptr;
			FSandboxFaceExpression Expression;
			if (!Named.Value.IsValid() || !Named.Value->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("layer"), Expression.Layer) ||
				!(*Entry)->TryGetObjectField(TEXT("controls"), Controls))
			{
				OutError = FString::Printf(TEXT("'%s': expression '%s' needs \"layer\" and \"controls\""), *File, *Named.Key);
				return false;
			}
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Control : (*Controls)->Values)
			{
				double Value = 0.0;
				if (!Control.Value.IsValid() || !Control.Value->TryGetNumber(Value) || Value < 0.0 || Value > 1.0)
				{
					OutError = FString::Printf(TEXT("'%s': expression '%s': control '%s' needs a number from 0 to 1"), *File, *Named.Key, *Control.Key);
					return false;
				}
				Expression.Controls.Add(Control.Key, Value);
			}
			// F14: a flush of the skin with the expression, when it names one.
			if ((*Entry)->HasField(TEXT("flush")) && (!(*Entry)->TryGetNumberField(TEXT("flush"), Expression.Flush) || Expression.Flush < 0.0 || Expression.Flush > 1.0))
			{
				OutError = FString::Printf(TEXT("'%s': expression '%s': \"flush\" needs a number from 0 to 1"), *File, *Named.Key);
				return false;
			}
			OutExpressions.Add(Named.Key, MoveTemp(Expression));
		}
		return true;
	}

	bool LoadFaceCorrectives(const USkeletalMesh& Face, TArray<FSandboxFaceCorrective>& OutCorrectives, FString& OutError)
	{
		const FString File = FPaths::Combine(FPaths::ProjectDir(), TEXT("Specs"), TEXT("face"), TEXT("lid_close.json"));
		TSharedPtr<FJsonObject> Root;
		if (!SandboxJson::LoadObject(File, Root, OutError))
		{
			return false;
		}
		const TSharedPtr<FJsonObject>* Faces = nullptr;
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
		if (!Root->TryGetObjectField(TEXT("faces"), Faces) || !(*Faces)->TryGetArrayField(Face.GetName(), Entries))
		{
			return true;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Entries)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* Keys = nullptr;
			FSandboxFaceCorrective& Corrective = OutCorrectives.AddDefaulted_GetRef();
			if (!Value->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("control"), Corrective.Control) ||
				!(*Entry)->TryGetArrayField(TEXT("keys"), Keys))
			{
				OutError = FString::Printf(TEXT("'%s': an entry of '%s' needs \"control\" and \"keys\""), *File, *Face.GetName());
				return false;
			}
			for (const TSharedPtr<FJsonValue>& KeyValue : *Keys)
			{
				const TSharedPtr<FJsonObject>* KeyObject = nullptr;
				const TSharedPtr<FJsonObject>* Joints = nullptr;
				FSandboxFaceCorrective::FKey& Key = Corrective.Keys.AddDefaulted_GetRef();
				if (!KeyValue->TryGetObject(KeyObject) || !(*KeyObject)->TryGetNumberField(TEXT("at"), Key.At) ||
					!(*KeyObject)->TryGetObjectField(TEXT("joints"), Joints))
				{
					OutError = FString::Printf(TEXT("'%s': a key of '%s' needs \"at\" and \"joints\""), *File, *Corrective.Control);
					return false;
				}
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Joint : (*Joints)->Values)
				{
					FVector Offset;
					if (!SandboxJson::TryGetVector(*Joints, Joint.Key, Offset))
					{
						OutError = FString::Printf(TEXT("'%s': joint '%s' needs three numbers"), *File, *Joint.Key);
						return false;
					}
					Key.Offsets.Add(FName(*Joint.Key), Offset);
				}
			}
		}
		return true;
	}

	bool AddFaceRest(TArray<FSandboxFaceKey>& Keys, FSandboxFaceMapShares& OutShares, double& OutLidClose, double& OutBlendS,
		FSandboxFaceLifeTuning& OutLife, FSandboxFaceReactTuning& OutReact, FSandboxFaceSkinTuning& OutSkin, FString& OutError)
	{
		FSandboxParamStore& Params = FSandboxParamStore::Get();
		FSandboxBodyTuning Tuning;
		if (!Params.EnsureLoaded(OutError) || !FSandboxBodyTuning::FromParams(Params, FString(), Tuning, OutError))
		{
			return false;
		}
		OutShares.All = Tuning.Face.WrinkleMaps;
		OutShares.Lids = Tuning.Face.WrinkleLids;
		OutShares.Brows = Tuning.Face.WrinkleBrows;
		OutShares.Cheeks = Tuning.Face.WrinkleCheeks;
		OutShares.Mouth = Tuning.Face.WrinkleMouth;
		OutShares.Neck = Tuning.Face.WrinkleNeck;
		OutLidClose = Tuning.Face.LidClose;
		OutBlendS = Tuning.Face.BlendS;
		OutLife.Blink = Tuning.Face.Blink;
		OutLife.BlinkMinS = Tuning.Face.BlinkMinS;
		OutLife.BlinkMaxS = Tuning.Face.BlinkMaxS;
		OutLife.BlinkCloseS = Tuning.Face.BlinkCloseS;
		OutLife.BlinkHoldS = Tuning.Face.BlinkHoldS;
		OutLife.BlinkOpenS = Tuning.Face.BlinkOpenS;
		OutLife.Gaze = Tuning.Face.Gaze;
		OutLife.GazeSpeedDps = Tuning.Face.GazeSpeedDps;
		OutLife.GazeMaxYawDeg = Tuning.Face.GazeMaxYawDeg;
		OutLife.GazeMaxPitchDeg = Tuning.Face.GazeMaxPitchDeg;
		OutLife.GazeViewerCm = Tuning.Face.GazeViewerCm;
		OutLife.PupilAim = Tuning.Face.PupilAim;
		OutLife.LidFollow = Tuning.Face.LidFollow;
		OutLife.LidFollowDeg = Tuning.Face.LidFollowDeg;
		OutLife.LidFollowUpper = Tuning.Face.LidFollowUpper;
		OutLife.LidFollowWiden[0] = Tuning.Face.LidFollowWidenL;
		OutLife.LidFollowWiden[1] = Tuning.Face.LidFollowWidenR;
		OutLife.LidFollowLower[0] = Tuning.Face.LidFollowLowerL;
		OutLife.LidFollowLower[1] = Tuning.Face.LidFollowLowerR;
		OutLife.Darts = Tuning.Face.Darts;
		OutLife.DartMinS = Tuning.Face.DartMinS;
		OutLife.DartMaxS = Tuning.Face.DartMaxS;
		OutLife.DartDeg = Tuning.Face.DartDeg;
		OutReact.React = Tuning.Face.React;
		OutReact.PainFromNs = Tuning.Face.PainFromNs;
		OutReact.PainFullNs = Tuning.Face.PainFullNs;
		OutReact.PainLeast = Tuning.Face.PainLeast;
		OutReact.PainHoldS = Tuning.Face.PainHoldS;
		OutReact.PainFadeS = Tuning.Face.PainFadeS;
		OutReact.BlowShutS = Tuning.Face.BlowShutS;
		OutReact.WinceS = Tuning.Face.WinceS;
		OutReact.Effort = Tuning.Face.Effort;
		OutSkin.Flush = Tuning.Face.Flush;
		OutSkin.FlushColour = FLinearColor(static_cast<float>(Tuning.Face.FlushRed), static_cast<float>(Tuning.Face.FlushGreen), static_cast<float>(Tuning.Face.FlushBlue), 1.0f);
		OutSkin.RiseS = Tuning.Face.FlushRiseS;
		OutSkin.FallS = Tuning.Face.FlushFallS;
		const TPair<const TCHAR*, double> Rest[] = {
			{TEXT("CTRL_expressions_eyeLookUpL"), Tuning.Face.EyeLookUp}, {TEXT("CTRL_expressions_eyeLookUpR"), Tuning.Face.EyeLookUp},
			{TEXT("CTRL_expressions_eyeWidenL"), Tuning.Face.EyeWiden}, {TEXT("CTRL_expressions_eyeWidenR"), Tuning.Face.EyeWiden}};
		for (FSandboxFaceKey& Key : Keys)
		{
			for (const TPair<const TCHAR*, double>& Control : Rest)
			{
				if (Control.Value != 0.0)
				{
					double& Value = Key.Controls.FindOrAdd(Control.Key);
					Value = FMath::Clamp(Value + Control.Value, 0.0, 1.0);
				}
			}
		}
		return true;
	}
}

bool FScenarioStage::IsStereo()
{
	return GEngine && GEngine->XRSystem.IsValid() && GEngine->StereoRenderingDevice.IsValid() && GEngine->StereoRenderingDevice->IsStereoEnabled();
}

void FScenarioStage::KeepSolverInStep(UWorld& World)
{
	FPhysScene* Scene = World.GetPhysicsScene();
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!Solver)
	{
		return;
	}
	// On the physics thread, before every substep. Each blocking call waits for the rebuild that is under way and
	// takes its result in; the second starts no new one, so the step's own look at the task finds it done, every
	// time, and nothing is left running that the next step could find either done or not.
	Solver->AddPreAdvanceCallback(FSolverPreAdvance::FDelegate::CreateLambda([Solver](Chaos::FReal)
	{
		Chaos::FPBDRigidsEvolution* Evolution = Solver->GetEvolution();
		Evolution->SetCanStartAsyncTasks(true);
		Evolution->ComputeIntermediateSpatialAcceleration(/*bBlock*/ true);
		Evolution->ComputeIntermediateSpatialAcceleration(/*bBlock*/ true);
		Evolution->SetCanStartAsyncTasks(false);
		Evolution->ComputeIntermediateSpatialAcceleration(/*bBlock*/ true);
	}));
}

ACameraActor* FScenarioStage::SpawnEnvironment(UWorld& World, const FScenarioSpec& Spec, bool bSpawnCamera)
{
	KeepSolverInStep(World);

	// A scenario map brings its own floor and lighting; only the camera is added.
	const bool bOwnMap = !Spec.MapPath.IsEmpty();
	if (bOwnMap && !World.GetOutermost()->GetName().EndsWith(FPackageName::GetShortName(Spec.MapPath)))
	{
		UE_LOG(LogSandbox, Warning, TEXT("Scenario asks for map '%s' but the loaded world is '%s'"), *Spec.MapPath, *World.GetOutermost()->GetName());
	}

	if (!bOwnMap)
	{
		// Floor: a 20 m x 20 m slab whose top face is at z = 0.
		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			AStaticMeshActor* Floor = World.SpawnActor<AStaticMeshActor>(FVector(0.0, 0.0, -50.0), FRotator::ZeroRotator);
			Floor->SetMobility(EComponentMobility::Movable);
			Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Floor->SetActorScale3D(FVector(20.0, 20.0, 1.0));
		}
		else
		{
			UE_LOG(LogSandbox, Warning, TEXT("Scenario: floor mesh /Engine/BasicShapes/Cube not found; the body will fall forever"));
		}
	}

	if (!FApp::CanEverRender())
	{
		return nullptr;
	}

	ACameraActor* Camera = nullptr;
	if (bSpawnCamera)
	{
		FVector CameraLocation = Spec.bHasCamera ? Spec.CameraLocationCm : FVector(-420.0, 260.0, 170.0);
		const FVector LookAt = Spec.bHasCamera ? Spec.CameraLookAtCm : FVector(0.0, 0.0, 50.0);
		FRotator CameraRotation = (LookAt - CameraLocation).Rotation();
		if (IsStereo())
		{
			// In the headset the camera actor is the tracking origin: on the floor, level, facing the target.
			// A pitched or raised origin would tilt or lift the whole world for the wearer.
			GEngine->XRSystem->SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
			CameraLocation.Z = 0.0;
			CameraRotation = FRotator(0.0, CameraRotation.Yaw, 0.0);
		}
		Camera = World.SpawnActor<ACameraActor>(CameraLocation, CameraRotation);
		if (Camera && Spec.CameraFovDeg > 0.0 && !IsStereo())
		{
			Camera->GetCameraComponent()->SetFieldOfView(static_cast<float>(Spec.CameraFovDeg));
		}
	}
	if (bOwnMap)
	{
		return Camera;
	}

	// Rendered runs without a map: two lights, so screenshots show the result.
	ADirectionalLight* Key = World.SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-50.0, -30.0, 0.0));
	Key->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Key->GetLightComponent()->SetIntensity(6.0f);

	ADirectionalLight* Fill = World.SpawnActor<ADirectionalLight>(FVector(0.0, 0.0, 500.0), FRotator(-30.0, 150.0, 0.0));
	Fill->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Fill->GetLightComponent()->SetIntensity(2.0f);
	Fill->GetLightComponent()->SetCastShadows(false);
	return Camera;
}

ASandboxRagdollActor* FScenarioStage::SpawnBody(UWorld& World, const FScenarioSpec& Spec, FString& OutError)
{
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Spec.MeshPath);
	if (!Mesh)
	{
		OutError = FString::Printf(TEXT("Cannot load skeletal mesh '%s'"), *Spec.MeshPath);
		return nullptr;
	}

	UPhysicsAsset* PhysicsAssetOverride = nullptr;
	if (!Spec.PhysicsAssetPath.IsEmpty())
	{
		PhysicsAssetOverride = LoadObject<UPhysicsAsset>(nullptr, *Spec.PhysicsAssetPath);
		if (!PhysicsAssetOverride)
		{
			OutError = FString::Printf(TEXT("Cannot load physics asset '%s'"), *Spec.PhysicsAssetPath);
			return nullptr;
		}
	}

	ASandboxRagdollActor* Ragdoll = World.SpawnActor<ASandboxRagdollActor>(Spec.SpawnLocationCm, Spec.SpawnRotation);
	if (!Ragdoll)
	{
		OutError = TEXT("Failed to spawn the ragdoll actor");
		return nullptr;
	}
	const auto Fail = [Ragdoll]() -> ASandboxRagdollActor*
	{
		Ragdoll->Destroy();
		return nullptr;
	};
	if (!Ragdoll->InitBody(Mesh, PhysicsAssetOverride, Spec.bSimulate, OutError))
	{
		return Fail();
	}

	bool bFaceRigged = false;
	// What a groom may attach to: each attached mesh's component (the posed face's for the rigged one).
	TMap<const USkeletalMesh*, USkeletalMeshComponent*> AttachedComponents;
	for (const FString& Path : Spec.AttachedMeshPaths)
	{
		USkeletalMesh* Attached = LoadObject<USkeletalMesh>(nullptr, *Path);
		if (!Attached)
		{
			OutError = FString::Printf(TEXT("Cannot load attached mesh '%s'"), *Path);
			return Fail();
		}
		// The first attached mesh with FaceMesh in its path is posed by its own rig instead of following the body, when the scenario
		// asks for "body.face_controls", or when it has a rig and something may draw it (a headless run has nothing to see, and its
		// rig every frame cost the suite a sixth of its time): at rest with the tuning's face.* controls, the scenario's added to
		// them (decision 278).
		const bool bFaceSeen = FApp::CanEverRender() && USandboxFaceRigComponent::HasRig(Attached);
		if (!bFaceRigged && Path.Contains(TEXT("FaceMesh")) && (!Spec.FaceKeys.IsEmpty() || bFaceSeen))
		{
			TArray<FSandboxFaceKey> Keys = Spec.FaceKeys;
			if (Keys.IsEmpty())
			{
				Keys.AddDefaulted();
			}
			FSandboxFaceMapShares MapShares;
			double LidClose = 0.0;
			double BlendS = 0.0;
			FSandboxFaceLifeTuning Life;
			FSandboxFaceReactTuning React;
			FSandboxFaceSkinTuning Skin;
			TArray<FSandboxFaceCorrective> Correctives;
			TArray<FString> ExpressionLayers;
			TMap<FString, FSandboxFaceExpression> Expressions;
			if (!AddFaceRest(Keys, MapShares, LidClose, BlendS, Life, React, Skin, OutError) ||
				(LidClose > 0.0 && !LoadFaceCorrectives(*Attached, Correctives, OutError)) ||
				!LoadFaceExpressions(ExpressionLayers, Expressions, OutError))
			{
				return Fail();
			}
			USandboxFaceRigComponent* Face = NewObject<USandboxFaceRigComponent>(Ragdoll);
			Face->RegisterComponent();
			Face->SetMapShares(MapShares);
			Face->SetCorrectives(Correctives, LidClose);
			Face->SetExpressions(ExpressionLayers, Expressions, BlendS);
			// The face's own blinks by the run's seed; a session gives its characters its own seed after this (SetLifeSeed).
			Face->SetLife(Life, Spec.Seed);
			Face->SetReact(React);
			Face->SetSkin(Skin);
			if (!Face->Init(Ragdoll->GetBodyMesh(), Attached, Keys, OutError))
			{
				return Fail();
			}
			AttachedComponents.Add(Attached, Face->GetFace());
			bFaceRigged = true;
			continue;
		}
		AttachedComponents.Add(Attached, Ragdoll->AddAttachedMesh(Attached));
	}
	for (const FScenarioSpec::FGroom& Entry : Spec.AttachedGrooms)
	{
		const FString& Path = Entry.Binding;
		UGroomBindingAsset* Binding = LoadObject<UGroomBindingAsset>(nullptr, *Path);
		UGroomAsset* GroomAsset = Binding ? Binding->GetGroom() : nullptr;
		USkeletalMeshComponent* const* Parent = Binding ? AttachedComponents.Find(Binding->GetTargetSkeletalMesh()) : nullptr;
		if (!GroomAsset || !Parent || !*Parent)
		{
			OutError = FString::Printf(TEXT("Cannot attach groom '%s': %s"), *Path, !Binding ? TEXT("no binding asset there")
				: !GroomAsset ? TEXT("its binding names no groom") : TEXT("the mesh it was bound to is not among 'body.attached_meshes'"));
			return Fail();
		}
		UGroomComponent* Groom = NewObject<UGroomComponent>(Ragdoll);
		Groom->SetupAttachment(*Parent);
		Groom->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Groom->SetGroomAsset(GroomAsset, Binding);
		// Its strands at every distance: by the screen size alone a groom goes over to its far levels, which the MetaHuman's haircut
		// leaves empty, and a body 6 m from the camera was drawn bald (the run shoved into the back, decision 271). Drawing only.
		Groom->SetForcedLOD(0);
		for (int32 Slot = 0; Slot < Entry.Materials.Num(); ++Slot)
		{
			UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Entry.Materials[Slot]);
			if (!Material)
			{
				OutError = FString::Printf(TEXT("Cannot load the groom's material '%s'"), *Entry.Materials[Slot]);
				return Fail();
			}
			Groom->SetMaterial(Slot, Material);
		}
		Groom->SetCastShadow(CVarCharacterShadow.GetValueOnGameThread() < 2);
		Groom->RegisterComponent();
	}
	FSandboxDynamicResolution::InstallIfAsked();
	if (CVarCharacterShadow.GetValueOnGameThread() >= 1)
	{
		Ragdoll->GetBodyMesh()->bLightAttachmentsAsGroup = true;
		Ragdoll->GetBodyMesh()->MarkRenderStateDirty();
		TInlineComponentArray<UPrimitiveComponent*> Parts(Ragdoll);
		for (UPrimitiveComponent* Part : Parts)
		{
			Part->MarkRenderStateDirty();
		}
	}
	if (!Spec.FaceKeys.IsEmpty() && !bFaceRigged)
	{
		OutError = TEXT("'body.face_controls' needs a face among 'body.attached_meshes' (a path with FaceMesh in it)");
		return Fail();
	}

	if (Spec.Control == EScenarioBodyControl::Active)
	{
		// The body's tuning: the files of Config/Tuning (or -TuningDir=), with -Tune="name=value,..." on
		// top for this run only. Both are read by the store.
		FSandboxParamStore& Params = FSandboxParamStore::Get();
		if (!Params.EnsureLoaded(OutError) || !Ragdoll->StartActiveControl(Params, OutError))
		{
			return Fail();
		}
	}
	return Ragdoll;
}

void FScenarioStage::TellBodyOfHolds(const ASandboxEffectorRig* Rig, ASandboxRagdollActor* Body)
{
	USandboxBodyController* Controller = Body ? Body->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}
	TArray<FSandboxBodyHold, TInlineAllocator<2>> Holds;
	if (Rig)
	{
		for (const USandboxEffectorComponent* Effector : Rig->GetEffectors())
		{
			if (Effector && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Body->GetBodyMesh())
			{
				FSandboxBodyHold& Hold = Holds.AddDefaulted_GetRef();
				Hold.Holder = Effector->GetId();
				Hold.Bone = Effector->GetGrabbedBone();
				Hold.ForceN = Effector->GetGrabForceN();
				Hold.PullN = Effector->GetGrabPullN();
				Hold.PointCm = Effector->GetHandTransform().GetLocation();
			}
		}
	}
	// Told also when nothing is held: that is how the body learns that a hold has ended.
	if (Holds.Num() > 0 || Controller->GetHolds().Num() > 0)
	{
		Controller->TellHolds(Holds);
	}
}

void FScenarioStage::FeedBody(const ASandboxEffectorRig* Rig, ASandboxRagdollActor* Body, bool bPerception, TConstArrayView<TObjectPtr<AActor>> Things,
	const FSandboxSeen* Viewer, bool bHandsSeen)
{
	TellBodyOfHolds(Rig, Body);
	const ASandboxEffectorRig* Seen = bHandsSeen ? Rig : nullptr;
	if (bPerception || Viewer || Seen)
	{
		TellBodyWhatMoves(Seen, bPerception ? Things : TConstArrayView<TObjectPtr<AActor>>(), Body,
			Viewer ? TConstArrayView<FSandboxSeen>(Viewer, 1) : TConstArrayView<FSandboxSeen>(), /*bViewersOnly*/ !bPerception);
	}
}

void FScenarioStage::TellBodyWhatMoves(const ASandboxEffectorRig* Rig, TConstArrayView<TObjectPtr<AActor>> Props, ASandboxRagdollActor* Body,
	TConstArrayView<FSandboxSeen> Viewers, bool bViewersOnly)
{
	USandboxBodyController* Controller = Body ? Body->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}
	TArray<FSandboxSeen, TInlineAllocator<8>> Seen;
	if (Rig)
	{
		for (const USandboxEffectorComponent* Effector : Rig->GetEffectors())
		{
			// A body that does not perceive is told of the player (the capsule, R10, step 1) and of the player's hands with their grips
			// (R10, step 8's rest: give_hand reaches for an open one; without perception nothing else reads them), never of the kicking foot
			// or the things.
			if (!Effector || (bViewersOnly && Effector->GetId().ToString().StartsWith(TEXT("foot"))))
			{
				continue;
			}
			FSandboxSeen& Thing = Seen.AddDefaulted_GetRef();
			Thing.Name = Effector->GetId();
			Thing.LocationCm = Effector->GetHandTransform().GetLocation();
			Thing.VelocityCmS = Effector->GetHandVelocity();
			if (Effector->GetId() == SandboxEffectors::Body)
			{
				// The player's own body is no hand coming at the body: it is the player, a viewer (R10, step 1), which N5's perception
				// does not judge.
				Thing.Kind = ESandboxSeenKind::Viewer;
			}
			else if (Effector->GetId().ToString().StartsWith(TEXT("foot")))
			{
				Thing.Kind = ESandboxSeenKind::Foot;
			}
			else
			{
				// R10, step 1: a hand with its grip as its target has it (open or a fist).
				Thing.Kind = ESandboxSeenKind::Hand;
				Thing.Grip = Effector->GetTarget().Grip;
			}
		}
	}
	Seen.Append(Viewers.GetData(), Viewers.Num());
	for (const TObjectPtr<AActor>& Prop : Props)
	{
		const UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
		if (Box)
		{
			FSandboxSeen& Thing = Seen.AddDefaulted_GetRef();
			Thing.Name = Prop->GetFName();
			Thing.Kind = ESandboxSeenKind::Thing;
			Thing.LocationCm = Box->GetComponentLocation();
			Thing.VelocityCmS = Box->GetPhysicsLinearVelocity();
			Thing.RadiusCm = Box->Bounds.SphereRadius;
		}
	}
	Controller->TellSeen(Seen);
}

namespace
{
	// The look of a turned thing (decision 495): a surface of revolution round its x, LatheSides round, with a flat cap at each end.
	constexpr int32 LatheSides = 32;

	void MakeLatheVisual(AActor& Actor, UPrimitiveComponent& Body, const FScenarioProp& Prop)
	{
		UDynamicMeshComponent* Visual = NewObject<UDynamicMeshComponent>(&Actor, TEXT("Visual"));
		Visual->SetupAttachment(&Body);
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Visual->SetGenerateOverlapEvents(false);
		Visual->GetDynamicMesh()->EditMesh([&Prop](UE::Geometry::FDynamicMesh3& Mesh)
		{
			Mesh.Clear();
			const int32 Rings = Prop.ProfileCm.Num();
			TArray<int32> Ids;
			for (const FVector2D& Point : Prop.ProfileCm)
			{
				for (int32 Side = 0; Side < LatheSides; ++Side)
				{
					const double Angle = 2.0 * UE_DOUBLE_PI * Side / LatheSides;
					Ids.Add(Mesh.AppendVertex(FVector3d(Point.X, Point.Y * FMath::Cos(Angle), Point.Y * FMath::Sin(Angle))));
				}
			}
			for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
			{
				for (int32 Side = 0; Side < LatheSides; ++Side)
				{
					const int32 Next = (Side + 1) % LatheSides;
					const int32 A = Ids[Ring * LatheSides + Side], B = Ids[Ring * LatheSides + Next];
					const int32 C = Ids[(Ring + 1) * LatheSides + Side], D = Ids[(Ring + 1) * LatheSides + Next];
					// Faces outward: the profile's x falls from the knob toward the far end.
					Mesh.AppendTriangle(A, B, C);
					Mesh.AppendTriangle(B, D, C);
				}
			}
			for (int32 End = 0; End < 2; ++End)
			{
				const int32 Ring = End == 0 ? 0 : Rings - 1;
				const int32 Centre = Mesh.AppendVertex(FVector3d(Prop.ProfileCm[Ring].X, 0.0, 0.0));
				for (int32 Side = 0; Side < LatheSides; ++Side)
				{
					const int32 A = Ids[Ring * LatheSides + Side], B = Ids[Ring * LatheSides + (Side + 1) % LatheSides];
					if (End == 0)
					{
						Mesh.AppendTriangle(Centre, B, A);
					}
					else
					{
						Mesh.AppendTriangle(Centre, A, B);
					}
				}
			}
			Mesh.EnableAttributes();
			UE::Geometry::FMeshNormals::InitializeOverlayToPerVertexNormals(Mesh.Attributes()->PrimaryNormals(), false);
		});
		if (UMaterialInterface* Basic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Basic, Visual);
			if (Prop.Color.IsSet())
			{
				Material->SetVectorParameterValue(TEXT("Color"), Prop.Color.GetValue());
			}
			Material->SetScalarParameterValue(TEXT("Roughness"), static_cast<float>(Prop.Roughness));
			Visual->SetMaterial(0, Material);
		}
		Visual->RegisterComponent();
	}
}

TArray<AActor*> FScenarioStage::SpawnProps(UWorld& World, const FScenarioSpec& Spec)
{
	TArray<AActor*> Props;
	UStaticMesh* Cube = Spec.Props.Num() > 0 ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")) : nullptr;
	// A thing's own surface (tools.props.surface; item 5 of the owner's list of 8 December 2026, the bounce and the roll).
	bool bOwnSurface = false;
	if (Spec.Props.Num() > 0)
	{
		FSandboxParamStore& Params = FSandboxParamStore::Get();
		FSandboxInteractionTuning Tuning;
		FString TuningError;
		if (Params.EnsureLoaded(TuningError) && FSandboxInteractionTuning::FromParams(Params, Tuning, TuningError))
		{
			bOwnSurface = Tuning.Tools.PropsSurface > 0.5;
		}
		else
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: the props' tuning cannot be read (%s)"), *TuningError);
		}
	}
	for (const FScenarioProp& Prop : Spec.Props)
	{
		// A box component is the body, as a sphere component is a hand's: a static mesh component with one
		// of the engine's basic shapes did not become a simulating body here. The mesh is only looked at.
		FActorSpawnParameters Params;
		// "Prop_<name>", which is what a hand that touches or holds it reports; another name only if that one is taken.
		const FName Wanted(*FString::Printf(TEXT("Prop_%s"), *Prop.Name.ToString()));
		Params.Name = FindObjectFast<UObject>(World.GetCurrentLevel(), Wanted) ? MakeUniqueObjectName(World.GetCurrentLevel(), AActor::StaticClass(), Wanted) : Wanted;
		AActor* Actor = World.SpawnActor<AActor>(AActor::StaticClass(), FTransform(Prop.Rotation, Prop.LocationCm), Params);
		// A thing made of boxes is one body with several shapes (USandboxPropComponent); a thing of one box is a box component.
		const bool bTurned = Prop.ProfileCm.Num() > 1;
		const bool bMany = Prop.Boxes.Num() > 0 || bTurned;
		UPrimitiveComponent* Box = nullptr;
		UBoxComponent* Single = nullptr;
		USandboxPropComponent* Several = nullptr;
		if (Actor)
		{
			if (bMany)
			{
				Several = NewObject<USandboxPropComponent>(Actor, TEXT("Body"));
				Box = Several;
			}
			else
			{
				Single = NewObject<UBoxComponent>(Actor, TEXT("Body"));
				Box = Single;
			}
		}
		if (!Box)
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: the prop '%s' could not be made"), *Prop.Name.ToString());
			Props.Add(nullptr);
			continue;
		}
		Box->SetMobility(EComponentMobility::Movable);
		if (Single)
		{
			Single->SetBoxExtent(Prop.SizeCm * 0.5, /*bUpdateOverlaps*/ false);
		}
		else
		{
			TArray<TPair<FVector, FVector>> Boxes;
			for (const FScenarioPropBox& Each : Prop.Boxes)
			{
				Boxes.Emplace(Each.CenterCm, Each.SizeCm);
			}
			if (bTurned)
			{
				Several->SetProfile(Prop.ProfileCm);
			}
			else
			{
				Several->SetBoxes(Boxes);
			}
		}
		Box->SetCollisionProfileName(TEXT("PhysicsActor"));
		Box->SetGenerateOverlapEvents(false);
		Box->BodyInstance.bNotifyRigidBodyCollision = true;
		// Swept, as the hands are: a stick that is swung is thin and fast.
		Box->BodyInstance.bUseCCD = true;
		Actor->SetRootComponent(Box);
		Box->SetWorldTransform(FTransform(Prop.Rotation, Prop.LocationCm));
		Box->RegisterComponent();
		Box->SetSimulatePhysics(true);
		Box->SetMassOverrideInKg(NAME_None, static_cast<float>(Prop.MassKg), /*bOverrideMass*/ true);
		if (bOwnSurface && (Prop.Friction.IsSet() || Prop.Restitution.IsSet()))
		{
			// A material of its own, combined with what it touches by the average (the engine's way; the body's restitution asks
			// for the smaller). What it does not give stays the engine's.
			UPhysicalMaterial* Material = NewObject<UPhysicalMaterial>(Actor, MakeUniqueObjectName(Actor, UPhysicalMaterial::StaticClass(), TEXT("PropSurface")), RF_Transient);
			Material->Friction = static_cast<float>(Prop.Friction.Get(Material->Friction));
			Material->Restitution = static_cast<float>(Prop.Restitution.Get(Material->Restitution));
			FChaosEngineInterface::UpdateMaterial(Material->GetPhysicsMaterial(), Material);
			Box->SetPhysMaterialOverride(Material);
		}
		if (bOwnSurface && Prop.RollResistance.IsSet() && Several && bTurned)
		{
			// On the thing's widest radius: what it rolls on (a bat on its barrel).
			double RadiusCm = 0.0;
			for (const FVector2D& Point : Prop.ProfileCm)
			{
				RadiusCm = FMath::Max(RadiusCm, Point.Y);
			}
			Several->SetRollResistance(Prop.RollResistance.GetValue(), RadiusCm);
		}
		const auto MakeVisual = [&](const FName& VisualName, const FVector& Offset, const FVector& Size)
		{
			if (!Cube)
			{
				return;
			}
			UStaticMeshComponent* Visual = NewObject<UStaticMeshComponent>(Actor, VisualName);
			Visual->SetupAttachment(Box);
			Visual->SetRelativeLocation(Offset);
			Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Visual->SetGenerateOverlapEvents(false);
			Visual->SetStaticMesh(Cube);
			Visual->SetRelativeScale3D(Size / 100.0);
			Visual->RegisterComponent();
		};
		if (bTurned)
		{
			MakeLatheVisual(*Actor, *Box, Prop);
		}
		else if (bMany)
		{
			for (int32 Part = 0; Part < Prop.Boxes.Num(); ++Part)
			{
				MakeVisual(FName(*FString::Printf(TEXT("Visual%d"), Part)), Prop.Boxes[Part].CenterCm, Prop.Boxes[Part].SizeCm);
			}
		}
		else
		{
			MakeVisual(TEXT("Visual"), FVector::ZeroVector, Prop.SizeCm);
		}
		if (Prop.HandleCm.IsSet())
		{
			// The place the thing is to be held by: a component with a tag, which is all a hand looks for.
			USceneComponent* Handle = NewObject<USceneComponent>(Actor, TEXT("Handle"));
			Handle->SetupAttachment(Box);
			Handle->SetRelativeLocation(Prop.HandleCm.GetValue());
			Handle->ComponentTags.Add(TEXT("SandboxHandle"));
			Handle->RegisterComponent();
		}
		const FBodyInstance* Body = Box->GetBodyInstance();
		if (!Body || !Body->IsValidBodyInstance() || !Body->IsInstanceSimulatingPhysics())
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: the prop '%s' got no simulating body"), *Prop.Name.ToString());
		}
		Props.Add(Actor);
	}
	return Props;
}

void FScenarioStage::LayBody(USkeletalMeshComponent& BodyMesh, const FScenarioSpec& Spec)
{
	// Turned about the spawn point (FScenarioSpec::LaidRotation), then raised.
	const FQuat Delta = Spec.LaidRotation();
	const FVector Pivot = Spec.SpawnLocationCm;
	TArray<FBodyInstance*> Bodies;
	for (FBodyInstance* Body : BodyMesh.Bodies)
	{
		if (Body && Body->IsValidBodyInstance())
		{
			Bodies.Add(Body);
		}
	}
	for (FBodyInstance* Body : Bodies)
	{
		const FTransform Was = Body->GetUnrealWorldTransform();
		Body->SetBodyTransform(FTransform(Delta * Was.GetRotation(), Pivot + Delta.RotateVector(Was.GetLocation() - Pivot)), ETeleportType::TeleportPhysics);
	}
	double LowestCm = TNumericLimits<double>::Max();
	for (const FBodyInstance* Body : Bodies)
	{
		// (Of the shapes that collide: a body laid by the engine's bound stood on a hand's box that only weighs; the fifth reading.)
		LowestCm = FMath::Min(LowestCm, SandboxShapes::LowestPointCm(*Body));
	}
	const FVector Raise(0.0, 0.0, Spec.LaidHeightCm - LowestCm);
	for (FBodyInstance* Body : Bodies)
	{
		const FTransform Was = Body->GetUnrealWorldTransform();
		Body->SetBodyTransform(FTransform(Was.GetRotation(), Was.GetLocation() + Raise), ETeleportType::TeleportPhysics);
		Body->SetLinearVelocity(FVector::ZeroVector, false);
		Body->SetAngularVelocityInRadians(FVector::ZeroVector, false);
	}
	UE_LOG(LogSandbox, Display, TEXT("Scenario: the body laid down, turned %.0f deg about its length, its lowest point %.1f cm over the floor"), Spec.LaidTurnDeg, Spec.LaidHeightCm);
}
