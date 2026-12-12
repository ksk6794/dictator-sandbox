// The runner's events: what a scenario's file asks to happen at a time, and the tuning files a run works on.

#include "ScenarioRunnerSubsystem.h"
#include "ScenarioRunnerShared.h"

#include "ScenarioTrackers.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxCore.h"
#include "SandboxEffectorRig.h"
#include "SandboxJson.h"
#include "SandboxParamStore.h"
#include "SandboxRagdollActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxScriptedTargetSource.h"

using namespace ScenarioRunnerLocal;

void UScenarioRunnerSubsystem::ApplyDueEvents(double SimTimeS)
{
	if (BoneFollows.Num() > 0)
	{
		FollowBones(SimTimeS);
	}
	USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	while (NextEventIndex < Spec.Events.Num() && Spec.Events[NextEventIndex].TimeS <= SimTimeS + DtToleranceS)
	{
		const FScenarioEvent& Event = Spec.Events[NextEventIndex++];
		EventsApplied += ApplyEvent(Event, Mesh) ? 1 : 0;
	}
}

bool UScenarioRunnerSubsystem::ApplyEvent(const FScenarioEvent& Event, USkeletalMeshComponent* Mesh)
{
	switch (Event.Kind)
	{
	case EScenarioEventKind::Console: return ApplyConsoleEvent(Event);
	case EScenarioEventKind::PropMove: return ApplyPropMoveEvent(Event);
	case EScenarioEventKind::Viewer: return ApplyViewerEvent(Event);
	case EScenarioEventKind::Effector: return ApplyEffectorEvent(Event);
	case EScenarioEventKind::EditTuningFile: return ApplyTuningFileEvent(Event);
	case EScenarioEventKind::Tone: return ApplyToneEvent(Event);
	case EScenarioEventKind::ClipPose: return ApplyClipPoseEvent(Event);
	default: break;
	}
	// The rest act on a body of the character.
	FBodyInstance* Body = Mesh ? Mesh->GetBodyInstance(Event.Body) : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f targets unknown body '%s'"), Event.TimeS, *Event.Body.ToString());
		return false;
	}
	switch (Event.Kind)
	{
	case EScenarioEventKind::Pin: return ApplyPinEvent(Event, Body, Mesh);
	case EScenarioEventKind::LimbTarget: return ApplyLimbTargetEvent(Event, Body, Mesh);
	case EScenarioEventKind::Step: return ApplyStepEvent(Event, Body, Mesh);
	default: return ApplyBlowEvent(Event, Body, Mesh);
	}
}

bool UScenarioRunnerSubsystem::ApplyConsoleEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		// The path a command typed into the console of a running session takes.
		if (GEngine && GEngine->Exec(&GetWorldRef(), *Event.Command))
		{
			bApplied = true;
			bInputPending = true;
		}
		else
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: console command '%s' was not recognised"), Event.TimeS, *Event.Command);
		}
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyPropMoveEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		const int32 PropIndex = Spec.Props.IndexOfByPredicate([&Event](const FScenarioProp& Each) { return Each.Name == Event.Prop; });
		if (PropIndex == INDEX_NONE)
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: no prop is named '%s'"), Event.TimeS, *Event.Prop.ToString());
			return bApplied;
		}
		PropMoves.Add(FPropMove{ PropIndex, Event.VelocityMps * 100.0, Event.TimeS, Event.TimeS + Event.DurationS, Event.RampS });
		bApplied = true;
		bInputPending = true;
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyViewerEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		// R10, step 1: as an effector's trajectory, in the viewer's own source; one written from a part of the body is put there now.
		if (!Event.AtBone.IsNone())
		{
			const USkeletalMeshComponent* BodyMesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
			const FBodyInstance* Part = BodyMesh ? BodyMesh->GetBodyInstance(Event.AtBone) : nullptr;
			if (!Part || !Part->IsValidBodyInstance() || !ViewerSource.IsValid() || !ViewerSource->ShiftPath(ScenarioViewer::Name, Event.TimeS, Part->GetCOMPosition()))
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: the viewer's path could not be put at '%s'"), Event.TimeS, *Event.AtBone.ToString());
				return bApplied;
			}
		}
		bApplied = true;
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyEffectorEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		// Nothing to do at this moment: the trajectory is in the hands' target source, which follows
		// the run's time. The event counts as applied when its hand exists. A trajectory written from a
		// part of the body is put where that part is now.
		bool bPlaced = true;
		if (!Event.AtBone.IsNone())
		{
			const USkeletalMeshComponent* BodyMesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
			const FBodyInstance* Part = BodyMesh ? BodyMesh->GetBodyInstance(Event.AtBone) : nullptr;
			bPlaced = Part && Part->IsValidBodyInstance() && EffectorSource.IsValid() && EffectorSource->ShiftPath(Event.Effector, Event.TimeS, Part->GetCOMPosition());
			if (!bPlaced)
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: the hand's trajectory could not be put at '%s': %s"), Event.TimeS, *Event.AtBone.ToString(),
					Part && Part->IsValidBodyInstance() ? TEXT("it has no key after its first") : TEXT("the character has no such body"));
			}
			else if (Event.FollowBoneS > 0.0)
			{
				BoneFollows.Add(FBoneFollow{ Event.Effector, Event.TimeS, Event.AtBone, Event.TimeS + Event.FollowBoneS, Part->GetCOMPosition() });
			}
		}
		if (!Event.AtProp.IsNone())
		{
			// A thing taken again where it came to lie (item 6 of the owner's list of 8 December 2026).
			const int32 PropIndex = Spec.Props.IndexOfByPredicate([&Event](const FScenarioProp& Each) { return Each.Name == Event.AtProp; });
			const AActor* PropActor = Props.IsValidIndex(PropIndex) ? Props[PropIndex].Get() : nullptr;
			const UPrimitiveComponent* PropRoot = PropActor ? Cast<UPrimitiveComponent>(PropActor->GetRootComponent()) : nullptr;
			const FBodyInstance* PropBody = PropRoot ? PropRoot->GetBodyInstance() : nullptr;
			bPlaced = PropBody && PropBody->IsValidBodyInstance() && EffectorSource.IsValid();
			if (bPlaced && Event.bTurnWithProp)
			{
				// The heading of its x, level, now and as it was put; a thing whose x stands near upright has none and is not turned.
				const FVector Now = PropBody->GetUnrealWorldTransform().GetRotation().GetAxisX();
				const FVector Put = Spec.Props[PropIndex].Rotation.Quaternion().GetAxisX();
				const double Yaw = FVector2D(Now.X, Now.Y).Size() > 0.3 && FVector2D(Put.X, Put.Y).Size() > 0.3 ? FMath::Atan2(Now.Y, Now.X) - FMath::Atan2(Put.Y, Put.X) : 0.0;
				bPlaced = EffectorSource->TurnPath(Event.Effector, Event.TimeS, FQuat(FVector::UpVector, Yaw));
			}
			// From its own origin, the point a scenario puts it by (location_cm), which a turn about the vertical leaves where it is.
			bPlaced = bPlaced && EffectorSource->ShiftPath(Event.Effector, Event.TimeS, PropRoot->GetComponentLocation());
			if (!bPlaced)
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: the hand's trajectory could not be put at the prop '%s'"), Event.TimeS, *Event.AtProp.ToString());
			}
		}
		if (!bPlaced)
		{
			return bApplied;
		}
		if (EffectorRig && EffectorRig->FindEffector(Event.Effector))
		{
			bApplied = true;
		}
		else
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f names effector '%s', which does not exist"), Event.TimeS, *Event.Effector.ToString());
		}
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyTuningFileEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		FString Error;
		if (EditTuningFiles(Event, Error))
		{
			bApplied = true;
		}
		else
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not edit the tuning files: %s"), Event.TimeS, *Error);
		}
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyToneEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
		if (!Controller)
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f asks for a tone, and the body is not under active control"), Event.TimeS);
			return bApplied;
		}
		const ESandboxTone Level = Event.ToneLevel == TEXT("limp") ? ESandboxTone::Limp : Event.ToneLevel == TEXT("relaxed") ? ESandboxTone::Relaxed
			: Event.ToneLevel == TEXT("braced") ? ESandboxTone::Braced : ESandboxTone::Ready;
		Controller->RequestTone(Level, Event.DurationS);
		bApplied = true;
		bInputPending = true;
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyClipPoseEvent(const FScenarioEvent& Event)
{
	bool bApplied = false;
		USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
		FString Error;
		if (!Controller)
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f asks for a clip's pose, and the body is not under active control"), Event.TimeS);
		}
		else if (Event.bRelease)
		{
			Controller->ReleaseClipPose();
			bApplied = true;
			bInputPending = true;
		}
		else if (Controller->SetClipPose(Event.Clip, Event.ClipTimeS, Event.ClipRate, Error, Event.ClipLead))
		{
			if (!Event.ThenClip.IsEmpty() || Event.bReleaseAtEnd)
			{
				Controller->ChainClipPose(Event.ThenClip, Event.ThenLeaveS, Event.ThenFromS, Event.bReleaseAtEnd);
			}
			bApplied = true;
			bInputPending = true;
		}
		else
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not ask for the pose of clip '%s': %s"), Event.TimeS, *Event.Clip, *Error);
		}
		return bApplied;
}

bool UScenarioRunnerSubsystem::ApplyPinEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh)
{
		// A ball joint between the body and the world at the body's current position. Making the body
		// kinematic would not pin it: kinematic bones of a ragdoll follow the component, which itself
		// follows the simulated root.
		const FTransform BodyTransform = Body->GetUnrealWorldTransform();
		FPin& Pin = Pins.AddDefaulted_GetRef();
		Pin.Body = Event.Body;
		Pin.WorldLocation = BodyTransform.GetLocation();
		Pin.Constraint = MakeUnique<FConstraintInstance>();
		Pin.Constraint->SetLinearLimits(LCM_Locked, LCM_Locked, LCM_Locked, 0.0f);
		const EAngularConstraintMotion Turning = Event.bLockRotation ? ACM_Locked : ACM_Free;
		Pin.Constraint->SetAngularSwing1Motion(Turning);
		Pin.Constraint->SetAngularSwing2Motion(Turning);
		Pin.Constraint->SetAngularTwistMotion(Turning);
		Pin.Constraint->SetRefFrame(EConstraintFrame::Frame1, FTransform::Identity);
		Pin.Constraint->SetRefFrame(EConstraintFrame::Frame2, BodyTransform);
		Pin.Constraint->InitConstraint(Body, nullptr, 1.0f, Ragdoll);
		Pin.bFollowClip = Event.bFollowClip;
		Pin.RaiseCm = Event.RaiseCm;
		Pin.Start = BodyTransform;
		Pin.Space = Mesh->GetComponentTransform();
		bInputPending = true;
	return true;
}

bool UScenarioRunnerSubsystem::ApplyLimbTargetEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh)
{
		USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
		const FVector Target = Body->GetUnrealWorldTransform().GetLocation() + Event.OffsetCm;
		FString Error;
		if (!Controller || !Controller->SetFootTarget(Event.Body, Target, Event.Weight, Error))
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not place '%s': %s"), Event.TimeS, *Event.Body.ToString(),
				Controller ? *Error : TEXT("the body is not under active control"));
			return false;
		}
		FootTargets.RemoveAll([&Event](const FFootTarget& Placed) { return Placed.Body == Event.Body; });
		if (Event.Weight > 0.0)
		{
			FootTargets.Add(FFootTarget{ Event.Body, Target, Event.OffsetCm, Event.Weight });
		}
		bInputPending = true;
	return true;
}

bool UScenarioRunnerSubsystem::ApplyStepEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh)
{
		// A step asked for from outside, by the same machinery as a recovery step: the test of the swing alone.
		USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
		const FVector Target = Body->GetUnrealWorldTransform().GetLocation() + FVector(Event.OffsetCm.X, Event.OffsetCm.Y, 0.0);
		FString Error;
		if (!Controller || !Controller->RequestStep(Event.Body, Target, Error))
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not step with '%s': %s"), Event.TimeS, *Event.Body.ToString(),
				Controller ? *Error : TEXT("the body is not under active control"));
			return false;
		}
		bInputPending = true;
	return true;
}

bool UScenarioRunnerSubsystem::ApplyBlowEvent(const FScenarioEvent& Event, FBodyInstance* Body, USkeletalMeshComponent* Mesh)
{
		// A blow lands at once. A push is spread evenly over the frames of its duration, the first
		// share now and the rest from ContinuePushes.
		const int32 Frames = FMath::Max(FMath::RoundToInt32(Event.DurationS / FixedDt), 1);
		const FVector ShareNs = Event.Direction * (Event.ImpulseNs / Frames);
		// C47: where the struck body is as the blow begins (read only, before the blow).
		Trackers->Blows.Begin(Event.TimeS, Event.Body, Event.ImpulseNs, FrameIndex, Body->GetCOMPosition(), Ragdoll ? Ragdoll->GetController() : nullptr);
		ApplyImpulse(Event.Body, ShareNs);
		if (Frames > 1)
		{
			Pushes.Add(FPush{ Event.Body, ShareNs, Frames - 1 });
			TArray<FSandboxBodySample> Bodies;
			FSandboxBodyProbe::SampleBodies(Mesh, Bodies);
			Natural.NotePush(FrameIndex + 1, Event.Body, ShareNs / FixedDt, Frames, Bodies);
		}
	return true;
}

double UScenarioRunnerSubsystem::FootTargetErrorCm(const FFootTarget& Placed) const
{
	const FBodyInstance* Foot = Ragdoll ? Ragdoll->GetBodyMesh()->GetBodyInstance(Placed.Body) : nullptr;
	return Foot && Foot->IsValidBodyInstance() ? FVector::Dist(Foot->GetUnrealWorldTransform().GetLocation(), Placed.WorldLocation) : -1.0;
}

double UScenarioRunnerSubsystem::PelvisAnchorShiftCm() const
{
	const USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
	if (!Controller)
	{
		return 0.0;
	}
	FSandboxBodyControlView View;
	Controller->GetControlView(View);
	for (const FSandboxAssistView& AssistView : View.Assists)
	{
		const FVector* Start = StartAnchorsCm.Find(AssistView.Bone);
		if (Start && AssistView.Bone == Controller->GetTuning().Rig.Pelvis)
		{
			return FVector::Dist2D(AssistView.Target.GetLocation(), *Start);
		}
	}
	return 0.0;
}

void UScenarioRunnerSubsystem::ApplyImpulse(FName Bone, const FVector& ImpulseNs)
{
	bInputPending = true;
	// An actively controlled body takes the impulse itself, so that it can react to being hit.
	if (USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr)
	{
		Controller->ApplyImpulse(Bone, ImpulseNs);
	}
	else if (FBodyInstance* Body = Ragdoll ? Ragdoll->GetBodyMesh()->GetBodyInstance(Bone) : nullptr)
	{
		// 1 N*s = 1 kg*m/s = 100 kg*cm/s in Unreal units.
		Body->AddImpulse(ImpulseNs * 100.0, /*bVelChange*/ false);
	}
}

void UScenarioRunnerSubsystem::MovePins()
{
	const USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
	for (FPin& Pin : Pins)
	{
		if (!Pin.bFollowClip || !Pin.Constraint.IsValid())
		{
			continue;
		}
		// From where the body was pinned to where the clip has the pelvis, as far as the clip's pose has come in.
		FTransform Pelvis;
		double Weight = 0.0;
		FTransform To = Pin.Start;
		if (Controller && Controller->GetClipPelvis(Pelvis, Weight) && Weight > 0.0)
		{
			const FTransform InClip = FTransform(Pelvis.GetRotation(), Pelvis.GetLocation() + FVector(0.0, 0.0, Pin.RaiseCm)) * Pin.Space;
			To = FTransform(FQuat::Slerp(Pin.Start.GetRotation(), InClip.GetRotation(), Weight).GetNormalized(),
				FMath::Lerp(Pin.Start.GetLocation(), InClip.GetLocation(), Weight));
		}
		const FTransform Now = Pin.Constraint->GetRefFrame(EConstraintFrame::Frame2);
		if (!To.GetLocation().Equals(Now.GetLocation(), 0.0) || !To.GetRotation().Equals(Now.GetRotation(), 0.0))
		{
			Pin.Constraint->SetRefFrame(EConstraintFrame::Frame2, To);
			Pin.WorldLocation = To.GetLocation();
			bInputPending = true;
		}
	}
}

void UScenarioRunnerSubsystem::ContinuePushes()
{
	for (int32 Index = Pushes.Num() - 1; Index >= 0; --Index)
	{
		ApplyImpulse(Pushes[Index].Body, Pushes[Index].ImpulsePerFrameNs);
		if (--Pushes[Index].FramesLeft <= 0)
		{
			Pushes.RemoveAt(Index);
		}
	}
}

bool UScenarioRunnerSubsystem::CopyTuningFiles(FString& OutError)
{
	FSandboxParamStore& Params = FSandboxParamStore::Get();
	const FString Source = Params.GetDirectory();
	const FString Copy = FPaths::Combine(OutDir, TEXT("tuning"));

	IFileManager& Files = IFileManager::Get();
	Files.DeleteDirectory(*Copy, /*RequireExists*/ false, /*Tree*/ true);
	Files.MakeDirectory(*Copy, /*Tree*/ true);
	TArray<FString> Names;
	Files.FindFiles(Names, *FPaths::Combine(Source, TEXT("*.json")), /*Files*/ true, /*Directories*/ false);
	if (Names.Num() == 0)
	{
		OutError = FString::Printf(TEXT("No tuning files (*.json) in '%s'"), *Source);
		return false;
	}
	for (const FString& Name : Names)
	{
		if (Files.Copy(*FPaths::Combine(Copy, Name), *FPaths::Combine(Source, Name)) != COPY_OK)
		{
			OutError = FString::Printf(TEXT("Cannot copy tuning file '%s' to '%s'"), *Name, *Copy);
			return false;
		}
	}
	Params.SetDirectory(Copy);
	bOwnTuningFiles = true;
	return true;
}

bool UScenarioRunnerSubsystem::EditTuningFiles(const FScenarioEvent& Event, FString& OutError)
{
	if (!bOwnTuningFiles)
	{
		OutError = TEXT("the run has no tuning files of its own (the body is not under active control)");
		return false;
	}

	// The values are written the way an editor would save them: into the file, and nothing else. The
	// running session has to notice the change by itself.
	const FSandboxParamStore& Params = FSandboxParamStore::Get();
	TMap<FString, TSharedPtr<FJsonObject>> Documents;
	for (const TPair<FString, double>& Value : Event.Values)
	{
		const FString File = Params.FindFile(Value.Key);
		if (File.IsEmpty())
		{
			OutError = FString::Printf(TEXT("'%s' is not in the tuning files"), *Value.Key);
			return false;
		}
		TSharedPtr<FJsonObject>& Document = Documents.FindOrAdd(File);
		if (!Document.IsValid() && !SandboxJson::LoadObject(FPaths::Combine(Params.GetDirectory(), File), Document, OutError))
		{
			return false;
		}

		TArray<FString> Path;
		Value.Key.ParseIntoArray(Path, TEXT("."));
		TSharedPtr<FJsonObject> Object = Document;
		for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
		{
			const TSharedPtr<FJsonObject>* Child = nullptr;
			if (!Object->TryGetObjectField(Path[Index], Child))
			{
				OutError = FString::Printf(TEXT("'%s' is not written as nested objects in %s"), *Value.Key, *File);
				return false;
			}
			Object = *Child;
		}
		Object->SetNumberField(Path.Last(), Value.Value);
	}
	for (const TPair<FString, TSharedPtr<FJsonObject>>& Document : Documents)
	{
		if (!SandboxJson::SaveObject(FPaths::Combine(Params.GetDirectory(), Document.Key), Document.Value.ToSharedRef(), OutError))
		{
			return false;
		}
	}
	return true;
}
