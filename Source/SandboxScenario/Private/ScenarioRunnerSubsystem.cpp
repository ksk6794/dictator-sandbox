#include "ScenarioRunnerSubsystem.h"

#include "SandboxDynamicResolution.h"

#include "ScenarioBatchSubsystem.h"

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
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "IHeadMountedDisplay.h"
#include "IXRTrackingSystem.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Crc.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "RenderTimer.h"
#include "StereoRendering.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxCore.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxFaceProbe.h"
#include "SandboxJson.h"
#include "SandboxParamStore.h"
#include "SandboxRagdollActor.h"
#include "SandboxShapes.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxScriptedTargetSource.h"
#include "SandboxTargetRecording.h"
#include "ProfilingDebugging/MiscTrace.h"
#include "SandboxTiming.h"
#include "ScenarioStage.h"
#include "UnrealClient.h"

namespace
{
	// A body counts as at rest below both thresholds.
	constexpr double RestLinearSpeedCmS = 5.0;
	constexpr double RestAngularSpeedRadS = 0.2;
	// Anything further than this from the origin has escaped the scene.
	constexpr double BoundsRadiusCm = 5000.0;
	constexpr double DtToleranceS = 1.0e-6;
	// Frames at the start of a run during which authored joint offsets are still being closed.
	constexpr int32 JointSettleFrames = 5;
	// Frames rendered after the camera is re-aimed and before the screenshot is requested.
	constexpr int32 CameraSettleFrames = 30;
	// Frames between loading what the view wants of the textures and the picture that is to have them.
	constexpr int32 ShotStreamFrames = 3;
	// Rendered frames skipped before frame timings are collected (shader and streaming warm-up).
	constexpr int32 TimingWarmupFrames = 90;
	// Console variables written to metrics.json: the ones that decide what a frame costs.
	const TCHAR* const RendererCVars[] = {
		TEXT("r.ForwardShading"), TEXT("vr.InstancedStereo"), TEXT("xr.SecondaryScreenPercentage.HMDRenderTarget"), TEXT("r.ScreenPercentage"),
		TEXT("r.AntiAliasingMethod"), TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("r.ReflectionMethod"),
		TEXT("r.Shadow.Virtual.Enable"), TEXT("r.MotionBlurQuality"), TEXT("r.AmbientOcclusionLevels"),
		TEXT("r.SkeletalMeshLODBias"), TEXT("r.RayTracing"),
		// The values the steps of docs/headset-performance.md change, and the lenses' hidden area's switch.
		TEXT("r.HairStrands.SkyAO"), TEXT("r.AmbientOcclusionMaxQuality"), TEXT("r.SSS.HalfRes"),
		TEXT("r.HairStrands.Voxelization"), TEXT("r.Shadow.PerObject"), TEXT("vr.HiddenAreaMask"),
		TEXT("sandbox.CharacterShadow"), TEXT("sandbox.DynamicResolution") };
	// Frames to keep rendering after the request so it is serviced before the process exits.
	constexpr int32 ScreenshotFrames = 30;
	// The body has fallen once its pelvis is below this fraction of the height it started at.
	constexpr double FallenPelvisHeightFraction = 0.5;
	// A body that went down is at rest when it moves and turns no faster than this as a whole (root mean
	// square over its bodies, weighted by mass). The runner's own figures, whatever the tuning says.
	constexpr double RestRmsSpeedMps = 0.05;
	constexpr double RestRmsAngularSpeedRadS = 0.2;
	// Deepest two bodies of a character under control may overlap in its spawn pose, cm.
	constexpr double SpawnSelfPenetrationLimitCm = 0.1;
	// The floor's top face, which gravitational energy is counted from.
	constexpr double FloorZCm = 0.0;
	// A foot that lands at least this far, horizontally, from where it left the floor has made a step. A foot
	// lifted by a blow and pulled back to its place lands within a centimetre or two of it.
	constexpr double StepMinLengthCm = 5.0;
	// ...after at least this long off the floor. A foot knocked sideways by a blow to the leg slides 5 cm in
	// two frames; that is not a step.
	constexpr double StepMinAirS = 0.1;

	/**
	 * How far a joint of a body is outside its limits, in degrees, measured as the solver limits it: the twist
	 * and each of the two swings against its own range (FSandboxPoseRig::LimitExcessDeg).
	 * (Until M3 part 5 this compared the engine's GetCurrentSwing1, GetCurrentSwing2 and GetCurrentTwist with the
	 * limits. Those are not the solver's angles: a wrist that swings and twists at once read 40 degrees outside a
	 * range it was inside of, and hard limits "gave" as much as soft ones.)
	 */
	double JointLimitViolationDeg(const USkeletalMeshComponent* Mesh, const FConstraintInstance& Constraint, FVector* OutAnglesDeg = nullptr, FVector* OutLimitsDeg = nullptr)
	{
		const FBodyInstance* Child = Mesh ? Mesh->GetBodyInstance(Constraint.GetChildBoneName()) : nullptr;
		const FBodyInstance* Parent = Mesh ? Mesh->GetBodyInstance(Constraint.GetParentBoneName()) : nullptr;
		if (!Child || !Parent || !Child->IsValidBodyInstance() || !Parent->IsValidBodyInstance())
		{
			return 0.0;
		}
		FSandboxJointLimits Limits;
		Limits.bValid = true;
		Limits.ChildFrame = Constraint.GetRefFrame(EConstraintFrame::Frame1).GetRotation();
		Limits.ParentFrame = Constraint.GetRefFrame(EConstraintFrame::Frame2).GetRotation();
		Limits.Swing1Deg = Constraint.GetAngularSwing1Motion() == ACM_Locked ? 0.0 : Constraint.GetAngularSwing1Limit();
		Limits.Swing2Deg = Constraint.GetAngularSwing2Motion() == ACM_Locked ? 0.0 : Constraint.GetAngularSwing2Limit();
		Limits.TwistDeg = Constraint.GetAngularTwistMotion() == ACM_Locked ? 0.0 : Constraint.GetAngularTwistLimit();
		Limits.bSwing1Free = Constraint.GetAngularSwing1Motion() == ACM_Free;
		Limits.bSwing2Free = Constraint.GetAngularSwing2Motion() == ACM_Free;
		Limits.bTwistFree = Constraint.GetAngularTwistMotion() == ACM_Free;
		if (OutLimitsDeg)
		{
			*OutLimitsDeg = FVector(Limits.bTwistFree ? -1.0 : Limits.TwistDeg, Limits.bSwing1Free ? -1.0 : Limits.Swing1Deg, Limits.bSwing2Free ? -1.0 : Limits.Swing2Deg);
		}
		return FSandboxPoseRig::LimitExcessDeg(Parent->GetUnrealWorldTransform().GetRotation(), Child->GetUnrealWorldTransform().GetRotation(), Limits, OutAnglesDeg);
	}

	uint32 HashDoubles(const double* Values, int32 Count, uint32 Previous)
	{
		return FCrc::MemCrc32(Values, Count * sizeof(double), Previous);
	}

	uint32 HashTransform(const FTransform& Transform, uint32 Previous)
	{
		const FVector P = Transform.GetLocation();
		const FQuat Q = Transform.GetRotation();
		const double Values[7] = { P.X, P.Y, P.Z, Q.X, Q.Y, Q.Z, Q.W };
		return HashDoubles(Values, 7, Previous);
	}

	TSharedRef<FJsonObject> MakeCheck(const FString& Name, bool bPass, const TSharedPtr<FJsonValue>& Value, const TSharedPtr<FJsonValue>& Limit)
	{
		const TSharedRef<FJsonObject> Check = MakeShared<FJsonObject>();
		Check->SetStringField(TEXT("name"), Name);
		Check->SetBoolField(TEXT("pass"), bPass);
		Check->SetField(TEXT("value"), Value);
		Check->SetField(TEXT("limit"), Limit);
		return Check;
	}

	TSharedPtr<FJsonValue> Number(double Value) { return MakeShared<FJsonValueNumber>(Value); }

	/** Mean, median, 99th percentile and maximum of a list of millisecond samples. */
	TSharedRef<FJsonObject> Summarise(TArray<float> Samples)
	{
		const TSharedRef<FJsonObject> Summary = MakeShared<FJsonObject>();
		if (Samples.Num() == 0)
		{
			return Summary;
		}
		Samples.Sort();
		double Sum = 0.0;
		for (const float Sample : Samples)
		{
			Sum += Sample;
		}
		const auto Percentile = [&Samples](double Fraction)
		{
			return Samples[FMath::Clamp(FMath::CeilToInt32(Fraction * Samples.Num()) - 1, 0, Samples.Num() - 1)];
		};
		Summary->SetNumberField(TEXT("mean"), Sum / Samples.Num());
		Summary->SetNumberField(TEXT("p50"), Percentile(0.50));
		Summary->SetNumberField(TEXT("p99"), Percentile(0.99));
		Summary->SetNumberField(TEXT("min"), Samples[0]);
		Summary->SetNumberField(TEXT("max"), Samples.Last());
		return Summary;
	}
	TSharedPtr<FJsonValue> Boolean(bool bValue) { return MakeShared<FJsonValueBoolean>(bValue); }
	TSharedPtr<FJsonValue> Null() { return MakeShared<FJsonValueNull>(); }

	/** The value at a dotted path of a result; a number is an index into a list. Null pointer if there is none. */
	TSharedPtr<FJsonValue> AtPath(const TSharedRef<FJsonObject>& Root, const FString& Path)
	{
		TArray<FString> Parts;
		Path.ParseIntoArray(Parts, TEXT("."));
		TSharedPtr<FJsonValue> Value = MakeShared<FJsonValueObject>(Root);
		for (const FString& Part : Parts)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
			if (Value.IsValid() && Value->TryGetObject(Object))
			{
				Value = (*Object)->TryGetField(Part);
			}
			else if (Value.IsValid() && Value->TryGetArray(List) && Part.IsNumeric() && List->IsValidIndex(FCString::Atoi(*Part)))
			{
				Value = (*List)[FCString::Atoi(*Part)];
			}
			else
			{
				return nullptr;
			}
		}
		return Value;
	}

	/** One entry of trace.json: world transforms of the bodies and component-space transforms of the bones. */
	TSharedPtr<FJsonValue> MakeCheckpoint(double TimeS, int32 Frame, const TArray<FSandboxBodySample>& Bodies, const TArray<FTransform>& Bones)
	{
		const TSharedRef<FJsonObject> Checkpoint = MakeShared<FJsonObject>();
		Checkpoint->SetNumberField(TEXT("t"), TimeS);
		Checkpoint->SetNumberField(TEXT("frame"), Frame);

		TArray<TSharedPtr<FJsonValue>> BodyValues;
		for (const FSandboxBodySample& Body : Bodies)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("bone"), Body.Bone.ToString());
			Entry->SetArrayField(TEXT("p"), SandboxJson::VectorToArray(Body.WorldTransform.GetLocation()));
			Entry->SetArrayField(TEXT("q"), SandboxJson::QuatToArray(Body.WorldTransform.GetRotation()));
			BodyValues.Add(MakeShared<FJsonValueObject>(Entry));
		}
		Checkpoint->SetArrayField(TEXT("bodies"), BodyValues);

		TArray<TSharedPtr<FJsonValue>> BoneValues;
		for (const FTransform& Bone : Bones)
		{
			const FVector P = Bone.GetLocation();
			const FQuat Q = Bone.GetRotation();
			BoneValues.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
				Number(P.X), Number(P.Y), Number(P.Z), Number(Q.X), Number(Q.Y), Number(Q.Z), Number(Q.W) }));
		}
		Checkpoint->SetArrayField(TEXT("bones"), BoneValues);
		return MakeShared<FJsonValueObject>(Checkpoint);
	}
}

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
		FPropTrack& Track = PropTracks.AddDefaulted_GetRef();
		Track.Start = Prop ? Prop->GetActorLocation() : FVector::ZeroVector;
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
	if (Index == INDEX_NONE || !PropTracks.IsValidIndex(Index) || (EffectorRig && OtherActor == EffectorRig.Get()))
	{
		// A hand's touch is the hand's to tell (and a held thing's hands are what throws it).
		return;
	}
	const USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	FPropTrack::FPendingHit& Pending = PropTracks[Index].PendingHits.AddDefaulted_GetRef();
	Pending.bCharacter = Mesh && OtherComp == Mesh;
	Pending.Bone = Hit.BoneName;
	Pending.PointCm = Hit.ImpactPoint;
	Pending.ImpulseNs = NormalImpulse.Size() * 0.01;
	Pending.What = OtherActor ? OtherActor->GetName() : OtherComp ? OtherComp->GetName() : FString(TEXT("world"));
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
		// After the clock: what is measured here is not the solver's time.
		if (Ragdoll && Spec.bSimulate)
		{
			Natural.AddPressure(Ragdoll->GetBodyMesh(), SubstepS);
		}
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
		if (Event.Type == TEXT("effector") && !Source->AddPath(Event.Effector, Event.TimeS, Event.Path, OutError))
		{
			return false;
		}
		// R10, step 1: the viewer's path goes into a scripted source of its own; it has no effector and nothing collides with it.
		if (Event.Type == TEXT("viewer"))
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
		EffectorFirstContactFrame.Add(-1);
		EffectorGrabLeads.AddDefaulted();
		EffectorTracks.AddDefaulted();
	}
	if (Recorded)
	{
		RecordedSource = Recorded;
		RecordedSource->SetFrame(-RecordingStartFrame);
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

	// Tickables run after the physics step of this frame, so the state seen here is after FrameIndex + 1 steps.
	const double SimTimeS = (FrameIndex + 1) * FixedDt;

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
		}
		EffectorRig->UpdateTargets(static_cast<float>(FixedDt));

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
		HandSeries += FString::Printf(TEXT("%.4f"), SimTimeS);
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
			HandSeries += FString::Printf(TEXT(",%.3f,%.3f,%.3f,%.1f,%.1f,%.2f,%.2f,%.2f"), Effector->GetGapCm(), Effector->GetHandVelocity().Size() * 0.01,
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

void UScenarioRunnerSubsystem::SampleFrame(float DeltaTime)
{
	SANDBOX_TIMED_SCOPE(RunnerSample, RunnerSample);
	if (FMath::Abs(static_cast<double>(DeltaTime) - FixedDt) > DtToleranceS)
	{
		++DtViolations;
	}

	const USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}

	TArray<FSandboxBodySample> Bodies;
	FSandboxBodyProbe::SampleBodies(Mesh, Bodies);

	// C49: the first second of each get-up, the fastest hand and foot in it and a hand's travel in its first 0.3 s (read only).
	{
		static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		static const FName Feet[2] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
		const USandboxBodyController* Rising = Ragdoll ? Ragdoll->GetController() : nullptr;
		const bool bGettingUp = Rising && Rising->GetState() == ESandboxBodyState::GetUp;
		if (bGettingUp && !bWasGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
			Start.TimeS = (FrameIndex + 1) * FixedDt;
			Start.Frame = FrameIndex;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
			}
		}
		// Decision 459: a clip begun after a roll is a start of its own (the roll's first second was the roll).
		if (Rising)
		{
			int32 Ended = 0;
			for (const FSandboxGetUpRoll& Roll : Rising->GetGetUpView().Rolls)
			{
				Ended += Roll.bDone && Roll.DurationS >= 0.0 ? 1 : 0;
			}
			if (Ended > GetUpRollsEnded && bGettingUp && bWasGettingUp)
			{
				FGetUpStart& Start = GetUpStarts.AddDefaulted_GetRef();
				Start.TimeS = (FrameIndex + 1) * FixedDt;
				Start.Frame = FrameIndex;
				Start.bAfterRoll = true;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
					Start.HandFromCm[Side] = Hand && Hand->IsValidBodyInstance() ? Hand->GetCOMPosition() : FVector::ZeroVector;
				}
			}
			GetUpRollsEnded = Ended;
		}
		bWasGettingUp = bGettingUp;
		if (GetUpStarts.Num() > 0 && bGettingUp)
		{
			FGetUpStart& Start = GetUpStarts.Last();
			// (Counted in frames, as C47's window is: at another frame rate a time compared as a number can lose its last frame.)
			const int32 Since = FrameIndex - Start.Frame;
			const bool bInSecond = Since <= FMath::RoundToInt32(1.0 / FixedDt);
			const bool bInStart = Since <= FMath::RoundToInt32(0.3 / FixedDt);
			const bool bInGather = Since <= FMath::RoundToInt32(0.6 / FixedDt);
			const bool bInLong = Since <= FMath::RoundToInt32(1.2 / FixedDt);
			const bool bInThree = Since <= FMath::RoundToInt32(3.0 / FixedDt);
			for (int32 Side = 0; Side < 2 && bInThree; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps30)
					{
						Start.HandMps30 = Mps;
						Start.HandMps30AtS = Since * FixedDt;
						Start.HandMps30Hand = Hands[Side];
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					Start.FootMps30 = FMath::Max(Start.FootMps30, Foot->GetUnrealWorldVelocity().Size() * 0.01);
				}
			}
			Start.Frames = bInSecond ? Since : Start.Frames;
			Start.Frames12 = bInLong ? Since : Start.Frames12;
			for (int32 Side = 0; Side < 2 && bInLong; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance() && Foot && Foot->IsValidBodyInstance())
				{
					// The start itself: the speeds, and the change of each velocity from the frame before (from the second frame on),
					// over the first 0.6 s and over the first 1.2 s.
					const FVector HandNow = Hand->GetUnrealWorldVelocity();
					const FVector FootNow = Foot->GetUnrealWorldVelocity();
					const double HandAccel = Start.bVelocitySeen ? (HandNow - Start.HandVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					const double FootAccel = Start.bVelocitySeen ? (FootNow - Start.FootVelocityCmS[Side]).Size() * 0.01 / FixedDt : 0.0;
					Start.HandMps12 = FMath::Max(Start.HandMps12, HandNow.Size() * 0.01);
					Start.FootMps12 = FMath::Max(Start.FootMps12, FootNow.Size() * 0.01);
					Start.HandAccel12Mps2 = FMath::Max(Start.HandAccel12Mps2, HandAccel);
					Start.FootAccel12Mps2 = FMath::Max(Start.FootAccel12Mps2, FootAccel);
					if (bInGather)
					{
						Start.HandMps06 = FMath::Max(Start.HandMps06, HandNow.Size() * 0.01);
						Start.FootMps06 = FMath::Max(Start.FootMps06, FootNow.Size() * 0.01);
						if (HandAccel > Start.HandAccelMps2)
						{
							Start.HandAccelAtS = Since * FixedDt;
							Start.HandAccelHand = Hands[Side];
							Start.HandAccelHeightCm = Hand->GetUnrealWorldTransform().GetLocation().Z;
						}
						Start.HandAccelMps2 = FMath::Max(Start.HandAccelMps2, HandAccel);
						Start.FootAccelMps2 = FMath::Max(Start.FootAccelMps2, FootAccel);
					}
					Start.HandVelocityCmS[Side] = HandNow;
					Start.FootVelocityCmS[Side] = FootNow;
				}
			}
			Start.bVelocitySeen = Start.bVelocitySeen || bInLong;
			for (int32 Side = 0; Side < 2 && bInSecond; ++Side)
			{
				const FBodyInstance* Hand = Mesh->GetBodyInstance(Hands[Side]);
				const FBodyInstance* Foot = Mesh->GetBodyInstance(Feet[Side]);
				if (Hand && Hand->IsValidBodyInstance())
				{
					const double Mps = Hand->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.HandMps)
					{
						Start.HandMps = Mps;
						Start.Hand = Hands[Side];
					}
					if (bInStart)
					{
						Start.HandTravelCm = FMath::Max(Start.HandTravelCm, FVector::Dist(Hand->GetCOMPosition(), Start.HandFromCm[Side]));
					}
				}
				if (Foot && Foot->IsValidBodyInstance())
				{
					const double Mps = Foot->GetUnrealWorldVelocity().Size() * 0.01;
					if (Mps > Start.FootMps)
					{
						Start.FootMps = Mps;
						Start.Foot = Feet[Side];
					}
				}
			}

		}
	}

	// C47: how far each struck body has gone 0.2 s after its blow began (read only).
	for (FBlowTrack& Blow : Blows)
	{
		if (Blow.TravelCm < 0.0 && FrameIndex - Blow.Frame >= FMath::RoundToInt32(0.2 / FixedDt))
		{
			const FBodyInstance* Struck = Mesh->GetBodyInstance(Blow.Body);
			Blow.TravelCm = Struck && Struck->IsValidBodyInstance() ? FVector::Dist(Struck->GetCOMPosition(), Blow.FromCm) : 0.0;
		}
	}

	// The state sampled here is the one after FrameIndex + 1 steps.
	const bool bSettled = (FrameIndex + 1) * FixedDt > Spec.SettleS + DtToleranceS;

	bool bAtRest = true;
	for (const FSandboxBodySample& Body : Bodies)
	{
		const FVector Location = Body.WorldTransform.GetLocation();
		if (Body.WorldTransform.ContainsNaN() || Body.LinearVelocity.ContainsNaN() || Body.AngularVelocityRad.ContainsNaN())
		{
			bSawNaN = true;
			continue;
		}
		if (Location.SizeSquared() > BoundsRadiusCm * BoundsRadiusCm)
		{
			bLeftBounds = true;
		}

		const double Speed = Body.LinearVelocity.Size();
		const double AngularSpeed = Body.AngularVelocityRad.Size();
		MaxBodySpeedCmS = FMath::Max(MaxBodySpeedCmS, Speed);
		MaxAngularSpeedRadS = FMath::Max(MaxAngularSpeedRadS, AngularSpeed);
		MinBodyZCm = FMath::Min(MinBodyZCm, Location.Z);
		if (Speed > RestLinearSpeedCmS || AngularSpeed > RestAngularSpeedRadS)
		{
			bAtRest = false;
		}
		if (bSettled)
		{
			MaxSettledSpeedCmS = FMath::Max(MaxSettledSpeedCmS, Speed);
			MaxSettledAngularSpeedRadS = FMath::Max(MaxSettledAngularSpeedRadS, AngularSpeed);
			FVector2D& Fastest = SettledBodySpeeds.FindOrAdd(Body.Bone, FVector2D::ZeroVector);
			Fastest.X = FMath::Max(Fastest.X, Speed);
			Fastest.Y = FMath::Max(Fastest.Y, AngularSpeed);
			SettledBodyBoxes.FindOrAdd(Body.Bone, FBox(ForceInit)) += Body.CenterOfMass;
		}
		if (Body.Bone == PelvisBone)
		{
			FinalPelvisDriftCm = FVector::Dist(Location, PelvisStartCm);
			MaxPelvisDriftCm = FMath::Max(MaxPelvisDriftCm, FinalPelvisDriftCm);
			// Decision 18's drag (the owner's answer to question 16, decision 451): how far a hand's hold takes the pelvis, level, from where
			// it was as the body was first held (read only).
			bool bHeld = false;
			if (EffectorRig)
			{
				for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
				{
					bHeld = bHeld || (Effector && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Mesh);
				}
			}
			if (bHeld && !bHeldPelvisStarted)
			{
				bHeldPelvisStarted = true;
				HeldPelvisStartCm = Location;
			}
			if (bHeld)
			{
				MaxHeldPelvisTravelCm = FMath::Max(MaxHeldPelvisTravelCm, FVector::Dist2D(Location, HeldPelvisStartCm));
			}
			FinalPelvisHeightCm = Location.Z - Spec.SpawnLocationCm.Z;
			if (FallFrame < 0 && FinalPelvisHeightCm < FallenPelvisHeightFraction * PelvisStartHeightCm)
			{
				FallFrame = FrameIndex;
			}
		}
		if (Body.Bone == HeadBone)
		{
			MinHeadHeightCm = FMath::Min(MinHeadHeightCm, Body.CenterOfMass.Z - Spec.SpawnLocationCm.Z);
		}

		BodyHash = HashTransform(Body.WorldTransform, BodyHash);
	}
	if (!bAtRest)
	{
		LastActiveFrame = FrameIndex;
	}

	// The hands are part of the run: they are held to the same checks and go into the same hash. (A run
	// without hands hashes exactly what it did before there were any.)
	if (EffectorRig)
	{
		const TArray<TObjectPtr<USandboxEffectorComponent>>& Effectors = EffectorRig->GetEffectors();
		for (int32 Index = 0; Index < Effectors.Num(); ++Index)
		{
			// The body that is the hand now: the ball, or the open hand's plate.
			const FTransform Transform = Effectors[Index]->GetHandTransform();
			if (Transform.ContainsNaN())
			{
				bSawNaN = true;
				continue;
			}
			if (Transform.GetLocation().SizeSquared() > BoundsRadiusCm * BoundsRadiusCm)
			{
				bLeftBounds = true;
			}
			BodyHash = HashTransform(Transform, BodyHash);
			if (EffectorFirstContactFrame[Index] < 0 && Effectors[Index]->GetStats().ContactFrames > 0)
			{
				EffectorFirstContactFrame[Index] = FrameIndex;
			}
			TrackEffector(Index, *Effectors[Index], Transform.GetLocation(), Bodies);
			TrackGrabLead(Index, *Effectors[Index]);
		}
		PreviousBodies = Bodies;
	}
	FScenarioStage::TellBodyOfHolds(EffectorRig, Ragdoll);
	// R10, step 1: the viewer is told whether or not the body perceives (only what a behaviour's switch asks reads it); the hands too
	// (step 8's rest: give_hand reaches for an open one; nothing else reads them without perception); the feet and the things only to a
	// body that perceives, as before.
	FSandboxSeen Viewer;
	// Where the viewer was at the start of the step just made: a path written from a body is put there by ApplyDueEvents, after this, in
	// the frame its event falls due, so a frame later is the first time it can be told where it is (the independent reading's find: one
	// frame of a path not yet put at its body).
	const bool bViewer = TellViewer(FrameIndex * FixedDt, Viewer);
	if (Spec.bPerception || bViewer || EffectorRig)
	{
		// Without perception the rig gives the player's capsule (a viewer), if it has one, and the hands.
		FScenarioStage::TellBodyWhatMoves(EffectorRig.Get(), Spec.bPerception ? TConstArrayView<TObjectPtr<AActor>>(Props) : TConstArrayView<TObjectPtr<AActor>>(),
			Ragdoll, bViewer ? TConstArrayView<FSandboxSeen>(&Viewer, 1) : TConstArrayView<FSandboxSeen>(), !Spec.bPerception);
	}

	// The scenario's things with mass: part of the run and of its hash. (A run without any hashes what it did before.)
	for (int32 Index = 0; Index < Props.Num(); ++Index)
	{
		const AActor* Prop = Props[Index];
		const UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
		const FBodyInstance* PropBody = Box ? Box->GetBodyInstance() : nullptr;
		if (!PropBody || !PropBody->IsValidBodyInstance())
		{
			continue;
		}
		const FTransform Transform = PropBody->GetUnrealWorldTransform();
		if (Transform.ContainsNaN())
		{
			bSawNaN = true;
			continue;
		}
		if (Transform.GetLocation().SizeSquared() > BoundsRadiusCm * BoundsRadiusCm)
		{
			bLeftBounds = true;
		}
		BodyHash = HashTransform(Transform, BodyHash);
		FPropTrack& Track = PropTracks[Index];
		Track.TravelCm = FMath::Max(Track.TravelCm, FVector::Dist(Transform.GetLocation(), Track.Start));
		Track.MaxSpeedCmS = FMath::Max(Track.MaxSpeedCmS, PropBody->GetUnrealWorldVelocity().Size());
		// The throw's measure (read only): the frame its last hand lets go, its speed and that hand's speed the frame before.
		if (EffectorRig)
		{
			int32 HeldBy = 0;
			FVector HandVelocity = FVector::ZeroVector;
			for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
			{
				if (Effector && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Box)
				{
					++HeldBy;
					HandVelocity += Effector->GetHandVelocity();
				}
			}
			if (Track.HeldBy > 0 && HeldBy == 0)
			{
				Track.ReleaseSpeedCmS = PropBody->GetUnrealWorldVelocity().Size();
				Track.ReleaseHandSpeedCmS = Track.HandVelocityCmS.Size();
				Track.ReleaseSpinRadS = PropBody->GetUnrealWorldAngularVelocityInRadians().Size();
				Track.ReleaseVelocityCmS = PropBody->GetUnrealWorldVelocity();
				Track.ReleaseComCm = PropBody->GetCOMPosition();
				// A new throw: what it meets is its own.
				Track.ThrownMetS = -1.0;
				Track.ThrownMetBone = NAME_None;
				Track.ThrownMetSpeedCmS = -1.0;
				Track.ThrownImpulseNs = -1.0;
				Track.ThrownStruckChangeCmS = -1.0;
				// What it lay on or was pushed against before it was taken up is not what it came down on.
				Track.WorldFirstS = -1.0;
				Track.WorldFirstWhat.Reset();
				Track.WorldFirstSpeedCmS = -1.0;
				Track.WorldTouches = 0;
				Track.WorldLastContactS = -1.0;
				Track.BounceCm = -1.0;
				Track.FloorPathCm = 0.0;
				Track.TurnedAfterTouchRad = 0.0;
				Track.LastMovingS = -1.0;
				Track.WorldFirstComCm = FVector::ZeroVector;
				Track.WorldFirstInLevel = FVector::ZeroVector;
				Track.ReboundCmS = -1.0;
				Track.ReboundCm = -1.0;
				Track.WorldTunnelFrames = 0;
				// The state seen here is after FrameIndex + 1 steps (as series.csv counts them).
				Track.ReleaseS = (FrameIndex + 1) * FixedDt;
			}
			Track.HeldBy = HeldBy;
			Track.HandVelocityCmS = HeldBy > 0 ? HandVelocity / HeldBy : FVector::ZeroVector;
		}
		// A held thing's blow (decision 474; read only): of the frames a held thing comes within reach of a body of the character (from
		// points along the longest axis of each of its boxes against that body's shapes that collide), the one it came fastest, and what
		// that body's speed does in the next PropStruckWindowS (a touch before the blow, the stick laid on the shoulder as it is wound up,
		// is a slower meeting).
		{
			// Within reach: the box's surface within this of the body's (a probe's tolerance, not tuning); the points along each box's
			// longest axis; how long after the meeting the struck body's change of speed is read (a blow's own time, as the hand's 0.15 s).
			constexpr double PropReachCm = 0.5;
			constexpr int32 PropAxisPoints = 13;
			constexpr double PropStruckWindowS = 0.15;
			const double NowS = (FrameIndex + 1) * FixedDt;
			const UBodySetup* Setup = PropBody->GetBodySetup();
			TSet<FName> WithinNow;
			if (Track.HeldBy > 0 && Setup)
			{
				// Each body's nearest point of the thing this frame, from points along the middle line of each of its shapes: a box's
				// longest axis, its thickness the smaller half of the other two; a turned thing's capsule's axis, its thickness the radius
				// (the bat, decision 495, is capsules alone, and its blows were not read before the throws of item 4).
				TMap<FName, TPair<double, FVector>> Nearest;
				const auto Probe = [&](const FVector& FromCm, const FVector& ToCm, double Thick, int32 Points)
				{
					for (int32 Point = 0; Point < Points; ++Point)
					{
						const FVector World = Points > 1 ? FMath::Lerp(FromCm, ToCm, double(Point) / (Points - 1)) : FromCm;
						for (const FSandboxBodySample& Sample : Bodies)
						{
							const FBodyInstance* Part = Mesh->GetBodyInstance(Sample.Bone);
							FVector OnBody;
							const float Distance = Part ? SandboxShapes::DistanceToBody(*Part, World, OnBody) : -1.0f;
							TPair<double, FVector>* Best = Nearest.Find(Sample.Bone);
							if (Distance >= 0.0f && (!Best || Distance - Thick < Best->Key))
							{
								Nearest.Add(Sample.Bone, TPair<double, FVector>(Distance - Thick, World));
							}
						}
					}
				};
				for (const FKBoxElem& Elem : Setup->AggGeom.BoxElems)
				{
					const FTransform ElemWorld = Elem.GetTransform() * Transform;
					const double Half[3] = { Elem.X * 0.5, Elem.Y * 0.5, Elem.Z * 0.5 };
					const int32 Long = Half[0] >= Half[1] && Half[0] >= Half[2] ? 0 : Half[1] >= Half[2] ? 1 : 2;
					FVector From = FVector::ZeroVector;
					FVector To = FVector::ZeroVector;
					From[Long] = -Half[Long];
					To[Long] = Half[Long];
					Probe(ElemWorld.TransformPosition(From), ElemWorld.TransformPosition(To), FMath::Min(Half[(Long + 1) % 3], Half[(Long + 2) % 3]), PropAxisPoints);
				}
				// A capsule's points no further apart than this along its axis (a probe's spacing, not tuning: a bat's 84 cm are about
				// 25 points, as the stick's 13 over its length were near 7 cm apart).
				constexpr double PropCapsulePointCm = 4.0;
				for (const FKSphylElem& Elem : Setup->AggGeom.SphylElems)
				{
					const FTransform ElemWorld = Elem.GetTransform() * Transform;
					const FVector Half(0.0, 0.0, Elem.Length * 0.5);
					Probe(ElemWorld.TransformPosition(-Half), ElemWorld.TransformPosition(Half), Elem.Radius,
						FMath::Max(2, FMath::CeilToInt32(Elem.Length / PropCapsulePointCm) + 1));
				}
				for (const TPair<FName, TPair<double, FVector>>& Each : Nearest)
				{
					if (Each.Value.Key > PropReachCm)
					{
						continue;
					}
					WithinNow.Add(Each.Key);
					if (Track.Within.Contains(Each.Key))
					{
						continue;
					}
					const FName NearestBone = Each.Key;
					const FVector PointVelocity = Track.LastVelocity + FVector::CrossProduct(Track.LastAngular, Each.Value.Value - Track.LastCom);
					const FVector* BoneBefore = PropLastBoneVelocity.Find(NearestBone);
					const FVector Before = BoneBefore ? *BoneBefore : FVector::ZeroVector;
					const double Speed = (PointVelocity - Before).Size();
					if (Speed > Track.MetSpeedCmS)
					{
						Track.MetS = NowS;
						Track.MetBone = NearestBone;
						Track.StruckBefore = Before;
						Track.MetSpeedCmS = Speed;
						Track.StruckChangeCmS = 0.0;
					}
				}
			}
			Track.Within = MoveTemp(WithinNow);
			if (Track.MetS >= 0.0 && NowS - Track.MetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
			{
				if (const FSandboxBodySample* Struck = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.MetBone; }))
				{
					Track.StruckChangeCmS = FMath::Max(Track.StruckChangeCmS, (Struck->LinearVelocity - Track.StruckBefore).Size());
				}
			}
			// What a thrown thing strikes (read only; item 4 of the owner's list of 8 December), from its own contact events of the step
			// just ended. A touch of the world is contact after this long without any: a bounce's flight is longer, a thing that rocks
			// or slides on the floor keeps touching (a probe's gap, not tuning: two frames).
			constexpr double PropTouchGapS = 2.0 / 90.0;
			const bool bThrown = Track.HeldBy == 0 && Track.ReleaseS >= 0.0;
			// The world's touches are counted of a thing no hand holds: from its last release, or from the run's start for one never
			// taken up (one dropped: item 5, the bounce and the roll). What a thing struck of the body is a throw's only.
			const bool bFree = Track.HeldBy == 0;
			const FVector ComNow = PropBody->GetCOMPosition();
			bool bWorldNow = false;
			for (const FPropTrack::FPendingHit& Hit : Track.PendingHits)
			{
				if (!Hit.bCharacter)
				{
					if (!bFree)
					{
						continue;
					}
					if (!bWorldNow && (Track.WorldLastContactS < 0.0 || NowS - Track.WorldLastContactS > PropTouchGapS + KINDA_SMALL_NUMBER))
					{
						++Track.WorldTouches;
						// A bounce is measured from where its touch was.
						Track.TouchComZ = ComNow.Z;
						Track.BounceCm = FMath::Max(Track.BounceCm, 0.0);
						if (Track.WorldFirstS < 0.0)
						{
							Track.WorldFirstS = NowS;
							Track.WorldFirstWhat = Hit.What;
							Track.WorldFirstSpeedCmS = Track.LastVelocity.Size();
							// (Decision 501, read only: where it touched and the level way it came in, for the reach of a throw and
							// a bounce off a wall.)
							Track.WorldFirstComCm = ComNow;
							Track.WorldFirstInLevel = FVector(Track.LastVelocity.X, Track.LastVelocity.Y, 0.0).GetSafeNormal();
							Track.ReboundCmS = 0.0;
							Track.ReboundCm = 0.0;
						}
					}
					bWorldNow = true;
					continue;
				}
				if (!bThrown)
				{
					// Before the throw what it rests on or is pushed against is not what a throw struck.
					continue;
				}
				if (Track.ThrownMetS < 0.0)
				{
					const FVector PointVelocity = Track.LastVelocity + FVector::CrossProduct(Track.LastAngular, Hit.PointCm - Track.LastCom);
					const FVector* BoneBefore = PropLastBoneVelocity.Find(Hit.Bone);
					Track.ThrownStruckBefore = BoneBefore ? *BoneBefore : FVector::ZeroVector;
					Track.ThrownMetS = NowS;
					Track.ThrownMetBone = Hit.Bone;
					Track.ThrownMetSpeedCmS = (PointVelocity - Track.ThrownStruckBefore).Size();
					Track.ThrownImpulseNs = 0.0;
					Track.ThrownStruckChangeCmS = 0.0;
				}
				if (NowS - Track.ThrownMetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
				{
					Track.ThrownImpulseNs += Hit.ImpulseNs;
				}
			}
			if (bWorldNow)
			{
				Track.WorldLastContactS = NowS;
			}
			Track.PendingHits.Reset();
			// After its first touch of the world (read only): how high it rose over each touch, the way its middle went over the floor,
			// how far it turned, and when it last moved. Still is under 2 cm/s and 0.2 rad/s: a probe's threshold, not tuning (a thing
			// at rest on the floor reads under a tenth of that).
			// A passage through the static world (decision 501, read only): the middle's line from the frame before to now meets a
			// static shape from outside, and its line back from now meets one from outside too: the middle is through, not sunk into a
			// surface for a frame (the review of the evening). Of a thing no hand holds, from its first letting go on.
			if (bThrown && Track.ReleaseS < NowS - KINDA_SMALL_NUMBER && FVector::DistSquared(Track.LastCom, ComNow) > 1.0)
			{
				FHitResult Passage;
				FCollisionQueryParams PassageQuery(SCENE_QUERY_STAT(SandboxPropPassage), false);
				PassageQuery.AddIgnoredActor(Prop);
				FHitResult Back;
				if (GetWorld()->LineTraceSingleByObjectType(Passage, Track.LastCom, ComNow, FCollisionObjectQueryParams(ECC_WorldStatic), PassageQuery) &&
					!Passage.bStartPenetrating &&
					GetWorld()->LineTraceSingleByObjectType(Back, ComNow, Track.LastCom, FCollisionObjectQueryParams(ECC_WorldStatic), PassageQuery) &&
					!Back.bStartPenetrating)
				{
					++Track.WorldTunnelFrames;
				}
			}
			if (bFree && Track.WorldFirstS >= 0.0)
			{
				constexpr double StillCmS = 2.0;
				constexpr double StillRadS = 0.2;
				const FVector Velocity = PropBody->GetUnrealWorldVelocity();
				const FVector Angular = PropBody->GetUnrealWorldAngularVelocityInRadians();
				// (Decision 501, read only: a bounce back against the way it came, its speed over the first PropReboundWindowS and how
				// far back its middle went; the window a probe's, not tuning: a bounce off a wall is over in a few frames.)
				constexpr double PropReboundWindowS = 0.1;
				if (!Track.WorldFirstInLevel.IsZero())
				{
					if (NowS - Track.WorldFirstS <= PropReboundWindowS + KINDA_SMALL_NUMBER)
					{
						Track.ReboundCmS = FMath::Max(Track.ReboundCmS, -FVector::DotProduct(Velocity, Track.WorldFirstInLevel));
					}
					Track.ReboundCm = FMath::Max(Track.ReboundCm, -FVector::DotProduct(ComNow - Track.WorldFirstComCm, Track.WorldFirstInLevel));
				}
				Track.BounceCm = FMath::Max(Track.BounceCm, ComNow.Z - Track.TouchComZ);
				if (NowS > Track.WorldFirstS + KINDA_SMALL_NUMBER)
				{
					Track.FloorPathCm += FVector::Dist2D(ComNow, Track.LastCom);
					Track.TurnedAfterTouchRad += Angular.Size() * FixedDt;
				}
				if (Velocity.Size() > StillCmS || Angular.Size() > StillRadS)
				{
					Track.LastMovingS = NowS;
				}
			}
			if (Track.ThrownMetS >= 0.0 && NowS - Track.ThrownMetS <= PropStruckWindowS + KINDA_SMALL_NUMBER)
			{
				if (const FSandboxBodySample* Struck = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.ThrownMetBone; }))
				{
					Track.ThrownStruckChangeCmS = FMath::Max(Track.ThrownStruckChangeCmS, (Struck->LinearVelocity - Track.ThrownStruckBefore).Size());
				}
			}
			Track.LastVelocity = PropBody->GetUnrealWorldVelocity();
			Track.LastAngular = PropBody->GetUnrealWorldAngularVelocityInRadians();
			Track.LastCom = PropBody->GetCOMPosition();
			Track.LastSeenS = NowS;
		}
	}
	for (const FSandboxBodySample& Sample : Bodies)
	{
		PropLastBoneVelocity.Add(Sample.Bone, Sample.LinearVelocity);
	}

	if (!bSawNaN)
	{
		MaxComDriftCm = FMath::Max(MaxComDriftCm, FVector::Dist2D(FSandboxBodyProbe::CenterOfMass(Bodies), ComStartCm));
	}

	FName FrameFastestJoint;
	const double JointSpeed = FSandboxBodyProbe::MaxJointAngularSpeedRadS(Mesh, &FrameFastestJoint);
	if (JointSpeed > MaxJointSpeedRadS)
	{
		MaxJointSpeedRadS = JointSpeed;
		FastestJoint = FrameFastestJoint;
	}

	// Joints pushed past their limits. The first frames are left out, as for stretch.
	if (FrameIndex >= JointSettleFrames)
	{
		for (const FConstraintInstance* Constraint : Mesh->Constraints)
		{
			FVector Angles = FVector::ZeroVector;
			FVector Ranges = FVector::ZeroVector;
			const double Violation = Constraint ? JointLimitViolationDeg(Mesh, *Constraint, &Angles, &Ranges) : 0.0;
			if (Constraint)
			{
				Natural.NoteLimit(Ragdoll->GetController(), Constraint->JointName, Violation);
			}
			if (Violation > MaxJointLimitViolationDeg)
			{
				MaxJointLimitViolationDeg = Violation;
				WorstLimitJoint = Constraint->JointName;
				WorstLimitAnglesDeg = Angles;
				WorstLimitLimitsDeg = Ranges;
				WorstLimitTimeS = (FrameIndex + 1) * FixedDt;
			}
		}
	}

	FSandboxBodyControlView View;
	if (const USandboxBodyController* Controller = Ragdoll->GetController())
	{
		if (bSettled)
		{
			const FSandboxAssistLoad& Load = Controller->GetAssistLoad();
			AssistForceShareSum += Load.ForceShare;
			AssistForceShareMax = FMath::Max(AssistForceShareMax, Load.ForceShare);
			AssistTorqueShareSum += Load.TorqueShare;
			AssistTorqueShareMax = FMath::Max(AssistTorqueShareMax, Load.TorqueShare);
			for (int32 Slot = 0; Slot < FSandboxAssistLoad::SlotCount; ++Slot)
			{
				AssistHorizontalShareSum[Slot] += Load.HorizontalShare[Slot];
				AssistVerticalShareSum[Slot] += Load.VerticalShare[Slot];
			}
			++AssistSamples;
		}
		// What the assist does while the body staggers (its hold on the pelvis stays, decision 237).
		if (Controller->GetState() == ESandboxBodyState::Stagger)
		{
			const double Share = Controller->GetAssistLoad().ForceShare;
			StaggerAssistShareSum += Share;
			StaggerAssistShareMax = FMath::Max(StaggerAssistShareMax, Share);
			const double Torque = Controller->GetAssistLoad().TorqueShare;
			StaggerTorqueShareSum += Torque;
			StaggerTorqueShareMax = FMath::Max(StaggerTorqueShareMax, Torque);
			++StaggerFrames;
		}

		// R3, step 1: the first fall's sense against what happens (read only). The sense was worked out at the start of the step just
		// made; the trunk's touch is told at the start of the step after it.
		// The first fall only: it begins with the first valid sense; it ends when the trunk has touched (that touch may already be
		// there on the fall's first tick, against a wall) or the body is no longer falling. Ticks with no sense in between (held up)
		// are left out.
		if (!bFallSenseDone)
		{
			const FSandboxFallSense& Sense = Controller->GetFallSense();
			const double SensedAtS = Controller->GetElapsedS() - FixedDt;
			const bool bFalling = Controller->GetState() == ESandboxBodyState::Falling;
			if (FallSenseForeseenS.Num() == 0 && Sense.bValid)
			{
				FallSenseStartS = SensedAtS;
				bFallSenseOther = Sense.bOther;
				FallSenseWay = Sense.Way;
				FallSenseStartComCm = Controller->GetBalance().CenterOfMass;
			}
			if (FallSenseForeseenS.Num() > 0 || Sense.bValid)
			{
				if (Controller->GetTrunkTouchedS() >= 0.0)
				{
					FallSenseImpactS = Controller->GetTrunkTouchedS();
					FallSenseImpactComCm = Controller->GetBalance().CenterOfMass;
					if (FallSenseForeseenS.Num() == 0)
					{
						FallSenseForeseenS.Add(SensedAtS + Sense.TimeToImpactS);
					}
					bFallSenseDone = true;
				}
				else if (!bFalling)
				{
					bFallSenseDone = true;
				}
				else if (Sense.bValid)
				{
					FallSenseForeseenS.Add(SensedAtS + Sense.TimeToImpactS);
				}
			}
		}
		// The same forces body by body and by direction, by state (decision 15). Body by body only while getting up, where the
		// budget is not 0.
		// While a clip leads the body (R4) its frames are the lead's, "led", whatever the state: the lead's budget is not 0, as the get-up's.
		if (bSettled)
		{
			const bool bClipLed = Controller->IsLedByClip();
			AuthorityTally.AddFrame(bClipLed ? FString(TEXT("led")) : FString(FSandboxBodyTuning::StateName(Controller->GetState())),
				Controller->GetAuthority().Entries, Controller->GetWeightN(), FixedDt, bClipLed || Controller->GetState() == ESandboxBodyState::GetUp);
		}
		if (Controller->GetState() == ESandboxBodyState::GetUp)
		{
			const double Share = Controller->GetAssistLoad().ForceShare;
			GetUpAssistShareSum += Share;
			GetUpAssistShareMax = FMath::Max(GetUpAssistShareMax, Share);
			GetUpTorqueShareMax = FMath::Max(GetUpTorqueShareMax, Controller->GetAssistLoad().TorqueShare);
			++GetUpFrames;
		}

		// The target pose: how far the muscles' targets are from the reference pose, and how well they hold it.
		Controller->GetControlView(View);
		if (StartAnchorsCm.Num() == 0)
		{
			for (const FSandboxAssistView& AssistView : View.Assists)
			{
				StartAnchorsCm.Add(AssistView.Bone, AssistView.Target.GetLocation());
			}
		}
		PoseOffsetMaxDeg = 0.0;
		PoseOffsetJoint = NAME_None;
		double ErrorSumDeg = 0.0;
		int32 Driven = 0;
		const bool bStaggering = Controller->GetState() == ESandboxBodyState::Stagger;
		StaggerErrorFrames += bStaggering ? 1 : 0;
		for (const FSandboxMuscleView& Muscle : View.Muscles)
		{
			if (bStaggering && Muscle.bDriven)
			{
				const double StaggerDeg = FMath::RadiansToDegrees(Muscle.ErrorRad);
				double& Worst = StaggerErrorWorstDeg.FindOrAdd(Muscle.ChildBone);
				Worst = FMath::Max(Worst, StaggerDeg);
				StaggerErrorSumDeg.FindOrAdd(Muscle.ChildBone) += StaggerDeg;
			}
			const double OffsetDeg = FMath::RadiansToDegrees(Muscle.TargetOffsetRad);
			if (OffsetDeg > PoseOffsetMaxDeg)
			{
				PoseOffsetMaxDeg = OffsetDeg;
				PoseOffsetJoint = Muscle.ChildBone;
			}
			if (Muscle.bDriven)
			{
				const double ErrorDeg = FMath::RadiansToDegrees(Muscle.ErrorRad);
				ErrorSumDeg += ErrorDeg;
				++Driven;
				if (bSettled && Controller->GetState() == ESandboxBodyState::Standing && ErrorDeg > PoseErrorWorstDeg)
				{
					PoseErrorWorstDeg = ErrorDeg;
					PoseErrorWorstJoint = Muscle.ChildBone;
				}
			}
		}
		if (bSettled && Controller->GetState() == ESandboxBodyState::Standing && Driven > 0)
		{
			const double MeanDeg = ErrorSumDeg / Driven;
			PoseErrorSumDeg += MeanDeg;
			PoseErrorMeanMaxDeg = FMath::Max(PoseErrorMeanMaxDeg, MeanDeg);
			++PoseErrorFrames;
		}

		if (Controller->GetStateLog().Num() != SeenStateChanges)
		{
			// The timeline is kept in the run's own time, like everything else in the result: a state seen
			// here for the first time is the one the physics step of this frame was made in.
			for (int32 Index = SeenStateChanges; Index < Controller->GetStateLog().Num(); ++Index)
			{
				const FSandboxStateChange& Change = Controller->GetStateLog()[Index];
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetNumberField(TEXT("t"), FrameIndex * FixedDt);
				Entry->SetNumberField(TEXT("frame"), FrameIndex);
				Entry->SetStringField(TEXT("state"), FSandboxBodyTuning::StateName(Change.State));
				Entry->SetStringField(TEXT("reason"), Change.Reason);
				StateTimeline.Add(MakeShared<FJsonValueObject>(Entry));
				if (Change.State == ESandboxBodyState::Falling && FallingStartFrame < 0)
				{
					FallingStartFrame = FrameIndex;
					LastUnrestFrame = FrameIndex;
					ComAtFallStartCm = FSandboxBodyProbe::CenterOfMass(Bodies);
				}
			}

			// A new state brings its own tuning. That is not a tuning change: only an edited file or an
			// override counts as one, so the values to compare the next change against start here.
			SeenStateChanges = Controller->GetStateLog().Num();
			if (Controller->GetTuningChangeCount() == SeenTuningChanges)
			{
				Controller->GetTuning().ListValues(LastTuningValues);
			}
		}

		if (Controller->GetTuningChangeCount() != SeenTuningChanges)
		{
			// The controller took new values before this frame's physics step: an edited tuning file or an
			// override. Recorded with what changed, so the metrics can be read against it.
			SeenTuningChanges = Controller->GetTuningChangeCount();
			bInputPending = true;
			TArray<TPair<FString, double>> Values;
			Controller->GetTuning().ListValues(Values);
			const TSharedRef<FJsonObject> Changed = MakeShared<FJsonObject>();
			for (int32 Index = 0; Index < Values.Num() && Index < LastTuningValues.Num(); ++Index)
			{
				if (Values[Index].Value != LastTuningValues[Index].Value)
				{
					const TSharedRef<FJsonObject> FromTo = MakeShared<FJsonObject>();
					FromTo->SetNumberField(TEXT("from"), LastTuningValues[Index].Value);
					FromTo->SetNumberField(TEXT("to"), Values[Index].Value);
					Changed->SetObjectField(Values[Index].Key, FromTo);
				}
			}
			LastTuningValues = MoveTemp(Values);

			const TSharedRef<FJsonObject> Change = MakeShared<FJsonObject>();
			Change->SetNumberField(TEXT("frame"), FrameIndex);
			Change->SetNumberField(TEXT("t"), FrameIndex * FixedDt);
			Change->SetNumberField(TEXT("pelvis_height_cm"), FinalPelvisHeightCm);
			Change->SetObjectField(TEXT("values"), Changed);
			TuningChanges.Add(MakeShared<FJsonValueObject>(Change));
		}
	}

	// Energy, rest, balance and penetration of this frame, for any simulated body: summed up for the result
	// and written to series.csv. All of it is read from the bodies and asked of the scene; nothing is changed.
	if (Spec.bSimulate && !bSawNaN)
	{
		const USandboxBodyController* Controller = Ragdoll->GetController();
		const ESandboxBodyState State = Controller ? Controller->GetState() : ESandboxBodyState::Standing;
		const double KineticJ = FSandboxBodyProbe::KineticEnergyJ(Bodies);
		const double PotentialJ = FSandboxBodyProbe::PotentialEnergyJ(Bodies, GravityCmS2, FloorZCm);
		double RmsSpeedMps = 0.0;
		double RmsAngularSpeedRadS = 0.0;
		FSandboxBodyProbe::MassWeightedSpeeds(Bodies, RmsSpeedMps, RmsAngularSpeedRadS);
		PeakKineticJ = FMath::Max(PeakKineticJ, KineticJ);
		FinalKineticJ = KineticJ;
		FinalPotentialJ = PotentialJ;
		ComFinalCm = FSandboxBodyProbe::CenterOfMass(Bodies);

		// A hand that touched something in this step fed or drained the body, as a scripted impulse does; and so did one that pulls on
		// what it holds (a grab passes bodies and touches nothing, but it pulls: a throw's hands put 80 J into a lying body, the fifth
		// window of 28 November, and the limit is for energy nobody put in). A hold that hardly pulls is no input: the watch stays awake
		// for what the solver might give a held body. What this leaves unseen (the independent reading of the fifth window): while a hand
		// pulls harder than this (a drag takes 300 N and more), energy the grab's joint or the solver puts into the held body is counted
		// as the hand's; telling the two apart needs the hand's own work on the body, which nothing measures yet.
		constexpr double PullingN = 50.0;
		if (EffectorRig)
		{
			int32 ContactFrames = 0;
			bool bPulling = false;
			for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
			{
				ContactFrames += Effector->GetStats().ContactFrames;
				bPulling = bPulling || (Effector->IsGrabbing() && Effector->GetGrabForceN() > PullingN);
			}
			bInputPending |= ContactFrames != SeenEffectorContactFrames || bPulling;
			SeenEffectorContactFrames = ContactFrames;
		}

		// The energy of a body nothing acts on can only fall. A body under control is watched while it is
		// falling or lying, when its muscles are weak and its assist is off; upright it holds itself up.
		const bool bDown = Controller && (State == ESandboxBodyState::Falling || State == ESandboxBodyState::Lying);
		const bool bEnergyWatched = FrameIndex >= JointSettleFrames && (!Controller || bDown);
		if (!bEnergyWatched || bInputPending)
		{
			EnergyFloorJ = TNumericLimits<double>::Max();
		}
		if (bEnergyWatched)
		{
			const double TotalJ = KineticJ + PotentialJ;
			if (EnergyFloorJ != TNumericLimits<double>::Max() && TotalJ - EnergyFloorJ > MaxEnergyGainJ)
			{
				MaxEnergyGainJ = TotalJ - EnergyFloorJ;
				MaxEnergyGainFrame = FrameIndex;
			}
			EnergyFloorJ = FMath::Min(EnergyFloorJ, TotalJ);
		}
		if (bInputPending)
		{
			LastOutsideFrame = FrameIndex;
		}
		bInputPending = false;

		// The breath of a lying body that nothing from outside has acted on for a second is no unrest of its fall: it begins only once
		// the body has lain behaviour.breath_after_s, so that the fall's rest is read before it. (FR-66's body breathing on its side
		// read 0.22 rad/s against the rest's 0.2, and its fall, at rest 1.1 s after it began, counted as at rest only at 4.4 s.)
		constexpr double BreathAloneAfterS = 1.0;
		const bool bBreathAlone = Controller && Controller->GetBehaviourView().BreathWeightNow > 0.0 &&
			(LastOutsideFrame < 0 || (FrameIndex - LastOutsideFrame) * FixedDt >= BreathAloneAfterS);
		// Decision 137: while palms hold a place of the body that lies (its face after a knockdown, a struck place under a cover), the rest
		// is judged by the trunk and the legs: the arms, the neck and the head are the hold's.
		double RestSpeedMps = RmsSpeedMps;
		double RestAngularRadS = RmsAngularSpeedRadS;
		if (Controller && (Controller->GetBehaviourView().bPalmsHoldLyingNow || Controller->GetBehaviourView().bArmsSettlingNow))
		{
			TArray<FSandboxBodySample> TrunkAndLegs;
			for (const FSandboxBodySample& Sample : Bodies)
			{
				const FString Name = Sample.Bone.ToString();
				if (!Name.Contains(TEXT("arm")) && !Name.StartsWith(TEXT("hand")) && !Name.StartsWith(TEXT("clavicle")) && !Name.StartsWith(TEXT("neck")) &&
					Name != TEXT("head"))
				{
					TrunkAndLegs.Add(Sample);
				}
			}
			FSandboxBodyProbe::MassWeightedSpeeds(TrunkAndLegs, RestSpeedMps, RestAngularRadS);
		}
		// Audit 10 (life.lie_rest): nor is the settling of a body that has lain a while (it begins life.lie_rest_after_s after the body
		// lay down, with nothing from outside for a second): the fall's rest is read before it.
		const bool bSettlingAlone = Controller && Controller->GetBehaviourView().bLieSettlingNow &&
			(LastOutsideFrame < 0 || (FrameIndex - LastOutsideFrame) * FixedDt >= BreathAloneAfterS);
		if (FallingStartFrame >= 0 && !bBreathAlone && !bSettlingAlone && (RestSpeedMps > RestRmsSpeedMps || RestAngularRadS > RestRmsAngularSpeedRadS))
		{
			LastUnrestFrame = FrameIndex;
		}

		// Balance, as the body senses it itself, while it is upright.
		FSandboxBalanceView Balance;
		if (Controller)
		{
			Controller->MeasureBalance(Balance);
		}
		const bool bUpright = Controller && USandboxBodyController::IsUprightState(State);
		if (Balance.bValid && bUpright)
		{
			// From the first frame on: a push can land on the first frame after the settle time.
			TrackFeet(*Controller, Balance, *Mesh, (FrameIndex + 1) * FixedDt);
			if (Controller->IsStepNeeded())
			{
				if (StepNeededFrames == 0)
				{
					FirstStepNeededFrame = FrameIndex;
				}
				++StepNeededFrames;
			}
			if (bSettled)
			{
				MinDecisionMarginCm = FMath::Min(MinDecisionMarginCm, Controller->GetDecisionMarginCm());
			}
		}
		if (Controller)
		{
			AnkleLeanMaxDeg = FMath::Max(AnkleLeanMaxDeg, Controller->GetAnkleLeanDeg().Size());
			HipBendMaxDeg = FMath::Max(HipBendMaxDeg, Controller->GetHipBendDeg().Size());
			LeanMaxCm = FMath::Max(LeanMaxCm, Controller->GetLeanCm().Size());
			SustainedMaxN = FMath::Max(SustainedMaxN, Controller->GetPressureN().Size());
		}
		if (Balance.bValid && bUpright && bSettled)
		{
			++BalanceFrames;
			++FeetFrames[FMath::Clamp(Balance.StandingFeet.Num(), 0, 2)];
			if (Balance.IsSupported())
			{
				++SupportedFrames;
				MinComMarginCm = FMath::Min(MinComMarginCm, Balance.CenterOfMassMarginCm);
				ComMarginSum += Balance.CenterOfMassMarginCm;
				MinCaptureMarginCm = FMath::Min(MinCaptureMarginCm, Balance.CaptureMarginCm);
				CaptureMarginSum += Balance.CaptureMarginCm;
				CaptureOutsideFrames += Balance.CaptureMarginCm < 0.0 ? 1 : 0;
				const double WeightN = FSandboxBodyProbe::TotalMassKg(Bodies) * GravityCmS2 * 0.01;
				SupportShareSum += WeightN > 0.0 ? (Balance.FootForceN[0] + Balance.FootForceN[1]) / WeightN : 0.0;
			}
			else
			{
				++UnsupportedFrames;
			}
		}

		// Penetration. The first frames may still be closing what the spawn pose overlapped.
		FSandboxPenetration Penetration;
		const AActor* const NotTheWorld[] = { EffectorRig.Get() };
		FSandboxBodyProbe::MeasurePenetration(Mesh, NotTheWorld, Penetration);
		UnmeasuredShapes = Penetration.UnmeasuredShapes;
		SelfCollisionPairs = Penetration.SelfPairs;
		if (FrameIndex < JointSettleFrames)
		{
			SpawnWorldPenetrationCm = FMath::Max(SpawnWorldPenetrationCm, Penetration.WorldCm);
			SpawnSelfPenetrationCm = FMath::Max(SpawnSelfPenetrationCm, Penetration.SelfCm);
		}
		else
		{
			if (Penetration.WorldCm > MaxWorldPenetrationCm)
			{
				MaxWorldPenetrationCm = Penetration.WorldCm;
				WorldPenetrationBone = Penetration.WorldBone;
				WorldPenetrationInto = Penetration.WorldInto;
				WorldPenetrationFrame = FrameIndex;
			}
			if (Penetration.SelfCm > MaxSelfPenetrationCm)
			{
				MaxSelfPenetrationCm = Penetration.SelfCm;
				SelfPenetrationBoneA = Penetration.SelfBoneA;
				SelfPenetrationBoneB = Penetration.SelfBoneB;
				SelfPenetrationFrame = FrameIndex;
			}
		}

		if (Series.IsEmpty())
		{
			Series = TEXT("t,state,feet,foot_left_n,foot_right_n,kinetic_j,potential_j,rms_speed_mps,rms_angular_speed_rads,com_margin_cm,capture_margin_cm,penetration_world_cm,penetration_self_cm,assist_force_share,fastest_joint_rads,fastest_joint,decision_margin_cm,pelvis_tilt_deg,pelvis_drop_cm,com_height_cm,com_speed_mps,com_down_mps,com_x_cm,com_y_cm\n");
		}
		const auto Optional = [](bool bHave, double Value, int32 Digits) { return bHave ? FString::Printf(TEXT("%.*f"), Digits, Value) : FString(); };
		// decision_margin_cm is the margin the controller decides on (the whole sole of every foot the floor touches),
		// beside the two measured on the part of the soles that touches: a body can be inside the one and outside the
		// other, and what it then does is read off these three.
		// (The last five, L5's step 1: what the fall is decided on, the pelvis's tilt and its drop while the body is upright, and the
		// centre of mass over its support: its height, its speed over the floor and its speed downward.)
		Series += FString::Printf(TEXT("%.4f,%s,%s,%s,%s,%.3f,%.3f,%.4f,%.4f,%s,%s,%.3f,%.3f,%s,%.2f,%s,%s,%s,%s,%s,%s,%s,%s,%s\n"),
			(FrameIndex + 1) * FixedDt,
			Controller ? FSandboxBodyTuning::StateName(State) : TEXT("passive"),
			*Optional(Balance.bValid, Balance.StandingFeet.Num(), 0),
			*Optional(Balance.bValid, Balance.FootForceN[0], 1),
			*Optional(Balance.bValid, Balance.FootForceN[1], 1),
			KineticJ, PotentialJ, RmsSpeedMps, RmsAngularSpeedRadS,
			*Optional(Balance.bValid && Balance.IsSupported(), Balance.CenterOfMassMarginCm, 2),
			*Optional(Balance.bValid && Balance.IsSupported(), Balance.CaptureMarginCm, 2),
			Penetration.WorldCm, Penetration.SelfCm,
			*Optional(Controller != nullptr, Controller ? Controller->GetAssistLoad().ForceShare : 0.0, 4),
			JointSpeed, FrameFastestJoint.IsNone() ? TEXT("") : *FrameFastestJoint.ToString(),
			*Optional(Controller != nullptr && Balance.bValid, Controller ? Controller->GetDecisionMarginCm() : 0.0, 2),
			*Optional(Controller != nullptr && Controller->GetPelvisTiltDeg() >= 0.0, Controller ? Controller->GetPelvisTiltDeg() : 0.0, 2),
			*Optional(Controller != nullptr && Controller->GetPelvisTiltDeg() >= 0.0, Controller ? Controller->GetPelvisDropCm() : 0.0, 2),
			*Optional(Balance.bValid, Balance.CenterOfMass.Z - Balance.SupportHeightCm, 2),
			*Optional(Balance.bValid, FVector2D(Balance.Velocity.X, Balance.Velocity.Y).Size() * 0.01, 3),
			*Optional(Balance.bValid, -Balance.Velocity.Z * 0.01, 3),
			// Where the centre of mass is over the floor (C32: which way a throw carries the body).
			*Optional(Balance.bValid, Balance.CenterOfMass.X, 2),
			*Optional(Balance.bValid, Balance.CenterOfMass.Y, 2));
	}

	if (Spec.bSimulate && !bSawNaN)
	{
		FNaturalFrame NaturalFrame;
		NaturalFrame.Frame = FrameIndex;
		NaturalFrame.bSettled = bSettled;
		NaturalFrame.Mesh = Mesh;
		NaturalFrame.Controller = Ragdoll->GetController();
		NaturalFrame.Bodies = &Bodies;
		NaturalFrame.View = &View;
		Natural.Sample(NaturalFrame);
	}

	// A physics asset can be authored with joint anchors that do not coincide in the reference pose.
	// The solver closes that gap in the first steps; it is reported on its own and kept out of the
	// stretch metric, which is about how far joints are pulled apart during the run.
	FName FrameWorstJoint;
	const double Stretch = FSandboxBodyProbe::MaxJointStretchCm(Mesh, &FrameWorstJoint);
	if (FrameIndex == 0)
	{
		InitialJointOffsetCm = Stretch;
	}
	// A body that is not simulated has no joints being solved: the gap between its anchors is the one the
	// asset was authored with, reported above, and not a stretch.
	else if (Spec.bSimulate && FrameIndex >= JointSettleFrames && Stretch > MaxJointStretchCm)
	{
		MaxJointStretchCm = Stretch;
		WorstJoint = FrameWorstJoint;
	}

	for (const FPin& Pin : Pins)
	{
		if (const FBodyInstance* Pinned = Mesh->GetBodyInstance(Pin.Body))
		{
			MaxPinErrorCm = FMath::Max(MaxPinErrorCm, FVector::Dist(Pinned->GetUnrealWorldTransform().GetLocation(), Pin.WorldLocation));
		}
	}

	// Component-space bone transforms are what rendering and animation see. Hashing them separately from
	// the bodies is what lets a headless run be compared with a rendered one.
	const TArray<FTransform>& Bones = Mesh->GetComponentSpaceTransforms();
	for (const FTransform& Bone : Bones)
	{
		BoneHash = HashTransform(Bone, BoneHash);
	}

	FinalKineticEnergyJ = FSandboxBodyProbe::TranslationalKineticEnergyJ(Bodies);
	TotalMassKg = FSandboxBodyProbe::TotalMassKg(Bodies);

	const double SimTimeS = (FrameIndex + 1) * FixedDt;
	const bool bLastFrame = FrameIndex + 1 >= TotalFrames;
	if (bWriteTrace && (bLastFrame || SimTimeS + DtToleranceS >= NextCheckpointTimeS))
	{
		while (NextCheckpointTimeS <= SimTimeS + DtToleranceS)
		{
			NextCheckpointTimeS += Spec.CheckpointIntervalS;
		}

		Checkpoints.Add(MakeCheckpoint(SimTimeS, FrameIndex, Bodies, Bones));
	}
}

void UScenarioRunnerSubsystem::TrackGrabLead(int32 Index, const USandboxEffectorComponent& Effector)
{
	// C28 (docs/natural-body.md, its arm_lead_s): along the way the hand's target went since the grab began, when the held body first went
	// 10 cm and the chest 5 cm. Read only: positions of bodies, no query of the world.
	constexpr double HeldLeadCm = 10.0;
	constexpr double ChestLeadCm = 5.0;
	constexpr double WayFromCm = 2.0;
	if (!EffectorGrabLeads.IsValidIndex(Index) || !Ragdoll)
	{
		return;
	}
	FGrabLead& Lead = EffectorGrabLeads[Index];
	USkeletalMeshComponent* Mesh = Ragdoll->GetBodyMesh();
	const bool bHolds = Mesh && Effector.IsGrabbing() && Effector.GetGrabbedComponent() == Mesh;
	if (Lead.bDone || (!bHolds && !Lead.bActive))
	{
		return;
	}
	if (!bHolds)
	{
		Lead.bActive = false;
		Lead.bDone = true;
		return;
	}
	const FBodyInstance* Held = Mesh->GetBodyInstance(Effector.GetGrabbedBone());
	const FBodyInstance* Chest = Mesh->GetBodyInstance(TEXT("spine_04"));
	if (!Held || !Chest || !Held->IsValidBodyInstance() || !Chest->IsValidBodyInstance())
	{
		return;
	}
	const double NowS = FrameIndex * FixedDt;
	if (!Lead.bActive)
	{
		Lead.bActive = true;
		Lead.Bone = Effector.GetGrabbedBone();
		Lead.BoneStart = Held->GetCOMPosition();
		Lead.ChestStart = Chest->GetCOMPosition();
		Lead.TargetStart = Effector.GetTarget().Location;
		Lead.StartS = NowS;
		return;
	}
	const FVector Way = Effector.GetTarget().Location - Lead.TargetStart;
	if (Way.Size() < WayFromCm)
	{
		return;
	}
	const FVector Along = Way.GetSafeNormal();
	if (Lead.BoneMovedS < 0.0 && FVector::DotProduct(Held->GetCOMPosition() - Lead.BoneStart, Along) >= HeldLeadCm)
	{
		Lead.BoneMovedS = NowS - Lead.StartS;
	}
	if (Lead.ChestMovedS < 0.0 && FVector::DotProduct(Chest->GetCOMPosition() - Lead.ChestStart, Along) >= ChestLeadCm)
	{
		Lead.ChestMovedS = NowS - Lead.StartS;
	}
}

void UScenarioRunnerSubsystem::TrackEffector(int32 Index, const USandboxEffectorComponent& Effector, const FVector& Center, const TArray<FSandboxBodySample>& Bodies)
{
	// Measured from outside, with scene queries on the state after this frame's step. Queries change
	// nothing, and they do not depend on the solver's contacts: a hand the solver let through is seen here.
	FEffectorTrack& Track = EffectorTracks[Index];
	const FSandboxEffectorStats& Stats = Effector.GetStats();
	// A hand that holds something collides with no body, by design: what it lies in then it has not gone through.
	const USkeletalMeshComponent* Mesh = Ragdoll && !Effector.IsPassingBodies() ? Ragdoll->GetBodyMesh() : nullptr;
	const UWorld& World = GetWorldRef();
	// The hand's own shape: the ball, or the open hand's plate where it is and as it is turned.
	FCollisionShape Sphere;
	FVector ShapeCenter;
	FQuat ShapeRotation;
	double RadiusCm = 0.0;
	Effector.GetProbe(Sphere, ShapeCenter, ShapeRotation, RadiusCm);

	// Penetration: how far the sphere would have to move to be clear of each thing it overlaps.
	double DepthCm = 0.0;
	// The way out of the deepest of them: the shape's middle is as far from its own surface that way as the
	// shape reaches that way from its middle.
	FVector DeepestWay = FVector::ZeroVector;
	FName Into;
	if (Mesh)
	{
		for (const FBodyInstance* Body : Mesh->Bodies)
		{
			FMTDResult Separation;
			if (Body && Body->IsValidBodyInstance() && SandboxShapes::OverlapTest(*Body, ShapeCenter, ShapeRotation, Sphere, &Separation) && Separation.Distance > DepthCm)
			{
				DepthCm = Separation.Distance;
				DeepestWay = Separation.Direction;
				Into = Mesh->GetBoneName(Body->InstanceBoneIndex);
			}
		}
	}
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (!Effector.IsPassingBodies())
	{
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	}
	FCollisionQueryParams NotTheHands(SCENE_QUERY_STAT(SandboxEffectorProbe), /*bTraceComplex*/ false);
	NotTheHands.AddIgnoredActor(EffectorRig);
	FCollisionQueryParams TheWorld = NotTheHands;
	if (Ragdoll)
	{
		// The character's bodies were asked one by one above.
		TheWorld.AddIgnoredActor(Ragdoll);
	}
	TArray<FOverlapResult> Overlaps;
	World.OverlapMultiByObjectType(Overlaps, ShapeCenter, ShapeRotation, Objects, Sphere, TheWorld);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		FMTDResult Separation;
		if (Component && Component->ComputePenetration(Separation, Sphere, ShapeCenter, ShapeRotation) && Separation.Distance > DepthCm)
		{
			DepthCm = Separation.Distance;
			DeepestWay = Separation.Direction;
			Into = Component->GetOwner() ? Component->GetOwner()->GetFName() : Component->GetFName();
		}
	}
	if (DepthCm > Track.MaxPenetrationCm)
	{
		Track.MaxPenetrationCm = DepthCm;
		Track.DeepestInto = Into;
	}

	// How far the shape reaches from its middle the way the deepest overlap would be left: a ball its radius
	// every way, the open hand's plate half its thickness flat on and half its length or width edge on. (Held
	// to half its thickness whatever way it lay, a plate that was 2 cm deep in a foot, not by its flat side,
	// was taken for a hand that had gone through.)
	double ReachCm = RadiusCm;
	if (Sphere.IsBox() && !DeepestWay.IsNearlyZero())
	{
		const FVector Local = ShapeRotation.UnrotateVector(DeepestWay.GetSafeNormal());
		const FVector Half = Sphere.GetBox();
		ReachCm = FMath::Abs(Local.X) * Half.X + FMath::Abs(Local.Y) * Half.Y + FMath::Abs(Local.Z) * Half.Z;
	}

	// Tunnelling: the centre of a sphere cannot get closer to a surface than its radius (nor the middle of the
	// open hand's plate than the plate reaches that way). If the straight line from where the centre was a frame ago
	// to where it is now crosses a surface, or the centre lies inside a shape, the hand went through
	// something. A snap is not motion and is left out; it fails the run on its own. Nor is the frame in
	// which the hand changes from the ball to the plate or back: the two have their middles in other places.
	const bool bMoved = Track.bHaveLast && Stats.Snaps == Track.LastSnaps && Stats.ShapeChanges == Track.LastShapeChanges;
	// A line that begins inside a shape leaves it and has not gone through it: the open hand that has just let go of a thing it
	// held round (the bat's handle through the middle of its plate) comes out of it; whether a hand is inside something is the
	// depth's to say, above (the throws of the owner's list of 8 December 2026).
	FHitResult Crossed;
	const bool bCrossed = bMoved && World.LineTraceSingleByObjectType(Crossed, Track.LastCenter, ShapeCenter, Objects, NotTheHands) &&
		!Crossed.bStartPenetrating;
	if (bCrossed || DepthCm >= ReachCm)
	{
		++Track.TunnelFrames;
		if (FirstTunnelFrame < 0)
		{
			FirstTunnelFrame = FrameIndex;
			FirstTunnelled = !bCrossed ? Into : !Crossed.BoneName.IsNone() ? Crossed.BoneName : Crossed.GetActor() ? Crossed.GetActor()->GetFName() : NAME_None;
		}
	}
	Track.LastCenter = ShapeCenter;
	Track.LastSnaps = Stats.Snaps;
	Track.LastShapeChanges = Stats.ShapeChanges;
	Track.bHaveLast = true;

	// The struck body: the body of the character the effector touched first, and how far it moves from
	// where it was just before (the sample of the frame before the one that brought the contact).
	if (!Track.bFirstContactSeen && Stats.ContactFrames > 0)
	{
		Track.bFirstContactSeen = true;
		const FSandboxBodySample* Before = PreviousBodies.FindByPredicate([&Stats](const FSandboxBodySample& Body) { return Body.Bone == Stats.FirstTouched; });
		if (Before)
		{
			Track.StruckBone = Stats.FirstTouched;
			Track.StruckStart = Before->CenterOfMass;
		}
	}
	if (!Track.StruckBone.IsNone())
	{
		if (const FSandboxBodySample* Now = Bodies.FindByPredicate([&Track](const FSandboxBodySample& Body) { return Body.Bone == Track.StruckBone; }))
		{
			Track.StruckDisplacementCm = FMath::Max(Track.StruckDisplacementCm, FVector::Dist(Now->CenterOfMass, Track.StruckStart));
		}
	}
}

void UScenarioRunnerSubsystem::MoveProps(double SimTimeS)
{
	for (int32 Index = PropMoves.Num() - 1; Index >= 0; --Index)
	{
		FPropMove& Move = PropMoves[Index];
		AActor* Prop = Props.IsValidIndex(Move.Prop) ? Props[Move.Prop] : nullptr;
		UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
		FBodyInstance* PropBody = Box ? Box->GetBodyInstance() : nullptr;
		if (!PropBody || !PropBody->IsValidBodyInstance() || SimTimeS > Move.EndS + DtToleranceS)
		{
			PropMoves.RemoveAt(Index);
			continue;
		}
		// By a strong spring to a point that moves (a velocity set from outside is undone by the floor's friction within the step).
		const FTransform Now = PropBody->GetUnrealWorldTransform();
		if (!Move.Spring)
		{
			Move.Spring = MakeShared<FSandboxWorldSpring>();
			Move.Spring->Attach(PropBody, FTransform::Identity, this, /*bAngular*/ true);
			Move.Spring->SetLinear(200000.0, 0.1, 50000.0);
			Move.Spring->SetAngular(50000.0, 0.1, 50000.0);
			Move.TargetCm = Now.GetLocation();
		}
		const double Share = Move.RampS > 0.0 ? FMath::Clamp((SimTimeS - Move.StartS) / Move.RampS, 0.0, 1.0) : 1.0;
		const FVector VelocityCmS(Move.VelocityCmS.X * Share, Move.VelocityCmS.Y * Share, 0.0);
		Move.TargetCm += VelocityCmS * FixedDt;
		Move.Spring->SetTarget(FVector(Move.TargetCm.X, Move.TargetCm.Y, Now.GetLocation().Z), FQuat::Identity, VelocityCmS);
	}
}

bool UScenarioRunnerSubsystem::TellViewer(double SimTimeS, FSandboxSeen& OutViewer)
{
	OutViewer = FSandboxSeen();
	OutViewer.Name = ScenarioViewer::Name;
	OutViewer.Kind = ESandboxSeenKind::Viewer;
	if (ViewerSource)
	{
		FSandboxEffectorTarget Target;
		if (!ViewerSource->Evaluate(ScenarioViewer::Name, SimTimeS, Target))
		{
			return false;
		}
		OutViewer.LocationCm = Target.Location;
		OutViewer.VelocityCmS = Target.Velocity;
		return true;
	}
	// A replay: the head its session kept with the hands' targets of the step just made (the run's step FrameIndex). Before the recording
	// began the session showed the body no viewer (USandboxPlaySubsystem::TellPerception), and after its end the head stays where it was.
	const FSandboxTargetRecording* Recording = RecordedSource ? &RecordedSource->GetRecording() : nullptr;
	const int32 Frame = FrameIndex - RecordingStartFrame;
	if (!Recording || Recording->Heads.Num() == 0 || Frame < 0)
	{
		return false;
	}
	const int32 Clamped = FMath::Min(Frame, Recording->Heads.Num() - 1);
	OutViewer.LocationCm = Recording->Heads[Clamped];
	OutViewer.VelocityCmS = Clamped > 0 && Clamped == Frame ? (Recording->Heads[Clamped] - Recording->Heads[Clamped - 1]) / FixedDt : FVector::ZeroVector;
	return true;
}

void UScenarioRunnerSubsystem::FollowBones(double SimTimeS)
{
	// A trajectory that follows a body is moved by where the body went since the last frame (the source's keys are moved as a
	// whole, so a move by the difference keeps them measured from the body now). A later event of the same hand plays its own
	// trajectory; this one is then moved for nothing until its time is up.
	const USkeletalMeshComponent* BodyMesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	for (int32 Index = BoneFollows.Num() - 1; Index >= 0; --Index)
	{
		FBoneFollow& Follow = BoneFollows[Index];
		const FBodyInstance* Part = BodyMesh ? BodyMesh->GetBodyInstance(Follow.Bone) : nullptr;
		if (SimTimeS > Follow.UntilS + DtToleranceS || !Part || !Part->IsValidBodyInstance() || !EffectorSource.IsValid())
		{
			BoneFollows.RemoveAt(Index);
			continue;
		}
		const FVector NowCm = Part->GetCOMPosition();
		EffectorSource->ShiftPath(Follow.Effector, Follow.StartS, NowCm - Follow.LastCm);
		Follow.LastCm = NowCm;
	}
}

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
		if (Event.Type == TEXT("console"))
		{
			// The path a command typed into the console of a running session takes.
			if (GEngine && GEngine->Exec(&GetWorldRef(), *Event.Command))
			{
				++EventsApplied;
				bInputPending = true;
			}
			else
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: console command '%s' was not recognised"), Event.TimeS, *Event.Command);
			}
			continue;
		}
		if (Event.Type == TEXT("prop_move"))
		{
			const int32 PropIndex = Spec.Props.IndexOfByPredicate([&Event](const FScenarioProp& Each) { return Each.Name == Event.Prop; });
			if (PropIndex == INDEX_NONE)
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: no prop is named '%s'"), Event.TimeS, *Event.Prop.ToString());
				continue;
			}
			PropMoves.Add(FPropMove{ PropIndex, Event.VelocityMps * 100.0, Event.TimeS, Event.TimeS + Event.DurationS, Event.RampS });
			++EventsApplied;
			bInputPending = true;
			continue;
		}
		if (Event.Type == TEXT("viewer"))
		{
			// R10, step 1: as an effector's trajectory, in the viewer's own source; one written from a part of the body is put there now.
			if (!Event.AtBone.IsNone())
			{
				const USkeletalMeshComponent* BodyMesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
				const FBodyInstance* Part = BodyMesh ? BodyMesh->GetBodyInstance(Event.AtBone) : nullptr;
				if (!Part || !Part->IsValidBodyInstance() || !ViewerSource.IsValid() || !ViewerSource->ShiftPath(ScenarioViewer::Name, Event.TimeS, Part->GetCOMPosition()))
				{
					UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f: the viewer's path could not be put at '%s'"), Event.TimeS, *Event.AtBone.ToString());
					continue;
				}
			}
			++EventsApplied;
			continue;
		}
		if (Event.Type == TEXT("effector"))
		{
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
				continue;
			}
			if (EffectorRig && EffectorRig->FindEffector(Event.Effector))
			{
				++EventsApplied;
			}
			else
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f names effector '%s', which does not exist"), Event.TimeS, *Event.Effector.ToString());
			}
			continue;
		}
		if (Event.Type == TEXT("edit_tuning_file"))
		{
			FString Error;
			if (EditTuningFiles(Event, Error))
			{
				++EventsApplied;
			}
			else
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not edit the tuning files: %s"), Event.TimeS, *Error);
			}
			continue;
		}
		if (Event.Type == TEXT("tone"))
		{
			USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
			if (!Controller)
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f asks for a tone, and the body is not under active control"), Event.TimeS);
				continue;
			}
			const ESandboxTone Level = Event.ToneLevel == TEXT("limp") ? ESandboxTone::Limp : Event.ToneLevel == TEXT("relaxed") ? ESandboxTone::Relaxed
				: Event.ToneLevel == TEXT("braced") ? ESandboxTone::Braced : ESandboxTone::Ready;
			Controller->RequestTone(Level, Event.DurationS);
			++EventsApplied;
			bInputPending = true;
			continue;
		}
		if (Event.Type == TEXT("clip_pose"))
		{
			USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
			FString Error;
			if (!Controller)
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f asks for a clip's pose, and the body is not under active control"), Event.TimeS);
			}
			else if (Event.bRelease)
			{
				Controller->ReleaseClipPose();
				++EventsApplied;
				bInputPending = true;
			}
			else if (Controller->SetClipPose(Event.Clip, Event.ClipTimeS, Event.ClipRate, Error, Event.ClipLead))
			{
				if (!Event.ThenClip.IsEmpty() || Event.bReleaseAtEnd)
				{
					Controller->ChainClipPose(Event.ThenClip, Event.ThenLeaveS, Event.ThenFromS, Event.bReleaseAtEnd);
				}
				++EventsApplied;
				bInputPending = true;
			}
			else
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not ask for the pose of clip '%s': %s"), Event.TimeS, *Event.Clip, *Error);
			}
			continue;
		}

		FBodyInstance* Body = Mesh ? Mesh->GetBodyInstance(Event.Body) : nullptr;
		if (!Body || !Body->IsValidBodyInstance())
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f targets unknown body '%s'"), Event.TimeS, *Event.Body.ToString());
			continue;
		}
		if (Event.Type == TEXT("pin"))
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
		}
		else if (Event.Type == TEXT("foot_target"))
		{
			USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
			const FVector Target = Body->GetUnrealWorldTransform().GetLocation() + Event.OffsetCm;
			FString Error;
			if (!Controller || !Controller->SetFootTarget(Event.Body, Target, Event.Weight, Error))
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not place '%s': %s"), Event.TimeS, *Event.Body.ToString(),
					Controller ? *Error : TEXT("the body is not under active control"));
				continue;
			}
			FootTargets.RemoveAll([&Event](const FFootTarget& Placed) { return Placed.Body == Event.Body; });
			if (Event.Weight > 0.0)
			{
				FootTargets.Add(FFootTarget{ Event.Body, Target, Event.OffsetCm, Event.Weight });
			}
			bInputPending = true;
		}
		else if (Event.Type == TEXT("step"))
		{
			// A step asked for from outside, by the same machinery as a recovery step: the test of the swing alone.
			USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
			const FVector Target = Body->GetUnrealWorldTransform().GetLocation() + FVector(Event.OffsetCm.X, Event.OffsetCm.Y, 0.0);
			FString Error;
			if (!Controller || !Controller->RequestStep(Event.Body, Target, Error))
			{
				UE_LOG(LogSandbox, Error, TEXT("Scenario: event at t=%.3f could not step with '%s': %s"), Event.TimeS, *Event.Body.ToString(),
					Controller ? *Error : TEXT("the body is not under active control"));
				continue;
			}
			bInputPending = true;
		}
		else
		{
			// A blow lands at once. A push is spread evenly over the frames of its duration, the first
			// share now and the rest from ContinuePushes.
			const int32 Frames = FMath::Max(FMath::RoundToInt32(Event.DurationS / FixedDt), 1);
			const FVector ShareNs = Event.Direction * (Event.ImpulseNs / Frames);
			// C47: where the struck body is as the blow begins (read only, before the blow).
			{
				FBlowTrack& Blow = Blows.AddDefaulted_GetRef();
				Blow.TimeS = Event.TimeS;
				Blow.Body = Event.Body;
				Blow.ImpulseNs = Event.ImpulseNs;
				Blow.Frame = FrameIndex;
				Blow.FromCm = Body->GetCOMPosition();
				const USandboxBodyController* Struck = Ragdoll ? Ragdoll->GetController() : nullptr;
				Blow.State = Struck ? FSandboxBodyTuning::StateName(Struck->GetState()) : FString();
			}
			ApplyImpulse(Event.Body, ShareNs);
			if (Frames > 1)
			{
				Pushes.Add(FPush{ Event.Body, ShareNs, Frames - 1 });
				TArray<FSandboxBodySample> Bodies;
				FSandboxBodyProbe::SampleBodies(Mesh, Bodies);
				Natural.NotePush(FrameIndex + 1, Event.Body, ShareNs / FixedDt, Frames, Bodies);
			}
		}
		++EventsApplied;
	}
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

bool UScenarioRunnerSubsystem::FeetTravelCm(FVector2D& OutTravel) const
{
	const USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
	if (!Controller || !bStanceStartSeen)
	{
		return false;
	}
	const FBodyInstance* Left = Ragdoll->GetBodyMesh()->GetBodyInstance(Controller->GetTuning().Rig.FootLeft);
	const FBodyInstance* Right = Ragdoll->GetBodyMesh()->GetBodyInstance(Controller->GetTuning().Rig.FootRight);
	if (!Left || !Right || !Left->IsValidBodyInstance() || !Right->IsValidBodyInstance())
	{
		return false;
	}
	const FVector Travel = 0.5 * (Left->GetUnrealWorldTransform().GetLocation() + Right->GetUnrealWorldTransform().GetLocation()) - 0.5 * (FeetStartCm[0] + FeetStartCm[1]);
	OutTravel = FVector2D(Travel.X, Travel.Y);
	return true;
}

void UScenarioRunnerSubsystem::TrackFeet(const USandboxBodyController& Controller, const FSandboxBalanceView& Balance, const USkeletalMeshComponent& Mesh, double TimeS)
{
	const FName Feet[2] = { Controller.GetTuning().Rig.FootLeft, Controller.GetTuning().Rig.FootRight };
	{
		// L2 (C46), read only: where the feet and the pelvis stood at first, and how far a knee that carries the body bends.
		static const FName Thighs[2] = { FName(TEXT("thigh_l")), FName(TEXT("thigh_r")) };
		static const FName Calves[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
		const FBodyInstance* Both[2] = { Mesh.GetBodyInstance(Feet[0]), Mesh.GetBodyInstance(Feet[1]) };
		if (!bStanceStartSeen && Both[0] && Both[1] && Both[0]->IsValidBodyInstance() && Both[1]->IsValidBodyInstance())
		{
			bStanceStartSeen = true;
			FeetStartCm[0] = Both[0]->GetUnrealWorldTransform().GetLocation();
			FeetStartCm[1] = Both[1]->GetUnrealWorldTransform().GetLocation();
		}
		// How far apart the feet stand under an upright body.
		constexpr double WideFeetCm = 60.0;
		if (Controller.IsUpright() && Both[0] && Both[1] && Both[0]->IsValidBodyInstance() && Both[1]->IsValidBodyInstance())
		{
			const double ApartCm = FVector::Dist2D(Both[0]->GetUnrealWorldTransform().GetLocation(), Both[1]->GetUnrealWorldTransform().GetLocation());
			if (ApartCm > FeetApartMostCm)
			{
				FeetApartMostCm = ApartCm;
				FeetApartMostS = TimeS;
			}
			if (ApartCm > WideFeetCm && FeetTrackedS >= 0.0)
			{
				FeetWideS += TimeS - FeetTrackedS;
			}
			FeetTrackedS = TimeS;
		}
		else
		{
			FeetTrackedS = -1.0;
		}
		const double CarriesN = 0.2 * Controller.GetWeightN();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FBodyInstance* Thigh = Mesh.GetBodyInstance(Thighs[Side]);
			const FBodyInstance* Calf = Mesh.GetBodyInstance(Calves[Side]);
			if (Balance.FootForceN[Side] < CarriesN || !Thigh || !Calf || !Both[Side] || !Thigh->IsValidBodyInstance() || !Calf->IsValidBodyInstance() ||
				!Both[Side]->IsValidBodyInstance())
			{
				continue;
			}
			const FVector Knee = Calf->GetUnrealWorldTransform().GetLocation();
			const FVector Upper = (Knee - Thigh->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector Lower = (Both[Side]->GetUnrealWorldTransform().GetLocation() - Knee).GetSafeNormal();
			const double BendDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Upper, Lower), -1.0, 1.0)));
			if (BendDeg > SupportKneeMaxDeg)
			{
				SupportKneeMaxDeg = BendDeg;
				SupportKneeMaxS = TimeS;
				SupportKneeFoot = Feet[Side];
			}
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FBodyInstance* Foot = Mesh.GetBodyInstance(Feet[Side]);
		if (!Foot || !Foot->IsValidBodyInstance())
		{
			continue;
		}
		FFootTrack& Track = FootTracks[Side];
		// On the floor is touched by it at all: a foot that only carries less than the standing threshold has
		// not left the floor.
		const bool bStanding = Balance.FootForceN[Side] > 0.0;
		const FVector Location = Foot->GetUnrealWorldTransform().GetLocation();
		if (!Track.bSeen)
		{
			// The first look: where the foot is, nothing to compare with yet.
			Track.bSeen = true;
			Track.bStanding = bStanding;
			Track.LiftLocation = Location;
			Track.LiftTimeS = TimeS;
			continue;
		}
		if (Track.bStanding && !bStanding)
		{
			++FootLifts;
		}
		else if (!Track.bStanding && bStanding)
		{
			const FVector Way = Location - Track.LiftLocation;
			if (Way.Size2D() >= StepMinLengthCm && TimeS - Track.LiftTimeS >= StepMinAirS)
			{
				FStep& Step = Steps.AddDefaulted_GetRef();
				Step.Foot = Feet[Side];
				Step.LiftTimeS = Track.LiftTimeS;
				Step.LandTimeS = TimeS;
				Step.LengthCm = Way.Size2D();
				Step.DirectionDeg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)) + 360.0, 360.0);
				// Across the hips' line: the left foot to the right of the right foot, or the right to the left of the left.
				const FBodyInstance* Other = Mesh.GetBodyInstance(Feet[1 - Side]);
				const FBodyInstance* HipLeft = Mesh.GetBodyInstance(FName(TEXT("thigh_l")));
				const FBodyInstance* HipRight = Mesh.GetBodyInstance(FName(TEXT("thigh_r")));
				if (Other && HipLeft && HipRight && Other->IsValidBodyInstance() && HipLeft->IsValidBodyInstance() && HipRight->IsValidBodyInstance())
				{
					const FVector LeftWay = (HipLeft->GetUnrealWorldTransform().GetLocation() - HipRight->GetUnrealWorldTransform().GetLocation()).GetSafeNormal2D();
					const double Beyond = FVector::DotProduct(Location - Other->GetUnrealWorldTransform().GetLocation(), LeftWay);
					Step.CrossCm = Feet[Side].ToString().EndsWith(TEXT("_l")) ? -Beyond : Beyond;
				}
			}
		}
		if (bStanding)
		{
			// Where the foot stood last: the place it leaves from if it lifts in the next frame.
			Track.LiftLocation = Location;
			Track.LiftTimeS = TimeS;
		}
		Track.bStanding = bStanding;
	}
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

void UScenarioRunnerSubsystem::WriteGameTimes(FJsonObject& Root) const
{
	if (GameFrameT.Num() == 0 || GameSlotMs.Num() != FSandboxTiming::NumSlots)
	{
		return;
	}
	// AQ-1: wall-clock time of the game thread's parts a frame, headless or rendered; a part no scope of the run reached is left
	// out (absent, not 0). Measurement only: nothing in a run reads it.
	const TSharedRef<FJsonObject> Game = MakeShared<FJsonObject>();
	Game->SetNumberField(TEXT("frames"), GameFrameT.Num());
	for (int32 Slot = 0; Slot < FSandboxTiming::NumSlots; ++Slot)
	{
		const TArray<float>& Samples = GameSlotMs[Slot];
		if (GameSlotCalls[Slot] == 0 || Samples.Num() != GameFrameT.Num())
		{
			continue;
		}
		int32 Largest = 0;
		for (int32 Index = 1; Index < Samples.Num(); ++Index)
		{
			Largest = Samples[Index] > Samples[Largest] ? Index : Largest;
		}
		const TSharedRef<FJsonObject> Part = Summarise(Samples);
		Part->SetNumberField(TEXT("max_t"), GameFrameT[Largest]);
		Part->SetNumberField(TEXT("calls"), static_cast<double>(GameSlotCalls[Slot]));
		Game->SetObjectField(FSandboxTiming::Name(static_cast<ESandboxTimed>(Slot)), Part);
	}
	Root.SetObjectField(TEXT("game_ms"), Game);
}

void UScenarioRunnerSubsystem::Finish()
{
	// The hands were given their last targets after the body was last told what they hold: a grip that closed
	// or opened in the run's last frame is told now, so that the body's account and the hands' agree.
	FScenarioStage::TellBodyOfHolds(EffectorRig, Ragdoll);
	const double WallTimeS = FPlatformTime::Seconds() - WallStartS;
	const double SimTimeS = TotalFrames * FixedDt;
	const USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	const UPhysicsSettings* PhysicsSettings = UPhysicsSettings::Get();

	const bool bAtRestAtEnd = LastActiveFrame < TotalFrames - 1;
	const double TimeToRestS = (LastActiveFrame + 1) * FixedDt;

	// Checks. The first five always apply (two more for a body under active control); the rest come from the scenario's "expect" block.
	TArray<TSharedPtr<FJsonValue>> Checks;
	bool bPass = true;
	const auto AddCheck = [&Checks, &bPass](const FString& Name, bool bCheckPass, const TSharedPtr<FJsonValue>& Value, const TSharedPtr<FJsonValue>& Limit)
	{
		Checks.Add(MakeShared<FJsonValueObject>(MakeCheck(Name, bCheckPass, Value, Limit)));
		bPass &= bCheckPass;
	};

	AddCheck(TEXT("no_nan"), !bSawNaN, Boolean(bSawNaN), Boolean(false));
	AddCheck(TEXT("stays_in_bounds"), !bLeftBounds, Boolean(bLeftBounds), Boolean(false));
	AddCheck(TEXT("fixed_timestep"), DtViolations == 0, Number(DtViolations), Number(0));
	// The solver must keep its contacts in a fixed order (p.Chaos.Solver.Deterministic, set in
	// Config/DefaultEngine.ini): without it a run on a busy machine can differ from the one before it.
	const IConsoleVariable* SolverDeterministic = IConsoleManager::Get().FindConsoleVariable(TEXT("p.Chaos.Solver.Deterministic"));
	const int32 SolverDeterministicValue = SolverDeterministic ? SolverDeterministic->GetInt() : -1;
	AddCheck(TEXT("deterministic_solver"), SolverDeterministicValue == 1, Number(SolverDeterministicValue), Number(1));
	AddCheck(TEXT("all_events_applied"), EventsApplied == Spec.Events.Num(), Number(EventsApplied), Number(Spec.Events.Num()));
	if (Spec.Expect.RestWithinS.IsSet())
	{
		const double Limit = Spec.Expect.RestWithinS.GetValue();
		AddCheck(TEXT("rest_within_s"), bAtRestAtEnd && TimeToRestS <= Limit, bAtRestAtEnd ? Number(TimeToRestS) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxJointStretchCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxJointStretchCm.GetValue();
		AddCheck(TEXT("max_joint_stretch_cm"), Spec.bSimulate && MaxJointStretchCm <= Limit, Spec.bSimulate ? Number(MaxJointStretchCm) : Null(), Number(Limit));
	}

	const USandboxBodyController* Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
	const bool bHaveHead = MinHeadHeightCm != TNumericLimits<double>::Max();
	TArray<float> SortedStepMs = PhysicsStepMs;
	double PhysicsStepMeanMs = 0.0;
	for (const float Ms : SortedStepMs)
	{
		PhysicsStepMeanMs += Ms;
	}
	PhysicsStepMeanMs = SortedStepMs.Num() > 0 ? PhysicsStepMeanMs / SortedStepMs.Num() : 0.0;

	if (Spec.Control == EScenarioBodyControl::Active)
	{
		// One muscle per joint of the physics asset, or the body is only partly driven.
		const int32 Muscles = Controller ? Controller->GetMuscleCount() : 0;
		int32 Joints = 0;
		for (const FConstraintInstance* Constraint : Mesh ? Mesh->Constraints : TArray<FConstraintInstance*>())
		{
			Joints += Constraint && Constraint->GetLinearXMotion() == LCM_Locked && Constraint->GetLinearYMotion() == LCM_Locked &&
				Constraint->GetLinearZMotion() == LCM_Locked ? 1 : 0;
		}
		AddCheck(TEXT("every_joint_has_a_muscle"), Controller && Muscles == Joints, Number(Muscles), Number(Joints));
		// Bodies that may collide must not overlap in the pose the character is spawned in: they would push
		// each other apart from the first step on, and the pose could not be held.
		AddCheck(TEXT("spawn_pose_clear_of_itself"), SpawnSelfPenetrationCm <= SpawnSelfPenetrationLimitCm, Number(SpawnSelfPenetrationCm), Number(SpawnSelfPenetrationLimitCm));
	}
	if (Spec.Expect.MaxPelvisDriftCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxPelvisDriftCm.GetValue();
		AddCheck(TEXT("max_pelvis_drift_cm"), MaxPelvisDriftCm <= Limit, Number(MaxPelvisDriftCm), Number(Limit));
	}
	if (Spec.Expect.MinPelvisDriftCm.IsSet())
	{
		// For a scenario that must show a body was moved: slid over the floor, carried off.
		const double Limit = Spec.Expect.MinPelvisDriftCm.GetValue();
		AddCheck(TEXT("min_pelvis_drift_cm"), MaxPelvisDriftCm >= Limit, Number(MaxPelvisDriftCm), Number(Limit));
	}
	if (Spec.Expect.MinHeldPelvisTravelCm.IsSet())
	{
		const double Limit = Spec.Expect.MinHeldPelvisTravelCm.GetValue();
		AddCheck(TEXT("min_held_pelvis_travel_cm"), bHeldPelvisStarted && MaxHeldPelvisTravelCm >= Limit, bHeldPelvisStarted ? Number(MaxHeldPelvisTravelCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinHeadHeightCm.IsSet())
	{
		const double Limit = Spec.Expect.MinHeadHeightCm.GetValue();
		AddCheck(TEXT("min_head_height_cm"), bHaveHead && MinHeadHeightCm >= Limit, bHaveHead ? Number(MinHeadHeightCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxSettledSpeedMps.IsSet())
	{
		const double Limit = Spec.Expect.MaxSettledSpeedMps.GetValue();
		AddCheck(TEXT("max_settled_speed_mps"), MaxSettledSpeedCmS * 0.01 <= Limit, Number(MaxSettledSpeedCmS * 0.01), Number(Limit));
	}
	if (Spec.Expect.MaxSettledAngularSpeedRadS.IsSet())
	{
		const double Limit = Spec.Expect.MaxSettledAngularSpeedRadS.GetValue();
		AddCheck(TEXT("max_settled_angular_speed_rads"), MaxSettledAngularSpeedRadS <= Limit, Number(MaxSettledAngularSpeedRadS), Number(Limit));
	}
	if (Spec.Expect.MinSettledAngularSpeedRadS.IsSet())
	{
		const double Limit = Spec.Expect.MinSettledAngularSpeedRadS.GetValue();
		AddCheck(TEXT("min_settled_angular_speed_rads"), MaxSettledAngularSpeedRadS >= Limit, Number(MaxSettledAngularSpeedRadS), Number(Limit));
	}
	if (Spec.Expect.MinSettledHeadTravelCm.IsSet())
	{
		const double Limit = Spec.Expect.MinSettledHeadTravelCm.GetValue();
		const FBox* Box = SettledBodyBoxes.Find(HeadBone);
		const double TravelCm = Box ? Box->GetSize().Size() : 0.0;
		AddCheck(TEXT("min_settled_head_travel_cm"), Box && TravelCm >= Limit, Box ? Number(TravelCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxJointSpeedRadS.IsSet())
	{
		const double Limit = Spec.Expect.MaxJointSpeedRadS.GetValue();
		AddCheck(TEXT("max_joint_speed_rads"), MaxJointSpeedRadS <= Limit, Number(MaxJointSpeedRadS), Number(Limit));
	}
	if (Spec.Expect.MaxPhysicsStepMeanMs.IsSet())
	{
		const double Limit = Spec.Expect.MaxPhysicsStepMeanMs.GetValue();
		const bool bMeasured = SortedStepMs.Num() > 0;
		AddCheck(TEXT("max_physics_step_mean_ms"), bMeasured && PhysicsStepMeanMs <= Limit, bMeasured ? Number(PhysicsStepMeanMs) : Null(), Number(Limit));
	}

	const bool bFell = FallFrame >= 0;
	const double FallTimeS = (FallFrame + 1) * FixedDt;
	if (Spec.Expect.Fell.IsSet())
	{
		const bool bExpected = Spec.Expect.Fell.GetValue();
		AddCheck(TEXT("fell"), bFell == bExpected, Boolean(bFell), Boolean(bExpected));
	}
	if (Spec.Expect.MinFallTimeS.IsSet())
	{
		const double Limit = Spec.Expect.MinFallTimeS.GetValue();
		AddCheck(TEXT("min_fall_time_s"), !bFell || FallTimeS + DtToleranceS >= Limit, bFell ? Number(FallTimeS) : Null(), Number(Limit));
	}
	if (Spec.Expect.TuningChanges.IsSet())
	{
		const double Limit = Spec.Expect.TuningChanges.GetValue();
		AddCheck(TEXT("tuning_changes"), TuningChanges.Num() == Limit, Number(TuningChanges.Num()), Number(Limit));
	}
	if (Spec.Expect.MaxJointLimitViolationDeg.IsSet())
	{
		const double Limit = Spec.Expect.MaxJointLimitViolationDeg.GetValue();
		AddCheck(TEXT("max_joint_limit_violation_deg"), MaxJointLimitViolationDeg <= Limit, Number(MaxJointLimitViolationDeg), Number(Limit));
	}

	// The hands. A hand that was put back on its target did not get there by physics.
	double EffectorImpulseNs = 0.0;
	double EffectorForceN = 0.0;
	double EffectorFinalForceN = 0.0;
	int32 EffectorSnaps = 0;
	if (EffectorRig)
	{
		for (const USandboxEffectorComponent* Effector : EffectorRig->GetEffectors())
		{
			EffectorImpulseNs += Effector->GetStats().ContactImpulseNs;
			EffectorForceN = FMath::Max(EffectorForceN, Effector->GetMaxContactForceN());
			EffectorFinalForceN = FMath::Max(EffectorFinalForceN, Effector->GetContactForceN());
			EffectorSnaps += Effector->GetStats().Snaps;
		}
		AddCheck(TEXT("effectors_not_snapped"), EffectorSnaps == 0, Number(EffectorSnaps), Number(0));
	}

	// What the runner measured about the hands from outside. Tunnelling is never acceptable, so it is
	// checked in every run that has hands.
	double EffectorPenetrationCm = 0.0;
	int32 EffectorTunnelFrames = 0;
	double SlowestImpactMps = TNumericLimits<double>::Max();
	double SmallestStruckCm = TNumericLimits<double>::Max();
	if (EffectorRig)
	{
		const TArray<TObjectPtr<USandboxEffectorComponent>>& Effectors = EffectorRig->GetEffectors();
		for (int32 Index = 0; Index < Effectors.Num(); ++Index)
		{
			const FEffectorTrack& Track = EffectorTracks[Index];
			EffectorPenetrationCm = FMath::Max(EffectorPenetrationCm, Track.MaxPenetrationCm);
			EffectorTunnelFrames += Track.TunnelFrames;
			if (Effectors[Index]->GetStats().ContactFrames > 0)
			{
				SlowestImpactMps = FMath::Min(SlowestImpactMps, Effectors[Index]->GetStats().FirstContactSpeedCmS * 0.01);
			}
			if (!Track.StruckBone.IsNone())
			{
				SmallestStruckCm = FMath::Min(SmallestStruckCm, Track.StruckDisplacementCm);
			}
		}
		AddCheck(TEXT("effectors_not_tunnelled"), EffectorTunnelFrames == 0, Number(EffectorTunnelFrames), Number(0));
	}
	const bool bAnyImpact = SlowestImpactMps != TNumericLimits<double>::Max();
	const bool bAnyStruck = SmallestStruckCm != TNumericLimits<double>::Max();
	if (Spec.Expect.MaxEffectorPenetrationCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxEffectorPenetrationCm.GetValue();
		AddCheck(TEXT("max_effector_penetration_cm"), EffectorRig && EffectorPenetrationCm <= Limit, EffectorRig ? Number(EffectorPenetrationCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinEffectorImpactSpeedMps.IsSet())
	{
		const double Limit = Spec.Expect.MinEffectorImpactSpeedMps.GetValue();
		AddCheck(TEXT("min_effector_impact_speed_mps"), bAnyImpact && SlowestImpactMps >= Limit, bAnyImpact ? Number(SlowestImpactMps) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinFeltImpulseNs.IsSet())
	{
		const double Limit = Spec.Expect.MinFeltImpulseNs.GetValue();
		AddCheck(TEXT("min_felt_impulse_ns"), Controller && Controller->GetContactImpulseNs() >= Limit, Controller ? Number(Controller->GetContactImpulseNs()) : Null(), Number(Limit));
	}
	if (Spec.Props.Num() > 0)
	{
		// Every thing the scenario lists is there and simulated: a limit on how far or how fast a thing went
		// says nothing of a thing that was never made.
		int32 Made = 0;
		for (const AActor* Prop : Props)
		{
			const UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
			const FBodyInstance* PropBody = Box ? Box->GetBodyInstance() : nullptr;
			Made += PropBody && PropBody->IsValidBodyInstance() && PropBody->IsInstanceSimulatingPhysics() ? 1 : 0;
		}
		AddCheck(TEXT("props_simulated"), Made == Spec.Props.Num(), Number(Made), Number(Spec.Props.Num()));
	}
	if (Spec.Expect.MinPropTravelCm.IsSet() || Spec.Expect.MaxPropTravelCm.IsSet() || Spec.Expect.MaxPropSpeedMps.IsSet())
	{
		double LeastCm = TNumericLimits<double>::Max();
		double MostCm = 0.0;
		double FastestCmS = 0.0;
		for (const FPropTrack& Track : PropTracks)
		{
			LeastCm = FMath::Min(LeastCm, Track.TravelCm);
			MostCm = FMath::Max(MostCm, Track.TravelCm);
			FastestCmS = FMath::Max(FastestCmS, Track.MaxSpeedCmS);
		}
		const bool bAny = PropTracks.Num() > 0;
		if (Spec.Expect.MinPropTravelCm.IsSet())
		{
			const double Limit = Spec.Expect.MinPropTravelCm.GetValue();
			AddCheck(TEXT("min_prop_travel_cm"), bAny && LeastCm >= Limit, bAny ? Number(LeastCm) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxPropTravelCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxPropTravelCm.GetValue();
			AddCheck(TEXT("max_prop_travel_cm"), bAny && MostCm <= Limit, bAny ? Number(MostCm) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxPropSpeedMps.IsSet())
		{
			const double Limit = Spec.Expect.MaxPropSpeedMps.GetValue();
			AddCheck(TEXT("max_prop_speed_mps"), bAny && FastestCmS * 0.01 <= Limit, bAny ? Number(FastestCmS * 0.01) : Null(), Number(Limit));
		}
	}
	if (Spec.Expect.MinStruckDisplacementCm.IsSet())
	{
		const double Limit = Spec.Expect.MinStruckDisplacementCm.GetValue();
		AddCheck(TEXT("min_struck_displacement_cm"), bAnyStruck && SmallestStruckCm >= Limit, bAnyStruck ? Number(SmallestStruckCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinEffectorImpulseNs.IsSet())
	{
		const double Limit = Spec.Expect.MinEffectorImpulseNs.GetValue();
		AddCheck(TEXT("min_effector_impulse_ns"), EffectorRig && EffectorImpulseNs >= Limit, EffectorRig ? Number(EffectorImpulseNs) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxEffectorImpulseNs.IsSet())
	{
		const double Limit = Spec.Expect.MaxEffectorImpulseNs.GetValue();
		AddCheck(TEXT("max_effector_impulse_ns"), EffectorRig && EffectorImpulseNs <= Limit, EffectorRig ? Number(EffectorImpulseNs) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxEffectorForceN.IsSet())
	{
		const double Limit = Spec.Expect.MaxEffectorForceN.GetValue();
		AddCheck(TEXT("max_effector_force_n"), EffectorRig && EffectorForceN <= Limit, EffectorRig ? Number(EffectorForceN) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinEffectorFinalForceN.IsSet())
	{
		const double Limit = Spec.Expect.MinEffectorFinalForceN.GetValue();
		AddCheck(TEXT("min_effector_final_force_n"), EffectorRig && EffectorFinalForceN >= Limit, EffectorRig ? Number(EffectorFinalForceN) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxEffectorFinalForceN.IsSet())
	{
		const double Limit = Spec.Expect.MaxEffectorFinalForceN.GetValue();
		AddCheck(TEXT("max_effector_final_force_n"), EffectorRig && EffectorFinalForceN <= Limit, EffectorRig ? Number(EffectorFinalForceN) : Null(), Number(Limit));
	}

	// Balance, energy, the end of the fall and penetration.
	const bool bHaveMargins = Controller && SupportedFrames > 0;
	if (Spec.Expect.MinComMarginCm.IsSet())
	{
		const double Limit = Spec.Expect.MinComMarginCm.GetValue();
		AddCheck(TEXT("min_com_margin_cm"), bHaveMargins && UnsupportedFrames == 0 && MinComMarginCm >= Limit, bHaveMargins ? Number(MinComMarginCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinCaptureMarginCm.IsSet())
	{
		const double Limit = Spec.Expect.MinCaptureMarginCm.GetValue();
		AddCheck(TEXT("min_capture_margin_cm"), bHaveMargins && UnsupportedFrames == 0 && MinCaptureMarginCm >= Limit, bHaveMargins ? Number(MinCaptureMarginCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxEnergyGainJ.IsSet())
	{
		const double Limit = Spec.Expect.MaxEnergyGainJ.GetValue();
		AddCheck(TEXT("max_energy_gain_j"), Spec.bSimulate && MaxEnergyGainJ <= Limit, Spec.bSimulate ? Number(MaxEnergyGainJ) : Null(), Number(Limit));
	}
	const bool bWentDown = FallingStartFrame >= 0;
	const bool bRestAfterFall = bWentDown && LastUnrestFrame < TotalFrames - 1;
	const double RestAfterFallS = (LastUnrestFrame + 1 - FallingStartFrame) * FixedDt;
	if (Spec.Expect.MaxRestAfterFallS.IsSet())
	{
		const double Limit = Spec.Expect.MaxRestAfterFallS.GetValue();
		AddCheck(TEXT("max_rest_after_fall_s"), bRestAfterFall && RestAfterFallS <= Limit + DtToleranceS, bRestAfterFall ? Number(RestAfterFallS) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxBodyPenetrationCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxBodyPenetrationCm.GetValue();
		AddCheck(TEXT("max_body_penetration_cm"), Spec.bSimulate && MaxWorldPenetrationCm <= Limit, Spec.bSimulate ? Number(MaxWorldPenetrationCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxSelfPenetrationCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxSelfPenetrationCm.GetValue();
		AddCheck(TEXT("max_self_penetration_cm"), Spec.bSimulate && MaxSelfPenetrationCm <= Limit, Spec.bSimulate ? Number(MaxSelfPenetrationCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxPoseErrorMeanDeg.IsSet())
	{
		const double Limit = Spec.Expect.MaxPoseErrorMeanDeg.GetValue();
		const double Mean = PoseErrorFrames > 0 ? PoseErrorSumDeg / PoseErrorFrames : 0.0;
		AddCheck(TEXT("max_pose_error_mean_deg"), PoseErrorFrames > 0 && Mean <= Limit, PoseErrorFrames > 0 ? Number(Mean) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxFootTargetErrorCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxFootTargetErrorCm.GetValue();
		double Worst = -1.0;
		for (const FFootTarget& Placed : FootTargets)
		{
			Worst = FMath::Max(Worst, FootTargetErrorCm(Placed));
		}
		AddCheck(TEXT("max_foot_target_error_cm"), Worst >= 0.0 && Worst <= Limit, Worst >= 0.0 ? Number(Worst) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinPoseOffsetDeg.IsSet())
	{
		const double Limit = Spec.Expect.MinPoseOffsetDeg.GetValue();
		AddCheck(TEXT("min_pose_offset_deg"), PoseOffsetMaxDeg >= Limit, Number(PoseOffsetMaxDeg), Number(Limit));
	}
	if (Spec.Expect.MaxAssistForceShareMean.IsSet())
	{
		const double Limit = Spec.Expect.MaxAssistForceShareMean.GetValue();
		const double Mean = AssistSamples > 0 ? AssistForceShareSum / AssistSamples : 0.0;
		AddCheck(TEXT("max_assist_force_share_mean"), Controller && AssistSamples > 0 && Mean <= Limit, Controller && AssistSamples > 0 ? Number(Mean) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinPelvisAnchorShiftCm.IsSet())
	{
		const double Limit = Spec.Expect.MinPelvisAnchorShiftCm.GetValue();
		const double Shift = PelvisAnchorShiftCm();
		AddCheck(TEXT("min_pelvis_anchor_shift_cm"), Controller && Shift >= Limit, Controller ? Number(Shift) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinLeanCm.IsSet())
	{
		const double Limit = Spec.Expect.MinLeanCm.GetValue();
		AddCheck(TEXT("min_lean_cm"), Controller && LeanMaxCm >= Limit, Controller ? Number(LeanMaxCm) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxSteps.IsSet())
	{
		const double Limit = Spec.Expect.MaxSteps.GetValue();
		AddCheck(TEXT("max_steps"), Controller && Steps.Num() <= Limit, Controller ? Number(Steps.Num()) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinSteps.IsSet())
	{
		const double Limit = Spec.Expect.MinSteps.GetValue();
		AddCheck(TEXT("min_steps"), Controller && Steps.Num() >= Limit, Controller ? Number(Steps.Num()) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxLandingErrorCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxLandingErrorCm.GetValue();
		double Worst = -1.0;
		bool bAllLanded = Controller != nullptr;
		if (Controller)
		{
			for (const FSandboxStepRecord& Record : Controller->GetStepLog())
			{
				bAllLanded &= Record.LandS >= 0.0;
				Worst = FMath::Max(Worst, Record.LandS >= 0.0 ? FVector::Dist2D(Record.Landed, Record.Target) : 0.0);
			}
		}
		AddCheck(TEXT("max_landing_error_cm"), bAllLanded && Worst >= 0.0 && Worst <= Limit, Worst >= 0.0 ? Number(Worst) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxRecoverySteps.IsSet())
	{
		const double Limit = Spec.Expect.MaxRecoverySteps.GetValue();
		// Steps made for balance or asked for; a step that only brought the feet back together afterwards is not one.
		int32 Count = 0;
		if (Controller)
		{
			for (const FSandboxStepRecord& Record : Controller->GetStepLog())
			{
				Count += Record.bRegroup ? 0 : 1;
			}
		}
		AddCheck(TEXT("max_recovery_steps"), Controller && Count <= Limit, Controller ? Number(Count) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxStanceErrorCm.IsSet())
	{
		const double Limit = Spec.Expect.MaxStanceErrorCm.GetValue();
		const double Error = Controller ? Controller->GetStanceErrorCm() : 0.0;
		AddCheck(TEXT("max_stance_error_cm"), Controller && Error <= Limit, Controller ? Number(Error) : Null(), Number(Limit));
	}
	{
		// L2 (C45, C46), read only: the steps made for balance and those that followed one; where the feet ended; the knee that carried.
		int32 RecoveryCount = 0;
		int32 FollowCount = 0;
		if (Controller)
		{
			for (const FSandboxStepRecord& Record : Controller->GetStepLog())
			{
				RecoveryCount += Record.bRegroup ? 0 : 1;
				FollowCount += Record.bFollow ? 1 : 0;
			}
		}
		if (Spec.Expect.MinRecoverySteps.IsSet())
		{
			const double Limit = Spec.Expect.MinRecoverySteps.GetValue();
			AddCheck(TEXT("min_recovery_steps"), Controller && RecoveryCount >= Limit, Controller ? Number(RecoveryCount) : Null(), Number(Limit));
		}
		if (Spec.Expect.MinFollowSteps.IsSet())
		{
			const double Limit = Spec.Expect.MinFollowSteps.GetValue();
			AddCheck(TEXT("min_follow_steps"), Controller && FollowCount >= Limit, Controller ? Number(FollowCount) : Null(), Number(Limit));
		}
		FVector2D FeetTravel = FVector2D::ZeroVector;
		FVector2D FeetNow = FVector2D::ZeroVector;
		FVector2D FeetStance = FVector2D::ZeroVector;
		const bool bFeet = FeetTravelCm(FeetTravel) && Controller && Controller->GetFeetOffsetsCm(FeetNow, FeetStance);
		if (Spec.Expect.MinFeetTravelCm.IsSet())
		{
			const double Limit = Spec.Expect.MinFeetTravelCm.GetValue();
			AddCheck(TEXT("min_feet_travel_cm"), bFeet && FeetTravel.Size() >= Limit, bFeet ? Number(FeetTravel.Size()) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxFeetTravelCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxFeetTravelCm.GetValue();
			AddCheck(TEXT("max_feet_travel_cm"), bFeet && FeetTravel.Size() <= Limit, bFeet ? Number(FeetTravel.Size()) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxFeetApartErrorCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxFeetApartErrorCm.GetValue();
			const double Error = FMath::Abs(FMath::Abs(FeetNow.X) - FMath::Abs(FeetStance.X));
			AddCheck(TEXT("max_feet_apart_error_cm"), bFeet && Error <= Limit, bFeet ? Number(Error) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxFeetForeAftCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxFeetForeAftCm.GetValue();
			const double Error = FMath::Abs(FeetNow.Y - FeetStance.Y);
			AddCheck(TEXT("max_feet_fore_aft_cm"), bFeet && Error <= Limit, bFeet ? Number(Error) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxSupportKneeDeg.IsSet())
		{
			const double Limit = Spec.Expect.MaxSupportKneeDeg.GetValue();
			AddCheck(TEXT("max_support_knee_deg"), Controller && bStanceStartSeen && SupportKneeMaxDeg <= Limit, Controller && bStanceStartSeen ? Number(SupportKneeMaxDeg) : Null(), Number(Limit));
		}
	}

	// The states the body went through, as names joined by '>'.
	FString StateSequence;
	FString EndState;
	if (Controller)
	{
		for (const FSandboxStateChange& Change : Controller->GetStateLog())
		{
			EndState = FSandboxBodyTuning::StateName(Change.State);
			StateSequence += (StateSequence.IsEmpty() ? TEXT("") : TEXT(">")) + EndState;
		}
	}
	const auto Text = [](const FString& Value) -> TSharedPtr<FJsonValue> { return MakeShared<FJsonValueString>(Value); };
	if (Spec.Expect.EndState.IsSet())
	{
		AddCheck(TEXT("end_state"), Controller && EndState == Spec.Expect.EndState.GetValue(), Controller ? Text(EndState) : Null(), Text(Spec.Expect.EndState.GetValue()));
	}
	if (Spec.Expect.StateSequence.IsSet())
	{
		AddCheck(TEXT("state_sequence"), Controller && StateSequence == Spec.Expect.StateSequence.GetValue(), Controller ? Text(StateSequence) : Null(), Text(Spec.Expect.StateSequence.GetValue()));
	}
	if (Spec.Expect.DoubleOvers.IsSet())
	{
		const double Wanted = Spec.Expect.DoubleOvers.GetValue();
		AddCheck(TEXT("double_overs"), Controller && Controller->GetDoubleOverCount() == Wanted, Controller ? Number(Controller->GetDoubleOverCount()) : Null(), Number(Wanted));
	}
	if (Spec.Expect.Knockdowns.IsSet())
	{
		const double Wanted = Spec.Expect.Knockdowns.GetValue();
		AddCheck(TEXT("knockdowns"), Controller && Controller->GetKnockdownCount() == Wanted, Controller ? Number(Controller->GetKnockdownCount()) : Null(), Number(Wanted));
	}
	if (Spec.Expect.MaxFlinches.IsSet())
	{
		const double Limit = Spec.Expect.MaxFlinches.GetValue();
		int32 Flinches = 0;
		if (Controller)
		{
			for (const FSandboxStateChange& Change : Controller->GetStateLog())
			{
				Flinches += Change.State == ESandboxBodyState::Flinch ? 1 : 0;
			}
		}
		AddCheck(TEXT("max_flinches"), Controller && Flinches <= Limit, Controller ? Number(Flinches) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinGetUps.IsSet())
	{
		const double Limit = Spec.Expect.MinGetUps.GetValue();
		AddCheck(TEXT("min_get_ups"), Controller && Controller->GetGetUpView().Successes >= Limit, Controller ? Number(Controller->GetGetUpView().Successes) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxGetUps.IsSet())
	{
		const double Limit = Spec.Expect.MaxGetUps.GetValue();
		AddCheck(TEXT("max_get_ups"), Controller && Controller->GetGetUpView().Successes <= Limit, Controller ? Number(Controller->GetGetUpView().Successes) : Null(), Number(Limit));
	}
	if (Spec.Expect.MaxGetUpAttempts.IsSet())
	{
		const double Limit = Spec.Expect.MaxGetUpAttempts.GetValue();
		AddCheck(TEXT("max_get_up_attempts"), Controller && Controller->GetGetUpView().Attempts <= Limit, Controller ? Number(Controller->GetGetUpView().Attempts) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinGetUpAttempts.IsSet())
	{
		const double Limit = Spec.Expect.MinGetUpAttempts.GetValue();
		AddCheck(TEXT("min_get_up_attempts"), Controller && Controller->GetGetUpView().Attempts >= Limit, Controller ? Number(Controller->GetGetUpView().Attempts) : Null(), Number(Limit));
	}
	// Decision 17: a get-up that could not be led (its carry's springs could not be made; the body stays down) fails the run, whatever it expects;
	// the reason is in control.get_up.not_led. A run must not pass on a get-up it did not ask for.
	if (Controller && Controller->GetGetUpView().LedAttempts + Controller->GetGetUpView().NotLedAttempts > 0)
	{
		const int32 NotLed = Controller->GetGetUpView().NotLedAttempts;
		AddCheck(TEXT("get_up_led"), NotLed == 0, Number(NotLed), Number(0));
		if (NotLed > 0)
		{
			UE_LOG(LogSandbox, Error, TEXT("Scenario '%s': %d get-up attempt(s) asked for the led get-up and were not led: %s"), *Spec.Name, NotLed, *Controller->GetGetUpView().NotLed);
		}
	}
	// The hands of the run, none without a rig (the expectations below sum their counts).
	static const TArray<TObjectPtr<USandboxEffectorComponent>> NoEffectors;
	const TArray<TObjectPtr<USandboxEffectorComponent>>& AllEffectors = EffectorRig ? EffectorRig->GetEffectors() : NoEffectors;
	if (Spec.Expect.EffectorGripsOnBody.IsSet())
	{
		const double Wanted = Spec.Expect.EffectorGripsOnBody.GetValue();
		int32 Grips = 0;
		for (const USandboxEffectorComponent* Effector : AllEffectors)
		{
			Grips += Effector->GetStats().GripsOnBody;
		}
		AddCheck(TEXT("effector_grips_on_body"), EffectorRig && Grips == Wanted, EffectorRig ? Number(Grips) : Null(), Number(Wanted));
	}
	if (Spec.Expect.EffectorStrikes.IsSet())
	{
		int32 Strikes = 0;
		for (const USandboxEffectorComponent* Effector : AllEffectors)
		{
			Strikes += Effector->GetStats().Strikes;
		}
		const double Wanted = Spec.Expect.EffectorStrikes.GetValue();
		AddCheck(TEXT("effector_strikes"), EffectorRig && Strikes == Wanted, EffectorRig ? Number(Strikes) : Null(), Number(Wanted));
	}
	if (Spec.Expect.FaceAsksTaken.IsSet() || Spec.Expect.FaceAsksRefused.IsSet())
	{
		const USandboxFaceRigComponent* Face = Ragdoll ? Ragdoll->FindComponentByClass<USandboxFaceRigComponent>() : nullptr;
		int32 Taken = 0;
		int32 Refused = 0;
		for (const USandboxFaceRigComponent::FAsk& Ask : Face ? Face->GetAsks() : TArray<USandboxFaceRigComponent::FAsk>())
		{
			Taken += Ask.bTaken ? 1 : 0;
			Refused += Ask.bTaken ? 0 : 1;
		}
		if (Spec.Expect.FaceAsksTaken.IsSet())
		{
			AddCheck(TEXT("face_asks_taken"), Face && Taken == Spec.Expect.FaceAsksTaken.GetValue(), Face ? Number(Taken) : Null(), Number(Spec.Expect.FaceAsksTaken.GetValue()));
		}
		if (Spec.Expect.FaceAsksRefused.IsSet())
		{
			AddCheck(TEXT("face_asks_refused"), Face && Refused == Spec.Expect.FaceAsksRefused.GetValue(), Face ? Number(Refused) : Null(), Number(Spec.Expect.FaceAsksRefused.GetValue()));
		}
	}
	if (Spec.Expect.EffectorGrabs.IsSet() || Spec.Expect.EffectorGrabSlips.IsSet() || Spec.Expect.MaxGrabStretchCm.IsSet() || Spec.Expect.MinGrabFrames.IsSet() ||
		Spec.Expect.EffectorGrabOverloads.IsSet() || Spec.Expect.MaxGrabForceN.IsSet() || Spec.Expect.EffectorHandleGrabs.IsSet())
	{
		int32 Grabs = 0;
		int32 Slips = 0;
		int32 Frames = 0;
		int32 Overloads = 0;
		double StretchCm = 0.0;
		double ForceN = 0.0;
		for (const USandboxEffectorComponent* Effector : AllEffectors)
		{
			Grabs += Effector->GetStats().Grabs;
			Slips += Effector->GetStats().GrabSlips;
			Frames += Effector->GetStats().GrabFrames;
			Overloads += Effector->GetStats().GrabOverloads;
			StretchCm = FMath::Max(StretchCm, Effector->GetStats().MaxGrabStretchCm);
			ForceN = FMath::Max(ForceN, Effector->GetStats().MaxGrabForceN);
		}
		if (Spec.Expect.EffectorHandleGrabs.IsSet())
		{
			const double Wanted = Spec.Expect.EffectorHandleGrabs.GetValue();
			int32 ByHandle = 0;
			for (const USandboxEffectorComponent* Effector : AllEffectors)
			{
				ByHandle += Effector->GetStats().HandleGrabs;
			}
			AddCheck(TEXT("effector_handle_grabs"), EffectorRig && ByHandle == Wanted, EffectorRig ? Number(ByHandle) : Null(), Number(Wanted));
		}
		if (Spec.Expect.EffectorGrabOverloads.IsSet())
		{
			const double Wanted = Spec.Expect.EffectorGrabOverloads.GetValue();
			AddCheck(TEXT("effector_grab_overloads"), EffectorRig && Overloads == Wanted, EffectorRig ? Number(Overloads) : Null(), Number(Wanted));
		}
		if (Spec.Expect.MaxGrabForceN.IsSet())
		{
			const double Limit = Spec.Expect.MaxGrabForceN.GetValue();
			AddCheck(TEXT("max_grab_force_n"), EffectorRig && ForceN <= Limit, EffectorRig ? Number(ForceN) : Null(), Number(Limit));
		}
		if (Spec.Expect.EffectorGrabs.IsSet())
		{
			const double Wanted = Spec.Expect.EffectorGrabs.GetValue();
			AddCheck(TEXT("effector_grabs"), EffectorRig && Grabs == Wanted, EffectorRig ? Number(Grabs) : Null(), Number(Wanted));
		}
		if (Spec.Expect.EffectorGrabSlips.IsSet())
		{
			const double Wanted = Spec.Expect.EffectorGrabSlips.GetValue();
			AddCheck(TEXT("effector_grab_slips"), EffectorRig && Slips == Wanted, EffectorRig ? Number(Slips) : Null(), Number(Wanted));
		}
		if (Spec.Expect.MaxGrabStretchCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxGrabStretchCm.GetValue();
			AddCheck(TEXT("max_grab_stretch_cm"), EffectorRig && StretchCm <= Limit, EffectorRig ? Number(StretchCm) : Null(), Number(Limit));
		}
		if (Spec.Expect.MinGrabFrames.IsSet())
		{
			const double Limit = Spec.Expect.MinGrabFrames.GetValue();
			AddCheck(TEXT("min_grab_frames"), EffectorRig && Frames >= Limit, EffectorRig ? Number(Frames) : Null(), Number(Limit));
		}
	}
	if (Spec.Expect.EffectorShapeChanges.IsSet())
	{
		const double Wanted = Spec.Expect.EffectorShapeChanges.GetValue();
		int32 Changes = 0;
		for (const USandboxEffectorComponent* Effector : AllEffectors)
		{
			Changes += Effector->GetStats().ShapeChanges;
		}
		AddCheck(TEXT("effector_shape_changes"), EffectorRig && Changes == Wanted, EffectorRig ? Number(Changes) : Null(), Number(Wanted));
	}
	if (Spec.Expect.HitEvents.IsSet())
	{
		const double Wanted = Spec.Expect.HitEvents.GetValue();
		int32 Hits = 0;
		for (const FSandboxBodyEvent& Event : Controller ? Controller->GetEvents() : TArray<FSandboxBodyEvent>())
		{
			Hits += Event.Type == ESandboxBodyEventType::Hit ? 1 : 0;
		}
		AddCheck(TEXT("hit_events"), Controller && Hits == Wanted, Controller ? Number(Hits) : Null(), Number(Wanted));
	}
	if (Spec.Expect.GrabEvents.IsSet())
	{
		const double Wanted = Spec.Expect.GrabEvents.GetValue();
		int32 Grabbed = 0;
		for (const FSandboxBodyEvent& Event : Controller ? Controller->GetEvents() : TArray<FSandboxBodyEvent>())
		{
			Grabbed += Event.Type == ESandboxBodyEventType::Grabbed ? 1 : 0;
		}
		// And what the body was last told is what the hands hold of it now: a grab that the hands count and the
		// body never heard of, or a release it never heard of, shows here.
		int32 HeldNow = 0;
		for (const USandboxEffectorComponent* Effector : AllEffectors)
		{
			HeldNow += Effector && Ragdoll && Effector->IsGrabbing() && Effector->GetGrabbedComponent() == Ragdoll->GetBodyMesh() ? 1 : 0;
		}
		AddCheck(TEXT("grab_events"), Controller && Grabbed == Wanted && Controller->GetHolds().Num() == HeldNow, Controller ? Number(Grabbed) : Null(), Number(Wanted));
	}

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("ok"), true);
	Root->SetBoolField(TEXT("pass"), bPass);
	Root->SetStringField(TEXT("scenario"), Spec.Name);
	Root->SetStringField(TEXT("scenario_file"), ScenarioFile);
	Root->SetStringField(TEXT("engine_version"), FEngineVersion::Current().ToString());
	Root->SetBoolField(TEXT("rendered"), FApp::CanEverRender());
	Root->SetStringField(TEXT("map"), GetWorldRef().GetOutermost()->GetName());

	const TSharedRef<FJsonObject> Timing = MakeShared<FJsonObject>();
	Timing->SetNumberField(TEXT("fixed_dt_s"), FixedDt);
	Timing->SetNumberField(TEXT("frames"), TotalFrames);
	Timing->SetBoolField(TEXT("ended_when_standing"), bEndedWhenStanding);
	Timing->SetNumberField(TEXT("sim_time_s"), SimTimeS);
	Timing->SetNumberField(TEXT("wall_time_s"), WallTimeS);
	Timing->SetNumberField(TEXT("realtime_factor"), WallTimeS > 0.0 ? SimTimeS / WallTimeS : 0.0);
	Timing->SetBoolField(TEXT("physics_async"), PhysicsSettings->bTickPhysicsAsync);
	Timing->SetBoolField(TEXT("substepping"), PhysicsSettings->bSubstepping);
	Timing->SetNumberField(TEXT("max_substep_dt_s"), PhysicsSettings->MaxSubstepDeltaTime);
	Timing->SetNumberField(TEXT("max_substeps"), PhysicsSettings->MaxSubsteps);
	Root->SetObjectField(TEXT("timing"), Timing);

	const TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("mesh"), Spec.MeshPath);
	Body->SetStringField(TEXT("physics_asset"), Spec.PhysicsAssetPath);
	Body->SetNumberField(TEXT("body_count"), Mesh ? Mesh->Bodies.Num() : 0);
	Body->SetNumberField(TEXT("constraint_count"), Mesh ? Mesh->Constraints.Num() : 0);
	Body->SetNumberField(TEXT("bone_count"), Mesh ? Mesh->GetComponentSpaceTransforms().Num() : 0);
	Body->SetNumberField(TEXT("total_mass_kg"), TotalMassKg);
	// The surface everything else has (the engine's default material) and how two surfaces' figures are combined
	// into a contact's: 0 average, 1 the smaller, 2 the product, 3 the larger.
	{
		const TSharedRef<FJsonObject> Surfaces = MakeShared<FJsonObject>();
		if (GEngine && GEngine->DefaultPhysMaterial)
		{
			Surfaces->SetStringField(TEXT("default_material"), GEngine->DefaultPhysMaterial->GetName());
			Surfaces->SetNumberField(TEXT("default_friction"), GEngine->DefaultPhysMaterial->Friction);
			Surfaces->SetNumberField(TEXT("default_restitution"), GEngine->DefaultPhysMaterial->Restitution);
		}
		Surfaces->SetNumberField(TEXT("friction_combine"), static_cast<int32>(UPhysicsSettings::Get()->FrictionCombineMode.GetValue()));
		Surfaces->SetNumberField(TEXT("restitution_combine"), static_cast<int32>(UPhysicsSettings::Get()->RestitutionCombineMode.GetValue()));
		Body->SetObjectField(TEXT("surfaces"), Surfaces);
	}

	// Structure of the physics asset as instanced: enough to check a generated asset against its spec.
	const auto MotionName = [](EAngularConstraintMotion Motion)
	{
		return Motion == ACM_Locked ? TEXT("locked") : Motion == ACM_Limited ? TEXT("limited") : TEXT("free");
	};
	TArray<TSharedPtr<FJsonValue>> BodyList;
	TArray<TSharedPtr<FJsonValue>> JointList;
	if (Mesh)
	{
		for (const FBodyInstance* Instance : Mesh->Bodies)
		{
			if (!Instance || !Instance->IsValidBodyInstance())
			{
				continue;
			}
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("bone"), Mesh->GetBoneName(Instance->InstanceBoneIndex).ToString());
			Entry->SetNumberField(TEXT("mass_kg"), Instance->GetBodyMass());
			// Principal moments of inertia as the solver uses them: from mass and shapes, times the asset's
			// inertia scale. Inertia conditioning of the solver, if any, is not included.
			const FVector Inertia = Instance->GetBodyInertiaTensor();
			TArray<TSharedPtr<FJsonValue>> InertiaJson;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				InertiaJson.Add(MakeShared<FJsonValueNumber>(Inertia[Axis]));
			}
			Entry->SetArrayField(TEXT("inertia_kg_cm2"), InertiaJson);
			// Where the body's centre of mass is at the end of the run, relative to the spawn point.
			const FVector Final = Instance->GetCOMPosition() - Spec.SpawnLocationCm;
			TArray<TSharedPtr<FJsonValue>> FinalJson;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				FinalJson.Add(MakeShared<FJsonValueNumber>(Final[Axis]));
			}
			Entry->SetArrayField(TEXT("final_location_cm"), FinalJson);
			// What the body's surface is made of, as the run-time body has it: read back, not taken from a plan.
			if (const UPhysicalMaterial* Material = Instance->GetSimplePhysicalMaterial())
			{
				Entry->SetStringField(TEXT("material"), Material->GetName());
				Entry->SetNumberField(TEXT("friction"), Material->Friction);
				Entry->SetNumberField(TEXT("restitution"), Material->Restitution);
			}
			if (const FVector2D* Fastest = SettledBodySpeeds.Find(Mesh->GetBoneName(Instance->InstanceBoneIndex)))
			{
				// Fastest this body moved and turned after the settle time: shows which body jitters.
				Entry->SetNumberField(TEXT("max_settled_speed_mps"), Fastest->X * 0.01);
				Entry->SetNumberField(TEXT("max_settled_angular_speed_rads"), Fastest->Y);
			}
			if (const FBox* Box = SettledBodyBoxes.Find(Mesh->GetBoneName(Instance->InstanceBoneIndex)))
			{
				// How far its centre of mass travelled after the settle time: what a standing body's idle moves.
				Entry->SetNumberField(TEXT("settled_travel_cm"), Box->GetSize().Size());
			}
			BodyList.Add(MakeShared<FJsonValueObject>(Entry));
		}
		for (const FConstraintInstance* Constraint : Mesh->Constraints)
		{
			if (!Constraint)
			{
				continue;
			}
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("name"), Constraint->JointName.ToString());
			FName ChildName = Constraint->GetChildBoneName();
			FName ParentName = Constraint->GetParentBoneName();
			if (const USkeletalMesh* MeshAsset = Mesh->GetSkeletalMeshAsset())
			{
				FName Deeper, Higher;
				if (FSandboxPoseRig::JointBones(MeshAsset->GetRefSkeleton(), *Constraint, Deeper, Higher))
				{
					ChildName = Deeper;
					ParentName = Higher;
				}
			}
			Entry->SetStringField(TEXT("child"), ChildName.ToString());
			Entry->SetStringField(TEXT("parent"), ParentName.ToString());
			Entry->SetBoolField(TEXT("linear_locked"),
				Constraint->GetLinearXMotion() == LCM_Locked && Constraint->GetLinearYMotion() == LCM_Locked && Constraint->GetLinearZMotion() == LCM_Locked);
			Entry->SetStringField(TEXT("swing1"), MotionName(Constraint->GetAngularSwing1Motion()));
			Entry->SetNumberField(TEXT("swing1_deg"), Constraint->GetAngularSwing1Limit());
			Entry->SetStringField(TEXT("swing2"), MotionName(Constraint->GetAngularSwing2Motion()));
			Entry->SetNumberField(TEXT("swing2_deg"), Constraint->GetAngularSwing2Limit());
			Entry->SetStringField(TEXT("twist"), MotionName(Constraint->GetAngularTwistMotion()));
			Entry->SetNumberField(TEXT("twist_deg"), Constraint->GetAngularTwistLimit());
			if (const FVector* Spawn = SpawnJointAnglesDeg.Find(Constraint->JointName))
			{
				// Where the joint was in the spawn pose, in the same terms as its limits.
				Entry->SetNumberField(TEXT("spawn_twist_deg"), Spawn->X);
				Entry->SetNumberField(TEXT("spawn_swing1_deg"), Spawn->Y);
				Entry->SetNumberField(TEXT("spawn_swing2_deg"), Spawn->Z);
			}
			if (const double* Offset = SpawnJointOffsetCm.Find(Constraint->JointName))
			{
				// Gap between the joint's two anchors in the spawn pose; the solver closes it at once.
				Entry->SetNumberField(TEXT("spawn_anchor_offset_cm"), *Offset);
			}
			Natural.WriteJoint(Constraint->JointName, *Entry);
			JointList.Add(MakeShared<FJsonValueObject>(Entry));
		}
	}
	Body->SetArrayField(TEXT("bodies"), BodyList);
	Body->SetArrayField(TEXT("joints"), JointList);
	Root->SetObjectField(TEXT("body"), Body);

	const TSharedRef<FJsonObject> Metrics = MakeShared<FJsonObject>();
	// Null for a body that is not simulated: nothing solves its joints, so there is no stretch to measure.
	Metrics->SetField(TEXT("max_joint_stretch_cm"), Spec.bSimulate ? Number(MaxJointStretchCm) : Null());
	Metrics->SetStringField(TEXT("worst_joint"), WorstJoint.IsNone() ? FString() : WorstJoint.ToString());
	Metrics->SetNumberField(TEXT("initial_joint_offset_cm"), InitialJointOffsetCm);
	Metrics->SetNumberField(TEXT("max_pin_error_cm"), MaxPinErrorCm);
	Metrics->SetNumberField(TEXT("max_body_speed_mps"), MaxBodySpeedCmS * 0.01);
	Metrics->SetNumberField(TEXT("max_angular_speed_rads"), MaxAngularSpeedRadS);
	Metrics->SetBoolField(TEXT("at_rest_at_end"), bAtRestAtEnd);
	Metrics->SetField(TEXT("time_to_rest_s"), bAtRestAtEnd ? Number(TimeToRestS) : Null());
	Metrics->SetNumberField(TEXT("min_body_z_cm"), MinBodyZCm == TNumericLimits<double>::Max() ? 0.0 : MinBodyZCm);
	Metrics->SetNumberField(TEXT("final_kinetic_energy_j"), FinalKineticEnergyJ);
	Metrics->SetNumberField(TEXT("dt_violations"), DtViolations);
	Metrics->SetNumberField(TEXT("events_applied"), EventsApplied);
	Metrics->SetNumberField(TEXT("spawn_limit_violation_deg"), SpawnLimitViolationDeg);
	Metrics->SetStringField(TEXT("spawn_worst_limit_joint"), SpawnWorstLimitJoint.IsNone() ? FString() : SpawnWorstLimitJoint.ToString());
	Metrics->SetNumberField(TEXT("settle_s"), Spec.SettleS);
	Metrics->SetNumberField(TEXT("max_pelvis_drift_cm"), MaxPelvisDriftCm);
	Metrics->SetNumberField(TEXT("final_pelvis_drift_cm"), FinalPelvisDriftCm);
	Metrics->SetField(TEXT("max_held_pelvis_travel_cm"), bHeldPelvisStarted ? Number(MaxHeldPelvisTravelCm) : Null());
	Metrics->SetNumberField(TEXT("max_com_drift_cm"), MaxComDriftCm);
	Metrics->SetField(TEXT("min_head_height_cm"), bHaveHead ? Number(MinHeadHeightCm) : Null());
	Metrics->SetNumberField(TEXT("final_pelvis_height_cm"), FinalPelvisHeightCm);
	Metrics->SetNumberField(TEXT("fall_pelvis_height_cm"), FallenPelvisHeightFraction * PelvisStartHeightCm);
	Metrics->SetBoolField(TEXT("fell"), bFell);
	Metrics->SetField(TEXT("fall_time_s"), bFell ? Number(FallTimeS) : Null());
	Metrics->SetNumberField(TEXT("max_settled_speed_mps"), MaxSettledSpeedCmS * 0.01);
	Metrics->SetNumberField(TEXT("max_settled_angular_speed_rads"), MaxSettledAngularSpeedRadS);
	if (const FBox* HeadBox = SettledBodyBoxes.Find(HeadBone))
	{
		Metrics->SetNumberField(TEXT("settled_head_travel_cm"), HeadBox->GetSize().Size());
	}
	Metrics->SetNumberField(TEXT("max_joint_speed_rads"), MaxJointSpeedRadS);
	Metrics->SetStringField(TEXT("fastest_joint"), FastestJoint.IsNone() ? FString() : FastestJoint.ToString());
	Metrics->SetNumberField(TEXT("max_joint_limit_violation_deg"), MaxJointLimitViolationDeg);
	Metrics->SetStringField(TEXT("worst_limit_joint"), WorstLimitJoint.IsNone() ? FString() : WorstLimitJoint.ToString());
	// The joint's angles when it was furthest outside (twist, swing1, swing2) and their half-ranges (-1: free), and when.
	Metrics->SetArrayField(TEXT("worst_limit_angles_deg"), TArray<TSharedPtr<FJsonValue>>{ Number(WorstLimitAnglesDeg.X), Number(WorstLimitAnglesDeg.Y), Number(WorstLimitAnglesDeg.Z) });
	Metrics->SetArrayField(TEXT("worst_limit_ranges_deg"), TArray<TSharedPtr<FJsonValue>>{ Number(WorstLimitLimitsDeg.X), Number(WorstLimitLimitsDeg.Y), Number(WorstLimitLimitsDeg.Z) });
	Metrics->SetNumberField(TEXT("worst_limit_t"), WorstLimitTimeS);
	Natural.WriteMetrics(*Metrics);
	Root->SetObjectField(TEXT("metrics"), Metrics);

	const TSharedRef<FJsonObject> ControlJson = MakeShared<FJsonObject>();
	ControlJson->SetStringField(TEXT("mode"), Controller ? TEXT("active") : TEXT("passive"));
	if (Controller)
	{
		ControlJson->SetNumberField(TEXT("muscles"), Controller->GetMuscleCount());
		ControlJson->SetNumberField(TEXT("assist_controls"), Controller->GetAssistCount());
		// Estimated load of the balance assist after the settle time: commanded force over body weight,
		// and commanded torque over weight times centre-of-mass height.
		const TSharedRef<FJsonObject> Assist = MakeShared<FJsonObject>();
		Assist->SetNumberField(TEXT("force_share_mean"), AssistSamples > 0 ? AssistForceShareSum / AssistSamples : 0.0);
		Assist->SetNumberField(TEXT("force_share_max"), AssistForceShareMax);
		Assist->SetNumberField(TEXT("torque_share_mean"), AssistSamples > 0 ? AssistTorqueShareSum / AssistSamples : 0.0);
		Assist->SetNumberField(TEXT("torque_share_max"), AssistTorqueShareMax);
		// Which body the assist holds hardest, and whether across or up: the mean of each part.
		const TSharedRef<FJsonObject> BySlot = MakeShared<FJsonObject>();
		for (int32 Slot = 0; Slot < FSandboxAssistLoad::SlotCount; ++Slot)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("horizontal_share_mean"), AssistSamples > 0 ? AssistHorizontalShareSum[Slot] / AssistSamples : 0.0);
			Entry->SetNumberField(TEXT("vertical_share_mean"), AssistSamples > 0 ? AssistVerticalShareSum[Slot] / AssistSamples : 0.0);
			BySlot->SetObjectField(FSandboxAssistLoad::SlotName(Slot), Entry);
		}
		Assist->SetObjectField(TEXT("by_body"), BySlot);
		ControlJson->SetObjectField(TEXT("assist_load"), Assist);

		// Steps: a foot that left the floor and stood again elsewhere, while the body was upright.
		TArray<TSharedPtr<FJsonValue>> StepsJson;
		for (const FStep& Step : Steps)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("foot"), Step.Foot.ToString());
			Entry->SetNumberField(TEXT("lift_t"), Step.LiftTimeS);
			Entry->SetNumberField(TEXT("land_t"), Step.LandTimeS);
			Entry->SetNumberField(TEXT("length_cm"), Step.LengthCm);
			Entry->SetNumberField(TEXT("direction_deg"), Step.DirectionDeg);
			Entry->SetNumberField(TEXT("cross_cm"), Step.CrossCm);
			StepsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		ControlJson->SetArrayField(TEXT("steps"), StepsJson);
		{
			// Decision 135: steps that landed across the other foot, and the furthest across (cm; the least apart when none crossed; 0 with no steps).
			int32 Crossed = 0;
			double CrossMax = Steps.Num() > 0 ? -TNumericLimits<double>::Max() : 0.0;
			for (const FStep& Step : Steps)
			{
				Crossed += Step.CrossCm > 0.0 ? 1 : 0;
				CrossMax = FMath::Max(CrossMax, Step.CrossCm);
			}
			ControlJson->SetNumberField(TEXT("steps_crossed"), Crossed);
			ControlJson->SetNumberField(TEXT("step_cross_max_cm"), CrossMax);
		}
		ControlJson->SetNumberField(TEXT("step_count"), Steps.Num());
		ControlJson->SetNumberField(TEXT("foot_lifts"), FootLifts);

		// The controller's own recovery steps: what it planned and where the foot came down. (The steps above
		// are measured from outside, by the feet the floor touches.)
		{
			const auto Vector2 = [](double X, double Y)
			{
				TArray<TSharedPtr<FJsonValue>> Values{ MakeShared<FJsonValueNumber>(X), MakeShared<FJsonValueNumber>(Y) };
				return Values;
			};
			TArray<TSharedPtr<FJsonValue>> RecoveryJson;
			int32 RegroupSteps = 0;
			int32 FollowSteps = 0;
			int32 ChosenSteps = 0;
			int32 LedSteps = 0;
			for (const FSandboxStepRecord& Record : Controller->GetStepLog())
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("foot"), Record.Foot.ToString());
				Entry->SetNumberField(TEXT("number"), Record.Number);
				Entry->SetNumberField(TEXT("start_t"), Record.StartS);
				Entry->SetField(TEXT("land_t"), Record.LandS >= 0.0 ? Number(Record.LandS) : Null());
				Entry->SetNumberField(TEXT("planned_length_cm"), FVector::Dist2D(Record.Target, Record.From));
				Entry->SetNumberField(TEXT("landed_length_cm"), Record.LandS >= 0.0 ? FVector::Dist2D(Record.Landed, Record.From) : 0.0);
				Entry->SetNumberField(TEXT("landing_error_cm"), Record.LandS >= 0.0 ? FVector::Dist2D(Record.Landed, Record.Target) : 0.0);
				Entry->SetArrayField(TEXT("target_cm"), Vector2(Record.Target.X - Spec.SpawnLocationCm.X, Record.Target.Y - Spec.SpawnLocationCm.Y));
				Entry->SetArrayField(TEXT("capture_point_cm"), Vector2(Record.CapturePoint.X - Spec.SpawnLocationCm.X, Record.CapturePoint.Y - Spec.SpawnLocationCm.Y));
				Entry->SetArrayField(TEXT("capture_at_landing_cm"), Vector2(Record.CaptureAtLanding.X - Spec.SpawnLocationCm.X, Record.CaptureAtLanding.Y - Spec.SpawnLocationCm.Y));
			Entry->SetNumberField(TEXT("planned_margin_cm"), Record.PlannedMarginCm);
			Entry->SetArrayField(TEXT("capture_at_touch_cm"), Vector2(Record.CaptureAtTouch.X - Spec.SpawnLocationCm.X, Record.CaptureAtTouch.Y - Spec.SpawnLocationCm.Y));
			Entry->SetNumberField(TEXT("margin_at_touch_cm"), Record.MarginAtTouchCm);
				Entry->SetBoolField(TEXT("reach_limited"), Record.bReachLimited);
				Entry->SetBoolField(TEXT("width_limited"), Record.bWidthLimited);
				Entry->SetStringField(TEXT("cross"), Record.Cross > 0 ? TEXT("front") : Record.Cross < 0 ? TEXT("behind") : TEXT("none"));
				Entry->SetStringField(TEXT("pass"), Record.Pass > 0 ? TEXT("front") : Record.Pass < 0 ? TEXT("behind") : TEXT("none"));
				Entry->SetBoolField(TEXT("touched"), Record.bTouched);
				Entry->SetBoolField(TEXT("regroup"), Record.bRegroup);
				Entry->SetBoolField(TEXT("follow"), Record.bFollow);
				Entry->SetBoolField(TEXT("chosen"), Record.bChosen);
				Entry->SetBoolField(TEXT("led"), Record.bLed);
				LedSteps += Record.bLed ? 1 : 0;
				FollowSteps += Record.bFollow ? 1 : 0;
				ChosenSteps += Record.bChosen ? 1 : 0;
				RegroupSteps += Record.bRegroup ? 1 : 0;
				RecoveryJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			ControlJson->SetArrayField(TEXT("recovery_steps"), RecoveryJson);
			ControlJson->SetNumberField(TEXT("recovery_step_count"), Controller->GetStepLog().Num());
			// Steps that only brought the feet back to their stance after the body had its balance again.
			ControlJson->SetNumberField(TEXT("regroup_step_count"), RegroupSteps);
			// How far the feet stand from their stance at the end of the run.
			ControlJson->SetNumberField(TEXT("stance_error_cm"), Controller->GetStanceErrorCm());
			// L2 (C45, C46), read only: the steps that followed a step and the chosen ones; where the feet and the pelvis ended
			// against where they stood at first (the world's x and y, cm); the feet's distance apart and fore and aft in the
			// support's frame beside the stance's; the last step's landing; the knee that carried the body.
			ControlJson->SetNumberField(TEXT("follow_step_count"), FollowSteps);
			ControlJson->SetNumberField(TEXT("chosen_step_count"), ChosenSteps);
			// R4 (balance.led_*): the chosen steps a pull that led the body asked for.
			ControlJson->SetNumberField(TEXT("led_step_count"), LedSteps);
			const TSharedRef<FJsonObject> StanceJson = MakeShared<FJsonObject>();
			FVector2D FeetTravel, FeetNow, FeetStance;
			if (FeetTravelCm(FeetTravel) && Controller->GetFeetOffsetsCm(FeetNow, FeetStance))
			{
				StanceJson->SetArrayField(TEXT("feet_travel_xy_cm"), Vector2(FeetTravel.X, FeetTravel.Y));
				StanceJson->SetNumberField(TEXT("feet_travel_cm"), FeetTravel.Size());
				const FBodyInstance* Pelvis = Ragdoll->GetBodyMesh()->GetBodyInstance(Controller->GetTuning().Rig.Pelvis);
				if (Pelvis && Pelvis->IsValidBodyInstance())
				{
					const FVector Travel = Pelvis->GetUnrealWorldTransform().GetLocation() - PelvisStartCm;
					StanceJson->SetArrayField(TEXT("pelvis_travel_xy_cm"), Vector2(Travel.X, Travel.Y));
					StanceJson->SetNumberField(TEXT("pelvis_travel_cm"), Travel.Size2D());
				}
				StanceJson->SetNumberField(TEXT("feet_apart_cm"), FMath::Abs(FeetNow.X));
				StanceJson->SetNumberField(TEXT("feet_apart_stance_cm"), FMath::Abs(FeetStance.X));
				StanceJson->SetNumberField(TEXT("feet_apart_error_cm"), FMath::Abs(FMath::Abs(FeetNow.X) - FMath::Abs(FeetStance.X)));
				StanceJson->SetNumberField(TEXT("feet_fore_aft_cm"), FeetNow.Y - FeetStance.Y);
			}
			double LastLandS = -1.0;
			for (const FSandboxStepRecord& Record : Controller->GetStepLog())
			{
				LastLandS = FMath::Max(LastLandS, Record.LandS);
			}
			StanceJson->SetField(TEXT("last_step_land_t"), LastLandS >= 0.0 ? Number(LastLandS) : Null());
			StanceJson->SetNumberField(TEXT("support_knee_max_deg"), SupportKneeMaxDeg);
			StanceJson->SetNumberField(TEXT("feet_apart_most_cm"), FeetApartMostCm);
			StanceJson->SetNumberField(TEXT("feet_apart_most_t"), FeetApartMostS);
			StanceJson->SetNumberField(TEXT("feet_wide_s"), FeetWideS);
			StanceJson->SetNumberField(TEXT("support_knee_max_t"), SupportKneeMaxS);
			StanceJson->SetStringField(TEXT("support_knee_foot"), SupportKneeFoot.IsNone() ? FString() : SupportKneeFoot.ToString());
			ControlJson->SetObjectField(TEXT("stance"), StanceJson);
		}

		// The target pose and how well the muscles hold it while the body stands.
		const TSharedRef<FJsonObject> PoseJson = MakeShared<FJsonObject>();
		PoseJson->SetNumberField(TEXT("target_offset_max_deg"), PoseOffsetMaxDeg);
		PoseJson->SetStringField(TEXT("target_offset_joint"), PoseOffsetJoint.IsNone() ? FString() : PoseOffsetJoint.ToString());
		PoseJson->SetNumberField(TEXT("error_mean_deg"), PoseErrorFrames > 0 ? PoseErrorSumDeg / PoseErrorFrames : 0.0);
		PoseJson->SetNumberField(TEXT("error_mean_max_deg"), PoseErrorMeanMaxDeg);
		PoseJson->SetNumberField(TEXT("error_worst_deg"), PoseErrorWorstDeg);
		PoseJson->SetStringField(TEXT("error_worst_joint"), PoseErrorWorstJoint.IsNone() ? FString() : PoseErrorWorstJoint.ToString());
		PoseJson->SetNumberField(TEXT("frames"), PoseErrorFrames);
		// While staggering (R4, read only): every driven joint's mean and largest error from its target, the largest first.
		{
			TArray<FName> Joints;
			StaggerErrorWorstDeg.GetKeys(Joints);
			Joints.Sort([this](const FName& A, const FName& B) { return StaggerErrorWorstDeg[A] > StaggerErrorWorstDeg[B]; });
			TArray<TSharedPtr<FJsonValue>> StaggerJson;
			for (const FName& Joint : Joints)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetStringField(TEXT("joint"), Joint.ToString());
				One->SetNumberField(TEXT("worst_deg"), StaggerErrorWorstDeg[Joint]);
				One->SetNumberField(TEXT("mean_deg"), StaggerErrorFrames > 0 ? StaggerErrorSumDeg.FindRef(Joint) / StaggerErrorFrames : 0.0);
				StaggerJson.Add(MakeShared<FJsonValueObject>(One));
			}
			PoseJson->SetArrayField(TEXT("stagger_errors"), StaggerJson);
			PoseJson->SetNumberField(TEXT("stagger_frames"), StaggerErrorFrames);
		}
		Natural.WritePose(*PoseJson);
		ControlJson->SetObjectField(TEXT("pose"), PoseJson);

		// Feet the target pose was asked to place, and how far each is from its point at the end.
		TArray<TSharedPtr<FJsonValue>> FeetJson;
		for (const FFootTarget& Placed : FootTargets)
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("bone"), Placed.Body.ToString());
			TArray<TSharedPtr<FJsonValue>> Offset;
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				Offset.Add(MakeShared<FJsonValueNumber>(Placed.OffsetCm[Axis]));
			}
			Entry->SetArrayField(TEXT("offset_cm"), Offset);
			Entry->SetNumberField(TEXT("weight"), Placed.Weight);
			Entry->SetNumberField(TEXT("final_error_cm"), FootTargetErrorCm(Placed));
			FeetJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		ControlJson->SetArrayField(TEXT("foot_targets"), FeetJson);

		// What the body made of what moved near it (N5), when the scenario asked it to look.
		if (Spec.bPerception)
		{
			const FSandboxPerceptionView& Perceived = Controller->GetPerceptionView();
			const TSharedRef<FJsonObject> PerceptionJson = MakeShared<FJsonObject>();
			PerceptionJson->SetBoolField(TEXT("on"), Perceived.bOn);
			PerceptionJson->SetNumberField(TEXT("tell_frames"), Perceived.TellFrames);
			PerceptionJson->SetNumberField(TEXT("seen_frames"), Perceived.SeenFrames);
			PerceptionJson->SetNumberField(TEXT("noticed"), Perceived.Noticed);
			PerceptionJson->SetNumberField(TEXT("threats"), Perceived.Threats.Num());
			TArray<TSharedPtr<FJsonValue>> ThreatsJson;
			for (const FSandboxThreatEvent& Threat : Perceived.Threats)
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("name"), Threat.Name.ToString());
				Entry->SetStringField(TEXT("part"), Threat.Part.ToString());
				Entry->SetNumberField(TEXT("t"), Threat.TimeS);
				Entry->SetField(TEXT("time_to_contact_s"), Threat.TimeToContactS < 1.0e6 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Threat.TimeToContactS)) : MakeShared<FJsonValueNull>());
				Entry->SetNumberField(TEXT("gap_cm"), Threat.GapCm);
				Entry->SetNumberField(TEXT("closing_mps"), Threat.ClosingMps);
				Entry->SetBoolField(TEXT("near"), Threat.bNear);
				ThreatsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			PerceptionJson->SetArrayField(TEXT("threat_events"), ThreatsJson);
			PerceptionJson->SetNumberField(TEXT("gaze_frames"), Perceived.GazeFrames);
			PerceptionJson->SetNumberField(TEXT("gaze_error_mean_deg"), Perceived.GazeErrorMeanDeg());
			PerceptionJson->SetNumberField(TEXT("gaze_at_limit_frames"), Perceived.GazeAtLimitFrames);
			PerceptionJson->SetNumberField(TEXT("gaze_shifts"), Perceived.GazeShifts);
			PerceptionJson->SetNumberField(TEXT("gaze_hold_frames"), Perceived.GazeHoldFrames);
			PerceptionJson->SetNumberField(TEXT("anticipations"), Perceived.Anticipations);
			PerceptionJson->SetNumberField(TEXT("guards"), Perceived.Guards);
			PerceptionJson->SetNumberField(TEXT("guards_both"), Perceived.GuardsBoth);
			PerceptionJson->SetNumberField(TEXT("guard_arms_held"), Perceived.GuardArmsHeld);
			PerceptionJson->SetNumberField(TEXT("graded_ready_s"), Perceived.GradedReadyS);
			PerceptionJson->SetNumberField(TEXT("graded_face_s"), Perceived.GradedFaceS);
			PerceptionJson->SetNumberField(TEXT("graded_fist_min_cm"), Perceived.GradedFistMinCm);
			PerceptionJson->SetField(TEXT("anticipation_lead_s"), Perceived.AnticipationLeads > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Perceived.AnticipationLeadSumS / Perceived.AnticipationLeads)) : MakeShared<FJsonValueNull>());
			PerceptionJson->SetNumberField(TEXT("false_alarms"), Perceived.FalseAlarms);
			PerceptionJson->SetNumberField(TEXT("gaze_hold_error_mean_deg"), Perceived.GazeHoldFrames > 0 ? Perceived.GazeHoldErrorSumDeg / Perceived.GazeHoldFrames : 0.0);
			ControlJson->SetObjectField(TEXT("perception"), PerceptionJson);
		}

		// R10: the player as the body was told of it (step 1, read only), in every run.
		{
			const FSandboxBehaviourView& Behaviour = Controller->GetBehaviourView();
			const TSharedRef<FJsonObject> BehaviourJson = MakeShared<FJsonObject>();
			BehaviourJson->SetStringField(TEXT("viewer_from"), ViewerFrom);
			BehaviourJson->SetNumberField(TEXT("viewer_frames"), Behaviour.ViewerFrames);
			BehaviourJson->SetField(TEXT("viewer_cm"), Behaviour.ViewerLastCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.ViewerLastCm)) : MakeShared<FJsonValueNull>());
			BehaviourJson->SetField(TEXT("viewer_min_cm"), Behaviour.ViewerMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.ViewerMinCm)) : MakeShared<FJsonValueNull>());
			TArray<TSharedPtr<FJsonValue>> ViewerSeries;
			for (const FVector2D& Each : Behaviour.ViewerSeries)
			{
				ViewerSeries.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(Each.X), MakeShared<FJsonValueNumber>(Each.Y) }));
			}
			BehaviourJson->SetArrayField(TEXT("viewer_series"), ViewerSeries);
			// Step 4 (behaviour.fear): the fear at the end and at most, what raised it, and its series.
			BehaviourJson->SetNumberField(TEXT("fear"), Behaviour.Fear);
			BehaviourJson->SetNumberField(TEXT("fear_max"), Behaviour.FearMax);
			BehaviourJson->SetNumberField(TEXT("fear_hits"), Behaviour.FearHits);
			BehaviourJson->SetNumberField(TEXT("fear_hit_ns"), Behaviour.FearHitNs);
			BehaviourJson->SetNumberField(TEXT("fear_threats"), Behaviour.FearThreats);
			// R5 and R6 (the fifth window): what the new behaviours did, so that a scenario can expect them.
			BehaviourJson->SetNumberField(TEXT("face_holds"), Behaviour.FaceHolds);
			BehaviourJson->SetNumberField(TEXT("belly_holds"), Behaviour.BellyHolds);
			BehaviourJson->SetNumberField(TEXT("belly_curls"), Behaviour.BellyCurls);
			BehaviourJson->SetNumberField(TEXT("look_blows"), Behaviour.LookBlows);
			BehaviourJson->SetNumberField(TEXT("look_downs"), Behaviour.LookDowns);
			BehaviourJson->SetNumberField(TEXT("look_downs_lying"), Behaviour.LookDownsLying);
			BehaviourJson->SetNumberField(TEXT("foot_pulls"), Behaviour.FootPulls);
			BehaviourJson->SetNumberField(TEXT("foot_pulls_dropped"), Behaviour.FootPullsDropped);
			BehaviourJson->SetNumberField(TEXT("watch_lying_starts"), Behaviour.WatchLyingStarts);
			BehaviourJson->SetNumberField(TEXT("look_turn_max_deg"), Behaviour.LookTurnMaxDeg);
			BehaviourJson->SetNumberField(TEXT("watch_turn_max_deg"), Behaviour.WatchTurnMaxDeg);
			// L1 (behaviour.breath_front): the largest share of a breath that was the pose of a body on its chest.
			BehaviourJson->SetNumberField(TEXT("breath_front_max"), Behaviour.BreathFrontMax);
			BehaviourJson->SetNumberField(TEXT("breath_sit_max"), Behaviour.BreathSitMax);
			// Audit 10 (life.stir): the largest stir, the largest of it shown on an upright body, the glances back at the last blow.
			BehaviourJson->SetNumberField(TEXT("stir_max"), Behaviour.StirMax);
			BehaviourJson->SetNumberField(TEXT("stir_show_max"), Behaviour.StirShowMax);
			BehaviourJson->SetNumberField(TEXT("stir_glances"), Behaviour.StirGlances);
			BehaviourJson->SetNumberField(TEXT("head_level_max_deg"), Behaviour.HeadLevelMaxDeg);
			BehaviourJson->SetNumberField(TEXT("idle_looks"), Behaviour.IdleLooks);
			BehaviourJson->SetNumberField(TEXT("idle_shifts"), Behaviour.IdleShifts);
			BehaviourJson->SetNumberField(TEXT("idle_shift_max_cm"), Behaviour.IdleShiftMaxCm);
			BehaviourJson->SetNumberField(TEXT("hold_looks"), Behaviour.HoldLooks);
			BehaviourJson->SetNumberField(TEXT("press_looks"), Behaviour.PressLooks);
			BehaviourJson->SetNumberField(TEXT("hold_hands"), Behaviour.HoldHands);
			BehaviourJson->SetNumberField(TEXT("hurt_legs"), Behaviour.HurtLegs);
			BehaviourJson->SetNumberField(TEXT("hurt_leg_shift_s"), Behaviour.HurtLegShiftS);
			BehaviourJson->SetNumberField(TEXT("hurt_leg_palms"), Behaviour.HurtLegPalms);
			BehaviourJson->SetNumberField(TEXT("hurt_leg_palm_s"), Behaviour.HurtLegPalmS);
			BehaviourJson->SetNumberField(TEXT("hurt_trunk_palms"), Behaviour.HurtTrunkPalms);
			BehaviourJson->SetNumberField(TEXT("hurt_trunk_palm_s"), Behaviour.HurtTrunkPalmS);
			BehaviourJson->SetNumberField(TEXT("arm_pulls"), Behaviour.ArmPulls);
			BehaviourJson->SetNumberField(TEXT("arm_pull_s"), Behaviour.ArmPullS);
			BehaviourJson->SetNumberField(TEXT("hold_hand_s"), Behaviour.HoldHandS);
			BehaviourJson->SetNumberField(TEXT("command_looks"), Behaviour.CommandLooks);
			BehaviourJson->SetNumberField(TEXT("cover_tire_max"), Behaviour.CoverTireMax);
			BehaviourJson->SetNumberField(TEXT("cover_tired_s"), Behaviour.CoverTiredS);
			BehaviourJson->SetNumberField(TEXT("cover_peeks"), Behaviour.CoverPeeks);
			BehaviourJson->SetNumberField(TEXT("cover_peek_max"), Behaviour.CoverPeekMax);
			BehaviourJson->SetNumberField(TEXT("arm_swing_max"), Behaviour.ArmSwingMax);
			BehaviourJson->SetNumberField(TEXT("arm_swing_s"), Behaviour.ArmSwingS);
			BehaviourJson->SetNumberField(TEXT("rise_pace_s"), Behaviour.RisePaceS);
			BehaviourJson->SetNumberField(TEXT("rise_pace_least"), Behaviour.RisePaceLeast);
			BehaviourJson->SetNumberField(TEXT("rise_hits"), Behaviour.RiseHits);
			BehaviourJson->SetNumberField(TEXT("rise_hit_held_s"), Behaviour.RiseHitHeldS);
			BehaviourJson->SetNumberField(TEXT("regroups_soon"), Behaviour.RegroupsSoon);
			BehaviourJson->SetNumberField(TEXT("lifted_follows"), Behaviour.LiftedFollows);
			BehaviourJson->SetNumberField(TEXT("neck_reflex_max"), Behaviour.NeckReflexMax);
			BehaviourJson->SetNumberField(TEXT("neck_reflex_s"), Behaviour.NeckReflexS);
			BehaviourJson->SetNumberField(TEXT("fall_steps"), Behaviour.FallSteps);
			BehaviourJson->SetNumberField(TEXT("carry_steps"), Behaviour.CarrySteps);
			BehaviourJson->SetNumberField(TEXT("lie_rests"), Behaviour.LieRests);
			BehaviourJson->SetNumberField(TEXT("prone_turns"), Behaviour.ProneTurns);
			BehaviourJson->SetStringField(TEXT("lie_rest_way"), Behaviour.LieRestWay);
			BehaviourJson->SetBoolField(TEXT("lie_rest_mirrored"), Behaviour.bLieRestMirrored);
			BehaviourJson->SetNumberField(TEXT("variations"), Behaviour.Variations);
			BehaviourJson->SetNumberField(TEXT("vary_flinch"), Behaviour.VaryFlinch);
			BehaviourJson->SetNumberField(TEXT("vary_arm_left"), Behaviour.VaryArmLeft);
			BehaviourJson->SetNumberField(TEXT("vary_arm_right"), Behaviour.VaryArmRight);
			BehaviourJson->SetNumberField(TEXT("vary_delay"), Behaviour.VaryDelay);
			BehaviourJson->SetNumberField(TEXT("vary_hold"), Behaviour.VaryHold);
			// L3 (behaviour.palm_hold; C41 to C44): palms laid, the face hold's hand, and for each hand its palm's least gap to the struck
			// surface, how long it was within 1 cm of it and how long it held.
			BehaviourJson->SetNumberField(TEXT("palm_holds"), Behaviour.PalmHolds);
			BehaviourJson->SetNumberField(TEXT("cover_palm_holds"), Behaviour.CoverPalmHolds);
			BehaviourJson->SetNumberField(TEXT("cover_palm_hands"), Behaviour.CoverPalmHands);
			BehaviourJson->SetNumberField(TEXT("fall_hurt_side_holds"), Behaviour.FallHurtSideHolds);
			BehaviourJson->SetNumberField(TEXT("cover_head_both_s"), Behaviour.CoverHeadBothS);
			if (Behaviour.CoverHeadElbowGapMeanCm >= 0.0)
			{
				BehaviourJson->SetNumberField(TEXT("cover_head_elbow_gap_mean_cm"), Behaviour.CoverHeadElbowGapMeanCm);
				BehaviourJson->SetNumberField(TEXT("cover_head_elbow_gap_min_cm"), Behaviour.CoverHeadElbowGapMinCm);
			}
			BehaviourJson->SetNumberField(TEXT("fall_hurts"), Behaviour.FallHurts);
			BehaviourJson->SetNumberField(TEXT("fall_hurt_max_mps"), Behaviour.FallHurtMaxMps);
			BehaviourJson->SetNumberField(TEXT("knockdown_face_holds"), Behaviour.KnockdownFaceHolds);
			BehaviourJson->SetNumberField(TEXT("knockdown_face_given_up"), Behaviour.KnockdownFaceGivenUp);
			BehaviourJson->SetNumberField(TEXT("knockdown_face_s"), Behaviour.KnockdownFaceFromS >= 0.0 ? Behaviour.KnockdownFaceToS - Behaviour.KnockdownFaceFromS : 0.0);
			BehaviourJson->SetField(TEXT("face_hold_hand"), Behaviour.FaceHoldHand == 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueString>(TEXT("left")))
				: Behaviour.FaceHoldHand == 1 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueString>(TEXT("right"))) : MakeShared<FJsonValueNull>());
			{
				TArray<TSharedPtr<FJsonValue>> Gaps;
				TArray<TSharedPtr<FJsonValue>> Touches;
				TArray<TSharedPtr<FJsonValue>> Helds;
				TArray<TSharedPtr<FJsonValue>> Contacts;
				TArray<TSharedPtr<FJsonValue>> Presses;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					Contacts.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmContactS[Side]));
					Presses.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmPressMaxN[Side]));
					Gaps.Add(Behaviour.PalmGapMinCm[Side] >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.PalmGapMinCm[Side])) : MakeShared<FJsonValueNull>());
					Touches.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmTouchS[Side]));
					Helds.Add(MakeShared<FJsonValueNumber>(Behaviour.PalmHeldS[Side]));
				}
				BehaviourJson->SetArrayField(TEXT("palm_gap_min_cm"), Gaps);
				BehaviourJson->SetArrayField(TEXT("palm_touch_s"), Touches);
				BehaviourJson->SetArrayField(TEXT("palm_held_s"), Helds);
				BehaviourJson->SetArrayField(TEXT("palm_contact_s"), Contacts);
				// The longer of the two: a place both palms are laid on, whichever of them touches it.
				BehaviourJson->SetNumberField(TEXT("palm_contact_most_s"), FMath::Max(Behaviour.PalmContactS[0], Behaviour.PalmContactS[1]));
				BehaviourJson->SetArrayField(TEXT("palm_press_max_n"), Presses);
			}
			BehaviourJson->SetField(TEXT("face_hold_gap_min_cm"), Behaviour.FaceHoldGapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.FaceHoldGapMinCm)) : MakeShared<FJsonValueNull>());
			BehaviourJson->SetField(TEXT("belly_hold_gap_min_cm"), Behaviour.BellyHoldGapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Behaviour.BellyHoldGapMinCm)) : MakeShared<FJsonValueNull>());
			TArray<TSharedPtr<FJsonValue>> FearSeries;
			for (const FVector2D& Each : Behaviour.FearSeries)
			{
				FearSeries.Add(MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(Each.X), MakeShared<FJsonValueNumber>(Each.Y) }));
			}
			BehaviourJson->SetArrayField(TEXT("fear_series"), FearSeries);
			// Step 5 (behaviour.stay_down; C33): attempts begun afraid with the player near, held back, protected, and every attempt turned back.
			BehaviourJson->SetNumberField(TEXT("begun_near_afraid"), Behaviour.BegunNearAfraid);
			BehaviourJson->SetNumberField(TEXT("held_back_s"), Behaviour.HeldBackS);
			BehaviourJson->SetNumberField(TEXT("protect_s"), Behaviour.ProtectS);
			TArray<TSharedPtr<FJsonValue>> Lowerings;
			double LoweredWithinS = -1.0;
			double HeadDownMps = 0.0;
			double PelvisDownMps = 0.0;
			for (const FSandboxBehaviourView::FLowering& Each : Behaviour.Lowerings)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("near_s"), Each.NearS);
				One->SetNumberField(TEXT("decided_s"), Each.DecidedS);
				One->SetNumberField(TEXT("ended_s"), Each.EndedS);
				One->SetNumberField(TEXT("from_clip_s"), Each.FromClipS);
				One->SetNumberField(TEXT("to_clip_s"), Each.ToClipS);
				One->SetNumberField(TEXT("from_pelvis_cm"), Each.FromPelvisCm);
				One->SetNumberField(TEXT("pelvis_down_mps"), Each.PelvisDownMps);
				One->SetNumberField(TEXT("head_down_mps"), Each.HeadDownMps);
				One->SetNumberField(TEXT("pelvis_down_at_s"), Each.PelvisDownAtS);
				One->SetNumberField(TEXT("head_down_at_s"), Each.HeadDownAtS);
				One->SetStringField(TEXT("ended"), Each.Ended);
				One->SetStringField(TEXT("for"), Each.For);
				Lowerings.Add(MakeShared<FJsonValueObject>(One));
				// C33: the attempt stops rising when it is turned back (decided), counted from when the player came near.
				LoweredWithinS = FMath::Max(LoweredWithinS, Each.DecidedS - Each.NearS);
				HeadDownMps = FMath::Max(HeadDownMps, Each.HeadDownMps);
				PelvisDownMps = FMath::Max(PelvisDownMps, Each.PelvisDownMps);
			}
			BehaviourJson->SetArrayField(TEXT("lowerings"), Lowerings);
			BehaviourJson->SetField(TEXT("turned_back_within_s"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(LoweredWithinS)) : MakeShared<FJsonValueNull>());
			BehaviourJson->SetField(TEXT("lowered_head_down_mps"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(HeadDownMps)) : MakeShared<FJsonValueNull>());
			BehaviourJson->SetField(TEXT("lowered_pelvis_down_mps"), Behaviour.Lowerings.Num() > 0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(PelvisDownMps)) : MakeShared<FJsonValueNull>());
			// Step 6 in part (behaviour.protect; C34): every cover of the head after a hit on it.
			TArray<TSharedPtr<FJsonValue>> Covers;
			for (const FSandboxBehaviourView::FCover& Each : Behaviour.Covers)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetStringField(TEXT("place"), Each.Place);
				One->SetNumberField(TEXT("hit_s"), Each.HitS);
				One->SetNumberField(TEXT("hit_ns"), Each.HitNs);
				One->SetBoolField(TEXT("gave_up"), Each.bGaveUp);
				One->SetNumberField(TEXT("one_within_s"), Each.OneWithinS);
				One->SetNumberField(TEXT("both_within_s"), Each.BothWithinS);
				One->SetField(TEXT("gap_left_cm"), Each.GapCm[0] < TNumericLimits<double>::Max() ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapCm[0])) : MakeShared<FJsonValueNull>());
				One->SetField(TEXT("gap_right_cm"), Each.GapCm[1] < TNumericLimits<double>::Max() ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapCm[1])) : MakeShared<FJsonValueNull>());
				One->SetNumberField(TEXT("head_down_mps"), Each.HeadDownMps);
				// behaviour.protect_held_leg: a leg's cover let go because a hand took hold of a leg (written only then).
				if (Each.LetGoForHoldS >= 0.0)
				{
					One->SetNumberField(TEXT("let_go_for_hold_s"), Each.LetGoForHoldS);
				}
				Covers.Add(MakeShared<FJsonValueObject>(One));
			}
			BehaviourJson->SetArrayField(TEXT("covers"), Covers);
			if (Behaviour.LegCoversWithheld > 0)
			{
				BehaviourJson->SetNumberField(TEXT("leg_covers_withheld"), Behaviour.LegCoversWithheld);
			}
			// Step 8's rest: every hand offered (give_hand).
			TArray<TSharedPtr<FJsonValue>> Offers;
			for (const FSandboxBehaviourView::FOffer& Each : Behaviour.Offers)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("tell_s"), Each.TellS);
				One->SetStringField(TEXT("side"), Each.Side);
				One->SetNumberField(TEXT("reach_s"), Each.ReachS);
				One->SetField(TEXT("reach_after_s"), Each.ReachS >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.ReachS - Each.TellS)) : MakeShared<FJsonValueNull>());
				One->SetField(TEXT("gap_min_cm"), Each.GapMinCm >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.GapMinCm)) : MakeShared<FJsonValueNull>());
				One->SetNumberField(TEXT("taken_s"), Each.TakenS);
				One->SetStringField(TEXT("ended"), Each.Ended);
				One->SetNumberField(TEXT("ended_s"), Each.EndedS);
				One->SetNumberField(TEXT("pace_min"), Each.PaceMin);
				One->SetStringField(TEXT("waited"), Each.Waited);
				Offers.Add(MakeShared<FJsonValueObject>(One));
			}
			BehaviourJson->SetArrayField(TEXT("offers"), Offers);
			// Step 7: every drag of a body that lies, and the struggle in it.
			TArray<TSharedPtr<FJsonValue>> Struggles;
			for (const FSandboxBehaviourView::FStruggle& Each : Behaviour.Struggles)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("start_s"), Each.StartS);
				One->SetNumberField(TEXT("holds_at_start"), Each.HoldsAtStart);
				One->SetBoolField(TEXT("struggles"), Each.bStruggles);
				One->SetNumberField(TEXT("attempts"), Each.Attempts);
				TArray<TSharedPtr<FJsonValue>> Vigours;
				for (const double Vigour : Each.Vigours)
				{
					Vigours.Add(MakeShared<FJsonValueNumber>(Vigour));
				}
				One->SetArrayField(TEXT("vigours"), Vigours);
				One->SetNumberField(TEXT("freed_s"), Each.FreedS);
				One->SetField(TEXT("freed_after_s"), Each.FreedS >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(Each.FreedS - Each.StartS)) : MakeShared<FJsonValueNull>());
				One->SetNumberField(TEXT("ended_s"), Each.EndedS);
				Struggles.Add(MakeShared<FJsonValueObject>(One));
			}
			BehaviourJson->SetArrayField(TEXT("struggles"), Struggles);
			// Step 3: the arbiter of limbs: every change of a limb's holder, the seconds each user held each limb, and the seconds two
			// users asked for one limb at once (the holder and the one it held off).
			{
				const FSandboxLimbClaims& Claims = Controller->GetLimbClaims();
				const TSharedRef<FJsonObject> LimbsJson = MakeShared<FJsonObject>();
				TArray<TSharedPtr<FJsonValue>> ChangeList;
				for (const FSandboxLimbClaims::FChange& Change : Claims.GetChanges())
				{
					const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
					One->SetNumberField(TEXT("t"), Change.TimeS);
					One->SetStringField(TEXT("limb"), FSandboxLimbClaims::LimbName(Change.Limb));
					One->SetStringField(TEXT("from"), FSandboxLimbClaims::UserName(Change.From));
					One->SetStringField(TEXT("to"), FSandboxLimbClaims::UserName(Change.To));
					ChangeList.Add(MakeShared<FJsonValueObject>(One));
				}
				LimbsJson->SetArrayField(TEXT("changes"), ChangeList);
				LimbsJson->SetNumberField(TEXT("changes_dropped"), Claims.GetChangesDropped());
				const TSharedRef<FJsonObject> HeldJson = MakeShared<FJsonObject>();
				TArray<TSharedPtr<FJsonValue>> ContestedList;
				double ContestedTotalS = 0.0;
				for (int32 LimbIndex = 0; LimbIndex < FSandboxLimbClaims::NumLimbs; ++LimbIndex)
				{
					const ESandboxLimb Limb = static_cast<ESandboxLimb>(LimbIndex);
					const TSharedRef<FJsonObject> ByUser = MakeShared<FJsonObject>();
					for (int32 UserIndex = 0; UserIndex < FSandboxLimbClaims::NumUsers; ++UserIndex)
					{
						const ESandboxLimbUser User = static_cast<ESandboxLimbUser>(UserIndex);
						if (Claims.GetHeldS(Limb, User) > 0.0)
						{
							ByUser->SetNumberField(FSandboxLimbClaims::UserName(User), Claims.GetHeldS(Limb, User));
						}
						for (int32 OtherIndex = 0; OtherIndex < FSandboxLimbClaims::NumUsers; ++OtherIndex)
						{
							const double Seconds = Claims.GetContestedS(Limb, User, static_cast<ESandboxLimbUser>(OtherIndex));
							if (Seconds > 0.0)
							{
								const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
								One->SetStringField(TEXT("limb"), FSandboxLimbClaims::LimbName(Limb));
								One->SetStringField(TEXT("holder"), FSandboxLimbClaims::UserName(User));
								One->SetStringField(TEXT("held_off"), FSandboxLimbClaims::UserName(static_cast<ESandboxLimbUser>(OtherIndex)));
								One->SetNumberField(TEXT("s"), Seconds);
								ContestedList.Add(MakeShared<FJsonValueObject>(One));
								ContestedTotalS += Seconds;
							}
						}
					}
					HeldJson->SetObjectField(FSandboxLimbClaims::LimbName(Limb), ByUser);
				}
				LimbsJson->SetObjectField(TEXT("held_s"), HeldJson);
				LimbsJson->SetArrayField(TEXT("contested"), ContestedList);
				LimbsJson->SetNumberField(TEXT("contested_s"), ContestedTotalS);
				BehaviourJson->SetObjectField(TEXT("limbs"), LimbsJson);
			}
			ControlJson->SetObjectField(TEXT("behaviour"), BehaviourJson);
			// Step 8 in part (C39): every command and its answer.
			TArray<TSharedPtr<FJsonValue>> CommandList;
			for (const FSandboxBehaviourView::FCommand& Each : Behaviour.Commands)
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetStringField(TEXT("command"), Each.Name);
				One->SetNumberField(TEXT("tell_s"), Each.TellS);
				One->SetStringField(TEXT("answer"), Each.Answer);
				One->SetNumberField(TEXT("answered_s"), Each.AnsweredS);
				// C39's first change of a target: the get-up begun or the arm reaching, or the cover let go for the command if that came first
				// (behaviour.command_cover_react; written only then, as cover_let_go_s).
				const double First = Each.CoverLetGoS >= 0.0 && (Each.FirstMotionS < 0.0 || Each.CoverLetGoS < Each.FirstMotionS) ? Each.CoverLetGoS : Each.FirstMotionS;
				One->SetNumberField(TEXT("first_motion_s"), First);
				One->SetField(TEXT("first_motion_after_s"), First >= 0.0 ? TSharedPtr<FJsonValue>(MakeShared<FJsonValueNumber>(First - Each.TellS)) : MakeShared<FJsonValueNull>());
				if (Each.CoverLetGoS >= 0.0)
				{
					One->SetNumberField(TEXT("cover_let_go_s"), Each.CoverLetGoS);
				}
				One->SetNumberField(TEXT("interrupted"), Each.Interrupted);
				CommandList.Add(MakeShared<FJsonValueObject>(One));
			}
			ControlJson->SetArrayField(TEXT("commands"), CommandList);
			// Step 2: the run's seed and every draw with its purpose.
			const FSandboxChance& Chance = Controller->GetChance();
			const TSharedRef<FJsonObject> ChanceJson = MakeShared<FJsonObject>();
			ChanceJson->SetNumberField(TEXT("seed"), Chance.GetSeed());
			TArray<TSharedPtr<FJsonValue>> Draws;
			for (const FSandboxChance::FDraw& Drawn : Chance.GetDraws())
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetStringField(TEXT("purpose"), FSandboxChance::PurposeName(Drawn.Purpose));
				One->SetNumberField(TEXT("index"), Drawn.Index);
				One->SetNumberField(TEXT("value"), Drawn.Value);
				Draws.Add(MakeShared<FJsonValueObject>(One));
			}
			ChanceJson->SetArrayField(TEXT("draws"), Draws);
			ChanceJson->SetNumberField(TEXT("draw_count"), Draws.Num());
			ControlJson->SetObjectField(TEXT("chance"), ChanceJson);
		}

		// The get-ups: how many the body began and how many ended standing, the last one's clip and times, and what
		// the assist did while the body was getting up.
		if (Spec.bGetUp || Controller->GetGetUpView().Attempts > 0)
		{
			const FSandboxGetUpView& GetUps = Controller->GetGetUpView();
			const TSharedRef<FJsonObject> GetUpJson = MakeShared<FJsonObject>();
			GetUpJson->SetNumberField(TEXT("attempts"), GetUps.Attempts);
			// C49: the first second of each get-up (the roll that goes before a clip is of it).
			{
				TArray<TSharedPtr<FJsonValue>> StartsJson;
				for (const FGetUpStart& Start : GetUpStarts)
				{
					const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
					Entry->SetNumberField(TEXT("t"), Start.TimeS);
					Entry->SetNumberField(TEXT("hand_mps"), Start.HandMps);
					Entry->SetStringField(TEXT("hand"), Start.Hand.ToString());
					Entry->SetNumberField(TEXT("hand_travel_03_cm"), Start.HandTravelCm);
					Entry->SetNumberField(TEXT("hand_mps_06"), Start.HandMps06);
					Entry->SetNumberField(TEXT("foot_mps_06"), Start.FootMps06);
					Entry->SetNumberField(TEXT("hand_accel_06_mps2"), Start.HandAccelMps2);
					Entry->SetNumberField(TEXT("hand_accel_06_at_s"), Start.HandAccelAtS);
					Entry->SetStringField(TEXT("hand_accel_06_hand"), Start.HandAccelHand.ToString());
					Entry->SetNumberField(TEXT("hand_accel_06_height_cm"), Start.HandAccelHeightCm);
					Entry->SetNumberField(TEXT("foot_accel_06_mps2"), Start.FootAccelMps2);
					Entry->SetNumberField(TEXT("hand_mps_12"), Start.HandMps12);
					Entry->SetNumberField(TEXT("foot_mps_12"), Start.FootMps12);
					Entry->SetNumberField(TEXT("hand_accel_12_mps2"), Start.HandAccel12Mps2);
					Entry->SetNumberField(TEXT("foot_accel_12_mps2"), Start.FootAccel12Mps2);
					Entry->SetNumberField(TEXT("lasted_12_s"), Start.Frames12 * FixedDt);
					Entry->SetNumberField(TEXT("hand_mps_30"), Start.HandMps30);
					Entry->SetNumberField(TEXT("hand_mps_30_at_s"), Start.HandMps30AtS);
					Entry->SetStringField(TEXT("hand_30"), Start.HandMps30Hand.ToString());
					Entry->SetBoolField(TEXT("after_roll"), Start.bAfterRoll);
					Entry->SetNumberField(TEXT("foot_mps_30"), Start.FootMps30);
					Entry->SetNumberField(TEXT("lasted_s"), Start.Frames * FixedDt);
					Entry->SetNumberField(TEXT("foot_mps"), Start.FootMps);
					Entry->SetStringField(TEXT("foot"), Start.Foot.ToString());
					StartsJson.Add(MakeShared<FJsonValueObject>(Entry));
				}
				// ("starts" is the matcher's list of where each attempt began, below.)
				GetUpJson->SetArrayField(TEXT("first_seconds"), StartsJson);
			}
			GetUpJson->SetNumberField(TEXT("successes"), GetUps.Successes);
			GetUpJson->SetStringField(TEXT("clip"), GetUps.Clip);
			GetUpJson->SetNumberField(TEXT("started_s"), GetUps.StartedS);
			GetUpJson->SetNumberField(TEXT("duration_s"), GetUps.DurationS);
			GetUpJson->SetNumberField(TEXT("stall_s"), GetUps.StallS);
			GetUpJson->SetNumberField(TEXT("paused_s"), GetUps.PausedS);
			GetUpJson->SetNumberField(TEXT("paused_ease_s"), GetUps.PausedEaseS);
			GetUpJson->SetNumberField(TEXT("paused_behind_s"), GetUps.PausedBehindS);
			GetUpJson->SetNumberField(TEXT("paused_end_s"), GetUps.PausedEndS);
			GetUpJson->SetNumberField(TEXT("behind_held_s"), GetUps.BehindHeldS);
			GetUpJson->SetNumberField(TEXT("plank_s"), GetUps.PlankS);
			GetUpJson->SetNumberField(TEXT("plank_max_cm"), GetUps.PlankMaxCm);
			GetUpJson->SetNumberField(TEXT("plank_after_s"), GetUps.PlankAfterS);
			GetUpJson->SetNumberField(TEXT("rise_feet_cm"), GetUps.RiseFeetCm);
			GetUpJson->SetNumberField(TEXT("rise_trunk_deg"), GetUps.RiseTrunkDeg);
			GetUpJson->SetNumberField(TEXT("lay_s"), GetUps.LayS);
			GetUpJson->SetStringField(TEXT("given_up"), GetUps.GivenUp);
			GetUpJson->SetNumberField(TEXT("hits"), GetUps.Hits);
			GetUpJson->SetNumberField(TEXT("pressed_max_n"), GetUps.PressedMaxN);
			GetUpJson->SetNumberField(TEXT("led_attempts"), GetUps.LedAttempts);
			GetUpJson->SetNumberField(TEXT("not_led_attempts"), GetUps.NotLedAttempts);
			GetUpJson->SetStringField(TEXT("not_led"), GetUps.NotLed);
			GetUpJson->SetNumberField(TEXT("held_s"), GetUps.HeldS);
			GetUpJson->SetNumberField(TEXT("hold_max_n"), GetUps.HoldMaxN);
			GetUpJson->SetNumberField(TEXT("pace_min"), GetUps.PaceMin);
			GetUpJson->SetNumberField(TEXT("first_started_s"), GetUps.FirstStartedS);
			GetUpJson->SetNumberField(TEXT("hit_free_min"), GetUps.HitFreeMin);
			GetUpJson->SetNumberField(TEXT("hit_off_cm"), GetUps.HitOffCm);
			GetUpJson->SetNumberField(TEXT("rise_clip_trunk_deg"), GetUps.RiseClipTrunkDeg);
			GetUpJson->SetNumberField(TEXT("rise_clip_feet_cm"), GetUps.RiseClipFeetCm);
			// Decision 202 (getup.table_palms): the palms on a tabletop.
			GetUpJson->SetNumberField(TEXT("table_attempts"), GetUps.TableAttempts);
			GetUpJson->SetNumberField(TEXT("table_palms"), GetUps.TablePalms);
			GetUpJson->SetNumberField(TEXT("table_palm_gap_min_left_cm"), GetUps.TablePalmGapMinCm[0]);
			GetUpJson->SetNumberField(TEXT("table_palm_gap_min_right_cm"), GetUps.TablePalmGapMinCm[1]);
			GetUpJson->SetNumberField(TEXT("table_palm_on_left_s"), GetUps.TablePalmOnS[0]);
			GetUpJson->SetNumberField(TEXT("table_palm_on_right_s"), GetUps.TablePalmOnS[1]);
			GetUpJson->SetNumberField(TEXT("table_palm_flat_left_s"), GetUps.TablePalmFlatS[0]);
			GetUpJson->SetNumberField(TEXT("table_palm_flat_right_s"), GetUps.TablePalmFlatS[1]);
			GetUpJson->SetNumberField(TEXT("table_steps"), GetUps.TableSteps);
			GetUpJson->SetNumberField(TEXT("table_arm_reach_max"), GetUps.TableArmReachMax);
			GetUpJson->SetNumberField(TEXT("table_released_s"), GetUps.TableReleasedS);
			// How every attempt began (R2, step 8): the clip and the time it took, how far the clip as laid stood from the body, and, when
			// the matcher chose it, the matcher's choice.
			TArray<TSharedPtr<FJsonValue>> StartsJson;
			for (const FSandboxGetUpStart& Start : GetUps.Starts)
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetNumberField(TEXT("at_s"), Start.AtS);
				Entry->SetStringField(TEXT("clip"), Start.Clip);
				Entry->SetBoolField(TEXT("mirrored"), Start.bMirrored);
				Entry->SetNumberField(TEXT("time_s"), Start.TimeS);
				Entry->SetNumberField(TEXT("pelvis_off_cm"), Start.PelvisOffCm);
				Entry->SetNumberField(TEXT("off_cm"), Start.OffCm);
				Entry->SetNumberField(TEXT("pose_deg"), Start.PoseDeg);
				Entry->SetNumberField(TEXT("floor_over_cm"), Start.FloorOverCm);
				Entry->SetNumberField(TEXT("fit_min_cm"), Start.FitMinCm);
				Entry->SetNumberField(TEXT("fit_max_cm"), Start.FitMaxCm);
				Entry->SetNumberField(TEXT("ended_s"), Start.EndedS);
				Entry->SetStringField(TEXT("ended"), Start.Ended);
				Entry->SetBoolField(TEXT("matched"), Start.bMatched);
				if (Start.bMatched)
				{
					Entry->SetNumberField(TEXT("cost_cm"), Start.CostCm);
					Entry->SetNumberField(TEXT("places_cm"), Start.PlacesCm);
					Entry->SetNumberField(TEXT("up_deg"), Start.UpDeg);
					Entry->SetNumberField(TEXT("yaw_deg"), Start.YawDeg);
					Entry->SetStringField(TEXT("next"), Start.Next);
					Entry->SetNumberField(TEXT("next_cost_cm"), Start.NextCostCm);
					Entry->SetStringField(TEXT("best_any"), Start.BestAny);
					Entry->SetNumberField(TEXT("best_any_cost_cm"), Start.BestAnyCostCm);
					Entry->SetStringField(TEXT("best_roll"), Start.BestRoll);
					Entry->SetNumberField(TEXT("best_roll_cost_cm"), Start.BestRollCostCm);
				}
				StartsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			GetUpJson->SetArrayField(TEXT("starts"), StartsJson);
			// Every roll before a clip (R2, step 9, getup.roll): which side lay down, which way it rolled, how far and how long.
			TArray<TSharedPtr<FJsonValue>> RollsJson;
			for (const FSandboxGetUpRoll& Roll : GetUps.Rolls)
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetNumberField(TEXT("at_s"), Roll.AtS);
				Entry->SetBoolField(TEXT("on_left"), Roll.bOnLeft);
				Entry->SetBoolField(TEXT("to_front"), Roll.bToFront);
				Entry->SetNumberField(TEXT("from_deg"), Roll.FromDeg);
				Entry->SetNumberField(TEXT("to_deg"), Roll.ToDeg);
				Entry->SetNumberField(TEXT("s"), Roll.DurationS);
				Entry->SetBoolField(TEXT("done"), Roll.bDone);
				Entry->SetStringField(TEXT("ended"), Roll.Ended);
				Entry->SetBoolField(TEXT("facing_down_from"), Roll.bFacingDownFrom);
				Entry->SetBoolField(TEXT("facing_down_to"), Roll.bFacingDownTo);
				RollsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			GetUpJson->SetArrayField(TEXT("rolls"), RollsJson);
			// Attempts given up by kind (ESandboxGiveUp), and decision 18's drag (getup.drag).
			{
				const TSharedRef<FJsonObject> ByKind = MakeShared<FJsonObject>();
				for (int32 Kind = 0; Kind < static_cast<int32>(ESandboxGiveUp::Count); ++Kind)
				{
					ByKind->SetNumberField(GiveUpName(static_cast<ESandboxGiveUp>(Kind)), GetUps.GivenUpBy[Kind]);
				}
				GetUpJson->SetObjectField(TEXT("given_up_by"), ByKind);
				GetUpJson->SetNumberField(TEXT("dragged_s"), GetUps.DraggedS);
				GetUpJson->SetNumberField(TEXT("carry_against_holds_max_n"), GetUps.CarryAgainstHoldsMaxN);
				GetUpJson->SetNumberField(TEXT("carry_against_holds_ns"), GetUps.CarryAgainstHoldsNs);
				GetUpJson->SetNumberField(TEXT("arm_yield_s"), GetUps.ArmYieldS);
				GetUpJson->SetNumberField(TEXT("arm_pull_s"), GetUps.ArmPullS);
			}
			GetUpJson->SetNumberField(TEXT("rolls_done"), GetUps.Rolls.FilterByPredicate([](const FSandboxGetUpRoll& Roll) { return Roll.bDone; }).Num());
			GetUpJson->SetNumberField(TEXT("seconds"), GetUpFrames * FixedDt);
			GetUpJson->SetNumberField(TEXT("assist_force_share_mean"), GetUpFrames > 0 ? GetUpAssistShareSum / GetUpFrames : 0.0);
			GetUpJson->SetNumberField(TEXT("assist_force_share_max"), GetUpAssistShareMax);
			GetUpJson->SetNumberField(TEXT("assist_torque_share_max"), GetUpTorqueShareMax);
			ControlJson->SetObjectField(TEXT("get_up"), GetUpJson);
		}
		// What the world gave the body: the old assist and the carry, by state, by body while getting up, by direction (decision 15).
		ControlJson->SetObjectField(TEXT("authority"), AuthorityTally.ToJson());

		// The motion library, once it is built (R2's step 8): every motion, what it begins and ends with, its contacts
		// with its floor, its mirror's error, and which other get-up begins nearest it.
		if (Controller->GetMotionLibrary().IsBuilt())
		{
			const FSandboxMotionLibrary& Library = Controller->GetMotionLibrary();
			const TSharedRef<FJsonObject> LibraryJson = MakeShared<FJsonObject>();
			TArray<TSharedPtr<FJsonValue>> VariantsJson;
			int32 Candidates = 0;
			double AsymmetryCm = 0.0;
			for (const FSandboxMotionVariant& Variant : Library.GetVariants())
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("key"), Variant.Key);
				Entry->SetStringField(TEXT("name"), Variant.Name);
				Entry->SetStringField(TEXT("kind"), Variant.Kind);
				Entry->SetStringField(TEXT("lies"), Variant.Lies);
				Entry->SetBoolField(TEXT("mirrored"), Variant.bMirrored);
				Entry->SetBoolField(TEXT("match"), Variant.bMatch);
				Entry->SetNumberField(TEXT("length_s"), Variant.LengthS);
				Entry->SetNumberField(TEXT("keys"), Variant.Keys);
				Entry->SetNumberField(TEXT("stands_s"), Variant.StandsS);
				Entry->SetNumberField(TEXT("window_travel_cm"), Variant.WindowTravelCm);
				Entry->SetNumberField(TEXT("mirror_error_cm"), Variant.MirrorErrorCm);
				Entry->SetNumberField(TEXT("source_asymmetry_cm"), Variant.SourceAsymmetryCm);
				Entry->SetStringField(TEXT("nearest"), Variant.Nearest);
				Entry->SetNumberField(TEXT("nearest_cost_cm"), Variant.NearestCostCm);
				const int32 PelvisFeature = Library.GetPelvisFeature();
				if (Variant.Places.Num() > 0 && Variant.Places[0].IsValidIndex(PelvisFeature))
				{
					Entry->SetArrayField(TEXT("pelvis_start_cm"), SandboxJson::VectorToArray(Variant.Places[0][PelvisFeature]));
					Entry->SetArrayField(TEXT("pelvis_end_cm"), SandboxJson::VectorToArray(Variant.Places.Last()[PelvisFeature]));
				}
				TArray<TSharedPtr<FJsonValue>> TouchingJson;
				for (int32 Bone = 0; Bone < Library.GetSpec().FeatureBones.Num() && Variant.Touches.Num() > 0; ++Bone)
				{
					if (Variant.Touches[0] & (1u << Bone))
					{
						TouchingJson.Add(MakeShared<FJsonValueString>(Library.GetSpec().FeatureBones[Bone].ToString()));
					}
				}
				Entry->SetArrayField(TEXT("touching_at_start"), TouchingJson);
				TArray<TSharedPtr<FJsonValue>> ContactsJson;
				for (const FSandboxMotionContact& Contact : Variant.Contacts)
				{
					const TSharedRef<FJsonObject> Each = MakeShared<FJsonObject>();
					Each->SetStringField(TEXT("bone"), Contact.Bone.ToString());
					Each->SetNumberField(TEXT("from_s"), Contact.FromS);
					Each->SetNumberField(TEXT("to_s"), Contact.ToS);
					Each->SetNumberField(TEXT("lowest_min_cm"), Contact.LowestMinCm);
					Each->SetNumberField(TEXT("lowest_max_cm"), Contact.LowestMaxCm);
					ContactsJson.Add(MakeShared<FJsonValueObject>(Each));
				}
				Entry->SetArrayField(TEXT("contacts"), ContactsJson);
				VariantsJson.Add(MakeShared<FJsonValueObject>(Entry));
				Candidates += Variant.bMatch ? 1 : 0;
				AsymmetryCm = FMath::Max(AsymmetryCm, Variant.SourceAsymmetryCm);
			}
			LibraryJson->SetNumberField(TEXT("variant_count"), Library.GetVariants().Num());
			LibraryJson->SetNumberField(TEXT("match_count"), Candidates);
			LibraryJson->SetNumberField(TEXT("mirror_error_max_cm"), Library.MirrorErrorMaxCm());
			LibraryJson->SetNumberField(TEXT("source_asymmetry_max_cm"), AsymmetryCm);
			LibraryJson->SetNumberField(TEXT("getups_lying_at_start"), Library.GetUpsLyingAtStart());
			LibraryJson->SetArrayField(TEXT("variants"), VariantsJson);
			ControlJson->SetObjectField(TEXT("motion_library"), LibraryJson);
		}

		// A clip's pose asked for at the end of the run, and how every clip that was read fits the body: how far
		// the two skeletons' reference poses are apart at each joint, and the furthest the clip asks a joint
		// beyond its range.
		{
			FString ClipPath;
			double ClipTimeS = 0.0;
			double ClipWeight = 0.0;
			if (Controller->GetClipPose(ClipPath, ClipTimeS, ClipWeight))
			{
				const TSharedRef<FJsonObject> Held = MakeShared<FJsonObject>();
				Held->SetStringField(TEXT("clip"), ClipPath);
				Held->SetNumberField(TEXT("time_s"), ClipTimeS);
				Held->SetNumberField(TEXT("weight"), ClipWeight);
				ControlJson->SetObjectField(TEXT("clip_pose"), Held);
			}
			// R4 after decision 248 (balance.clip_lead_yield): the leads a hit or a fall ended, and when the first was (-1 none).
			ControlJson->SetNumberField(TEXT("clip_lead_drops"), Controller->GetClipLeadDrops());
			ControlJson->SetNumberField(TEXT("clip_lead_dropped_s"), Controller->GetClipLeadDroppedS());
			ControlJson->SetNumberField(TEXT("clip_stumbles"), Controller->GetClipStumbles());
			// Decision 522 (balance.lead_trip_ns): the leads a thing on the way tripped.
			ControlJson->SetNumberField(TEXT("lead_trips"), Controller->GetLeadTrips());
			// Decision 524 (getup.turn_away): the turns that went over the clear side.
			ControlJson->SetNumberField(TEXT("turns_away"), Controller->GetTurnsAway());
			// R4, the legs that follow a pull (balance.pull_walk): the walks a pull began.
			ControlJson->SetNumberField(TEXT("pull_walks"), Controller->GetPullWalks());
			ControlJson->SetNumberField(TEXT("pull_walk_turns"), Controller->GetPullWalkTurns());
			ControlJson->SetNumberField(TEXT("pull_walk_held_stops"), Controller->GetPullWalkHeldStops());
			// R4, decision 274 (balance.clip_lead_finish): the hits a lead finished its step after, and when the first was (-1 none).
			ControlJson->SetNumberField(TEXT("clip_lead_finishes"), Controller->GetClipLeadFinishes());
			ControlJson->SetNumberField(TEXT("clip_lead_finished_s"), Controller->GetClipLeadFinishedS());
			// AQ-4: what PushTuningToControls handed the muscles' and the assist's controls.
			{
				const TSharedRef<FJsonObject> Push = MakeShared<FJsonObject>();
				Push->SetNumberField(TEXT("passes"), Controller->GetPushPasses());
				Push->SetNumberField(TEXT("empty_passes"), Controller->GetPushPassesEmpty());
				Push->SetNumberField(TEXT("controls"), static_cast<double>(Controller->GetPushedControls()));
				ControlJson->SetObjectField(TEXT("push"), Push);
			}
			TArray<FString> Paths;
			Controller->GetClips().GetKeys(Paths);
			Paths.Sort();
			TArray<TSharedPtr<FJsonValue>> ClipsJson;
			const auto Triple = [](const FVector& Value)
			{
				TArray<TSharedPtr<FJsonValue>> Out;
				for (int32 Axis = 0; Axis < 3; ++Axis)
				{
					Out.Add(MakeShared<FJsonValueNumber>(Value[Axis]));
				}
				return Out;
			};
			for (const FString& Path : Paths)
			{
				const FSandboxClipPose& Clip = *Controller->GetClips()[Path];
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("clip"), Path);
				Entry->SetNumberField(TEXT("length_s"), Clip.GetLengthS());
				Entry->SetNumberField(TEXT("keys"), Clip.GetKeyCount());
				// Where the clip has the pelvis at its start and at its end, in the space of its root, scaled to this body.
				Entry->SetArrayField(TEXT("pelvis_start_cm"), Triple(Clip.PelvisAt(0.0).GetLocation()));
				Entry->SetArrayField(TEXT("pelvis_end_cm"), Triple(Clip.PelvisAt(Clip.GetLengthS()).GetLocation()));
				double ExcessDeg = 0.0;
				FString ExcessJoint;
				TArray<TSharedPtr<FJsonValue>> JointsJson;
				for (const FSandboxClipJointFit& Fit : Clip.GetFits())
				{
					const TSharedRef<FJsonObject> JointJson = MakeShared<FJsonObject>();
					JointJson->SetStringField(TEXT("bone"), Fit.Bone.ToString());
					JointJson->SetNumberField(TEXT("reference_turn_deg"), Fit.ReferenceTurnDeg);
					if (Fit.ReferenceDirectionDeg >= 0.0)
					{
						JointJson->SetNumberField(TEXT("reference_direction_deg"), Fit.ReferenceDirectionDeg);
					}
					JointJson->SetNumberField(TEXT("limit_excess_deg"), Fit.LimitExcessDeg);
					JointJson->SetNumberField(TEXT("limit_excess_at_s"), Fit.LimitExcessAtS);
					JointJson->SetArrayField(TEXT("limit_angles_deg"), Triple(Fit.LimitAnglesDeg));
					JointJson->SetArrayField(TEXT("limit_ranges_deg"), Triple(Fit.LimitRangeDeg));
					JointsJson.Add(MakeShared<FJsonValueObject>(JointJson));
					if (Fit.LimitExcessDeg > ExcessDeg)
					{
						ExcessDeg = Fit.LimitExcessDeg;
						ExcessJoint = Fit.Bone.ToString();
					}
				}
				Entry->SetNumberField(TEXT("limit_excess_max_deg"), ExcessDeg);
				Entry->SetStringField(TEXT("limit_excess_joint"), ExcessJoint);
				Entry->SetArrayField(TEXT("joints"), JointsJson);
				ClipsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			if (ClipsJson.Num() > 0)
			{
				ControlJson->SetArrayField(TEXT("clips"), ClipsJson);
			}
		}

		// The tuning the body had at the end of the run, where it came from and every change on the way,
		// so a result can always be traced back to its parameters.
		const TSharedRef<FJsonObject> TuningJson = MakeShared<FJsonObject>();
		TArray<TPair<FString, double>> TuningValues;
		Controller->GetTuning().ListValues(TuningValues);
		for (const TPair<FString, double>& Value : TuningValues)
		{
			TuningJson->SetNumberField(Value.Key, Value.Value);
		}
		ControlJson->SetObjectField(TEXT("tuning"), TuningJson);

		const FSandboxParamStore& Params = FSandboxParamStore::Get();
		const TSharedRef<FJsonObject> Source = MakeShared<FJsonObject>();
		Source->SetStringField(TEXT("directory"), Params.GetDirectory());
		TArray<FString> FileNames;
		Params.GetFileNames(FileNames);
		TArray<TSharedPtr<FJsonValue>> FileValues;
		for (const FString& FileName : FileNames)
		{
			FileValues.Add(MakeShared<FJsonValueString>(FileName));
		}
		Source->SetArrayField(TEXT("files"), FileValues);
		const TSharedRef<FJsonObject> OverridesJson = MakeShared<FJsonObject>();
		for (const TPair<FString, double>& Override : Params.GetOverrides())
		{
			OverridesJson->SetNumberField(Override.Key, Override.Value);
		}
		Source->SetObjectField(TEXT("overrides"), OverridesJson);
		ControlJson->SetObjectField(TEXT("tuning_source"), Source);

		// The state timeline: every state with the time it began and what caused it.
		ControlJson->SetArrayField(TEXT("states"), StateTimeline);
		ControlJson->SetStringField(TEXT("end_state"), EndState);
		ControlJson->SetStringField(TEXT("state_sequence"), StateSequence);
		ControlJson->SetArrayField(TEXT("tuning_changes"), TuningChanges);

		// Balance as the body senses it, over the settled frames in which it was upright.
		const TSharedRef<FJsonObject> BalanceJson = MakeShared<FJsonObject>();
		BalanceJson->SetNumberField(TEXT("frames"), BalanceFrames);
		BalanceJson->SetNumberField(TEXT("frames_no_foot"), FeetFrames[0]);
		BalanceJson->SetNumberField(TEXT("frames_one_foot"), FeetFrames[1]);
		BalanceJson->SetNumberField(TEXT("frames_both_feet"), FeetFrames[2]);
		BalanceJson->SetField(TEXT("com_margin_min_cm"), bHaveMargins ? Number(MinComMarginCm) : Null());
		BalanceJson->SetField(TEXT("com_margin_mean_cm"), bHaveMargins ? Number(ComMarginSum / SupportedFrames) : Null());
		BalanceJson->SetField(TEXT("capture_margin_min_cm"), bHaveMargins ? Number(MinCaptureMarginCm) : Null());
		BalanceJson->SetField(TEXT("capture_margin_mean_cm"), bHaveMargins ? Number(CaptureMarginSum / SupportedFrames) : Null());
		BalanceJson->SetNumberField(TEXT("capture_outside_frames"), CaptureOutsideFrames);
		// The floor's push on the two feet over the body's weight: 1 when the feet carry all of it.
		BalanceJson->SetField(TEXT("support_share_mean"), bHaveMargins ? Number(SupportShareSum / SupportedFrames) : Null());
		// The controller's own decisions: frames in which it needed a step, the first of them, and the lowest
		// margin it decided on.
		BalanceJson->SetNumberField(TEXT("step_needed_frames"), StepNeededFrames);
		BalanceJson->SetField(TEXT("step_needed_first_t"), FirstStepNeededFrame >= 0 ? Number(FirstStepNeededFrame * FixedDt) : Null());
		BalanceJson->SetField(TEXT("decision_margin_min_cm"), MinDecisionMarginCm != TNumericLimits<double>::Max() ? Number(MinDecisionMarginCm) : Null());
		BalanceJson->SetNumberField(TEXT("replants"), Controller->GetReplantCount());
		// The strategies: the largest lean of the legs at the ankles and bend at the hips, and the slow part's
		// shift of the centre of pressure at the end (forward, sideways).
		BalanceJson->SetNumberField(TEXT("ankle_lean_max_deg"), AnkleLeanMaxDeg);
		BalanceJson->SetNumberField(TEXT("hip_bend_max_deg"), HipBendMaxDeg);
		BalanceJson->SetNumberField(TEXT("ankle_integral_forward_cm"), Controller->GetAnkleIntegralCm().X);
		BalanceJson->SetNumberField(TEXT("ankle_integral_side_cm"), Controller->GetAnkleIntegralCm().Y);
		// A held push: the largest force felt in every frame of the pressure window, and the largest lean into it.
		BalanceJson->SetNumberField(TEXT("sustained_force_max_n"), SustainedMaxN);
		BalanceJson->SetNumberField(TEXT("lean_max_cm"), LeanMaxCm);
		ControlJson->SetObjectField(TEXT("balance"), BalanceJson);

		// Stagger: how often and how long the body had to step, and how much the assist did meanwhile.
		{
			const TSharedRef<FJsonObject> StaggerJson = MakeShared<FJsonObject>();
			int32 Entries = 0;
			for (const FSandboxStateChange& Change : Controller->GetStateLog())
			{
				Entries += Change.State == ESandboxBodyState::Stagger ? 1 : 0;
			}
			StaggerJson->SetNumberField(TEXT("count"), Entries);
			StaggerJson->SetNumberField(TEXT("frames"), StaggerFrames);
			StaggerJson->SetNumberField(TEXT("seconds"), StaggerFrames * FixedDt);
			StaggerJson->SetNumberField(TEXT("assist_force_share_mean"), StaggerFrames > 0 ? StaggerAssistShareSum / StaggerFrames : 0.0);
			StaggerJson->SetNumberField(TEXT("assist_force_share_max"), StaggerAssistShareMax);
			StaggerJson->SetNumberField(TEXT("assist_torque_share_mean"), StaggerFrames > 0 ? StaggerTorqueShareSum / StaggerFrames : 0.0);
			StaggerJson->SetNumberField(TEXT("assist_torque_share_max"), StaggerTorqueShareMax);
			ControlJson->SetObjectField(TEXT("stagger"), StaggerJson);
		}

		// Where the assist held each body at the end, relative to the spawn point: anchors follow the support.
		{
			FSandboxBodyControlView View;
			Controller->GetControlView(View);
			TArray<TSharedPtr<FJsonValue>> TargetsJson;
			for (const FSandboxAssistView& AssistView : View.Assists)
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetStringField(TEXT("bone"), AssistView.Bone.ToString());
				const FVector Location = AssistView.Target.GetLocation() - Spec.SpawnLocationCm;
				TArray<TSharedPtr<FJsonValue>> LocationJson;
				for (int32 Axis = 0; Axis < 3; ++Axis)
				{
					LocationJson.Add(MakeShared<FJsonValueNumber>(Location[Axis]));
				}
				Entry->SetArrayField(TEXT("final_location_cm"), LocationJson);
				if (const FVector* Start = StartAnchorsCm.Find(AssistView.Bone))
				{
					Entry->SetNumberField(TEXT("shift_cm"), FVector::Dist2D(AssistView.Target.GetLocation(), *Start));
				}
				TargetsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			ControlJson->SetArrayField(TEXT("assist_targets"), TargetsJson);
		}

		// The fall: when the controller let the body go, how long until it lay still, and which way it went
		// (the angle of the centre of mass's way over the floor: 0 is +x, 90 is +y).
		const TSharedRef<FJsonObject> FallJson = MakeShared<FJsonObject>();
		const FVector FallWay = ComFinalCm - ComAtFallStartCm;
		FallJson->SetField(TEXT("started_t"), bWentDown ? Number(FallingStartFrame * FixedDt) : Null());
		FallJson->SetField(TEXT("rest_after_s"), bRestAfterFall ? Number(RestAfterFallS) : Null());
		FallJson->SetField(TEXT("distance_cm"), bWentDown ? Number(FallWay.Size2D()) : Null());
		FallJson->SetField(TEXT("direction_deg"), bWentDown ? Number(FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(FallWay.Y, FallWay.X)) + 360.0, 360.0)) : Null());
		// R3, step 1: what the first fall's sense foresaw (USandboxBodyController::GetFallSense), against what happened.
		if (FallSenseForeseenS.Num() > 0)
		{
			const TSharedRef<FJsonObject> SenseJson = MakeShared<FJsonObject>();
			const bool bMet = FallSenseImpactS >= 0.0;
			SenseJson->SetNumberField(TEXT("frames"), FallSenseForeseenS.Num());
			SenseJson->SetNumberField(TEXT("foreseen_s"), FallSenseForeseenS[0] - FallSenseStartS);
			SenseJson->SetBoolField(TEXT("other_than_floor"), bFallSenseOther);
			SenseJson->SetField(TEXT("impact_s"), bMet ? Number(FallSenseImpactS - FallSenseStartS) : Null());
			SenseJson->SetField(TEXT("first_error_s"), bMet ? Number(FallSenseForeseenS[0] - FallSenseImpactS) : Null());
			double ErrorSumS = 0.0;
			for (const double ForeseenS : FallSenseForeseenS)
			{
				ErrorSumS += FMath::Abs(ForeseenS - FallSenseImpactS);
			}
			SenseJson->SetField(TEXT("mean_abs_error_s"), bMet ? Number(ErrorSumS / FallSenseForeseenS.Num()) : Null());
			// The way foreseen at the fall's start against the way the centre of mass went until the trunk touched, degrees; none for a
			// body that went less than 5 cm over the floor (it sank).
			const FVector2D WentCm(FallSenseImpactComCm.X - FallSenseStartComCm.X, FallSenseImpactComCm.Y - FallSenseStartComCm.Y);
			const FVector2D Went = WentCm.GetSafeNormal();
			const bool bWays = bMet && WentCm.Size() >= 5.0 && !FallSenseWay.IsNearlyZero();
			SenseJson->SetField(TEXT("went_cm"), bMet ? Number(WentCm.Size()) : Null());
			SenseJson->SetField(TEXT("way_error_deg"), bWays ? Number(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(FallSenseWay, Went), -1.0, 1.0)))) : Null());
			FallJson->SetObjectField(TEXT("sense"), SenseJson);
		}
		// L5, step 1 (fall.sign_outside_cm): the sign of a fall before it is called one, as measured.
		{
			const USandboxBodyController::FFallSignView& Sign = Controller->GetFallSignView();
			const TSharedRef<FJsonObject> SignJson = MakeShared<FJsonObject>();
			SignJson->SetNumberField(TEXT("signs"), Sign.Signs);
			TArray<TSharedPtr<FJsonValue>> Leads;
			for (const double Lead : Sign.LeadS)
			{
				Leads.Add(Number(Lead));
			}
			SignJson->SetArrayField(TEXT("lead_s"), Leads);
			SignJson->SetNumberField(TEXT("falls_without"), Sign.FallsWithout);
			SignJson->SetNumberField(TEXT("stood"), Sign.Stood);
			FallJson->SetObjectField(TEXT("sign"), SignJson);
		}
		// R3 (items a to f, docs/recon/r3_plan.md): what the controller's last fall run did, when one ran (read only).
		if (Controller->GetFallRunCount() > 0)
		{
			const TSharedRef<FJsonObject> RunJson = MakeShared<FJsonObject>();
			RunJson->SetNumberField(TEXT("runs"), Controller->GetFallRunCount());
			RunJson->SetNumberField(TEXT("start_time_to_impact_s"), Controller->GetFallRunStartTimeToImpactS());
			RunJson->SetBoolField(TEXT("curled"), Controller->GetFallRunCurled());
			RunJson->SetNumberField(TEXT("turn_side"), Controller->GetFallRunTurnSide());
			RunJson->SetNumberField(TEXT("arms_caught"), Controller->GetFallRunArmsCaught());
			RunJson->SetNumberField(TEXT("hits_while_catching"), Controller->GetFallRunHitsWhileCatching());
			RunJson->SetBoolField(TEXT("held_while_catching"), Controller->GetFallRunHeldWhileCatching());
			const TCHAR* const Sides[2] = { TEXT("left"), TEXT("right") };
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const double TouchS = Controller->GetFallRunTouchS(Side);
				RunJson->SetField(FString::Printf(TEXT("hand_%s_touch_s"), Sides[Side]), TouchS >= 0.0 ? Number(TouchS - Controller->GetFallRunStartS()) : Null());
				const double PalmDeg = Controller->GetFallRunPalmToFloorDeg(Side);
				RunJson->SetField(FString::Printf(TEXT("palm_%s_to_floor_deg"), Sides[Side]), PalmDeg >= 0.0 ? Number(PalmDeg) : Null());
				const double ElbowDeg = Controller->GetFallRunElbowAtTouchDeg(Side);
				RunJson->SetField(FString::Printf(TEXT("elbow_%s_at_touch_deg"), Sides[Side]), ElbowDeg >= 0.0 ? Number(ElbowDeg) : Null());
				// The arm's reach (7 December 2026): the wrist's gap to its catch target as the catch began, its least and as the reach
				// ended, cm, and how long it reached, s.
				double GapStartCm = -1.0, GapMinCm = -1.0, GapEndCm = -1.0, ReachStartS = -1.0, ReachEndS = -1.0;
				Controller->GetFallRunReach(Side, GapStartCm, GapMinCm, GapEndCm, ReachStartS, ReachEndS);
				RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_start_cm"), Sides[Side]), GapStartCm >= 0.0 ? Number(GapStartCm) : Null());
				RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_min_cm"), Sides[Side]), GapMinCm >= 0.0 ? Number(GapMinCm) : Null());
				RunJson->SetField(FString::Printf(TEXT("reach_%s_gap_end_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(GapEndCm) : Null());
				RunJson->SetField(FString::Printf(TEXT("reach_%s_s"), Sides[Side]), ReachStartS >= 0.0 && ReachEndS >= ReachStartS ? Number(ReachEndS - ReachStartS) : Null());
				double TargetZ = 0.0, WristZ = 0.0;
				Controller->GetFallRunReachHeights(Side, TargetZ, WristZ);
				RunJson->SetField(FString::Printf(TEXT("reach_%s_target_end_z_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(TargetZ) : Null());
				RunJson->SetField(FString::Printf(TEXT("reach_%s_wrist_end_z_cm"), Sides[Side]), GapEndCm >= 0.0 ? Number(WristZ) : Null());
			}
			FallJson->SetObjectField(TEXT("r3"), RunJson);
		}
		Natural.WriteFall(*FallJson);
		ControlJson->SetObjectField(TEXT("fall"), FallJson);
		Natural.WriteControl(*ControlJson);

		// What the body took from contacts with other simulated bodies: the hits it could feel.
		ControlJson->SetNumberField(TEXT("contact_impulse_ns"), Controller->GetContactImpulseNs());
		ControlJson->SetNumberField(TEXT("contact_reports"), Controller->GetContactReportCount());
		ControlJson->SetNumberField(TEXT("double_overs"), Controller->GetDoubleOverCount());
		ControlJson->SetNumberField(TEXT("max_belly_hit_ns"), Controller->GetMaxBellyHitNs());
		if (Controller->GetWeightMaxNm() > 0.0)
		{
			// The weight torques (muscles.<group>.weight_share): the largest, and the largest change of one in a frame.
			FName StepBone;
			double StepAtS = 0.0;
			const double StepNm = Controller->GetWeightStepMaxNm(StepBone, StepAtS);
			const TSharedRef<FJsonObject> WeightJson = MakeShared<FJsonObject>();
			WeightJson->SetBoolField(TEXT("on_at_end"), Controller->IsCarryingWeight());
			WeightJson->SetNumberField(TEXT("max_nm"), Controller->GetWeightMaxNm());
			WeightJson->SetNumberField(TEXT("step_max_nm"), StepNm);
			WeightJson->SetStringField(TEXT("step_max_joint"), StepBone.ToString());
			WeightJson->SetNumberField(TEXT("step_max_t"), StepAtS);
			WeightJson->SetNumberField(TEXT("held_share_at_end"), Controller->GetWeightHeld());
			ControlJson->SetObjectField(TEXT("weight"), WeightJson);
		}
		ControlJson->SetNumberField(TEXT("knockdowns"), Controller->GetKnockdownCount());
		// L2 (reactions.knee_give): how many times a knee gave to a blow from behind, and how many such blows felled the body.
		ControlJson->SetNumberField(TEXT("knee_gives"), Controller->GetKneeGiveCount());
		ControlJson->SetNumberField(TEXT("knee_fells"), Controller->GetKneeFellCount());
		// FR-46 (reactions.sweep_fell_from_ns): kicks from a side that swept a loaded lower leg from under the body.
		ControlJson->SetNumberField(TEXT("sweep_fells"), Controller->GetSweepFellCount());
		// The fastest a thing came at each lower leg (the kick's speed as the leg met it; read only).
		ControlJson->SetNumberField(TEXT("leg_comes_left_mps"), Controller->GetLegComesMaxMps(0));
		ControlJson->SetNumberField(TEXT("leg_comes_right_mps"), Controller->GetLegComesMaxMps(1));
		// The fastest a thing came at the head of the upright body (read only), and the knockdowns by that speed (reactions.knockdown_head_from_mps).
		ControlJson->SetNumberField(TEXT("head_comes_upright_mps"), Controller->GetHeadComesMaxMps());
		ControlJson->SetNumberField(TEXT("knockdowns_by_speed"), Controller->GetKnockdownBySpeedCount());
		ControlJson->SetNumberField(TEXT("lying_flinches"), Controller->GetLyingFlinchCount());
		// C47: every blow and push of the scenario, with how far the struck body went in the 0.2 s after it began.
		{
			TArray<TSharedPtr<FJsonValue>> BlowsJson;
			for (const FBlowTrack& Blow : Blows)
			{
				const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
				Entry->SetNumberField(TEXT("t"), Blow.TimeS);
				Entry->SetStringField(TEXT("body"), Blow.Body.ToString());
				Entry->SetNumberField(TEXT("impulse_ns"), Blow.ImpulseNs);
				Entry->SetStringField(TEXT("state"), Blow.State);
				Entry->SetField(TEXT("travel_cm"), Blow.TravelCm >= 0.0 ? Number(Blow.TravelCm) : Null());
				BlowsJson.Add(MakeShared<FJsonValueObject>(Entry));
			}
			ControlJson->SetArrayField(TEXT("blows"), BlowsJson);
		}
		ControlJson->SetNumberField(TEXT("max_head_hit_ns"), Controller->GetMaxHeadHitNs());

		// What the body told its listeners of: every hit and every change of state, in order.
		TArray<TSharedPtr<FJsonValue>> EventsJson;
		int32 HitEvents = 0;
		int32 GrabEvents = 0;
		for (const FSandboxBodyEvent& Event : Controller->GetEvents())
		{
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("t"), Event.TimeS);
			Entry->SetStringField(TEXT("state"), FSandboxBodyTuning::StateName(Event.State));
			if (Event.Type == ESandboxBodyEventType::Hit)
			{
				++HitEvents;
				Entry->SetStringField(TEXT("type"), TEXT("hit"));
				Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
				Entry->SetNumberField(TEXT("impulse_ns"), Event.ImpulseNs.Size());
			}
			else if (Event.Type == ESandboxBodyEventType::DoubledOver)
			{
				Entry->SetStringField(TEXT("type"), TEXT("double_over"));
				Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
				Entry->SetNumberField(TEXT("impulse_ns"), Event.ImpulseNs.Size());
			}
			else if (Event.Type == ESandboxBodyEventType::Grabbed || Event.Type == ESandboxBodyEventType::Released)
			{
				GrabEvents += Event.Type == ESandboxBodyEventType::Grabbed ? 1 : 0;
				Entry->SetStringField(TEXT("type"), Event.Type == ESandboxBodyEventType::Grabbed ? TEXT("grab") : TEXT("release"));
				Entry->SetStringField(TEXT("bone"), Event.Bone.ToString());
				Entry->SetStringField(TEXT("holder"), Event.Holder.ToString());
			}
			else
			{
				Entry->SetStringField(TEXT("type"), TEXT("state"));
				Entry->SetStringField(TEXT("previous_state"), FSandboxBodyTuning::StateName(Event.PreviousState));
				Entry->SetStringField(TEXT("reason"), Event.Reason);
			}
			EventsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		ControlJson->SetNumberField(TEXT("hit_events"), HitEvents);
		ControlJson->SetNumberField(TEXT("grab_events"), GrabEvents);
		ControlJson->SetArrayField(TEXT("events"), EventsJson);
	}
	Root->SetObjectField(TEXT("control"), ControlJson);

	if (EffectorRig)
	{
		// The player's hands: what each one touched and how hard, from its own contact events.
		const TSharedRef<FJsonObject> EffectorsJson = MakeShared<FJsonObject>();
		EffectorsJson->SetNumberField(TEXT("contact_impulse_ns"), EffectorImpulseNs);
		EffectorsJson->SetNumberField(TEXT("max_contact_force_n"), EffectorForceN);
		EffectorsJson->SetNumberField(TEXT("tuning_changes"), EffectorRig->GetTuningChangeCount());
		if (RecordedSource)
		{
			const TSharedRef<FJsonObject> RecordingJson = MakeShared<FJsonObject>();
			RecordingJson->SetStringField(TEXT("file"), Spec.Recording);
			RecordingJson->SetNumberField(TEXT("frames"), RecordedSource->GetRecording().NumFrames());
			RecordingJson->SetNumberField(TEXT("start_frame"), RecordingStartFrame);
			EffectorsJson->SetObjectField(TEXT("recording"), RecordingJson);
		}
		// Measured by the runner with scene queries after every frame, not taken from the solver's contacts.
		EffectorsJson->SetNumberField(TEXT("max_penetration_cm"), EffectorPenetrationCm);
		EffectorsJson->SetNumberField(TEXT("tunnel_frames"), EffectorTunnelFrames);
		EffectorsJson->SetField(TEXT("first_tunnel_frame"), FirstTunnelFrame >= 0 ? Number(FirstTunnelFrame) : Null());
		EffectorsJson->SetField(TEXT("first_tunnel_t"), FirstTunnelFrame >= 0 ? Number(FirstTunnelFrame * FixedDt) : Null());
		EffectorsJson->SetStringField(TEXT("first_tunnelled"), FirstTunnelled.IsNone() ? FString() : FirstTunnelled.ToString());

		const TSharedRef<FJsonObject> EffectorTuningJson = MakeShared<FJsonObject>();
		TArray<TPair<FString, double>> EffectorValues;
		EffectorRig->GetTuning().ListValues(EffectorValues);
		for (const TPair<FString, double>& Value : EffectorValues)
		{
			if (Value.Key.StartsWith(TEXT("effectors.")))
			{
				EffectorTuningJson->SetNumberField(Value.Key, Value.Value);
			}
		}
		EffectorsJson->SetObjectField(TEXT("tuning"), EffectorTuningJson);

		const TSharedRef<FJsonObject> List = MakeShared<FJsonObject>();
		const TArray<TObjectPtr<USandboxEffectorComponent>>& Effectors = EffectorRig->GetEffectors();
		for (int32 Index = 0; Index < Effectors.Num(); ++Index)
		{
			const USandboxEffectorComponent* Effector = Effectors[Index];
			const FSandboxEffectorStats& Stats = Effector->GetStats();
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("mass_kg"), Effector->GetHandMassKg());
			Entry->SetNumberField(TEXT("shape_changes"), Effector->GetStats().ShapeChanges);
			Entry->SetNumberField(TEXT("grips_on_body"), Effector->GetStats().GripsOnBody);
			Entry->SetStringField(TEXT("last_gripped"), Effector->GetStats().LastGripped.IsNone() ? FString() : Effector->GetStats().LastGripped.ToString());
			Entry->SetBoolField(TEXT("open_hand_at_end"), Effector->IsPalmActive());
			Entry->SetNumberField(TEXT("strikes"), Stats.Strikes);
			Entry->SetNumberField(TEXT("grabs"), Stats.Grabs);
			Entry->SetStringField(TEXT("last_grabbed"), Stats.LastGrabbed.IsNone() ? FString() : Stats.LastGrabbed.ToString());
			Entry->SetNumberField(TEXT("grab_frames"), Stats.GrabFrames);
			Entry->SetNumberField(TEXT("grab_slips"), Stats.GrabSlips);
			Entry->SetNumberField(TEXT("grabs_lost"), Stats.GrabsLost);
			Entry->SetNumberField(TEXT("max_grab_stretch_cm"), Stats.MaxGrabStretchCm);
			Entry->SetNumberField(TEXT("grab_overloads"), Stats.GrabOverloads);
			Entry->SetNumberField(TEXT("handle_grabs"), Stats.HandleGrabs);
			Entry->SetNumberField(TEXT("max_grab_force_n"), Stats.MaxGrabForceN);
			Entry->SetField(TEXT("mean_grab_force_n"), Stats.GrabFrames > 0 ? Number(Stats.GrabForceSumN / Stats.GrabFrames) : Null());
			Entry->SetBoolField(TEXT("grabbing_at_end"), Effector->IsGrabbing());
			// C28: the first grab of the character, and when the held body went 10 cm and the chest 5 cm the hand's way.
			if (EffectorGrabLeads.IsValidIndex(Index) && (EffectorGrabLeads[Index].bActive || EffectorGrabLeads[Index].bDone))
			{
				const FGrabLead& Lead = EffectorGrabLeads[Index];
				const TSharedRef<FJsonObject> LeadJson = MakeShared<FJsonObject>();
				LeadJson->SetStringField(TEXT("bone"), Lead.Bone.ToString());
				LeadJson->SetNumberField(TEXT("start_s"), Lead.StartS);
				LeadJson->SetField(TEXT("bone_moved_s"), Lead.BoneMovedS >= 0.0 ? Number(Lead.BoneMovedS) : Null());
				LeadJson->SetField(TEXT("chest_moved_s"), Lead.ChestMovedS >= 0.0 ? Number(Lead.ChestMovedS) : Null());
				LeadJson->SetField(TEXT("arm_lead_s"), Lead.BoneMovedS >= 0.0 && Lead.ChestMovedS >= 0.0 ? Number(Lead.ChestMovedS - Lead.BoneMovedS) : Null());
				Entry->SetObjectField(TEXT("grab_lead"), LeadJson);
			}
			Entry->SetNumberField(TEXT("contact_impulse_ns"), Stats.ContactImpulseNs);
			Entry->SetNumberField(TEXT("max_contact_force_n"), Effector->GetMaxContactForceN());
			Entry->SetNumberField(TEXT("final_contact_force_n"), Effector->GetContactForceN());
			Entry->SetNumberField(TEXT("contact_frames"), Stats.ContactFrames);
			const int32 FirstFrame = EffectorFirstContactFrame[Index];
			Entry->SetField(TEXT("first_contact_frame"), FirstFrame >= 0 ? Number(FirstFrame) : Null());
			Entry->SetField(TEXT("first_contact_t"), FirstFrame >= 0 ? Number(FirstFrame * FixedDt) : Null());
			const TSharedRef<FJsonObject> Touched = MakeShared<FJsonObject>();
			for (const TPair<FName, double>& TouchedBody : Stats.ImpulseByBody)
			{
				Touched->SetNumberField(TouchedBody.Key.ToString(), TouchedBody.Value);
			}
			Entry->SetObjectField(TEXT("touched_impulse_ns"), Touched);
			Entry->SetNumberField(TEXT("max_gap_cm"), Stats.MaxGapCm);
			Entry->SetNumberField(TEXT("final_gap_cm"), Effector->GetGapCm());
			Entry->SetNumberField(TEXT("max_speed_mps"), Stats.MaxSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("max_demand_n"), Stats.MaxDemandN);
			Entry->SetNumberField(TEXT("snaps"), Stats.Snaps);
			// The strike: what was touched first and how fast the hand arrived, then what the runner measured.
			const FEffectorTrack& Track = EffectorTracks[Index];
			Entry->SetStringField(TEXT("first_touched"), Stats.FirstTouched.IsNone() ? FString() : Stats.FirstTouched.ToString());
			Entry->SetField(TEXT("first_contact_speed_mps"), Stats.ContactFrames > 0 ? Number(Stats.FirstContactSpeedCmS * 0.01) : Null());
			Entry->SetStringField(TEXT("struck_bone"), Track.StruckBone.IsNone() ? FString() : Track.StruckBone.ToString());
			Entry->SetField(TEXT("struck_displacement_cm"), Track.StruckBone.IsNone() ? Null() : Number(Track.StruckDisplacementCm));
			Entry->SetNumberField(TEXT("max_penetration_cm"), Track.MaxPenetrationCm);
			Entry->SetStringField(TEXT("deepest_into"), Track.DeepestInto.IsNone() ? FString() : Track.DeepestInto.ToString());
			Entry->SetNumberField(TEXT("tunnel_frames"), Track.TunnelFrames);
			Entry->SetArrayField(TEXT("final_location_cm"), SandboxJson::VectorToArray(Effector->GetHandTransform().GetLocation()));
			List->SetObjectField(Effector->GetId().ToString(), Entry);
		}
		EffectorsJson->SetObjectField(TEXT("list"), List);
		Root->SetObjectField(TEXT("effectors"), EffectorsJson);
	}

	if (Props.Num() > 0)
	{
		TArray<TSharedPtr<FJsonValue>> PropsJson;
		for (int32 Index = 0; Index < Props.Num(); ++Index)
		{
			const AActor* Prop = Props[Index];
			const UPrimitiveComponent* Box = Prop ? Cast<UPrimitiveComponent>(Prop->GetRootComponent()) : nullptr;
			const FBodyInstance* PropBody = Box ? Box->GetBodyInstance() : nullptr;
			const bool bBody = PropBody && PropBody->IsValidBodyInstance();
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("name"), Spec.Props[Index].Name.ToString());
			Entry->SetBoolField(TEXT("simulated"), bBody && PropBody->IsInstanceSimulatingPhysics());
			Entry->SetNumberField(TEXT("mass_kg"), bBody ? PropBody->GetBodyMass() : 0.0);
			Entry->SetArrayField(TEXT("start_location_cm"), SandboxJson::VectorToArray(PropTracks[Index].Start));
			Entry->SetArrayField(TEXT("final_location_cm"), SandboxJson::VectorToArray(bBody ? PropBody->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector));
			// How far its own up axis has turned from the world's: 0 upright, 90 on its side.
			Entry->SetNumberField(TEXT("final_tilt_deg"), bBody ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(PropBody->GetUnrealWorldTransform().GetUnitAxis(EAxis::Z).Z, -1.0, 1.0))) : 0.0);
			Entry->SetNumberField(TEXT("travel_cm"), PropTracks[Index].TravelCm);
			Entry->SetNumberField(TEXT("max_speed_mps"), PropTracks[Index].MaxSpeedCmS * 0.01);
			// At the last letting go (M4's throw: "the thrown object leaves with the hand's speed"); -1 if no hand let it go.
			Entry->SetNumberField(TEXT("release_s"), PropTracks[Index].ReleaseS);
			Entry->SetNumberField(TEXT("speed_at_release_mps"), PropTracks[Index].ReleaseSpeedCmS < 0.0 ? -1.0 : PropTracks[Index].ReleaseSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("hand_speed_at_release_mps"), PropTracks[Index].ReleaseHandSpeedCmS < 0.0 ? -1.0 : PropTracks[Index].ReleaseHandSpeedCmS * 0.01);
			// A held thing's blow (decision 474): when it first met the body, which body, its speed there against that body's, and the
			// largest change of that body's speed in the 0.15 s after; -1 and "" if a held thing never met the body.
			Entry->SetNumberField(TEXT("met_s"), PropTracks[Index].MetS);
			Entry->SetStringField(TEXT("met_bone"), PropTracks[Index].MetBone.IsNone() ? FString() : PropTracks[Index].MetBone.ToString());
			Entry->SetNumberField(TEXT("met_speed_mps"), PropTracks[Index].MetSpeedCmS < 0.0 ? -1.0 : PropTracks[Index].MetSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("struck_speed_change_mps"), PropTracks[Index].StruckChangeCmS < 0.0 ? -1.0 : PropTracks[Index].StruckChangeCmS * 0.01);
			// A throw (item 4 of the owner's list of 8 December): its turning speed as it was let go; the first contact with the
			// character after the last letting go, the speed of the thing's point there against the struck body's, the impulse the
			// body took from it and the largest change of that body's speed in the 0.15 s after; the first thing else it struck (the
			// floor, the furniture, another thing), with its speed the frame before, and how many touches of such things it made.
			const FPropTrack& Track = PropTracks[Index];
			Entry->SetNumberField(TEXT("spin_at_release_rad_s"), Track.ReleaseSpinRadS);
			Entry->SetArrayField(TEXT("velocity_at_release_mps"), SandboxJson::VectorToArray(Track.ReleaseVelocityCmS * 0.01));
			Entry->SetArrayField(TEXT("com_at_release_cm"), SandboxJson::VectorToArray(Track.ReleaseComCm));
			Entry->SetNumberField(TEXT("thrown_met_s"), Track.ThrownMetS);
			Entry->SetStringField(TEXT("thrown_met_bone"), Track.ThrownMetBone.IsNone() ? FString() : Track.ThrownMetBone.ToString());
			Entry->SetNumberField(TEXT("thrown_met_speed_mps"), Track.ThrownMetSpeedCmS < 0.0 ? -1.0 : Track.ThrownMetSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("thrown_impulse_ns"), Track.ThrownImpulseNs);
			Entry->SetNumberField(TEXT("thrown_struck_speed_change_mps"), Track.ThrownStruckChangeCmS < 0.0 ? -1.0 : Track.ThrownStruckChangeCmS * 0.01);
			Entry->SetNumberField(TEXT("world_first_s"), Track.WorldFirstS);
			Entry->SetStringField(TEXT("world_first_what"), Track.WorldFirstWhat);
			Entry->SetNumberField(TEXT("world_first_speed_mps"), Track.WorldFirstSpeedCmS < 0.0 ? -1.0 : Track.WorldFirstSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("world_touches"), Track.WorldTouches);
			Entry->SetNumberField(TEXT("bounce_cm"), Track.BounceCm);
			Entry->SetNumberField(TEXT("floor_path_cm"), Track.WorldFirstS < 0.0 ? -1.0 : Track.FloorPathCm);
			Entry->SetNumberField(TEXT("turned_after_touch_deg"), Track.WorldFirstS < 0.0 ? -1.0 : FMath::RadiansToDegrees(Track.TurnedAfterTouchRad));
			Entry->SetNumberField(TEXT("settle_s"), Track.WorldFirstS < 0.0 ? -1.0 : FMath::Max(0.0, Track.LastMovingS - Track.WorldFirstS));
			Entry->SetBoolField(TEXT("moving_at_end"), Track.WorldFirstS >= 0.0 && Track.LastMovingS >= Track.LastSeenS - KINDA_SMALL_NUMBER);
			// Decision 501 (read only): how far a throw went, level, from its middle at the letting go to its first touch of the world
			// and to where it lies at the end; the bounce back against the way it came in, and the passages through the static world.
			const bool bLet = Track.ReleaseS >= 0.0;
			const FVector EndCom = bBody ? PropBody->GetCOMPosition() : FVector::ZeroVector;
			Entry->SetNumberField(TEXT("first_touch_reach_cm"), bLet && Track.WorldFirstS >= 0.0 ? FVector::Dist2D(Track.ReleaseComCm, Track.WorldFirstComCm) : -1.0);
			Entry->SetNumberField(TEXT("end_reach_cm"), bLet && bBody ? FVector::Dist2D(Track.ReleaseComCm, EndCom) : -1.0);
			Entry->SetArrayField(TEXT("world_first_com_cm"), SandboxJson::VectorToArray(Track.WorldFirstComCm));
			Entry->SetNumberField(TEXT("rebound_mps"), Track.ReboundCmS < 0.0 ? -1.0 : Track.ReboundCmS * 0.01);
			Entry->SetNumberField(TEXT("rebound_cm"), Track.ReboundCm);
			Entry->SetNumberField(TEXT("world_tunnel_frames"), Track.WorldTunnelFrames);
			PropsJson.Add(MakeShared<FJsonValueObject>(Entry));
		}
		Root->SetArrayField(TEXT("props"), PropsJson);
	}

	if (Spec.bSimulate)
	{
		// Energy of the bodies: kinetic (translation and rotation) and gravitational, above the floor.
		const TSharedRef<FJsonObject> EnergyJson = MakeShared<FJsonObject>();
		EnergyJson->SetNumberField(TEXT("peak_kinetic_j"), PeakKineticJ);
		EnergyJson->SetNumberField(TEXT("final_kinetic_j"), FinalKineticJ);
		EnergyJson->SetNumberField(TEXT("final_potential_j"), FinalPotentialJ);
		EnergyJson->SetNumberField(TEXT("max_gain_j"), MaxEnergyGainJ);
		EnergyJson->SetField(TEXT("max_gain_t"), MaxEnergyGainFrame >= 0 ? Number((MaxEnergyGainFrame + 1) * FixedDt) : Null());
		Root->SetObjectField(TEXT("energy"), EnergyJson);

		// Penetration of the body into the world and into itself, by scene queries after every frame.
		const auto NameOrEmpty = [](FName Name) { return Name.IsNone() ? FString() : Name.ToString(); };
		const TSharedRef<FJsonObject> PenetrationJson = MakeShared<FJsonObject>();
		PenetrationJson->SetNumberField(TEXT("max_world_cm"), MaxWorldPenetrationCm);
		PenetrationJson->SetStringField(TEXT("world_bone"), NameOrEmpty(WorldPenetrationBone));
		PenetrationJson->SetStringField(TEXT("world_into"), NameOrEmpty(WorldPenetrationInto));
		PenetrationJson->SetField(TEXT("world_t"), WorldPenetrationFrame >= 0 ? Number((WorldPenetrationFrame + 1) * FixedDt) : Null());
		PenetrationJson->SetNumberField(TEXT("max_self_cm"), MaxSelfPenetrationCm);
		PenetrationJson->SetStringField(TEXT("self_bone_a"), NameOrEmpty(SelfPenetrationBoneA));
		PenetrationJson->SetStringField(TEXT("self_bone_b"), NameOrEmpty(SelfPenetrationBoneB));
		PenetrationJson->SetField(TEXT("self_t"), SelfPenetrationFrame >= 0 ? Number((SelfPenetrationFrame + 1) * FixedDt) : Null());
		PenetrationJson->SetNumberField(TEXT("spawn_world_cm"), SpawnWorldPenetrationCm);
		PenetrationJson->SetNumberField(TEXT("spawn_self_cm"), SpawnSelfPenetrationCm);
		PenetrationJson->SetNumberField(TEXT("unmeasured_shapes"), UnmeasuredShapes);
		// Pairs of bodies the physics asset lets collide. With 0 the body passes through itself, and max_self_cm reads 0 whatever happens.
		PenetrationJson->SetNumberField(TEXT("self_collision_pairs"), SelfCollisionPairs);
		Root->SetObjectField(TEXT("penetration"), PenetrationJson);
	}

	if (SortedStepMs.Num() > 0)
	{
		// Wall-clock time of the solver per frame (all substeps together), headless or rendered.
		const TSharedRef<FJsonObject> Physics = Summarise(MoveTemp(SortedStepMs));
		Physics->SetNumberField(TEXT("frames"), PhysicsStepMs.Num());
		Physics->SetNumberField(TEXT("solver_steps_per_frame"), static_cast<double>(SolverStepsTotal) / PhysicsStepMs.Num());
		Root->SetObjectField(TEXT("physics_step_ms"), Physics);
	}

	WriteGameTimes(*Root);

	const TSharedRef<FJsonObject> Hashes = MakeShared<FJsonObject>();
	Hashes->SetStringField(TEXT("bodies"), FString::Printf(TEXT("%08x"), BodyHash));
	Hashes->SetStringField(TEXT("bones"), FString::Printf(TEXT("%08x"), BoneHash));
	Root->SetObjectField(TEXT("hashes"), Hashes);

	// Bounds on any figure of the result, now that it is all there.
	for (const FScenarioExpect::FMeasure& Measure : Spec.Expect.Measures)
	{
		const TSharedPtr<FJsonValue> Value = AtPath(Root, Measure.Path);
		const EJson Kind = Value.IsValid() ? Value->Type : EJson::None;
		bool bMeasured = Kind != EJson::None;
		TSharedPtr<FJsonValue> Limit;
		if (Measure.bNull)
		{
			bMeasured = Kind == EJson::Null;
			Limit = Null();
		}
		else if (Measure.Equals.IsSet())
		{
			bMeasured = Kind == EJson::Boolean && Value->AsBool() == Measure.Equals.GetValue();
			Limit = Boolean(Measure.Equals.GetValue());
		}
		else if (Measure.EqualsText.IsSet())
		{
			bMeasured = Kind == EJson::String && Value->AsString() == Measure.EqualsText.GetValue();
			Limit = Text(Measure.EqualsText.GetValue());
		}
		else
		{
			const TSharedRef<FJsonObject> Bounds = MakeShared<FJsonObject>();
			bMeasured = Kind == EJson::Number;
			if (Measure.Min.IsSet())
			{
				bMeasured = bMeasured && Value->AsNumber() >= Measure.Min.GetValue();
				Bounds->SetNumberField(TEXT("min"), Measure.Min.GetValue());
			}
			if (Measure.Max.IsSet())
			{
				bMeasured = bMeasured && Value->AsNumber() <= Measure.Max.GetValue();
				Bounds->SetNumberField(TEXT("max"), Measure.Max.GetValue());
			}
			Limit = MakeShared<FJsonValueObject>(Bounds);
		}
		AddCheck(Measure.Path, bMeasured, Value.IsValid() ? Value : Null(), Limit);
	}
	Root->SetBoolField(TEXT("pass"), bPass);
	Root->SetArrayField(TEXT("checks"), Checks);

	if (FrameWallMs.Num() > 0)
	{
		// Frame times of a rendered run. In a headset the frame interval is paced by the compositor,
		// so gpu_ms is the figure to hold against the frame budget.
		const TSharedRef<FJsonObject> Performance = MakeShared<FJsonObject>();
		Performance->SetNumberField(TEXT("frames"), FrameWallMs.Num());
		Performance->SetObjectField(TEXT("frame_interval_ms"), Summarise(FrameWallMs));
		Performance->SetObjectField(TEXT("gpu_ms"), Summarise(FrameGpuMs));
		Performance->SetObjectField(TEXT("game_thread_ms"), Summarise(FrameGameMs));
		Performance->SetObjectField(TEXT("render_thread_ms"), Summarise(FrameRenderMs));
		Performance->SetObjectField(TEXT("size_fraction"), Summarise(FrameSizeFraction));
		Root->SetObjectField(TEXT("performance"), Performance);
	}

	const TSharedRef<FJsonObject> Renderer = MakeShared<FJsonObject>();
	for (const TCHAR* Name : RendererCVars)
	{
		if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Renderer->SetStringField(Name, Variable->GetString());
		}
	}
	Root->SetObjectField(TEXT("renderer"), Renderer);

	// The face's probe, only in a run that asked for one, and the asks for named expressions, only in a run that made any.
	const USandboxFaceRigComponent* PosedFace = Ragdoll ? Ragdoll->FindComponentByClass<USandboxFaceRigComponent>() : nullptr;
	const bool bFaceBlinks = PosedFace && PosedFace->GetLife().GetTuning().Blink > 0.0;
	const bool bFaceEyes = PosedFace && PosedFace->GetLife().HasEyes();
	const bool bFacePupils = PosedFace && PosedFace->HasPupils();
	const bool bFaceReacts = PosedFace && PosedFace->GetReact().IsOn();
	if (FaceProbe.IsValid() || (PosedFace && !PosedFace->GetAsks().IsEmpty()) || bFaceBlinks || bFaceEyes || bFacePupils || bFaceReacts)
	{
		const TSharedRef<FJsonObject> FaceJson = MakeShared<FJsonObject>();
		if (bFaceReacts)
		{
			// F12: what the face answered the body with, in order.
			TArray<TSharedPtr<FJsonValue>> ReactionsJson;
			for (const USandboxFaceRigComponent::FReaction& Reaction : PosedFace->GetReactions())
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("t"), Reaction.TimeS);
				One->SetStringField(TEXT("name"), Reaction.Name);
				One->SetStringField(TEXT("layer"), Reaction.Layer);
				One->SetNumberField(TEXT("share"), Reaction.Share);
				One->SetStringField(TEXT("why"), Reaction.Why);
				One->SetBoolField(TEXT("taken"), Reaction.bTaken);
				ReactionsJson.Add(MakeShared<FJsonValueObject>(One));
			}
			FaceJson->SetArrayField(TEXT("reactions"), ReactionsJson);
		}
		if (PosedFace && PosedFace->HasFlush())
		{
			// F14: the most the skin was flushed, and its flush at the end; only with face.flush.
			FaceJson->SetNumberField(TEXT("flush_max"), PosedFace->GetFlushMax());
			FaceJson->SetNumberField(TEXT("flush_at_end"), PosedFace->GetFlush());
		}
		if (bFacePupils)
		{
			// Decision 418: how far each pupil points below its joint's look, as measured on the face mesh: left, right.
			TArray<TSharedPtr<FJsonValue>> Pupils;
			Pupils.Add(MakeShared<FJsonValueNumber>(PosedFace->GetPupilDownDeg(0)));
			Pupils.Add(MakeShared<FJsonValueNumber>(PosedFace->GetPupilDownDeg(1)));
			FaceJson->SetArrayField(TEXT("pupil_down_deg"), Pupils);
		}
		if (bFaceEyes)
		{
			// F11, step 2: what the eyes looked at, and their small moves.
			const USandboxFaceRigComponent::FGazeTally& Eyes = PosedFace->GetGaze();
			const TSharedRef<FJsonObject> EyesJson = MakeShared<FJsonObject>();
			EyesJson->SetNumberField(TEXT("frames"), Eyes.Frames);
			EyesJson->SetNumberField(TEXT("at_bound_frames"), Eyes.AtBoundFrames);
			const int32 Within = Eyes.Frames - Eyes.AtBoundFrames;
			EyesJson->SetNumberField(TEXT("error_mean_deg"), Within > 0 ? Eyes.ErrorSumDeg / Within : 0.0);
			EyesJson->SetNumberField(TEXT("error_max_deg"), Eyes.ErrorMaxDeg);
			EyesJson->SetNumberField(TEXT("darts"), PosedFace->GetLife().GetDarts());
			EyesJson->SetStringField(TEXT("on_at_end"), Eyes.On.IsNone() ? TEXT("nothing") : Eyes.On.ToString());
			FaceJson->SetObjectField(TEXT("eyes"), EyesJson);
		}
		if (bFaceBlinks)
		{
			// F11: the face's own blinks, by the seed its pauses were drawn with.
			TArray<TSharedPtr<FJsonValue>> StartsJson;
			for (const double StartS : PosedFace->GetLife().GetBlinkStarts())
			{
				StartsJson.Add(MakeShared<FJsonValueNumber>(StartS));
			}
			FaceJson->SetNumberField(TEXT("blinks"), StartsJson.Num());
			FaceJson->SetNumberField(TEXT("blink_seed"), PosedFace->GetLife().GetSeed());
			FaceJson->SetArrayField(TEXT("blink_starts_s"), StartsJson);
		}
		if (FaceProbe.IsValid())
		{
			FaceJson->SetNumberField(TEXT("probe_moments"), FaceProbe->NumMoments());
			FaceJson->SetNumberField(TEXT("probe_vertices"), FaceProbe->NumVertices());
			FaceJson->SetNumberField(TEXT("morph_targets"), FaceProbe->NumMorphTargets());
		}
		if (PosedFace && !PosedFace->GetAsks().IsEmpty())
		{
			TArray<TSharedPtr<FJsonValue>> AsksJson;
			for (const USandboxFaceRigComponent::FAsk& Ask : PosedFace->GetAsks())
			{
				const TSharedRef<FJsonObject> One = MakeShared<FJsonObject>();
				One->SetNumberField(TEXT("t"), Ask.TimeS);
				One->SetStringField(TEXT("name"), Ask.Name);
				One->SetStringField(TEXT("layer"), Ask.Layer);
				One->SetNumberField(TEXT("blend_s"), Ask.BlendS);
				One->SetBoolField(TEXT("taken"), Ask.bTaken);
				if (!Ask.bTaken)
				{
					One->SetStringField(TEXT("reason"), Ask.Reason);
				}
				AsksJson.Add(MakeShared<FJsonValueObject>(One));
			}
			FaceJson->SetArrayField(TEXT("asks"), AsksJson);
			// Each layer's expression at the end, and the rig's raw controls that are not 0 then.
			const TSharedRef<FJsonObject> LayersJson = MakeShared<FJsonObject>();
			TArray<TPair<FString, FString>> Asked;
			PosedFace->GetLayers().GetAsked(Asked);
			for (const TPair<FString, FString>& Layer : Asked)
			{
				LayersJson->SetStringField(Layer.Key, Layer.Value);
			}
			FaceJson->SetObjectField(TEXT("layers"), LayersJson);
			const TSharedRef<FJsonObject> ControlsJson = MakeShared<FJsonObject>();
			TMap<FString, float> Controls;
			PosedFace->ReadControls(Controls);
			Controls.KeySort([](const FString& A, const FString& B) { return A < B; });
			for (const TPair<FString, float>& Control : Controls)
			{
				ControlsJson->SetNumberField(Control.Key, Control.Value);
			}
			FaceJson->SetObjectField(TEXT("controls_at_end"), ControlsJson);
		}
		Root->SetObjectField(TEXT("face"), FaceJson);
	}

	const TSharedRef<FJsonObject> Xr = MakeShared<FJsonObject>();
	Xr->SetBoolField(TEXT("stereo"), FScenarioStage::IsStereo());
	if (GEngine && GEngine->XRSystem.IsValid())
	{
		Xr->SetStringField(TEXT("system"), GEngine->XRSystem->GetSystemName().ToString());
		Xr->SetStringField(TEXT("version"), GEngine->XRSystem->GetVersionString());
		if (IHeadMountedDisplay* Hmd = GEngine->XRSystem->GetHMDDevice())
		{
			const FIntPoint Size = Hmd->GetIdealRenderTargetSize();
			Xr->SetNumberField(TEXT("render_target_width"), Size.X);
			Xr->SetNumberField(TEXT("render_target_height"), Size.Y);
			// Whether the runtime gave a mesh of what the lenses hide, at the run's end: the plugin asks again when the
			// runtime says the mask changed, and logs only a failure.
			Xr->SetBoolField(TEXT("hidden_area_mesh"), Hmd->HasHiddenAreaMesh());
		}
	}
	Root->SetObjectField(TEXT("xr"), Xr);

	const TSharedRef<FJsonObject> Trace = MakeShared<FJsonObject>();
	Trace->SetStringField(TEXT("scenario"), Spec.Name);
	Trace->SetBoolField(TEXT("rendered"), FApp::CanEverRender());
	Trace->SetArrayField(TEXT("checkpoints"), Checkpoints);

	FString Error;
	bool bSaved =
		(!bWriteTrace || SandboxJson::SaveObject(FPaths::Combine(OutDir, TEXT("trace.json")), Trace, Error, /*bPretty*/ false)) &&
		SandboxJson::SaveObject(FPaths::Combine(OutDir, TEXT("metrics.json")), Root, Error) &&
		(!FaceProbe.IsValid() || FaceProbe->Write(OutDir, Error));
	const FString SeriesFile = FPaths::Combine(OutDir, TEXT("series.csv"));
	if (bSaved && !Series.IsEmpty() && !FFileHelper::SaveStringToFile(Series, *SeriesFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Error = FString::Printf(TEXT("Cannot write '%s'"), *SeriesFile);
		bSaved = false;
	}
	const FString HandSeriesFile = FPaths::Combine(OutDir, TEXT("hands.csv"));
	if (bSaved && !HandSeries.IsEmpty() && !FFileHelper::SaveStringToFile(HandSeries, *HandSeriesFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Error = FString::Printf(TEXT("Cannot write '%s'"), *HandSeriesFile);
		bSaved = false;
	}
	if (!bSaved)
	{
		UE_LOG(LogSandbox, Error, TEXT("Scenario: %s"), *Error);
		RequestExit(2);
		return;
	}

	UE_LOG(LogSandbox, Display, TEXT("Scenario '%s': %s. %.2f s simulated in %.2f s. Metrics: %s"),
		*Spec.Name, bPass ? TEXT("PASS") : TEXT("FAIL"), SimTimeS, WallTimeS, *FPaths::Combine(OutDir, TEXT("metrics.json")));

	ExitCode = bPass ? 0 : 1;
	if (!ShotPath.IsEmpty() && FApp::CanEverRender())
	{
		// Frame the body wherever it ended up, unless the scenario fixed the camera.
		if (Camera && Mesh && Mesh->Bodies.Num() > 0 && !Spec.bHasCamera && !FScenarioStage::IsStereo())
		{
			const FVector Center = Mesh->Bounds.Origin;
			const FVector CameraLocation = Center + FVector(-260.0, 180.0, 140.0);
			Camera->SetActorLocationAndRotation(CameraLocation, (Center - CameraLocation).Rotation());
		}
		// The shot is requested a few frames later (see Tick): moving the camera and capturing in the
		// same frame smears the image with motion blur and unconverged temporal anti-aliasing.
		FinishCountdown = CameraSettleFrames + ScreenshotFrames;
		Phase = EPhase::Finishing;
	}
	else
	{
		RequestExit(ExitCode);
	}
}

void UScenarioRunnerSubsystem::FailAndExit(const FString& Message)
{
	UE_LOG(LogSandbox, Error, TEXT("Scenario cannot run: %s"), *Message);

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
