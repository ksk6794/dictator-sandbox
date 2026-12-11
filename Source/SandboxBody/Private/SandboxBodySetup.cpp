#include "SandboxBodySetup.h"
#include "SandboxBodyController.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyGaze.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxStir.h"
#include "Behaviours/SandboxPerception.h"
#include "Behaviours/SandboxStrategies.h"
#include "Behaviours/SandboxRegroup.h"
#include "Behaviours/SandboxStepper.h"
#include "Behaviours/SandboxFallBlend.h"
#include "Behaviours/SandboxPullWalk.h"
#include "Behaviours/SandboxCarryAim.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxStayDown.h"
#include "Behaviours/SandboxFear.h"
#include "Behaviours/SandboxHeldArms.h"
#include "Behaviours/SandboxStruggle.h"
#include "Behaviours/SandboxOffer.h"
#include "Behaviours/SandboxCoverPalms.h"
#include "Behaviours/SandboxKnockdownFace.h"
#include "Behaviours/SandboxArmPull.h"
#include "SandboxBodyShared.h"
#include "Behaviours/SandboxHurtTrunk.h"
#include "Behaviours/SandboxHurtLeg.h"
#include "Behaviours/SandboxHoldHand.h"
#include "Behaviours/SandboxBellyHold.h"
#include "Behaviours/SandboxFaceHold.h"
#include "Behaviours/SandboxDownLimbs.h"
#include "Behaviours/SandboxLieRest.h"
#include "Behaviours/SandboxIdleLife.h"
#include "Behaviours/SandboxHeadLevel.h"
#include "Behaviours/SandboxVary.h"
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

using SandboxBodyShared::MuscleSet;
using SandboxBodyShared::AssistSet;

bool FSandboxBodySetup::StartBody(USkeletalMeshComponent* InMesh, const FSandboxParamStore& InParams, FString& OutError)
{
	if (Body.bStarted)
	{
		OutError = TEXT("The body controller is already started");
		return false;
	}
	if (!InMesh || InMesh->Bodies.Num() == 0)
	{
		OutError = TEXT("The body controller needs a skeletal mesh with physics bodies");
		return false;
	}
	FSandboxBodyTuning InTuning;
	if (!FSandboxBodyTuning::FromParams(InParams, FSandboxBodyTuning::StateName(ESandboxBodyState::Standing), InTuning, OutError))
	{
		return false;
	}

	// A body whose head is a body of its own on top of the one the rig names (the neck's): that one carries the head
	// (rig.head_if_own; none names nothing). The rig as the files have it is kept, to tell a change of the files from this.
	Body.TunedRig = InTuning.Rig;
	if (!InTuning.Rig.HeadIfOwn.IsNone() && InTuning.Rig.HeadIfOwn != InTuning.Rig.Head)
	{
		const FBodyInstance* OwnHead = InMesh->GetBodyInstance(InTuning.Rig.HeadIfOwn);
		const FReferenceSkeleton& Skeleton = InMesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 OwnIndex = Skeleton.FindBoneIndex(InTuning.Rig.HeadIfOwn);
		const int32 NeckIndex = Skeleton.FindBoneIndex(InTuning.Rig.Head);
		if (OwnHead && OwnHead->IsValidBodyInstance() && InMesh->GetBoneName(OwnHead->InstanceBoneIndex) == InTuning.Rig.HeadIfOwn &&
			OwnIndex != INDEX_NONE && NeckIndex != INDEX_NONE && Skeleton.BoneIsChildOf(OwnIndex, NeckIndex))
		{
			InTuning.Rig.Head = InTuning.Rig.HeadIfOwn;
		}
	}

	const TPair<FName, USandboxBodyController::EAssistSlot> AssistBones[] = {
		{ InTuning.Rig.Pelvis, USandboxBodyController::EAssistSlot::Pelvis },
		{ InTuning.Rig.Chest, USandboxBodyController::EAssistSlot::Chest },
		{ InTuning.Rig.Head, USandboxBodyController::EAssistSlot::Head },
		{ InTuning.Rig.FootLeft, USandboxBodyController::EAssistSlot::Feet },
		{ InTuning.Rig.FootRight, USandboxBodyController::EAssistSlot::Feet } };
	for (const TPair<FName, USandboxBodyController::EAssistSlot>& Entry : AssistBones)
	{
		const FBodyInstance* SensedBody = InMesh->GetBodyInstance(Entry.Key);
		if (!SensedBody || !SensedBody->IsValidBodyInstance() || InMesh->GetBoneName(SensedBody->InstanceBoneIndex) != Entry.Key)
		{
			OutError = FString::Printf(TEXT("Rig bone '%s' has no body in the physics asset"), *Entry.Key.ToString());
			return false;
		}
	}

	Body.Mesh = InMesh;
	Body.BoneTable.Build(Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	// A slot for every body, read now and again at every tick (AQ-9).
	Body.Sense.Sample(*Body.Mesh);
	Body.Tuning = InTuning;

	// The Physics Control component is ticked by hand from TickComponent, never by the engine.
	Body.Control = NewObject<UPhysicsControlComponent>(Body.GetOwner(), TEXT("PhysicsControl"));
	Body.Control->PrimaryComponentTick.bStartWithTickEnabled = false;
	Body.Control->SetupAttachment(Body.Mesh);
	Body.Control->RegisterComponent();
	Body.Control->SetComponentTickEnabled(false);

	// Muscles: one control per rigid joint, in physics-asset order.
	for (const FConstraintInstance* Joint : Body.Mesh->Constraints)
	{
		if (!Joint ||
			Joint->GetLinearXMotion() != LCM_Locked || Joint->GetLinearYMotion() != LCM_Locked || Joint->GetLinearZMotion() != LCM_Locked)
		{
			continue;
		}
		const FName Child = Joint->GetChildBoneName();
		const FName Parent = Joint->GetParentBoneName();
		if (!Body.Mesh->GetBodyInstance(Child) || !Body.Mesh->GetBodyInstance(Parent))
		{
			continue;
		}

		USandboxBodyController::FMuscle Muscle;
		Muscle.Control = FName(*FString::Printf(TEXT("Muscle_%s"), *Child.ToString()));
		Muscle.ParentBone = Parent;
		Muscle.ChildBone = Child;
		Muscle.Group = Body.BoneTable.GroupOf(Child);
		Muscle.JointKind = FSandboxBodyTuning::JointKindOf(Child);
		{
			const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
			const int32 ParentIndex = Skeleton.FindBoneIndex(Parent);
			const int32 ChildIndex = Skeleton.FindBoneIndex(Child);
			if (ParentIndex != INDEX_NONE && ChildIndex != INDEX_NONE)
			{
				Muscle.ReferenceRelative = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ParentIndex).GetRotation().Inverse() *
					FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ChildIndex).GetRotation();
			}
		}
		if (!Body.Control->CreateNamedControl(Muscle.Control, Body.Mesh, Parent, Body.Mesh, Child, FPhysicsControlData(), FPhysicsControlTarget(), MuscleSet))
		{
			OutError = FString::Printf(TEXT("Could not create the muscle control for joint '%s'"), *Child.ToString());
			return false;
		}
		Body.Muscles.Add(Muscle);
	}

	// Balance assist: each body is held where it is now. The mesh has not been simulated yet, so "now" is
	// the pose it was spawned in.
	for (const TPair<FName, USandboxBodyController::EAssistSlot>& Entry : AssistBones)
	{
		USandboxBodyController::FAssist Assist;
		Assist.Control = FName(*FString::Printf(TEXT("Assist_%s"), *Entry.Key.ToString()));
		Assist.Bone = Entry.Key;
		Assist.Slot = Entry.Value;
		Assist.Target = Body.Mesh->GetBodyInstance(Entry.Key)->GetUnrealWorldTransform();
		Assist.Target.SetScale3D(FVector::OneVector);
		if (Entry.Value == USandboxBodyController::EAssistSlot::Feet)
		{
			Assist.Side = Entry.Key == InTuning.Rig.FootLeft ? 0 : 1;
			Assist.StartRotation = Assist.Target.GetRotation();
		}

		// The target is the pose of the whole body; the spring itself acts at the centre of mass.
		FPhysicsControlTarget Target;
		Target.TargetPosition = Assist.Target.GetLocation();
		Target.TargetOrientation = Assist.Target.Rotator();
		Target.bApplyControlPointToTarget = true;
		if (!Body.Control->CreateNamedControl(Assist.Control, nullptr, NAME_None, Body.Mesh, Assist.Bone, FPhysicsControlData(), Target, AssistSet))
		{
			OutError = FString::Printf(TEXT("Could not create the assist control for '%s'"), *Assist.Bone.ToString());
			return false;
		}
		Body.Assists.Add(Assist);
	}

	// The anchors of pelvis, chest and head belong to the support, not to the place of spawn: they are kept in
	// the frame of the feet's anchors, and follow it when a foot is planted elsewhere.
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
		for (USandboxBodyController::FAssist& Assist : Body.Assists)
		{
			if (Assist.Slot != USandboxBodyController::EAssistSlot::Feet)
			{
				Assist.SupportLocation = SupportRotation.UnrotateVector(Assist.Target.GetLocation() - SupportLocation);
				Assist.SupportRotation = SupportRotation.Inverse() * Assist.Target.GetRotation();
			}
		}

		// Where the centre of mass stands over the feet: what the balance strategies bring it back to.
		TArray<FSandboxBodySample> Bodies;
		FSandboxBodyProbe::SampleBodies(Body.Mesh, Bodies);
		const FVector CenterOfMass = FSandboxBodyProbe::CenterOfMass(Bodies);
		Body.ComSupportLocation = SupportRotation.UnrotateVector(CenterOfMass - SupportLocation);

		// Where the feet stand from each other: what a regrouping step brings them back to.
		FVector FootAt[2] = { SupportLocation, SupportLocation };
		for (const USandboxBodyController::FAssist& Assist : Body.Assists)
		{
			if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Assist.Side >= 0)
			{
				FootAt[Assist.Side] = Assist.Target.GetLocation();
			}
		}
		const FVector Apart = SupportRotation.UnrotateVector(FootAt[1] - FootAt[0]);
		Body.StanceRightFromLeft = FVector2D(Apart.X, Apart.Y);

		// A lean about the ankles moves each body in proportion to its height.
		Body.ComHeightCm = FMath::Max(CenterOfMass.Z - SupportLocation.Z, 1.0);
		for (USandboxBodyController::FAssist& Assist : Body.Assists)
		{
			if (Assist.Slot != USandboxBodyController::EAssistSlot::Feet)
			{
				Assist.LeanFactor = (Assist.Target.GetLocation().Z - SupportLocation.Z) / Body.ComHeightCm;
			}
		}
	}

	// The legs the strategies turn: each foot, and the thigh two bones above it.
	{
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FName Feet[2] = { InTuning.Rig.FootLeft, InTuning.Rig.FootRight };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			Body.FootBoneName[Side] = Feet[Side];
			Body.ToeBoneName[Side] = NAME_None;
			for (const FConstraintInstance* Joint : Body.Mesh->Constraints)
			{
				if (Joint && Joint->GetParentBoneName() == Feet[Side])
				{
					Body.ToeBoneName[Side] = Joint->GetChildBoneName();
				}
			}
			Body.FootBoneIndex[Side] = Skeleton.FindBoneIndex(Feet[Side]);
			const int32 Calf = Body.FootBoneIndex[Side] != INDEX_NONE ? Skeleton.GetParentIndex(Body.FootBoneIndex[Side]) : INDEX_NONE;
			Body.ThighBoneIndex[Side] = Calf != INDEX_NONE ? Skeleton.GetParentIndex(Calf) : INDEX_NONE;
			Body.ThighBoneName[Side] = Body.ThighBoneIndex[Side] != INDEX_NONE ? Skeleton.GetBoneName(Body.ThighBoneIndex[Side]) : NAME_None;
			Body.CalfBoneName[Side] = Calf != INDEX_NONE ? Skeleton.GetBoneName(Calf) : NAME_None;
			if (Body.ThighBoneIndex[Side] == INDEX_NONE || !Body.Mesh->GetBodyInstance(Body.ThighBoneName[Side]))
			{
				OutError = FString::Printf(TEXT("Foot '%s' is not the end of a leg with a thigh body"), *Feet[Side].ToString());
				return false;
			}
			// How long the leg is, for a pelvis that has to stay within reach of a planted foot.
			const FVector Hip = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Body.ThighBoneIndex[Side]).GetLocation();
			const FVector Knee = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Calf).GetLocation();
			const FVector Ankle = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Body.FootBoneIndex[Side]).GetLocation();
			Body.HipReferenceCs[Side] = Hip;
			Body.LegLengthCm[Side] = FVector::Dist(Hip, Knee) + FVector::Dist(Knee, Ankle);
			// How high the bone stands over the floor when the foot is flat on it, as spawned.
			TArray<FVector2D> Sole;
			const double SoleZ = FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Feet[Side] }, InTuning.Balance.SoleToleranceCm, Sole);
			const FSandboxSensedBody* FootBody = Body.SenseBody(Feet[Side]);
			Body.FootStandHeightCm[Side] = FootBody && Sole.Num() > 0 ? FootBody->GetUnrealWorldTransform().GetLocation().Z - SoleZ : 0.0;
		}
	}

	// Reference values for the assist-load estimate.
	double TotalMassKg = 0.0;
	for (const FBodyInstance* SensedBody : Body.Mesh->Bodies)
	{
		if (SensedBody && SensedBody->IsValidBodyInstance())
		{
			TotalMassKg += SensedBody->GetBodyMass();
		}
	}
	const double GravityMps2 = Body.GetWorld() ? FMath::Abs(Body.GetWorld()->GetGravityZ()) * 0.01 : 9.8;
	Body.WeightN = TotalMassKg * GravityMps2;
	Body.StandingComHeightM = FMath::Max((Body.Mesh->GetSkeletalCenterOfMass().Z - Body.Mesh->GetComponentLocation().Z) * 0.01, 0.01);

	// The sense of balance: what the floor pushes on each body with is collected from the contact events.
	Body.GravityCmS2 = GravityMps2 * 100.0;
	Body.Sense.SupportImpulseNs.Init(FVector::ZeroVector, Body.Mesh->Bodies.Num());
	Body.Sense.SupportStepS = 0.0;
	Body.LastSupportHeightCm = Body.Mesh->GetComponentLocation().Z;
	Body.Sense.Balance = FSandboxBalanceView();
	Body.StartSpace = Body.Mesh->GetComponentTransform();
	Body.StartSpace.SetScale3D(FVector::OneVector);

	// AQ-11: every behaviour begins anew, made only if its switch is on (or always, where its state is read by others), before the
	// first push of the tuning and the first pose, which read them.
	Body.Behaviours.Reset();
	Body.Stir = nullptr;
	Body.Vary = nullptr;
	Body.ArmSwing = nullptr;
	Body.HeadLevel = nullptr;
	Body.IdleLife = nullptr;
	Body.LieRest = nullptr;
	Body.SupineArms = nullptr;
	Body.ProneLegs = nullptr;
	Body.FaceHold = nullptr;
	Body.BellyHold = nullptr;
	Body.HoldHand = nullptr;
	Body.HurtLeg = nullptr;
	Body.HurtTrunk = nullptr;
	Body.ArmPull = nullptr;
	Body.KnockdownFace = nullptr;
	Body.CoverPalms = nullptr;
	Body.Offer = nullptr;
	Body.Struggle = nullptr;
	Body.HeldArms = nullptr;
	Body.Fear = nullptr;
	Body.StayDown = nullptr;
	Body.Cover = nullptr;
	Body.FallRunner = nullptr;
	Body.TablePalms = nullptr;
	Body.GetUpRunner = nullptr;
	Body.CarryAim = nullptr;
	Body.PullWalker = nullptr;
	Body.FallBlend = nullptr;
	Body.Stepper = nullptr;
	Body.Regroup = nullptr;
	Body.Strategies = nullptr;
	Body.Perceiver = nullptr;
	MakeBehaviours(true);
	Body.PartBodyMuscles->PushTuningToControls();

	// The chain the weight is worked out along: every body after the one it hangs on.
	Body.WeightBodies.Reset();
	Body.WeightBodies.AddDefaulted_GetRef().Bone = InTuning.Rig.Pelvis;
	for (bool bAdded = true; bAdded;)
	{
		bAdded = false;
		for (int32 Index = 0; Index < Body.Muscles.Num(); ++Index)
		{
			const USandboxBodyController::FMuscle& Each = Body.Muscles[Index];
			const int32 Parent = Body.WeightBodies.IndexOfByPredicate([&Each](const USandboxBodyController::FWeightBody& SensedBody) { return SensedBody.Bone == Each.ParentBone; });
			if (Parent != INDEX_NONE && !Body.WeightBodies.ContainsByPredicate([&Each](const USandboxBodyController::FWeightBody& SensedBody) { return SensedBody.Bone == Each.ChildBone; }))
			{
				USandboxBodyController::FWeightBody& SensedBody = Body.WeightBodies.AddDefaulted_GetRef();
				SensedBody.Bone = Each.ChildBone;
				SensedBody.Parent = Parent;
				SensedBody.Muscle = Index;
				bAdded = true;
			}
		}
	}

	// The target pose: joint angles from the tuning, evaluated by the mesh's animation instance.
	if (!Body.PoseRig.Init(Body.Mesh, OutError))
	{
		return false;
	}
	{
		TArray<FSandboxPoseBone> Bones;
		if (!Body.PoseRig.Build(Body.Tuning.Poses.Stance, Bones, OutError))
		{
			return false;
		}
	}
	Body.PartBodyPose->ApplyPose();

	Body.FingerRig.Init(Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	{
		// Where the head faces, in the head body's frame: the mesh faces +y in its reference pose (N5).
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 HeadIndex = Skeleton.FindBoneIndex(Body.Tuning.Rig.Head);
		if (HeadIndex != INDEX_NONE)
		{
			const FTransform HeadRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, HeadIndex);
			Body.HeadForwardLocal = HeadRef.GetRotation().UnrotateVector(FVector::YAxisVector);
		}
		// The gaze turns the joint of the bone that carries the head (neck_01 in the NPC's asset), seen from the chest.
		const int32 NeckIndex = Skeleton.FindBoneIndex(Body.TunedRig.Head);
		const int32 ChestIndex = Skeleton.FindBoneIndex(Body.Tuning.Rig.Chest);
		if (NeckIndex != INDEX_NONE && ChestIndex != INDEX_NONE)
		{
			Body.NeckRefRotation = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, NeckIndex).GetRotation();
			Body.ChestRefRotation = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ChestIndex).GetRotation();
			Body.NeckMeshIndex = NeckIndex;
		}
	}

	// The idle's motion, for the bones the muscles of trunk, neck and arms take their targets from: each such
	// joint's own bone and the bones between it and the body it hangs on.
	Body.IdleMotion = FSandboxIdleMotion();
	if (!Body.Tuning.Poses.IdleAnimation.IsEmpty())
	{
		const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Body.Tuning.Poses.IdleAnimation);
		if (!Clip)
		{
			OutError = FString::Printf(TEXT("poses.idle.animation: no animation at '%s' (the engine's mannequin comes with Tools\\fetch-stock-content.ps1)"),
				*Body.Tuning.Poses.IdleAnimation);
			return false;
		}
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		TArray<int32> Bones;
		for (const USandboxBodyController::FMuscle& Muscle : Body.Muscles)
		{
			if (Muscle.Group == ESandboxMuscleGroup::Legs)
			{
				continue;
			}
			const int32 Stop = Skeleton.FindBoneIndex(Muscle.ParentBone);
			for (int32 Bone = Skeleton.FindBoneIndex(Muscle.ChildBone); Bone != INDEX_NONE && Bone != Stop; Bone = Skeleton.GetParentIndex(Bone))
			{
				Bones.AddUnique(Bone);
			}
		}
		if (!Body.IdleMotion.Load(Clip, Body.Mesh, Bones, Body.Tuning.Rig.Pelvis, OutError))
		{
			return false;
		}
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: idle motion from '%s', %d bones, a loop of %.2f s"),
			*Body.Tuning.Poses.IdleAnimation, Body.IdleMotion.GetBoneCount(), Body.IdleMotion.GetPeriodS());
	}
	Body.IdleShare = 0.0;
	Body.IdleSwayCm = FVector2D::ZeroVector;
	Body.HoldLookSinceS = -1.0;
	Body.bHoldLookAtHand = false;
	Body.RiseHitPace = 1.0;
	Body.bRiseHitTold = false;
	Body.FallSwingSide = -1;
	Body.bFallFromFeet = false;
	Body.ProneTurnSide = 0;
	Body.ProneTurnDraws = 0;
	Body.LeadTripSumNs = 0.0;
	Body.LeadTripLastS = -1.0e9;
	Body.LeadTripStartS = -1.0e9;
	Body.LookThingComesMps = 0.0;
	Body.LookThingComesS = -1.0e9;
	Body.LookThingComesStartS = -1.0e9;
	Body.DownThingS = -1.0e9;
	Body.PullFootSide = -1;
	Body.PullFootDueS = -1.0;
	Body.PullFootPulledSide = -1;
	Body.PullFootPulledS = -1.0;
	Body.bLookBlowDown = false;
	Body.bLookBlowNextDown = false;
	Body.bLookBlowLying = false;
	Body.bLeadTripped = false;
	Body.bLeadTripDue = false;
	Body.bFallStep = false;
	Body.bFallStepTried = false;
	Body.bFallStepMirror = false;
	Body.FallStepShare = 0.0;
	Body.FallStepDraws = 0;

	// A foot the pose places is never turned beyond its ankle's range.
	if (USandboxAnimInstance* Animation = Body.AnimInstance())
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FSandboxJointLimits Limits;
			if (Body.FootBoneIndex[Side] != INDEX_NONE && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Body.FootBoneName[Side], Limits))
			{
				Animation->SetLimbEndLimits(Body.FootBoneIndex[Side], Limits);
			}
		}
	}

	// A body under control never sleeps. A standing character is still enough for the solver to put its
	// island to sleep, and the next tick woke it again: one substep in six it was frozen, with no gravity,
	// no contacts and no contact events, so the feet seemed to carry five sixths of the weight. A body that
	// has to sense its balance and answer a touch at once is awake for as long as it is controlled.
	for (FBodyInstance* SensedBody : Body.Mesh->Bodies)
	{
		if (SensedBody && SensedBody->IsValidBodyInstance())
		{
			FPhysicsCommand::ExecuteWrite(SensedBody->GetPhysicsActor(), [](const FPhysicsActorHandle& Actor)
			{
				Actor->GetGameThreadAPI().SetSleepType(Chaos::ESleepType::NeverSleep);
			});
		}
	}
	Body.Mesh->WakeAllRigidBodies();

	// The body learns that it was hit from its own contacts: the physics scene reports every contact of
	// these bodies after the step, with its impulse. Nothing here knows what the other body is.
	// A body of a skeletal mesh asks for contact events only when its own flag and the component's are both
	// set (FBodyInstance::BuildBodyFilterData), and the call below sets the bodies' flags alone. Without
	// the component's flag the character would hear only of bodies that ask for events themselves, as the
	// hands do, and nothing of the floor or of a prop thrown at it.
	Body.Mesh->BodyInstance.bNotifyRigidBodyCollision = true;
	Body.Mesh->SetNotifyRigidBodyCollision(true);
	Body.Mesh->OnComponentHit.AddUniqueDynamic(&Body, &USandboxBodyController::OnBodyHit);

	// Run after the mesh has evaluated its animation pose for this frame: that pose is the muscles' target.
	// AQ-20 (solver.decide_before_pose): or split around it, the decisions before the mesh's animation, so that it evaluates the pose
	// this tick asks for, and the targets' cache and the push after it (PushToSolver).
	Body.bDecidesBeforePose = Body.Tuning.Solver.DecideBeforePose > 0.5;
	if (Body.bDecidesBeforePose)
	{
		Body.Mesh->AddTickPrerequisiteComponent(&Body);
		Body.PushTick.Owner = &Body;
		Body.PushTick.TickGroup = TG_PrePhysics;
		Body.PushTick.bCanEverTick = true;
		Body.PushTick.bStartWithTickEnabled = true;
		Body.PushTick.RegisterTickFunction(Body.GetComponentLevel());
		Body.PushTick.AddPrerequisite(Body.Mesh, Body.Mesh->PrimaryComponentTick);
	}
	else
	{
		Body.AddTickPrerequisiteComponent(Body.Mesh);
	}
	Body.Params = &InParams;
	Body.ParamsRevision = InParams.GetRevision();
	Body.States.Start(0.0);
	Body.bStarted = true;
	Body.PartBodyClips->WarmClips();
	Body.PartBodyStateFlow->WarmStateTunings();

	UE_LOG(LogSandbox, Display, TEXT("SensedBody controller started: %d muscles, %d assist controls, %.1f kg, centre of mass %.2f m above the origin"),
		Body.Muscles.Num(), Body.Assists.Num(), TotalMassKg, Body.StandingComHeightM);
	return true;
}


void FSandboxBodySetup::MakeBehaviours(bool bAtStart)
{
	if (!Body.Stir && Body.Tuning.Life.Stir > 0.5)
	{
		Body.Stir = static_cast<FSandboxStir*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxStir>(Body)).Get());
	}
	if (!Body.Vary && Body.Tuning.Life.Vary > 0.5)
	{
		Body.Vary = static_cast<FSandboxVary*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxVary>(Body, bAtStart)).Get());
	}
	if (!Body.ArmSwing && Body.Tuning.Life.ArmSwing > 0.0)
	{
		Body.ArmSwing = static_cast<FSandboxArmSwing*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxArmSwing>(Body)).Get());
	}
	if (!Body.HeadLevel && Body.Tuning.Life.HeadLevel > 0.0)
	{
		Body.HeadLevel = static_cast<FSandboxHeadLevel*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxHeadLevel>(Body)).Get());
	}
	if (!Body.IdleLife && (Body.Tuning.Life.IdleLook > 0.5 || Body.Tuning.Life.IdleShift > 0.5 || Body.Tuning.Life.HurtLeg > 0.5))
	{
		Body.IdleLife = static_cast<FSandboxIdleLife*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxIdleLife>(Body)).Get());
	}
	if (!Body.LieRest)
	{
		Body.LieRest = static_cast<FSandboxLieRest*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxLieRest>(Body)).Get());
	}
	if (!Body.SupineArms && (Body.Tuning.Life.SupineArms > 0.5))
	{
		Body.SupineArms = static_cast<FSandboxSupineArms*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxSupineArms>(Body)).Get());
	}
	if (!Body.ProneLegs && (Body.Tuning.Life.ProneLegs > 0.5))
	{
		Body.ProneLegs = static_cast<FSandboxProneLegs*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxProneLegs>(Body)).Get());
	}
	if (!Body.FaceHold)
	{
		Body.FaceHold = static_cast<FSandboxFaceHold*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxFaceHold>(Body)).Get());
	}
	if (!Body.BellyHold)
	{
		Body.BellyHold = static_cast<FSandboxBellyHold*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxBellyHold>(Body)).Get());
	}
	if (!Body.HoldHand)
	{
		Body.HoldHand = static_cast<FSandboxHoldHand*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxHoldHand>(Body)).Get());
	}
	if (!Body.HurtLeg)
	{
		Body.HurtLeg = static_cast<FSandboxHurtLeg*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxHurtLeg>(Body)).Get());
	}
	if (!Body.HurtTrunk)
	{
		Body.HurtTrunk = static_cast<FSandboxHurtTrunk*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxHurtTrunk>(Body)).Get());
	}
	if (!Body.ArmPull)
	{
		Body.ArmPull = static_cast<FSandboxArmPull*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxArmPull>(Body)).Get());
	}
	if (!Body.KnockdownFace)
	{
		Body.KnockdownFace = static_cast<FSandboxKnockdownFace*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxKnockdownFace>(Body)).Get());
	}
	if (!Body.CoverPalms)
	{
		Body.CoverPalms = static_cast<FSandboxCoverPalms*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxCoverPalms>(Body)).Get());
	}
	if (!Body.Offer)
	{
		Body.Offer = static_cast<FSandboxOffer*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxOffer>(Body)).Get());
	}
	if (!Body.Struggle)
	{
		Body.Struggle = static_cast<FSandboxStruggle*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxStruggle>(Body)).Get());
	}
	if (!Body.HeldArms)
	{
		Body.HeldArms = static_cast<FSandboxHeldArms*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxHeldArms>(Body)).Get());
	}
	if (!Body.Fear)
	{
		Body.Fear = static_cast<FSandboxFear*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxFear>(Body)).Get());
	}
	if (!Body.StayDown)
	{
		Body.StayDown = static_cast<FSandboxStayDown*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxStayDown>(Body)).Get());
	}
	if (!Body.Cover)
	{
		Body.Cover = static_cast<FSandboxCover*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxCover>(Body)).Get());
	}
	if (!Body.FallRunner)
	{
		Body.FallRunner = static_cast<FSandboxFall*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxFall>(Body)).Get());
	}
	if (!Body.TablePalms)
	{
		Body.TablePalms = static_cast<FSandboxTablePalms*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxTablePalms>(Body)).Get());
	}
	if (!Body.GetUpRunner)
	{
		Body.GetUpRunner = static_cast<FSandboxGetUp*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxGetUp>(Body)).Get());
	}
	if (!Body.CarryAim)
	{
		Body.CarryAim = static_cast<FSandboxCarryAim*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxCarryAim>(Body)).Get());
	}
	if (!Body.PullWalker)
	{
		Body.PullWalker = static_cast<FSandboxPullWalk*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxPullWalk>(Body)).Get());
	}
	if (!Body.FallBlend)
	{
		Body.FallBlend = static_cast<FSandboxFallBlend*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxFallBlend>(Body)).Get());
	}
	if (!Body.Stepper)
	{
		Body.Stepper = static_cast<FSandboxStepper*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxStepper>(Body)).Get());
	}
	if (!Body.Regroup)
	{
		Body.Regroup = static_cast<FSandboxRegroup*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxRegroup>(Body)).Get());
	}
	if (!Body.Strategies)
	{
		Body.Strategies = static_cast<FSandboxStrategies*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxStrategies>(Body)).Get());
	}
	if (!Body.Perceiver)
	{
		Body.Perceiver = static_cast<FSandboxPerception*>(Body.Behaviours.Add_GetRef(MakeUnique<FSandboxPerception>(Body)).Get());
	}
	// AQ-12: the strength's layers, in the order the push has always laid them (a cover's muscles first; the lie rest's and the
	// supine arms' less by its share; the offered arm's; the struggle's last). Made again with the behaviours, so a layer made later
	// by its switch takes its own place.
	const FSandboxBodyBehaviour* const InOrder[] = { Body.Cover, Body.LieRest, Body.SupineArms, Body.Offer, Body.Struggle };
	Body.ShapeLayers.Reset();
	for (const FSandboxBodyBehaviour* Layer : InOrder)
	{
		if (Layer)
		{
			Body.ShapeLayers.Add(Layer);
		}
	}
}

