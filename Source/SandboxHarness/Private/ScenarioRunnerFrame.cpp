// The runner's frame: what it samples of the world after every frame, and the props, the viewer and the effectors it moves.

#include "ScenarioRunnerSubsystem.h"
#include "ScenarioRunnerShared.h"

#include "ScenarioTrackers.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "SandboxBodyController.h"
#include "SandboxBodyProbe.h"
#include "SandboxEffectorComponent.h"
#include "SandboxEffectorRig.h"
#include "SandboxRagdollActor.h"
#include "PhysicsEngine/BodySetup.h"
#include "SandboxScriptedTargetSource.h"
#include "SandboxTargetRecording.h"
#include "SandboxTiming.h"
#include "ScenarioStage.h"

using namespace ScenarioRunnerLocal;

void UScenarioRunnerSubsystem::SampleFrame(float DeltaTime)
{
	SANDBOX_TIMED_SCOPE(RunnerSample, RunnerSample);
	if (FMath::Abs(static_cast<double>(DeltaTime) - ComingSteps * FixedDt) > DtToleranceS)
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

	// What the trackers are shown of this frame (AQ-5; read only).
	FScenarioFrame Frame;
	Frame.FrameIndex = FrameIndex;
	Frame.FixedDt = FixedDt;
	Frame.Mesh = Mesh;
	Frame.Controller = Ragdoll ? Ragdoll->GetController() : nullptr;
	Frame.Bodies = &Bodies;
	Frame.World = GetWorld();

	// C49: the first second of each get-up (read only; AQ-5's tracker).
	Trackers->GetUpStarts.OnFrame(Frame);

	// C47: how far each struck body has gone 0.2 s after its blow began (read only; AQ-5's tracker).
	Trackers->Blows.OnFrame(Frame);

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
			// What the runner measures of the hand from outside (read only; AQ-5's tracker).
			Trackers->Hands.OnHand(Index, *Effectors[Index], Frame, EffectorRig.Get(), Ragdoll.Get());
		}
		Trackers->Hands.EndFrame(Bodies);
	}
	// R10, step 1: the viewer is told whether or not the body perceives (only what a behaviour's switch asks reads it); the hands too
	// (step 8's rest: give_hand reaches for an open one; nothing else reads them without perception); the feet and the things only to a
	// body that perceives, as before.
	FSandboxSeen Viewer;
	// Where the viewer was at the start of the step just made: a path written from a body is put there by ApplyDueEvents, after this, in
	// the frame its event falls due, so a frame later is the first time it can be told where it is (the independent reading's find: one
	// frame of a path not yet put at its body).
	const bool bViewer = TellViewer(FrameIndex * FixedDt, Viewer);
	// What the hands hold of the body, then what moves near it, as a session tells it (without perception the rig gives the player's
	// capsule, a viewer, if it has one, and the hands).
	FScenarioStage::FeedBody(EffectorRig.Get(), Ragdoll, Spec.bPerception, Props, bViewer ? &Viewer : nullptr);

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
		// What the thing did (read only; AQ-5's tracker).
		Trackers->Props.OnProp(Index, Prop, Box, *PropBody, Transform, Frame, EffectorRig.Get());
	}
	Trackers->Props.EndFrame(Bodies);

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
		// The assist's load after the settle time, while the body staggers and while it gets up (read only; AQ-5's tracker).
		Trackers->Assist.OnFrame(*Controller, bSettled);

		// R3, step 1: the first fall's sense against what happens (read only; AQ-5's tracker).
		Trackers->FallSense.OnFrame(*Controller, FixedDt);
		// The same forces body by body and by direction, by state (decision 15). Body by body only while getting up, where the
		// budget is not 0.
		// While a clip leads the body (R4) its frames are the lead's, "led", whatever the state: the lead's budget is not 0, as the get-up's.
		if (bSettled)
		{
			const bool bClipLed = Controller->IsLedByClip();
			AuthorityTally.AddFrame(bClipLed ? FString(TEXT("led")) : FString(FSandboxBodyTuning::StateName(Controller->GetState())),
				Controller->GetAuthority().Entries, Controller->GetWeightN(), FixedDt, bClipLed || Controller->GetState() == ESandboxBodyState::GetUp);
		}

		// The target pose: how far the muscles' targets are from the reference pose, and how well they hold it.
		Controller->GetControlView(View);
		// AQ-20: the lag probe's joints, as this frame's step was asked to turn them and as they turned (read only). A frame's events
		// are applied after this sample; events_before counts those applied in the frames before.
		const double ProbeS = (FrameIndex + 1) * FixedDt;
		if (Spec.LagProbeJoints.Num() > 0 && ProbeS >= Spec.LagProbeFromS - DtToleranceS && ProbeS <= Spec.LagProbeToS + DtToleranceS)
		{
			if (LagProbe.IsEmpty())
			{
				LagProbe = TEXT("frame,t_s,events_before");
				for (const FString& Joint : Spec.LagProbeJoints)
				{
					LagProbe += FString::Printf(TEXT(",%s_target_step_deg,%s_turn_step_deg,%s_target_offset_deg,%s_error_deg"), *Joint, *Joint, *Joint, *Joint);
				}
				LagProbe += TEXT("\n");
			}
			LagProbe += FString::Printf(TEXT("%d,%.5f,%d"), FrameIndex, ProbeS, EventsApplied);
			for (const FString& Joint : Spec.LagProbeJoints)
			{
				const FName Bone(*Joint);
				const FSandboxMuscleView* Muscle = View.Muscles.FindByPredicate([&Bone](const FSandboxMuscleView& Each) { return Each.ChildBone == Bone; });
				const FBodyInstance* Parent = Muscle ? Mesh->GetBodyInstance(Muscle->ParentBone) : nullptr;
				const FBodyInstance* Child = Muscle ? Mesh->GetBodyInstance(Bone) : nullptr;
				if (!Muscle || !Parent || !Child)
				{
					LagProbe += TEXT(",,,,");
					continue;
				}
				const FQuat Turn = (Parent->GetUnrealWorldTransform().GetRotation().Inverse() * Child->GetUnrealWorldTransform().GetRotation()).GetNormalized();
				const TPair<FQuat, FQuat>* Before = LagProbeBefore.Find(Bone);
				const double TargetStepDeg = Before ? FMath::RadiansToDegrees(Muscle->TargetRelative.AngularDistance(Before->Key)) : 0.0;
				const double TurnStepDeg = Before ? FMath::RadiansToDegrees(Turn.AngularDistance(Before->Value)) : 0.0;
				LagProbe += FString::Printf(TEXT(",%.5f,%.5f,%.4f,%.4f"), TargetStepDeg, TurnStepDeg, FMath::RadiansToDegrees(Muscle->TargetOffsetRad),
					FMath::RadiansToDegrees(Muscle->ErrorRad));
				LagProbeBefore.Add(Bone, TPair<FQuat, FQuat>(Muscle->TargetRelative, Turn));
			}
			LagProbe += TEXT("\n");
		}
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
				Entry->SetNumberField(TEXT("t"), (FrameIndex + ExtraSteps) * FixedDt);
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
			// The run's time, in whole steps (a replay's frames of two steps, AQ-17, count two).
			Change->SetNumberField(TEXT("t"), (FrameIndex + ExtraSteps) * FixedDt);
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
			Trackers->Feet.OnFeet(*Controller, Balance, *Mesh, (FrameIndex + 1) * FixedDt);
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
		// Each row formatted into the series in place, a field at a time, with no string of its own (AQ-7); an optional field is empty
		// when it is not there.
		const auto Optional = [this](bool bHave, double Value, int32 Digits)
		{
			Series += TEXT(',');
			if (bHave)
			{
				Series.Appendf(TEXT("%.*f"), Digits, Value);
			}
		};
		// decision_margin_cm is the margin the controller decides on (the whole sole of every foot the floor touches),
		// beside the two measured on the part of the soles that touches: a body can be inside the one and outside the
		// other, and what it then does is read off these three.
		// (The last five, L5's step 1: what the fall is decided on, the pelvis's tilt and its drop while the body is upright, and the
		// centre of mass over its support: its height, its speed over the floor and its speed downward.)
		Series.Appendf(TEXT("%.4f,%s"), (FrameIndex + 1) * FixedDt, Controller ? FSandboxBodyTuning::StateName(State) : TEXT("passive"));
		Optional(Balance.bValid, Balance.StandingFeet.Num(), 0);
		Optional(Balance.bValid, Balance.FootForceN[0], 1);
		Optional(Balance.bValid, Balance.FootForceN[1], 1);
		Series.Appendf(TEXT(",%.3f,%.3f,%.4f,%.4f"), KineticJ, PotentialJ, RmsSpeedMps, RmsAngularSpeedRadS);
		Optional(Balance.bValid && Balance.IsSupported(), Balance.CenterOfMassMarginCm, 2);
		Optional(Balance.bValid && Balance.IsSupported(), Balance.CaptureMarginCm, 2);
		Series.Appendf(TEXT(",%.3f,%.3f"), Penetration.WorldCm, Penetration.SelfCm);
		Optional(Controller != nullptr, Controller ? Controller->GetAssistLoad().ForceShare : 0.0, 4);
		Series.Appendf(TEXT(",%.2f,%s"), JointSpeed, FrameFastestJoint.IsNone() ? TEXT("") : *FrameFastestJoint.ToString());
		Optional(Controller != nullptr && Balance.bValid, Controller ? Controller->GetDecisionMarginCm() : 0.0, 2);
		Optional(Controller != nullptr && Controller->GetPelvisTiltDeg() >= 0.0, Controller ? Controller->GetPelvisTiltDeg() : 0.0, 2);
		Optional(Controller != nullptr && Controller->GetPelvisTiltDeg() >= 0.0, Controller ? Controller->GetPelvisDropCm() : 0.0, 2);
		Optional(Balance.bValid, Balance.CenterOfMass.Z - Balance.SupportHeightCm, 2);
		Optional(Balance.bValid, FVector2D(Balance.Velocity.X, Balance.Velocity.Y).Size() * 0.01, 3);
		Optional(Balance.bValid, -Balance.Velocity.Z * 0.01, 3);
		// Where the centre of mass is over the floor (C32: which way a throw carries the body).
		Optional(Balance.bValid, Balance.CenterOfMass.X, 2);
		Optional(Balance.bValid, Balance.CenterOfMass.Y, 2);
		Series += TEXT('\n');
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
