// The end of a run: its checks and its result, but for the controller's part (ScenarioRunnerControl.cpp).

#include "ScenarioRunnerSubsystem.h"
#include "ScenarioRunnerShared.h"

#include "ScenarioTrackers.h"

#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "IHeadMountedDisplay.h"
#include "IXRTrackingSystem.h"
#include "Misc/App.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxFaceProbe.h"
#include "SandboxJson.h"
#include "SandboxRagdollActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxTargetRecording.h"
#include "SandboxTiming.h"
#include "ScenarioStage.h"

using namespace ScenarioRunnerLocal;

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
	// AQ-17: a replay that ends on a frame of two steps leaves the engine's step as the run's, for the next run of the process.
	RestoreFrameStep();
	// The hands were given their last targets after the body was last told what they hold: a grip that closed
	// or opened in the run's last frame is told now, so that the body's account and the hands' agree.
	FScenarioStage::TellBodyOfHolds(EffectorRig, Ragdoll);
	const double WallTimeS = FPlatformTime::Seconds() - WallStartS;
	const double SimTimeS = TotalFrames * FixedDt;
	const USkeletalMeshComponent* Mesh = Ragdoll ? Ragdoll->GetBodyMesh() : nullptr;
	const UPhysicsSettings* PhysicsSettings = UPhysicsSettings::Get();

	const bool bAtRestAtEnd = LastActiveFrame < TotalFrames - 1;
	const double TimeToRestS = (LastActiveFrame + 1) * FixedDt;

	// What the checks and the metrics share, worked out once (AQ-5), then each part of the result.
	FFinishState S;
	S.WallTimeS = WallTimeS;
	S.SimTimeS = SimTimeS;
	S.Mesh = Mesh;
	S.PhysicsSettings = PhysicsSettings;
	S.bAtRestAtEnd = bAtRestAtEnd;
	S.TimeToRestS = TimeToRestS;
	AddChecks(S);
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	WriteRunJson(S, Root);
	WriteMetricsJson(S, Root);
	WriteControlJson(S, Root);
	WriteEffectorsJson(S, Root);
	WritePropsJson(Root);

	// (Moved into the physics step's summary below.)
	TArray<float>& SortedStepMs = S.SortedStepMs;
	TArray<TSharedPtr<FJsonValue>>& Checks = S.Checks;
	bool& bPass = S.bPass;
	const auto AddCheck = [&Checks, &bPass](const FString& Name, bool bCheckPass, const TSharedPtr<FJsonValue>& Value, const TSharedPtr<FJsonValue>& Limit)
	{
		Checks.Add(MakeShared<FJsonValueObject>(MakeCheck(Name, bCheckPass, Value, Limit)));
		bPass &= bCheckPass;
	};
	const auto Text = [](const FString& Value) -> TSharedPtr<FJsonValue> { return MakeShared<FJsonValueString>(Value); };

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
			// An old key's bound is written as its own check wrote it: the number alone (AQ-5).
			Limit = Measure.bScalarLimit ? Number(Measure.Min.IsSet() ? Measure.Min.GetValue() : Measure.Max.GetValue()) : MakeShared<FJsonValueObject>(Bounds);
		}
		AddCheck(Measure.CheckName.IsEmpty() ? Measure.Path : Measure.CheckName, bMeasured, Value.IsValid() ? Value : Null(), Limit);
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

	WriteFaceJson(Root);

	WriteXrJson(Root);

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
	const FString LagProbeFile = FPaths::Combine(OutDir, TEXT("lag_probe.csv"));
	if (bSaved && !LagProbe.IsEmpty() && !FFileHelper::SaveStringToFile(LagProbe, *LagProbeFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Error = FString::Printf(TEXT("Cannot write '%s'"), *LagProbeFile);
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

void UScenarioRunnerSubsystem::WriteFaceJson(const TSharedRef<FJsonObject>& Root)
{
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
}

void UScenarioRunnerSubsystem::WriteXrJson(const TSharedRef<FJsonObject>& Root)
{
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
}

void UScenarioRunnerSubsystem::AddChecks(FFinishState& S)
{
	const auto& Mesh = S.Mesh;
	const auto& bAtRestAtEnd = S.bAtRestAtEnd;
	const auto& TimeToRestS = S.TimeToRestS;
	// Checks. The first five always apply (two more for a body under active control); the rest come from the scenario's "expect" block.
	TArray<TSharedPtr<FJsonValue>>& Checks = S.Checks;
	bool& bPass = S.bPass;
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
	if (Spec.Expect.MaxPhysicsStepMeanMs.IsSet())
	{
		const double Limit = Spec.Expect.MaxPhysicsStepMeanMs.GetValue();
		const bool bMeasured = SortedStepMs.Num() > 0;
		AddCheck(TEXT("max_physics_step_mean_ms"), bMeasured && PhysicsStepMeanMs <= Limit, bMeasured ? Number(PhysicsStepMeanMs) : Null(), Number(Limit));
	}

	const bool bFell = FallFrame >= 0;
	const double FallTimeS = (FallFrame + 1) * FixedDt;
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
			const FEffectorTrack& Track = Trackers->Hands.Track(Index);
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
	if (Spec.Expect.MinEffectorImpactSpeedMps.IsSet())
	{
		const double Limit = Spec.Expect.MinEffectorImpactSpeedMps.GetValue();
		AddCheck(TEXT("min_effector_impact_speed_mps"), bAnyImpact && SlowestImpactMps >= Limit, bAnyImpact ? Number(SlowestImpactMps) : Null(), Number(Limit));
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
		for (const FPropTrack& Track : Trackers->Props.Get())
		{
			LeastCm = FMath::Min(LeastCm, Track.TravelCm);
			MostCm = FMath::Max(MostCm, Track.TravelCm);
			FastestCmS = FMath::Max(FastestCmS, Track.MaxSpeedCmS);
		}
		const bool bAny = Trackers->Props.Get().Num() > 0;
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
	const bool bWentDown = FallingStartFrame >= 0;
	const bool bRestAfterFall = bWentDown && LastUnrestFrame < TotalFrames - 1;
	const double RestAfterFallS = (LastUnrestFrame + 1 - FallingStartFrame) * FixedDt;
	if (Spec.Expect.MaxRestAfterFallS.IsSet())
	{
		const double Limit = Spec.Expect.MaxRestAfterFallS.GetValue();
		AddCheck(TEXT("max_rest_after_fall_s"), bRestAfterFall && RestAfterFallS <= Limit + DtToleranceS, bRestAfterFall ? Number(RestAfterFallS) : Null(), Number(Limit));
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
		const bool bSampled = Trackers->Assist.Sampled();
		const double Mean = Trackers->Assist.ForceShareMean();
		AddCheck(TEXT("max_assist_force_share_mean"), Controller && bSampled && Mean <= Limit, Controller && bSampled ? Number(Mean) : Null(), Number(Limit));
	}
	if (Spec.Expect.MinPelvisAnchorShiftCm.IsSet())
	{
		const double Limit = Spec.Expect.MinPelvisAnchorShiftCm.GetValue();
		const double Shift = PelvisAnchorShiftCm();
		AddCheck(TEXT("min_pelvis_anchor_shift_cm"), Controller && Shift >= Limit, Controller ? Number(Shift) : Null(), Number(Limit));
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
		const bool bFeet = Trackers->Feet.TravelCm(Controller, Mesh, FeetTravel) && Controller && Controller->GetFeetOffsetsCm(FeetNow, FeetStance);
		if (Spec.Expect.MaxFeetForeAftCm.IsSet())
		{
			const double Limit = Spec.Expect.MaxFeetForeAftCm.GetValue();
			const double Error = FMath::Abs(FeetNow.Y - FeetStance.Y);
			AddCheck(TEXT("max_feet_fore_aft_cm"), bFeet && Error <= Limit, bFeet ? Number(Error) : Null(), Number(Limit));
		}
		if (Spec.Expect.MaxSupportKneeDeg.IsSet())
		{
			const double Limit = Spec.Expect.MaxSupportKneeDeg.GetValue();
			AddCheck(TEXT("max_support_knee_deg"), Controller && Trackers->Feet.StanceSeen() && Trackers->Feet.SupportKneeMaxDeg() <= Limit, Controller && Trackers->Feet.StanceSeen() ? Number(Trackers->Feet.SupportKneeMaxDeg()) : Null(), Number(Limit));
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

	// What the parts of the result after the checks share.
	S.Controller = Controller;
	S.bHaveHead = bHaveHead;
	S.SortedStepMs = SortedStepMs;
	S.bFell = bFell;
	S.FallTimeS = FallTimeS;
	S.EffectorImpulseNs = EffectorImpulseNs;
	S.EffectorForceN = EffectorForceN;
	S.EffectorPenetrationCm = EffectorPenetrationCm;
	S.EffectorTunnelFrames = EffectorTunnelFrames;
	S.bHaveMargins = bHaveMargins;
	S.bWentDown = bWentDown;
	S.bRestAfterFall = bRestAfterFall;
	S.RestAfterFallS = RestAfterFallS;
	S.StateSequence = StateSequence;
	S.EndState = EndState;
}

void UScenarioRunnerSubsystem::WriteRunJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root)
{
	const auto& WallTimeS = S.WallTimeS;
	const auto& SimTimeS = S.SimTimeS;
	const auto& Mesh = S.Mesh;
	const auto& PhysicsSettings = S.PhysicsSettings;
	const auto& bPass = S.bPass;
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
}

void UScenarioRunnerSubsystem::WriteMetricsJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root)
{
	const auto& bAtRestAtEnd = S.bAtRestAtEnd;
	const auto& TimeToRestS = S.TimeToRestS;
	const auto& bHaveHead = S.bHaveHead;
	const auto& bFell = S.bFell;
	const auto& FallTimeS = S.FallTimeS;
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
}

void UScenarioRunnerSubsystem::WriteEffectorsJson(const FFinishState& S, const TSharedRef<FJsonObject>& Root)
{
	const auto& EffectorImpulseNs = S.EffectorImpulseNs;
	const auto& EffectorForceN = S.EffectorForceN;
	const auto& EffectorPenetrationCm = S.EffectorPenetrationCm;
	const auto& EffectorTunnelFrames = S.EffectorTunnelFrames;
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
		const int32 FirstTunnelFrame = Trackers->Hands.FirstTunnelFrame();
		const FName FirstTunnelled = Trackers->Hands.FirstTunnelled();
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
			if (const FGrabLead* Seen = Trackers->Hands.Lead(Index); Seen && (Seen->bActive || Seen->bDone))
			{
				const FGrabLead& Lead = *Seen;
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
			const int32 FirstFrame = Trackers->Hands.FirstContactFrame(Index);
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
			const FEffectorTrack& Track = Trackers->Hands.Track(Index);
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
}

void UScenarioRunnerSubsystem::WritePropsJson(const TSharedRef<FJsonObject>& Root)
{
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
			Entry->SetArrayField(TEXT("start_location_cm"), SandboxJson::VectorToArray(Trackers->Props.Get()[Index].Start));
			Entry->SetArrayField(TEXT("final_location_cm"), SandboxJson::VectorToArray(bBody ? PropBody->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector));
			// How far its own up axis has turned from the world's: 0 upright, 90 on its side.
			Entry->SetNumberField(TEXT("final_tilt_deg"), bBody ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(PropBody->GetUnrealWorldTransform().GetUnitAxis(EAxis::Z).Z, -1.0, 1.0))) : 0.0);
			Entry->SetNumberField(TEXT("travel_cm"), Trackers->Props.Get()[Index].TravelCm);
			Entry->SetNumberField(TEXT("max_speed_mps"), Trackers->Props.Get()[Index].MaxSpeedCmS * 0.01);
			// At the last letting go (M4's throw: "the thrown object leaves with the hand's speed"); -1 if no hand let it go.
			Entry->SetNumberField(TEXT("release_s"), Trackers->Props.Get()[Index].ReleaseS);
			Entry->SetNumberField(TEXT("speed_at_release_mps"), Trackers->Props.Get()[Index].ReleaseSpeedCmS < 0.0 ? -1.0 : Trackers->Props.Get()[Index].ReleaseSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("hand_speed_at_release_mps"), Trackers->Props.Get()[Index].ReleaseHandSpeedCmS < 0.0 ? -1.0 : Trackers->Props.Get()[Index].ReleaseHandSpeedCmS * 0.01);
			// A held thing's blow (decision 474): when it first met the body, which body, its speed there against that body's, and the
			// largest change of that body's speed in the 0.15 s after; -1 and "" if a held thing never met the body.
			Entry->SetNumberField(TEXT("met_s"), Trackers->Props.Get()[Index].MetS);
			Entry->SetStringField(TEXT("met_bone"), Trackers->Props.Get()[Index].MetBone.IsNone() ? FString() : Trackers->Props.Get()[Index].MetBone.ToString());
			Entry->SetNumberField(TEXT("met_speed_mps"), Trackers->Props.Get()[Index].MetSpeedCmS < 0.0 ? -1.0 : Trackers->Props.Get()[Index].MetSpeedCmS * 0.01);
			Entry->SetNumberField(TEXT("struck_speed_change_mps"), Trackers->Props.Get()[Index].StruckChangeCmS < 0.0 ? -1.0 : Trackers->Props.Get()[Index].StruckChangeCmS * 0.01);
			// A throw (item 4 of the owner's list of 8 December): its turning speed as it was let go; the first contact with the
			// character after the last letting go, the speed of the thing's point there against the struck body's, the impulse the
			// body took from it and the largest change of that body's speed in the 0.15 s after; the first thing else it struck (the
			// floor, the furniture, another thing), with its speed the frame before, and how many touches of such things it made.
			const FPropTrack& Track = Trackers->Props.Get()[Index];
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
}
