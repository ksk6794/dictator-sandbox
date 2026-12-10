#include "SandboxEffectorRig.h"

#include "Components/SceneComponent.h"
#include "SandboxCore.h"
#include "SandboxEffectorComponent.h"
#include "SandboxParamStore.h"
#include "SandboxTargetRecording.h"
#include "SandboxTiming.h"

ASandboxEffectorRig::ASandboxEffectorRig()
{
	PrimaryActorTick.bCanEverTick = false;
	// The effectors are bodies of their own in the world; the root only gives the actor a place.
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ASandboxEffectorRig::Start(const FSandboxParamStore& InParams, FString& OutError)
{
	if (!FSandboxInteractionTuning::FromParams(InParams, Tuning, OutError))
	{
		return false;
	}
	Params = &InParams;
	ParamsRevision = InParams.GetRevision();
	return true;
}

USandboxEffectorComponent* ASandboxEffectorRig::AddEffector(FName Id, const FTransform& Pose, FString& OutError)
{
	const FSandboxEffectorTuning* EffectorTuning = SandboxEffectors::IsKnown(Id) ? Tuning.Effector(SandboxEffectors::KindOf(Id)) : nullptr;
	if (!Params || !EffectorTuning)
	{
		OutError = Params ? FString::Printf(TEXT("'%s' is not an effector (hand_left, hand_right, foot_left, foot_right, body)"), *Id.ToString()) : FString(TEXT("The effector rig is not started"));
		return nullptr;
	}
	if (FindEffector(Id))
	{
		OutError = FString::Printf(TEXT("Effector '%s' exists already"), *Id.ToString());
		return nullptr;
	}

	// Named after the effector; an effector made again while its predecessor is still being destroyed gets a
	// name beside it.
	USandboxEffectorComponent* Effector = NewObject<USandboxEffectorComponent>(this, MakeUniqueObjectName(this, USandboxEffectorComponent::StaticClass(), Id));
	Effector->SetWorldTransform(Pose);
	Effector->RegisterComponent();
	if (!Effector->Start(Id, *EffectorTuning, Pose, OutError))
	{
		Effector->DestroyComponent();
		return nullptr;
	}
	Effectors.Add(Effector);
	return Effector;
}

bool ASandboxEffectorRig::RemakeEffectors(FString& OutError)
{
	TArray<TPair<FName, FTransform>> Wanted;
	for (USandboxEffectorComponent* Effector : Effectors)
	{
		FSandboxEffectorTarget Target = Effector->GetTarget();
		if (Source)
		{
			Source->GetTarget(Effector->GetId(), Target);
		}
		Wanted.Emplace(Effector->GetId(), FTransform(Target.Rotation, Target.Location));
		Effector->DestroyComponent();
	}
	Effectors.Reset();
	for (const TPair<FName, FTransform>& Hand : Wanted)
	{
		if (!AddEffector(Hand.Key, Hand.Value, OutError))
		{
			// A frame of the recording holds a target of every effector: with one missing, every later frame would be read askew.
			Recording.Reset();
			return false;
		}
	}
	return true;
}

USandboxEffectorComponent* ASandboxEffectorRig::FindEffector(FName Id) const
{
	const TObjectPtr<USandboxEffectorComponent>* Found = Effectors.FindByPredicate([Id](const USandboxEffectorComponent* Effector) { return Effector && Effector->GetId() == Id; });
	return Found ? Found->Get() : nullptr;
}

void ASandboxEffectorRig::UpdateTargets(float DeltaTime)
{
	SANDBOX_TIMED_SCOPE(HandsUpdate, Hands);
	// One integer compared per frame: nothing else happens here while the tuning stays as it is.
	if (Params && Params->GetRevision() != ParamsRevision)
	{
		ParamsRevision = Params->GetRevision();
		FSandboxInteractionTuning NewTuning;
		FString Error;
		if (!FSandboxInteractionTuning::FromParams(*Params, NewTuning, Error))
		{
			// The store has put the new set through this module's checks already, so this is not expected.
			UE_LOG(LogSandbox, Error, TEXT("Effectors keep their tuning: %s"), *Error);
		}
		else if (!NewTuning.HasSameValues(Tuning))
		{
			Tuning = NewTuning;
			++TuningChangeCount;
			for (USandboxEffectorComponent* Effector : Effectors)
			{
				if (const FSandboxEffectorTuning* EffectorTuning = Tuning.Effector(SandboxEffectors::KindOf(Effector->GetId())))
				{
					Effector->ApplyTuning(*EffectorTuning);
				}
			}
			UE_LOG(LogSandbox, Display, TEXT("Effectors: new tuning values applied (change %d)"), TuningChangeCount);
		}
	}

	for (USandboxEffectorComponent* Effector : Effectors)
	{
		FSandboxEffectorTarget Target;
		if (Source && Source->GetTarget(Effector->GetId(), Target))
		{
			Effector->SetTarget(Target);
		}
		Effector->Update(DeltaTime);
		if (Recording)
		{
			// What the effector was given, whoever gave it: with a source that says nothing it is the target it had.
			Recording->Targets.Add(Effector->GetTarget());
		}
	}
	// AQ-17: how long this frame is (two steps where a headset's frame was missed and caught up); written as steps when it is saved.
	if (Recording && Recording->FrameSeconds.Num() < Recording->NumFrames())
	{
		Recording->FrameSeconds.Add(DeltaTime);
	}
	// R10, step 1: the head with this frame's targets, from the first frame of the recording or not at all.
	if (Recording && bHasViewer && Recording->Heads.Num() + 1 == Recording->NumFrames())
	{
		Recording->Heads.Add(ViewerCm);
	}
}

void ASandboxEffectorRig::NoteCommand(const FString& Name)
{
	if (Recording)
	{
		Recording->Commands.Emplace(Recording->NumFrames(), Name);
	}
}

bool ASandboxEffectorRig::SetRecording(TSharedPtr<FSandboxTargetRecording> InRecording, FString& OutError)
{
	if (InRecording)
	{
		TArray<FName> Names;
		for (const USandboxEffectorComponent* Effector : Effectors)
		{
			Names.Add(Effector->GetId());
		}
		if (Names.Num() == 0)
		{
			OutError = TEXT("the rig has no effectors to record");
			return false;
		}
		if (InRecording->Effectors.Num() == 0)
		{
			InRecording->Effectors = Names;
		}
		else if (InRecording->Effectors != Names)
		{
			OutError = TEXT("the recording is of other effectors than the rig's");
			return false;
		}
	}
	Recording = MoveTemp(InRecording);
	return true;
}
