#include "ScenarioRunnerSubsystem.h"
#include "ScenarioRunnerShared.h"

#include "SandboxDynamicResolution.h"

#include "ScenarioBatchSubsystem.h"
#include "ScenarioTrackers.h"

#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "ContentStreaming.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "HAL/PlatformMisc.h"
#include "DynamicRHI.h"
#include "Engine/OverlapResult.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "RenderTimer.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxCore.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxFaceProbe.h"
#include "SandboxJson.h"
#include "SandboxParamStore.h"
#include "SandboxRagdollActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxScriptedTargetSource.h"
#include "SandboxTargetRecording.h"
#include "SandboxTiming.h"
#include "ScenarioStage.h"
#include "UnrealClient.h"

using namespace ScenarioRunnerLocal;

bool UScenarioRunnerSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	FString Unused;
	return (FParse::Value(FCommandLine::Get(), TEXT("Scenario="), Unused) || UScenarioBatchSubsystem::IsBatch()) && Super::ShouldCreateSubsystem(Outer);
}

UScenarioBatchSubsystem* UScenarioRunnerSubsystem::GetBatch() const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return UScenarioBatchSubsystem::IsBatch() && GameInstance ? GameInstance->GetSubsystem<UScenarioBatchSubsystem>() : nullptr;
}

bool UScenarioRunnerSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UScenarioRunnerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UScenarioRunnerSubsystem, STATGROUP_Tickables);
}

void UScenarioRunnerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Trackers = MakeShared<FScenarioTrackers>();

	// A scenario's world holds the body and whatever its file puts there, nothing else. The project's own
	// pawn has physical hands, so the player of a scenario run is a spectator without a body instead. The
	// game mode does not exist yet at this point; it is caught when it initialises.
	GameModeInitializedHandle = FGameModeEvents::OnGameModeInitializedEvent().AddWeakLambda(this, [this](AGameModeBase* GameMode)
	{
		if (GameMode && GameMode->GetWorld() == GetWorld())
		{
			GameMode->DefaultPawnClass = ASpectatorPawn::StaticClass();
			GameMode->PlayerControllerClass = APlayerController::StaticClass();
			GameMode->HUDClass = AHUD::StaticClass();
		}
	});
}

void UScenarioRunnerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	FString ScenarioArg;
	UScenarioBatchSubsystem* Batch = GetBatch();
	if (Batch)
	{
		// A queue of scenarios in one process: this world is a job's, or only the way to the next one.
		const UScenarioBatchSubsystem::FJob* Job = Batch->BeginWorld(InWorld);
		if (!Job)
		{
			return;
		}
		ScenarioArg = Job->Scenario;
		OutDir = Job->Out;
		ShotPath = Job->Shot.IsEmpty() ? FString() : FPaths::ConvertRelativePathToFull(Job->Shot);
		JobShotAt = Job->ShotAt;
		bWriteTrace = Job->bTrace;
	}
	else
	{
		bWriteTrace = FParse::Param(FCommandLine::Get(), TEXT("ScenarioTrace"));
		FParse::Value(FCommandLine::Get(), TEXT("Scenario="), ScenarioArg);
	}

	// Accept a bare name ("drop_passive"), a project-relative path or an absolute path.
	ScenarioFile = FScenarioSpec::ResolveFile(ScenarioArg);

	if (!Batch && !FParse::Value(FCommandLine::Get(), TEXT("Out="), OutDir))
	{
		OutDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Scenarios"), FPaths::GetBaseFilename(ScenarioFile));
	}
	OutDir = FPaths::ConvertRelativePathToFull(OutDir);

	if (!Batch && FParse::Value(FCommandLine::Get(), TEXT("Shot="), ShotPath))
	{
		ShotPath = FPaths::ConvertRelativePathToFull(ShotPath);
	}

	FString Error;
	if (!FScenarioSpec::LoadFile(ScenarioFile, Spec, Error))
	{
		FailAndExit(Error);
		return;
	}

	FixedDt = Spec.FixedDt();
	ComingSteps = 1;
	ExtraSteps = 0;
	TotalFrames = Spec.TotalFrames();
	NextCheckpointTimeS = Spec.CheckpointIntervalS;
	InputsEndS = 0.0;
	for (const FScenarioEvent& Event : Spec.Events)
	{
		InputsEndS = FMath::Max(InputsEndS, Event.TimeS + Event.DurationS);
	}
	StandingRunFrames = 0;
	bEndedWhenStanding = false;

	// Screenshots at moments of the run, next to the final one. A comma separates the times, so the value
	// is read whole.
	FString Moments = JobShotAt;
	if (!ShotPath.IsEmpty() && (Batch ? !Moments.IsEmpty() : FParse::Value(FCommandLine::Get(), TEXT("ShotAt="), Moments, /*bShouldStopOnSeparator*/ false)))
	{
		TArray<FString> Times;
		Moments.ParseIntoArray(Times, TEXT(","), /*bCullEmpty*/ true);
		for (const FString& Time : Times)
		{
			// The picture taken after frame N shows the state after N + 1 steps.
			const double AtS = FCString::Atod(*Time);
			const int32 Frame = FMath::Clamp(FMath::RoundToInt32(AtS / FixedDt) - 1, 0, TotalFrames - 1);
			MomentShots.Emplace(Frame, FPaths::Combine(FPaths::GetPath(ShotPath), FString::Printf(TEXT("shot_%.3f.png"), AtS)));
		}
	}
	// The face read as numbers at the scenario's moments: each at the frame a picture of that time is taken after.
	FaceProbe.Reset();
	FaceProbeFrames.Reset();
	for (const FScenarioSpec::FFaceProbeMoment& Moment : Spec.FaceProbe)
	{
		FaceProbeFrames.Add(FMath::Clamp(FMath::RoundToInt32(Moment.TimeS / FixedDt) - 1, 0, TotalFrames - 1));
	}

	// Decouple simulation time from wall-clock time. The tool scripts also pass -UseFixedTimeStep -FPS=
	// so that even the first frame is fixed; DtViolations reports any frame that was not.
	FApp::SetFixedDeltaTime(FixedDt);
	FApp::SetUseFixedTimeStep(true);

	Camera = FScenarioStage::SpawnEnvironment(InWorld, Spec, /*bSpawnCamera*/ true);
	for (AActor* Prop : FScenarioStage::SpawnProps(InWorld, Spec))
	{
		Props.Add(Prop);
		Trackers->Props.Add(Prop ? Prop->GetActorLocation() : FVector::ZeroVector);
		// Its contact events, which it asks for already (FScenarioStage::SpawnProps): listening changes nothing of the run.
		if (UPrimitiveComponent* Body = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr)
		{
			Body->OnComponentHit.AddDynamic(this, &UScenarioRunnerSubsystem::OnPropHit);
		}
	}
	if (!SpawnBody(InWorld, Error) || !SpawnEffectors(InWorld, Error))
	{
		FailAndExit(Error);
		return;
	}

	StartPhysicsTimer(InWorld);
	// AQ-1: the game thread's slots count from here (the process ran other worlds before this one).
	FSandboxTiming::Reset();
	// And a region of the CPU trace a run, so that a trace of a process that ran several is read run by run (Tools\profile.ps1).
	TraceRegion = FString::Printf(TEXT("Scenario_%s"), *Spec.Name);
	TRACE_BEGIN_REGION(*TraceRegion);
	GameSlotMs.SetNum(FSandboxTiming::NumSlots);
	GameSlotCalls.Init(0, FSandboxTiming::NumSlots);
	WallStartS = FPlatformTime::Seconds();
	Phase = EPhase::Running;
	UE_LOG(LogSandbox, Display, TEXT("Scenario '%s': %d frames at %.6f s, output %s"), *Spec.Name, TotalFrames, FixedDt, *OutDir);
}

void UScenarioRunnerSubsystem::OnPropHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Read only: kept for SampleFrame, which takes in the step's contacts with the thing's state as the step began.
	const int32 Index = Props.IndexOfByPredicate([HitComponent](const TObjectPtr<AActor>& Prop) { return Prop && Prop->GetRootComponent() == HitComponent; });
	if (Index == INDEX_NONE || !Trackers->Props.Get().IsValidIndex(Index) || (EffectorRig && OtherActor == EffectorRig.Get()))
	{
		// A hand's touch is the hand's to tell (and a held thing's hands are what throws it).
		return;
	}
	const USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	FPropTrack::FPendingHit& Pending = Trackers->Props.NewHit(Index);
	Pending.bCharacter = Mesh && OtherComp == Mesh;
	Pending.Bone = Hit.BoneName;
	Pending.PointCm = Hit.ImpactPoint;
	Pending.ImpulseNs = NormalImpulse.Size() * 0.01;
	Pending.What = OtherActor ? OtherActor->GetName() : OtherComp ? OtherComp->GetName() : FString(TEXT("world"));
}

void UScenarioRunnerSubsystem::RestoreFrameStep()
{
	if (ComingSteps != 1 && FixedDt > 0.0)
	{
		FApp::SetFixedDeltaTime(FixedDt);
		ComingSteps = 1;
	}
}

void UScenarioRunnerSubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModeInitializedEvent().Remove(GameModeInitializedHandle);
	// The springs of things that are driven let go while the bodies still exist.
	PropMoves.Reset();
	StopPhysicsTimer();
	Super::Deinitialize();
}

void UScenarioRunnerSubsystem::StartPhysicsTimer(UWorld& World)
{
	FPhysScene* Scene = World.GetPhysicsScene();
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!Solver)
	{
		return;
	}
	// The solver raises this pair around every substep. Timing them is measurement only: nothing in the
	// simulation reads the result.
	PreSolveHandle = Solver->AddPreAdvanceCallback(FSolverPreAdvance::FDelegate::CreateWeakLambda(this, [this](Chaos::FReal)
	{
		SolveStartCycles.store(FPlatformTime::Cycles64());
	}));
	PostSolveHandle = Solver->AddPostAdvanceCallback(FSolverPostAdvance::FDelegate::CreateWeakLambda(this, [this](Chaos::FReal SubstepS)
	{
		FrameSolveCycles.fetch_add(FPlatformTime::Cycles64() - SolveStartCycles.load());
		FrameSolveSteps.fetch_add(1);
		// After the clock: what is measured here is not the solver's time. Into the measures' own buffer, from what was kept when the
		// body was made (AQ-8): nothing of the body is read here but its particles.
		Natural.Pressure.Add(SubstepS);
	}));
}

void UScenarioRunnerSubsystem::StopPhysicsTimer()
{
	if (!PreSolveHandle.IsValid() && !PostSolveHandle.IsValid())
	{
		return;
	}
	const UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	if (Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr)
	{
		Solver->RemovePreAdvanceCallback(PreSolveHandle);
		Solver->RemovePostAdvanceCallback(PostSolveHandle);
	}
	PreSolveHandle.Reset();
	PostSolveHandle.Reset();
}

bool UScenarioRunnerSubsystem::SpawnEffectors(UWorld& World, FString& OutError)
{
	// Every "effector" event is a trajectory of one hand. The hands named by the events exist from the
	// start of the run, each resting on the first key of its first trajectory.
	const TSharedRef<FSandboxScriptedTargetSource> Source = MakeShared<FSandboxScriptedTargetSource>();
	for (const FScenarioEvent& Event : Spec.Events)
	{
		if (Event.Kind == EScenarioEventKind::Effector && !Source->AddPath(Event.Effector, Event.TimeS, Event.Path, OutError))
		{
			return false;
		}
		// R10, step 1: the viewer's path goes into a scripted source of its own; it has no effector and nothing collides with it.
		if (Event.Kind == EScenarioEventKind::Viewer)
		{
			if (!ViewerSource)
			{
				ViewerSource = MakeShared<FSandboxScriptedTargetSource>();
			}
			if (!ViewerSource->AddPath(ScenarioViewer::Name, Event.TimeS, Event.Path, OutError))
			{
				return false;
			}
		}
	}
	TArray<FName> Names;
	Source->GetEffectors(Names);

	// Or the hands of a session, as they were recorded: the same rig, its targets read from the recording.
	TSharedPtr<FSandboxRecordedTargetSource> Recorded;
	if (!Spec.Recording.IsEmpty())
	{
		if (Names.Num() > 0)
		{
			OutError = TEXT("a scenario has 'effector' events or a 'recording', not both");
			return false;
		}
		const FString File = FPaths::IsRelative(Spec.Recording) ? FPaths::Combine(FPaths::ProjectDir(), Spec.Recording) : Spec.Recording;
		const TSharedRef<FSandboxTargetRecording> Recording = MakeShared<FSandboxTargetRecording>();
		if (!FSandboxTargetRecording::Load(FPaths::ConvertRelativePathToFull(File), *Recording, OutError))
		{
			return false;
		}
		if (Recording->Fps != Spec.FixedFps)
		{
			OutError = FString::Printf(TEXT("the recording was made at %d steps a second and the scenario runs at %d: it is replayed frame for frame"), Recording->Fps, Spec.FixedFps);
			return false;
		}
		Recorded = MakeShared<FSandboxRecordedTargetSource>(Recording);
		Names = Recording->Effectors;
		RecordingStartFrame = FMath::RoundToInt32(Spec.RecordingStartS * Spec.FixedFps);
		UE_LOG(LogSandbox, Display, TEXT("Scenario '%s': the hands replay %d frames of '%s' from frame %d"), *Spec.Name, Recording->NumFrames(), *Spec.Recording, RecordingStartFrame);
		// R10, step 1: the head the session kept is the viewer of the replay; a recording made before kept none, and the replay says so.
		if (ViewerSource)
		{
			OutError = TEXT("a scenario with a 'recording' has its viewer from the recording, not from 'viewer' events");
			return false;
		}
		ViewerFrom = Recording->Heads.Num() > 0 ? TEXT("recording") : TEXT("none: the recording has no head (made before R10)");
		if (Recording->Heads.Num() == 0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Scenario '%s': the recording has no head (it was made before R10): the body is told of no viewer"), *Spec.Name);
		}
	}
	if (ViewerSource)
	{
		ViewerFrom = TEXT("scenario");
	}
	else if (ViewerFrom.IsEmpty())
	{
		ViewerFrom = TEXT("none");
	}
	if (Names.Num() == 0)
	{
		return true;
	}

	FSandboxParamStore& Params = FSandboxParamStore::Get();
	if (!Params.EnsureLoaded(OutError))
	{
		return false;
	}
	EffectorRig = World.SpawnActor<ASandboxEffectorRig>();
	if (!EffectorRig || !EffectorRig->Start(Params, OutError))
	{
		return false;
	}
	for (const FName Name : Names)
	{
		FSandboxEffectorTarget Start;
		if (Recorded)
		{
			Recorded->GetRecording().Find(Name, 0, Start);
		}
		else
		{
			Source->Evaluate(Name, 0.0, Start);
		}
		if (!EffectorRig->AddEffector(Name, FTransform(Start.Rotation, Start.Location), OutError))
		{
			return false;
		}
		Trackers->Hands.Add();
	}
	if (Recorded)
	{
		RecordedSource = Recorded;
		RecordedSource->SetFrame(-RecordingStartFrame);
		// AQ-17: the first frame as many steps long as the session's was (the run's step was set before; a recording made before has 1).
		ComingSteps = RecordedSource->GetRecording().StepsOf(-RecordingStartFrame);
		if (ComingSteps != 1)
		{
			FApp::SetFixedDeltaTime(ComingSteps * FixedDt);
		}
		EffectorRig->SetSource(RecordedSource);
		return true;
	}
	EffectorSource = Source;
	EffectorRig->SetSource(EffectorSource);
	return true;
}

bool UScenarioRunnerSubsystem::SpawnBody(UWorld& World, FString& OutError)
{
	// The tuning files are looked at from Tick, on fixed frames, instead of by the store's own poll: an
	// edit made during a run then takes effect on the same frame every time.
	FSandboxParamStore& Params = FSandboxParamStore::Get();
	Params.SetAutoPoll(false);
	if (Spec.Control == EScenarioBodyControl::Active && Spec.HasEvent(TEXT("edit_tuning_file")) && !CopyTuningFiles(OutError))
	{
		return false;
	}

	Ragdoll = FScenarioStage::SpawnBody(World, Spec, OutError);
	if (!Ragdoll)
	{
		return false;
	}
	if (Spec.bLaid)
	{
		FScenarioStage::LayBody(*Ragdoll->GetBodyMesh(), Spec);
	}
	if (FApp::CanEverRender())
	{
		// A rendered run draws the body at its full level of detail, as a headless run evaluates it: at a lower one the
		// renderer stops evaluating the fingers of a body lying far from the camera, and their bones (not the bodies) then
		// differ between runs of one build (docs/pitfalls.md, measuring; decision 249).
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Ragdoll);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			Mesh->SetForcedLOD(1);
			// And with every level of its textures loaded before the first picture: they come in by the clock, not by the
			// run's time, and a picture at 1.2 s was of smooth skin in one run of two (docs/pitfalls.md, measuring).
			Mesh->SetTextureForceResidentFlag(true);
		}
		IStreamingManager::Get().StreamAllResources(0.0f);
	}
	if (USandboxBodyController* Controller = Ragdoll->GetController())
	{
		// AQ-13: the run reads what the body measures of itself, from its first tick.
		Controller->SubscribeTelemetry(this);
		Controller->GetTuning().ListValues(LastTuningValues);
		HeadBone = Controller->GetTuning().Rig.Head;
		// A scenario's body stays down unless the scenario is about getting up.
		Controller->SetGetUpAllowed(Spec.bGetUp);
		// And it judges what moves near it only when the scenario is about that (N5).
		Controller->SetPerceptionAllowed(Spec.bPerception);
		// R10, step 2: the run's seed (0: nothing is drawn).
		Controller->SetChanceSeed(Spec.Seed);
	}

	// Where the body starts: the reference for the drift metrics. The pelvis is the root body.
	const USkeletalMeshComponent* BodyMesh = Ragdoll->GetBodyMesh();
	if (const FBodyInstance* Root = BodyMesh->GetBodyInstance())
	{
		PelvisBone = BodyMesh->GetBoneName(Root->InstanceBoneIndex);
		PelvisStartCm = Root->GetUnrealWorldTransform().GetLocation();
		PelvisStartHeightCm = PelvisStartCm.Z - Spec.SpawnLocationCm.Z;
		FinalPelvisHeightCm = PelvisStartHeightCm;
	}
	TArray<FSandboxBodySample> Bodies;
	FSandboxBodyProbe::SampleBodies(BodyMesh, Bodies);
	ComStartCm = FSandboxBodyProbe::CenterOfMass(Bodies);
	GravityCmS2 = FMath::Abs(World.GetGravityZ());
	// Unturned, a character faces +y.
	Natural.Begin(FixedDt, Spec.SpawnRotation.RotateVector(FVector(0.0, 1.0, 0.0)));
	if (Spec.bSimulate)
	{
		Natural.Pressure.Keep(*BodyMesh);
	}

	// The database of recorded poses the body's are held against, made here if the scenario has its clips.
	if (!Spec.PosePrior.IsEmpty())
	{
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::IsRelative(Spec.PosePrior) ? FPaths::Combine(FPaths::ProjectDir(), Spec.PosePrior) : Spec.PosePrior);
		USandboxBodyController* Controller = Ragdoll->GetController();
		if (!Controller)
		{
			OutError = TEXT("'pose_prior' needs a body under active control");
			return false;
		}
		if (Spec.PosePriorClips.Num() > 0 && !FNaturalMeasures::BuildPrior(*Controller, BodyMesh, Spec.PosePriorClips, File, OutError))
		{
			return false;
		}
		if (!Natural.UsePrior(*Controller, BodyMesh, File, OutError))
		{
			return false;
		}
	}

	// Joint angles of the spawn pose against the joint limits.
	for (const FConstraintInstance* Constraint : BodyMesh->Constraints)
	{
		if (!Constraint)
		{
			continue;
		}
		const FVector Angles(
			FMath::RadiansToDegrees(Constraint->GetCurrentTwist()),
			FMath::RadiansToDegrees(Constraint->GetCurrentSwing1()),
			FMath::RadiansToDegrees(Constraint->GetCurrentSwing2()));
		SpawnJointAnglesDeg.Add(Constraint->JointName, Angles);
		SpawnJointOffsetCm.Add(Constraint->JointName, FSandboxBodyProbe::JointStretchCm(BodyMesh, *Constraint));

		const double Violation = JointLimitViolationDeg(BodyMesh, *Constraint);
		if (Violation > SpawnLimitViolationDeg)
		{
			SpawnLimitViolationDeg = Violation;
			SpawnWorstLimitJoint = Constraint->JointName;
		}
	}

	// The trace opens with the pose the body was spawned in, before any physics step (frame -1).
	if (bWriteTrace)
	{
		Checkpoints.Add(MakeCheckpoint(0.0, -1, Bodies, BodyMesh->GetComponentSpaceTransforms()));
	}
	return true;
}

void UScenarioRunnerSubsystem::Tick(float DeltaTime)
{
	SANDBOX_SCOPE(RunnerTick);
	Super::Tick(DeltaTime);

	if (Phase == EPhase::Finishing)
	{
		if (--FinishCountdown == ScreenshotFrames)
		{
			IStreamingManager::Get().StreamAllResources(0.0f);
			FScreenshotRequest::RequestScreenshot(ShotPath, /*bInShowUI*/ false, /*bAddFilenameSuffix*/ false);
		}
		if (FinishCountdown <= 0)
		{
			RequestExit(ExitCode);
		}
		return;
	}
	if (Phase != EPhase::Running)
	{
		return;
	}

	if (FrameIndex == 0 && Camera)
	{
		// Done here, not at BeginPlay: possessing the default pawn would otherwise take the view back.
		if (APlayerController* Controller = GetWorldRef().GetFirstPlayerController())
		{
			Controller->bAutoManageActiveCameraTarget = false;
			Controller->SetViewTarget(Camera);
		}
	}

	// "camera.follow": the camera keeps its offset from the point it looks at, and that point follows the pelvis over the floor, eased.
	// A camera moves nothing in the world: a rendered run's hashes stay a headless one's.
	if (Camera && Spec.bHasCamera && Spec.bCameraFollow && Ragdoll && !FScenarioStage::IsStereo())
	{
		// Fixed: how long the point lags the pelvis, s; a camera that follows a blow's jolt exactly shakes and blurs the picture.
		constexpr double CameraFollowS = 0.3;
		if (const FBodyInstance* Root = Ragdoll->GetBodyMesh()->GetBodyInstance())
		{
			const FVector Pelvis = Root->GetUnrealWorldTransform().GetLocation();
			const FVector2D Now(Pelvis.X, Pelvis.Y);
			CameraFollowXY = bCameraFollowing
				? CameraFollowXY + (Now - CameraFollowXY) * (1.0 - FMath::Exp(-static_cast<double>(DeltaTime) / CameraFollowS))
				: Now;
			bCameraFollowing = true;
			const FVector LookAt(CameraFollowXY.X, CameraFollowXY.Y, Spec.CameraLookAtCm.Z);
			const FVector Offset = Spec.CameraLocationCm - Spec.CameraLookAtCm;
			Camera->SetActorLocationAndRotation(LookAt + Offset, (-Offset).Rotation());
		}
	}

	if (FApp::CanEverRender())
	{
		const double NowS = FPlatformTime::Seconds();
		if (FrameIndex >= TimingWarmupFrames)
		{
			FrameWallMs.Add(static_cast<float>((NowS - LastFrameWallS) * 1000.0));
			FrameGpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			FrameGameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
			FrameRenderMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
			FrameSizeFraction.Add(FSandboxDynamicResolution::GetFraction());
		}
		LastFrameWallS = NowS;
	}

	// Solver time of the frame that has just been stepped. The first frames are left out: they carry
	// one-off set-up work.
	const double SolveMs = FPlatformTime::ToMilliseconds64(FrameSolveCycles.exchange(0));
	const int32 SolveSteps = FrameSolveSteps.exchange(0);
	if (FrameIndex >= JointSettleFrames && SolveSteps > 0)
	{
		PhysicsStepMs.Add(static_cast<float>(SolveMs));
		SolverStepsTotal += SolveSteps;
	}

	// Tickables run after the physics step of this frame, so the state seen here is after FrameIndex + 1 steps (and a replay's frames of
	// two steps each one more, AQ-17).
	ExtraSteps += ComingSteps - 1;
	const double SimTimeS = (FrameIndex + 1 + ExtraSteps) * FixedDt;

	// AQ-1: the game thread's time of each slot since the last frame (this frame's body, its contacts and its face; the hands and
	// the measurements of the frame before, which this tick gives next). The same first frames as the physics step's are left out.
	if (GameSlotMs.Num() == FSandboxTiming::NumSlots)
	{
		const bool bTimed = FrameIndex >= JointSettleFrames;
		for (int32 Slot = 0; Slot < FSandboxTiming::NumSlots; ++Slot)
		{
			const FSandboxTiming::FTaken Taken = FSandboxTiming::Take(static_cast<ESandboxTimed>(Slot));
			if (bTimed)
			{
				GameSlotMs[Slot].Add(static_cast<float>(FPlatformTime::ToMilliseconds64(Taken.Cycles)));
				GameSlotCalls[Slot] += Taken.Calls;
			}
		}
		if (bTimed)
		{
			GameFrameT.Add(SimTimeS);
		}
	}
	SampleFrame(DeltaTime);
	ContinuePushes();
	ApplyDueEvents(SimTimeS);
	MoveProps(SimTimeS);
	MovePins();

	// Where the hands should be at the start of the coming step, which begins at SimTimeS.
	if (EffectorRig)
	{
		if (EffectorSource)
		{
			EffectorSource->SetTime(SimTimeS);
		}
		if (RecordedSource)
		{
			// The coming step is the run's step FrameIndex + 1, counted from 0.
			RecordedSource->SetFrame(FrameIndex + 1 - RecordingStartFrame);
			// AQ-17: the coming frame as many steps long as the session's was (FApp's step is taken at the frame's start).
			const int32 Steps = RecordedSource->GetRecording().StepsOf(FrameIndex + 1 - RecordingStartFrame);
			if (Steps != ComingSteps)
			{
				FApp::SetFixedDeltaTime(Steps * FixedDt);
				ComingSteps = Steps;
			}
		}
		EffectorRig->UpdateTargets(static_cast<float>(ComingSteps * FixedDt));

		// hands.csv: where each hand is against its target at the start of the coming step. Read only.
		if (HandSeries.IsEmpty())
		{
			HandSeries = TEXT("t");
			for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
			{
				const FString Id = Effector->GetId().ToString();
				HandSeries += FString::Printf(TEXT(",%s_gap_cm,%s_speed_mps,%s_target_speed_mps,%s_demand_n,%s_contact_n,%s_turn_gap_deg,%s_held_turn_deg,%s_held_gap_deg"),
					*Id, *Id, *Id, *Id, *Id, *Id, *Id, *Id);
			}
			HandSeries += TEXT("\n");
		}
		// Each row formatted into the series in place, with no string of its own (AQ-7).
		HandSeries.Appendf(TEXT("%.4f"), SimTimeS);
		for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
		{
			// How far the hand is turned from its target's turn, and how far what it holds has turned in it since it took hold
			// (item 7 of the owner's list of 8 December 2026: a thing turned with the wrist), and how far it is from where the target
			// would have it; -1 for a hand that holds nothing.
			const FQuat HandTurn = Effector->GetHandTransform().GetRotation();
			const double TurnGapDeg = FMath::RadiansToDegrees(HandTurn.AngularDistance(Effector->GetTarget().Rotation));
			double HeldTurnDeg = -1.0;
			double HeldGapDeg = -1.0;
			const UPrimitiveComponent* Held = Effector->GetGrabbedComponent();
			const FBodyInstance* HeldBody = Held ? Held->GetBodyInstance(Effector->GetGrabbedBone()) : nullptr;
			if (HeldBody && HeldBody->IsValidBodyInstance())
			{
				const FQuat HeldNow = HeldBody->GetUnrealWorldTransform().GetRotation();
				const FQuat InHand = HandTurn.Inverse() * HeldNow;
				FHeldTurn& First = HeldTurns.FindOrAdd(Effector->GetId());
				if (First.Component != Held)
				{
					First.Component = Held;
					First.Frames = 0;
				}
				// From how it lies once drawn into the fist (effectors.hand.grab_draw_s 0.3 in the files), 0.4 s after the hold began.
				if (First.Frames++ < HeldTurnFromFrames)
				{
					First.InHand = InHand;
				}
				HeldTurnDeg = FMath::RadiansToDegrees(InHand.AngularDistance(First.InHand));
				// How far the thing is from where the hand's target turn would have it, lying in the hand as it does: what is seen to lag.
				HeldGapDeg = FMath::RadiansToDegrees(HeldNow.AngularDistance(Effector->GetTarget().Rotation * First.InHand));
			}
			else
			{
				HeldTurns.Remove(Effector->GetId());
			}
			HandSeries.Appendf(TEXT(",%.3f,%.3f,%.3f,%.1f,%.1f,%.2f,%.2f,%.2f"), Effector->GetGapCm(), Effector->GetHandVelocity().Size() * 0.01,
				Effector->GetTarget().Velocity.Size() * 0.01, Effector->GetDemandN(), Effector->GetContactForceN(), TurnGapDeg, HeldTurnDeg, HeldGapDeg);
		}
		HandSeries += TEXT("\n");
	}

	// Hot reload: a look at the tuning files' size and time every few frames. It reads no clock and does
	// nothing while the files stay as they are (and nothing at all in a passive run, which never loads them).
	if (FrameIndex % FSandboxParamStore::AutoPollIntervalFrames == 0)
	{
		FSandboxParamStore::Get().PollFiles();
	}

	for (const TPair<int32, FString>& Moment : MomentShots)
	{
		// What the view wants of the room's textures is loaded a few frames before a picture, so that it is in it.
		if (Moment.Key - ShotStreamFrames == FrameIndex && FApp::CanEverRender())
		{
			IStreamingManager::Get().StreamAllResources(0.0f);
		}
		if (Moment.Key == FrameIndex && FApp::CanEverRender())
		{
			FScreenshotRequest::RequestScreenshot(Moment.Value, /*bInShowUI*/ false, /*bAddFilenameSuffix*/ false);
		}
	}
	for (int32 Moment = 0; Moment < FaceProbeFrames.Num(); ++Moment)
	{
		if (FaceProbeFrames[Moment] != FrameIndex)
		{
			continue;
		}
		// Reading only: the face's bones as its rig has just posed them, skinned on the side.
		const USandboxFaceRigComponent* Face = Ragdoll ? Ragdoll->FindComponentByClass<USandboxFaceRigComponent>() : nullptr;
		FString ProbeError = TEXT("'body.face_probe' found no face posed by its rig");
		if (!FaceProbe.IsValid())
		{
			FaceProbe = MakeShared<FSandboxFaceProbe>();
		}
		if (!Face || (!FaceProbe->HasBegun() && !FaceProbe->Begin(*Face, ProbeError)) ||
			!FaceProbe->AddMoment(*Face, Spec.FaceProbe[Moment].TimeS, Spec.FaceProbe[Moment].Label, ProbeError))
		{
			FailAndExit(ProbeError);
			return;
		}
	}

	// A run that only asks whether the body ends on its feet is over once it has stood for a while with nothing
	// left to happen to it. The frame after this one is the last, so that it is sampled and traced as a last frame is.
	if (Spec.EndWhenStandingS > 0.0 && !bEndedWhenStanding)
	{
		const USandboxBodyController* BodyController = Ragdoll ? Ragdoll->GetController() : nullptr;
		StandingRunFrames = (BodyController && BodyController->GetState() == ESandboxBodyState::Standing) ? StandingRunFrames + 1 : 0;
		if (EventsApplied == Spec.Events.Num() && SimTimeS >= InputsEndS + Spec.EndWhenStandingS &&
			StandingRunFrames * FixedDt >= Spec.EndWhenStandingS && FrameIndex + 2 < TotalFrames)
		{
			TotalFrames = FrameIndex + 2;
			bEndedWhenStanding = true;
		}
	}

	++FrameIndex;
	if (FrameIndex >= TotalFrames)
	{
		// (The scope is here, not in Finish: one more object in that function, about 2 500 lines, puts it over the compiler's size
		// for optimizing it, C4883; AQ-5 splits it.)
		TRACE_END_REGION(*TraceRegion);
		SANDBOX_SCOPE(RunnerFinish);
		Finish();
	}
}

void UScenarioRunnerSubsystem::FailAndExit(const FString& Message)
{
	UE_LOG(LogSandbox, Error, TEXT("Scenario cannot run: %s"), *Message);
	RestoreFrameStep();

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("ok"), false);
	Root->SetBoolField(TEXT("pass"), false);
	Root->SetStringField(TEXT("error"), Message);
	Root->SetStringField(TEXT("scenario_file"), ScenarioFile);

	FString Error;
	if (!OutDir.IsEmpty() && !SandboxJson::SaveObject(FPaths::Combine(OutDir, TEXT("metrics.json")), Root, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Scenario: %s"), *Error);
	}
	RequestExit(2);
}

void UScenarioRunnerSubsystem::RequestExit(uint8 Code)
{
	StopPhysicsTimer();
	for (FPin& Pin : Pins)
	{
		Pin.Constraint->TermConstraint();
	}
	Pins.Reset();
	Phase = EPhase::Idle;
	if (UScenarioBatchSubsystem* Batch = GetBatch())
	{
		Batch->JobDone(GetWorldRef(), Code);
		return;
	}
	FPlatformMisc::RequestExitWithStatus(/*Force*/ false, Code);
}
