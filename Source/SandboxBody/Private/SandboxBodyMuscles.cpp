#include "SandboxBodyMuscles.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyController.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxPerception.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxHeldArms.h"
#include "SandboxBodyShared.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsControlComponent.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Chaos/PBDCollisionConstraints.h"
#include "Chaos/RigidParticles.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "SandboxCore.h"
#include "SandboxParamStore.h"
#include "SandboxShapes.h"
#include "SandboxTiming.h"
#include "SandboxUnits.h"

using SandboxBodyShared::WholeSoleToleranceCm;
using SandboxUnits::ChaosAngularDriveDampingScale;
using SandboxUnits::ChaosAngularDriveStiffnessScale;
using SandboxUnits::StrengthForSpring;
using SandboxUnits::TorqueToUnreal;

/** AQ-4: what PushTuningToControls last handed each control, by the muscle's and the assist's index. */
struct FSandboxPushedControls
{
	TArray<TOptional<FPhysicsControlData>> Muscles;
	TArray<TOptional<FPhysicsControlData>> Assists;
	TArray<TOptional<FPhysicsControlMultiplier>> AssistMultipliers;
};

void FSandboxBodyMuscles::UpdateWeight(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateWeight);
	bool bWanted = false;
	for (int32 Group = 0; Group < UE_ARRAY_COUNT(WeightShareNow); ++Group)
	{
		bWanted = bWanted || Body.Tuning.Muscle(static_cast<ESandboxMuscleGroup>(Group)).WeightShare > 0.0;
	}
	bWanted = bWanted || Body.Tuning.Weight.AnkleAsTorque > 0.5 || Body.Tuning.Weight.InternalShare > 0.0;
	if (!bWanted && !Body.bWeightOn)
	{
		return;
	}
	if (!Body.bWeightOn)
	{
		Body.bWeightOn = true;
		StartCollectingPushes();
		// The share of the weight held is the whole of it for a body that stands; a body in the air loses it as it falls.
		Body.WeightHeld = Body.Sense.Balance.IsSupported() ? 1.0 : 0.0;
		return; // nothing has been collected yet
	}
	const double Follow = Body.Tuning.Weight.FollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Body.Tuning.Weight.FollowS) : 1.0;
	const bool bByPlace = Body.Tuning.Weight.LegsBy > 0.5;
	bool bAny = false;
	for (int32 Group = 0; Group < UE_ARRAY_COUNT(WeightShareNow); ++Group)
	{
		double Goal = Body.Tuning.Muscle(static_cast<ESandboxMuscleGroup>(Group)).WeightShare;
		// A body that is not upright is carried by what it lies or falls on, not by its muscles: the weight torques go, all of them.
		// (Kept for the arms, the spine and the neck, they held a fallen body's limbs up and kept it from rest for more than 3 s.)
		if (!Body.IsUpright() && (bByPlace || static_cast<ESandboxMuscleGroup>(Group) != ESandboxMuscleGroup::Legs))
		{
			Goal = 0.0;
		}
		WeightShareNow[Group] += (Goal - WeightShareNow[Group]) * Follow;
		if (Goal == 0.0 && WeightShareNow[Group] < 1.0e-4)
		{
			WeightShareNow[Group] = 0.0;
		}
		bAny = bAny || WeightShareNow[Group] > 0.0;
	}

	// What the world pushed with over the last frame.
	double HeldN = 0.0;
	const double PerS = DeltaTime > 0.0 ? 1.0 / DeltaTime : 0.0;
	TArray<FSandboxWeightTorques::FBody> Bodies;
	Bodies.SetNum(Body.WeightBodies.Num());
	for (int32 Index = 0; Index < Body.WeightBodies.Num(); ++Index)
	{
		USandboxBodyController::FWeightBody& Each = Body.WeightBodies[Index];
		const FSandboxSensedBody* SensedBody = Body.SenseBody(Each.Bone);
		if (!SensedBody || !SensedBody->IsValidBodyInstance())
		{
			// What was collected this frame is not carried into the next one.
			for (FVector& Pushed : PushImpulseNs) { Pushed = FVector::ZeroVector; }
			for (FVector& Pushed : PushMomentNsCm) { Pushed = FVector::ZeroVector; }
			for (double& Pushed : PushSizeNs) { Pushed = 0.0; }
			return;
		}
		const int32 Instance = SensedBody->InstanceBodyIndex;
		const bool bCollected = PushImpulseNs.IsValidIndex(Instance);
		const FVector Com = SensedBody->GetCOMPosition();
		const FVector PushN = bCollected ? PushImpulseNs[Instance] * PerS : FVector::ZeroVector;
		const double SizeN = bCollected ? PushSizeNs[Instance] * PerS : 0.0;
		const FVector OffsetNcm = bCollected ? (PushMomentNsCm[Instance] - Com * PushSizeNs[Instance]) * PerS : FVector::ZeroVector;
		HeldN += PushN.Z;
		Each.PushN += (PushN - Each.PushN) * Follow;
		Each.PushSizeN += (SizeN - Each.PushSizeN) * Follow;
		Each.PushOffsetNcm += (OffsetNcm - Each.PushOffsetNcm) * Follow;

		FSandboxWeightTorques::FBody& Out = Bodies[Index];
		Out.Parent = Each.Parent;
		Out.JointCm = SensedBody->GetUnrealWorldTransform().GetLocation();
		Out.CenterOfMassCm = Com;
		Out.MassKg = SensedBody->GetBodyMass();
		if (Each.PushSizeN > 0.1)
		{
			Out.PushN = Each.PushN;
			Out.PushAtCm = Com + Each.PushOffsetNcm / Each.PushSizeN;
		}
	}
	const double HeldGoal = Body.WeightN > 0.0 ? FMath::Clamp(HeldN / Body.WeightN, 0.0, 1.0) : 0.0;
	Body.WeightHeld += (HeldGoal - Body.WeightHeld) * Follow;
	for (FVector& Each : PushImpulseNs) { Each = FVector::ZeroVector; }
	for (FVector& Each : PushMomentNsCm) { Each = FVector::ZeroVector; }
	for (double& Each : PushSizeNs) { Each = 0.0; }

	// The feet with the floor's push at a shifted place, and what the trunk gives of the assist; only for an upright body.
	TArray<FSandboxWeightTorques::FBody> Shifted;
	TMap<int32, FVector> TrunkNm;
	if (bByPlace)
	{
		// The weight shared between the feet that the floor touches, by where the centre of mass stands over their soles.
		TArray<FVector2D> Soles[2];
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Body.Sense.Balance.FootForceN[Side] > 0.0)
			{
				FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Side] }, WholeSoleToleranceCm, Soles[Side]);
			}
		}
		double FirstShare = 0.0;
		FVector2D At[2];
		FSandboxWeightTorques::ShareBetweenFeet(Soles[0], Soles[1], FVector2D(Body.Sense.Balance.CenterOfMass.X, Body.Sense.Balance.CenterOfMass.Y), FirstShare, At);
		const double Goals[2] = { Soles[0].Num() > 0 ? FirstShare * Body.WeightN * Body.WeightHeld : 0.0, Soles[1].Num() > 0 ? (1.0 - FirstShare) * Body.WeightN * Body.WeightHeld : 0.0 };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Goals[Side] > 0.0)
			{
				FootPushAt[Side] = FootPushN[Side] > 1.0 ? FMath::Lerp(FootPushAt[Side], At[Side], Follow) : At[Side];
			}
			FootPushN[Side] += (Goals[Side] - FootPushN[Side]) * Follow;
			const int32 Index = Body.WeightBodies.IndexOfByPredicate([this, Side](const USandboxBodyController::FWeightBody& SensedBody) { return SensedBody.Bone == Body.FootBoneName[Side]; });
			if (Index != INDEX_NONE)
			{
				Bodies[Index].PushN = FVector(0.0, 0.0, FootPushN[Side]);
				Bodies[Index].PushAtCm = FVector(FootPushAt[Side], Body.Sense.Balance.SupportHeightCm);
			}
		}
		const double LoadN = FootPushN[0] + FootPushN[1];
		// Feet that bear a fifth of the weight between them stand on the floor (a fixed design constant, decision 261).
		constexpr double StandingShare = 0.2;
		if (Body.IsUpright() && LoadN > StandingShare * Body.WeightN && (Body.Tuning.Weight.InternalShare > 0.0 || Body.Tuning.Weight.AnkleAsTorque > 0.5))
		{
			FVector ForceN = FVector::ZeroVector;
			FVector TorqueNm = FVector::ZeroVector;
			if (Body.Tuning.Weight.InternalShare > 0.0)
			{
				InternalAssist(ForceN, TorqueNm, TrunkNm);
				// No more than the soles' friction carries.
				ForceN = ForceN.GetClampedToMaxSize2D(0.6 * LoadN);
				// R4 (assist.internal_hips): the upright torque goes down the standing legs, hip, knee and ankle, each leg by its share of the
				// load, as a torque on each joint's lower body opposite to the one the trunk is given; the floor answers it under the sole.
				if (Body.Tuning.Weight.InternalHips > 0.5)
				{
					// (Values 1 and 2 by the joints they reach, below.)
					// By the floor's push on each foot now (a foot in the air carries none: given by the weight's smoothed share, a lifted
					// leg's hip threw it while it swung), followed over muscles.weight_follow_s so that a foot whose contact flickers does
					// not make the hip's torque jump; with no foot on the floor the torque stays the floor's shifted push, below.
					const double FloorN = Body.Sense.Balance.bValid ? FMath::Max(Body.Sense.Balance.FootForceN[0], 0.0) + FMath::Max(Body.Sense.Balance.FootForceN[1], 0.0) : 0.0;
					// (Held while no foot is on the floor: decayed then, a hop or a flickering contact left part of the torque with
					// neither the legs nor the floor once a foot came down.)
					for (int32 Side = 0; Side < 2 && FloorN > 0.0; ++Side)
					{
						const double Goal = FMath::Max(Body.Sense.Balance.FootForceN[Side], 0.0) / FloorN;
						HipShare[Side] += (Goal - HipShare[Side]) * Follow;
					}
					for (int32 Side = 0; Side < 2 && FloorN > 0.0; ++Side)
					{
						const double LegShare = HipShare[Side];
						if (LegShare <= 0.0)
						{
							continue;
						}
						// 2: the stance hip alone, as a torso is kept upright in walking controllers (SIMBICON's stance hip): the knee and the
						// ankle answer the thigh's reaction with their own springs, and the floor under the sole as far as it goes.
						const FName Chain[3] = { Body.ThighBoneName[Side], Body.CalfBoneName[Side], Body.FootBoneName[Side] };
						const int32 Joints = Body.Tuning.Weight.InternalHips > 1.5 ? 1 : 3;
						for (int32 Link = 0; Link < Joints; ++Link)
						{
							const FName& Bone = Chain[Link];
							const int32 Index = Body.WeightBodies.IndexOfByPredicate([&Bone](const USandboxBodyController::FWeightBody& SensedBody) { return SensedBody.Bone == Bone; });
							if (Index != INDEX_NONE && Body.WeightBodies[Index].Muscle != INDEX_NONE)
							{
								TrunkNm.FindOrAdd(Body.WeightBodies[Index].Muscle) -= TorqueNm * LegShare;
							}
						}
					}
					if (FloorN > 0.0)
					{
						// What the legs did not take stays the floor's shifted push.
						TorqueNm *= FMath::Max(1.0 - (HipShare[0] + HipShare[1]), 0.0);
					}
				}
			}
			// A push at a place d from the one that only carries the weight turns the body by d x F, so a torque T is a shift of
			// (-Ty, Tx) / F; and a horizontal force at the floor turns it by its height over the floor, which is shifted away.
			const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
			const FSandboxSensedBody* PelvisBody = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
			const double HeightM = PelvisBody ? FMath::Max(PelvisBody->GetCOMPosition().Z - Body.Sense.Balance.SupportHeightCm, 0.0) * 0.01 : 0.0;
			FVector2D ShiftCm2 = Body.StrategyShiftCm;
			ShiftCm2 += FVector2D(-TorqueNm.Y, TorqueNm.X) * (100.0 / LoadN);
			ShiftCm2 -= FVector2D(ForceN.X, ForceN.Y) * (HeightM * 100.0 / LoadN);
			const FVector2D Place = (FootPushAt[0] * FootPushN[0] + FootPushAt[1] * FootPushN[1]) / LoadN + ShiftCm2;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (FootPushN[Side] < 0.05 * LoadN)
				{
					Soles[Side].Reset();
				}
			}
			double ShiftedShare = 0.0;
			FVector2D ShiftedAt[2];
			FSandboxWeightTorques::ShareBetweenFeet(Soles[0], Soles[1], Place, ShiftedShare, ShiftedAt);
			Shifted = Bodies;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const int32 Index = Body.WeightBodies.IndexOfByPredicate([this, Side](const USandboxBodyController::FWeightBody& SensedBody) { return SensedBody.Bone == Body.FootBoneName[Side]; });
				const double Share = Side == 0 ? ShiftedShare : 1.0 - ShiftedShare;
				if (Index != INDEX_NONE && Soles[Side].Num() > 0)
				{
					Shifted[Index].PushN = FVector(ForceN.X * Share, ForceN.Y * Share, LoadN * Share);
					Shifted[Index].PushAtCm = FVector(ShiftedAt[Side], Body.Sense.Balance.SupportHeightCm);
				}
			}
		}
	}

	TArray<FVector> Torques;
	const double GravityMps2 = Body.GravityCmS2 * 0.01;
	if (!FSandboxWeightTorques::Compute(Bodies, FVector(0.0, 0.0, -GravityMps2 * Body.WeightHeld), Torques))
	{
		return;
	}
	TArray<FVector> ShiftedTorques;
	if (Shifted.Num() > 0)
	{
		FSandboxWeightTorques::Compute(Shifted, FVector(0.0, 0.0, -GravityMps2 * Body.WeightHeld), ShiftedTorques);
	}
	for (int32 Index = 0; Index < Body.WeightBodies.Num(); ++Index)
	{
		if (Body.WeightBodies[Index].Muscle == INDEX_NONE)
		{
			continue;
		}
		USandboxBodyController::FMuscle& Muscle = Body.Muscles[Body.WeightBodies[Index].Muscle];
		const double CapNm = Body.Tuning.Muscle(Muscle.Group).MaxTorqueNm;
		FVector TorqueNm = Torques[Index] * WeightShareNow[static_cast<int32>(Muscle.Group)];
		if (ShiftedTorques.IsValidIndex(Index) && Muscle.Group == ESandboxMuscleGroup::Legs)
		{
			TorqueNm += ShiftedTorques[Index] - Torques[Index];
		}
		if (const FVector* Trunk = TrunkNm.Find(Body.WeightBodies[Index].Muscle))
		{
			TorqueNm += *Trunk;
		}
		// The shock of a landing is not answered with more than the joint has.
		if (CapNm > 0.0)
		{
			TorqueNm = TorqueNm.GetClampedToMaxSize(CapNm);
		}
		const double StepNm = (TorqueNm - Muscle.WeightNm).Size();
		if (StepNm > Body.Telemetry.WeightStepMaxNm && !Muscle.WeightNm.IsZero())
		{
			Body.Telemetry.WeightStepMaxNm = StepNm;
			Body.Telemetry.WeightStepBone = Muscle.ChildBone;
			Body.Telemetry.WeightStepAtS = Body.ElapsedS;
		}
		Body.Telemetry.WeightMaxNm = FMath::Max(Body.Telemetry.WeightMaxNm, TorqueNm.Size());
		const bool bHad = !Muscle.WeightNm.IsZero();
		Muscle.WeightNm = TorqueNm;
		if (bHad || !TorqueNm.IsZero())
		{
			GiveWeightTorque(Muscle);
		}
	}
	if (!bWanted && !bAny)
	{
		Body.bWeightOn = false;
		StopCollectingPushes();
		for (USandboxBodyController::FMuscle& Muscle : Body.Muscles)
		{
			Muscle.WeightNm = FVector::ZeroVector;
			GiveWeightTorque(Muscle);
		}
	}
}


void FSandboxBodyMuscles::InternalAssist(FVector& OutForceN, FVector& OutTorqueNm, TMap<int32, FVector>& OutJointNm) const
{
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		const FSandboxSensedBody* SensedBody = Assist.Slot != USandboxBodyController::EAssistSlot::Feet ? Body.SenseBody(Assist.Bone) : nullptr;
		if (!SensedBody || !SensedBody->IsValidBodyInstance())
		{
			continue;
		}
		// The assist's own spring law (UpdateAssistLoad).
		const FSandboxAssistTuning& Slot = Body.AssistTuning(Assist.Slot);
		const double Share = Body.Tuning.Weight.InternalShare;
		if (Slot.HorizontalNPerM > 0.0)
		{
			const FVector ErrorM = (Body.PartBodySupport->AssistGoal(Assist).TransformPositionNoScale(SensedBody->GetMassSpaceLocal().GetLocation()) - SensedBody->GetCOMPosition()) * 0.01;
			const FVector VelocityMps = SensedBody->GetUnrealWorldVelocity() * 0.01 - FVector(Body.SupportVelocityCmS, 0.0) * 0.01;
			FVector CommandN = (ErrorM - VelocityMps * Slot.DampingS) * Slot.HorizontalNPerM * Share;
			CommandN.Z = 0.0;
			if (Slot.MaxForceN > 0.0)
			{
				CommandN = CommandN.GetClampedToMaxSize(Slot.MaxForceN);
			}
			OutForceN += CommandN;
		}
		if (Slot.AngularNmPerRad > 0.0)
		{
			const FVector ErrorRad = (Assist.Target.GetRotation() * SensedBody->GetUnrealWorldTransform().GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity).ToRotationVector();
			FVector CommandNm = (ErrorRad - SensedBody->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS) * Slot.AngularNmPerRad * Share;
			if (Slot.MaxTorqueNm > 0.0)
			{
				CommandNm = CommandNm.GetClampedToMaxSize(Slot.MaxTorqueNm);
			}
			// Tilting only: a turn about the vertical is the feet's friction's.
			CommandNm.Z = 0.0;
			OutTorqueNm += CommandNm;
			// Every joint between this body and the pelvis carries it.
			int32 Index = Body.WeightBodies.IndexOfByPredicate([&Assist](const USandboxBodyController::FWeightBody& Each) { return Each.Bone == Assist.Bone; });
			while (Index != INDEX_NONE && Body.WeightBodies[Index].Muscle != INDEX_NONE)
			{
				OutJointNm.FindOrAdd(Body.WeightBodies[Index].Muscle) += CommandNm;
				Index = Body.WeightBodies[Index].Parent;
			}
		}
	}
}


void FSandboxBodyMuscles::UpdateTone(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTone);
	const FSandboxToneTuning& Tone = Body.Tuning.Tone;
	if (Body.AskedTone >= 0 && Body.ElapsedS >= AskedToneUntilS)
	{
		Body.AskedTone = -1;
	}
	bool bChanged = false;
	bool bRelaxedJoints = false;
	for (int32 Kind = 0; Kind < SandboxJointKindCount; ++Kind)
	{
		bRelaxedJoints = bRelaxedJoints || Tone.RelaxedJointStiffness[Kind] != 1.0 || Tone.RelaxedJointDamping[Kind] != 1.0 ||
			Tone.RelaxedJointMaxTorque[Kind] != 1.0;
	}
	// Decision 440 (tone.relaxed_calm_only): a body that reacts holds its head and arms; an arm that does something is not relaxed.
	// (A pull walk is a lead as well: with its arms relaxed three of its scenarios ended otherwise, a lead dropped, a stop not held.)
	const bool bReacting = Tone.RelaxedCalmOnly > 0.5 && (Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger || Body.IsStepping() || Body.IsClipLed());
	// (An arm a hand holds is placed toward it, UpdateHeldArms, and so counts as used: kept relaxed, the held arm of
	// grab_pull_standing took a command jump of 461 N*m, past C25's 439; the review of 7 December. The yanked arm that leads the
	// chest, decision 232's, is relaxed only until its placement begins.)
	const bool bArmsUsed = Tone.RelaxedCalmOnly > 0.5 && (!Body.PartBodyPalms->IsHandFree(0) || !Body.PartBodyPalms->IsHandFree(1));
	for (int32 Group = 0; Group < 5; ++Group)
	{
		// A level asked for from outside, or the standing level of the group. (The states' own strengths are the states'.)
		const bool bUprightState = Body.States.Now != ESandboxBodyState::Falling && Body.States.Now != ESandboxBodyState::Lying;
		const bool bBraced = bUprightState && ((Body.BraceFromS >= 0.0 && Body.ElapsedS >= Body.BraceFromS && Body.ElapsedS < Body.BraceUntilS) ||
			(Body.Perceiver->AnticipateFromS >= 0.0 && Body.ElapsedS < Body.Perceiver->AnticipateUntilS));
		// R4, step 2 (tone.upright_only): the standing level is the upright body's; falling, lying and getting up every group is ready.
		const int32 OwnLevel = FMath::Clamp(FMath::RoundToInt32(Tone.Standing[Group]), 0, SandboxToneCount - 1);
		const int32 StandingLevel = Tone.UprightOnly > 0.5 && !Body.IsUpright() ? static_cast<int32>(ESandboxTone::Ready) :
			((bReacting || bArmsUsed) && Group == static_cast<int32>(ESandboxMuscleGroup::Arms)) || (bReacting && Group == static_cast<int32>(ESandboxMuscleGroup::Neck)) ?
			FMath::Max(static_cast<int32>(ESandboxTone::Ready), OwnLevel) : OwnLevel;
		const int32 Level = Body.AskedTone >= 0 ? Body.AskedTone : bBraced ? static_cast<int32>(ESandboxTone::Braced) : StandingLevel;
		double GoalStiffness = Tone.Stiffness[Level][Group];
		double GoalDampingNow = Tone.Damping[Level][Group];
		// R3, item a (fall.arm_curve): falling, the arms' tone is a curve of the sensed time to impact: loose far from the floor, braced as
		// it comes, and giving way once a hand, a forearm or the trunk has met the world.
		if (Body.FallRunner->Run.bActive && Body.Tuning.FallAim.ArmCurve > 0.5 && !Body.FallRunner->Run.bPlainFall && Group == static_cast<int32>(ESandboxMuscleGroup::Arms))
		{
			const FSandboxFallAimTuning& Fall = Body.Tuning.FallAim;
			const bool bTouched = Body.FallRunner->Run.TouchS[0] >= 0.0 || Body.FallRunner->Run.TouchS[1] >= 0.0 || Body.TrunkTouchedS >= 0.0;
			const bool bNear = Body.Sense.FallSense.bValid && Body.Sense.FallSense.TimeToImpactS <= Fall.ArmBraceFromS;
			GoalStiffness = bTouched ? Fall.ArmTouchStiffness : bNear ? Fall.ArmBraceStiffness : Fall.ArmFarStiffness;
			GoalDampingNow = bTouched ? Fall.ArmTouchDamping : bNear ? Fall.ArmBraceDamping : Fall.ArmFarDamping;
		}
		// R3, item e (fall.sit): sitting down going backward, the legs give under the weight as the sit comes in.
		if (Body.FallRunner->Run.bActive && (Body.Tuning.FallAim.Sit > 0.5 || Body.FallRunner->Run.bCrouch) && Body.FallRunner->Run.SitShare > 0.0 && Group == static_cast<int32>(ESandboxMuscleGroup::Legs))
		{
			GoalStiffness = FMath::Lerp(GoalStiffness, Body.Tuning.FallAim.SitLegStiffness, FMath::SmoothStep(0.0, 1.0, Body.FallRunner->Run.SitShare));
		}
		// R3, item c (fall.head): falling, the neck is braced.
		if (Body.FallRunner->Run.bActive && ((Body.Tuning.FallAim.Head > 0.5 && !Body.FallRunner->Run.bPlainFall) || Body.FallRunner->Run.bCrouch) && Group == static_cast<int32>(ESandboxMuscleGroup::Neck))
		{
			GoalStiffness = Body.Tuning.FallAim.HeadStiffness;
			GoalDampingNow = Body.Tuning.FallAim.HeadDamping;
		}
		// Audit 10 (life.neck_reflex): on its feet, a head thrown far from where the pose has it raises the neck's tone.
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && Body.Tuning.Life.NeckReflex > 0.5)
		{
			const bool bOnFeet = Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
			double Share = 0.0;
			const bool bHeadStruck = Body.LastHeadHitS >= 0.0 && Body.ElapsedS - Body.LastHeadHitS < Body.Tuning.Life.NeckReflexAfterHeadHitS;
			// Not while the chest goes the way it faces faster than life.neck_reflex_forward_mps: a body shoved from behind may be
			// on its way down forward, and a head tied to that trunk goes down with it and meets the floor first (two fists
			// through the back: 3.75 m/s, for a head laid down at 0.14 m/s without the reflex; the closing's C15 and C16).
			bool bGoingForward = false;
			if (Body.Tuning.Life.NeckReflexForwardMps > 0.0)
			{
				const FSandboxSensedBody* Chest = Body.SenseBody(Body.Tuning.Rig.Chest);
				bGoingForward = Chest && Chest->IsValidBodyInstance() &&
					(Chest->GetUnrealWorldVelocity() | Body.TrunkForward().GetSafeNormal2D()) > Body.Tuning.Life.NeckReflexForwardMps * 100.0;
			}
			if (bOnFeet && Body.IsUpright() && !Body.IsPosedFromOutside() && !Body.FallRunner->Run.bActive && !bHeadStruck && !bGoingForward)
			{
				Share = FMath::SmoothStep(Body.Tuning.Life.NeckReflexFromDeg, Body.Tuning.Life.NeckReflexFullDeg, HeadOffTargetDeg());
			}
			if (Share > 0.0)
			{
				GoalStiffness *= 1.0 + (Body.Tuning.Life.NeckReflexStiffness - 1.0) * Share;
				GoalDampingNow *= 1.0 + (Body.Tuning.Life.NeckReflexDamping - 1.0) * Share;
				Body.BehaviourView.NeckReflexMax = FMath::Max(Body.BehaviourView.NeckReflexMax, Share);
				Body.BehaviourView.NeckReflexS += DeltaTime;
			}
			// (Tried with it and taken out: a fall that takes the reflex's tone down at once instead of by tone.fall_s. The head of
			// the body felled from behind struck the same, 3.78 m/s: it is the 0.1 s of a stiff neck before the fall that sends
			// the head down, not the tone during it; and it moved 69 scenarios.)
		}
		const auto Follow = [&](double& Now, double Goal)
		{
			if (Now == Goal)
			{
				return;
			}
			const double TimeS = Goal > Now ? Tone.RiseS : Tone.FallS;
			const double Share = TimeS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / TimeS) : 1.0;
			Now += (Goal - Now) * Share;
			// Close enough is there: a tone that only creeps toward its goal would never let the controls rest.
			if (FMath::Abs(Goal - Now) < 1.0e-4 * FMath::Max(Goal, 1.0))
			{
				Now = Goal;
			}
			bChanged = true;
		};
		// The head held steady (reactions.head_steady_damping): upright, calm and not struck lately, the neck is damped more; on a hit
		// (or a brace, a fall, a get-up, a level asked from outside) its level's damping at once, so that a blow throws the head as before.
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && Body.Tuning.Reactions.HeadSteadyDamping > 1.0)
		{
			const bool bCalm = Body.IsUpright() && Body.States.Now != ESandboxBodyState::GetUp && !Body.IsPosedFromOutside() && Body.AskedTone < 0 && !bBraced &&
				!(Body.FallRunner->Run.bActive) && (Body.LastHitS < 0.0 || Body.ElapsedS - Body.LastHitS >= Body.Tuning.Reactions.HeadSteadyAfterHitS || Body.IsCalmAfterLeadDrop());
			if (bCalm)
			{
				GoalDampingNow *= Body.Tuning.Reactions.HeadSteadyDamping;
			}
			else if (bHeadSteadied)
			{
				ToneDamping[Group] = GoalDampingNow;
				bChanged = true;
			}
			bHeadSteadied = bCalm;
		}
		Follow(ToneStiffness[Group], GoalStiffness);
		Follow(ToneDamping[Group], GoalDampingNow);
		// Decision 540 (fall.knockout_back): the neck let go at once for knockout_neck_s after a knockdown from ahead, so that the head goes
		// with the blow; then back by the tone's rise.
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && Body.IsKnockoutBackFall() && Body.ElapsedS - Body.KnockoutBackS < Body.Tuning.FallAim.KnockoutNeckS)
		{
			ToneStiffness[Group] = GoalStiffness * Body.Tuning.FallAim.KnockoutNeckShare;
			ToneDamping[Group] = GoalDampingNow * Body.Tuning.FallAim.KnockoutNeckShare;
			bChanged = true;
		}
		// R4, the arms and the neck (tone.relaxed_joints.*): a person's relaxed joints while upright and relaxed or limp by the
		// group's own level. Relaxing goes with tone.fall_s, bracing with tone.rise_s (the share going down is the tone going up).
		if (bRelaxedJoints || RelaxShare[Group] > 0.0)
		{
			const double Goal = bRelaxedJoints && Body.IsUpright() && Body.AskedTone < 0 && Level <= static_cast<int32>(ESandboxTone::Relaxed) ? 1.0 : 0.0;
			if (RelaxShare[Group] != Goal)
			{
				const double TimeS = Goal < RelaxShare[Group] ? Tone.RiseS : Tone.FallS;
				const double Share = TimeS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / TimeS) : 1.0;
				RelaxShare[Group] += (Goal - RelaxShare[Group]) * Share;
				if (FMath::Abs(Goal - RelaxShare[Group]) < 1.0e-4)
				{
					RelaxShare[Group] = Goal;
				}
				bChanged = true;
			}
		}
	}
	if (bChanged || bToneMoving)
	{
		PushTuningToControls();
	}
	bToneMoving = bChanged;
}


void FSandboxBodyMuscles::RequestTone(ESandboxTone Level, double Seconds)
{
	Body.AskedTone = Seconds > 0.0 ? static_cast<int32>(Level) : -1;
	AskedToneUntilS = Body.ElapsedS + Seconds;
	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: tone %d asked for %.2f s at %.3f s"), Body.AskedTone, Seconds, Body.ElapsedS);
}


void FSandboxBodyMuscles::PushTuningToControls()
{
	SANDBOX_TIMED_SCOPE(PushTuningToControls, BodyPushTuning);
	ApplySurface();
	// AQ-4: only what changed is handed over. Physics Control's SetControlData and SetControlMultiplier only store what they are given
	// (nothing else writes these controls), so handing the same again did nothing; no set carries a control's own name, so they are
	// not asked to look for one. The iteration counts are set on the bodies by nothing else.
	LastPushedControls = 0;
	if (!PushedData)
	{
		PushedData = MakeShared<FSandboxPushedControls>();
	}
	PushedData->Muscles.SetNum(Body.Muscles.Num());
	PushedData->Assists.SetNum(Body.Assists.Num());
	PushedData->AssistMultipliers.SetNum(Body.Assists.Num());
	const int32 Iterations[3] = { static_cast<int32>(Body.Tuning.Solver.PositionIterations), static_cast<int32>(Body.Tuning.Solver.VelocityIterations),
		static_cast<int32>(Body.Tuning.Solver.ProjectionIterations) };
	if (Iterations[0] != PushedIterations[0] || Iterations[1] != PushedIterations[1] || Iterations[2] != PushedIterations[2])
	{
		for (FBodyInstance* SensedBody : Body.Mesh->Bodies)
		{
			if (SensedBody && SensedBody->IsValidBodyInstance())
			{
				SensedBody->SetPositionSolverIterationCount(static_cast<uint8>(Body.Tuning.Solver.PositionIterations));
				SensedBody->SetVelocitySolverIterationCount(static_cast<uint8>(Body.Tuning.Solver.VelocityIterations));
				SensedBody->SetProjectionSolverIterationCount(static_cast<uint8>(Body.Tuning.Solver.ProjectionIterations));
				SensedBody->SetOverrideIterationCounts(true);
			}
		}
		FMemory::Memcpy(PushedIterations, Iterations, sizeof(Iterations));
	}

	const double FallShare = FallEaseShare();
	for (int32 MuscleIndex = 0; MuscleIndex < Body.Muscles.Num(); ++MuscleIndex)
	{
		USandboxBodyController::FMuscle& Muscle = Body.Muscles[MuscleIndex];
		FSandboxMuscleTuning Group = Body.Tuning.Muscle(Muscle.Group);
		// AQ-12: the muscles a behaviour holds with values of its own, laid over the group's in their order (none: exact).
		for (const FSandboxBodyBehaviour* Layer : Body.ShapeLayers)
		{
			Layer->ShapeMuscle(Muscle.Group, Muscle.ChildBone, Group);
		}
		// The leg of a step under way is stiffer, so that the foot keeps up with its point.
		const bool bSwingLeg = Body.Swing.bActive &&
			(Muscle.ChildBone == Body.ThighBoneName[Body.Swing.Side] || Muscle.ChildBone == Body.CalfBoneName[Body.Swing.Side] || Muscle.ChildBone == Body.FootBoneName[Body.Swing.Side]);
		// Eased in from the lift over balance.step_ease_s: doubled at once, the error the leg had while it carried weight
		// was pushed twice as hard into the floor.
		const double SwingEase = Body.Swing.EaseS > 0.0 ? FMath::SmoothStep(0.0, 1.0, FMath::Min(Body.Swing.ElapsedS / Body.Swing.EaseS, 1.0)) : 1.0;
		// And out again once it has landed, over balance.land_ease_s.
		const double SwingShare = bSwingLeg ? FMath::Max(SwingEase, LandShare(Muscle.ChildBone)) : LandShare(Muscle.ChildBone);
		const double SwingScale = FMath::Lerp(1.0, FMath::Max(Body.Tuning.Balance.SwingStiffnessScale, 1.0), SwingShare);
		const double SwingDampingScale = FMath::Lerp(1.0, Body.Tuning.Balance.SwingDampingScale, SwingShare);
		// The joint's own muscle and the body's tone (N3); 1 and ready are the group's muscle as it was.
		const FSandboxJointScale* Joint = Body.Tuning.JointScaleOfKind(Muscle.JointKind);
		const int32 GroupIndex = static_cast<int32>(Muscle.Group);
		// R4, the arms and the neck (tone.relaxed_joints.*): a person's relaxed joint, by the group's share (1 at 0: exact).
		double RelaxStiffness = 1.0;
		double RelaxDamping = 1.0;
		double RelaxCap = 1.0;
		if (Joint && RelaxShare[GroupIndex] > 0.0)
		{
			const int32 Kind = static_cast<int32>(Joint - Body.Tuning.Joints);
			const double Share = RelaxShare[GroupIndex];
			RelaxStiffness = FMath::Lerp(1.0, Body.Tuning.Tone.RelaxedJointStiffness[Kind], Share);
			RelaxDamping = FMath::Lerp(1.0, Body.Tuning.Tone.RelaxedJointDamping[Kind], Share);
			RelaxCap = FMath::Lerp(1.0, Body.Tuning.Tone.RelaxedJointMaxTorque[Kind], Share);
		}
		const double JointStiffness = (Joint ? Joint->StiffnessScale : 1.0) * ToneStiffness[GroupIndex] * RelaxStiffness;
		const double JointDamping = (Joint ? Joint->DampingScale : 1.0) * ToneDamping[GroupIndex] * RelaxDamping;
		Group.MaxTorqueNm *= (Joint ? Joint->MaxTorqueScale : 1.0) * RelaxCap;
		// R3, item b (fall.catch_max_torque_scale): the catching arms' caps (1 otherwise, and then left alone: exact).
		if (Body.FallRunner->ArmCapScale != 1.0 && Muscle.Group == ESandboxMuscleGroup::Arms)
		{
			Group.MaxTorqueNm *= Body.FallRunner->ArmCapScale;
		}
		// The strength's product, its factors in their order (1 for every muscle a factor does not touch: exact). R2, step 12
		// (getup.arm_answer): a held arm that yields is softer, one pulled in stronger.
		double HeldArm = Body.HeldArms ? Body.HeldArms->StrengthScale(Muscle.ChildBone) : 1.0;
		// L2 (reactions.knee_give): the hip and the knee of a leg whose knee gives (1 for every other muscle: exact).
		HeldArm *= KneeGiveScale(Muscle.ChildBone);
		// L3 (behaviour.palm_arm_strength): the arm that lays its palm on a struck place (1 for every other muscle: exact).
		HeldArm *= Body.PartBodyPalms->PalmArmScale(Muscle.ChildBone);
		// Decision 202 (getup.table_palm_strength): the arm whose palm lies on the tabletop (1 for every other muscle: exact).
		HeldArm *= Body.TablePalms->StrengthScale(Muscle.ChildBone);
		double Spring = Group.StiffnessNmPerRad * JointStiffness * MuscleScale(Muscle.Group) * HeldArm * SwingScale * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
		// The damping from the spring the muscle would have without the joint's and the tone's factor on stiffness, times theirs on
		// damping: worked out from the spring itself, a stiffness factor of 0 took the damping with it. (With both factors 1 the two
		// are the same number.)
		const double SpringBase = JointStiffness == 1.0 ? Spring : Group.StiffnessNmPerRad * MuscleScale(Muscle.Group) * HeldArm * SwingScale * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
		double ExtraDamping = JointStiffness == 1.0 && JointDamping == 1.0 ? Spring * Group.DampingS * SwingDampingScale
			: SpringBase * Group.DampingS * SwingDampingScale * JointDamping;
		// The rest of L3 (behaviour.palm_arm_damping_s): the arm that lays its palm moves with this time of its own, by the hold's share.
		// Its strength scales the spring and the damping together: a lying body's arm (0.8 s) took 2 s to come to its face at any strength.
		if (Body.Tuning.Behaviour.PalmArmDampingS > 0.0 && Muscle.Group == ESandboxMuscleGroup::Arms)
		{
			const double PalmShare = Body.PartBodyPalms->PalmArmShare(Muscle.ChildBone);
			if (PalmShare > 0.0)
			{
				// (From the spring without the joint's and the tone's factor on stiffness, as above: the reading of 30 November, evening.)
				ExtraDamping = FMath::Lerp(ExtraDamping, SpringBase * Body.Tuning.Behaviour.PalmArmDampingS * JointDamping, PalmShare);
			}
		}
		// L8 (getup.ease_damping_floor; decision 193): a clip's start without a roll keeps that share of the get-up's full damping while
		// the muscles come up from nothing, a damper with no spring: from nothing the body went limp in its first fifth of a second and
		// sank 0.6 cm. (A spring there would pull toward what is laid over the clip's layer as it fades, the breath and a palm.) 0: as
		// before, bit for bit.
		// (Not the arms: damped there, the first motion of the get-up, a hand's, was 0.1 cm in its first 0.3 s for 4, an empty pause.)
		if (Body.Tuning.GetUp.EaseDampingFloor > 0.0 && Body.States.Now == ESandboxBodyState::GetUp && !Body.GetUpRunner->Run.bRolling && !Body.GetUpRunner->Run.bRolled &&
			Muscle.Group != ESandboxMuscleGroup::Arms)
		{
			const double FloorDamping = Group.StiffnessNmPerRad * Body.Tuning.GetUp.EaseDampingFloor * HeldArm * TorqueToUnreal / ChaosAngularDriveDampingScale() *
				Group.DampingS * JointDamping;
			ExtraDamping = FMath::Max(ExtraDamping, FloorDamping);
		}
		// (A lead the body began by itself: its legs follow the clip's velocity by the own lead's share.)
		const double GroupVelocityShare = Body.bOwnLead && Muscle.Group == ESandboxMuscleGroup::Legs ? Body.Tuning.Balance.OwnLeadLegsVelocityShare : Group.PoseVelocityShare;
		double VelocityShare = FMath::Lerp(GroupVelocityShare, Body.Tuning.Balance.SwingPoseVelocityShare, SwingShare);
		if (FallShare < 1.0 && Body.bFallEaseFromSet)
		{
			// Over to the fall's strengths from what this muscle had as the fall began.
			const double FromSpring = Muscle.FallFromStiffness * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
			const double FromDamping = Muscle.FallFromDamping * TorqueToUnreal / ChaosAngularDriveDampingScale();
			Spring = FMath::Lerp(FromSpring, Spring, FallShare);
			ExtraDamping = FMath::Lerp(FromDamping, ExtraDamping, FallShare);
			VelocityShare = FMath::Lerp(Muscle.FallFromVelocityShare, VelocityShare, FallShare);
		}
		FPhysicsControlData Data;
		// Force mode: the spring is a real torque per radian. In the plugin's default (acceleration) mode
		// it would be scaled by the inertia of the two jointed bodies alone, which leaves an ankle or a hip
		// far too weak for the weight of everything above it.
		Data.bUseAccelerationDriveMode = false;
		Data.LinearStrength = 0.0f; // the joint itself holds the bodies together
		Data.AngularStrength = StrengthForSpring(Spring);
		Data.AngularDampingRatio = 0.0f;
		Data.AngularExtraDamping = static_cast<float>(ExtraDamping);
		Data.MaxTorque = static_cast<float>(Group.MaxTorqueNm * TorqueToUnreal);
		Data.AngularTargetVelocityMultiplier = static_cast<float>(VelocityShare);
		Data.bUseSkeletalAnimation = true;
		// The two bodies are jointed and must never collide, whatever this extra constraint says.
		Data.bDisableCollision = true;
		TOptional<FPhysicsControlData>& MusclePushed = PushedData->Muscles[MuscleIndex];
		if (!MusclePushed.IsSet() || !(MusclePushed.GetValue() == Data))
		{
			Body.Control->SetControlData(Muscle.Control, Data, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
			MusclePushed = Data;
			++LastPushedControls;
		}
		// The same in physical units, for whoever looks at the controls (GetControlView), for EnterState and for GiveWeightTorque.
		Muscle.StiffnessNmPerRad = Spring * ChaosAngularDriveStiffnessScale() / TorqueToUnreal;
		const bool bAsBefore = JointStiffness == 1.0 && JointDamping == 1.0 && !(FallShare < 1.0 && Body.bFallEaseFromSet);
		Muscle.DampingNmsPerRad = bAsBefore ? Muscle.StiffnessNmPerRad * Group.DampingS * SwingDampingScale : ExtraDamping * ChaosAngularDriveDampingScale() / TorqueToUnreal;
		Muscle.MaxTorqueNm = Group.MaxTorqueNm;
		Muscle.PoseVelocityShare = Data.AngularTargetVelocityMultiplier;
	}

	for (int32 AssistIndex = 0; AssistIndex < Body.Assists.Num(); ++AssistIndex)
	{
		const USandboxBodyController::FAssist& Assist = Body.Assists[AssistIndex];
		FSandboxAssistTuning Slot = Body.AssistTuning(Assist.Slot);
		if (Body.IsSwingFoot(Assist))
		{
			// The foot of a step under way is the leg's alone: the world does not pull it along its swing (no force from the world on an
			// upright body beyond the assist's recorded exception; docs/active-ragdoll.md, section 5). Its turn keeps the feet's angular spring.
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
		}
		// Decision 244's trial (balance.clip_lead_feet_held): while a clip leads, only a foot it has set down is held.
		if (Body.IsClipLedFeetHeld() && (Assist.Slot != USandboxBodyController::EAssistSlot::Feet || Assist.Side < 0 || !Body.ClipLead.bPlanted[Assist.Side]))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		// R4 after decision 248 (balance.clip_lead_assist_off): while a clip leads, the lead is the world's help and the assist none.
		if (Body.IsClipLedAssistOff())
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		if (Body.States.Now == ESandboxBodyState::GetUp)
		{
			const double Ease = Body.PartBodyStateFlow->AssistStateEase();
			Slot.HorizontalNPerM *= Ease;
			Slot.VerticalNPerM *= Ease;
			Slot.AngularNmPerRad *= Ease;
		}
		{
			// What the legs and the trunk give of it the world does not.
			const double WorldShare = Body.WorldShareOf(Assist.Slot);
			Slot.HorizontalNPerM *= WorldShare;
			Slot.VerticalNPerM *= WorldShare;
			Slot.AngularNmPerRad *= WorldShare;
		}
		const double AngularSpring = Slot.AngularNmPerRad * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
		FPhysicsControlData Data;
		Data.bUseAccelerationDriveMode = false;
		// Linear strength and damping are 1 times a per-axis multiplier, so that the horizontal and the
		// vertical pull can differ.
		Data.LinearStrength = 1.0f;
		Data.LinearDampingRatio = 0.0f;
		Data.LinearExtraDamping = 1.0f;
		Data.AngularStrength = StrengthForSpring(AngularSpring);
		Data.AngularDampingRatio = 0.0f;
		Data.AngularExtraDamping = static_cast<float>(AngularSpring * Slot.DampingS);
		Data.MaxTorque = static_cast<float>(Slot.MaxTorqueNm * TorqueToUnreal);
		// 1 N = 100 kg*cm/s^2.
		Data.MaxForce = static_cast<float>(Slot.MaxForceN * 100.0);
		Data.bUseSkeletalAnimation = false; // the target is fixed in the world, not taken from the mesh
		TOptional<FPhysicsControlData>& AssistPushed = PushedData->Assists[AssistIndex];
		if (!AssistPushed.IsSet() || !(AssistPushed.GetValue() == Data))
		{
			Body.Control->SetControlData(Assist.Control, Data, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
			AssistPushed = Data;
			++LastPushedControls;
		}

		FPhysicsControlMultiplier Multiplier;
		Multiplier.LinearStrengthMultiplier = FVector(
			StrengthForSpring(Slot.HorizontalNPerM), StrengthForSpring(Slot.HorizontalNPerM), StrengthForSpring(Slot.VerticalNPerM));
		Multiplier.LinearExtraDampingMultiplier = FVector(
			Slot.HorizontalNPerM * Slot.DampingS, Slot.HorizontalNPerM * Slot.DampingS, Slot.VerticalNPerM * Slot.DampingS);
		TOptional<FPhysicsControlMultiplier>& MultiplierPushed = PushedData->AssistMultipliers[AssistIndex];
		if (!MultiplierPushed.IsSet() || !(MultiplierPushed.GetValue() == Multiplier))
		{
			Body.Control->SetControlMultiplier(Assist.Control, Multiplier, /*bEnableControl*/ true, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
			MultiplierPushed = Multiplier;
			++LastPushedControls;
		}
	}
	++Body.PushPasses;
	Body.PushPassesEmpty += LastPushedControls == 0 ? 1 : 0;
	Body.PushedControls += LastPushedControls;
}


void FSandboxBodyMuscles::GiveWeightTorque(const USandboxBodyController::FMuscle& Muscle)
{
	// Through the muscle's own drive, as a turn of its target: the drive's torque is stiffness times the error, so a target
	// turned by torque / stiffness about the torque's axis is meant to be that torque on top of the spring, within the
	// joint's cap. It is not exact: on an arm held out it reached the shoulder by 100% held forward and by 65 to 75% held
	// out to the side, the same as a turning speed asked of the drive; the cause was not found. Put on the two bodies as a
	// torque pair instead it counted 1.6 to 1.7 times, which is the solver's inertia conditioning (shown by switching it
	// off: 0.5 N*m left of 8.3); switched off for the body's own bodies while it runs, the solver did not take the change.
	const FSandboxSensedBody* Parent = Body.SenseBody(Muscle.ParentBone);
	FPhysicsControlTarget Target;
	if (Body.bTargetsCached && Parent && Parent->IsValidBodyInstance() && Muscle.StiffnessNmPerRad > 0.0 && !Muscle.WeightNm.IsZero())
	{
		const FQuat CachedParent = Body.Control->GetCachedBoneTransform(Body.Mesh, Muscle.ParentBone).GetRotation();
		const FQuat CachedChild = Body.Control->GetCachedBoneTransform(Body.Mesh, Muscle.ChildBone).GetRotation();
		const FQuat TargetWorld = (Parent->GetUnrealWorldTransform().GetRotation() * CachedParent.Inverse() * CachedChild).GetNormalized();
		// The record's orientation is taken in the space of the target from the pose.
		const FVector TurnRad = TargetWorld.UnrotateVector(Muscle.WeightNm / Muscle.StiffnessNmPerRad);
		Target.TargetOrientation = FQuat::MakeFromRotationVector(TurnRad.GetClampedToMaxSize(UE_DOUBLE_PI * 0.75)).Rotator();
	}
	Body.Control->SetControlTarget(Muscle.Control, Target);
}


double FSandboxBodyMuscles::LandShare(FName ChildBone) const
{
	if (Body.Tuning.Balance.LandEaseS <= 0.0 || !Body.IsUpright())
	{
		return 0.0;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ChildBone != Body.ThighBoneName[Side] && ChildBone != Body.CalfBoneName[Side] && ChildBone != Body.FootBoneName[Side])
		{
			continue;
		}
		for (int32 Index = Body.StepLog.Num() - 1; Index >= 0; --Index)
		{
			if (Body.StepLog[Index].Side == Side && Body.StepLog[Index].LandS >= 0.0)
			{
				return 1.0 - FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ElapsedS - Body.StepLog[Index].LandS) / Body.Tuning.Balance.LandEaseS, 0.0, 1.0));
			}
		}
	}
	return 0.0;
}


double FSandboxBodyMuscles::FallEaseShare() const
{
	if (Body.States.Now != ESandboxBodyState::Falling || Body.Tuning.Balance.FallEaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((Body.ElapsedS - Body.States.EnteredS) / Body.Tuning.Balance.FallEaseS, 0.0, 1.0));
}


void FSandboxBodyMuscles::UpdateStrengthEases()
{
	SANDBOX_SCOPE(UpdateStrengthEases);
	// The strengths that go over in time are handed to the controls while they do, and once more at the end.
	const auto Running = [this](double SinceS, double EaseS) { return EaseS > 0.0 && Body.ElapsedS - SinceS <= EaseS + 0.02; };
	bool bPush = Body.States.Now == ESandboxBodyState::Falling && Running(Body.States.EnteredS, Body.Tuning.Balance.FallEaseS);
	for (int32 Index = FMath::Max(Body.StepLog.Num() - 2, 0); Index < Body.StepLog.Num() && !bPush; ++Index)
	{
		bPush = Body.IsUpright() && Body.StepLog[Index].LandS >= 0.0 && Running(Body.StepLog[Index].LandS, Body.Tuning.Balance.LandEaseS);
	}
	if (bPush)
	{
		PushTuningToControls();
	}
}


void FSandboxBodyMuscles::UpdateStaggerHold(bool bAtOnce)
{
	SANDBOX_SCOPE(UpdateStaggerHold);
	const FSandboxWeightTuning& Limits = Body.Tuning.Weight;
	double Share = 1.0;
	if (Limits.StaggerHoldAfterHitS > 0.0 && !Body.IsPushedOrHeld())
	{
		const double SinceS = Body.LastHitS >= 0.0 ? Body.ElapsedS - Body.LastHitS : TNumericLimits<double>::Max();
		const double OverS = SinceS - Limits.StaggerHoldAfterHitS;
		Share = OverS <= 0.0 ? 1.0 : (Limits.StaggerHoldFadeS > 0.0 ? FMath::Clamp(1.0 - OverS / Limits.StaggerHoldFadeS, 0.0, 1.0) : 0.0);
	}
	// Back inside a stagger, over assist.stagger_hold_fade_s as it went (at once it would set the whole hold against whatever tilt
	// the pelvis has come to without it).
	if (Limits.StaggerHoldAfterHitS > 0.0 && !bAtOnce && Body.States.Now == ESandboxBodyState::Stagger && Share > Body.StaggerHoldShare && Limits.StaggerHoldFadeS > 0.0)
	{
		Share = FMath::Min(Share, Body.StaggerHoldShare + FMath::Max(Body.ElapsedS - StaggerHoldAtS, 0.0) / Limits.StaggerHoldFadeS);
	}
	StaggerHoldAtS = Body.ElapsedS;
	if (Share != Body.StaggerHoldShare)
	{
		Body.StaggerHoldShare = Share;
		if (Body.States.Now == ESandboxBodyState::Stagger)
		{
			PushTuningToControls();
		}
	}
}


double FSandboxBodyMuscles::MuscleScale(ESandboxMuscleGroup Group) const
{
	// A body that begins to get up was limp a moment ago: its muscles come up from nothing.
	if (Body.States.Now == ESandboxBodyState::GetUp)
	{
		// A hit taken while getting up weakens the struck part for a moment, as a flinch does.
		const bool bHit = Group == Body.FlinchGroup && Body.FlinchStartedS >= Body.States.EnteredS && Body.Tuning.Reactions.FlinchRecoveryS > 0.0;
		const double Recovered = bHit ? FMath::Clamp((Body.ElapsedS - Body.FlinchStartedS) / Body.Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0) : 1.0;
		return Body.PartBodyStateFlow->GetUpEase() * FMath::Lerp(Body.Tuning.Reactions.FlinchWeakening, 1.0, Recovered);
	}
	// L4, on the floor (reactions.lying_flinch): a body that lies gives at the struck group as a standing one does (1, exactly,
	// with no such hit).
	if (Body.InDownFlinchState() && Body.LyingFlinches > 0 && Group == Body.LyingFlinchGroup &&
		Body.Tuning.Reactions.FlinchRecoveryS > 0.0 && Body.ElapsedS - Body.LyingFlinchS < Body.Tuning.Reactions.FlinchRecoveryS)
	{
		return FMath::Lerp(Body.Tuning.Reactions.FlinchWeakening, 1.0, FMath::Clamp((Body.ElapsedS - Body.LyingFlinchS) / Body.Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0));
	}
	// A flinch that turns into a stagger keeps its weakening: it fades by its own clock from the hit, so that the
	// change of state does not hand the hit muscles their full strength back in one step.
	if ((Body.States.Now != ESandboxBodyState::Flinch && Body.States.Now != ESandboxBodyState::Stagger) || Group != Body.FlinchGroup || Body.FlinchStartedS < 0.0 || Body.FlinchStartedS > Body.ElapsedS)
	{
		return 1.0;
	}
	// Weak at the moment of the hit, back to full strength in a straight line.
	const double Recovered = Body.Tuning.Reactions.FlinchRecoveryS > 0.0 ? FMath::Clamp((Body.ElapsedS - Body.FlinchStartedS) / Body.Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0) : 1.0;
	return FMath::Lerp(Body.Tuning.Reactions.FlinchWeakening, 1.0, Recovered);
}


double FSandboxBodyMuscles::KneeGiveScale(FName ChildBone) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Body.KneeGiveAmount[Side] > 0.0 && (ChildBone == Body.ThighBoneName[Side] || ChildBone == Body.CalfBoneName[Side]))
		{
			// As weak as it gets at the blow, whatever the blow, and back in a straight line over a time that grows with the
			// blow. (Weak by a share that grew with the blow, for one time, a blow of 40 N*s bent the knee 11 degrees for
			// 7 without it: a straight leg that is only half weak still carries the body.)
			// (Kept weak through the first half of that time and brought back over the second, a blow of 40 N*s bent the knee
			// 40 degrees for 28, but a kick of 39 N*s at the back of the knee then took three or four steps where it takes
			// two, another way with every length of the time, and once with a command jump of 513 N*m: not kept.)
			const double LastsS = Body.Tuning.Reactions.KneeGiveS * Body.KneeGiveAmount[Side];
			const double Left = LastsS > 0.0 ? FMath::Clamp(1.0 - (Body.ElapsedS - Body.KneeGiveS[Side]) / LastsS, 0.0, 1.0) : 0.0;
			if (Left > 0.0)
			{
				// (Decision 441, reactions.knee_give_hip: the hip takes that share of it.)
				const double Share = ChildBone == Body.ThighBoneName[Side] ? Body.Tuning.Reactions.KneeGiveHip : 1.0;
				return 1.0 - Left * (1.0 - Body.Tuning.Reactions.KneeGiveWeakening) * Share;
			}
		}
	}
	return 1.0;
}


double FSandboxBodyMuscles::HeadOffTargetDeg() const
{
	// The head's turn seen from the chest, as the simulation has it, against the same in the target pose Physics Control has cached
	// (cached only once it has been updated). A head hung or turned by the pose, the gaze or a flinch is on its target: 0.
	const FSandboxSensedBody* Head = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Head) : nullptr;
	const FSandboxSensedBody* Chest = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Chest) : nullptr;
	if (!Body.bStarted || !Body.Control || Body.ElapsedS <= 0.0 || !Body.bTargetsCached || !Head || !Chest || !Head->IsValidBodyInstance() || !Chest->IsValidBodyInstance())
	{
		return 0.0;
	}
	const FQuat Asked = Body.Control->GetCachedBoneTransform(Body.Mesh, Body.Tuning.Rig.Chest).GetRotation().Inverse() * Body.Control->GetCachedBoneTransform(Body.Mesh, Body.Tuning.Rig.Head).GetRotation();
	const FQuat Now = Chest->GetUnrealWorldTransform().GetRotation().Inverse() * Head->GetUnrealWorldTransform().GetRotation();
	return FMath::RadiansToDegrees(Asked.AngularDistance(Now));
}


void FSandboxBodyMuscles::AddPushes(double SubstepS)
{
	// The solver's own contact points with their own impulses: a contact event has the nearest point of a contact with the
	// impulse of all of it, 8.6 cm from where the floor's push on a standing body goes through.
	const UWorld* World = Body.GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!Body.bStarted || !Body.Mesh || !Solver || !Solver->GetEvolution() || SubstepS <= 0.0)
	{
		return;
	}
	PushImpulseNs.SetNumZeroed(Body.Mesh->Bodies.Num());
	PushMomentNsCm.SetNumZeroed(Body.Mesh->Bodies.Num());
	PushSizeNs.SetNumZeroed(Body.Mesh->Bodies.Num());
	TMap<const Chaos::FGeometryParticleHandle*, int32, TInlineSetAllocator<64>> Own;
	for (int32 Index = 0; Index < Body.Mesh->Bodies.Num(); ++Index)
	{
		const FBodyInstance* SensedBody = Body.Mesh->Bodies[Index];
		if (SensedBody && SensedBody->GetPhysicsActor())
		{
			Own.Add(SensedBody->GetPhysicsActor()->GetHandle_LowLevel(), Index);
		}
	}
	for (const Chaos::FPBDCollisionConstraintHandle* Handle : Solver->GetEvolution()->GetCollisionConstraints().GetConstraintHandles())
	{
		const Chaos::FPBDCollisionConstraint& Contact = Handle->GetContact();
		const Chaos::FGeometryParticleHandle* First = Contact.GetParticle0();
		const Chaos::FGeometryParticleHandle* Second = Contact.GetParticle1();
		const int32* FirstIndex = Own.Find(First);
		const int32* SecondIndex = Own.Find(Second);
		if (!Contact.IsEnabled() || (FirstIndex != nullptr) == (SecondIndex != nullptr))
		{
			continue;
		}
		// The world: what does not move under physics.
		const Chaos::FConstGenericParticleHandle Other(FirstIndex ? Second : First);
		if (Other->IsDynamic())
		{
			continue;
		}
		const int32 Index = FirstIndex ? *FirstIndex : *SecondIndex;
		// Away from the other body, toward ours.
		const FVector Away = FVector(Contact.CalculateWorldContactNormal()) * (FirstIndex ? 1.0 : -1.0);
		for (int32 PointIndex = 0; PointIndex < Contact.NumManifoldPoints(); ++PointIndex)
		{
			if (!Contact.IsManifoldPointActive(PointIndex))
			{
				continue;
			}
			const Chaos::FManifoldPointResult& Result = Contact.GetManifoldPointResult(PointIndex);
			FVector ImpulseNs = (FVector(Result.NetImpulse) + FVector(Result.NetPushOut) / SubstepS) * 0.01;
			if ((ImpulseNs | Away) < 0.0)
			{
				ImpulseNs = -ImpulseNs;
			}
			const FVector Point = Contact.GetShapeWorldTransform0().TransformPositionNoScale(FVector(Contact.GetManifoldPoint(PointIndex).ContactPoint.ShapeContactPoints[0]));
			const double Size = ImpulseNs.Size();
			PushImpulseNs[Index] += ImpulseNs;
			PushMomentNsCm[Index] += Point * Size;
			PushSizeNs[Index] += Size;
		}
	}
}


void FSandboxBodyMuscles::StartCollectingPushes()
{
	const UWorld* World = Body.GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	if (Chaos::FPhysicsSolver* Solver = Scene && !PushHandle.IsValid() ? Scene->GetSolver() : nullptr)
	{
		PushHandle = Solver->AddPostAdvanceCallback(FSolverPostAdvance::FDelegate::CreateWeakLambda(&Body, [this](Chaos::FReal SubstepS) { AddPushes(SubstepS); }));
	}
}


void FSandboxBodyMuscles::StopCollectingPushes()
{
	const UWorld* World = Body.GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	if (Chaos::FPhysicsSolver* Solver = Scene && PushHandle.IsValid() ? Scene->GetSolver() : nullptr)
	{
		Solver->RemovePostAdvanceCallback(PushHandle);
	}
	PushHandle.Reset();
}


void FSandboxBodyMuscles::ApplySurface()
{
	if (bSurfaceApplied && AppliedSurface == Body.Tuning.Surface)
	{
		return;
	}
	const auto Write = [this](TObjectPtr<UPhysicalMaterial>& Material, const TCHAR* Name, double Friction)
	{
		if (!Material)
		{
			Material = NewObject<UPhysicalMaterial>(&Body, MakeUniqueObjectName(&Body, UPhysicalMaterial::StaticClass(), Name), RF_Transient);
		}
		Material->Friction = static_cast<float>(Friction);
		Material->Restitution = static_cast<float>(Body.Tuning.Surface.Restitution);
		Material->FrictionCombineMode = static_cast<EFrictionCombineMode::Type>(FMath::RoundToInt32(Body.Tuning.Surface.FrictionCombine));
		Material->RestitutionCombineMode = static_cast<EFrictionCombineMode::Type>(FMath::RoundToInt32(Body.Tuning.Surface.RestitutionCombine));
		Material->bOverrideFrictionCombineMode = true;
		Material->bOverrideRestitutionCombineMode = true;
		// The solver has its own copy of a material, made when the material is first asked for and brought up to
		// date only by this call (the editor makes it after a property was edited; nothing does at run time).
		FChaosEngineInterface::UpdateMaterial(Material->GetPhysicsMaterial(), Material);
	};
	Write(Body.SurfaceMaterial, TEXT("SandboxBodySurface"), Body.Tuning.Surface.Friction);
	Write(Body.FeetSurfaceMaterial, TEXT("SandboxFeetSurface"), Body.Tuning.Surface.FeetFriction);

	for (FBodyInstance* SensedBody : Body.Mesh->Bodies)
	{
		if (!SensedBody || !SensedBody->IsValidBodyInstance())
		{
			continue;
		}
		const FName Bone = Body.Mesh->GetBoneName(SensedBody->InstanceBoneIndex);
		UPhysicalMaterial* Material = Body.IsFootBone(Bone) ? Body.FeetSurfaceMaterial : Body.SurfaceMaterial;
		if (SensedBody->GetPhysMaterialOverride() != Material)
		{
			SensedBody->SetPhysMaterialOverride(Material);
		}
	}
	AppliedSurface = Body.Tuning.Surface;
	bSurfaceApplied = true;
}

