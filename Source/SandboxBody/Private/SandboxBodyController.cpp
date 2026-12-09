#include "SandboxBodyController.h"

#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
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

namespace
{
	/** A log at twice its limit cut to its latest Limit entries, before an entry is added (SetLogLimit; 0 keeps all). */
	template <typename T>
	void KeepLatest(TArray<T>& Log, int32 Limit)
	{
		if (Limit > 0 && Log.Num() >= 2 * Limit)
		{
			Log.RemoveAt(0, Log.Num() - Limit, EAllowShrinking::No);
		}
	}

	const FName MuscleSet(TEXT("Muscles"));
	const FName AssistSet(TEXT("Assist"));

	// Physical units into the engine's (SandboxUnits).
	using SandboxUnits::ChaosAngularDriveDampingScale;
	using SandboxUnits::ChaosAngularDriveStiffnessScale;
	using SandboxUnits::StrengthForSpring;
	using SandboxUnits::TorqueToUnreal;

	// Whether a limb's holder places the limb itself (a scenario's target, the fall's, the steps', the guard's, the palm's): its
	// target is the limb's, and the struggle, the offer and the held arm leave it alone. (Balance claims only the legs.)
	bool PlacesLimbItself(ESandboxLimbUser Holder)
	{
		return Holder == ESandboxLimbUser::Script || Holder == ESandboxLimbUser::Fall || Holder == ESandboxLimbUser::Balance ||
			Holder == ESandboxLimbUser::Guard || Holder == ESandboxLimbUser::Palm;
	}

	// Lays a bone's turn on a list of turns: after the one already there (the product normalised), or as a new entry, normalised
	// first only where the caller asks.
	void MergeTurn(TArray<FSandboxPoseTurn>& Turns, int32 Bone, const FQuat& Turn, bool bNormaliseNew = false)
	{
		if (FSandboxPoseTurn* Existing = Turns.FindByPredicate([Bone](const FSandboxPoseTurn& Each) { return Each.MeshBoneIndex == Bone; }))
		{
			Existing->Turn = (Existing->Turn * Turn).GetNormalized();
		}
		else
		{
			Turns.Add(FSandboxPoseTurn{ Bone, bNormaliseNew ? Turn.GetNormalized() : Turn });
		}
	}

	// The plank, measured (read only): the feet carry the body (0.8 of its weight) while its centre of mass is 5 cm or more outside
	// them, so the world holds it up.
	bool IsPlank(const FSandboxBalanceView& Balance, double WeightN)
	{
		return Balance.bValid && Balance.IsSupported() && WeightN > 0.0 &&
			Balance.FootForceN[0] + Balance.FootForceN[1] >= 0.8 * WeightN && Balance.CenterOfMassMarginCm < -5.0;
	}

	/** The arm's length from the reference pose (shoulder to elbow to wrist), cm; 0 without the bones. */
	double ReferenceArmCm(const FReferenceSkeleton& Skeleton, FName Hand)
	{
		const int32 End = Skeleton.FindBoneIndex(Hand);
		const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
		const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
		if (Root == INDEX_NONE)
		{
			return 0.0;
		}
		const FVector Shoulder = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Root).GetLocation();
		const FVector Elbow = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Middle).GetLocation();
		const FVector Wrist = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, End).GetLocation();
		return FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist);
	}
}

USandboxBodyController::USandboxBodyController()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

// A tolerance that takes in every corner of a sole, however the foot is tilted (FSandboxBodyProbe::SupportPolygon).
static constexpr double WholeSoleToleranceCm = 30.0;

USandboxAnimInstance* USandboxBodyController::AnimInstance() const
{
	// A stale weak pointer reads null, so a new instance at the address of a destroyed one is cast again.
	UAnimInstance* Now = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (Now != AnimSeen.Get())
	{
		AnimSeen = Now;
		AnimCast = Cast<USandboxAnimInstance>(Now);
	}
	return Now ? AnimCast.Get() : nullptr;
}

void USandboxBodyController::OnUnregister()
{
	if (Mesh)
	{
		Mesh->OnComponentHit.RemoveDynamic(this, &USandboxBodyController::OnBodyHit);
	}
	ReleaseIslandRefresh();
	StopCollectingPushes();
	Super::OnUnregister();
}

const FSandboxAssistTuning& USandboxBodyController::AssistTuning(EAssistSlot Slot) const
{
	switch (Slot)
	{
	case EAssistSlot::Chest: return Tuning.Chest;
	case EAssistSlot::Head: return Tuning.Head;
	case EAssistSlot::Feet: return Tuning.Feet;
	default: return Tuning.Pelvis;
	}
}

bool USandboxBodyController::Start(USkeletalMeshComponent* InMesh, const FSandboxParamStore& InParams, FString& OutError)
{
	if (bStarted)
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
	TunedRig = InTuning.Rig;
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

	const TPair<FName, EAssistSlot> AssistBones[] = {
		{ InTuning.Rig.Pelvis, EAssistSlot::Pelvis },
		{ InTuning.Rig.Chest, EAssistSlot::Chest },
		{ InTuning.Rig.Head, EAssistSlot::Head },
		{ InTuning.Rig.FootLeft, EAssistSlot::Feet },
		{ InTuning.Rig.FootRight, EAssistSlot::Feet } };
	for (const TPair<FName, EAssistSlot>& Entry : AssistBones)
	{
		const FBodyInstance* Body = InMesh->GetBodyInstance(Entry.Key);
		if (!Body || !Body->IsValidBodyInstance() || InMesh->GetBoneName(Body->InstanceBoneIndex) != Entry.Key)
		{
			OutError = FString::Printf(TEXT("Rig bone '%s' has no body in the physics asset"), *Entry.Key.ToString());
			return false;
		}
	}

	Mesh = InMesh;
	BoneTable.Build(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	// A slot for every body, read now and again at every tick (AQ-9).
	Sense.Sample(*Mesh);
	Tuning = InTuning;

	// The Physics Control component is ticked by hand from TickComponent, never by the engine.
	Control = NewObject<UPhysicsControlComponent>(GetOwner(), TEXT("PhysicsControl"));
	Control->PrimaryComponentTick.bStartWithTickEnabled = false;
	Control->SetupAttachment(Mesh);
	Control->RegisterComponent();
	Control->SetComponentTickEnabled(false);

	// Muscles: one control per rigid joint, in physics-asset order.
	for (const FConstraintInstance* Joint : Mesh->Constraints)
	{
		if (!Joint ||
			Joint->GetLinearXMotion() != LCM_Locked || Joint->GetLinearYMotion() != LCM_Locked || Joint->GetLinearZMotion() != LCM_Locked)
		{
			continue;
		}
		const FName Child = Joint->GetChildBoneName();
		const FName Parent = Joint->GetParentBoneName();
		if (!Mesh->GetBodyInstance(Child) || !Mesh->GetBodyInstance(Parent))
		{
			continue;
		}

		FMuscle Muscle;
		Muscle.Control = FName(*FString::Printf(TEXT("Muscle_%s"), *Child.ToString()));
		Muscle.ParentBone = Parent;
		Muscle.ChildBone = Child;
		Muscle.Group = BoneTable.GroupOf(Child);
		Muscle.JointKind = FSandboxBodyTuning::JointKindOf(Child);
		{
			const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
			const int32 ParentIndex = Skeleton.FindBoneIndex(Parent);
			const int32 ChildIndex = Skeleton.FindBoneIndex(Child);
			if (ParentIndex != INDEX_NONE && ChildIndex != INDEX_NONE)
			{
				Muscle.ReferenceRelative = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ParentIndex).GetRotation().Inverse() *
					FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ChildIndex).GetRotation();
			}
		}
		if (!Control->CreateNamedControl(Muscle.Control, Mesh, Parent, Mesh, Child, FPhysicsControlData(), FPhysicsControlTarget(), MuscleSet))
		{
			OutError = FString::Printf(TEXT("Could not create the muscle control for joint '%s'"), *Child.ToString());
			return false;
		}
		Muscles.Add(Muscle);
	}

	// Balance assist: each body is held where it is now. The mesh has not been simulated yet, so "now" is
	// the pose it was spawned in.
	for (const TPair<FName, EAssistSlot>& Entry : AssistBones)
	{
		FAssist Assist;
		Assist.Control = FName(*FString::Printf(TEXT("Assist_%s"), *Entry.Key.ToString()));
		Assist.Bone = Entry.Key;
		Assist.Slot = Entry.Value;
		Assist.Target = Mesh->GetBodyInstance(Entry.Key)->GetUnrealWorldTransform();
		Assist.Target.SetScale3D(FVector::OneVector);
		if (Entry.Value == EAssistSlot::Feet)
		{
			Assist.Side = Entry.Key == InTuning.Rig.FootLeft ? 0 : 1;
			Assist.StartRotation = Assist.Target.GetRotation();
		}

		// The target is the pose of the whole body; the spring itself acts at the centre of mass.
		FPhysicsControlTarget Target;
		Target.TargetPosition = Assist.Target.GetLocation();
		Target.TargetOrientation = Assist.Target.Rotator();
		Target.bApplyControlPointToTarget = true;
		if (!Control->CreateNamedControl(Assist.Control, nullptr, NAME_None, Mesh, Assist.Bone, FPhysicsControlData(), Target, AssistSet))
		{
			OutError = FString::Printf(TEXT("Could not create the assist control for '%s'"), *Assist.Bone.ToString());
			return false;
		}
		Assists.Add(Assist);
	}

	// The anchors of pelvis, chest and head belong to the support, not to the place of spawn: they are kept in
	// the frame of the feet's anchors, and follow it when a foot is planted elsewhere.
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		SupportFrame(SupportLocation, SupportRotation);
		for (FAssist& Assist : Assists)
		{
			if (Assist.Slot != EAssistSlot::Feet)
			{
				Assist.SupportLocation = SupportRotation.UnrotateVector(Assist.Target.GetLocation() - SupportLocation);
				Assist.SupportRotation = SupportRotation.Inverse() * Assist.Target.GetRotation();
			}
		}

		// Where the centre of mass stands over the feet: what the balance strategies bring it back to.
		TArray<FSandboxBodySample> Bodies;
		FSandboxBodyProbe::SampleBodies(Mesh, Bodies);
		const FVector CenterOfMass = FSandboxBodyProbe::CenterOfMass(Bodies);
		ComSupportLocation = SupportRotation.UnrotateVector(CenterOfMass - SupportLocation);

		// Where the feet stand from each other: what a regrouping step brings them back to.
		FVector FootAt[2] = { SupportLocation, SupportLocation };
		for (const FAssist& Assist : Assists)
		{
			if (Assist.Slot == EAssistSlot::Feet && Assist.Side >= 0)
			{
				FootAt[Assist.Side] = Assist.Target.GetLocation();
			}
		}
		const FVector Apart = SupportRotation.UnrotateVector(FootAt[1] - FootAt[0]);
		StanceRightFromLeft = FVector2D(Apart.X, Apart.Y);

		// A lean about the ankles moves each body in proportion to its height.
		ComHeightCm = FMath::Max(CenterOfMass.Z - SupportLocation.Z, 1.0);
		for (FAssist& Assist : Assists)
		{
			if (Assist.Slot != EAssistSlot::Feet)
			{
				Assist.LeanFactor = (Assist.Target.GetLocation().Z - SupportLocation.Z) / ComHeightCm;
			}
		}
	}

	// The legs the strategies turn: each foot, and the thigh two bones above it.
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FName Feet[2] = { InTuning.Rig.FootLeft, InTuning.Rig.FootRight };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FootBoneName[Side] = Feet[Side];
			ToeBoneName[Side] = NAME_None;
			for (const FConstraintInstance* Joint : Mesh->Constraints)
			{
				if (Joint && Joint->GetParentBoneName() == Feet[Side])
				{
					ToeBoneName[Side] = Joint->GetChildBoneName();
				}
			}
			FootBoneIndex[Side] = Skeleton.FindBoneIndex(Feet[Side]);
			const int32 Calf = FootBoneIndex[Side] != INDEX_NONE ? Skeleton.GetParentIndex(FootBoneIndex[Side]) : INDEX_NONE;
			ThighBoneIndex[Side] = Calf != INDEX_NONE ? Skeleton.GetParentIndex(Calf) : INDEX_NONE;
			ThighBoneName[Side] = ThighBoneIndex[Side] != INDEX_NONE ? Skeleton.GetBoneName(ThighBoneIndex[Side]) : NAME_None;
			CalfBoneName[Side] = Calf != INDEX_NONE ? Skeleton.GetBoneName(Calf) : NAME_None;
			if (ThighBoneIndex[Side] == INDEX_NONE || !Mesh->GetBodyInstance(ThighBoneName[Side]))
			{
				OutError = FString::Printf(TEXT("Foot '%s' is not the end of a leg with a thigh body"), *Feet[Side].ToString());
				return false;
			}
			// How long the leg is, for a pelvis that has to stay within reach of a planted foot.
			const FVector Hip = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ThighBoneIndex[Side]).GetLocation();
			const FVector Knee = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Calf).GetLocation();
			const FVector Ankle = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, FootBoneIndex[Side]).GetLocation();
			HipReferenceCs[Side] = Hip;
			LegLengthCm[Side] = FVector::Dist(Hip, Knee) + FVector::Dist(Knee, Ankle);
			// How high the bone stands over the floor when the foot is flat on it, as spawned.
			TArray<FVector2D> Sole;
			const double SoleZ = FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ Feet[Side] }, InTuning.Balance.SoleToleranceCm, Sole);
			const FSandboxSensedBody* FootBody = SenseBody(Feet[Side]);
			FootStandHeightCm[Side] = FootBody && Sole.Num() > 0 ? FootBody->GetUnrealWorldTransform().GetLocation().Z - SoleZ : 0.0;
		}
	}

	// Reference values for the assist-load estimate.
	double TotalMassKg = 0.0;
	for (const FBodyInstance* Body : Mesh->Bodies)
	{
		if (Body && Body->IsValidBodyInstance())
		{
			TotalMassKg += Body->GetBodyMass();
		}
	}
	const double GravityMps2 = GetWorld() ? FMath::Abs(GetWorld()->GetGravityZ()) * 0.01 : 9.8;
	WeightN = TotalMassKg * GravityMps2;
	StandingComHeightM = FMath::Max((Mesh->GetSkeletalCenterOfMass().Z - Mesh->GetComponentLocation().Z) * 0.01, 0.01);

	// The sense of balance: what the floor pushes on each body with is collected from the contact events.
	GravityCmS2 = GravityMps2 * 100.0;
	Sense.SupportImpulseNs.Init(FVector::ZeroVector, Mesh->Bodies.Num());
	Sense.SupportStepS = 0.0;
	LastSupportHeightCm = Mesh->GetComponentLocation().Z;
	Sense.Balance = FSandboxBalanceView();
	StartSpace = Mesh->GetComponentTransform();
	StartSpace.SetScale3D(FVector::OneVector);

	PushTuningToControls();

	// The chain the weight is worked out along: every body after the one it hangs on.
	WeightBodies.Reset();
	WeightBodies.AddDefaulted_GetRef().Bone = InTuning.Rig.Pelvis;
	for (bool bAdded = true; bAdded;)
	{
		bAdded = false;
		for (int32 Index = 0; Index < Muscles.Num(); ++Index)
		{
			const FMuscle& Each = Muscles[Index];
			const int32 Parent = WeightBodies.IndexOfByPredicate([&Each](const FWeightBody& Body) { return Body.Bone == Each.ParentBone; });
			if (Parent != INDEX_NONE && !WeightBodies.ContainsByPredicate([&Each](const FWeightBody& Body) { return Body.Bone == Each.ChildBone; }))
			{
				FWeightBody& Body = WeightBodies.AddDefaulted_GetRef();
				Body.Bone = Each.ChildBone;
				Body.Parent = Parent;
				Body.Muscle = Index;
				bAdded = true;
			}
		}
	}

	// The target pose: joint angles from the tuning, evaluated by the mesh's animation instance.
	if (!PoseRig.Init(Mesh, OutError))
	{
		return false;
	}
	{
		TArray<FSandboxPoseBone> Bones;
		if (!PoseRig.Build(Tuning.Poses.Stance, Bones, OutError))
		{
			return false;
		}
	}
	ApplyPose();

	FingerRig.Init(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton());
	{
		// Where the head faces, in the head body's frame: the mesh faces +y in its reference pose (N5).
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 HeadIndex = Skeleton.FindBoneIndex(Tuning.Rig.Head);
		if (HeadIndex != INDEX_NONE)
		{
			const FTransform HeadRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, HeadIndex);
			HeadForwardLocal = HeadRef.GetRotation().UnrotateVector(FVector::YAxisVector);
		}
		// The gaze turns the joint of the bone that carries the head (neck_01 in the NPC's asset), seen from the chest.
		const int32 NeckIndex = Skeleton.FindBoneIndex(TunedRig.Head);
		const int32 ChestIndex = Skeleton.FindBoneIndex(Tuning.Rig.Chest);
		if (NeckIndex != INDEX_NONE && ChestIndex != INDEX_NONE)
		{
			NeckRefRotation = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, NeckIndex).GetRotation();
			ChestRefRotation = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, ChestIndex).GetRotation();
			NeckMeshIndex = NeckIndex;
		}
	}

	// The idle's motion, for the bones the muscles of trunk, neck and arms take their targets from: each such
	// joint's own bone and the bones between it and the body it hangs on.
	IdleMotion = FSandboxIdleMotion();
	if (!Tuning.Poses.IdleAnimation.IsEmpty())
	{
		const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, *Tuning.Poses.IdleAnimation);
		if (!Clip)
		{
			OutError = FString::Printf(TEXT("poses.idle.animation: no animation at '%s' (the engine's mannequin comes with Tools\\fetch-stock-content.ps1)"),
				*Tuning.Poses.IdleAnimation);
			return false;
		}
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		TArray<int32> Bones;
		for (const FMuscle& Muscle : Muscles)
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
		if (!IdleMotion.Load(Clip, Mesh, Bones, Tuning.Rig.Pelvis, OutError))
		{
			return false;
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: idle motion from '%s', %d bones, a loop of %.2f s"),
			*Tuning.Poses.IdleAnimation, IdleMotion.GetBoneCount(), IdleMotion.GetPeriodS());
	}
	IdleShare = 0.0;
	IdleSwayCm = FVector2D::ZeroVector;
	StirAtLast = 0.0;
	StirLastS = -1.0;
	StirContactNs = 0.0;
	StirShow = 0.0;
	StirBreathPhase = 0.0;
	StirGlanceDueS = -1.0;
	bStirLook = false;
	HeadLevelShare = 0.0;
	bHeadLevelRead = false;
	IdleCalmS = 0.0;
	IdleLookDueS = -1.0;
	IdleLookUntilS = -1.0;
	IdleShiftDueS = -1.0;
	IdleShiftGoalCm = 0.0;
	IdleShiftMidCm = 0.0;
	IdleShiftNowCm = 0.0;
	IdleShiftSide = 1.0;
	IdleShiftWorldCm = FVector2D::ZeroVector;
	IdleLookDraws = 0;
	IdleShiftDraws = 0;
	HoldLookSinceS = -1.0;
	bHoldLookAtHand = false;
	HoldHandFeltS = -1.0e9;
	RiseHitPace = 1.0;
	bRiseHitTold = false;
	bHurtLegTold = false;
	bHurtTrunkTold = false;
	bHurtTrunkLying = false;
	bHurtTrunkLyingTold = false;
	HurtTrunkBone = NAME_None;
	HurtTrunkAtS = -1.0e9;
	HurtTrunkPalmSide = -1;
	bHurtTrunkTried = true;
	FallSwingSide = -1;
	bFallFromFeet = false;
	HurtLegSide = -1;
	HurtLegAtS = -1.0e9;
	HurtLegBone = NAME_None;
	HurtLegPalmSide = -1;
	bHurtLegPalmTried = false;
	HoldHandSinceS = -1.0;
	bHoldHandDone = false;
	HoldHandSide = -1;
	HoldHandUntilS = -1.0;
	HoldHandPressBone = NAME_None;
	CoverSinceS = -1.0;
	CoverTireNow = 0.0;
	CoverPeekDueS = -1.0;
	CoverPeekUntilS = -1.0;
	CoverPeekShare = 0.0;
	CoverPeekDraws = 0;
	ProneTurnSide = 0;
	ProneTurnDraws = 0;
	bProneLegsDown = false;
	bSupineArms = false;
	SupineArmsSinceS = -1.0;
	SupineArmsShare = 0.0;
	bSupineArmsTaken = false;
	bPullWalkHitEnded = false;
	LeadTripSumNs = 0.0;
	LeadTripLastS = -1.0e9;
	LeadTripStartS = -1.0e9;
	LookThingComesMps = 0.0;
	LookThingComesS = -1.0e9;
	LookThingComesStartS = -1.0e9;
	DownThingS = -1.0e9;
	PullFootSide = -1;
	PullFootDueS = -1.0;
	PullFootPulledSide = -1;
	PullFootPulledS = -1.0;
	bLookBlowDown = false;
	bLookBlowNextDown = false;
	bLookBlowLying = false;
	bLeadTripped = false;
	bLeadTripDue = false;
	bLieRestPose = false;
	bLieRestMirror = false;
	bFallStep = false;
	bFallStepTried = false;
	bFallStepMirror = false;
	FallStepShare = 0.0;
	FallStepDraws = 0;
	LieRestSinceS = -1.0;
	LieFreeSinceS = -1.0;
	LieRestShare = 0.0;
	LieRestDraws = 0;
	VaryFlinchNow = VaryDelayNow = VaryHoldNow = 1.0;
	VaryArmGoal[0] = VaryArmGoal[1] = VaryArmNow[0] = VaryArmNow[1] = 1.0;
	bVaryDrawn = false;

	// A foot the pose places is never turned beyond its ankle's range.
	if (USandboxAnimInstance* Animation = AnimInstance())
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FSandboxJointLimits Limits;
			if (FootBoneIndex[Side] != INDEX_NONE && FSandboxPoseRig::ReadJointLimits(Mesh, FootBoneName[Side], Limits))
			{
				Animation->SetLimbEndLimits(FootBoneIndex[Side], Limits);
			}
		}
	}

	// A body under control never sleeps. A standing character is still enough for the solver to put its
	// island to sleep, and the next tick woke it again: one substep in six it was frozen, with no gravity,
	// no contacts and no contact events, so the feet seemed to carry five sixths of the weight. A body that
	// has to sense its balance and answer a touch at once is awake for as long as it is controlled.
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (Body && Body->IsValidBodyInstance())
		{
			FPhysicsCommand::ExecuteWrite(Body->GetPhysicsActor(), [](const FPhysicsActorHandle& Actor)
			{
				Actor->GetGameThreadAPI().SetSleepType(Chaos::ESleepType::NeverSleep);
			});
		}
	}
	Mesh->WakeAllRigidBodies();

	// The body learns that it was hit from its own contacts: the physics scene reports every contact of
	// these bodies after the step, with its impulse. Nothing here knows what the other body is.
	// A body of a skeletal mesh asks for contact events only when its own flag and the component's are both
	// set (FBodyInstance::BuildBodyFilterData), and the call below sets the bodies' flags alone. Without
	// the component's flag the character would hear only of bodies that ask for events themselves, as the
	// hands do, and nothing of the floor or of a prop thrown at it.
	Mesh->BodyInstance.bNotifyRigidBodyCollision = true;
	Mesh->SetNotifyRigidBodyCollision(true);
	Mesh->OnComponentHit.AddUniqueDynamic(this, &USandboxBodyController::OnBodyHit);

	// Run after the mesh has evaluated its animation pose for this frame: that pose is the muscles' target.
	AddTickPrerequisiteComponent(Mesh);
	Params = &InParams;
	ParamsRevision = InParams.GetRevision();
	States.Start(0.0);
	bStarted = true;
	WarmClips();
	WarmStateTunings();

	UE_LOG(LogSandbox, Display, TEXT("Body controller started: %d muscles, %d assist controls, %.1f kg, centre of mass %.2f m above the origin"),
		Muscles.Num(), Assists.Num(), TotalMassKg, StandingComHeightM);
	return true;
}

bool USandboxBodyController::ApplyTuning(const FSandboxBodyTuning& InTuning, FString& OutError)
{
	if (!bStarted)
	{
		OutError = TEXT("The body controller is not started");
		return false;
	}
	if (!InTuning.Validate(OutError))
	{
		return false;
	}
	const FSandboxBodyRig Rig = Tuning.Rig;
	const FSandboxSolverTuning Solver = Tuning.Solver;
	Tuning = InTuning;
	Tuning.Rig = Rig;
	PushTuningToControls();
	ApplyPose();
	if (Solver.PositionIterations != Tuning.Solver.PositionIterations || Solver.VelocityIterations != Tuning.Solver.VelocityIterations ||
		Solver.ProjectionIterations != Tuning.Solver.ProjectionIterations)
	{
		RefreshSolverIsland();
	}
	return true;
}

void USandboxBodyController::ApplyPose()
{
	SANDBOX_SCOPE(ApplyPose);
	USandboxAnimInstance* Animation = Mesh ? AnimInstance() : nullptr;
	if (!Animation)
	{
		// A mesh without the sandbox animation instance holds its reference pose; that is all it can do.
		return;
	}
	// Audit 10's T16 (balance.arm_twist_hold): a placed arm's twist beyond its range held at one end (0: as before, bit for bit).
	// 3: the second way only for a body that lies or gets up, where the palms' placements turned over; a falling body's catch keeps the
	// nearer end, which the brace at a wall stands on (fall_wall_side_braces fell with the second way).
	const int32 TwistHoldWay = FMath::RoundToInt32(Tuning.Balance.ArmTwistHold);
	Animation->SetArmTwistHold(TwistHoldWay < 3 ? TwistHoldWay : (States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp ? 2 : 0));
	// Upright the body holds its stance. Going down, and lying, it holds the pose of its fall, unless the fall does
	// not happen because something holds the body up (UpdateHeld): then it hangs, in its stance's pose again and
	// with the falling body's soft muscles.
	// Getting up, the clip's pose lies over this one (SetLayer): under it the body keeps the pose it lay in.
	const bool bDown = (States.Now == ESandboxBodyState::Falling || States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp) && !bHeldUp;
	FSandboxPose Mirror;
	// Decision 449 (life.prone_legs): the fall's pose with its legs let down; here, so that it outlives the branch that points Pose at it.
	FSandboxPose Lowered;
	// behaviour.cover_prone_legs: the cover with its legs let go, for a body face down; here for the same reason.
	FSandboxPose ProneCover;
	const FSandboxPose* Pose = &Tuning.Poses.Stance;
	if (bDown)
	{
		switch (FallWay)
		{
		case EFallWay::Back: Pose = &Tuning.Poses.FallBack; break;
		case EFallWay::Forward: Pose = &Tuning.Poses.FallForward; break;
		case EFallWay::Left: Pose = &Tuning.Poses.FallSide; break;
		case EFallWay::Right: Mirror = FSandboxPoseTuning::Mirrored(Tuning.Poses.FallSide); Pose = &Mirror; break;
		}
		// R3, item d (fall.curl): a fall with no time to catch is curled up while it falls; lying, it takes the fall's pose again.
		if (States.Now == ESandboxBodyState::Falling && FallRun.bCurl && FallRun.bActive && Tuning.FallAim.Curl > 0.5)
		{
			Pose = &Tuning.Poses.FallCurl;
		}
		// Decision 540 (fall.knockout_back): knocked down by a blow at the face from ahead, it goes over backward with the knees a little
		// bent and the head back while it falls; lying, the backward fall's pose again.
		if (IsKnockoutBackFall())
		{
			Pose = &Tuning.Poses.FallKnockout;
		}
		// Decision 449 (life.prone_legs): come to lie on its front, the fall's hips and knees let down, so that the shins lie.
		if (bProneLegsDown)
		{
			{
				Lowered = *Pose;
				for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
				{
					const FString Name(SandboxPoseJoints[Joint]);
					if (Name.StartsWith(TEXT("thigh_")) || Name.StartsWith(TEXT("calf_")))
					{
						Lowered.Joints[Joint].Swing1Deg *= Tuning.Life.ProneLegsShare;
					}
				}
				Pose = &Lowered;
			}
		}
		// life.supine_arms: on its back, the rest pose's arms at once (the fall's raised them off the floor); the legs the fall's.
		if (bSupineArms)
		{
			if (Pose != &Lowered)
			{
				Lowered = *Pose;
			}
			for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
			{
				const FString Name(SandboxPoseJoints[Joint]);
				if (Name.StartsWith(TEXT("clavicle_")) || Name.StartsWith(TEXT("upperarm_")) || Name.StartsWith(TEXT("lowerarm_")) || Name.StartsWith(TEXT("hand_")))
				{
					Lowered.Joints[Joint] = Tuning.Poses.LieBack.Joints[Joint];
				}
			}
			Pose = &Lowered;
		}
		// Audit 10 (life.lie_rest): a body that has lain a while has settled, by the way it lies; a get-up rises from that pose.
		if (bLieRestPose && (States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp))
		{
			if (bLieRestMirror)
			{
				Mirror = FSandboxPoseTuning::Mirrored(Tuning.Poses.LieBack);
				Pose = &Mirror;
			}
			else
			{
				Pose = &Tuning.Poses.LieBack;
			}
		}
		// R10 (behaviour.stay_down, behaviour.protect): down and covering, the struck place's protective pose; staying down afraid, the head's.
		if (bProtectPose)
		{
			Pose = ProtectPosePlace == ECoverPlace::Trunk ? &Tuning.Poses.ProtectTrunk : ProtectPosePlace == ECoverPlace::Groin ? &Tuning.Poses.ProtectGroin :
				ProtectPosePlace == ECoverPlace::Leg ? &Tuning.Poses.ProtectLeg : &Tuning.Poses.ProtectHead;
			// behaviour.cover_prone_legs: on its front, the curl's legs would kneel the body up and tip it over; they give up that share.
			// Fixed: on its front as life.prone_legs reads it, the trunk's front within about 37 degrees of straight down, and kept to about
			// 27 degrees further while the prone legs are let down: their change is what runs this again, so the two must agree (the review:
			// a body at -0.5 kept the whole curl and nothing chose again). The legs are the last six joints of a pose (SandboxPoseJoints:
			// thigh, calf, foot, left then right).
			const double ProneZ = bProneLegsDown ? -0.45 : -0.6;
			constexpr int32 FirstLegJoint = SandboxPoseJointCount - 6;
			if (Tuning.Behaviour.CoverProneLegs > 0.0 && TrunkForward().Z <= ProneZ)
			{
				ProneCover = *Pose;
				const double Kept = 1.0 - FMath::Clamp(Tuning.Behaviour.CoverProneLegs, 0.0, 1.0);
				for (int32 Joint = FirstLegJoint; Joint < SandboxPoseJointCount; ++Joint)
				{
					ProneCover.Joints[Joint].Swing1Deg *= Kept;
					ProneCover.Joints[Joint].Swing2Deg *= Kept;
					ProneCover.Joints[Joint].TwistDeg *= Kept;
				}
				Pose = &ProneCover;
			}
		}
	}
	// R2, step 9 (getup.roll): a body that rolls before its clip holds the roll's pose, written for its left side down, mirrored for
	// the right; it comes in as a pose does, not as a fall's.
	const bool bRoll = States.Now == ESandboxBodyState::GetUp && GetUpRun.bRolling && !bHeldUp;
	if (bRoll)
	{
		const bool bStaged = Tuning.GetUp.RollStaged > 0.5;
		FSandboxPose Roll = bStaged ? (GetUpRun.bRollToFront ? Tuning.Poses.RollFrontSupport : Tuning.Poses.RollBackSupport) :
			GetUpRun.bRollToFront ? Tuning.Poses.RollToFront : Tuning.Poses.RollToBack;
		// Decision 384 (getup.turn_front): a turn onto the front holds its stage's pose.
		if (GetUpRun.TurnStage != INDEX_NONE)
		{
			Roll = GetUpRun.TurnStage == 0 ? Tuning.Poses.TurnGather : GetUpRun.TurnStage == 1 ? Tuning.Poses.TurnPush :
				GetUpRun.TurnStage == 2 || GetUpRun.TurnStage == 4 ? Tuning.Poses.TurnOver : Tuning.Poses.TurnSettle;
			// C49 (decision 459; getup.turn_free_s): freeing the arm it lay on, the left in the pose as written (its first four joints
			// after the trunk's three: clavicle_l, upperarm_l, lowerarm_l, hand_l) takes the settled pose's.
			if (GetUpRun.TurnStage == 4)
			{
				constexpr int32 NearArmFirst = 3;
				constexpr int32 NearArmCount = 4;
				for (int32 Joint = NearArmFirst; Joint < NearArmFirst + NearArmCount; ++Joint)
				{
					Roll.Joints[Joint] = Tuning.Poses.TurnSettle.Joints[Joint];
				}
			}
		}
		// Once it has come in, on toward getup.roll_push times its angles (UpdateRoll).
		if (GetUpRun.bRollPushed)
		{
			for (FSandboxPoseAngles& Angles : Roll.Joints)
			{
				Angles.Swing1Deg *= Tuning.GetUp.RollPush;
				Angles.Swing2Deg *= Tuning.GetUp.RollPush;
				Angles.TwistDeg *= Tuning.GetUp.RollPush;
			}
		}
		Mirror = GetUpRun.bRollOnLeft ? Roll : FSandboxPoseTuning::Mirrored(Roll);
		Pose = &Mirror;
	}
	TArray<FSandboxPoseBone> Bones;
	FString Error;
	if (!PoseRig.Build(*Pose, Bones, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Body controller keeps its pose: %s"), *Error);
		return;
	}
	// L6 again (decision 193): first the limbs go to their supports, the trunk and the head held as the body lay (StartRoll).
	if (bRoll && Tuning.GetUp.RollStaged > 0.5 && !GetUpRun.bRollTrunk && GetUpRun.TurnStage == INDEX_NONE)
	{
		for (FSandboxPoseBone& Bone : Bones)
		{
			const FSandboxPoseBone* Lay = GetUpRun.RollLay.FindByPredicate([&Bone](const FSandboxPoseBone& Kept) { return Kept.MeshBoneIndex == Bone.MeshBoneIndex; });
			if (Lay && BoneTable.OfIndex(Bone.MeshBoneIndex).bSpineOrNeck)
			{
				Bone.Rotation = Lay->Rotation;
			}
		}
	}
	double RollBlendS = GetUpRun.bRollPushed ? FMath::Max(Tuning.GetUp.RollS - Tuning.GetUp.RollBlendS, 0.1) : Tuning.GetUp.RollBlendS;
	if (bRoll && Tuning.GetUp.RollStaged > 0.5)
	{
		const double StagesS = Tuning.GetUp.RollLimbsS + Tuning.GetUp.RollTrunkS;
		RollBlendS = GetUpRun.bRollPushed ? FMath::Max(Tuning.GetUp.RollS - StagesS, 0.1) : GetUpRun.bRollTrunk ? Tuning.GetUp.RollTrunkS : Tuning.GetUp.RollLimbsS;
	}
	if (bRoll && GetUpRun.TurnStage != INDEX_NONE)
	{
		RollBlendS = GetUpRun.TurnStage == 0 ? Tuning.GetUp.TurnGatherS : GetUpRun.TurnStage == 1 ? Tuning.GetUp.TurnPushS :
			GetUpRun.TurnStage == 2 ? Tuning.GetUp.TurnOverS : GetUpRun.TurnStage == 4 ? Tuning.GetUp.TurnFreeS : Tuning.GetUp.TurnSettleS;
	}
	// The protective pose comes and goes over its own blend (PoseBlendOverrideS, R10): over the fall's 0.15 s it would be a jump.
	Animation->SetTargetPose(Bones, PoseBlendOverrideS >= 0.0 ? PoseBlendOverrideS : bRoll ? RollBlendS : bDown ? Tuning.Poses.FallBlendS : Tuning.Poses.BlendS);
}

void USandboxBodyController::ChooseFallWay()
{
	// Where the body goes: the way its pelvis leans, and the way it moves. Either alone can mislead (a body that
	// sinks straight down leans nowhere; one knocked back while it leant forward still leans forward for a moment).
	const FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	const FQuat Turned = Body->GetUnrealWorldTransform().GetRotation() * Pelvis->Target.GetRotation().Inverse();
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	// The body's own forward and left on the floor (it faces +y and its left is +x when it stands unturned).
	FVector Forward = Turned.RotateVector(SupportRotation.RotateVector(FVector(0.0, 1.0, 0.0)));
	Forward.Z = 0.0;
	if (!Forward.Normalize())
	{
		return;
	}
	const FVector Left(Forward.Y, -Forward.X, 0.0);
	const FVector Up = Turned.RotateVector(FVector::UpVector);
	// A lean of 30 degrees counts as much as 1 m/s.
	constexpr double LeanPerMps = 0.5;
	const FVector Way = FVector(Up.X, Up.Y, 0.0) / LeanPerMps + FVector(Sense.Balance.Velocity.X, Sense.Balance.Velocity.Y, 0.0) * 0.01;
	const double Ahead = FVector::DotProduct(Way, Forward);
	const double ToLeft = FVector::DotProduct(Way, Left);
	FallWay = FMath::Abs(Ahead) >= FMath::Abs(ToLeft) ? (Ahead >= 0.0 ? EFallWay::Forward : EFallWay::Back) : (ToLeft >= 0.0 ? EFallWay::Left : EFallWay::Right);
}

void USandboxBodyController::SenseFall()
{
	SANDBOX_SCOPE(SenseFall);
	// R3, step 1 (docs/recon/r3_step1_plan.md): read only, the bodies and one sweep of the scene; nothing acts on it yet. A body held
	// up off the floor is not falling to it.
	// (L5, fall.ready: sensed from the sign on as well, for the run that begins there.)
	if ((States.Now != ESandboxBodyState::Falling && !IsFallReady()) || bHeldUp)
	{
		Sense.FallSense = FSandboxFallSense();
		return;
	}
	const FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* PelvisBody = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	if (!PelvisBody || !PelvisBody->IsValidBodyInstance() || !Chest || !Chest->IsValidBodyInstance() || !Sense.Balance.bValid)
	{
		Sense.FallSense = FSandboxFallSense();
		return;
	}
	// The trunk taken as balls of this radius about the pelvis's, the chest's and the head's centres of mass, for the floor; the chest's
	// for what is in its way. Whichever part comes first is the trunk's meeting (the trunk's touch counts any of them).
	constexpr double TrunkRadiusCm = 12.0;
	constexpr double LongestS = 10.0;
	// The way, weighed as ChooseFallWay weighs it: a lean of 30 degrees counts as much as 1 m/s.
	const FQuat Turned = PelvisBody->GetUnrealWorldTransform().GetRotation() * Pelvis->Target.GetRotation().Inverse();
	const FVector Up = Turned.RotateVector(FVector::UpVector);
	FVector2D Way = FVector2D(Up.X, Up.Y) / 0.5 + FVector2D(Sense.Balance.Velocity.X, Sense.Balance.Velocity.Y) * 0.01;
	Sense.FallSense.Way = Way.GetSafeNormal();
	// Each part of the trunk: the time its ball meets the floor under free fall, and what it meets on its way there first. The way is
	// its free-fall path to 2 cm above the floor (so that the floor itself is not found) as two chords, through the middle of the time
	// (one chord sagged below the arc by up to a quarter of the fall's height and met low furniture the arc clears), swept against the
	// static world and things that move or simulate (a table's top, a wall, furniture with mass, a hand), the character itself left
	// out; a hit at a share of a chord is taken as that share of its time. The first part's is the trunk's.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxFallSense), false, GetOwner());
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Sense.FallSense.TimeToImpactS = LongestS;
	Sense.FallSense.bOther = false;
	Sense.FallSense.OtherPointCm = FVector::ZeroVector;
	Sense.FallSense.OtherNormal = FVector::ZeroVector;
	Sense.FallSense.bOtherFixed = false;
	for (const FSandboxSensedBody* Part : { PelvisBody, Chest, SenseBody(Tuning.Rig.Head) })
	{
		if (!Part || !Part->IsValidBodyInstance())
		{
			continue;
		}
		const FVector AtCm = Part->GetCOMPosition();
		const FVector GoingCmS = Part->GetUnrealWorldVelocity();
		const double HeightCm = AtCm.Z - LastSupportHeightCm;
		const double FloorS = FMath::Min(FSandboxBodyProbe::TimeToFloorS(HeightCm, GoingCmS.Z, GravityCmS2, TrunkRadiusCm), LongestS);
		if (FloorS < Sense.FallSense.TimeToImpactS)
		{
			Sense.FallSense.TimeToImpactS = FloorS;
			Sense.FallSense.bOther = false;
			Sense.FallSense.OtherPointCm = FVector::ZeroVector;
			Sense.FallSense.OtherNormal = FVector::ZeroVector;
			Sense.FallSense.bOtherFixed = false;
		}
		const double ShortS = FMath::Min(FSandboxBodyProbe::TimeToFloorS(HeightCm, GoingCmS.Z, GravityCmS2, TrunkRadiusCm + 2.0), LongestS);
		const auto AtTime = [&](double S) { return AtCm + GoingCmS * S - FVector(0.0, 0.0, 0.5 * GravityCmS2 * S * S); };
		const double HalfS = 0.5 * ShortS;
		for (int32 Chord = 0; Chord < 2 && ShortS > 0.0 && GetWorld(); ++Chord)
		{
			const double FromS = Chord * HalfS;
			FHitResult Hit;
			if (GetWorld()->SweepSingleByObjectType(Hit, AtTime(FromS), AtTime(FromS + HalfS), FQuat::Identity, Objects, FCollisionShape::MakeSphere(TrunkRadiusCm), Query))
			{
				if (FromS + Hit.Time * HalfS < Sense.FallSense.TimeToImpactS)
				{
					Sense.FallSense.TimeToImpactS = FromS + Hit.Time * HalfS;
					Sense.FallSense.bOther = true;
					Sense.FallSense.OtherPointCm = Hit.ImpactPoint;
					Sense.FallSense.OtherNormal = Hit.ImpactNormal;
					Sense.FallSense.bOtherFixed = Hit.GetComponent() && !Hit.GetComponent()->IsSimulatingPhysics();
				}
				break;
			}
		}
	}
	Sense.FallSense.bValid = true;
}

bool USandboxBodyController::FallBlendTargets(double OutWeights[4]) const
{
	if (!Sense.FallSense.bValid)
	{
		return false;
	}
	return FallWayWeights(Sense.FallSense.Way, OutWeights);
}

bool USandboxBodyController::FallWayWeights(const FVector2D& WayOverFloor, double OutWeights[4]) const
{
	// The body's own forward and left over the floor, as ChooseFallWay takes them.
	const FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		return false;
	}
	const FQuat Turned = Body->GetUnrealWorldTransform().GetRotation() * Pelvis->Target.GetRotation().Inverse();
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	FVector Forward = Turned.RotateVector(SupportRotation.RotateVector(FVector(0.0, 1.0, 0.0)));
	Forward.Z = 0.0;
	if (!Forward.Normalize())
	{
		return false;
	}
	const FVector Left(Forward.Y, -Forward.X, 0.0);
	const FVector Way(WayOverFloor.X, WayOverFloor.Y, 0.0);
	const double Ahead = FVector::DotProduct(Way, Forward);
	const double ToLeft = FVector::DotProduct(Way, Left);
	// The squares of the way's parts: a way straight ahead is all forward, one at 45 degrees half forward and half to a side.
	OutWeights[0] = Ahead > 0.0 ? Ahead * Ahead : 0.0;
	OutWeights[1] = Ahead < 0.0 ? Ahead * Ahead : 0.0;
	OutWeights[2] = ToLeft > 0.0 ? ToLeft * ToLeft : 0.0;
	OutWeights[3] = ToLeft < 0.0 ? ToLeft * ToLeft : 0.0;
	const double Sum = OutWeights[0] + OutWeights[1] + OutWeights[2] + OutWeights[3];
	if (Sum <= KINDA_SMALL_NUMBER)
	{
		return false;
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		OutWeights[Index] /= Sum;
	}
	return true;
}

void USandboxBodyController::UpdateFallBlend(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallBlend);
	// R3, step 2 (docs/recon/r3_step2_plan.md), behind fall.blend: the layer the get-up's clip uses holds, while the body falls, a
	// blend of the sample's reaching poses by the way it goes, for the arms only, over the written fall pose (the sample's legs are
	// those of a body in the air: laid over a lying one they held a leg up). A get-up's clip takes the layer over; anything else
	// that ends the blend (the body lies, is held up, the switch goes to 0) lets it go over the fall pose's blend time, as the base
	// pose goes (a target dropped in one step puts energy into a falling body: UpdatePoseTurns).
	const FSandboxFallAimTuning& Fall = Tuning.FallAim;
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation || !ClipHold.Path.IsEmpty())
	{
		bFallBlending = false;
		return;
	}
	// Not for a body the run put down at the controller's first tick (body.laid_deg), as R3's run is not: laid over a laid body, the
	// reaching poses changed how getup_roll_right_front rolled.
	const bool bFalling = States.Now == ESandboxBodyState::Falling && States.EnteredS > 0.0 && !bHeldUp && Fall.Blend > 0.5 && !bFallBlendFailed;
	if (!bFalling)
	{
		if (!bFallBlending)
		{
			return;
		}
		FallBlendIn = Tuning.Poses.FallBlendS > 0.0 ? FMath::Max(FallBlendIn - DeltaTime / Tuning.Poses.FallBlendS, 0.0) : 0.0;
		if (FallBlendIn <= 0.0)
		{
			Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
			bFallBlending = false;
		}
		else
		{
			Animation->SetLayer(FallBlendLast, Fall.BlendShare * FMath::SmoothStep(0.0, 1.0, FallBlendIn));
		}
		return;
	}
	if (!bFallBlendRead)
	{
		bFallBlendRead = true;
		const FString* Paths[4] = { &Fall.ClipReachForward, &Fall.ClipReachBack, &Fall.ClipReachLeft, &Fall.ClipReachRight };
		for (int32 Index = 0; Index < 4 && !bFallBlendFailed; ++Index)
		{
			FString Path;
			FString Error;
			const FSandboxClipPose* Clip = FindOrReadClip(*Paths[Index], Path, Error);
			if (!Clip)
			{
				UE_LOG(LogSandbox, Error, TEXT("Body controller: the fall's blend is off for this body: %s"), *Error);
				bFallBlendFailed = true;
				break;
			}
			Clip->Evaluate(FMath::Min(Fall.BlendClipS, Clip->GetLengthS()), FallBlendPoses[Index]);
			if (Index > 0 && FallBlendPoses[Index].Num() != FallBlendPoses[0].Num())
			{
				UE_LOG(LogSandbox, Error, TEXT("Body controller: the fall's blend is off for this body: '%s' has %d joints, not %d"), **Paths[Index], FallBlendPoses[Index].Num(), FallBlendPoses[0].Num());
				bFallBlendFailed = true;
			}
		}
		if (bFallBlendFailed)
		{
			return;
		}
		// The arms only: the collarbones, the upper and lower arms and the hands.
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendPoses[Index].RemoveAll([this](const FSandboxPoseBone& Bone)
			{
				const FString Name = Mesh->GetBoneName(Bone.MeshBoneIndex).ToString();
				return !(Name.Contains(TEXT("clavicle")) || Name.Contains(TEXT("upperarm")) || Name.Contains(TEXT("lowerarm")) || Name.StartsWith(TEXT("hand_")));
			});
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's blend reads the reaching poses at %.2f s, %d joints of the arms"), Fall.BlendClipS, FallBlendPoses[0].Num());
	}
	double Targets[4];
	const bool bWay = FallBlendTargets(Targets);
	if (!bFallBlending)
	{
		// A fall begins: the weights start where the way is (or straight back, without one), the layer from nothing.
		bFallBlending = true;
		FallBlendIn = 0.0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendWeights[Index] = bWay ? Targets[Index] : (Index == 1 ? 1.0 : 0.0);
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's blend at %.2f s: forward %.2f, back %.2f, left %.2f, right %.2f"),
			ElapsedS, FallBlendWeights[0], FallBlendWeights[1], FallBlendWeights[2], FallBlendWeights[3]);
	}
	else if (bWay)
	{
		const double Follow = Fall.BlendFollowS > 0.0 ? FMath::Min(DeltaTime / Fall.BlendFollowS, 1.0) : 1.0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallBlendWeights[Index] += (Targets[Index] - FallBlendWeights[Index]) * Follow;
		}
	}
	FallBlendIn = Tuning.Poses.FallBlendS > 0.0 ? FMath::Min(FallBlendIn + DeltaTime / Tuning.Poses.FallBlendS, 1.0) : 1.0;

	// Each joint's rotation: the weighted sum of the four on one side of the quaternions' double cover, normalised.
	TArray<FSandboxPoseBone> Bones = FallBlendPoses[0];
	for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
	{
		const FQuat First = FallBlendPoses[0][Bone].Rotation;
		FQuat Sum(0.0, 0.0, 0.0, 0.0);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FQuat Q = FallBlendPoses[Index][Bone].Rotation;
			if ((Q | First) < 0.0)
			{
				Q = -Q;
			}
			Sum = Sum + Q * FallBlendWeights[Index];
		}
		Bones[Bone].Rotation = Sum.GetNormalized();
	}
	Animation->SetLayer(Bones, Fall.BlendShare * FMath::SmoothStep(0.0, 1.0, FallBlendIn));
	FallBlendLast = MoveTemp(Bones);
}

void USandboxBodyController::UpdateFallRun(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallRun);
	// R3 (docs/recon/r3_plan.md): every item behind a switch of its own (fall.arm_curve, catch, head, curl, sit, turn), or begun by
	// fall.crouch's fall from a crouch; fall.palms acts only in a run already begun. With all of them 0 nothing here reaches the body.
	const FSandboxFallAimTuning& Fall = Tuning.FallAim;
	// Audit 10 (life.fall_step): the step that fails, begun at a fall's first tick and let go as the body lies (kept lying, it was
	// another lying pose under the palms, the covers and the get-up: 18 scenarios of the suite failed). Not a body the run laid down
	// or spawned in the air (as below), nor one that hangs or is posed from outside.
	{
		const bool bDown = States.Now == ESandboxBodyState::Falling || States.Now == ESandboxBodyState::Lying;
		if (!bDown)
		{
			bFallStep = false;
			bFallStepTried = false;
		}
		else if (States.Now == ESandboxBodyState::Falling && !bFallStepTried)
		{
			bFallStepTried = true;
			if (Tuning.Life.FallStep > 0.5 && States.EnteredS > 0.0 && bFallFromFeet && !bHeldUp && !IsPosedFromOutside() && !bProtectPose)
			{
				bFallStep = true;
				// The leg that was in the air as the fall began, if a step was under way (0 the left); else by the run's chance.
				bFallStepMirror = FallSwingSide >= 0 ? FallSwingSide == 1 : IdleDraw(FSandboxChance::EPurpose::FallStep, FallStepDraws) >= 0.5;
				++BehaviourView.FallSteps;
			}
		}
		if (bFallStep && (States.Now != ESandboxBodyState::Falling || bProtectPose || bHeldUp || IsPosedFromOutside()))
		{
			bFallStep = false;
		}
		const double InS = Tuning.Life.FallStepInS;
		const double OutS = Tuning.Life.FallStepOutS;
		FallStepShare = bFallStep ? FMath::Min(FallStepShare + (InS > 0.0 ? DeltaTime / InS : 1.0), 1.0) : FMath::Max(FallStepShare - (OutS > 0.0 ? DeltaTime / OutS : 1.0), 0.0);
	}
	// L5 (fall.ready; the ninth reading's first finding): while a run begun at the sign still stands on its legs, a touch is not the
	// fall's: a forearm that brushes a wall or a tabletop as the body steps neither counts as a hand on the floor nor holds the aim.
	// (By the state alone, the run's own flag not asked: in the tick a run begins at the sign it is the ready phase already, and in the
	// tick the state leaves Falling the run's touches are its own; the independent reading of the seventh window.)
	const bool bReadyPhase = States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (FallRun.bTouchFrame[Side] && FallRun.bActive && FallRun.TouchS[Side] < 0.0 && !bReadyPhase)
		{
			FallRun.TouchS[Side] = ElapsedS;
			// Item f, measured (read only): how the palm meets the floor, 0 flat on it.
			SetPalmAxes();
			const FSandboxSensedBody* Hand = HandMeshIndex[Side] != INDEX_NONE ? SenseBody(Mesh->GetBoneName(HandMeshIndex[Side])) : nullptr;
			if (Hand && Hand->IsValidBodyInstance() && !PalmLocal[Side].IsNearlyZero())
			{
				const FVector Palm = Hand->GetUnrealWorldTransform().GetRotation().RotateVector(PalmLocal[Side]);
				FallRun.PalmToFloorDeg[Side] = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Palm | -FVector::UpVector, -1.0, 1.0)));
			}
			// L5, C48 (read only): the elbow's bend at the touch, from where the shoulder, the elbow and the wrist are (0 straight).
			{
				static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
				static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
				const FSandboxSensedBody* UpperBody = SenseBody(Uppers[Side]);
				const FSandboxSensedBody* LowerBody = SenseBody(Lowers[Side]);
				if (UpperBody && UpperBody->IsValidBodyInstance() && LowerBody && LowerBody->IsValidBodyInstance() && Hand && Hand->IsValidBodyInstance())
				{
					const FVector Shoulder = UpperBody->GetUnrealWorldTransform().GetLocation();
					const FVector Elbow = LowerBody->GetUnrealWorldTransform().GetLocation();
					const FVector Wrist = Hand->GetUnrealWorldTransform().GetLocation();
					const FVector Up = (Elbow - Shoulder).GetSafeNormal();
					const FVector Fore = (Wrist - Elbow).GetSafeNormal();
					FallRun.ElbowAtTouchDeg[Side] = !Up.IsNearlyZero() && !Fore.IsNearlyZero() ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up | Fore, -1.0, 1.0))) : -1.0;
				}
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s hand meets the world at %.3f s, %.3f s into the fall, its palm %.0f degrees from the floor's"),
				Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS, ElapsedS - FallRun.StartS, FallRun.PalmToFloorDeg[Side]);
		}
		FallRun.bTouchFrame[Side] = false;
	}
	// An arm being let go is carried with the chest until its weight has gone, unless another placement has taken its hand (its weight
	// rises again).
	if (FallRun.bReleasing[0] || FallRun.bReleasing[1])
	{
		static const FName ReleasedHands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		USandboxAnimInstance* Released = AnimInstance();
		const FSandboxSensedBody* Carrier = SenseBody(Tuning.Rig.Chest);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(ReleasedHands[Side]);
			const double WeightNow = Released && End != INDEX_NONE ? Released->GetLimbWeight(End) : 0.0;
			if (!FallRun.bReleasing[Side])
			{
				continue;
			}
			// Another placement has taken the hand when its goal is a weight again, or (taken at a weight held flat) the weight rose.
			if (WeightNow <= 0.0 || WeightNow > FallRun.ReleaseWeight[Side] + 1.0e-6 || Released->GetLimbGoalWeight(End) > 0.0 || !Carrier ||
				!Carrier->IsValidBodyInstance())
			{
				FallRun.bReleasing[Side] = false;
				continue;
			}
			FallRun.ReleaseWeight[Side] = WeightNow;
			FallRun.CatchPoint[Side] = Carrier->GetUnrealWorldTransform().TransformPositionNoScale(FallRun.CatchLocal[Side]);
			Released->MoveLimbTarget(End, FallRun.CatchPoint[Side], nullptr, nullptr, 0.0, 0.0);
			// (fall.catch_in_chest: let go in the frame it was solved in, or its turns would step to the component's.)
			if (FallRun.bCatchInChest[Side])
			{
				Released->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), FallRun.CatchLocal[Side]);
			}
		}
	}
	// fall.crouch: a fall that follows an attempt given up to cover a struck place (the last give-up's own kind, bGaveUpToCover: the mark
	// bProtectGivenUp can outlive its attempt) begins a run of its own, whatever R3's switches say; every other fall is as without it. Not
	// an attempt given up afraid: its body is let down by its clip run back, and the fall's turns on it brought the lowered head down
	// faster (1.90, 1.18 and 0.94 m/s at most on three seeds against 1.86, 0.89 and 0.64; the fourth window's journal).
	const bool bCrouchFall = Fall.Crouch > 0.5 && bProtectGivenUp && bGaveUpToCover;
	const bool bAny = Fall.ArmCurve > 0.5 || Fall.Catch > 0.5 || Fall.Head > 0.5 || Fall.Curl > 0.5 || Fall.Sit > 0.5 || Fall.Turn > 0.5 || bCrouchFall;
	// A fall that begins at the controller's very first tick is a body the run put down (body.laid_deg) or spawned in the air: it did
	// not fall from anything it stood on, and nothing of R3 is done for it (with R3 on, the laid bodies of getup_roll_* reached out).
	// L5, item 1 (fall.ready): or the sign of a fall has come and the body still staggers: the run begins there, the legs still trying,
	// and goes on into the fall; a body that stands after all lets it go as any run is let go.
	const bool bFalling = bAny && (States.Now == ESandboxBodyState::Falling || IsFallReady()) && States.EnteredS > 0.0 && !bHeldUp && !IsPosedFromOutside() && Sense.Balance.bValid;
	if (!bFalling)
	{
		if (FallRun.bActive)
		{
			EndFallRun();
		}
		// What is laid on the pose goes over the fall pose's blend, never in a step.
		const double OutStep = Tuning.Poses.FallBlendS > 0.0 ? DeltaTime / Tuning.Poses.FallBlendS : 1.0;
		FallRun.HeadShare = FMath::Max(FallRun.HeadShare - OutStep, 0.0);
		FallRun.SitShare = FMath::Max(FallRun.SitShare - OutStep, 0.0);
		FallRun.TurnShare = FMath::Max(FallRun.TurnShare - OutStep, 0.0);
		FallRun.CrouchShare = FMath::Max(FallRun.CrouchShare - OutStep, 0.0);
		FallRun.PalmIn[0] = FMath::Max(FallRun.PalmIn[0] - OutStep, 0.0);
		FallRun.PalmIn[1] = FMath::Max(FallRun.PalmIn[1] - OutStep, 0.0);
		return;
	}
	if (!FallRun.bActive)
	{
		// The run begins at the fall's first sensed tick: the time to impact then decides the curl and the turn, once.
		if (!Sense.FallSense.bValid)
		{
			return;
		}
		FallRun.bActive = true;
		FallRun.StartS = ElapsedS;
		FallRun.StartTimeToImpactS = Sense.FallSense.TimeToImpactS;
		FallRun.Way = Sense.FallSense.Way;
		FallRun.bAimHeld = false;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FallRun.TouchS[Side] = -1.0;
			FallRun.bCatching[Side] = false;
			FallRun.bCatchDropped[Side] = false;
			FallRun.bCatchSurface[Side] = false;
			FallRun.PalmToFloorDeg[Side] = -1.0;
			FallRun.ElbowAtTouchDeg[Side] = -1.0;
			FallRun.ReachGapStartCm[Side] = -1.0;
			FallRun.ReachGapMinCm[Side] = -1.0;
			FallRun.ReachGapEndCm[Side] = -1.0;
			FallRun.ReachStartS[Side] = -1.0;
			FallRun.ReachEndS[Side] = -1.0;
		}
		FallRun.bThing = false;
		// The palms' axes before the first catch turns a hand (item f) or a touch is measured.
		SetPalmAxes();
		++FallRun.Count;
		// A run begun at the sign (fall.ready) sets the fall's measures back here: EnterState(Falling) leaves them to a run that goes on
		// into the fall (the independent reading of the seventh window: a fall after a stood sign carried the last one's arms caught).
		if (States.Now != ESandboxBodyState::Falling)
		{
			FallRun.HitsWhileCatching = 0;
			FallRun.bHeldWhileCatching = false;
			FallRun.LastHitSeenS = LastHitS;
			FallRun.ArmsCaught = 0;
		}
		// The arm the guard holds as the fall begins stays the guard's (and goes with the guard's own release) for the whole fall, as N6's
		// reach left it; taken by the catch a tick later, its point and its elbow's pole jumped.
		// (L7, perception.guard_both: the second guarding arm goes to the catch, let go over the catch's own blend: with both arms the
		// guard's a guarded body that was felled caught with neither; the fourth reading.)
		if (GuardSecond >= 0)
		{
			if (bGuardSecondPlaced)
			{
				static const FName GuardHands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
				if (USandboxAnimInstance* Released = AnimInstance())
				{
					const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(GuardHands[GuardSecond]);
					if (End != INDEX_NONE)
					{
						Released->SetLimbTarget(End, GuardSecondPointCm, 0.0, Fall.CatchBlendS);
					}
				}
			}
			GuardSecond = -1;
			bGuardSecondPlaced = false;
			bGuardSecondBlocked = true;
		}
		FallRun.SkipSide = GuardSide;
		// A run that begins again while what the last one laid on the pose still shows (a body held up for a moment) takes the way's
		// weights and the turn's side as they are: begun anew, the head's turn and the twist jumped.
		const bool bShowing = FallRun.HeadShare > 0.0 || FallRun.TurnShare > 0.0;
		double Start[4];
		const bool bWeights = FallWayWeights(FallRun.Way, Start);
		for (int32 Index = 0; Index < 4 && !bShowing; ++Index)
		{
			FallRun.Weights[Index] = bWeights ? Start[Index] : (Index == 1 ? 1.0 : 0.0);
		}
		// (The struck part's sum within the second before, as FellByNs is taken when the fall is called: a run begun at the sign is earlier.)
		// (By the largest hit's own time: a chain of light hits after an old blow does not carry the blow along; the third reading.)
		const double FelledNowNs = RecentHitPeakS >= 0.0 && ElapsedS - RecentHitPeakS <= 1.0 ? RecentHitNs : 0.0;
		// fall.plain_falls: a fall mostly backward as it begins, the fall of a knockdown by the head, or one mostly forward after a blow of
		// plain_blow_ns or more, keeps today's arms, neck and
		// head and no turn (the owner: the falls backward "stay as they are"; L5's plan leaves the knockdown too); decided once, as the
		// turn's side is. (Not for a fall from a crouch, whose own run it is.)
		FallRun.bPlainFall = Fall.PlainFalls > 0.5 && !bCrouchFall && (FallRun.Weights[1] >= Fall.PlainBackShare || (KnockdownFallS >= 0.0 && KnockdownFallS == States.EnteredS) ||
			(Fall.PlainBlowNs > 0.0 && FallRun.Weights[0] >= Fall.PlainForwardShare && FelledNowNs >= Fall.PlainBlowNs));
		FallRun.bPlainDecidedFalling = States.Now == ESandboxBodyState::Falling;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's run: the last hit %.1f N*s, %s"), FelledNowNs, FallRun.bPlainFall ? TEXT("a fall left as it is") : TEXT("L5's"));
		// No time to catch, or (fall.curl_from_ns) a hit hard enough that a person would not try: the hit that felled it (FellByNs, the
		// struck part's sum within the second before the fall).
		FallRun.bCurl = Fall.Curl > 0.5 && (Sense.FallSense.TimeToImpactS < Fall.CurlBelowS || (Fall.CurlFromNs > 0.0 && FellByNs >= Fall.CurlFromNs));
		// fall.crouch: the arm that props is chosen once, and the other keeps the cover (the catch skips it). Not curled: a crouch's fall
		// is the curl's own shape with a hand down.
		FallRun.bCrouch = bCrouchFall;
		FallRun.CrouchPropSide = -1;
		if (FallRun.bCrouch)
		{
			FallRun.bCurl = false;
			FallRun.CrouchPropSide = ChooseCrouchPropSide();
			// The guard's arm stays the guard's: the other props.
			if (FallRun.CrouchPropSide >= 0 && (FallRun.SkipSide == 0 || FallRun.SkipSide == 1))
			{
				FallRun.CrouchPropSide = 1 - FallRun.SkipSide;
			}
			if (FallRun.CrouchPropSide >= 0)
			{
				FallRun.SkipSide = 1 - FallRun.CrouchPropSide;
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a fall from a crouch at %.3f s after an attempt given up to cover itself: %s"), ElapsedS,
				FallRun.CrouchPropSide == 0 ? TEXT("the left arm props, the other covers") :
				FallRun.CrouchPropSide == 1 ? TEXT("the right arm props, the other covers") : TEXT("both arms cover the head"));
		}
		// A fall backward or forward with the time turns toward the side its way leans to (none for a way straight back or ahead, or
		// leaning to a side by less than fall.turn_side_min of the way's weight).
		if (FallRun.TurnShare <= 0.0)
		{
			FallRun.TurnSide = 0;
			// L5, item 4 (fall.turn_side_fall): a fall to a side turns too, its chest toward the floor: the twist of a fall forward
			// that leans to that side (the other twist, a fall backward's, laid the body on its side with its chest to the room:
			// filmed both ways on 30 November).
			const bool bAlong = FallRun.Weights[0] + FallRun.Weights[1] >= 0.5;
			if (Fall.Turn > 0.5 && !FallRun.bCurl && !FallRun.bPlainFall && Sense.FallSense.TimeToImpactS >= Fall.TurnMinS && (bAlong || Fall.TurnSideFall > 0.5) &&
				FMath::Abs(FallRun.Weights[2] - FallRun.Weights[3]) >= Fall.TurnSideMin)
			{
				FallRun.TurnSide = FallRun.Weights[2] > FallRun.Weights[3] ? 1 : -1;
				FallRun.bTurnForward = !bAlong || FallRun.Weights[0] > FallRun.Weights[1];
			}
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: R3's fall at %.3f s, %.3f s to the impact (forward %.2f, back %.2f, left %.2f, right %.2f)%s%s"), ElapsedS,
			Sense.FallSense.TimeToImpactS, FallRun.Weights[0], FallRun.Weights[1], FallRun.Weights[2], FallRun.Weights[3], FallRun.bCurl ? TEXT(", curls up") : TEXT(""),
			FallRun.TurnSide > 0 ? TEXT(", turns to its left") : FallRun.TurnSide < 0 ? TEXT(", turns to its right") : TEXT(""));
		// The fall's pose asked for again whenever the curl is on, so that a run begun anew that does not curl lets the last one's curl go
		// (the same pose asked again changes nothing: SetTargetPose).
		if (Fall.Curl > 0.5)
		{
			ApplyPose();
		}
	}
	else if (Sense.FallSense.bValid && !FallRun.bAimHeld)
	{
		// The way the catch is aimed by follows the sensed way until it is held.
		const double Follow = Fall.CatchFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Fall.CatchFollowS) : 1.0;
		const FVector2D Next = (FallRun.Way + (Sense.FallSense.Way - FallRun.Way) * Follow).GetSafeNormal();
		if (!Next.IsNearlyZero())
		{
			FallRun.Way = Next;
		}
	}
	// (fall.ready: a run begun at the sign decides the plain fall again in its first tick of the fall, by the way the fall then has,
	// once; a fall that is plain by then lets the catch go and the turn ease out, one that no longer is takes L5's; the fourth reading.)
	if (FallRun.bActive && !FallRun.bPlainDecidedFalling && States.Now == ESandboxBodyState::Falling && Fall.PlainFalls > 0.5 && !FallRun.bCrouch)
	{
		FallRun.bPlainDecidedFalling = true;
		const bool bWasPlain = FallRun.bPlainFall;
		const double FelledThenNs = RecentHitPeakS >= 0.0 && ElapsedS - RecentHitPeakS <= 1.0 ? RecentHitNs : 0.0;
		FallRun.bPlainFall = FallRun.Weights[1] >= Fall.PlainBackShare || (KnockdownFallS >= 0.0 && KnockdownFallS >= FallRun.StartS) ||
			(Fall.PlainBlowNs > 0.0 && FallRun.Weights[0] >= Fall.PlainForwardShare && FelledThenNs >= Fall.PlainBlowNs);
		if (FallRun.bPlainFall != bWasPlain)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the fall's run, decided again as the fall is called at %.3f s: %s"), ElapsedS,
				FallRun.bPlainFall ? TEXT("a fall left as it is") : TEXT("L5's"));
		}
	}
	const bool bTouched = FallRun.TouchS[0] >= 0.0 || FallRun.TouchS[1] >= 0.0 || TrunkTouchedS >= 0.0;
	// (fall.catch_hold_fixed: by a sensed impact with the floor or a thing that stays; a thing that moves, the fist that felled the body
	// and goes on along the chest's way, read as an impact at once.)
	const bool bSensedHolds = Sense.FallSense.bValid && Sense.FallSense.TimeToImpactS < Fall.CatchHoldS && (Fall.CatchHoldFixed <= 0.5 || !Sense.FallSense.bOther || Sense.FallSense.bOtherFixed);
	FallRun.bAimHeld = FallRun.bAimHeld || (!bReadyPhase && (bTouched || bSensedHolds));
	// A catch begins only while its placement can still come in before the impact (catch_blend_s; begun later, in a fall whose way
	// turned from backward to a side 0.26 s in, the arm reached under a body already landing and its target turned over).
	const bool bTimeToCatch = !FallRun.bAimHeld && Sense.FallSense.bValid && Sense.FallSense.TimeToImpactS >= Fall.CatchBlendS;
	double Goal[4];
	if (FallWayWeights(FallRun.Way, Goal))
	{
		const double Follow = Fall.HeadFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Fall.HeadFollowS) : 1.0;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FallRun.Weights[Index] += (Goal[Index] - FallRun.Weights[Index]) * Follow;
		}
	}
	// The head's turn, the sit and the turn come in over their own times (in, never in a step).
	const auto Ease = [DeltaTime](double& Share, bool bIn, double InS)
	{
		const double Step = InS > 0.0 ? DeltaTime / InS : 1.0;
		Share = FMath::Clamp(Share + (bIn ? Step : -Step), 0.0, 1.0);
	};
	Ease(FallRun.HeadShare, (Fall.Head > 0.5 && !FallRun.bPlainFall) || FallRun.bCrouch, Tuning.Poses.FallBlendS);
	// (The sit is the legs': not while they still step, in a run begun at the sign.)
	Ease(FallRun.SitShare, (Fall.Sit > 0.5 || FallRun.bCrouch) && !FallRun.bCurl && FallRun.Weights[1] >= Fall.SitFrom && States.Now == ESandboxBodyState::Falling, Fall.SitBlendS);
	Ease(FallRun.TurnShare, Fall.Turn > 0.5 && FallRun.TurnSide != 0 && !FallRun.bPlainFall, Fall.TurnBlendS);
	Ease(FallRun.CrouchShare, FallRun.bCrouch, Fall.CrouchBlendS);

	// Item b, the catch: each arm placed in the chest's frame toward where the floor will be. N6's reach (fall.aim) and the catch do not
	// share the hands: with fall.aim on there is no catch.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	// In a fall from a crouch only its propping arm catches (none when both cover the head), whatever fall.catch says; a head's cover begun
	// during the fall (a blow on the head as it goes down) takes the propping arm back to the head (the independent reading).
	const bool bHeadCoverNow = Tuning.Behaviour.Protect > 0.5 && ElapsedS < ProtectUntilS && CoverPlace == ECoverPlace::Head;
	const bool bCatchOn = FallRun.bCrouch ? FallRun.CrouchPropSide >= 0 && !bHeadCoverNow : Fall.Catch > 0.5 && !FallRun.bPlainFall;
	const bool bCatch = bCatchOn && Fall.Aim < 0.5 && !FallRun.bCurl && !bFallAiming && Animation && Chest && Chest->IsValidBodyInstance() &&
		!(Fall.CatchLetGoAtTrunk > 0.5 && TrunkTouchedS >= 0.0);
	// Whether a catch may begin (a fall backward has the written pose's arms unless catch_back) is not whether one goes on: a catch under
	// way goes on, or is let go (the way turned round, the catch switched off), never left on a point of the world. (A fall forward left
	// to the written pose's arms too was measured and taken out: docs/testing.md, "R3", the forward catch.) A crouch's propping hand goes
	// behind it too: a person sitting back puts a hand down behind the hips.
	// Decision 200 (fall.ready_catch_sign): while the body still stands on its legs, a catch begins only while the sign still holds: a
	// body its step had caught after a blow toward a wall threw its other arm up to a catch it never needed as the run's way turned.
	const bool bSignHolds = !bReadyPhase || Fall.ReadyCatchSign <= 0.5 ||
		(Sense.Balance.bValid && Sense.Balance.IsSupported() && FallSignMarginCm() <= -Fall.SignOutsideCm);
	const bool bMayBegin = (Fall.CatchBack > 0.5 || FallRun.Weights[1] < 0.5 || FallRun.bCrouch) && bSignHolds;
	bool bAnyCatching = false;
	if (!bCatch)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (FallRun.bCatching[Side])
			{
				// From where the target is now in the chest's frame (the point last put was a tick old), or that point without a chest.
				const bool bChest = Chest && Chest->IsValidBodyInstance();
				ReleaseCatch(Side, bChest ? Chest->GetUnrealWorldTransform().TransformPositionNoScale(FallRun.CatchLocal[Side]) : FallRun.CatchPoint[Side]);
				FallRun.bCatching[Side] = false;
				FallRun.bCatchDropped[Side] = true;
			}
		}
	}
	else
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FTransform ChestNow = Chest->GetUnrealWorldTransform();
		const FVector UpLocal = ChestRefRotation.UnrotateVector(FVector::UpVector);
		const FVector FloorLocal = FSandboxBodyProbe::CatchDirectionLocal(ChestNow.GetRotation(), UpLocal, FallRun.Way,
			Fall.CatchTiltDeg + (Fall.CatchTiltForwardDeg - Fall.CatchTiltDeg) * FMath::Clamp(FallRun.Weights[0], 0.0, 1.0), Fall.CatchAhead);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
			const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
			const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
			const FSandboxSensedBody* Upper = Root != INDEX_NONE ? SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
			if (Root == INDEX_NONE || !Upper || !Upper->IsValidBodyInstance() || Side == FallRun.SkipSide)
			{
				continue;
			}
			if (ArmLengthCm[Side] <= 0.0)
			{
				ArmLengthCm[Side] = ReferenceArmCm(Skeleton, Hands[Side]);
			}
			// The far arm of a fall to a side: the floor's direction from it crosses the trunk, and it keeps the fall pose's arm. And a catch
			// begins only with the time for it: under catch_hold_s its target would be held at once (a body pressed down as it got up,
			// dropped head first: the arm swung to a target it could not reach and its elbow's target turned over).
			// Nor on a hand whose limb another placement still holds (the guard's, R2's held arm, the last catch's, easing out): taken over,
			// its point jumped.
			const FVector Outward = ChestRefRotation.UnrotateVector(FVector(Side == 0 ? 1.0 : -1.0, 0.0, 0.0));
			// L5 (fall.far_arm_forward): the far arm, whose way to the floor crosses the trunk, reaches forward and down before the chest
			// instead, along the floor's direction with its part across the shoulders taken out and the chest's forward added, so that
			// it never crosses the trunk (an arm across the chest has no plane to bend in) and is on the floor before the face as the
			// chest turns to it. 0: the floor's direction for both arms (R3's).
			FVector ArmFloor = FloorLocal;
			if (Fall.FarArmForward > 0.0 && (FloorLocal | Outward) < 0.0)
			{
				const FVector ForwardLocal = ChestRefRotation.UnrotateVector(FVector(0.0, 1.0, 0.0));
				const FVector Along = (FloorLocal - Outward * (FloorLocal | Outward) + ForwardLocal * Fall.FarArmForward).GetSafeNormal();
				ArmFloor = Along.IsNearlyZero() ? FloorLocal : Along;
			}
			if (!FallRun.bCatching[Side] && (!bMayBegin || (ArmFloor | Outward) < -Fall.CatchAcross || !bTimeToCatch || FallRun.bCatchDropped[Side] ||
				Animation->GetLimbWeight(End) > 0.0 || bHoldReleasing[Side] || PalmRun[Side].bLetting || Side == FaceHoldSide || (bBellyHoldOn && bBellyHoldPlaced)))
			{
				continue;
			}
			// A fall that turns its way round (a body that sinks forward and then tips back): the arm aimed the first way is let go to the
			// fall's pose for the rest of this fall. (Followed round, its target swept past the shoulder and the elbow's turned over.)
			if (FallRun.bCatching[Side] && FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(FallRun.Way, FallRun.CatchWay[Side]), -1.0, 1.0))) > Fall.CatchTurnDeg)
			{
				ReleaseCatch(Side, ChestNow.TransformPositionNoScale(FallRun.CatchLocal[Side]));
				FallRun.bCatching[Side] = false;
				FallRun.bCatchDropped[Side] = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s arm lets the catch go at %.3f s: the fall's way turned more than %.0f degrees"),
					Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS, Fall.CatchTurnDeg);
				continue;
			}
			// Once a hand has touched, or the impact is near, its target stays where it is in the chest's frame.
			if (!FallRun.bCatching[Side] || (!FallRun.bAimHeld && FallRun.TouchS[Side] < 0.0))
			{
				const FVector ShoulderLocal = ChestNow.InverseTransformPositionNoScale(Upper->GetUnrealWorldTransform().GetLocation());
				// (L5, C48: nearer the shoulder as the way is forward, fall.catch_reach_forward, so that the elbows are bent at the touch.)
				const double ReachShare = Fall.CatchReach + (Fall.CatchReachForward - Fall.CatchReach) * FMath::Clamp(FallRun.Weights[0], 0.0, 1.0);
				double ReachCm = ReachShare * ArmLengthCm[Side];
				// L5, FR-63 (fall.catch_surface; decision 146 and 153): the hand stops at the first thing on its way to the floor, a
				// tabletop or a wall, its palm on it, as a person's does (a hand sent through a table to the floor hung over its far
				// edge and the head met the tabletop). A trace from the shoulder along the arm's way, the character left out; read
				// only. The palm's middle is put on the surface: the wrist stops short of it by the hand's half length.
				if (Fall.CatchSurface > 0.5 && GetWorld())
				{
					const FVector From = Upper->GetUnrealWorldTransform().GetLocation();
					const FVector Way = ChestNow.TransformVectorNoScale(ArmFloor).GetSafeNormal();
					FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxCatchSurface), false, GetOwner());
					FCollisionObjectQueryParams Objects;
					Objects.AddObjectTypesToQuery(ECC_WorldStatic);
					Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
					Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
					FHitResult Hit;
					if (!Way.IsNearlyZero() && GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Way * ArmLengthCm[Side], Objects, Query) &&
						Hit.ImpactPoint.Z > LastSupportHeightCm + Fall.CatchSurfaceOverFloorCm)
					{
						ReachCm = FMath::Clamp(Hit.Distance - Fall.CatchSurfaceHandCm, 5.0, ReachCm);
						FallRun.bCatchSurface[Side] = true;
					}
				}
				FallRun.CatchLocal[Side] = ShoulderLocal + ArmFloor * ReachCm;
				// L5, FR-63 (fall.catch_thing; decisions 146 and 153): the trunk is about to meet a thing, not the floor (a tabletop, a
				// wall): each hand goes to that thing's surface where the trunk will meet it, a shoulder's width to its own side, its palm
				// on it, as far as the arm reaches toward it (the fall brings the rest). Read from the fall's own sweep.
				if (Fall.CatchThing > 0.5 && !FallRun.bThing && Sense.FallSense.bValid && Sense.FallSense.bOther && Sense.FallSense.bOtherFixed && !Sense.FallSense.OtherNormal.IsNearlyZero())
				{
					FallRun.bThing = true;
					FallRun.ThingPointCm = Sense.FallSense.OtherPointCm;
					FallRun.ThingNormal = Sense.FallSense.OtherNormal.GetSafeNormal();
				}
				if (Fall.CatchThing > 0.5 && FallRun.bThing)
				{
					const FVector Normal = FallRun.ThingNormal;
					// To its own side across the surface: the arm's outward, or the chest's up where the outward lies along the normal (a
					// wall beside the falling body).
					FVector Across = ChestNow.GetRotation().RotateVector(Outward);
					Across = Across - Normal * (Across | Normal);
					if (Across.SizeSquared() < 0.1)
					{
						const FVector ChestUp = ChestNow.GetRotation().RotateVector(ChestRefRotation.UnrotateVector(FVector::UpVector));
						Across = (ChestUp - Normal * (ChestUp | Normal)) * (Side == 0 ? 1.0 : -1.0);
					}
					Across = Across.GetSafeNormal();
					const FVector ShoulderWorld = Upper->GetUnrealWorldTransform().GetLocation();
					const FVector OnThing = FallRun.ThingPointCm + Normal * Fall.CatchSurfaceHandCm + Across * Fall.CatchThingSpreadCm;
					const FVector Reach = OnThing - ShoulderWorld;
					// Not through the trunk: an arm whose way to the thing crosses the chest keeps the floor's aim (and the far arm's rule).
					if ((ChestNow.InverseTransformVectorNoScale(Reach).GetSafeNormal() | Outward) >= -Fall.CatchAcross)
					{
						const double MostCm = ReachShare * ArmLengthCm[Side];
						const FVector Point = ShoulderWorld + (Reach.Size() > MostCm ? Reach.GetSafeNormal() * MostCm : Reach);
						FallRun.CatchLocal[Side] = ChestNow.InverseTransformPositionNoScale(Point);
						FallRun.bCatchSurface[Side] = true;
					}
				}
			}
			const FVector Point = ChestNow.TransformPositionNoScale(FallRun.CatchLocal[Side]);
			FallRun.CatchPoint[Side] = Point;
			if (!FallRun.bCatching[Side])
			{
				// Where the elbow goes (the mesh's space): back and out, as a reach's (for a hand reaching forward, its part across the arm is
				// out and down), unless that lies nearly along the line from the shoulder to the target; then out and down, or out and up,
				// whichever lies more across it; only the part across the line. (Back and out for a hand reaching back and out lay along the
				// arm: the plane of the bend was all but undefined and the upper arm's target turned over by up to 172 degrees in a frame in
				// 22 of 96 falls.)
				// (ArmPoleAcross: the upper arm is the hand's grandparent, upperarm_l or upperarm_r.)
				const bool bLeft = Side == 0;
				const FVector Pole = ArmPoleAcross(Side, Point);
				// Blended by the joints' turns, as the guard's arm (FSandboxLimbTarget::bJointBlend), coming in and going: blended by where
				// the hand is, the hand passed near its shoulder and the elbow's target turned over, up to 175 degrees in a frame, in 3 of 174
				// scenarios (the head struck in fewer falls by hand that way: docs/testing.md, "R3").
				FallRun.bCatchJoint[Side] = Fall.CatchJointBlend > 0.5;
				// The elbow's anatomical hinge for a joint-blended arm only: blended by where the hand is, at a weight near 0 the solution
				// has to give back the pose, and its hinge before and after would differ by the pose's own bend (third reading).
				Animation->SetLimbBend(End, Pole, FVector::XAxisVector, /*bEaseTwice*/ FallRun.bCatchJoint[Side], /*bAnatomicHinge*/ FallRun.bCatchJoint[Side]);
				FallRun.CatchPole[Side] = Pole;
				++FallRun.ArmsCaught;
				FSandboxJointLimits ShoulderLimits;
				FSandboxJointLimits ElbowLimits;
				if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
				{
					Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
				}
				Animation->SetLimbTarget(End, Point, 1.0, Fall.CatchBlendS);
				FallRun.bCatchInChest[Side] = Fall.CatchInChest > 0.5;
				if (FallRun.bCatchInChest[Side])
				{
					Animation->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), FallRun.CatchLocal[Side]);
				}
				FallRun.bCatching[Side] = true;
				FallRun.CatchWay[Side] = FallRun.Way;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s arm catches at %.3f s (the floor at %.2f, %.2f, %.2f in the chest's frame)%s"),
					bLeft ? TEXT("left") : TEXT("right"), ElapsedS, FloorLocal.X, FloorLocal.Y, FloorLocal.Z, FallRun.bCatchSurface[Side] ? TEXT(", on a surface on its way") : TEXT(""));
			}
			else
			{
				Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
				if (FallRun.bCatchInChest[Side])
				{
					Animation->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), FallRun.CatchLocal[Side]);
				}
			}
			bAnyCatching = true;
		}
	}
	// C26, measured (read only): what reached the body while an arm reached for the floor (caught, and neither a hand nor the trunk
	// had met it yet); kept for the whole Falling state (EnterState), so that a run begun again after a hold does not forget it.
	if (bAnyCatching && !bTouched)
	{
		if (LastHitS >= 0.0 && LastHitS != FallRun.LastHitSeenS && LastHitS >= FallRun.StartS)
		{
			++FallRun.HitsWhileCatching;
		}
		FallRun.bHeldWhileCatching = FallRun.bHeldWhileCatching || Sense.Holds.Num() > 0;
	}
	FallRun.LastHitSeenS = LastHitS;
	// The arm's reach, measured (read only; 7 December 2026, C48's misses): how far each catching wrist is from its target, from the
	// catch's start until its own hand or the trunk meets the world or the catch is let go.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (FallRun.ReachEndS[Side] >= 0.0)
		{
			continue;
		}
		if (FallRun.bCatching[Side])
		{
			const FSandboxSensedBody* Hand = SenseBody(Hands[Side]);
			if (Hand && Hand->IsValidBodyInstance())
			{
				const double GapCm = FVector::Dist(Hand->GetUnrealWorldTransform().GetLocation(), FallRun.CatchPoint[Side]);
				if (FallRun.ReachStartS[Side] < 0.0)
				{
					FallRun.ReachStartS[Side] = ElapsedS;
					FallRun.ReachGapStartCm[Side] = GapCm;
					FallRun.ReachGapMinCm[Side] = GapCm;
				}
				FallRun.ReachGapMinCm[Side] = FMath::Min(FallRun.ReachGapMinCm[Side], GapCm);
				FallRun.ReachGapEndCm[Side] = GapCm;
				FallRun.ReachTargetEndZ[Side] = FallRun.CatchPoint[Side].Z;
				FallRun.ReachWristEndZ[Side] = Hand->GetUnrealWorldTransform().GetLocation().Z;
			}
		}
		if (FallRun.ReachStartS[Side] >= 0.0 && (!FallRun.bCatching[Side] || FallRun.TouchS[Side] >= 0.0 || TrunkTouchedS >= 0.0))
		{
			FallRun.ReachEndS[Side] = ElapsedS;
		}
	}
	// Item f: the palm's turn comes in with each catching arm, and goes once it does not catch.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bPalm = (Fall.Palms > 0.5 || FallRun.bCrouch) && FallRun.bCatching[Side];
		const double Step = bPalm ? (Fall.CatchBlendS > 0.0 ? DeltaTime / Fall.CatchBlendS : 1.0) : (Tuning.Poses.FallBlendS > 0.0 ? -DeltaTime / Tuning.Poses.FallBlendS : -1.0);
		FallRun.PalmIn[Side] = FMath::Clamp(FallRun.PalmIn[Side] + Step, 0.0, 1.0);
	}
	const double CapScale = bAnyCatching ? Fall.CatchMaxTorqueScale : 1.0;
	if (CapScale != FallArmCapScale)
	{
		FallArmCapScale = CapScale;
		PushTuningToControls();
	}
}

void USandboxBodyController::ReleaseCatch(int32 Side, const FVector& Point)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
	if (!Animation || End == INDEX_NONE)
	{
		return;
	}
	// Let go by the joints' turns, as the guard's arm is (FSandboxLimbTarget::bJointBlend): blended by where the hand is, the hand passed
	// near its shoulder on its way back to the fall's pose and the elbow's target turned over, 170 to 178 degrees in a frame. The blend
	// and the hinge stay as the catch began (a change of fall.catch_joint_blend in the middle of one does not change them half way through
	// the weight), and the weight goes down from where it is (1 once the catch has come in, less when it is let go sooner).
	Animation->SetLimbBend(End, FallRun.CatchPole[Side], FVector::XAxisVector, /*bEaseTwice*/ FallRun.bCatchJoint[Side], /*bAnatomicHinge*/ FallRun.bCatchJoint[Side]);
	Animation->SetLimbTarget(End, Point, 0.0, Tuning.Poses.FallBlendS);
	FallRun.bReleasing[Side] = true;
	FallRun.ReleaseWeight[Side] = Animation->GetLimbWeight(End);
}

void USandboxBodyController::SetPalmAxes()
{
	if (bPalmAxesSet)
	{
		return;
	}
	bPalmAxesSet = true;
	// As the finger rig takes them: along the hand toward the middle finger, across the knuckles toward the thumb's side, the back of the
	// hand from the two (on the right the line across is the other way round), the palm the other way.
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const TCHAR* Suffix = Side == 0 ? TEXT("_l") : TEXT("_r");
		const int32 Hand = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("hand%s"), Suffix)));
		const int32 Middle = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("middle_01%s"), Suffix)));
		const int32 Index = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("index_01%s"), Suffix)));
		const int32 Pinky = Skeleton.FindBoneIndex(FName(*FString::Printf(TEXT("pinky_01%s"), Suffix)));
		if (Hand == INDEX_NONE || Middle == INDEX_NONE || Index == INDEX_NONE || Pinky == INDEX_NONE)
		{
			continue;
		}
		const FTransform HandRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Hand);
		const FVector Along = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Middle).GetLocation() - HandRef.GetLocation()).GetSafeNormal();
		const FVector Across = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index).GetLocation() -
			FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Pinky).GetLocation()).GetSafeNormal() * (Side == 0 ? 1.0 : -1.0);
		const FVector Back = FVector::CrossProduct(Along, Across).GetSafeNormal();
		PalmLocal[Side] = HandRef.GetRotation().UnrotateVector(-Back);
		HandAlongLocal[Side] = HandRef.GetRotation().UnrotateVector(Along);
		HandMeshIndex[Side] = Hand;
	}
}

void USandboxBodyController::EndFallRun()
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (FallRun.bCatching[Side] && Animation && End != INDEX_NONE)
		{
			// Let go over the fall pose's blend, from where the target is now (where it was last put, without a chest to carry it). (Let go
			// more slowly as the body lies, the slow tips after blows of 160 N*s rested later still: docs/testing.md, "R3".)
			const FVector Point = Chest && Chest->IsValidBodyInstance() ? Chest->GetUnrealWorldTransform().TransformPositionNoScale(FallRun.CatchLocal[Side]) : FallRun.CatchPoint[Side];
			ReleaseCatch(Side, Point);
		}
		FallRun.bCatching[Side] = false;
	}
	FallRun.bActive = false;
	FallRun.bCrouch = false;
	// A run that ends while the body still falls (held up, posed from outside, the switches turned off) lets its curl go: the fall's pose.
	if (FallRun.bCurl && States.Now == ESandboxBodyState::Falling)
	{
		ApplyPose();
	}
	if (FallArmCapScale != 1.0)
	{
		FallArmCapScale = 1.0;
		PushTuningToControls();
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: R3's fall ends at %.3f s (hands at %.3f and %.3f s)"), ElapsedS, FallRun.TouchS[0], FallRun.TouchS[1]);
}

void USandboxBodyController::AddFallTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	const FSandboxFallAimTuning& Fall = Tuning.FallAim;
	const auto Merge = [&Turns](const FSandboxPoseTurn& Each) { MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn); };
	// Item c: the head's own joint turned away from the floor by the way, in the component's frame made one of the head's own (as the gaze).
	if (FallRun.HeadShare > 0.0 && NeckMeshIndex != INDEX_NONE)
	{
		const double Share = FMath::SmoothStep(0.0, 1.0, FallRun.HeadShare);
		// Pitch up is the head back (as the gaze's); a roll about the front tips the head's top toward the body's left.
		double PitchDeg = (Fall.HeadForwardDeg * FallRun.Weights[0] - Fall.HeadBackDeg * FallRun.Weights[1]) * Share;
		// L5 (fall.turn_head): a fall to a side that turns its chest to the floor comes down as a fall forward does, and the head is
		// raised as in one, by the turn's share of the way's side weight.
		if (Fall.TurnHead > 0.5 && FallRun.TurnSide != 0 && FallRun.bTurnForward && FallRun.TurnShare > 0.0)
		{
			PitchDeg += Fall.HeadForwardDeg * (FallRun.Weights[2] + FallRun.Weights[3]) * FMath::SmoothStep(0.0, 1.0, FallRun.TurnShare) * Share;
		}
		const double RollDeg = Fall.HeadSideDeg * (FallRun.Weights[3] - FallRun.Weights[2]) * Share;
		const FQuat InComponent = (FQuat(FVector::XAxisVector, FMath::DegreesToRadians(PitchDeg)) * FQuat(FVector::YAxisVector, FMath::DegreesToRadians(RollDeg))).GetNormalized();
		Merge(FSandboxPoseTurn{ NeckMeshIndex, (NeckRefRotation.Inverse() * InComponent * NeckRefRotation).GetNormalized() });
	}
	// Item f: each catching hand bent back at the wrist, the palm turned from where it faces toward where the fingers point, so that
	// with the arm pointing at the floor the palm faces it (fall.palm_share of a right angle).
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (FallRun.PalmIn[Side] > 0.0 && HandMeshIndex[Side] != INDEX_NONE)
		{
			const FVector Axis = FVector::CrossProduct(PalmLocal[Side], HandAlongLocal[Side]).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const double Angle = UE_DOUBLE_HALF_PI * Fall.PalmShare * FMath::SmoothStep(0.0, 1.0, FallRun.PalmIn[Side]);
				Merge(FSandboxPoseTurn{ HandMeshIndex[Side], FQuat(Axis, Angle) });
			}
		}
	}
	// Item e: sitting down going backward, and the turn toward a side. (BuildTurns empties what it is handed.)
	TArray<FSandboxPoseTurn> Drawn;
	if (FallRun.SitShare > 0.0)
	{
		PoseRig.BuildTurns(Tuning.Poses.FallSit, FMath::SmoothStep(0.0, 1.0, FallRun.SitShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	// Audit 10 (life.fall_step): the leg thrown out, over the fall's pose of the same way.
	if (FallStepShare > 0.0)
	{
		const bool bSide = FallWay == EFallWay::Left || FallWay == EFallWay::Right;
		const FSandboxPose& Written = FallWay == EFallWay::Back ? Tuning.Poses.FallStepBack : FallWay == EFallWay::Forward ? Tuning.Poses.FallStepForward : Tuning.Poses.FallStepSide;
		const bool bMirror = bSide ? FallWay == EFallWay::Right : bFallStepMirror;
		PoseRig.BuildTurns(bMirror ? FSandboxPoseTuning::Mirrored(Written) : Written, FMath::SmoothStep(0.0, 1.0, FallStepShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	// fall.crouch: the back rounded, the chin in, the hips and knees folded, on top of the cover's pose.
	if (FallRun.CrouchShare > 0.0)
	{
		PoseRig.BuildTurns(Tuning.Poses.FallCrouch, FMath::SmoothStep(0.0, 1.0, FallRun.CrouchShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
	if (FallRun.TurnShare > 0.0 && FallRun.TurnSide != 0)
	{
		// To land on the side the way leans to, the chest twists that side's shoulder along the way: back going backward, forward going
		// forward, the opposite twists (poses.fall_turn is written for a fall backward that leans to the left).
		const FSandboxPose Mirror = FSandboxPoseTuning::Mirrored(Tuning.Poses.FallTurn);
		const int32 Twist = FallRun.bTurnForward ? -FallRun.TurnSide : FallRun.TurnSide;
		PoseRig.BuildTurns(Twist > 0 ? Tuning.Poses.FallTurn : Mirror, FMath::SmoothStep(0.0, 1.0, FallRun.TurnShare), Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			Merge(Each);
		}
	}
}

int32 USandboxBodyController::ChooseCrouchPropSide() const
{
	// The head is covered with both forearms (C34: both within 15 cm in 0.6 s): no arm props; nor without a cover in force.
	// (Measured with one arm to the floor in a head's cover too: protect_hit_rising_head had its second forearm there after 1.48 s.)
	const bool bCovering = Tuning.Behaviour.Protect > 0.5 && ElapsedS < ProtectUntilS;
	if (!bCovering || CoverPlace == ECoverPlace::Head)
	{
		return -1;
	}
	if (CoverPlace == ECoverPlace::Leg)
	{
		return BoneTable.SideOf(CoverBone) == 1 ? 0 : 1;
	}
	// The way's left weight is [2], its right [3] (FallWayWeights).
	constexpr double SideMin = 0.1;
	if (FallRun.Weights[2] - FallRun.Weights[3] >= SideMin)
	{
		return 0;
	}
	if (FallRun.Weights[3] - FallRun.Weights[2] >= SideMin)
	{
		return 1;
	}
	// Straight back or ahead: the hand farther from the chest props (the trunk's and the groin's covers keep the nearer).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxSensedBody* Place = SenseBody(Tuning.Rig.Chest);
	const FSandboxSensedBody* Left = SenseBody(Hands[0]);
	const FSandboxSensedBody* Right = SenseBody(Hands[1]);
	if (!Place || !Place->IsValidBodyInstance() || !Left || !Left->IsValidBodyInstance() || !Right || !Right->IsValidBodyInstance())
	{
		return 1;
	}
	const FVector At = Place->GetCOMPosition();
	return FVector::DistSquared(Left->GetCOMPosition(), At) > FVector::DistSquared(Right->GetCOMPosition(), At) ? 0 : 1;
}

void USandboxBodyController::UpdateHeld(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeld);
	// (getup.held_up_carry: a body getting up that the carry holds and nothing else touches is held by its own get-up, not by the
	// world: it is not taken for one held up (which gave up an attempt nearly stood, the body lifted clear of the floor by the carry).)
	// (Not one a hand holds, which is held up as before, nor one its clip lowers, which R10's step 5 lets down; the fifth reading.)
	const bool bCarried = Tuning.GetUp.HeldUpCarry > 0.5 && States.Now == ESandboxBodyState::GetUp && Carry.GetShare() > 0.0 && Sense.Holds.Num() == 0 &&
		!GetUpRun.bLowering;
	const bool bTouched = bWorldTouched || bCarried;
	bWorldTouched = false;
	const bool bWasHeld = bHeldUp;
	if (IsUpright() || !Sense.Balance.bValid)
	{
		bHeldUp = false;
		HeldWatchS = 0.0;
		HeldLowestCm = Sense.Balance.CenterOfMass.Z;
		// A body that stands again takes its stance by the state's own change of pose (EnterState).
		return;
	}
	// The floor under any part of the body, or the centre of mass lower than it has been: the fall goes on, or is
	// over on the floor. A body that swings from a hand goes up and down, but not below the lowest it has been.
	const double HeightCm = Sense.Balance.CenterOfMass.Z;
	const bool bComesDown = HeightCm < HeldLowestCm - Tuning.Thresholds.HeldDescentCm;
	HeldLowestCm = FMath::Min(HeldLowestCm, HeightCm);
	if (bTouched || bComesDown)
	{
		HeldWatchS = 0.0;
		bHeldUp = false;
		if (bComesDown)
		{
			HeldLowestCm = HeightCm;
		}
	}
	else
	{
		HeldWatchS += DeltaTime;
		bHeldUp = bHeldUp || (Tuning.Thresholds.HeldTimeS > 0.0 && HeldWatchS >= Tuning.Thresholds.HeldTimeS - KINDA_SMALL_NUMBER);
	}
	if (bHeldUp != bWasHeld)
	{
		if (!bHeldUp)
		{
			ChooseFallWay();
		}
		ApplyPose();
		UE_LOG(LogSandbox, Display, TEXT("Body controller: %s at %.3f s"),
			bHeldUp ? TEXT("held up (nothing touched and no way down): the fall's pose is let go and the body hangs")
				: bTouched ? TEXT("no longer held up (the body touches the world): the fall's pose again") : TEXT("no longer held up (the body comes down): the fall's pose again"),
			ElapsedS);
	}
}

void USandboxBodyController::UpdatePoseTurns()
{
	SANDBOX_SCOPE(UpdatePoseTurns);
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation)
	{
		return;
	}
	TArray<FSandboxPoseTurn> Turns;
	// The struck body gives way: its joint turns so that the body moves along the hit, about the axis across the line from
	// the joint to the body's centre of mass and the hit (a standing body's flinch and, L4, a lying body's).
	const auto GiveStruck = [this, &Turns](const FName& BoneName, const FVector& ImpulseNs, double Weight)
	{
		const int32 StruckIndex = PoseRig.MeshBoneIndexOf(BoneName);
		const FSandboxSensedBody* Struck = SenseBody(BoneName);
		if (Weight > 0.0 && StruckIndex != INDEX_NONE && Struck && Struck->IsValidBodyInstance())
		{
			const FTransform Bone = Struck->GetUnrealWorldTransform();
			const FVector Axis = FVector::CrossProduct(Struck->GetCOMPosition() - Bone.GetLocation(), ImpulseNs).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const FQuat Give(Bone.GetRotation().UnrotateVector(Axis), FMath::DegreesToRadians(Tuning.Reactions.FlinchGiveDeg * Weight));
				MergeTurn(Turns, StruckIndex, Give);
			}
		}
	};
	// The flinch's pose offset: as strong as the hit, up to reactions.flinch_pose_full_ns, and gone by the time
	// the muscles are back to full strength. It fades by its own clock, not with the state: a hit that knocks
	// the body over ends the flinch at once, and an offset dropped in one step had the muscles snap the body
	// back (13.8 J put into a falling body). Once the body lies, nothing is left of it.
	if (FlinchStartedS >= 0.0 && ElapsedS >= FlinchStartedS && States.Now != ESandboxBodyState::Lying)
	{
		const FSandboxReactionTuning& Reactions = Tuning.Reactions;
		const double Strength = FMath::Clamp(FlinchImpulseNs.Size() / Reactions.FlinchPoseFullNs, 0.0, 1.0);
		const double Left = Reactions.FlinchRecoveryS > 0.0 ? FMath::Clamp(1.0 - (ElapsedS - FlinchStartedS) / Reactions.FlinchRecoveryS, 0.0, 1.0) : 0.0;
		const double Weight = Strength * Left;
		// Audit 10 (life.vary): this answer's size, and each arm's share of it. (What the anticipation adds beyond the flinch is
		// worked out from the varied weight, and its arms scaled alike: the independent reading.)
		FlinchPoseWeightNow = Weight * VaryFlinchNow;
		PoseRig.BuildTurns(Tuning.Poses.Flinch, Weight * VaryFlinchNow, Turns);
		ScaleSideTurns(Turns);
		GiveStruck(FlinchBone, FlinchImpulseNs, Weight);
	}
	// L4, on the floor (reactions.lying_flinch): the struck part of a body that lies gives way along the hit as a standing body's
	// does, by the same angle and clock; the flinch's pose itself is a standing body's and is not asked of it.
	if (InDownFlinchState() && LyingFlinches > 0 && Tuning.Reactions.FlinchRecoveryS > 0.0 &&
		ElapsedS - LyingFlinchS < Tuning.Reactions.FlinchRecoveryS)
	{
		const FSandboxReactionTuning& Reactions = Tuning.Reactions;
		const double Weight = FMath::Clamp(LyingFlinchNs.Size() / Reactions.FlinchPoseFullNs, 0.0, 1.0) *
			FMath::Clamp(1.0 - (ElapsedS - LyingFlinchS) / Reactions.FlinchRecoveryS, 0.0, 1.0);
		GiveStruck(LyingFlinchBone, LyingFlinchNs, Weight);
	}
	// Anticipation (N5): the flinch's pose before the contact, eased in and out by its own clock. Once the hit's own flinch is on, only
	// what this one has beyond it is added: the two are the same pose, and laid on each other they asked for twice of it.
	const double AnticipateExtra = FMath::SmoothStep(0.0, 1.0, AnticipateWeight) - FlinchPoseWeightNow;
	FlinchPoseWeightNow = 0.0;
	if (AnticipateExtra > 0.0)
	{
		TArray<FSandboxPoseTurn> Drawn;
		PoseRig.BuildTurns(Tuning.Poses.Flinch, AnticipateExtra, Drawn);
		ScaleSideTurns(Drawn);
		for (const FSandboxPoseTurn& Each : Drawn)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// The gaze (N5): the neck turned toward what the body looks at, as a turn in the component's frame made one of the neck's own.
	if (NeckMeshIndex != INDEX_NONE && (GazeYawDeg != 0.0 || GazePitchDeg != 0.0))
	{
		const FQuat InComponent = (FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(GazeYawDeg)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(GazePitchDeg))).GetNormalized();
		const FQuat Look = (NeckRefRotation.Inverse() * InComponent * NeckRefRotation).GetNormalized();
		MergeTurn(Turns, NeckMeshIndex, Look);
	}
	// Audit 10 (life.head_level): the neck turned against the chest's tilt, so that the head stays level while the trunk leans.
	if (HeadLevelShare > 0.0 && bHeadLevelRead && NeckMeshIndex != INDEX_NONE)
	{
		FVector Axis = FVector::XAxisVector;
		double Angle = 0.0;
		FQuat::FindBetweenNormals(FVector::UpVector, HeadLevelUp).ToAxisAndAngle(Axis, Angle);
		Angle = FMath::Min(Angle * Tuning.Life.HeadLevel * FMath::SmoothStep(0.0, 1.0, HeadLevelShare), FMath::DegreesToRadians(Tuning.Life.HeadLevelMaxDeg));
		if (Angle > UE_KINDA_SMALL_NUMBER)
		{
			const FQuat InComponent(Axis, Angle);
			MergeTurn(Turns, NeckMeshIndex, (NeckRefRotation.Inverse() * InComponent * NeckRefRotation).GetNormalized());
			BehaviourView.HeadLevelMaxDeg = FMath::Max(BehaviourView.HeadLevelMaxDeg, FMath::RadiansToDegrees(Angle));
		}
	}
	// Doubled over: the pose of it, as much as is on now (FeelFrame), on top of whatever else turns the joints.
	if (DoubledWeight > 0.0)
	{
		TArray<FSandboxPoseTurn> Bend;
		PoseRig.BuildTurns(Tuning.Poses.DoubleOver, FMath::SmoothStep(0.0, 1.0, DoubledWeight), Bend);
		for (const FSandboxPoseTurn& Each : Bend)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// R3 (items c and e): the head kept off the floor, the sit and the turn, as much of each as is on now.
	if (FallRun.HeadShare > 0.0 || FallRun.SitShare > 0.0 || FallRun.TurnShare > 0.0 || FallRun.CrouchShare > 0.0 || FallRun.PalmIn[0] > 0.0 || FallRun.PalmIn[1] > 0.0 ||
		FallStepShare > 0.0)
	{
		AddFallTurns(Turns);
	}
	// R6, breath (behaviour.breath; C18): a body that lies breathes, faster after its fall and settling; the breath comes in as it lies and
	// goes as it leaves the floor, never at once. Nothing at all while the switch is 0 and no breath is left.
	if (Tuning.Behaviour.Breath > 0.0 || BreathWeight > 0.0)
	{
		const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
		const double StepS = BreathLastS >= 0.0 ? FMath::Max(ElapsedS - BreathLastS, 0.0) : 0.0;
		BreathLastS = ElapsedS;
		// Once the body has lain still for breath_after_s: not in the moment it comes to rest (its rest is read then) nor in the first
		// seconds a get-up looks at how it lies.
		const bool bBreathes = States.Now == ESandboxBodyState::Lying && Life.Breath > 0.0 && ElapsedS - States.EnteredS >= Life.BreathAfterS;
		BreathWeight = Life.BreathInS > 0.0 ? FMath::Clamp(BreathWeight + (bBreathes ? StepS : -StepS) / Life.BreathInS, 0.0, 1.0) : (bBreathes ? 1.0 : 0.0);
		BehaviourView.BreathWeightNow = BreathWeight;
		const double SinceS = bBreathes ? FMath::Max(ElapsedS - States.EnteredS, 0.0) : 0.0;
		const double Settled = Life.BreathSettleS > 0.0 ? FMath::Exp(-SinceS / Life.BreathSettleS) : 0.0;
		const double RatePerMin = Life.BreathRestPerMin + (Life.BreathEffortPerMin - Life.BreathRestPerMin) * Settled;
		BreathPhase = FMath::Fmod(BreathPhase + UE_DOUBLE_TWO_PI * RatePerMin / 60.0 * StepS, UE_DOUBLE_TWO_PI);
		// The depth the breath had while it was on: switched off, it goes by its weight alone, not at once.
		if (Life.Breath > 0.0)
		{
			BreathDepth = Life.Breath;
		}
		// Audit 10 (behaviour.breath_effort_depth): deeper after the fall as well as faster, settling as the rate does; kept as it was while
		// the breath goes, so that its depth does not step.
		if (bBreathes)
		{
			BreathEffortDepthNow = Life.BreathEffortDepth * Settled;
		}
		const double Depth = BreathDepth * (1.0 + BreathEffortDepthNow) * FMath::SmoothStep(0.0, 1.0, BreathWeight) * 0.5 * (1.0 - FMath::Cos(BreathPhase));
		// L1, the breath of a body on its chest (behaviour.breath_front): how much of the breath is the front's pose follows how far the
		// trunk's front looks at the floor, and follows it slowly: a body rolled over while it breathes changes its breath over
		// breath_front_turn_s. A breath that is only coming in takes the share the body lies by at once (nothing of it shows yet), and a
		// breath that is going, as the body leaves the floor, goes as the pose it was. Nothing of this while the switch is 0 and no share
		// is left: the breath is poses.breath alone, as before.
		if (Life.BreathFront > 0.0 || BreathFrontShare > 0.0)
		{
			if (bBreathes)
			{
				double Wanted = 0.0;
				const FVector Front = TrunkForward();
				if (Life.BreathFront > 0.0 && !Front.IsZero())
				{
					const double DownDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Front.Z, -1.0, 1.0)));
					Wanted = Life.BreathFront * (Life.BreathFrontFullDeg > Life.BreathFrontFromDeg ?
						FMath::SmoothStep(Life.BreathFrontFromDeg, Life.BreathFrontFullDeg, DownDeg) : (DownDeg >= Life.BreathFrontFromDeg ? 1.0 : 0.0));
				}
				if (Depth <= 0.0 || Life.BreathFrontTurnS <= 0.0)
				{
					BreathFrontShare = Wanted;
				}
				else
				{
					const double MostStep = StepS / Life.BreathFrontTurnS;
					BreathFrontShare += FMath::Clamp(Wanted - BreathFrontShare, -MostStep, MostStep);
				}
			}
			else if (Depth <= 0.0)
			{
				BreathFrontShare = 0.0;
			}
			if (Depth > 0.0)
			{
				BehaviourView.BreathFrontMax = FMath::Max(BehaviourView.BreathFrontMax, BreathFrontShare);
			}
		}
		// Decision 204 (behaviour.breath_sit): a body that sits slumped against something breathes by its shoulders, chest and head, by how
		// upright its trunk (the pelvis to the neck) is; followed as the front's share is. Nothing while the switch is 0 and no share is left.
		if (Life.BreathSit > 0.0 || BreathSitShare > 0.0)
		{
			if (bBreathes)
			{
				double Wanted = 0.0;
				const FSandboxSensedBody* PelvisNow = SenseBody(FName(TEXT("pelvis")));
				const FSandboxSensedBody* NeckNow = SenseBody(FName(TEXT("neck_01")));
				if (Life.BreathSit > 0.0 && PelvisNow && PelvisNow->IsValidBodyInstance() && NeckNow && NeckNow->IsValidBodyInstance())
				{
					const FVector Line = (NeckNow->GetUnrealWorldTransform().GetLocation() - PelvisNow->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
					const double FromUpDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Line.Z, -1.0, 1.0)));
					Wanted = Life.BreathSit * (Life.BreathSitFromDeg > Life.BreathSitFullDeg ?
						1.0 - FMath::SmoothStep(Life.BreathSitFullDeg, Life.BreathSitFromDeg, FromUpDeg) : (FromUpDeg <= Life.BreathSitFullDeg ? 1.0 : 0.0));
				}
				if (Depth <= 0.0 || Life.BreathFrontTurnS <= 0.0)
				{
					BreathSitShare = Wanted;
				}
				else
				{
					const double MostStep = StepS / Life.BreathFrontTurnS;
					BreathSitShare += FMath::Clamp(Wanted - BreathSitShare, -MostStep, MostStep);
				}
			}
			else if (Depth <= 0.0)
			{
				BreathSitShare = 0.0;
			}
			if (Depth > 0.0)
			{
				BehaviourView.BreathSitMax = FMath::Max(BehaviourView.BreathSitMax, BreathSitShare);
			}
		}
		if (BreathWeight <= 0.0 && !bBreathes)
		{
			// Gone: the next breath starts from a breath out, and its clock from the tick it comes back in.
			BreathPhase = 0.0;
			BreathLastS = -1.0;
		}
		if (Depth > 0.0)
		{
			const auto LayOn = [this, &Turns](const FSandboxPose& Pose, double Share)
			{
				TArray<FSandboxPoseTurn> In;
				PoseRig.BuildTurns(Pose, Share, In);
				for (const FSandboxPoseTurn& Each : In)
				{
					MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
				}
			};
			// (Decision 204: the sitting body's share comes out of the plain breath's, never out of the front's.)
			const double SitShare = FMath::Clamp(FMath::Min(BreathSitShare, 1.0 - BreathFrontShare), 0.0, 1.0);
			if (BreathFrontShare <= 0.0 && SitShare <= 0.0)
			{
				LayOn(Tuning.Poses.Breath, Depth);
			}
			else
			{
				if (BreathFrontShare + SitShare < 1.0)
				{
					LayOn(Tuning.Poses.Breath, Depth * (1.0 - BreathFrontShare - SitShare));
				}
				if (BreathFrontShare > 0.0)
				{
					LayOn(Tuning.Poses.BreathFront, Depth * BreathFrontShare);
				}
				if (SitShare > 0.0)
				{
					LayOn(Tuning.Poses.BreathSit, Depth * SitShare);
				}
			}
		}
	}
	// Audit 10 (life.stir): an upright body that was struck, fell or got up a moment ago breathes with its chest and shoulders and
	// stands a little bent, by as much of the stir as it shows now (UpdateStir). Nothing at all while none is shown.
	if (StirShow > 0.0)
	{
		const auto LayStir = [this, &Turns](const FSandboxPose& Pose, double Share)
		{
			if (Share <= 0.0)
			{
				return;
			}
			TArray<FSandboxPoseTurn> In;
			PoseRig.BuildTurns(Pose, Share, In);
			for (const FSandboxPoseTurn& Each : In)
			{
				MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
			}
		};
		LayStir(Tuning.Poses.BreathStand, Tuning.Life.StirBreath * StirShow * 0.5 * (1.0 - FMath::Cos(StirBreathPhase)));
		LayStir(Tuning.Poses.Stoop, Tuning.Life.StirStoop * StirShow);
	}
	// Decision 371 (life.hurt_leg_bend): the trunk bent to a hurt thigh while the hand lies on it (UpdateHurtLeg).
	if (HurtLegBendShare > 0.0 && Tuning.Life.HurtLegBend > 0.0)
	{
		TArray<FSandboxPoseTurn> In;
		// (Written for the left thigh.)
		PoseRig.BuildTurns(HurtLegBendSide == 1 ? FSandboxPoseTuning::Mirrored(Tuning.Poses.HurtThigh) : Tuning.Poses.HurtThigh,
			Tuning.Life.HurtLegBend * FMath::SmoothStep(0.0, 1.0, HurtLegBendShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// Decision 501 (behaviour.face_hold_stoop): the trunk bent forward while a hand holds the face (the stoop pose, by the share).
	if (FaceHoldStoopShare > 0.0 && Tuning.Behaviour.FaceHoldStoop > 0.0)
	{
		TArray<FSandboxPoseTurn> In;
		// (Decision 505, behaviour.face_hold_stoop_neck: the neck by a share of its own.)
		FSandboxPose Stoop = Tuning.Poses.Stoop;
		for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
		{
			if (FCString::Strcmp(SandboxPoseJoints[Joint], TEXT("neck_01")) == 0)
			{
				Stoop.Joints[Joint].Swing1Deg *= Tuning.Behaviour.FaceHoldStoopNeck;
				Stoop.Joints[Joint].Swing2Deg *= Tuning.Behaviour.FaceHoldStoopNeck;
				Stoop.Joints[Joint].TwistDeg *= Tuning.Behaviour.FaceHoldStoopNeck;
			}
		}
		PoseRig.BuildTurns(Stoop, Tuning.Behaviour.FaceHoldStoop * FMath::SmoothStep(0.0, 1.0, FaceHoldStoopShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// Decision 441 (reactions.knee_give_bend_deg): a knee that gives to a blow from behind is asked to fold, the hip half as far,
	// fading as its strength comes back (KneeGiveScale's time).
	if (Tuning.Reactions.KneeGiveBendDeg > 0.0 && IsUpright())
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double LastsS = Tuning.Reactions.KneeGiveS * KneeGiveAmount[Side];
			const double Left = KneeGiveAmount[Side] > 0.0 && LastsS > 0.0 ? FMath::Clamp(1.0 - (ElapsedS - KneeGiveS[Side]) / LastsS, 0.0, 1.0) : 0.0;
			if (Left <= 0.0)
			{
				KneeFoldShown[Side] = 0.0;
				continue;
			}
			FSandboxPose Fold;
			const int32 CalfJoint = BoneTable.Of(CalfBoneName[Side]).PoseJoint;
			const int32 ThighJoint = BoneTable.Of(ThighBoneName[Side]).PoseJoint;
			for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
			{
				if (Joint == CalfJoint)
				{
					Fold.Joints[Joint].Swing1Deg = Tuning.Reactions.KneeGiveBendDeg;
				}
				else if (Joint == ThighJoint)
				{
					Fold.Joints[Joint].Swing1Deg = 0.5 * Tuning.Reactions.KneeGiveBendDeg;
				}
			}
			// Brought in over a reflex's time, not in a frame (pose turns reach the muscles unblended): the fold shown rises at most
			// 1/FoldInS a second, so a give renewed by a second blow goes on from the fold it has (timed from the give's start, the
			// fold went to nothing in a frame and came back; the review of 7 December). Fixed: the knee's own give is at once, and the
			// fold follows it as a person's knee does under the weight.
			constexpr double FoldInS = 0.12;
			const double FrameS = KneeFoldAtS >= 0.0 ? FMath::Max(ElapsedS - KneeFoldAtS, 0.0) : 0.0;
			KneeFoldShown[Side] = FMath::Min(Left, KneeFoldShown[Side] + FrameS / FoldInS);
			TArray<FSandboxPoseTurn> In;
			PoseRig.BuildTurns(Fold, FMath::SmoothStep(0.0, 1.0, KneeFoldShown[Side]), In);
			for (const FSandboxPoseTurn& Each : In)
			{
				MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
			}
		}
	}
	else
	{
		KneeFoldShown[0] = KneeFoldShown[1] = 0.0;
	}
	KneeFoldAtS = ElapsedS;
	// Decision 435 (life.cover_peek): over a peek the head's cover gives up its bow of the neck, so that the look toward the player
	// (let past the gaze's bounds, StepGazeToward) starts from a head that is not bowed: added on top, its own angle back. By the
	// peek's share alone: a peek begins only under the head's cover, and the share fades over cover_peek_in_s whatever ends it (gated
	// on the cover's pose as well, the turn was gone in a frame when a step back of the player or a command took the pose away while
	// its base pose blended out over protect_blend_s: the neck's target 40 degrees down at once; the review of 7 December).
	if (CoverPeekShare > 0.0)
	{
		FSandboxPose Unbow;
		for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
		{
			if (FCString::Strcmp(SandboxPoseJoints[Joint], TEXT("neck_01")) == 0)
			{
				const FSandboxPoseAngles& Bow = Tuning.Poses.ProtectHead.Joints[Joint];
				Unbow.Joints[Joint] = FSandboxPoseAngles{ -Bow.Swing1Deg, -Bow.Swing2Deg, -Bow.TwistDeg };
			}
		}
		TArray<FSandboxPoseTurn> In;
		PoseRig.BuildTurns(Unbow, FMath::SmoothStep(0.0, 1.0, CoverPeekShare), In);
		for (const FSandboxPoseTurn& Each : In)
		{
			MergeTurn(Turns, Each.MeshBoneIndex, Each.Turn);
		}
	}
	// What the body adds for its balance and while it idles is its own, and gives way to a pose asked for from
	// outside (SetClipPose) as that pose comes in.
	const double Posed = IsPosedFromOutside() ? ClipWeight() : 0.0;
	if (Posed <= 0.0)
	{
		// The idle's motion, as much of it as the body carries now (UpdateIdle).
		if (IdleShare > 0.0)
		{
			IdleMotion.AddTurns(IdleTimeS(), FMath::SmoothStep(0.0, 1.0, IdleShare) * Tuning.Poses.IdleWeight, Turns);
		}
		AddArmTurns(Turns);
		AddArmPullTurns(Turns);
		AddStrategyTurns(Turns);
	}
	else if (Posed < 1.0)
	{
		TArray<FSandboxPoseTurn> Own;
		if (IdleShare > 0.0)
		{
			IdleMotion.AddTurns(IdleTimeS(), FMath::SmoothStep(0.0, 1.0, IdleShare) * Tuning.Poses.IdleWeight, Own);
		}
		AddArmTurns(Own);
		AddArmPullTurns(Own);
		AddStrategyTurns(Own);
		for (const FSandboxPoseTurn& Each : Own)
		{
			const FQuat Left = FQuat::MakeFromRotationVector(Each.Turn.ToRotationVector() * (1.0 - Posed));
			const int32 Bone = Each.MeshBoneIndex;
			MergeTurn(Turns, Bone, Left, /*bNormaliseNew*/ true);
		}
	}

	// Decision 247 (balance.clip_lead_trunk_upright): the leading clip's trunk turned back, on the first spine bone (its local turn that is the
	// world's turn about the level axis across the way).
	{
		const FQuat Upright = ClipLeadUpright();
		const int32 SpineBone = Upright.Equals(FQuat::Identity) ? INDEX_NONE : Mesh->GetBoneIndex(FName(TEXT("spine_01")));
		if (SpineBone != INDEX_NONE)
		{
			const FQuat BoneWorld = Mesh->GetBoneQuaternion(FName(TEXT("spine_01")), EBoneSpaces::WorldSpace);
			const FQuat Local = (BoneWorld.Inverse() * Upright * BoneWorld).GetNormalized();
			MergeTurn(Turns, SpineBone, Local);
		}
	}
	// Nothing to hand over while there is no offset now and there was none before.
	if (Turns.Num() > 0 || bPoseTurnsSet)
	{
		Animation->SetTurns(Turns);
		bPoseTurnsSet = Turns.Num() > 0;
	}
}

void USandboxBodyController::UpdateFingers(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFingers);
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxFingerTuning& Fingers = Tuning.Poses.Fingers;
	if (!Animation || !FingerRig.IsValid())
	{
		return;
	}
	if (Fingers.Weight <= 0.0)
	{
		if (bFingersSet)
		{
			Animation->SetFingerTurns(TArray<FSandboxPoseTurn>());
			bFingersSet = false;
			FMemory::Memzero(FingerShare);
		}
		return;
	}
	static const FName HandBones[2] = { TEXT("hand_l"), TEXT("hand_r") };
	TArray<FSandboxPoseTurn> Turns;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// What the body does: at rest the hand is relaxed; a body that braces has it half closed; one that goes down has
		// the fingers spread; a hand that the world pushes on lies flat.
		double Goal[4] = { 1.0, 0.0, 0.0, 0.0 };
		const FSandboxSensedBody* Hand = SenseBody(HandBones[Side]);
		const bool bCarries = Hand && Sense.SupportImpulseNs.IsValidIndex(Hand->InstanceBodyIndex) && !Sense.SupportImpulseNs[Hand->InstanceBodyIndex].IsZero();
		if (PalmRun[Side].bOn)
		{
			// L3 (behaviour.palm_hold): a hand that lays its palm on a struck place has its fingers nearly flat (flat they stand
			// off a round head like a salute's).
			Goal[0] = 0.5;
			Goal[3] = 0.5;
		}
		else if (States.Now == ESandboxBodyState::Falling && !bHeldUp)
		{
			Goal[0] = 0.0;
			Goal[2] = 1.0;
		}
		else if (bCarries && States.Now != ESandboxBodyState::Lying)
		{
			Goal[0] = 0.0;
			Goal[3] = 1.0;
		}
		else if (States.Now == ESandboxBodyState::Stagger && Tuning.Life.StaggerHands > 0.0)
		{
			// Audit 10 (life.stagger_hands): a body that catches its balance has its hands open and its fingers apart, as one that
			// goes down has; the half fist is the flinch's.
			Goal[0] = 1.0 - Tuning.Life.StaggerHands;
			Goal[2] = Tuning.Life.StaggerHands;
		}
		else if (States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger)
		{
			Goal[0] = 0.5;
			Goal[1] = 0.5;
		}
		// Decision 203: a hand the graded guard holds before the face, loosely half closed (nothing at all while it does not).
		if (GradedFace[Side] > 0.0 && !PalmRun[Side].bOn && States.Now != ESandboxBodyState::Falling && !bCarries)
		{
			const double Closed = FMath::Clamp(Tuning.Perception.GuardGradedFistShare * GradedFace[Side], 0.0, 1.0);
			Goal[0] = 1.0 - Closed;
			Goal[1] = Closed;
			Goal[2] = 0.0;
			Goal[3] = 0.0;
		}
		// Toward it with a lag: no jump, whichever pose is asked for and however often that changes.
		const bool bFirst = !bFingersSet;
		const double Follow = bFirst || Fingers.BlendS <= 0.0 ? 1.0 : 1.0 - FMath::Exp(-3.0 * DeltaTime / Fingers.BlendS);
		for (int32 Pose = 0; Pose < 4; ++Pose)
		{
			FingerShare[Side][Pose] += (Goal[Pose] - FingerShare[Side][Pose]) * Follow;
		}
		const TPair<const FSandboxFingerPose*, double> Shares[] = {
			TPair<const FSandboxFingerPose*, double>(&Fingers.Rest, FingerShare[Side][0] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Fist, FingerShare[Side][1] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Splayed, FingerShare[Side][2] * Fingers.Weight),
			TPair<const FSandboxFingerPose*, double>(&Fingers.Flat, FingerShare[Side][3] * Fingers.Weight) };
		FingerRig.BuildTurns(Side, FSandboxFingerRig::Blend(Shares), Turns);
	}
	Animation->SetFingerTurns(Turns);
	bFingersSet = true;
}

bool USandboxBodyController::SetClipPose(const FString& ClipPath, double TimeS, double Rate, FString& OutError, double LeadShare)
{
	if (!bLaysOwnClip && (PullWalk.bActive || bOwnLead))
	{
		// A pose asked for from outside ends a walk the body began by itself: the clip and its lead are the asker's, with the asker's
		// values, and nothing of the walk's rules is applied to them.
		PullWalk = FPullWalk();
		bOwnLead = false;
	}
	if (States.Now == ESandboxBodyState::GetUp)
	{
		GiveUpGetUp(ESandboxGiveUp::PosedFromOutside, TEXT("a pose was asked for from outside"));
	}
	// A lead that goes on from one that leads now: where the clip before had the pelvis, by its frame.
	const FClipLead Before = ClipLead;
	// (A chain is the asker's to set again after this: ChainClipPose.)
	ClipChain = FClipChain();
	const double BeforeTimeS = ClipHold.TimeS;
	const bool bBeforeLed = IsClipLed();
	if (!HoldClip(ClipPath, TimeS, Rate, OutError))
	{
		return false;
	}
	// Found after the hold: a clip read for the first time is added to the map, which may move every clip in it.
	const FSandboxClipPose* BeforeClip = bBeforeLed ? FindClip(Before.Path) : nullptr;
	ClipHold.bOutside = true;
	ClipLead = FClipLead();
	FTransform BeforePelvis;
	FTransform NextPelvis;
	const FSandboxClipPose* NextClip = FindClip(ClipHold.Path);
	if (LeadShare > 0.0 && BeforeClip && NextClip && BeforeClip->ReachedBodyAt(Tuning.Rig.Pelvis, BeforeTimeS, BeforePelvis) &&
		NextClip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, NextPelvis))
	{
		BeforePelvis.SetLocation(BeforePelvis.GetLocation() * Before.Scale);
		const FTransform BeforeWorld = BeforePelvis * Before.Frame;
		// Turned so that the next clip's pelvis faces as the clip before had it, by the axis of the pelvis that lies flattest.
		const FVector Axes[3] = { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector };
		int32 Flat = 0;
		for (int32 Axis = 1; Axis < 3; ++Axis)
		{
			if (FMath::Abs(BeforeWorld.GetRotation().RotateVector(Axes[Axis]).Z) < FMath::Abs(BeforeWorld.GetRotation().RotateVector(Axes[Flat]).Z))
			{
				Flat = Axis;
			}
		}
		const FVector BeforeWay = BeforeWorld.GetRotation().RotateVector(Axes[Flat]);
		const FVector NextWay = NextPelvis.GetRotation().RotateVector(Axes[Flat]);
		const FQuat Turn(FVector::UpVector, FMath::Atan2(BeforeWay.Y, BeforeWay.X) - FMath::Atan2(NextWay.Y, NextWay.X));
		const FVector NextAt = Turn.RotateVector(NextPelvis.GetLocation() * Before.Scale);
		const FVector BeforeAt = BeforeWorld.GetLocation();
		ClipLead.bActive = true;
		ClipLead.Path = ClipHold.Path;
		ClipLead.Scale = Before.Scale;
		ClipLead.Share = LeadShare;
		// Level from the clip before, height as the frame before had it.
		ClipLead.Frame = FTransform(Turn, FVector(BeforeAt.X - NextAt.X, BeforeAt.Y - NextAt.Y, Before.Frame.GetLocation().Z));
		ClipLead.bContinued = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip leads on from the clip before, where it had the pelvis"));
	}
	else if (LeadShare > 0.0)
	{
		// Decision 243's trial: the clip laid at the body's feet, its feet at the time asked for onto the body's, turned about the vertical.
		const FSandboxClipPose* Clip = FindClip(ClipHold.Path);
		const FSandboxSensedBody* BodyFeet[2] = { SenseBody(Tuning.Rig.FootLeft), SenseBody(Tuning.Rig.FootRight) };
		FTransform ClipFeet[2];
		if (Clip && BodyFeet[0] && BodyFeet[1] && Clip->ReachedBodyAt(Tuning.Rig.FootLeft, ClipHold.TimeS, ClipFeet[0]) &&
			Clip->ReachedBodyAt(Tuning.Rig.FootRight, ClipHold.TimeS, ClipFeet[1]))
		{
			const FVector BodyAt[2] = { BodyFeet[0]->GetUnrealWorldTransform().GetLocation(), BodyFeet[1]->GetUnrealWorldTransform().GetLocation() };
			// The sample's actor is taller than this body: the clip's places are scaled by the pelvis's height over the feet.
			const FSandboxSensedBody* BodyPelvis = SenseBody(Tuning.Rig.Pelvis);
			FTransform ClipPelvis;
			double Scale = 1.0;
			const bool bPelvisReached = BodyPelvis && Clip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, ClipPelvis);
			if (bPelvisReached)
			{
				const double BodyHigh = BodyPelvis->GetUnrealWorldTransform().GetLocation().Z - 0.5 * (BodyAt[0].Z + BodyAt[1].Z);
				const double ClipHigh = ClipPelvis.GetLocation().Z - 0.5 * (ClipFeet[0].GetLocation().Z + ClipFeet[1].GetLocation().Z);
				Scale = LeadValues().Scale > 0.5 && ClipHigh > 1.0 ? FMath::Clamp(BodyHigh / ClipHigh, 0.5, 1.5) : 1.0;
			}
			const FVector ClipAt[2] = { ClipFeet[0].GetLocation() * Scale, ClipFeet[1].GetLocation() * Scale };
			// Turned by the pelvis (the clip's is this body's pelvis as the clip turns it): the pelvis's axis that lies flattest. (By the
			// feet, a clip whose feet do not stand side by side was laid 46 degrees off.)
			double Yaw = 0.0;
			if (bPelvisReached)
			{
				const FQuat BodyTurn = BodyPelvis->GetUnrealWorldTransform().GetRotation();
				const FQuat ClipTurn = ClipPelvis.GetRotation();
				const FVector Axes[3] = { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector };
				int32 Flat = 0;
				for (int32 Axis = 1; Axis < 3; ++Axis)
				{
					if (FMath::Abs(BodyTurn.RotateVector(Axes[Axis]).Z) < FMath::Abs(BodyTurn.RotateVector(Axes[Flat]).Z))
					{
						Flat = Axis;
					}
				}
				const FVector BodyWay = BodyTurn.RotateVector(Axes[Flat]);
				const FVector ClipWay = ClipTurn.RotateVector(Axes[Flat]);
				Yaw = FMath::Atan2(BodyWay.Y, BodyWay.X) - FMath::Atan2(ClipWay.Y, ClipWay.X);
			}
			// R4's steps every way (balance.clip_lead_lay_facing): turned so that the clip's own facing, +y of the sample's root, is the body's,
			// not its pelvis onto the body's (the sample's stances turn the pelvis from the facing: the neutral set's by 15.6 degrees, which sent
			// a step to the left 15.6 degrees off its way).
			// (R4's stumbles: along the led way the hit dropped, StumbleLayWay, whatever clip_lead_lay_facing says.)
			// (A pull's walk: by the facing that lays the clip's way along the pull, OwnLayFacing.)
			if (Tuning.Balance.ClipLeadLayFacing > 0.5 || !StumbleLayWay.IsZero() || !OwnLayFacing.IsZero())
			{
				const double ByPelvisDeg = FMath::RadiansToDegrees(Yaw);
				const FVector Facing = !StumbleLayWay.IsZero() ? StumbleLayWay : !OwnLayFacing.IsZero() ? OwnLayFacing : BodyFacing();
				Yaw = FMath::Atan2(Facing.Y, Facing.X) - FMath::Atan2(1.0, 0.0);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip is turned by the body's facing, %.1f degrees (by the pelvis it would be %.1f)"),
					FMath::RadiansToDegrees(Yaw), ByPelvisDeg);
			}
			const FQuat Turn(FVector::UpVector, Yaw);
			const FVector BodyMiddle = 0.5 * (BodyAt[0] + BodyAt[1]);
			const FVector ClipMiddle = Turn.RotateVector(0.5 * (ClipAt[0] + ClipAt[1]));
			FVector Shift = BodyMiddle - ClipMiddle;
			// Decision 244's trial (balance.clip_lead_lay_by_stance): by the foot that stands, along the floor; the height as by the middle.
			if (LeadValues().LayByStance > 0.5)
			{
				double Moves[2] = { 0.0, 0.0 };
				for (int32 Side = 0; Side < 2; ++Side)
				{
					FTransform Later;
					if (Clip->ReachedBodyAt(Side == 0 ? Tuning.Rig.FootLeft : Tuning.Rig.FootRight, ClipHold.TimeS + 0.3, Later))
					{
						Moves[Side] = FVector::Dist2D(Later.GetLocation(), ClipFeet[Side].GetLocation());
					}
				}
				const int32 Stance = Moves[0] <= Moves[1] ? 0 : 1;
				const FVector ClipStance = Turn.RotateVector(ClipAt[Stance]);
				Shift = FVector(BodyAt[Stance].X - ClipStance.X, BodyAt[Stance].Y - ClipStance.Y, Shift.Z);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip is laid by its %s foot, which stands (the other moves %.1f cm in its first 0.3 s)"),
					Stance == 0 ? TEXT("left") : TEXT("right"), Moves[1 - Stance]);
			}
			// R4's steps every way (balance.clip_lead_lay_pelvis): along the floor by the pelvis, the clip's over the body's; the height as before.
			// (The feet the clip has down stay where the body's stand, clip_lead_feet_own.)
			if ((LeadValues().LayPelvis > 0.5 || !StumbleLayWay.IsZero()) && bPelvisReached)
			{
				const FVector BodyPelvisAt = BodyPelvis->GetUnrealWorldTransform().GetLocation();
				const FVector ClipPelvisAt = Turn.RotateVector(ClipPelvis.GetLocation() * Scale);
				const FVector ByFeet = Shift;
				Shift = FVector(BodyPelvisAt.X - ClipPelvisAt.X, BodyPelvisAt.Y - ClipPelvisAt.Y, Shift.Z);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip is laid by its pelvis, %.1f cm along the floor from where its feet would lay it"),
					FVector::Dist2D(Shift, ByFeet));
			}
			ClipLead.bActive = true;
			ClipLead.Path = ClipHold.Path;
			ClipLead.Frame = FTransform(Turn, Shift);
			ClipLead.Share = LeadShare;
			ClipLead.Scale = Scale;
			// The legs are the clip's: the feet's placements, laid over the pose after it, are let go.
			ReleaseFootTargets();
			// (Read only: the clip's feet and pelvis over its length, in its own space, for choosing where two clips join.)
			for (double At = 0.0; At <= Clip->GetLengthS() + 1.0e-6; At += 0.05)
			{
				FTransform L, R, P, Top;
				if (Clip->ReachedBodyAt(Tuning.Rig.FootLeft, At, L) && Clip->ReachedBodyAt(Tuning.Rig.FootRight, At, R) && Clip->ReachedBodyAt(Tuning.Rig.Pelvis, At, P) &&
					Clip->ReachedBodyAt(Tuning.Rig.Chest, At, Top))
				{
					// (Decision 247, read only: the trunk's lean from the vertical, the pelvis to the chest, along the clip's way +y, degrees.)
					const FVector Trunk = Top.GetLocation() - P.GetLocation();
					const double LeanDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Y, Trunk.Z));
					// (Decision 246, read only: each foot's tilt from how the body's own foot is turned now, standing flat: the angle of the
					// foot's turn about a level axis, degrees, + toe up. The clip's frame turns about the vertical only.)
					double Tilt[2] = { 0.0, 0.0 };
					for (int32 Side = 0; Side < 2; ++Side)
					{
						const FSandboxSensedBody* Own = BodyFeet[Side];
						const FQuat Clipped = Turn * (Side == 0 ? L : R).GetRotation();
						const FQuat Delta = Clipped * Own->GetUnrealWorldTransform().GetRotation().Inverse();
						FQuat Level;
						FQuat Twist;
						Delta.ToSwingTwist(FVector::UpVector, Level, Twist);
						// (The body faces +y.)
						const FVector Moved = Level.RotateVector(FVector::YAxisVector);
						Tilt[Side] = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Moved.Z, -1.0, 1.0)));
					}
					UE_LOG(LogSandbox, Display, TEXT("Body controller: clip at %.2f s: left foot (%.1f, %.1f, %.1f), right foot (%.1f, %.1f, %.1f), pelvis (%.1f, %.1f, %.1f); tilts %+.1f and %+.1f; trunk %+.1f"), At,
						L.GetLocation().X, L.GetLocation().Y, L.GetLocation().Z, R.GetLocation().X, R.GetLocation().Y, R.GetLocation().Z,
						P.GetLocation().X, P.GetLocation().Y, P.GetLocation().Z, Tilt[0], Tilt[1], LeanDeg);
				}
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip leads the body, laid at its feet turned by %.1f degrees and scaled by %.3f, up to %.2f of the carry"),
				FMath::RadiansToDegrees(Yaw), Scale, LeadShare);
		}
		else
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the clip cannot lead the body: its feet or the body's are not found"));
		}
	}
	return true;
}

namespace
{
	/**
	 * Every clip this process has read, by all that its reading depends on (AQ-2): the mesh's skeleton, the physics asset's joints,
	 * the pelvis, the joints the muscles hold and the clip's own key. Read the same, a clip is the same to the bit, so a body takes
	 * what another body of the process read before it (the first get-up took 0.18 s to read its library's 36 clips). The game
	 * thread's alone.
	 */
	TMap<FString, TSharedRef<const FSandboxClipPose>>& ProcessClips()
	{
		static TMap<FString, TSharedRef<const FSandboxClipPose>> Kept;
		return Kept;
	}
}

TSharedPtr<const FSandboxClipPose> USandboxBodyController::ProcessClip(const FString& Path, const FString& Key, bool bMirror, FString& OutError) const
{
	SANDBOX_SCOPE(ReadClip);
	// Every joint the muscles hold. The body of the head takes the head's own orientation; arms and legs point
	// where the clip's point.
	TArray<FSandboxClipJoint> Joints;
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	static const FName HeadBone(TEXT("head"));
	for (const FMuscle& Muscle : Muscles)
	{
		FSandboxClipJoint& Joint = Joints.AddDefaulted_GetRef();
		Joint.ChildBone = Muscle.ChildBone;
		Joint.ParentBone = Muscle.ParentBone;
		Joint.bAlignDirection = Muscle.Group == ESandboxMuscleGroup::Arms || Muscle.Group == ESandboxMuscleGroup::Legs;
		if (Muscle.ChildBone == Tuning.Rig.Head && Muscle.ChildBone != HeadBone)
		{
			// Only a head bone that this body carries: below its bone, with no body of its own.
			for (int32 Bone = Skeleton.FindBoneIndex(HeadBone); Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
			{
				const FName Name = Skeleton.GetBoneName(Bone);
				if (Name == Muscle.ChildBone)
				{
					Joint.OrientationBone = HeadBone;
					break;
				}
				if (Mesh->GetBodyInstance(Name))
				{
					break;
				}
			}
		}
	}
	TStringBuilder<1024> CacheKey;
	CacheKey << GetPathNameSafe(Mesh->GetSkeletalMeshAsset()) << TEXT("|") << GetPathNameSafe(Mesh->GetPhysicsAsset()) << TEXT("|")
		<< Tuning.Rig.Pelvis << TEXT("|") << Key << TEXT("|");
	for (const FSandboxClipJoint& Joint : Joints)
	{
		CacheKey << Joint.ChildBone << TEXT(",") << Joint.ParentBone << TEXT(",") << Joint.OrientationBone << TEXT(",") << (Joint.bAlignDirection ? TEXT("1") : TEXT("0")) << TEXT(";");
	}
	const FString CacheName(CacheKey.ToView());
	if (const TSharedRef<const FSandboxClipPose>* Kept = ProcessClips().Find(CacheName))
	{
		return *Kept;
	}
	const UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *Path);
	if (!Sequence)
	{
		OutError = FString::Printf(TEXT("no animation at '%s' (the clips of Epic's Game Animation Sample come with Tools\\fetch-sample-anims.ps1)"), *Path);
		return nullptr;
	}
	FSandboxClipPose Clip;
	if (!Clip.Load(Sequence, Mesh, Tuning.Rig.Pelvis, Joints, OutError, bMirror))
	{
		return nullptr;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: clip '%s' read, %d keys over %.2f s"), *Key, Clip.GetKeyCount(), Clip.GetLengthS());
	const TSharedRef<const FSandboxClipPose> Made = MakeShared<const FSandboxClipPose>(MoveTemp(Clip));
	ProcessClips().Add(CacheName, Made);
	return Made;
}

void USandboxBodyController::ClipPathOf(const FString& ClipPath, FString& OutPath, FString& OutKey, bool& bOutMirror)
{
	// "/Game/Folder/Clip" is the object "/Game/Folder/Clip.Clip". A path that ends in the mirror's mark ("|mirror", R2's step 8) is the
	// clip read as its mirror image, kept by the path with the mark.
	OutPath = ClipPath;
	bOutMirror = OutPath.EndsWith(FSandboxMotionLibrary::MirrorMark);
	if (bOutMirror)
	{
		OutPath.LeftChopInline(FCString::Strlen(FSandboxMotionLibrary::MirrorMark));
	}
	int32 Slash = INDEX_NONE;
	if (!OutPath.Contains(TEXT(".")) && OutPath.FindLastChar(TEXT('/'), Slash))
	{
		OutPath += TEXT(".") + OutPath.Mid(Slash + 1);
	}
	OutKey = bOutMirror ? OutPath + FSandboxMotionLibrary::MirrorMark : OutPath;
}

const FSandboxClipPose* USandboxBodyController::FindOrReadClip(const FString& ClipPath, FString& OutPath, FString& OutError)
{
	USandboxAnimInstance* Animation = bStarted ? AnimInstance() : nullptr;
	if (!Animation)
	{
		OutError = TEXT("The body is not started, or its mesh has no sandbox animation instance");
		return nullptr;
	}
	FString Path;
	FString Key;
	bool bMirror = false;
	ClipPathOf(ClipPath, Path, Key, bMirror);
	if (!Clips.Contains(Key))
	{
		const TSharedPtr<const FSandboxClipPose> Clip = ProcessClip(Path, Key, bMirror, OutError);
		if (!Clip)
		{
			return nullptr;
		}
		Clips.Add(Key, Clip.ToSharedRef());
	}
	OutPath = Key;
	return FindClip(Key);
}

void USandboxBodyController::WarmClips()
{
	// AQ-2: the clips the get-up's library reads, read now into the process's clips (and not into this body's: the body takes them
	// when it first asks, as before), so that the first get-up does not stop for them. Read here as ReadMotionSpec reads it; a spec
	// that cannot be read is told of by the first get-up, as before.
	SANDBOX_SCOPE(WarmClips);
	const FString File = FPaths::IsRelative(Tuning.Motion.Library) ? FPaths::Combine(FPaths::ProjectDir(), Tuning.Motion.Library) : Tuning.Motion.Library;
	FSandboxMotionSpec Spec;
	FString Error;
	if (!FSandboxMotionSpec::Read(File, Spec, Error))
	{
		return;
	}
	int32 Read = 0;
	for (int32 ClipIndex = 0; ClipIndex < Spec.Clips.Num(); ++ClipIndex)
	{
		for (int32 Mirrored = 0; Mirrored < (Spec.Clips[ClipIndex].bMirror ? 2 : 1); ++Mirrored)
		{
			FString Path;
			FString Key;
			bool bMirror = false;
			ClipPathOf(Spec.KeyOf(ClipIndex, Mirrored != 0), Path, Key, bMirror);
			Read += ProcessClip(Path, Key, bMirror, Error) ? 1 : 0;
		}
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: %d clips of the get-up's library at hand"), Read);
}

const FSandboxClipPose* USandboxBodyController::ReadClip(const FString& ClipPath, FString& OutError)
{
	FString Path;
	return FindOrReadClip(ClipPath, Path, OutError);
}

void USandboxBodyController::GetMuscleJoints(TArray<TPair<FName, FName>>& OutJoints) const
{
	OutJoints.Reset();
	for (const FMuscle& Muscle : Muscles)
	{
		OutJoints.Emplace(Muscle.ChildBone, Muscle.ParentBone);
	}
}

bool USandboxBodyController::HoldClip(const FString& ClipPath, double TimeS, double Rate, FString& OutError)
{
	SANDBOX_SCOPE(HoldClip);
	FString Path;
	const FSandboxClipPose* Read = FindOrReadClip(ClipPath, Path, OutError);
	if (!Read)
	{
		return false;
	}
	const FSandboxClipPose& Clip = *Read;
	if (!ClipHold.Path.IsEmpty() && ClipHold.Last.Num() > 0)
	{
		// From the clip pose the target has now, so that it does not jump.
		ClipHold.From = ClipHold.Last;
		ClipHold.FromPart.Reset();
		ClipHold.FromPelvis = ClipHold.LastPelvis;
		ClipHold.CrossShare = 0.0;
	}
	else
	{
		ClipHold = FClipHold();
	}
	ClipHold.Path = Path;
	ClipHold.TimeS = FMath::Clamp(TimeS, 0.0, Clip.GetLengthS());
	ClipHold.Rate = Rate;
	ClipHold.CrossS = 0.0;
	ClipHold.bReleased = false;
	ClipHold.bOutside = false;
	if (ClipHold.CrossShare >= 1.0)
	{
		ClipHold.LastPelvis = Clip.PelvisAt(ClipHold.TimeS);
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the pose of clip '%s' at %.2f s is asked for at %.3f s (rate %.2f)"), *Path, ClipHold.TimeS, ElapsedS, Rate);
	return true;
}

void USandboxBodyController::ChainClipPose(const FString& ThenPath, double LeaveS, double FromS, bool bReleaseAtEnd)
{
	ClipChain.Path = ThenPath;
	ClipChain.LeaveS = LeaveS;
	ClipChain.FromS = FromS;
	ClipChain.bReleaseAtEnd = bReleaseAtEnd;
}

void USandboxBodyController::ReleaseClipPose()
{
	ClipChain = FClipChain();
	if (ClipLead.bActive)
	{
		// Decision 243's trial: the body stands where the clip led it: its feet placed where they are, and the assist's anchors planted
		// there anew at the next tick (as after a step, FollowSupport), not left where the body stood before the clip.
		ClipLead.bActive = false;
		bPlacingAfterLead = !bLeadDroppedEarly;
		for (int32 Each = 0; Each < 2; ++Each)
		{
			PlaceFoot(Each, EPlacement::Planted, FlatFootPoint(Each), EFrame::Anchor, Tuning.Balance.AnchorFollowS);
		}
		bPlacingAfterLead = false;
		// The anchors where the body stands now, as a body that stands after a stagger has them (EnterState).
		if (IsUpright())
		{
			bClipLeadEnding = true;
			EnterState(ESandboxBodyState::Standing, TEXT("the clip's lead ends; the feet are planted where they stand"));
			bClipLeadEnding = false;
		}
	}
	if (!ClipHold.Path.IsEmpty() && !ClipHold.bReleased)
	{
		ClipHold.bReleased = true;
		ClipHold.Rate = 0.0;
		// Decision 436 (balance.pull_walk_turn_fade_s): a turned walk's clip, let go, fades over a time of its own. Over poses.blend_s's
		// 0.4 s, from a step set down or dropped behind a hand that holds on, the leg's placement bent a knee the other way for three
		// frames as the layer came down through a third of its weight (calf_r 28, then -30, then 36 degrees): a thigh's or a foot's
		// command jumped 520 to 616 N*m in 10 of 26 pulls to a side that stopped.
		ClipHold.FadeS = (PullWalk.bTurned || bTurnedRelease) && Tuning.Balance.PullWalkTurnFadeS > 0.0 ? FMath::Max(Tuning.Poses.BlendS, Tuning.Balance.PullWalkTurnFadeS) : 0.0;
		// L6 (getup.start_order): a layer let go in the middle of a start that crosses part by part goes on from the pose it
		// handed over last, by one share and at the start's own pace. (Switched from each part's share to one share of the
		// same cross, the trunk's target stepped back and the legs' forward by up to 0.43 of the way in one frame; and at the
		// ordered start's longer pace an attempt given up at its first tick left the body lying exactly as it had, the matcher
		// chose the same start, and it was given up again: 30 such attempts on three seeds for 6.)
		if (ClipHold.FromPart.Num() > 0 && ClipHold.CrossShare < 1.0)
		{
			// (Last is this cross's own or empty: the ordered start empties it. Given up before a pose was handed over, the
			// layer goes on from the body's own pose, as it began.)
			if (ClipHold.Last.Num() == ClipHold.From.Num())
			{
				ClipHold.From = ClipHold.Last;
				ClipHold.FromPelvis = ClipHold.LastPelvis;
				ClipHold.CrossShare = 0.0;
			}
			ClipHold.CrossS = Tuning.GetUp.StartBlendS;
		}
		ClipHold.FromPart.Reset();
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip's pose is let go at %.3f s"), ElapsedS);
	}
}

void USandboxBodyController::DropClipLead(const FString& Why)
{
	if (!IsClipLed())
	{
		return;
	}
	++ClipLeadDrops;
	ClipLeadLastDropS = ElapsedS;
	if (ClipLeadDroppedS < 0.0)
	{
		ClipLeadDroppedS = ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip's lead is dropped at %.3f s, the body its own: %s"), ElapsedS, *Why);
	// The world's pull goes in this tick (a hit takes authority away at once: the authority rule), not over the release's clock: what the
	// hits leave of the share is nothing, and it does not come back while the pull fades (UpdateCarry).
	HitFree = FMath::Min(HitFree, 0.0);
	// As at a lead's end: the feet planted where they stand, the body stood anew where it is (the assist anchored there), the clip's pose let
	// go over poses.blend_s from where it was.
	ReleaseClipPose();
	// The body judges its balance again in this tick: the pose that fades is no longer one asked for from outside (UpdateState).
	ClipHold.bOutside = false;
}

int32 USandboxBodyController::ClipSwingingFoot() const
{
	const FSandboxClipPose* Clip = IsClipLed() ? FindClip(ClipLead.Path) : nullptr;
	if (!Clip)
	{
		return INDEX_NONE;
	}
	constexpr double BackS = 1.0 / 30.0;
	const FName FootBones[2] = { Tuning.Rig.FootLeft, Tuning.Rig.FootRight };
	int32 Fastest = INDEX_NONE;
	double FastestMps = Tuning.Balance.ClipLeadPlantMps;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Now;
		FTransform Before;
		if (Clip->ReachedBodyAt(FootBones[Side], ClipHold.TimeS, Now) && Clip->ReachedBodyAt(FootBones[Side], FMath::Max(ClipHold.TimeS - BackS, 0.0), Before))
		{
			const double SpeedMps = FVector::Dist2D(Now.GetLocation(), Before.GetLocation()) * ClipLead.Scale * 0.01 / BackS;
			if (SpeedMps >= FastestMps)
			{
				Fastest = Side;
				FastestMps = SpeedMps;
			}
		}
	}
	return Fastest;
}

bool USandboxBodyController::IsStumbleHit(const FVector& HitNs, double& OutFromWayDeg, double& OutAlongMps) const
{
	OutFromWayDeg = 180.0;
	OutAlongMps = 0.0;
	// The led clip's way: its own facing, +y of the sample's root, as its frame lays it in the world.
	FVector Way = ClipLead.Frame.GetRotation().RotateVector(FVector::YAxisVector);
	Way.Z = 0.0;
	const FVector Push(HitNs.X, HitNs.Y, 0.0);
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	if (!IsClipLed() || !Way.Normalize() || Push.IsNearlyZero() || !Pelvis)
	{
		return false;
	}
	OutFromWayDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Push.GetSafeNormal() | Way, -1.0, 1.0)));
	OutAlongMps = (Pelvis->GetUnrealWorldVelocity() | Way) * 0.01;
	return OutFromWayDeg <= Tuning.Balance.ClipStumbleConeDeg && OutAlongMps >= Tuning.Balance.ClipStumbleMinMps;
}

void USandboxBodyController::ArmStumble(const FVector& HitNs)
{
	PendingStumble = FPendingStumble();
	if (Tuning.Balance.ClipStumble <= 0.5 || !IsClipLed())
	{
		return;
	}
	// The led clip's way: its own facing, +y of the sample's root, as its frame lays it in the world.
	FVector Way = ClipLead.Frame.GetRotation().RotateVector(FVector::YAxisVector);
	Way.Z = 0.0;
	const FVector Push(HitNs.X, HitNs.Y, 0.0);
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	if (!Way.Normalize() || Push.IsNearlyZero() || !Pelvis)
	{
		return;
	}
	const double FromWayDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Push.GetSafeNormal() | Way, -1.0, 1.0)));
	const double AlongMps = (Pelvis->GetUnrealWorldVelocity() | Way) * 0.01;
	if (FromWayDeg > Tuning.Balance.ClipStumbleConeDeg || AlongMps < Tuning.Balance.ClipStumbleMinMps)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no stumble: the hit is %.0f degrees from the led way, the pelvis goes %.2f m/s along it"), FromWayDeg, AlongMps);
		return;
	}
	PendingStumble.AtS = ElapsedS + Tuning.Balance.ClipStumbleAfterS;
	PendingStumble.Way = Way;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a stumble is armed for %.3f s: the hit is %.0f degrees from the led way, the pelvis goes %.2f m/s along it"),
		PendingStumble.AtS, FromWayDeg, AlongMps);
}

void USandboxBodyController::UpdateStumble()
{
	SANDBOX_SCOPE(UpdateStumble);
	if (PendingStumble.AtS < 0.0 || ElapsedS < PendingStumble.AtS - 1.0e-6)
	{
		return;
	}
	const FVector Way = PendingStumble.Way;
	PendingStumble = FPendingStumble();
	if (Tuning.Balance.ClipStumble <= 0.5 || IsClipLed() || States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the stumble is not led: the body is %s"), FSandboxBodyTuning::StateName(States.Now));
		return;
	}
	// The body's lower foot is the one the stumble has down as its lead begins.
	const FSandboxSensedBody* Feet[2] = { SenseBody(Tuning.Rig.FootLeft), SenseBody(Tuning.Rig.FootRight) };
	if (!Feet[0] || !Feet[1])
	{
		return;
	}
	const bool bLeft = Feet[0]->GetUnrealWorldTransform().GetLocation().Z <= Feet[1]->GetUnrealWorldTransform().GetLocation().Z;
	const FSandboxBalanceTuning& B = Tuning.Balance;
	const FString& Clip = bLeft ? B.ClipStumbleLeft : B.ClipStumbleRight;
	FString Error;
	StumbleLayWay = Way;
	const bool bLed = SetClipPose(Clip, bLeft ? B.ClipStumbleLeftFromS : B.ClipStumbleRightFromS, 1.0, Error, 1.0);
	StumbleLayWay = FVector::ZeroVector;
	ClipLead.bStumble = bLed;
	if (!bLed)
	{
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: the stumble cannot be led: %s"), *Error);
		return;
	}
	ChainClipPose(bLeft ? B.ClipStumbleLeftStop : B.ClipStumbleRightStop, bLeft ? B.ClipStumbleLeftLeaveS : B.ClipStumbleRightLeaveS,
		bLeft ? B.ClipStumbleLeftStopFromS : B.ClipStumbleRightStopFromS, true);
	++ClipStumbles;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the body stumbles at %.3f s, led through %s from its %s foot"), ElapsedS, *Clip, bLeft ? TEXT("left") : TEXT("right"));
}

bool USandboxBodyController::GetClipPose(FString& OutClipPath, double& OutTimeS, double& OutWeight) const
{
	OutClipPath = ClipHold.Path;
	OutTimeS = ClipHold.TimeS;
	OutWeight = ClipWeight();
	return !ClipHold.Path.IsEmpty();
}

bool USandboxBodyController::GetClipPelvis(FTransform& OutPelvis, double& OutWeight) const
{
	OutPelvis = ClipHold.LastPelvis;
	OutWeight = ClipWeight();
	return !ClipHold.Path.IsEmpty();
}

void USandboxBodyController::UpdateClipPose(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateClipPose);
	if (ClipHold.Path.IsEmpty())
	{
		return;
	}
	// Decision 244's trial (ChainClipPose): the next clip leads on where this one is left; the chain's last is let go at its end.
	if (IsClipLed() && !ClipChain.Path.IsEmpty() && ClipHold.TimeS >= ClipChain.LeaveS - 1.0e-6)
	{
		const FString Next = ClipChain.Path;
		const bool bRelease = ClipChain.bReleaseAtEnd;
		const double Rate = ClipHold.Rate;
		// (Decision 274: a step the lead finishes after a hit is finished in the next clip as well.)
		const int32 FinishSide = ClipLead.FinishSide;
		const double FinishUntilS = ClipLead.FinishUntilS;
		const bool bFinishToStop = ClipLead.bFinishToStop;
		FString Error;
		ClipChain.Path.Reset();
		// (The chain's next clip is asked for by whoever chained it: not an ask from outside.)
		TGuardValue<bool> OwnClip(bLaysOwnClip, true);
		if (!SetClipPose(Next, ClipChain.FromS, Rate, Error, ClipLead.Share))
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the next clip of the chain cannot lead: %s"), *Error);
		}
		ClipLead.FinishSide = FinishSide;
		ClipLead.FinishUntilS = FinishUntilS;
		ClipLead.bFinishToStop = bFinishToStop;
		ClipChain.bReleaseAtEnd = bRelease;
	}
	else if (IsClipLed() && ClipChain.Path.IsEmpty() && ClipChain.bReleaseAtEnd)
	{
		const FSandboxClipPose* Ending = FindClip(ClipHold.Path);
		if (Ending && ClipHold.TimeS >= Ending->GetLengthS() - 1.0e-6)
		{
			ReleaseClipPose();
		}
	}
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxClipPose* Clip = FindClip(ClipHold.Path);
	if (!Animation || !Clip)
	{
		ClipHold = FClipHold();
		return;
	}
	const double Step = Tuning.Poses.BlendS > 0.0 ? DeltaTime / Tuning.Poses.BlendS : 1.0;
	const double OutStep = ClipHold.bReleased && ClipHold.FadeS > 0.0 ? DeltaTime / ClipHold.FadeS : Step;
	ClipHold.Share = FMath::Clamp(ClipHold.Share + (ClipHold.bReleased ? -OutStep : Step), 0.0, 1.0);
	ClipHold.CrossShare = FMath::Min(ClipHold.CrossShare + (ClipHold.CrossS > 0.0 ? DeltaTime / ClipHold.CrossS : Step), 1.0);
	if (ClipHold.bReleased && ClipHold.Share <= 0.0)
	{
		Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
		ClipHold = FClipHold();
		return;
	}
	ClipHold.TimeS = FMath::Clamp(ClipHold.TimeS + ClipHold.Rate * DeltaTime * ClipLeadPace(DeltaTime), 0.0, Clip->GetLengthS());
	TArray<FSandboxPoseBone> Bones;
	Clip->Evaluate(ClipHold.TimeS, Bones);
	ClipHold.LastPelvis = Clip->PelvisAt(ClipHold.TimeS);
	if (ClipHold.CrossShare < 1.0 && ClipHold.From.Num() == Bones.Num())
	{
		// L6 (getup.start_order): a get-up's start crosses part by part, each part by its own share; the pelvis with the trunk.
		// (A layer that is let go has no parts: ReleaseClipPose.)
		const bool bByPart = ClipHold.FromPart.Num() == Bones.Num();
		const double Over = bByPart ? StartPartOver(0) : FMath::SmoothStep(0.0, 1.0, ClipHold.CrossShare);
		ClipHold.LastPelvis = FTransform(FQuat::Slerp(ClipHold.FromPelvis.GetRotation(), ClipHold.LastPelvis.GetRotation(), Over).GetNormalized(),
			FMath::Lerp(ClipHold.FromPelvis.GetLocation(), ClipHold.LastPelvis.GetLocation(), Over));
		for (int32 Index = 0; Index < Bones.Num(); ++Index)
		{
			const double BoneOver = bByPart ? StartPartOver(ClipHold.FromPart[Index]) : Over;
			Bones[Index].Rotation = FQuat::Slerp(ClipHold.From[Index].Rotation, Bones[Index].Rotation, BoneOver).GetNormalized();
		}
	}
	Animation->SetLayer(Bones, ClipWeight());
	ClipHold.Last = MoveTemp(Bones);
}

FQuat USandboxBodyController::ClipLeadUpright() const
{
	const FSandboxClipPose* Clip = LeadValues().TrunkUpright > 0.0 && IsClipLed() ? FindClip(ClipLead.Path) : nullptr;
	FTransform Pelvis;
	FTransform Chest;
	if (!Clip || !Clip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, Pelvis) || !Clip->ReachedBodyAt(Tuning.Rig.Chest, ClipHold.TimeS, Chest))
	{
		return FQuat::Identity;
	}
	// In the clip's space its way is +y and the level axis across it +x: a trunk leaning along +y is turned back by a turn about +x.
	const FVector Trunk = Chest.GetLocation() - Pelvis.GetLocation();
	const double Lean = FMath::Atan2(Trunk.Y, Trunk.Z);
	if (Lean <= 0.0)
	{
		return FQuat::Identity;
	}
	const FVector Across = ClipLead.Frame.GetRotation().RotateVector(FVector::XAxisVector);
	return FQuat(Across, LeadValues().TrunkUpright * Lean);
}

FVector USandboxBodyController::BodyFacing() const
{
	// Each foot's turn about the vertical since Start, as the support frame takes it (each later foot on the first one's side of the seam),
	// read from the feet's bodies, not the assist's targets: a lead lets the assist go.
	double YawSum = 0.0;
	double FirstYaw = 0.0;
	int32 Feet = 0;
	for (const FAssist& Assist : Assists)
	{
		const FSandboxSensedBody* Foot = Assist.Slot == EAssistSlot::Feet ? SenseBody(FootBoneName[Assist.Side]) : nullptr;
		if (!Foot || !Foot->IsValidBodyInstance())
		{
			continue;
		}
		FQuat Tilt;
		FQuat Twist;
		(Foot->GetUnrealWorldTransform().GetRotation() * Assist.StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Twist);
		const double Yaw = Twist.GetTwistAngle(FVector::UpVector);
		if (Feet == 0)
		{
			FirstYaw = Yaw;
		}
		YawSum += FSandboxBodyProbe::OnSideOf(Yaw, FirstYaw);
		++Feet;
	}
	const FQuat Turned = FQuat(FVector::UpVector, Feet > 0 ? YawSum / Feet : 0.0) * StartSpace.GetRotation();
	FVector Facing = Turned.RotateVector(FVector::YAxisVector);
	Facing.Z = 0.0;
	return Facing.GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector);
}

double USandboxBodyController::ClipLeadPace(double DeltaTime)
{
	const FSandboxClipPose* Clip = IsClipLed() && LeadValues().UnloadShare > 0.0 && Sense.Balance.bValid && WeightN > 0.0 ? FindClip(ClipLead.Path) : nullptr;
	if (!Clip)
	{
		return 1.0;
	}
	// (balance.clip_lead_unload_first) Only before the first step from standing.
	if (LeadValues().UnloadFirst > 0.5 && (ClipLead.bContinued || ClipLead.bLifted) && ClipLead.WaitSide < 0)
	{
		ClipLead.ShiftCm -= ClipLead.ShiftCm.GetClampedToMaxSize(Tuning.Balance.ClipLeadShiftCmPerS * DeltaTime);
		return 1.0;
	}
	const FName FootBones[2] = { Tuning.Rig.FootLeft, Tuning.Rig.FootRight };
	int32 Lifting = INDEX_NONE;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Now;
		FTransform Soon;
		if (!ClipLead.bPlanted[Side] || !Clip->ReachedBodyAt(FootBones[Side], ClipHold.TimeS, Now) ||
			!Clip->ReachedBodyAt(FootBones[Side], FMath::Min(ClipHold.TimeS + 0.1, Clip->GetLengthS()), Soon))
		{
			continue;
		}
		const bool bLifts = FVector::Dist2D(Now.GetLocation(), Soon.GetLocation()) * ClipLead.Scale > 2.0 ||
			(Soon.GetLocation().Z - Now.GetLocation().Z) * ClipLead.Scale > 1.5;
		// Only onto a foot the clip has down and the body has on the floor: a heel that rises while the other foot is still in the air is
		// the clip's push off, not a foot to unload (waited for, the clip stood 0.6 s with the other foot held up).
		const bool bOtherDown = ClipLead.bPlanted[1 - Side] && Sense.Balance.FootForceN[1 - Side] > 0.0;
		if (bLifts && bOtherDown && Sense.Balance.FootForceN[Side] > LeadValues().UnloadShare * WeightN)
		{
			Lifting = Side;
		}
	}
	const bool bWait = Lifting != INDEX_NONE && ClipLead.WaitS < Tuning.Balance.ClipLeadWaitMaxS;
	const double Move = Tuning.Balance.ClipLeadShiftCmPerS * DeltaTime;
	if (bWait)
	{
		if (ClipLead.WaitSide != Lifting)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip waits at %.2f s for the %s foot to unload (%.0f N)"), ClipHold.TimeS,
				Lifting == 0 ? TEXT("left") : TEXT("right"), Sense.Balance.FootForceN[Lifting]);
		}
		ClipLead.WaitSide = Lifting;
		ClipLead.WaitS += DeltaTime;
		const FSandboxSensedBody* From = SenseBody(FootBones[Lifting]);
		const FSandboxSensedBody* To = SenseBody(FootBones[1 - Lifting]);
		if (From && To)
		{
			FVector Toward = To->GetUnrealWorldTransform().GetLocation() - From->GetUnrealWorldTransform().GetLocation();
			Toward.Z = 0.0;
			ClipLead.ShiftCm = (ClipLead.ShiftCm + Toward.GetSafeNormal() * Move).GetClampedToMaxSize(Tuning.Balance.ClipLeadShiftMaxCm);
		}
		return 0.0;
	}
	if (ClipLead.WaitSide >= 0)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip goes on after %.2f s (the %s foot %.0f N; the targets %.1f cm toward the other)"), ClipLead.WaitS,
			ClipLead.WaitSide == 0 ? TEXT("left") : TEXT("right"), Sense.Balance.FootForceN[ClipLead.WaitSide], ClipLead.ShiftCm.Size());
		ClipLead.WaitSide = -1;
	}
	// Waited out on this foot: not again until the clip lifts none.
	if (Lifting == INDEX_NONE)
	{
		ClipLead.WaitS = 0.0;
	}
	ClipLead.ShiftCm -= ClipLead.ShiftCm.GetClampedToMaxSize(Move);
	return 1.0;
}

uint8 USandboxBodyController::StartPartOf(int32 MeshBoneIndex) const
{
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Bone = MeshBoneIndex; Skeleton.IsValidIndex(Bone); Bone = Skeleton.GetParentIndex(Bone))
	{
		const FSandboxBoneFacts Facts = BoneTable.OfIndex(Bone);
		if (Facts.StartLimb == 1)
		{
			return 1;
		}
		if (Facts.StartLimb == 2)
		{
			// (getup.start_knees_first: what lies below the thigh is a part of its own, 3; the thigh itself stays 2.)
			return Tuning.GetUp.StartKneesFirst > 0.5 && Bone != MeshBoneIndex ? 3 : 2;
		}
		// Decision 211 (the push from a tabletop): the trunk in three parts of its own, from the bottom up: the lower back (4), the chest
		// (5), the neck and the head (6). One part, the whole body rose from the tabletop as one piece about its feet.
		if (GetUpRun.bTablePush && Facts.StartTrunk != 0)
		{
			return Facts.StartTrunk;
		}
	}
	return 0;
}

double USandboxBodyController::StartPartOver(uint8 Part) const
{
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	// Decision 202 (the push from a tabletop, getup.table_palms): the arms (placed on the tabletop) over the whole push; the pelvis and
	// the legs from table_push_legs_at, the lower back, the chest and the head later, each over table_push_part_share.
	if (GetUpRun.bTablePush)
	{
		// (Decision 211: the pelvis first, back over the feet with the legs, then the lower back, the chest and the head last, each over
		// table_push_part_share of the push from its own start; the arms, laid on the tabletop, over all of it.)
		if (Part == 1)
		{
			return FMath::SmoothStep(0.0, 1.0, FMath::Clamp(ClipHold.CrossShare, 0.0, 1.0));
		}
		const double PushAt = FMath::Clamp(Part == 2 || Part == 3 ? Limits.TablePushLegsAt : Part == 4 ? Limits.TablePushSpineAt :
			Part == 5 ? Limits.TablePushChestAt : Part == 6 ? Limits.TablePushHeadAt : 0.0, 0.0, 0.9);
		const double PushEnd = FMath::Min(PushAt + FMath::Max(Limits.TablePushPartShare, 0.1), 1.0);
		return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ClipHold.CrossShare - PushAt) / (PushEnd - PushAt), 0.0, 1.0));
	}
	// No part's own cross is shorter than a tenth of the whole, whatever the values: a part that began at the whole's end, or
	// with no length, would go in one frame. A part whose own cross would run past the whole's end ends with it.
	const double At = FMath::Clamp(Part == 1 ? Limits.StartArmsAt : Part == 2 ? Limits.StartLegsAt : Part == 3 ? Limits.StartKneesAt : 0.0, 0.0, 0.9);
	const double End = FMath::Min(At + FMath::Max(Limits.StartPartShare, 0.1), 1.0);
	return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ClipHold.CrossShare - At) / (End - At), 0.0, 1.0));
}

void USandboxBodyController::UpdateIdle(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateIdle);
	if (!IdleMotion.IsLoaded())
	{
		return;
	}
	// C22 (poses.idle.rate_wander): the clip's own clock, at a pace that wanders about 1 by two sines that never line up with the clip's
	// loop, so the stance's sway has no period; at 0 the run's time itself (IdleTimeS).
	const FSandboxPoseTuning& Poses = Tuning.Poses;
	if (Poses.IdleRateWander <= 0.0)
	{
		// Switched off in a run: the clock runs on at the run's pace from where it is (back at the run's time, the clip jumped by what
		// the wander had gathered). Never switched on, it is the run's time itself.
		if (bIdleClockOn)
		{
			IdleClockS += DeltaTime;
		}
	}
	else
	{
		// Switched on in a run (a tuning reload): the clock starts where the clip was, not at 0.
		if (!bIdleClockOn)
		{
			IdleClockS = ElapsedS;
			bIdleClockOn = true;
		}
		const double A = Poses.IdleWanderAS > 0.0 ? FMath::Sin(UE_DOUBLE_TWO_PI * ElapsedS / Poses.IdleWanderAS) : 0.0;
		const double B = Poses.IdleWanderBS > 0.0 ? FMath::Sin(UE_DOUBLE_TWO_PI * ElapsedS / Poses.IdleWanderBS) : 0.0;
		IdleClockS += DeltaTime * (1.0 + Poses.IdleRateWander * 0.5 * (A + B));
	}
	const double Step = Tuning.Poses.BlendS > 0.0 ? DeltaTime / Tuning.Poses.BlendS : 1.0;
	IdleShare = FMath::Clamp(IdleShare + (States.Now == ESandboxBodyState::Standing ? Step : -Step), 0.0, 1.0);
	const double Weight = FMath::SmoothStep(0.0, 1.0, IdleShare) * Tuning.Poses.IdleSwayWeight;
	if (Weight <= 0.0)
	{
		IdleSwayCm = FVector2D::ZeroVector;
		return;
	}
	// The clip's sway is in the body's own space; the body stands as its support does.
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	const FVector2D Sway = IdleMotion.SwayCm(IdleTimeS()) * Weight;
	const FVector World = SupportRotation.RotateVector(FVector(Sway.X, Sway.Y, 0.0));
	IdleSwayCm = FVector2D(World.X, World.Y);
}

void USandboxBodyController::UpdateStrategies(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStrategies);
	// Mechanics first (N4): the goals of the strategies, the arms' and the lean's stay what they were at the hit.
	if (InMechanics())
	{
		return;
	}
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	const bool bUpright = IsUpright();
	FVector2D LeanGoal = FVector2D::ZeroVector;
	FVector2D HipGoal = FVector2D::ZeroVector;
	double ArmGoal[ArmWayCount] = { 0.0, 0.0, 0.0, 0.0 };
	FVector2D ShiftGoal = FVector2D::ZeroVector;
	StrategyErrorCm = FVector2D::ZeroVector;
	const int32 Feet = Sense.Balance.bValid ? Sense.Balance.StandingFeet.Num() : 0;

	// Leaning into a held push: the centre of mass goes F h / (m g) toward the force, so that the centre of
	// pressure can stay in the middle of the feet. It follows the sustained force with the strategies' lag,
	// and lets go of the lean the same way.
	FVector2D LeanGoal2 = FVector2D::ZeroVector;
	if (bUpright && WeightN > 0.0)
	{
		LeanGoal2 = -SustainedMomentNCm / WeightN;
		// R4, the legs (balance.led_lean_share): a body led by a pull leans against it less (1: as much as ever).
		if (bLedByPull)
		{
			LeanGoal2 *= Tuning.Balance.LedLeanShare;
		}
		if (LeanGoal2.Size() > Limits.LeanMaxCm)
		{
			LeanGoal2 = LeanGoal2.GetSafeNormal() * Limits.LeanMaxCm;
		}
	}
	{
		const double LeanFollow = Limits.ResponseS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Limits.ResponseS) : 1.0;
		LeanCm += (LeanGoal2 - LeanCm) * LeanFollow;
		if (LeanGoal2.IsZero() && LeanCm.Size() < 1.0e-6)
		{
			LeanCm = FVector2D::ZeroVector;
		}
	}
	// The idle's sway is a lean like the one into a push, and goes the same way: anchors, reference and ankles.
	const FVector2D IdleLeanCm = IdleShiftWorldCm.IsZero() ? IdleSwayCm : IdleSwayCm + IdleShiftWorldCm;
	const FVector2D LeaningCm = IdleLeanCm.IsZero() ? LeanCm : LeanCm + IdleLeanCm;
	// The assist leans with the body rather than holding it upright against the push.
	for (FAssist& Assist : Assists)
	{
		if (Assist.Slot != EAssistSlot::Feet && Assist.AppliedLeanCm != LeaningCm)
		{
			Assist.AppliedLeanCm = LeaningCm;
			SetAssistTarget(Assist);
		}
	}

	if (bUpright && Feet > 0)
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		SupportFrame(SupportLocation, SupportRotation);
		SupportForward = SupportRotation.RotateVector(FVector(0.0, 1.0, 0.0));
		SupportSide = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
		// A level way in the support's own axes: forward, sideways.
		const auto InSupportAxes = [this](double X, double Y)
		{
			return FVector2D(X * SupportForward.X + Y * SupportForward.Y, X * SupportSide.X + Y * SupportSide.Y);
		};
		const FVector Reference = SupportLocation + SupportRotation.RotateVector(ComSupportLocation);
		// A weight shift moves the place the body is to stand over, like a lean. (Left out, the ankles brought the
		// body back toward the middle of its feet while the legs' frames took it to the stance foot: of a shift of
		// 19 cm forward out of a lunge the pelvis went 5.)
		StrategyErrorCm = Sense.Balance.CapturePoint - (FVector2D(Reference.X, Reference.Y) + LeaningCm + ShiftCm);
		// The error in the support's own axes: forward, sideways.
		const FVector2D Error = InSupportAxes(StrategyErrorCm.X, StrategyErrorCm.Y);

		// Ankles: the centre of pressure moves toward the capture point by the gain, plus a slow part that takes
		// up a steady error. Pressing the toes down by a torque tau moves it by tau / weight; the legs' muscles
		// give that torque when their target turns by tau / stiffness.
		// Only while standing: in a flinch or a stagger the assist does not hold the pelvis over its anchor, and the
		// slow part wound up to its limit on an offset that was no posture's (5 cm after a push to the pelvis); back
		// to standing, it drove the body over the middle of its feet at 0.6 m/s and out the other side.
		if (Limits.AnkleIntegralS > 0.0)
		{
			if (States.Now == ESandboxBodyState::Standing)
			{
				// The slow part keeps the pelvis over the place it stands on, which is where the assist's anchor
				// holds it: whatever steady offset the posture settles into under its weight is taken up by the
				// ankles instead of by the assist.
				FVector2D PelvisErrorCm = FVector2D::ZeroVector;
				if (const FAssist* Pelvis = FindPelvisAssist())
				{
					const FSandboxSensedBody* Body = SenseBody(Pelvis->Bone);
					if (Body && Body->IsValidBodyInstance())
					{
						const FVector Offset = Body->GetCOMPosition() - AssistGoal(*Pelvis).TransformPositionNoScale(Body->GetMassSpaceLocal().GetLocation());
						PelvisErrorCm = InSupportAxes(Offset.X, Offset.Y);
					}
				}
				AnkleIntegralCm += PelvisErrorCm * (DeltaTime / Limits.AnkleIntegralS);
				if (AnkleIntegralCm.Size() > Limits.AnkleIntegralMaxCm)
				{
					AnkleIntegralCm = AnkleIntegralCm.GetSafeNormal() * Limits.AnkleIntegralMaxCm;
				}
			}
		}
		else
		{
			AnkleIntegralCm = FVector2D::ZeroVector;
		}
		const double StiffnessNmPerRad = Tuning.Legs.StiffnessNmPerRad * MuscleScale(ESandboxMuscleGroup::Legs) * Feet;
		if (StiffnessNmPerRad > 0.0)
		{
			const FVector2D ShiftM = (FVector2D(Error.X * Limits.AnkleGain, 0.0) + AnkleIntegralCm) * 0.01;
			// Leaning into a held push the body tilts about its ankles as a whole: their targets turn by the
			// lean's angle, so that the muscles hold the lean instead of pulling the body back upright (the
			// push's torque and the lean's weight cancel at the ankles). A lean forward turns the body away from
			// a centre of pressure behind it, hence the sign.
			const FVector2D Lean = InSupportAxes(LeaningCm.X, LeaningCm.Y);
			const FVector2D TiltRad = -Lean / ComHeightCm;
			const double MaxRad = FMath::DegreesToRadians(Limits.AnkleMaxDeg);
			if (Tuning.Weight.AnkleAsTorque > 0.5 && IsPushByPlace())
			{
				// The shift as a place the floor pushes at (UpdateWeight); the targets turn by the lean alone.
				LeanGoal.X = FMath::Clamp(TiltRad.X, -MaxRad, MaxRad);
				LeanGoal.Y = FMath::Clamp(TiltRad.Y, -MaxRad, MaxRad);
				ShiftGoal = (FVector2D(SupportForward.X, SupportForward.Y) * ShiftM.X + FVector2D(SupportSide.X, SupportSide.Y) * ShiftM.Y) * 100.0;
			}
			else
			{
				LeanGoal.X = FMath::Clamp(ShiftM.X * WeightN / StiffnessNmPerRad + TiltRad.X, -MaxRad, MaxRad);
				LeanGoal.Y = FMath::Clamp(ShiftM.Y * WeightN / StiffnessNmPerRad + TiltRad.Y, -MaxRad, MaxRad);
			}
		}

		// Arms: thrown the way the body tips, in proportion to how far the capture point has got from where the body
		// stands (poses.balance_*). Nothing inside the dead zone, where quiet standing and the idle's sway stay.
		// (Not within balance.clip_lead_drop_calm_s of a lead's drop: the led step's speed is no tipping to throw the arms for.)
		if (Limits.ArmFullCm > Limits.ArmDeadCm && !IsCalmAfterLeadDrop())
		{
			const auto Share = [&Limits](double Cm) { return FMath::Clamp((Cm - Limits.ArmDeadCm) / (Limits.ArmFullCm - Limits.ArmDeadCm), 0.0, 1.0); };
			ArmGoal[ArmForward] = Share(Error.X);
			ArmGoal[ArmBack] = Share(-Error.X);
			ArmGoal[ArmLeft] = Share(Error.Y);
			ArmGoal[ArmRight] = Share(-Error.Y);
		}

		// Hips: once the capture point is outside the support, where the ankles cannot help, the trunk bends
		// toward it, in proportion to how far out it is. Forward and back only: bending sideways is not how a
		// person catches a fall to the side.
		const double OutsideCm = FMath::Max(-LastDecisionMarginCm, 0.0);
		if (OutsideCm > 0.0 && Limits.HipDegPerCm > 0.0 && Error.X != 0.0)
		{
			const double BendRad = FMath::DegreesToRadians(FMath::Min(OutsideCm * Limits.HipDegPerCm, Limits.HipMaxDeg));
			HipGoal = FVector2D(FMath::Sign(Error.X) * BendRad, 0.0);
		}

		// R4 (balance.swing_counter_deg_per_cm): the trunk as a counterweight while a foot swings far, bent away from that foot.
		if (Limits.SwingCounterDegPerCm > 0.0 && Swing.bActive)
		{
			const FSandboxSensedBody* StanceFoot = SenseBody(FootBoneName[1 - Swing.Side]);
			if (StanceFoot && StanceFoot->IsValidBodyInstance())
			{
				const FVector StanceAt = StanceFoot->GetUnrealWorldTransform().GetLocation();
				// How far the foot has swung from where it lifted (from the stance foot it would bend every step sideways at once).
				const FVector2D Reach(Swing.Point.X - Swing.From.X, Swing.Point.Y - Swing.From.Y);
				const double ReachCm = Reach.Size();
				if (ReachCm > 1.0)
				{
					const FVector2D Away = -Reach / ReachCm;
					const double CounterRad = FMath::DegreesToRadians(FMath::Min(ReachCm * Limits.SwingCounterDegPerCm, Limits.SwingCounterMaxDeg));
					HipGoal += InSupportAxes(Away.X, Away.Y) * CounterRad;
					const double MostRad = FMath::DegreesToRadians(FMath::Max(Limits.HipMaxDeg, Limits.SwingCounterMaxDeg));
					if (HipGoal.Size() > MostRad)
					{
						HipGoal = HipGoal.GetSafeNormal() * MostRad;
					}
				}
			}
		}
	}
	else
	{
		AnkleIntegralCm = FVector2D::ZeroVector;
	}

	// R4, the righting of the pelvis (balance.upright_share): while the body flinches or staggers, the hips of the feet that stand
	// turn the pelvis back toward upright (the direction that pointed up when standing, as the fall's tilt reads it).
	FVector UprightGoal = FVector::ZeroVector;
	if ((Limits.UprightShare > 0.0 || Limits.UprightDampingS > 0.0) && bUpright && Feet > 0
		&& (States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger))
	{
		const FAssist* Pelvis = FindPelvisAssist();
		const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
		if (Body && Body->IsValidBodyInstance())
		{
			const FVector Up = Body->GetUnrealWorldTransform().GetRotation().RotateVector(Pelvis->Target.GetRotation().UnrotateVector(FVector::UpVector));
			const FVector Axis = FVector::CrossProduct(Up, FVector::UpVector);
			const double Sine = Axis.Size();
			if (Sine > 1.0e-6 && Limits.UprightShare > 0.0)
			{
				UprightGoal = Axis / Sine * (FMath::Atan2(Sine, Up.Z) * Limits.UprightShare);
			}
			// The damping part (balance.upright_damping_s): against the pelvis's pitch and roll, not its turn about the vertical.
			if (Limits.UprightDampingS > 0.0)
			{
				const FVector Spin = Body->GetUnrealWorldAngularVelocityInRadians();
				UprightGoal -= FVector(Spin.X, Spin.Y, 0.0) * Limits.UprightDampingS;
			}
			const double MaxRad = FMath::DegreesToRadians(Limits.UprightMaxDeg);
			if (UprightGoal.Size() > MaxRad)
			{
				UprightGoal = UprightGoal.GetSafeNormal() * MaxRad;
			}
		}
	}

	// Follow, never jump: a first-order lag toward the goal, also on the way out when the body falls.
	const double Follow = Limits.ResponseS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Limits.ResponseS) : 1.0;
	AnkleLeanRad += (LeanGoal - AnkleLeanRad) * Follow;
	HipBendRad += (HipGoal - HipBendRad) * Follow;
	UprightRad += (UprightGoal - UprightRad) * Follow;
	if (UprightGoal.IsZero() && UprightRad.Size() < 1.0e-7)
	{
		UprightRad = FVector::ZeroVector;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double LegGoal = !UprightRad.IsZero() && Sense.Balance.bValid && Sense.Balance.StandingFeet.Contains(FootBoneName[Side]) ? 1.0 : 0.0;
		UprightLeg[Side] = UprightRad.IsZero() ? 0.0 : UprightLeg[Side] + (LegGoal - UprightLeg[Side]) * Follow;
	}
	StrategyShiftCm += (ShiftGoal - StrategyShiftCm) * Follow;
	// A turn too small to matter is no turn: a body without strategies carries none, and its run is unchanged.
	constexpr double NegligibleRad = 1.0e-7;
	if (LeanGoal.IsZero() && AnkleLeanRad.Size() < NegligibleRad)
	{
		AnkleLeanRad = FVector2D::ZeroVector;
	}
	if (HipGoal.IsZero() && HipBendRad.Size() < NegligibleRad)
	{
		HipBendRad = FVector2D::ZeroVector;
	}
	bStrategyActive = !AnkleLeanRad.IsZero() || !HipBendRad.IsZero() || !UprightRad.IsZero();

	// The arms follow the same way, with a lag of their own, and come down again as the balance comes back.
	const double ArmFollow = Limits.ArmResponseS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Limits.ArmResponseS) : 1.0;
	for (int32 Way = 0; Way < ArmWayCount; ++Way)
	{
		ArmShare[Way] += (ArmGoal[Way] - ArmShare[Way]) * ArmFollow;
		if (ArmGoal[Way] == 0.0 && ArmShare[Way] < 1.0e-6)
		{
			ArmShare[Way] = 0.0;
		}
	}
}

void USandboxBodyController::AddArmTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	if (ArmShare[ArmBack] == 0.0 && ArmShare[ArmForward] == 0.0 && ArmShare[ArmLeft] == 0.0 && ArmShare[ArmRight] == 0.0)
	{
		return;
	}
	const FSandboxPose ToRight = ArmShare[ArmRight] > 0.0 ? FSandboxPoseTuning::Mirrored(Tuning.Poses.BalanceSide) : FSandboxPose();
	const FSandboxPose* const Poses[ArmWayCount] = { &Tuning.Poses.BalanceBack, &Tuning.Poses.BalanceForward, &Tuning.Poses.BalanceSide, &ToRight };
	TArray<FSandboxPoseTurn> Added;
	for (int32 Way = 0; Way < ArmWayCount; ++Way)
	{
		if (ArmShare[Way] <= 0.0)
		{
			continue;
		}
		PoseRig.BuildTurns(*Poses[Way], ArmShare[Way], Added);
		// (The swing against the stepping leg only for the arms thrown forward or back: the arm out to a side is the one that meets a wall.)
		ScaleSideTurns(Added, /*bWithSwing*/ Way == ArmBack || Way == ArmForward);
		for (const FSandboxPoseTurn& Turn : Added)
		{
			const int32 Bone = Turn.MeshBoneIndex;
			MergeTurn(Turns, Bone, Turn.Turn);
		}
	}
}

void USandboxBodyController::AddArmPullTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	TArray<FSandboxPoseTurn> Added;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ArmPullShare[Side] <= 0.0)
		{
			continue;
		}
		PoseRig.BuildTurns(Side == 1 ? FSandboxPoseTuning::Mirrored(Tuning.Poses.ArmPull) : Tuning.Poses.ArmPull, FMath::SmoothStep(0.0, 1.0, ArmPullShare[Side]), Added);
		for (const FSandboxPoseTurn& Turn : Added)
		{
			MergeTurn(Turns, Turn.MeshBoneIndex, Turn.Turn);
		}
	}
}

void USandboxBodyController::UpdateArmPull(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateArmPull);
	const FSandboxLifeTuning& Life = Tuning.Life;
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	// Fixed, the shape of the spread and no sizes: each time is from this share of its value to that.
	constexpr double Shortest = 0.7;
	constexpr double Longest = 1.3;
	const auto About = [this](double Seconds, double From, double To)
	{
		return Seconds * FMath::Lerp(From, To, IdleDraw(FSandboxChance::EPurpose::ArmPull, ArmPullDraws));
	};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bool bHeld = false;
		double HeldN = 0.0;
		for (const FSandboxBodyHold& Hold : Sense.Holds)
		{
			if (Hold.Bone == Chain[Side][0] || Hold.Bone == Chain[Side][1] || Hold.Bone == Chain[Side][2])
			{
				bHeld = true;
				HeldN = FMath::Max(HeldN, Hold.ForceN);
			}
		}
		// On its feet, and the arm nobody else's: not a palm's, not the guard's, not a hand offered.
		const bool bCan = Life.ArmPull > 0.5 && bHeld && IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside() && !PalmRun[Side].bOn &&
			!PalmRun[Side].bLetting && GuardSide != Side && !(Offer.bActive && Offer.Side == Side);
		double Goal = 0.0;
		if (!bCan)
		{
			ArmPullSinceS[Side] = -1.0;
			ArmPullUntilS[Side] = -1.0;
		}
		else
		{
			if (ArmPullSinceS[Side] < 0.0)
			{
				ArmPullSinceS[Side] = ElapsedS;
				ArmPullNextS[Side] = ElapsedS + About(Life.ArmPullDelayS, Shortest, Longest);
				ArmPullUntilS[Side] = -1.0;
			}
			if (ArmPullUntilS[Side] >= 0.0 && ElapsedS >= ArmPullUntilS[Side])
			{
				ArmPullUntilS[Side] = -1.0;
				ArmPullNextS[Side] = ElapsedS + About(Life.ArmPullRestS, Shortest, Longest);
			}
			// A pull begins only on a body that stands (one that catches its balance has its arms for that) and against a hand that
			// holds, not one that pulls (arm_pull_max_n): begun whenever due, three more of the pull table's 93 pulls ended in a
			// fall and grab_pull_standing passed 2 runs of 5 for 5. A pull under way ends as the body leaves its stand.
			if (ArmPullUntilS[Side] >= 0.0 && States.Now != ESandboxBodyState::Standing)
			{
				ArmPullUntilS[Side] = -1.0;
				ArmPullNextS[Side] = ElapsedS + About(Life.ArmPullRestS, Shortest, Longest);
			}
			if (ArmPullUntilS[Side] < 0.0 && ElapsedS >= ArmPullNextS[Side] && States.Now == ESandboxBodyState::Standing && HeldN <= Life.ArmPullMaxN)
			{
				ArmPullUntilS[Side] = ElapsedS + About(Life.ArmPullS, Shortest, Longest);
				++BehaviourView.ArmPulls;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: pulls its held %s arm in at %.3f s, for %.2f s (the hand holds with %.0f N)"), Side == 0 ? TEXT("left") : TEXT("right"),
					ElapsedS, ArmPullUntilS[Side] - ElapsedS, HeldN);
			}
			Goal = ArmPullUntilS[Side] >= 0.0 ? 1.0 : 0.0;
		}
		const double Step = Life.ArmPullInS > 0.0 ? DeltaTime / Life.ArmPullInS : 1.0;
		ArmPullShare[Side] = Goal > ArmPullShare[Side] ? FMath::Min(ArmPullShare[Side] + Step, 1.0) : FMath::Max(ArmPullShare[Side] - Step, 0.0);
	}
	BehaviourView.ArmPullS += ArmPullShare[0] > 0.0 || ArmPullShare[1] > 0.0 ? DeltaTime : 0.0;
}

void USandboxBodyController::AddStrategyTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	if (!bStrategyActive)
	{
		return;
	}
	// The turns are rotations of the world as the bodies are now, carried into each bone's own space.
	const auto Rotation = [](const FVector& Toward, double Angle)
	{
		// Turns the up direction toward Toward by Angle (radians).
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Toward).GetSafeNormal();
		return Axis.IsNearlyZero() || Angle == 0.0 ? FQuat::Identity : FQuat(Axis, Angle);
	};
	const auto AddTurn = [&Turns](int32 BoneIndex, const FQuat& Turn)
	{
		if (BoneIndex == INDEX_NONE || Turn.Equals(FQuat::Identity, 0.0))
		{
			return;
		}
		MergeTurn(Turns, BoneIndex, Turn, /*bNormaliseNew*/ true);
	};

	// The ankles: the body above the feet leans away from where the centre of pressure is to go, forward
	// as one piece, sideways as a parallelogram (the legs lean, the pelvis stays level).
	const FVector LeanForward = SupportForward * AnkleLeanRad.X;
	const FVector LeanSide = SupportSide * AnkleLeanRad.Y;
	const FQuat Forward = Rotation(-LeanForward.GetSafeNormal(), LeanForward.Size());
	const FQuat Sideways = Rotation(-LeanSide.GetSafeNormal(), LeanSide.Size());
	const FQuat Legs = Sideways * Forward;
	// The hips: the trunk bends toward the capture point.
	const FVector Bend = SupportForward * HipBendRad.X + SupportSide * HipBendRad.Y;
	const FQuat Trunk = Rotation(Bend.GetSafeNormal(), Bend.Size());

	// Both legs turn alike. (Turning each in proportion to the load it carries was tried: the less loaded leg
	// turned less, the body rolled onto the other, and under a held push it rocked from foot to foot.)
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Foot = SenseBody(FootBoneName[Side]);
		const FSandboxSensedBody* Thigh = SenseBody(ThighBoneName[Side]);
		if (!Foot || !Thigh || !Foot->IsValidBodyInstance() || !Thigh->IsValidBodyInstance())
		{
			continue;
		}
		// The foot stays on the floor while everything above it turns by Legs: relative to its calf it turns back.
		const FQuat FootWorld = Foot->GetUnrealWorldTransform().GetRotation();
		AddTurn(FootBoneIndex[Side], FootWorld.Inverse() * Legs.Inverse() * FootWorld);
		// The thigh stays while the trunk bends: relative to the pelvis it turns back.
		const FQuat ThighWorld = Thigh->GetUnrealWorldTransform().GetRotation();
		AddTurn(ThighBoneIndex[Side], ThighWorld.Inverse() * Trunk.Inverse() * ThighWorld);
		// R4 (balance.lean_hips_level): the parallelogram by the muscles. The thigh leans with the legs while the pelvis stays level:
		// relative to the pelvis it turns by the sideways lean.
		if (Tuning.Balance.LeanHipsLevel > 0.5 && !Sideways.Equals(FQuat::Identity, 0.0))
		{
			AddTurn(ThighBoneIndex[Side], ThighWorld.Inverse() * Sideways * ThighWorld);
		}
		// The righting of the pelvis (balance.upright_share): only the legs that stand turn it, a stepping leg is left to its step
		// (each leg's share follows its foot with the lag, UprightLeg).
		if (!UprightRad.IsZero() && UprightLeg[Side] > 0.0)
		{
			const FQuat Upright(UprightRad.GetSafeNormal(), UprightRad.Size() * UprightLeg[Side]);
			AddTurn(ThighBoneIndex[Side], ThighWorld.Inverse() * Upright.Inverse() * ThighWorld);
		}
	}
}

void USandboxBodyController::RefreshSolverIsland()
{
	// Chaos works out a simulation island's iteration counts from its bodies only when something joins or
	// leaves the island (FPBDIslandManager, "this won't handle updates to per-body iterations after being
	// added to an island"). A standing character's island never changes, so new counts would be ignored.
	// A constraint to the world that leaves every axis free is such a change and applies no force; it is
	// taken away again on the next tick, which is a second change and leaves nothing behind.
	ReleaseIslandRefresh();
	FBodyInstance* Body = Mesh->GetBodyInstance(Tuning.Rig.Pelvis);
	if (!Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	IslandRefresh = MakeUnique<FConstraintInstance>();
	IslandRefresh->SetLinearLimits(LCM_Free, LCM_Free, LCM_Free, 0.0f);
	IslandRefresh->SetAngularSwing1Motion(ACM_Free);
	IslandRefresh->SetAngularSwing2Motion(ACM_Free);
	IslandRefresh->SetAngularTwistMotion(ACM_Free);
	IslandRefresh->SetRefFrame(EConstraintFrame::Frame1, FTransform::Identity);
	IslandRefresh->SetRefFrame(EConstraintFrame::Frame2, Body->GetUnrealWorldTransform());
	IslandRefresh->InitConstraint(Body, nullptr, 1.0f, this);
}

void USandboxBodyController::ReleaseIslandRefresh()
{
	if (IslandRefresh)
	{
		IslandRefresh->TermConstraint();
		IslandRefresh.Reset();
	}
}

bool USandboxBodyController::ReadStateTuning(FSandboxBodyTuning& OutTuning, FString& OutError) const
{
	SANDBOX_SCOPE(ReadStateTuning);
	return ReadTuningOf(States.Now, OutTuning, OutError);
}

bool USandboxBodyController::ReadTuningOf(ESandboxBodyState Of, FSandboxBodyTuning& OutTuning, FString& OutError) const
{
	// AQ-3: what FromParams gives for the state, kept until the store's revision moves (the store's values are all it reads). The
	// values without a state read once a revision; a state's are them with its own laid over (FromParamsOver). A state whose tuning
	// cannot be made is read again at every ask, as before.
	FKeptTunings& Kept = *KeptTunings;
	if (Params->GetRevision() != Kept.Revision)
	{
		Kept.Revision = Params->GetRevision();
		for (TOptional<FSandboxBodyTuning>& KeptState : Kept.States)
		{
			KeptState.Reset();
		}
		FString BaseError;
		Kept.bBase = FSandboxBodyTuning::FromParams(*Params, FString(), Kept.Base, BaseError);
	}
	const int32 Index = static_cast<int32>(Of);
	if (Index >= 0 && Index < KeptStateCount && Kept.States[Index].IsSet())
	{
		OutTuning = Kept.States[Index].GetValue();
		return true;
	}
	const FString StateName = FSandboxBodyTuning::StateName(Of);
	const bool bRead = Kept.bBase ? FSandboxBodyTuning::FromParamsOver(*Params, StateName, Kept.Base, OutTuning, OutError) :
		FSandboxBodyTuning::FromParams(*Params, StateName, OutTuning, OutError);
	if (bRead && Index >= 0 && Index < KeptStateCount)
	{
		Kept.States[Index] = OutTuning;
	}
	return bRead;
}

void USandboxBodyController::WarmStateTunings()
{
	SANDBOX_SCOPE(WarmStateTunings);
	for (int32 Index = 0; Index < KeptStateCount; ++Index)
	{
		FSandboxBodyTuning Read;
		FString Error;
		ReadTuningOf(static_cast<ESandboxBodyState>(Index), Read, Error);
	}
}

double USandboxBodyController::GetUpEase() const
{
	if (States.Now != ESandboxBodyState::GetUp || Tuning.GetUp.EaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, (ElapsedS - States.EnteredS) / Tuning.GetUp.EaseS);
}

bool USandboxBodyController::IsAtRest() const
{
	// As a falling body is judged (UpdateState): the root mean square over the bodies, weighted by mass.
	double MassKg = 0.0;
	double LinearSquared = 0.0;
	double AngularSquared = 0.0;
	for (const FSandboxSensedBody& Each : SensedBodies())
	{
		if (const FSandboxSensedBody* Body = &Each; Body->IsValidBodyInstance())
		{
			const double BodyMassKg = Body->GetBodyMass();
			MassKg += BodyMassKg;
			LinearSquared += BodyMassKg * (Body->GetUnrealWorldVelocity() * 0.01).SizeSquared();
			AngularSquared += BodyMassKg * Body->GetUnrealWorldAngularVelocityInRadians().SizeSquared();
		}
	}
	return MassKg > 0.0 && FMath::Sqrt(LinearSquared / MassKg) <= Tuning.Thresholds.RestSpeedMps &&
		FMath::Sqrt(AngularSquared / MassKg) <= Tuning.Thresholds.RestAngularSpeedRadS;
}

bool USandboxBodyController::StartGetUp(FString& OutError)
{
	SANDBOX_SCOPE(StartGetUp);
	// Decision 202 (getup.table_palms): a body that lies bent over a tabletop, its feet on the floor, lays its palms on it first.
	if (Tuning.GetUp.TablePalms > 0.5)
	{
		double FloorZ = 0.0;
		FVector Palms[2] = { FVector::ZeroVector, FVector::ZeroVector };
		FVector Alongs[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bSides[2] = { false, false };
		double TopZ = 0.0;
		SetPalmAxes();
		if (IsOverSurface(FloorZ, false) && FindTablePalms(FloorZ, Palms, Alongs, bSides, TopZ))
		{
			return StartTablePalms(Palms, Alongs, bSides, TopZ, OutError);
		}
	}
	// R2, step 9 (getup.roll, the owner's decision 50): a body on its side rolls onto its back or its front by its own muscles first,
	// and the clip begins from there. The matcher then leaves out the get-ups that begin on a side.
	if (Tuning.GetUp.Roll > 0.5)
	{
		double SideDeg = 0.0;
		bool bOnLeft = false;
		bool bFacingDown = false;
		const bool bRead = ReadLyingSide(SideDeg, bOnLeft, bFacingDown);
		if (bRead && SideDeg >= Tuning.GetUp.RollSideDeg)
		{
			return StartRoll(SideDeg, bOnLeft, bFacingDown, OutError);
		}
		// Decision 384 (getup.turn_front): a body on its back turns over a side onto its front first, and rises from there. Not one
		// that lies over a tabletop or a seat with its feet on the floor: it rises by the part of a clip that fits it.
		double OverFloorZ = 0.0;
		// (Not a body a hand holds by any part: it gets up as it lies, on the hand it was offered or against the hold, as before the turn.)
		if (bRead && Tuning.GetUp.TurnFront > 0.5 && !bFacingDown && !bHeldUp && Sense.Holds.Num() == 0 && !(Tuning.GetUp.OverSurface > 0.5 && IsOverSurface(OverFloorZ, true)))
		{
			return StartRoll(SideDeg, bOnLeft, bFacingDown, OutError);
		}
	}
	return StartClip(true, OutError);
}

bool USandboxBodyController::ReadLyingSide(double& OutSideDeg, bool& bOutOnLeft, bool& bOutFacingDown) const
{
	static const FName Hips[2] = { TEXT("thigh_l"), TEXT("thigh_r") };
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	if (Mesh->GetBoneIndex(Hips[0]) == INDEX_NONE || Mesh->GetBoneIndex(Hips[1]) == INDEX_NONE || !Pelvis || !Pelvis->IsValidBodyInstance() ||
		!Chest || !Chest->IsValidBodyInstance())
	{
		return false;
	}
	// The hip joints are the thighs' bone origins, as the mesh has them from the simulated bodies.
	return FSandboxBodyProbe::LyingSide(Mesh->GetBoneLocation(Hips[0]), Mesh->GetBoneLocation(Hips[1]), Pelvis->GetUnrealWorldTransform().GetLocation(),
		Chest->GetUnrealWorldTransform().GetLocation(), OutSideDeg, bOutOnLeft, bOutFacingDown);
}

void USandboxBodyController::BeginAttemptView()
{
	if (GetUpView.FirstStartedS < 0.0)
	{
		GetUpView.FirstStartedS = ElapsedS;
	}
	++GetUpView.Attempts;
	GetUpView.StartedS = ElapsedS;
	GetUpView.DurationS = -1.0;
	GetUpView.StallS = 0.0;
	GetUpView.PausedS = 0.0;
	GetUpView.PausedEaseS = 0.0;
	GetUpView.PausedBehindS = 0.0;
	GetUpView.PausedEndS = 0.0;
	GetUpView.BehindHeldS = 0.0;
	GetUpView.PlankS = 0.0;
	GetUpView.PlankMaxCm = 0.0;
	GetUpView.PlankAfterS = 0.0;
	GetUpView.RiseFeetCm = -1.0;
	GetUpView.RiseTrunkDeg = -1.0;
	GetUpView.RiseClipTrunkDeg = -1.0;
	GetUpView.RiseClipFeetCm = -1.0;
	GetUpView.LayS = States.Now == ESandboxBodyState::Lying ? ElapsedS - States.EnteredS : 0.0;
}

bool USandboxBodyController::IsSideBlocked(bool bLeft) const
{
	static const FName Hips[2] = { TEXT("thigh_l"), TEXT("thigh_r") };
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	UWorld* World = GetWorld();
	if (!World || !Pelvis || !Chest || Mesh->GetBoneIndex(Hips[0]) == INDEX_NONE || Mesh->GetBoneIndex(Hips[1]) == INDEX_NONE)
	{
		return false;
	}
	FVector Left = Mesh->GetBoneLocation(Hips[0]) - Mesh->GetBoneLocation(Hips[1]);
	Left.Z = 0.0;
	const FVector PelvisCm = Pelvis->GetUnrealWorldTransform().GetLocation();
	FVector Along = Chest->GetUnrealWorldTransform().GetLocation() - PelvisCm;
	Along.Z = 0.0;
	if (!Left.Normalize() || !Along.Normalize())
	{
		return false;
	}
	// Fixed: a box a lying trunk turns into, beside it from the hips to the shoulders, a body's width out, from 10 cm over the floor under a
	// lying pelvis to a lying shoulder's height. It only says "beside the body"; nothing of the turn is tuned by it.
	constexpr double OutCm = 45.0;
	constexpr double HalfAlongCm = 30.0;
	constexpr double HalfAcrossCm = 18.0;
	constexpr double HalfUpCm = 16.0;
	constexpr double UpCm = 14.0;
	const FVector Centre = PelvisCm + Along * HalfAlongCm + Left * (bLeft ? OutCm : -OutCm) + FVector(0.0, 0.0, UpCm);
	const FQuat Turn = FRotationMatrix::MakeFromXY(Along, Left).ToQuat();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxTurnSide), false, GetOwner());
	// Decision 527: the player's own body too (in a headset an upright capsule of a type of its own that blocks the body; with the static
	// world, things and bodies alone a body on its back turned over toward a player standing 55 to 65 cm beside it, fell back against his
	// legs and lay). Not every object type: a scenario's spectator, a pawn's query sphere at the world's origin, is under a body laid there.
	// (Fixed: the project's object type PlayerBody is the first game channel, Config/DefaultEngine.ini; this module does not know the
	// interaction module that names it.)
	constexpr ECollisionChannel PlayerBodyType = ECC_GameTraceChannel1;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(PlayerBodyType);
	return World->OverlapAnyTestByObjectType(Centre, Turn, Objects, FCollisionShape::MakeBox(FVector(HalfAlongCm, HalfAcrossCm, HalfUpCm)), Query);
}

bool USandboxBodyController::StartRoll(double SideDeg, bool bOnLeft, bool bFacingDown, FString& OutError)
{
	if (!Mesh->GetBodyInstance(Tuning.Rig.Pelvis))
	{
		OutError = TEXT("the pelvis has no body");
		return false;
	}
	// Decision 524 (getup.turn_away): a body on its back turns over the clear side when the side it lies toward has something beside it.
	// Fixed: only a body that lies nearly flat, whose side is a toss-up; one already tipped onto a side would roll back over its back the
	// long way (a body tipped 43 degrees, turned the other way, failed its get-up five times beside the table).
	constexpr double TurnAwayFlatDeg = 20.0;
	if (Tuning.GetUp.TurnAway > 0.5 && Tuning.GetUp.TurnFront > 0.5 && Sense.Holds.Num() == 0 && SideDeg < TurnAwayFlatDeg &&
		IsSideBlocked(bOnLeft) && !IsSideBlocked(!bOnLeft))
	{
		bOnLeft = !bOnLeft;
		++TurnsAway;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: something lies beside the body's %s side at %.3f s: it turns over its %s"),
			bOnLeft ? TEXT("right") : TEXT("left"), ElapsedS, bOnLeft ? TEXT("left") : TEXT("right"));
	}
	// Which way: by where the front looks, or as getup.roll_way says; after an attempt with a roll that was given up, the other way
	// (the same roll from the same place fails the same way).
	const int32 Way = FMath::RoundToInt32(Tuning.GetUp.RollWay);
	bool bToFront = Way == 1 ? true : Way == 2 ? false : bFacingDown;
	// (Only when the way is not set: since decision 195 every roll goes onto the back, and the roll onto the front, which the owner
	// did not take, is not to come back after an attempt given up.)
	if (GivenUpRollWay != INDEX_NONE && Way == 0)
	{
		bToFront = GivenUpRollWay == 0;
	}
	// Decision 384 (getup.turn_front): every roll is a turn onto the front; from a side it begins with the stage that goes over.
	const bool bTurn = Tuning.GetUp.TurnFront > 0.5 && Sense.Holds.Num() == 0;
	if (bTurn)
	{
		bToFront = true;
	}
	GetUpRun = FGetUpRun();
	GetUpRun.bRolling = true;
	GetUpRun.bRollOnLeft = bOnLeft;
	GetUpRun.bRollToFront = bToFront;
	if (bTurn)
	{
		GetUpRun.TurnStage = SideDeg >= Tuning.GetUp.RollSideDeg ? 2 : 0;
		GetUpRun.TurnStageAtS = ElapsedS;
	}
	FSandboxGetUpRoll Roll;
	Roll.AtS = ElapsedS;
	Roll.bOnLeft = bOnLeft;
	Roll.bToFront = bToFront;
	Roll.FromDeg = SideDeg;
	Roll.bFacingDownFrom = bFacingDown;
	GetUpView.Rolls.Add(Roll);
	BeginAttemptHolds();
	BeginAttemptView();
	GetUpView.Clip.Reset();
	// L6 again (getup.roll_staged; decision 193): the target is first where the body lies, so that the muscles coming up pull it
	// nowhere (the pose it lay in is its fall's, which it does not lie in: at full strength that turned it onto its back), and the
	// trunk is held there while the limbs go to their supports.
	if (Tuning.GetUp.RollStaged > 0.5 || bTurn)
	{
		USandboxAnimInstance* Animation = AnimInstance();
		FString PoseError;
		if (Animation && PoseRig.Build(Tuning.Poses.Stance, GetUpRun.RollLay, PoseError))
		{
			const TArray<FTransform>& Space = Mesh->GetComponentSpaceTransforms();
			const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
			bool bAll = GetUpRun.RollLay.Num() > 0;
			for (FSandboxPoseBone& Bone : GetUpRun.RollLay)
			{
				const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
				if (!Space.IsValidIndex(Bone.MeshBoneIndex) || !Space.IsValidIndex(Parent))
				{
					bAll = false;
					break;
				}
				Bone.Rotation = (Space[Parent].GetRotation().Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
			}
			if (bAll)
			{
				Animation->SetTargetPose(GetUpRun.RollLay, 0.0);
			}
			else
			{
				GetUpRun.RollLay.Reset();
			}
		}
	}
	// The pose is the roll's (ApplyPose, through the state's tuning), and the muscles come up from nothing as for any get-up.
	if (GetUpRun.TurnStage == 0)
	{
		EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; turns from its back over its %s side onto its front (%.0f deg)"),
			GetUpRestS(), bOnLeft ? TEXT("left") : TEXT("right"), SideDeg));
		return true;
	}
	EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; rolls onto its %s from its %s side (%.0f deg)"), GetUpRestS(),
		bToFront ? TEXT("front") : TEXT("back"), bOnLeft ? TEXT("left") : TEXT("right"), SideDeg));
	return true;
}

void USandboxBodyController::PlaceTurnPalm(int32 Side)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	// How high the wrist of a hand that lies flat on the floor is over it: half the hand's thickness and the skin. Fixed: a measure of the hand.
	constexpr double WristOverFloorCm = 3.0;
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	const int32 End = Mesh->GetBoneIndex(Hands[Side]);
	double FloorZ = 0.0;
	if (!Animation || End == INDEX_NONE || !Pelvis || !Pelvis->IsValidBodyInstance() || !Chest || !Chest->IsValidBodyInstance() || !SurfaceUnderPelvis(FloorZ))
	{
		return;
	}
	const FVector Shoulders[2] = { Mesh->GetBoneLocation(Uppers[0]), Mesh->GetBoneLocation(Uppers[1]) };
	const FVector Up = (Chest->GetUnrealWorldTransform().GetLocation() - Pelvis->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
	const FVector Along = FVector(Up.X, Up.Y, 0.0).GetSafeNormal();
	const FVector Left = Shoulders[0] - Shoulders[1];
	// The way the body goes over: level, across its length, where its front looks (FSandboxBodyProbe::LyingSide's front). The point is
	// measured from the shoulder that lies: the body does not come down flat, it stays propped with the other shoulder some 50 cm up,
	// and a point the shoulders' width out (where that shoulder would land) was 63 to 69 cm from it, past the arm's reach: the wrist
	// hung 11 to 29 cm over the floor.
	const FVector Front = FVector::CrossProduct(Up, Left.GetSafeNormal());
	FVector Out = Front - Along * (Front | Along);
	Out.Z = 0.0;
	Out = Out.GetSafeNormal();
	FVector Point = Shoulders[1 - Side] + Out * Tuning.GetUp.TurnPalmOutCm - Along * Tuning.GetUp.TurnPalmBackCm;
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return;
	}
	Point.Z = FloorZ + WristOverFloorCm;
	// The elbow up and a little out and back, as an arm that props the chest has it (the mesh's space).
	const FVector Pole = Mesh->GetComponentTransform().InverseTransformVectorNoScale(FVector::UpVector + Out * 0.4 - Along * 0.4).GetSafeNormal();
	Animation->SetLimbBend(End, Pole, FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderRange;
	FSandboxJointLimits ElbowRange;
	if (FSandboxPoseRig::ReadJointLimits(Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Mesh, Lowers[Side], ElbowRange))
	{
		Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
	}
	Animation->SetLimbTarget(End, Point, 1.0, Tuning.GetUp.TurnPalmBlendS);
	SetPalmAxes();
	FSandboxPoseRig::ReadJointLimits(Mesh, Hands[Side], PalmWristLimits[Side]);
	// The fingers toward the head and a little in, the palm down.
	Animation->SetLimbEndAim(End, (Along - Out * 0.3).GetSafeNormal(), FVector(0.0, 0.0, -1.0), HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], 1.0,
		Tuning.GetUp.TablePalmAimFadeFromDeg, Tuning.GetUp.TablePalmAimFadeToDeg);
	bTurnPalm[Side] = true;
	TurnPalmCm[Side] = Point;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lays its %s palm on the floor at %.3f s, %.0f cm from its shoulder"), Side == 0 ? TEXT("left") : TEXT("right"),
		ElapsedS, FVector::Dist(Point, Shoulders[Side]));
}

bool USandboxBodyController::TurnPalmsInReach() const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	// A hand is laid at about its arm's full length from a shoulder that is still up and comes down to it: a place is lost only
	// well beyond that. A fifth of the arm's length, fixed: it says "clearly away", not "at full stretch".
	constexpr double LostBeyond = 1.5;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bTurnPalm[Side])
		{
			continue;
		}
		const FVector Shoulder = Mesh->GetBoneLocation(Uppers[Side]);
		const FVector Elbow = Mesh->GetBoneLocation(Lowers[Side]);
		const FVector Wrist = Mesh->GetBoneLocation(Hands[Side]);
		if ((TurnPalmCm[Side] - Shoulder).Size() > LostBeyond * ((Elbow - Shoulder).Size() + (Wrist - Elbow).Size()))
		{
			return false;
		}
	}
	return true;
}

void USandboxBodyController::ReleaseTurnPalms(bool bAtOnce)
{
	// Decision 389: let go because the get-up ended otherwise or the hand's place is one no longer. Over a tenth of a second, fixed: it
	// says "at once, without a jump of the target in one frame" (over turn_palm_release_s the body moves away under the fading target
	// and the arm swings after a place it has left: a target that stepped 144 to 165 degrees in a frame).
	constexpr double AtOnceS = 0.1;
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bTurnPalm[Side])
		{
			continue;
		}
		bTurnPalm[Side] = false;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn's %s hand is let go at %.3f s over %.2f s"), Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS, bAtOnce ? 0.1 : Tuning.GetUp.TurnPalmReleaseS);
		const int32 End = Mesh->GetBoneIndex(Hands[Side]);
		if (Animation && End != INDEX_NONE)
		{
			// From its last target, the bend kept, as the palms on a tabletop are let go.
			Animation->SetLimbTarget(End, TurnPalmCm[Side], 0.0, bAtOnce ? AtOnceS : Tuning.GetUp.TurnPalmReleaseS);
		}
	}
}

void USandboxBodyController::UpdateRoll(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateRoll);
	if (bHeldUp)
	{
		GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
		return;
	}
	// The muscles come up from nothing, as in a clip's ease (UpdateGetUp).
	if (!GetUpRun.bEased)
	{
		PushTuningToControls();
		const bool bHitOver = IsHitOverInState();
		GetUpRun.bEased = GetUpEase() >= 1.0 && bHitOver;
	}
	// Nothing of the world pulls on a body that rolls: a hit while it rolls has no authority to take, and is not judged again by the clip.
	CarryYieldSeenS = FMath::Max(CarryYieldSeenS, FlinchStartedS);
	// How long and how hard a hand held the body while it rolled (read only), as while it follows a clip.
	MeasureGetUpHolds(DeltaTime);
	GetUpView.PressedMaxN = FMath::Max(GetUpView.PressedMaxN, SustainedN.Size());
	double SideDeg = 90.0;
	bool bOnLeft = false;
	bool bFacingDown = false;
	const double TookS = ElapsedS - States.EnteredS;
	// Hips that give no line (a degenerate pose) are read as still on the side: the roll then ends by roll_s, never not at all.
	const bool bRead = ReadLyingSide(SideDeg, bOnLeft, bFacingDown);
	FSandboxGetUpRoll& Roll = GetUpView.Rolls.Last();
	if (bRead)
	{
		Roll.ToDeg = SideDeg;
		Roll.bFacingDownTo = bFacingDown;
	}
	else
	{
		SideDeg = 90.0;
	}
	bool bDone = false;
	if (GetUpRun.TurnStage != INDEX_NONE)
	{
		// Decision 384 (getup.turn_front): the turn's stages. Gathered by its time; pushed until the hips' line stands on its side;
		// over until the front looks down, each at the latest getup.turn_wait_s after its pose has come in; settled by its time.
		const double StageS = ElapsedS - GetUpRun.TurnStageAtS;
		const bool bDown = bRead && bFacingDown && SideDeg <= Tuning.GetUp.RollDoneDeg;
		// Decision 387 (getup.turn_palm): going over, once the front looks down the hand that comes over is laid on the floor where its
		// shoulder will come down, as a support, and stays. (Laid as the going over began, out of its reach across the body, the
		// stretched arm met the floor before the body was over and held it on its side; laid as the front first looked down, it pushed
		// a body that had come onto its side slowly back onto its back: not before the hips are TurnPalmFromDeg from level or less.)
		if (Tuning.GetUp.TurnPalm > 0.5 && GetUpRun.TurnStage == 2 && bRead && bFacingDown && SideDeg <= Tuning.GetUp.TurnPalmFromDeg &&
			!bTurnPalm[GetUpRun.bRollOnLeft ? 1 : 0] && !GetUpRun.bTurnPalmLost)
		{
			PlaceTurnPalm(GetUpRun.bRollOnLeft ? 1 : 0);
			GetUpRun.TurnPalmAtS = bTurnPalm[GetUpRun.bRollOnLeft ? 1 : 0] ? ElapsedS : -1.0;
		}
		// Decision 389: a hand whose place has left its arm's reach, or from which the body has rolled back, front up, is let go at once
		// and the turn goes on without it (beside a wall the laid hand stayed under a body that came back onto its back, and through the
		// clip from the back that followed).
		if ((bTurnPalm[0] || bTurnPalm[1]) && ((bRead && !bFacingDown) || !TurnPalmsInReach()))
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lets its hand go at %.3f s (%s)"), ElapsedS,
				bRead && !bFacingDown ? TEXT("the body rolled back, its front up") : TEXT("its place is out of the arm's reach"));
			ReleaseTurnPalms(true);
			GetUpRun.TurnPalmAtS = -1.0;
			GetUpRun.bTurnPalmLost = true;
		}
		// Propped on that hand, its front down: the going over is done whether or not the body lies flat (it rises from the prop).
		const bool bPropped = GetUpRun.TurnStage == 2 && GetUpRun.TurnPalmAtS >= 0.0 && bRead && bFacingDown &&
			ElapsedS - GetUpRun.TurnPalmAtS >= Tuning.GetUp.TurnPalmBlendS + Tuning.GetUp.TurnPalmPropS;
		const bool bNext = GetUpRun.TurnStage == 0 ? StageS >= Tuning.GetUp.TurnGatherS :
			GetUpRun.TurnStage == 1 ? (bRead && (SideDeg >= Tuning.GetUp.TurnSideDeg || bFacingDown)) || StageS >= Tuning.GetUp.TurnPushS + Tuning.GetUp.TurnWaitS :
			GetUpRun.TurnStage == 2 ? (bDown && GetUpRun.TurnPalmAtS < 0.0) || bPropped || StageS >= Tuning.GetUp.TurnOverS + Tuning.GetUp.TurnWaitS :
			GetUpRun.TurnStage == 4 ? StageS >= Tuning.GetUp.TurnFreeS :
			StageS >= Tuning.GetUp.TurnSettleS;
		if (!bNext)
		{
			return;
		}
		// (Once: a turn that waits for its trunk to be still, getup.roll_still_s, comes here every tick of the wait.)
		if (ElapsedS - GetUpRun.RollStillSeenS > 0.02)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn's stage %d is over at %.2f s after %.2f s: the hips %.0f deg from level, the front %s"),
				GetUpRun.TurnStage, ElapsedS, StageS, SideDeg, bFacingDown ? TEXT("down") : TEXT("up"));
		}
		// (A body that did not come over does not settle: its clip is chosen as it lies.)
		// (A body propped on its hand does not settle either: it rises from the prop. Laid flat first, it lay 1 s and rose 1.1 s later,
		// and the settled pose under a laid hand turned two bodies of four back onto their backs.)
		if (GetUpRun.TurnStage < 2 || (GetUpRun.TurnStage == 2 && bDown && !bPropped && GetUpRun.TurnPalmAtS < 0.0 && Tuning.GetUp.TurnSettleS > 0.0))
		{
			++GetUpRun.TurnStage;
			GetUpRun.TurnStageAtS = ElapsedS;
			ApplyPose();
			return;
		}
		// C49 (decision 459): propped, it frees the arm it lay on before its clip.
		if (GetUpRun.TurnStage == 2 && bPropped && Tuning.GetUp.TurnFreeS > 0.0)
		{
			GetUpRun.TurnStage = 4;
			GetUpRun.TurnStageAtS = ElapsedS;
			ApplyPose();
			return;
		}
		bDone = bDown || bPropped || (GetUpRun.TurnStage == 3 && bRead && bFacingDown) || (GetUpRun.TurnStage == 4 && bRead && bFacingDown);
		GetUpRun.bTurnedOver = bRead && bFacingDown;
		GetUpRun.bTurnPropped = bPropped && GetUpRun.bTurnedOver;
	}
	else
	{
		// L6 again (getup.roll_staged): the limbs are at their supports; now the trunk turns over them.
		const bool bStaged = Tuning.GetUp.RollStaged > 0.5;
		if (bStaged && !GetUpRun.bRollTrunk && TookS >= Tuning.GetUp.RollLimbsS)
		{
			GetUpRun.bRollTrunk = true;
			ApplyPose();
		}
		// The pose has come in: on toward getup.roll_push times it until roll_s, so that the target never stands still (C19).
		const double PushFromS = bStaged ? Tuning.GetUp.RollLimbsS + Tuning.GetUp.RollTrunkS : Tuning.GetUp.RollBlendS;
		if (!GetUpRun.bRollPushed && (!bStaged || GetUpRun.bRollTrunk) && TookS >= PushFromS && Tuning.GetUp.RollPush != 1.0)
		{
			GetUpRun.bRollPushed = true;
			ApplyPose();
		}
		// (Staged, the roll is over once the trunk has turned too: the limbs going to their supports tip the hips past roll_done_deg.)
		bDone = SideDeg <= Tuning.GetUp.RollDoneDeg && (!bStaged || TookS >= PushFromS);
		if (!bDone && TookS < Tuning.GetUp.RollS)
		{
			return;
		}
	}
	// C49 (decision 459; getup.roll_still_s, roll_still_dps): a roll that is over waits, up to roll_still_s, for the trunk to turn
	// slower than roll_still_dps before its clip is chosen and laid where the body is.
	const bool bEndsPropped = GetUpRun.TurnStage == 2 && GetUpRun.TurnPalmAtS >= 0.0;
	if (Tuning.GetUp.RollStillS > 0.0 && (!bEndsPropped || Tuning.GetUp.RollStillPropped > 0.5))
	{
		// (Counted from the tick the wait was first reached in a row: a turn whose prop was lost goes back to its stage, and the
		// wait begins again when it is over.)
		constexpr double WaitTickGapS = 0.02;
		if (GetUpRun.RollStillFromS < 0.0 || ElapsedS - GetUpRun.RollStillSeenS > WaitTickGapS)
		{
			GetUpRun.RollStillFromS = ElapsedS;
		}
		GetUpRun.RollStillSeenS = ElapsedS;
		double SpinDps = 0.0;
		for (const FName& Trunk : { Tuning.Rig.Pelvis, Tuning.Rig.Chest })
		{
			const FSandboxSensedBody* Body = SenseBody(Trunk);
			if (Body && Body->IsValidBodyInstance())
			{
				SpinDps = FMath::Max(SpinDps, FMath::RadiansToDegrees(Body->GetUnrealWorldAngularVelocityInRadians().Size()));
			}
		}
		const double WaitedS = ElapsedS - GetUpRun.RollStillFromS;
		if (SpinDps > Tuning.GetUp.RollStillDps && WaitedS < Tuning.GetUp.RollStillS)
		{
			return;
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the roll waited %.2f s for the trunk to be still: it turns %.0f deg/s"), WaitedS, SpinDps);
	}
	// Decision 387: the hands laid on the floor stay there while the clip's push off the floor begins (UpdateGetUp lets them go).
	// (Decision 389: not under a body that did not end front down: it rises by another clip.)
	if (!GetUpRun.bTurnedOver)
	{
		ReleaseTurnPalms(true);
	}
	TurnPalmReleaseAtS = ElapsedS + Tuning.GetUp.TurnPalmHoldS;
	Roll.DurationS = TookS;
	Roll.bDone = bDone;
	Roll.Ended = bDone ? TEXT("rolled") : GetUpRun.TurnStage != INDEX_NONE ? TEXT("turn_wait_s") : TEXT("roll_s");
	GetUpRun.bRolling = false;
	GetUpRun.bRolled = true;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the roll is over at %.2f s after %.2f s: the hips %.0f deg from level (%s)"), ElapsedS, TookS, SideDeg,
		bDone ? TEXT("rolled") : TEXT("its time ran out"));
	// Under the clip the body keeps the pose it lay in, as without a roll.
	ApplyPose();
	FString Error;
	if (!StartClip(false, Error))
	{
		bGetUpBroken = true;
		UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Error);
		GiveUpGetUp(ESandboxGiveUp::NoClip, FString::Printf(TEXT("no clip after the roll: %s"), *Error));
	}
}

double USandboxBodyController::CarryEase() const
{
	// (Decision 202: after the palms on the tabletop, as after a roll, from when the clip began.)
	if (!GetUpRun.bRolled && !TableRun.bTabled)
	{
		return GetUpEase();
	}
	if (States.Now != ESandboxBodyState::GetUp || Tuning.GetUp.EaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, (ElapsedS - GetUpRun.ClipStartedS) / Tuning.GetUp.EaseS);
}

double USandboxBodyController::AssistStateEase() const
{
	if (States.Now != ESandboxBodyState::GetUp)
	{
		return 1.0;
	}
	return IsLed() || GetUpRun.bRolling ? 0.0 : CarryEase();
}

bool USandboxBodyController::StartClip(bool bNewAttempt, FString& OutError, bool bAfterTable)
{
	SANDBOX_SCOPE(StartClip);
	FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		OutError = TEXT("the pelvis has no body");
		return false;
	}
	const FSandboxClipPose* Best = nullptr;
	FString BestPath;
	// The time in the clip the attempt begins from, and the clip's root in the world.
	double StartTimeS = 0.0;
	FTransform Frame;
	FSandboxGetUpStart Start;
	FString How;
	// R2, step 10 (getup.fit_surface): the clip is laid on what the pelvis lies on, not on the floor last stood on.
	bChoosingFloorSet = false;
	if (Tuning.GetUp.FitSurface > 0.5)
	{
		bChoosingFloorSet = SurfaceUnderPelvis(ChoosingFloorZ);
	}
	// FR-63 (getup.over_surface; decision 146): a body bent over a tabletop, or slumped on a seat, with both feet on the floor gets up
	// by the part of a clip that fits it, laid on the floor under its feet.
	bChoosingOverSurface = false;
	// (Decision 202, the push from a tabletop: after its palms on the tabletop, the over-surface clip as well.)
	if (Tuning.GetUp.OverSurface > 0.5 || bAfterTable)
	{
		double FloorZ = 0.0;
		if (IsOverSurface(FloorZ, true))
		{
			bChoosingOverSurface = true;
			bChoosingFloorSet = true;
			ChoosingFloorZ = FloorZ;
		}
	}
	// R2, step 8: the motion library's matcher chooses the clip (a get-up or its mirror image), the time and where it is laid (since
	// R2's rest the only choice: the rule by the pelvis's lean and getup.clip_* went).
	bChoosingTableLegs = bAfterTable && bChoosingOverSurface && Tuning.GetUp.TableLegs > 0.5;
	const bool bMatched = ChooseByMatch(BestPath, StartTimeS, Frame, Start, OutError);
	bChoosingTableLegs = false;
	if (!bMatched)
	{
		bChoosingOverSurface = false;
		bChoosingFloorSet = false;
		return false;
	}
	Best = FindClip(BestPath);
	if (!Best)
	{
		bChoosingOverSurface = false;
		bChoosingFloorSet = false;
		OutError = FString::Printf(TEXT("the matcher chose '%s', which is not read"), *BestPath);
		return false;
	}
	// The variant's name says whether it is a mirror image (a key's mark would be taken for an extension by GetBaseFilename).
	const int32 Chosen = MotionLibrary.FindVariant(BestPath);
	How = FString::Printf(TEXT("%sby '%s' from %.2f s (cost %.1f cm: places %.1f cm, lean %.1f deg; next '%s' %.1f cm)"), bChoosingOverSurface ? TEXT("over a surface, ") : TEXT(""),
		Chosen != INDEX_NONE ? *MotionLibrary.GetVariants()[Chosen].Name : *BestPath, StartTimeS, Start.CostCm, Start.PlacesCm, Start.UpDeg,
		*Start.Next, Start.NextCostCm);
	const FTransform First = Best->PelvisAt(StartTimeS);
	// How far the clip as laid stands from the body (read only), before anything of the attempt moves.
	Start.AtS = ElapsedS;
	Start.Clip = BestPath;
	Start.bMirrored = BestPath.EndsWith(FSandboxMotionLibrary::MirrorMark);
	Start.TimeS = StartTimeS;
	MeasureStart(*Best, StartTimeS, Frame, Start);
	const bool bFloorSet = bChoosingFloorSet;
	const double FloorZ = ChoosingFloorZ;
	const bool bOverSurfaceStart = bChoosingOverSurface;
	bChoosingOverSurface = false;
	bChoosingFloorSet = false;
	Start.FloorOverCm = bFloorSet ? FloorZ - LastSupportHeightCm : 0.0;

	if (!HoldClip(BestPath, StartTimeS, 0.0, OutError))
	{
		return false;
	}
	GetUpView.Starts.Add(Start);
	// At once and whole: it is the strength of the muscles that comes up from nothing, not the pose that comes in.
	ClipHold.Share = 1.0;
	ClipHold.CrossShare = 1.0;
	// After a roll the attempt goes on: what is known of its roll stays.
	const FGetUpRun Before = GetUpRun;
	GetUpRun = FGetUpRun();
	// (Decision 202: after the palms the attempt goes on, but it did not roll.)
	if (!bNewAttempt && !bAfterTable)
	{
		// Not bEased: the clip's own ease (the assist's, CarryEase) begins now, and is pushed until it is up.
		GetUpRun.bRolled = true;
		GetUpRun.bRollOnLeft = Before.bRollOnLeft;
		GetUpRun.bRollToFront = Before.bRollToFront;
	}
	GetUpRun.ClipStartedS = ElapsedS;
	GetUpRun.StartIndex = GetUpView.Starts.Num() - 1;
	GetUpRun.bFloorSet = bFloorSet;
	GetUpRun.bOverSurface = bOverSurfaceStart;
	// Decision 202 (the push from a tabletop): after the palms the trunk rises from the tabletop, with the table's rate, release and
	// step. Set whether or not the start is blended below (decision 254: a start pose that could not be read left it false).
	GetUpRun.bTablePush = bAfterTable && bOverSurfaceStart;
	GetUpRun.FloorZ = FloorZ;
	GetUpRun.Variant = MotionLibrary.IsBuilt() ? MotionLibrary.FindVariant(BestPath) : INDEX_NONE;
	GetUpRun.Path = BestPath;
	GetUpRun.Frame = Frame;
	// Every clip is led (the clip-following path went with R2's rest); decision 17 still counts each attempt as led or not.
	GetUpRun.bCarryAsked = true;
	// Decision 22 (getup.start_blend_s): the start goes from where the body is. The clip layer crosses from the body's own pose (each
	// bone's local rotation as the simulation has it now) to the clip's first pose over that time, and the carry's targets from where
	// each body lies (UpdateCarry). Read only of the body.
	if (Tuning.GetUp.StartBlendS > 0.0)
	{
		TArray<FSandboxPoseBone> FromBones;
		Best->Evaluate(0.0, FromBones);
		const TArray<FTransform>& Space = Mesh->GetComponentSpaceTransforms();
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		bool bAll = FromBones.Num() > 0;
		// C25 (getup.start_from_target): after a roll, from the pose its muscles were asked for (what Physics Control cached), which
		// the trunk lags by up to 30 degrees at the roll's end: crossed from the body's own pose the targets stepped back by that.
		const bool bFromTarget = Tuning.GetUp.StartFromTarget > 0.5 && !bNewAttempt && !bAfterTable && Control != nullptr;
		for (FSandboxPoseBone& Bone : FromBones)
		{
			if (!Space.IsValidIndex(Bone.MeshBoneIndex))
			{
				bAll = false;
				break;
			}
			const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
			if (bFromTarget)
			{
				const FQuat ChildTarget = Control->GetCachedBoneTransform(Mesh, Skeleton.GetBoneName(Bone.MeshBoneIndex)).GetRotation();
				const FQuat ParentTarget = Parent != INDEX_NONE ? Control->GetCachedBoneTransform(Mesh, Skeleton.GetBoneName(Parent)).GetRotation() : FQuat::Identity;
				Bone.Rotation = (ParentTarget.Inverse() * ChildTarget).GetNormalized();
				continue;
			}
			const FQuat ParentRotation = Space.IsValidIndex(Parent) ? Space[Parent].GetRotation() : FQuat::Identity;
			Bone.Rotation = (ParentRotation.Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
		}
		if (!bAll)
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up's start is not blended (getup.start_blend_s): the body's own pose could not be read; the clip's first pose is taken whole"));
		}
		else
		{
			ClipHold.From = MoveTemp(FromBones);
			ClipHold.FromPelvis = First;
			ClipHold.CrossShare = 0.0;
			ClipHold.CrossS = Tuning.GetUp.StartBlendS;
			ClipHold.FromPart.Reset();
			// L6, step 2 (getup.start_order; decision 101): the body gathers itself part by part, the trunk and the head, then
			// the knees (start_knees_first), the arms, then the thighs, each by its own share of a longer cross: by one share the whole pose went at once, the
			// arms to a right angle and the legs apart "with a jerk, as if an animation is switched on".
			// Not after a roll: the clip's clock runs from its first tick then (the muscles are up already), and a leg that kept
			// its lying angles for a quarter of a second would lag a clip that plays.
			// (L6, step 3, getup.start_order_roll: after a roll too, over what is left of the gathering since the attempt began.)
			const bool bAfterRoll = !bNewAttempt && !bAfterTable;
			// Decision 202: the trunk rises from the tabletop over table_push_s, by the parts of StartPartOver's push.
			const bool bPush = GetUpRun.bTablePush;
			if (bPush || (Tuning.GetUp.StartOrder > 0.5 && (!bAfterRoll || Tuning.GetUp.StartOrderRoll > 0.5)))
			{
				ClipHold.CrossS = bPush ? FMath::Max(Tuning.GetUp.TablePushS, Tuning.GetUp.StartBlendS)
					: FMath::Max(Tuning.GetUp.StartOrderS - (bAfterRoll && Tuning.GetUp.StartOrderRoll < 1.5 ? ElapsedS - States.EnteredS : 0.0), Tuning.GetUp.StartBlendS);
				// What was handed over last belongs to the clip before: a layer let go before this cross hands a pose over must
				// not go on from it (ReleaseClipPose).
				ClipHold.Last.Reset();
				ClipHold.FromPart.Reserve(ClipHold.From.Num());
				for (const FSandboxPoseBone& Bone : ClipHold.From)
				{
					ClipHold.FromPart.Add(StartPartOf(Bone.MeshBoneIndex));
				}
			}
			GetUpRun.bStartBlend = true;
			for (const FSandboxSensedBody& Each : SensedBodies())
			{
				if (const FSandboxSensedBody* Instance = &Each; Instance->IsValidBodyInstance())
				{
					FTransform Lay = Instance->GetUnrealWorldTransform();
					Lay.SetScale3D(FVector::OneVector);
					GetUpRun.StartBodies.Add(Mesh->GetBoneName(Instance->InstanceBoneIndex), Lay);
				}
			}
		}
	}
	// What holds left of each body's springs in an attempt given up is not carried into the next: a hold still there takes its
	// chain down again in the first frame (UpdateCarry). (Kept, a chain whose share had not come back when the carry's share reached
	// 0 began the next attempt partly unled.)
	BeginAttemptHolds();
	Pelvis->Target = First * Frame;
	Pelvis->Target.SetScale3D(FVector::OneVector);
	SetAssistTarget(*Pelvis);
	if (!bNewAttempt)
	{
		// The attempt began with its roll: its time, its count and the state are the roll's.
		GetUpView.Clip = BestPath;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: after the %s, %s"), bAfterTable ? TEXT("palms on the tabletop") : TEXT("roll"), *How);
		return true;
	}
	BeginAttemptView();
	GetUpView.Clip = BestPath;
	EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; %s"), GetUpRestS(), *How));
	return true;
}

bool USandboxBodyController::IsOverSurface(double& OutFloorZ, bool bLog) const
{
	const FSandboxSensedBody* Body = SenseBody(Tuning.Rig.Pelvis);
	if (!Body || !Body->IsValidBodyInstance())
	{
		return false;
	}
	static const FName Feet[2] = { FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	const FSandboxSensedBody* FootL = SenseBody(Feet[0]);
	const FSandboxSensedBody* FootR = SenseBody(Feet[1]);
	// Over the floor the pelvis hangs above (fit_surface's sweep: past a table's edge it is the floor), else the floor last stood on
	// (which a body thrown onto a table may have taken from the tabletop).
	double UnderZ = 0.0;
	const bool bUnder = Tuning.GetUp.FitSurface > 0.5 && SurfaceUnderPelvis(UnderZ);
	const double FloorZ = bUnder ? FMath::Min(UnderZ, LastSupportHeightCm) : LastSupportHeightCm;
	const bool bFeetDown = FootL && FootL->IsValidBodyInstance() && FootR && FootR->IsValidBodyInstance() &&
		FootL->GetCOMPosition().Z - FloorZ <= Tuning.GetUp.OverFeetCm && FootR->GetCOMPosition().Z - FloorZ <= Tuning.GetUp.OverFeetCm;
	const double PelvisOverCm = Body->GetCOMPosition().Z - FloorZ;
	if (bLog && PelvisOverCm >= Tuning.GetUp.OverSurfaceCm)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the pelvis is %.0f cm over the floor, the feet %.0f and %.0f cm: %s"), PelvisOverCm,
			FootL && FootL->IsValidBodyInstance() ? FootL->GetCOMPosition().Z - FloorZ : -1.0,
			FootR && FootR->IsValidBodyInstance() ? FootR->GetCOMPosition().Z - FloorZ : -1.0,
			bFeetDown ? TEXT("over a surface, its feet on the floor") : TEXT("its feet not on the floor"));
	}
	// (Kneeling or on all fours the pelvis is as high, with the shins on the floor: not over a surface; the third reading.)
	static const FName Calves[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
	const FSandboxSensedBody* CalfL = SenseBody(Calves[0]);
	const FSandboxSensedBody* CalfR = SenseBody(Calves[1]);
	const bool bShinsUp = CalfL && CalfL->IsValidBodyInstance() && CalfR && CalfR->IsValidBodyInstance() &&
		CalfL->GetCOMPosition().Z - FloorZ >= Tuning.GetUp.OverShinsCm && CalfR->GetCOMPosition().Z - FloorZ >= Tuning.GetUp.OverShinsCm;
	OutFloorZ = FloorZ;
	return bFeetDown && bShinsUp && PelvisOverCm >= Tuning.GetUp.OverSurfaceCm;
}

namespace
{
	/** A surface's normal at least this upward is flat enough for a palm. */
	constexpr double TableFlatZ = 0.9;
	/** A surface under the palm's point counts as the one under the shoulder within this of its height. cm. */
	constexpr double TableSameCm = 3.0;
	/** How far above a point, and how far down from there, the surface is looked for. cm. */
	constexpr double TableLookAboveCm = 20.0;
	constexpr double TableLookDownCm = 100.0;
	/** The step by which a palm too near its shoulder is moved out over the surface, and the most steps. cm. */
	constexpr double TableOutStepCm = 2.0;
	constexpr int32 TableOutSteps = 10;
	/** The most steps by which a palm is moved in over the tabletop, each way, to lie wholly on it. */
	constexpr int32 TableInSteps = 10;
	/** A palm faces the tabletop when its way is this near straight down (37 degrees; measuring only). */
	constexpr double TableFlatPalm = 0.8;
}

bool USandboxBodyController::FindTablePalms(double FloorZ, FVector OutPalm[2], FVector OutAlong[2], bool bOutSide[2], double& OutTopZ) const
{
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxSensedBody* Hips = SenseBody(Tuning.Rig.Pelvis);
	UWorld* World = GetWorld();
	if (!World || !Hips || !Hips->IsValidBodyInstance() || Mesh->GetBoneIndex(Uppers[0]) == INDEX_NONE || Mesh->GetBoneIndex(Uppers[1]) == INDEX_NONE)
	{
		return false;
	}
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	const FVector Shoulders[2] = { Mesh->GetBoneLocation(Uppers[0]), Mesh->GetBoneLocation(Uppers[1]) };
	const FVector Between = (Shoulders[0] + Shoulders[1]) * 0.5;
	// The trunk's way over the surface, from the hips to between the shoulders.
	FVector Along = Between - Hips->GetCOMPosition();
	Along.Z = 0.0;
	Along = Along.GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		return false;
	}
	// Read only, as SenseFall's sweeps; only what stays where it is (a table with mass would go from under the hands), the character
	// itself left out.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxTablePalms), false, GetOwner());
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	const auto SurfaceAt = [&](const FVector& From, double NearZ, bool bNear, double& OutZ) -> bool
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByObjectType(Hit, From, From - FVector(0.0, 0.0, TableLookDownCm), Objects, Query))
		{
			return false;
		}
		if (Hit.ImpactNormal.Z < TableFlatZ || Hit.ImpactPoint.Z - FloorZ < Limits.TablePalmMinCm || (bNear && FMath::Abs(Hit.ImpactPoint.Z - NearZ) > TableSameCm))
		{
			return false;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	};
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	double SumZ = 0.0;
	int32 Found = 0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		bOutSide[Side] = false;
		const FVector Shoulder = Shoulders[Side];
		double UnderZ = 0.0;
		if (!SurfaceAt(Shoulder, 0.0, false, UnderZ))
		{
			continue;
		}
		// Out to its own side over the surface, square to the trunk's way.
		FVector Out = Shoulder - Between;
		Out.Z = 0.0;
		Out -= Along * (Out | Along);
		Out = Out.GetSafeNormal();
		const double ArmCm = ReferenceArmCm(Skeleton, Hands[Side]);
		if (Out.IsNearlyZero() || ArmCm <= 0.0)
		{
			continue;
		}
		// The wrist lies palm_along_cm behind the palm's middle: kept table_palm_reach_min_share of the arm from the shoulder, out over the
		// surface (nearer, the elbow folds past what it can and its target turns over: "a hand placed near its own shoulder").
		const double LeastCm = Limits.TablePalmReachMinShare * ArmCm;
		// Decision 209: the palm lies flat on the tabletop, wholly on it: the surface found table_palm_edge_cm from its middle along the trunk
		// and across it, both ways (a hand laid where it lay by the edge pressed its wrist on the tabletop's corner, and the arm went under
		// the table). Out to its side and toward the hips from under the shoulder first, then moved in over the tabletop, toward the head and
		// toward the trunk's middle, until it lies wholly on it within reach.
		const auto FitsOnTop = [&](const FVector& Palm, double& OutZ) -> bool
		{
			if (!SurfaceAt(Palm + FVector(0.0, 0.0, TableLookAboveCm), UnderZ, true, OutZ))
			{
				return false;
			}
			const FVector Around[4] = { Along, -Along, Out, -Out };
			for (const FVector& Way : Around)
			{
				double EdgeZ = 0.0;
				if (!SurfaceAt(Palm + Way * Limits.TablePalmEdgeCm + FVector(0.0, 0.0, TableLookAboveCm), OutZ, true, EdgeZ))
				{
					return false;
				}
			}
			return true;
		};
		FVector First = FVector(Shoulder.X, Shoulder.Y, UnderZ) + Out * Limits.TablePalmOutCm + Along * (Limits.TablePalmAheadCm - Limits.TablePalmBackCm);
		for (int32 Step = 0; Step < TableOutSteps && FVector::Dist(First - Along * Tuning.Behaviour.PalmAlongCm, Shoulder) < LeastCm; ++Step)
		{
			First += Out * TableOutStepCm;
		}
		FVector Palm = FVector::ZeroVector;
		double PalmZ = 0.0;
		bool bFound = false;
		// (Along the trunk both ways, the nearest first: by a side edge the place under the shoulder is too near it, and one toward the hips
		// is not.)
		for (int32 InStep = 0; InStep <= 2 * TableInSteps && !bFound; ++InStep)
		{
			const double AlongCm = (InStep % 2 == 1 ? (InStep + 1) / 2 : -(InStep / 2)) * TableOutStepCm;
			for (int32 AcrossStep = 0; AcrossStep <= TableInSteps && !bFound; ++AcrossStep)
			{
				const FVector Try = First + Along * AlongCm - Out * (AcrossStep * TableOutStepCm);
				const double FromShoulder = FVector::Dist(Try - Along * Tuning.Behaviour.PalmAlongCm, Shoulder);
				if (FromShoulder >= LeastCm && FromShoulder <= Limits.TableReleaseShare * ArmCm && FitsOnTop(Try, PalmZ))
				{
					Palm = Try;
					bFound = true;
				}
			}
		}
		if (!bFound)
		{
			continue;
		}
		Palm.Z = PalmZ;
		OutPalm[Side] = Palm;
		OutAlong[Side] = Along;
		bOutSide[Side] = true;
		SumZ += PalmZ;
		++Found;
	}
	OutTopZ = Found > 0 ? SumZ / Found : 0.0;
	return Found > 0;
}

bool USandboxBodyController::StartTablePalms(const FVector Palms[2], const FVector Alongs[2], const bool bSides[2], double TopZ, FString& OutError)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation)
	{
		OutError = TEXT("the mesh has no sandbox animation instance");
		return false;
	}
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	TableRun = FTablePalms();
	// The pose it lay in (as the staged roll's: each posed bone's local rotation now, read only of the body): the muscles that come up
	// hold the body where it lies while the palms come (the pose under it is its fall's, which it does not lie in).
	FString PoseError;
	if (!PoseRig.Build(Tuning.Poses.Stance, TableRun.Lay, PoseError))
	{
		OutError = FString::Printf(TEXT("the pose it lay in cannot be read: %s"), *PoseError);
		TableRun = FTablePalms();
		return false;
	}
	const TArray<FTransform>& Space = Mesh->GetComponentSpaceTransforms();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (FSandboxPoseBone& Bone : TableRun.Lay)
	{
		const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
		if (!Space.IsValidIndex(Bone.MeshBoneIndex) || !Space.IsValidIndex(Parent))
		{
			OutError = TEXT("the pose it lay in cannot be read: a bone without its parent");
			TableRun = FTablePalms();
			return false;
		}
		Bone.Rotation = (Space[Parent].GetRotation().Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
	}
	// The attempt begins as a roll's does (StartRoll).
	GetUpRun = FGetUpRun();
	BeginAttemptHolds();
	BeginAttemptView();
	GetUpView.Clip.Reset();
	++GetUpView.TableAttempts;
	TableRun.bPalming = true;
	TableRun.bTabled = true;
	TableRun.StartedS = ElapsedS;
	TableRun.TopZ = TopZ;
	TableRun.bLayHeld = true;
	Animation->SetLayer(TableRun.Lay, 1.0);
	for (const FSandboxSensedBody& Each : SensedBodies())
	{
		if (const FSandboxSensedBody* Instance = &Each; Instance->IsValidBodyInstance())
		{
			FTransform Lay = Instance->GetUnrealWorldTransform();
			Lay.SetScale3D(FVector::OneVector);
			TableRun.LayBodies.Add(Mesh->GetBoneName(Instance->InstanceBoneIndex), Lay);
		}
	}
	EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; over a tabletop %.0f cm up, lays its %s on it"), GetUpRestS(), TopZ,
		bSides[0] && bSides[1] ? TEXT("palms") : bSides[0] ? TEXT("left palm") : TEXT("right palm")));
	// Each palm: its elbow out and back (and down by table_palm_elbow_down, 0 in the files), about the elbow's own axis; the wrist first table_palm_approach_cm above the
	// surface (UpdateTablePalms lowers it).
	SetPalmAxes();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		const FSandboxSensedBody* Hand = SenseBody(Hands[Side]);
		if (!bSides[Side] || End == INDEX_NONE || !Hand || !Hand->IsValidBodyInstance() || PalmLocal[Side].IsNearlyZero())
		{
			continue;
		}
		if (HandThickCm[Side] < 0.0)
		{
			// The hand's own thickness at the palm's middle, from its shape, once (as UpdatePalm measures it).
			const FTransform HandNow = Hand->GetUnrealWorldTransform();
			const FVector PalmWay = HandNow.GetRotation().RotateVector(PalmLocal[Side]);
			const FVector PalmLine = HandNow.TransformPositionNoScale(HandAlongLocal[Side] * Tuning.Behaviour.PalmAlongCm);
			FVector OnHand;
			const float Far = SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + PalmWay * 20.0, OnHand);
			HandThickCm[Side] = Far > 0.0f ? FMath::Clamp(20.0 - static_cast<double>(Far), 0.0, 5.0) : 1.5;
			FSandboxPoseRig::ReadJointLimits(Mesh, Hands[Side], PalmWristLimits[Side]);
		}
		TableRun.PalmCm[Side] = Palms[Side];
		TableRun.AlongWorld[Side] = Alongs[Side];
		// Decision 209: the hand first rises clear of the tabletop where it is (a hand by the edge went to its place straight and stayed against
		// the edge, its wrist on the corner), table_palm_lift_back_cm back from the table along the trunk, then goes over to
		// table_palm_approach_cm above its place, and comes down onto it.
		TableRun.ApproachCm[Side] = Limits.TablePalmApproachCm;
		{
			const FVector WristNow = Hand->GetUnrealWorldTransform().GetLocation();
			// (A hand that hangs below the tabletop goes out to its own side as it rises, table_palm_lift_out_cm: straight up, its arm met
			// the edge under the shoulder that lies on it and the hand stayed curled on the edge.)
			FVector OutWay = Palms[Side] - Mesh->GetBoneLocation(Uppers[Side]);
			OutWay.Z = 0.0;
			OutWay -= Alongs[Side] * (OutWay | Alongs[Side]);
			OutWay = OutWay.GetSafeNormal();
			const bool bBelow = WristNow.Z < TopZ + Limits.TablePalmApproachCm;
			TableRun.LiftCm[Side] = FVector(WristNow.X, WristNow.Y, FMath::Max(WristNow.Z, TopZ + HandThickCm[Side] + Limits.TablePalmApproachCm)) -
				Alongs[Side] * Limits.TablePalmLiftBackCm + (bBelow ? OutWay * Limits.TablePalmLiftOutCm : FVector::ZeroVector);
		}
		TableRun.WristCm[Side] = TableRun.LiftCm[Side];
		const bool bLeft = Side == 0;
		const FVector Pole(bLeft ? Limits.TablePalmElbowOut : -Limits.TablePalmElbowOut, Limits.TablePalmElbowFore - Limits.TablePalmElbowBack, -Limits.TablePalmElbowDown);
		Animation->SetLimbBend(End, Pole.GetSafeNormal(), FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
		FSandboxJointLimits ShoulderRange;
		FSandboxJointLimits ElbowRange;
		if (FSandboxPoseRig::ReadJointLimits(Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Mesh, Lowers[Side], ElbowRange))
		{
			Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
		}
		Animation->SetLimbTarget(End, TableRun.WristCm[Side], 1.0, Limits.TablePalmLiftS);
		Animation->SetLimbEndAim(End, Alongs[Side], FVector(0.0, 0.0, -1.0), HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], 1.0,
			Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
		TableRun.bPlaced[Side] = true;
		++GetUpView.TablePalms;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s palm on the tabletop at %.3f s, %.0f cm from its shoulder"), bLeft ? TEXT("left") : TEXT("right"),
			ElapsedS, FVector::Dist(Palms[Side], Mesh->GetBoneLocation(Uppers[Side])));
	}
	return true;
}

void USandboxBodyController::UpdateTablePalms(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTablePalms);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation)
	{
		return;
	}
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	// The pose it lay in, under the palms until a clip lies over it (the clip's layer is then handed over every tick, UpdateClipPose).
	if (TableRun.bLayHeld)
	{
		if (ClipHold.Path.IsEmpty())
		{
			Animation->SetLayer(TableRun.Lay, 1.0);
		}
		else
		{
			TableRun.bLayHeld = false;
		}
	}
	if (TableRun.bPalming && States.Now == ESandboxBodyState::GetUp)
	{
		if (bHeldUp)
		{
			GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
			return;
		}
		// The muscles come up from nothing, as in a roll (UpdateRoll); the world holds the body where it lay (UpdateCarry), and a hit
		// takes that hold in proportion to its impulse, as while led (decision 20).
		if (!GetUpRun.bEased)
		{
			PushTuningToControls();
			const bool bHitOver = IsHitOverInState();
			GetUpRun.bEased = GetUpEase() >= 1.0 && bHitOver;
		}
		if (IsLed() && Limits.CarryYieldNs > 0.0 && FlinchStartedS >= States.EnteredS && FlinchStartedS > CarryYieldSeenS)
		{
			CarryYieldSeenS = FlinchStartedS;
			TakeCarryByHit(FlinchImpulseNs.Size(), TEXT("while its palms come onto the tabletop"), FlinchBone);
		}
		MeasureGetUpHolds(DeltaTime);
		GetUpView.PressedMaxN = FMath::Max(GetUpView.PressedMaxN, SustainedN.Size());
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!TableRun.bPlaced[Side] && !TableRun.bReleasing[Side])
		{
			continue;
		}
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		const FSandboxSensedBody* Hand = SenseBody(Hands[Side]);
		if (End == INDEX_NONE || !Hand || !Hand->IsValidBodyInstance())
		{
			TableRun.bPlaced[Side] = false;
			TableRun.bReleasing[Side] = false;
			continue;
		}
		const double Weight = Animation->GetLimbWeight(End);
		if (TableRun.bReleasing[Side])
		{
			// Let go from where it lay, its turn going with its weight; the limb's settings forgotten once it has gone.
			if (Weight <= 0.0)
			{
				Animation->ClearLimbSettings(End);
				TableRun.bReleasing[Side] = false;
				continue;
			}
			Animation->SetLimbEndAim(End, TableRun.AlongWorld[Side], FVector(0.0, 0.0, -1.0), HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side],
				FMath::Clamp(Weight, 0.0, 1.0), Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
			continue;
		}
		// A hand taken hold of is the hold's to answer: the palm leaves the tabletop.
		if (IsArmHeld(Side))
		{
			ReleaseTablePalm(Side);
			continue;
		}
		// Placed: up clear of the tabletop over table_palm_lift_s, over to table_palm_approach_cm above its place over table_palm_blend_s,
		// down onto it over table_palm_in_s, pressed table_palm_press_cm into it.
		const double SinceS = ElapsedS - TableRun.StartedS;
		const double Over = Limits.TablePalmBlendS > 0.0 ? FMath::Clamp((SinceS - Limits.TablePalmLiftS) / Limits.TablePalmBlendS, 0.0, 1.0) : (SinceS >= Limits.TablePalmLiftS ? 1.0 : 0.0);
		const double DownFromS = Limits.TablePalmLiftS + Limits.TablePalmBlendS;
		const double In = Limits.TablePalmInS > 0.0 ? FMath::Clamp((SinceS - DownFromS) / Limits.TablePalmInS, 0.0, 1.0) : (SinceS >= DownFromS ? 1.0 : 0.0);
		const double Down = FMath::SmoothStep(0.0, 1.0, In);
		const double AboveCm = TableRun.ApproachCm[Side] * (1.0 - Down) - Limits.TablePalmPressCm * Down;
		const FVector OnPlace = TableRun.PalmCm[Side] - TableRun.AlongWorld[Side] * Tuning.Behaviour.PalmAlongCm +
			FVector(0.0, 0.0, FMath::Max(HandThickCm[Side], 0.0) + AboveCm);
		TableRun.WristCm[Side] = FMath::Lerp(TableRun.LiftCm[Side], OnPlace, FMath::SmoothStep(0.0, 1.0, Over));
		Animation->MoveLimbTarget(End, TableRun.WristCm[Side], nullptr, nullptr, 0.0, 0.0);
		Animation->SetLimbEndAim(End, TableRun.AlongWorld[Side], FVector(0.0, 0.0, -1.0), HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], 1.0,
			Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
		// Measuring only: how near the palm's middle is to the tabletop, and how far the wrist is from the shoulder.
		const FTransform HandNow = Hand->GetUnrealWorldTransform();
		const FVector PalmNow = HandNow.TransformPositionNoScale(HandAlongLocal[Side] * Tuning.Behaviour.PalmAlongCm) +
			HandNow.GetRotation().RotateVector(PalmLocal[Side]) * FMath::Max(HandThickCm[Side], 0.0);
		const double GapCm = PalmNow.Z - TableRun.TopZ;
		GetUpView.TablePalmGapMinCm[Side] = GetUpView.TablePalmGapMinCm[Side] < 0.0 ? FMath::Max(GapCm, 0.0) : FMath::Min(GetUpView.TablePalmGapMinCm[Side], FMath::Max(GapCm, 0.0));
		GetUpView.TablePalmOnS[Side] += GapCm <= Tuning.GetUp.TablePalmOnCm ? DeltaTime : 0.0;
		// The palm lies on the surface once it has come down to it (its arm's strength comes up from then, TableArmScale).
		if (TableRun.OnS[Side] < 0.0 && Down >= 1.0 && FMath::Abs(GapCm) <= Tuning.GetUp.TablePalmOnCm)
		{
			TableRun.OnS[Side] = ElapsedS;
		}
		const double ArmCm = ReferenceArmCm(Skeleton, Hands[Side]);
		const double Reach = ArmCm > 0.0 ? FVector::Dist(HandNow.GetLocation(), Mesh->GetBoneLocation(Uppers[Side])) / ArmCm : 0.0;
		GetUpView.TableArmReachMax = FMath::Max(GetUpView.TableArmReachMax, Reach);
		// Measuring only (decision 210): how long the palm lies flat on the tabletop, facing it within 37 degrees and within its gap.
		if (HandNow.GetRotation().RotateVector(PalmLocal[Side]).Z <= -TableFlatPalm && FMath::Abs(GapCm) <= Limits.TablePalmOnCm)
		{
			GetUpView.TablePalmFlatS[Side] += DeltaTime;
		}
		// The push from a tabletop (decision 202): once the trunk has risen so far that the arm is near straight, or the push is over, the palm leaves the tabletop.
		if (!TableRun.bPalming && GetUpRun.bTablePush && (Reach >= Limits.TableReleaseShare || (!ClipHold.Path.IsEmpty() && ClipHold.CrossShare >= 1.0)))
		{
			ReleaseTablePalm(Side);
		}
	}
	// Decision 212: the step under the body in the push (nothing at all with getup.table_step 0 and no step under way).
	if (Limits.TableStep > 0.5 || TableRun.bStepPlaced || TableRun.bStepReleasing)
	{
		UpdateTableStep(DeltaTime);
	}
	// The palms' time is over: the clip begins (after the roll's way: the attempt goes on), the push from the tabletop.
	if (TableRun.bPalming && States.Now == ESandboxBodyState::GetUp && ElapsedS - TableRun.StartedS >= Limits.TablePalmS)
	{
		TableRun.bPalming = false;
		// A palm that has not come to lie on the tabletop by now is let go (it would push with nothing under it).
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (TableRun.bPlaced[Side] && TableRun.OnS[Side] < 0.0)
			{
				ReleaseTablePalm(Side);
			}
		}
		FString Error;
		if (!StartClip(false, Error, true))
		{
			bGetUpBroken = true;
			UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Error);
			GiveUpGetUp(ESandboxGiveUp::NoClip, FString::Printf(TEXT("no clip after the palms: %s"), *Error));
			return;
		}
		// Not a push after all (the over-surface test no longer holds): the palms leave the tabletop as the clip begins.
		if (!GetUpRun.bTablePush)
		{
			ReleaseTablePalm(0);
			ReleaseTablePalm(1);
		}
	}
}

void USandboxBodyController::ReleaseTablePalm(int32 Side)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	if (Side < 0 || Side > 1 || !TableRun.bPlaced[Side])
	{
		return;
	}
	USandboxAnimInstance* Animation = AnimInstance();
	const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
	TableRun.bPlaced[Side] = false;
	if (!Animation || End == INDEX_NONE)
	{
		return;
	}
	// From its last target, the bend kept (as R3's catch is let go): a target let go where the hand is, or worked out anew, jumps.
	Animation->SetLimbTarget(End, TableRun.WristCm[Side], 0.0, Tuning.GetUp.TableReleaseS);
	TableRun.bReleasing[Side] = true;
	if (!TableRun.bPlaced[0] && !TableRun.bPlaced[1])
	{
		GetUpView.TableReleasedS = ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s palm leaves the tabletop at %.3f s"), Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS);
}

void USandboxBodyController::EndTablePalms()
{
	ReleaseTablePalm(0);
	ReleaseTablePalm(1);
	ReleaseTableStep();
	TableRun.bPalming = false;
	TableRun.bTabled = false;
	if (TableRun.bLayHeld)
	{
		// The pose it lay in goes with the attempt; a clip's layer, if one came, is let go by its own way (ReleaseClipPose).
		TableRun.bLayHeld = false;
		if (ClipHold.Path.IsEmpty())
		{
			if (USandboxAnimInstance* Animation = AnimInstance())
			{
				Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
			}
		}
	}
}

double USandboxBodyController::TableArmScale(FName ChildBone) const
{
	if (!TableRun.bPlaced[0] && !TableRun.bPlaced[1] && !TableRun.bReleasing[0] && !TableRun.bReleasing[1])
	{
		return 1.0;
	}
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((TableRun.bPlaced[Side] || TableRun.bReleasing[Side]) && (ChildBone == Chain[Side][0] || ChildBone == Chain[Side][1] || ChildBone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = AnimInstance();
			const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			const double Weight = End != INDEX_NONE ? FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 0.0;
			// On its way the arm is weak (table_palm_travel_strength): a hand that the edge or the tabletop's friction holds back would
			// push the body over the tabletop instead; once its palm lies on it, it comes to table_palm_strength over table_palm_on_s.
			const double OnShare = TableRun.OnS[Side] >= 0.0 && Tuning.GetUp.TablePalmOnS > 0.0 ?
				FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ElapsedS - TableRun.OnS[Side]) / Tuning.GetUp.TablePalmOnS, 0.0, 1.0)) : TableRun.OnS[Side] >= 0.0 ? 1.0 : 0.0;
			const double Strength = FMath::Lerp(Tuning.GetUp.TablePalmTravelStrength, Tuning.GetUp.TablePalmStrength, OnShare);
			return 1.0 + (Strength - 1.0) * Weight;
		}
	}
	return 1.0;
}

double USandboxBodyController::TableCarryShare(FName Bone) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((TableRun.bPlaced[Side] || TableRun.bReleasing[Side]) && (Bone == Chain[Side][0] || Bone == Chain[Side][1] || Bone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = AnimInstance();
			const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			return End != INDEX_NONE ? 1.0 - FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 1.0;
		}
	}
	// Decision 212: the leg that steps under the body is its step's, not the clip's: the world does not pull it back to where the clip has it.
	static const FName Legs[2][3] = { { FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) },
		{ FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
	const int32 Step = TableRun.StepSide;
	if ((TableRun.bStepPlaced || TableRun.bStepReleasing) && (Step == 0 || Step == 1) && (Bone == Legs[Step][0] || Bone == Legs[Step][1] || Bone == Legs[Step][2]))
	{
		const USandboxAnimInstance* Animation = AnimInstance();
		return Animation && FootBoneIndex[Step] != INDEX_NONE ? 1.0 - FMath::Clamp(Animation->GetLimbWeight(FootBoneIndex[Step]), 0.0, 1.0) : 1.0;
	}
	return 1.0;
}

void USandboxBodyController::UpdateTableStep(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTableStep);
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	if (!Animation)
	{
		return;
	}
	// Let go: forgotten once its weight has gone, unless balance has placed that foot since (its settings are then balance's).
	if (TableRun.bStepReleasing)
	{
		const int32 Side = TableRun.StepSide;
		if ((Side != 0 && Side != 1) || Animation->GetLimbWeight(FootBoneIndex[Side]) <= 0.0 || Placement[Side].Mode != EPlacement::None)
		{
			if ((Side == 0 || Side == 1) && Placement[Side].Mode == EPlacement::None && Animation->GetLimbGoalWeight(FootBoneIndex[Side]) <= 0.0)
			{
				Animation->ClearLimbSettings(FootBoneIndex[Side]);
			}
			TableRun.bStepReleasing = false;
			TableRun.StepSide = INDEX_NONE;
		}
		return;
	}
	// Decision 212 (getup.table_step): once the push is this far on, the foot farther behind the pelvis steps forward under the body,
	// lifted over an arc and set down flat, while the palms still bear the weight. (Without it both legs stayed straight and on their toes
	// behind the body, parallel, and were pulled under it by the world: "the legs still look wooden".)
	if (TableRun.StepSide == INDEX_NONE && Limits.TableStep > 0.5 && States.Now == ESandboxBodyState::GetUp && GetUpRun.bTablePush &&
		!ClipHold.Path.IsEmpty() && ClipHold.CrossShare >= Limits.TableStepAt && FootBoneIndex[0] != INDEX_NONE && FootBoneIndex[1] != INDEX_NONE)
	{
		const FSandboxSensedBody* Hips = SenseBody(Tuning.Rig.Pelvis);
		if (Hips && Hips->IsValidBodyInstance())
		{
			// The trunk's way over the floor: from the feet's middle toward the pelvis (the body leans over the table that way).
			const FVector FootAt[2] = { Mesh->GetBoneLocation(Mesh->GetBoneName(FootBoneIndex[0])), Mesh->GetBoneLocation(Mesh->GetBoneName(FootBoneIndex[1])) };
			FVector Along = Hips->GetCOMPosition() - (FootAt[0] + FootAt[1]) * 0.5;
			Along.Z = 0.0;
			Along = Along.GetSafeNormal();
			if (!Along.IsNearlyZero())
			{
				const int32 Side = (FootAt[0] | Along) <= (FootAt[1] | Along) ? 0 : 1;
				// The ankle's height over the floor as the reference pose stands (its root on the floor).
				const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
				const double AnkleCm = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, FootBoneIndex[Side]).GetLocation().Z;
				TableRun.StepSide = Side;
				TableRun.bStepPlaced = true;
				TableRun.StepStartS = ElapsedS;
				TableRun.StepAlong = Along;
				TableRun.StepFrom = FootAt[Side];
				TableRun.StepTo = FVector(FootAt[Side].X, FootAt[Side].Y, GetUpFloorZ() + AnkleCm) + Along * Limits.TableStepCm;
				TableRun.StepTarget = TableRun.StepFrom;
				Animation->ClearLimbSettings(FootBoneIndex[Side]);
				Animation->SetLimbTarget(FootBoneIndex[Side], TableRun.StepTarget, 1.0, Limits.TableStepBlendS);
				++GetUpView.TableSteps;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: steps its %s foot %.0f cm under the body at %.3f s, the push %.2f on"), Side == 0 ? TEXT("left") : TEXT("right"),
					FVector::Dist2D(TableRun.StepFrom, TableRun.StepTo), ElapsedS, ClipHold.CrossShare);
			}
		}
	}
	if (!TableRun.bStepPlaced || (TableRun.StepSide != 0 && TableRun.StepSide != 1))
	{
		return;
	}
	// Over table_step_s from where the foot stood to where it is set down, lifted table_step_lift_cm at the middle; its sole turned flat
	// along the trunk's way (the end's aim, as a palm's).
	const int32 Side = TableRun.StepSide;
	const double Share = Limits.TableStepS > 0.0 ? FMath::Clamp((ElapsedS - TableRun.StepStartS) / Limits.TableStepS, 0.0, 1.0) : 1.0;
	const double Eased = FMath::SmoothStep(0.0, 1.0, Share);
	TableRun.StepTarget = FMath::Lerp(TableRun.StepFrom, TableRun.StepTo, Eased) + FVector(0.0, 0.0, Limits.TableStepLiftCm * FMath::Sin(PI * Share));
	Animation->MoveLimbTarget(FootBoneIndex[Side], TableRun.StepTarget, nullptr, nullptr, 0.0, 0.0);
	if (!FootAxesSet[Side])
	{
		// The foot's own ways in the reference pose, where it stands flat: along it toward the ball of the foot, and its sole down.
		FootAxesSet[Side] = true;
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Ball = Skeleton.FindBoneIndex(FName(Side == 0 ? TEXT("ball_l") : TEXT("ball_r")));
		const FTransform FootRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, FootBoneIndex[Side]);
		FVector Toward = Ball != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Ball).GetLocation() - FootRef.GetLocation() : FVector::YAxisVector;
		Toward.Z = 0.0;
		FootAlongLocal[Side] = FootRef.GetRotation().UnrotateVector(Toward.GetSafeNormal());
		FootDownLocal[Side] = FootRef.GetRotation().UnrotateVector(FVector(0.0, 0.0, -1.0));
		FSandboxPoseRig::ReadJointLimits(Mesh, Mesh->GetBoneName(FootBoneIndex[Side]), FootLimits[Side]);
	}
	if (!FootAlongLocal[Side].IsNearlyZero())
	{
		Animation->SetLimbEndAim(FootBoneIndex[Side], TableRun.StepAlong, FVector(0.0, 0.0, -1.0), FootAlongLocal[Side], FootDownLocal[Side], FootLimits[Side], 1.0, 0.0, 0.0);
	}
}

void USandboxBodyController::ReleaseTableStep()
{
	USandboxAnimInstance* Animation = AnimInstance();
	const int32 Side = TableRun.StepSide;
	if (!TableRun.bStepPlaced || (Side != 0 && Side != 1) || !Animation)
	{
		return;
	}
	TableRun.bStepPlaced = false;
	// From its last target, over the release's time; balance places that foot itself once the body stands (a later placement takes over).
	if (Placement[Side].Mode == EPlacement::None)
	{
		Animation->SetLimbTarget(FootBoneIndex[Side], TableRun.StepTarget, 0.0, Tuning.GetUp.TableReleaseS);
		TableRun.bStepReleasing = true;
	}
	else
	{
		TableRun.StepSide = INDEX_NONE;
	}
}

bool USandboxBodyController::ReadMotionSpec(FString& OutError)
{
	if (!bMotionSpecTried)
	{
		bMotionSpecTried = true;
		const FString File = FPaths::IsRelative(Tuning.Motion.Library) ? FPaths::Combine(FPaths::ProjectDir(), Tuning.Motion.Library) : Tuning.Motion.Library;
		bMotionSpecRead = FSandboxMotionSpec::Read(File, MotionSpec, MotionLibraryError);
		if (!bMotionSpecRead)
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: %s"), *MotionLibraryError);
		}
	}
	if (!bMotionSpecRead)
	{
		OutError = MotionLibraryError;
	}
	return bMotionSpecRead;
}

FSandboxMatchSettings USandboxBodyController::MatchSettings() const
{
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	// FR-63 (getup.over_surface): a body over a surface is matched by its feet and knees alone: its hands and elbows lie on the surface
	// and its pelvis and trunk over it, where no clip has them; the clip is laid so that its feet are this body's.
	const bool bAll = !bChoosingOverSurface;
	const double ByGroup[FSandboxMotionSpec::GroupCount] = { bAll ? Limits.MatchPelvis : 0.0, bAll ? Limits.MatchTrunk : 0.0, bAll ? Limits.MatchHands : 0.0,
		bAll ? Limits.MatchElbows : 0.0, Limits.MatchFeet, Limits.MatchKnees };
	FSandboxMatchSettings Settings;
	for (const int32 Group : MotionSpec.FeatureGroups)
	{
		Settings.Weights.Add(ByGroup[Group]);
	}
	Settings.UpCmPerDeg = Limits.MatchUpCmPerDeg;
	return Settings;
}

bool USandboxBodyController::BuildMotionLibrary(FString& OutError)
{
	SANDBOX_SCOPE(BuildMotionLibrary);
	if (MotionLibrary.IsBuilt())
	{
		return true;
	}
	if (bMotionLibraryFailed)
	{
		OutError = MotionLibraryError;
		return false;
	}
	if (!ReadMotionSpec(OutError))
	{
		bMotionLibraryFailed = true;
		return false;
	}
	FSandboxMotionLibrary::FBuildSettings Settings;
	Settings.Pelvis = Tuning.Rig.Pelvis;
	Settings.Chest = Tuning.Rig.Chest;
	Settings.ContactCm = Tuning.Motion.ContactCm;
	Settings.ContactMps = Tuning.Motion.ContactMps;
	Settings.WindowS = Tuning.GetUp.MatchWindowS;
	Settings.Match = MatchSettings();
	if (!MotionLibrary.Build(MotionSpec, Mesh, Settings, [this](const FString& Key, FString& OutKey, FString& OutReadError) { return FindOrReadClip(Key, OutKey, OutReadError); }, MotionLibraryError))
	{
		bMotionLibraryFailed = true;
		MotionLibraryError = FString::Printf(TEXT("the motion library cannot be built: %s"), *MotionLibraryError);
		OutError = MotionLibraryError;
		return false;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the motion library holds %d motions from %d clips, %d of them for the matcher; mirror images within %.2f cm"),
		MotionLibrary.GetVariants().Num(), MotionSpec.Clips.Num(),
		MotionLibrary.GetVariants().FilterByPredicate([](const FSandboxMotionVariant& Variant) { return Variant.bMatch; }).Num(), MotionLibrary.MirrorErrorMaxCm());
	return true;
}

void USandboxBodyController::MatchBody(FSandboxMatchBody& OutBody) const
{
	OutBody = FSandboxMatchBody();
	for (const FName Bone : MotionSpec.FeatureBones)
	{
		const FSandboxSensedBody* Instance = SenseBody(Bone);
		OutBody.Places.Add(Instance && Instance->IsValidBodyInstance() ? Instance->GetUnrealWorldTransform().GetLocation() : FVector::ZeroVector);
	}
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	if (Pelvis && Pelvis->IsValidBodyInstance())
	{
		OutBody.PelvisUp = Pelvis->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector);
	}
	if (Chest && Chest->IsValidBodyInstance())
	{
		OutBody.ChestUp = Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector);
	}
	OutBody.SupportZ = bChoosingFloorSet ? ChoosingFloorZ : LastSupportHeightCm;
}

bool USandboxBodyController::SurfaceUnderPelvis(double& OutZ) const
{
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	if (!Pelvis || !Pelvis->IsValidBodyInstance() || !GetWorld())
	{
		return false;
	}
	// Read only, as SenseFall's sweeps: the static world and things that move or simulate (a table's top, furniture with mass), the
	// character itself left out. A ball of a few cm, so that a gap between two boards is not taken for the floor under them.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxGetUpSurface), false, GetOwner());
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FVector From = Pelvis->GetCOMPosition();
	// Fixed design constants (decision 261): looked for well below any floor a body lies on, by a small sphere that finds a thin edge.
	constexpr double LookDownCm = 250.0;
	constexpr double ProbeRadiusCm = 3.0;
	FHitResult Hit;
	if (!GetWorld()->SweepSingleByObjectType(Hit, From, From - FVector(0.0, 0.0, LookDownCm), FQuat::Identity, Objects, FCollisionShape::MakeSphere(ProbeRadiusCm), Query))
	{
		return false;
	}
	OutZ = Hit.ImpactPoint.Z;
	return true;
}

double USandboxBodyController::FitAtCm(double TimeS) const
{
	const TArray<FSandboxMotionVariant>& Variants = MotionLibrary.GetVariants();
	if (!Variants.IsValidIndex(GetUpRun.Variant))
	{
		return 0.0;
	}
	const FSandboxMotionVariant& Variant = Variants[GetUpRun.Variant];
	if (Variant.FitCm.Num() == 0 || Variant.KeyS <= 0.0)
	{
		return 0.0;
	}
	const double Key = FMath::Clamp(TimeS / Variant.KeyS, 0.0, static_cast<double>(Variant.FitCm.Num() - 1));
	const int32 Before = FMath::FloorToInt32(Key);
	const int32 After = FMath::Min(Before + 1, Variant.FitCm.Num() - 1);
	return FMath::Lerp(Variant.FitCm[Before], Variant.FitCm[After], Key - Before);
}

void USandboxBodyController::FreeVerticals(TArray<double>& OutShares) const
{
	OutShares.Init(1.0, Carry.Num());
	const TArray<FSandboxMotionVariant>& Variants = MotionLibrary.GetVariants();
	if (!Variants.IsValidIndex(GetUpRun.Variant))
	{
		return;
	}
	const FSandboxMotionVariant& Variant = Variants[GetUpRun.Variant];
	if (Variant.Touches.Num() == 0 || Variant.KeyS <= 0.0)
	{
		return;
	}
	const int32 Key = FMath::Clamp(FMath::RoundToInt32(ClipHold.TimeS / Variant.KeyS), 0, Variant.Touches.Num() - 1);
	for (int32 Feature = 0; Feature < MotionSpec.FeatureBones.Num(); ++Feature)
	{
		if ((Variant.Touches[Key] & (1u << Feature)) == 0)
		{
			continue;
		}
		const int32 Index = Carry.IndexOf(MotionSpec.FeatureBones[Feature]);
		const FSandboxSensedBody* Body = SenseBody(MotionSpec.FeatureBones[Feature]);
		if (Index != INDEX_NONE && Body && TouchedWorld.IsValidIndex(Body->InstanceBodyIndex) && TouchedWorld[Body->InstanceBodyIndex])
		{
			OutShares[Index] = 0.0;
		}
	}
}

bool USandboxBodyController::ChooseByMatch(FString& OutKey, double& OutTimeS, FTransform& OutFrame, FSandboxGetUpStart& InOutStart, FString& OutError)
{
	SANDBOX_SCOPE(ChooseByMatch);
	if (!BuildMotionLibrary(OutError))
	{
		return false;
	}
	const TArray<FSandboxMotionVariant>& Variants = MotionLibrary.GetVariants();
	FSandboxMatchBody Body;
	MatchBody(Body);
	FSandboxMatchSettings Settings = MatchSettings();
	// The same clip from the same place fails the same way: the variant just given up costs more, and so does its mirror image (on the
	// stand a body by the table went from the clip from the front to its mirror and back four times, losing the pelvis each time).
	const int32 GivenUp = GivenUpClip.IsEmpty() ? INDEX_NONE : MotionLibrary.FindVariant(GivenUpClip);
	if (GivenUp != INDEX_NONE)
	{
		Settings.PenalizedVariants.Add(GivenUp);
		if (MotionLibrary.CounterpartOf(GivenUp) != INDEX_NONE)
		{
			Settings.PenalizedVariants.Add(MotionLibrary.CounterpartOf(GivenUp));
		}
	}
	Settings.PenaltyCm = Tuning.GetUp.MatchGivenUpCm;
	Settings.LateCmPerS = bChoosingOverSurface ? 0.0 : Tuning.GetUp.MatchLateCmPerS;
	const TArray<int32> PenalizedBefore = Settings.PenalizedVariants;
	TArray<FSandboxMatchSample> Samples;
	// FR-63 (getup.over_surface): a body over a surface is matched against the part of every clip between getup.over_from_s and over_to_s (table_from_s and table_to_s after the palms on a tabletop).
	constexpr double WholeClipS = 1000.0;
	MotionLibrary.Samples(StartSpace.GetRotation(), bChoosingOverSurface ? WholeClipS : Tuning.GetUp.MatchWindowS, Samples);
	if (bChoosingOverSurface)
	{
		// (Decision 202, getup.table_legs: after the push from a tabletop, a later part of the clip, its legs nearly straight: from the
		// over-surface part's own start the body, already up on its arms, sank into the clip's crouch and rose again.)
		const double FromS = bChoosingTableLegs ? Tuning.GetUp.TableFromS : Tuning.GetUp.OverFromS;
		const double ToS = bChoosingTableLegs ? Tuning.GetUp.TableToS : Tuning.GetUp.OverToS;
		Samples.RemoveAll([FromS, ToS](const FSandboxMatchSample& Sample) { return Sample.TimeS < FromS - KINDA_SMALL_NUMBER || Sample.TimeS > ToS + KINDA_SMALL_NUMBER; });
		// (No clip that long: matched as any body, rather than no get-up at all; the independent reading.)
		if (Samples.Num() == 0)
		{
			bChoosingOverSurface = false;
			bChoosingFloorSet = Tuning.GetUp.FitSurface > 0.5 && SurfaceUnderPelvis(ChoosingFloorZ);
			MatchBody(Body);
			Settings = MatchSettings();
			Settings.PenalizedVariants.Append(PenalizedBefore);
			Settings.PenaltyCm = Tuning.GetUp.MatchGivenUpCm;
			Settings.LateCmPerS = Tuning.GetUp.MatchLateCmPerS;
			MotionLibrary.Samples(StartSpace.GetRotation(), Tuning.GetUp.MatchWindowS, Samples);
		}
	}
	// Decision 491 (getup.turn_prop_from_s): a body a turn has left propped on its hand rises from the prop, not from a clip's first frame.
	if (!bChoosingOverSurface && GetUpRun.bTurnPropped && Tuning.GetUp.TurnPropFromS > 0.0)
	{
		const double FromS = Tuning.GetUp.TurnPropFromS;
		TArray<FSandboxMatchSample> Later = Samples;
		Later.RemoveAll([FromS](const FSandboxMatchSample& Sample) { return Sample.TimeS < FromS - KINDA_SMALL_NUMBER; });
		// (No clip that long within the window: every key, rather than no get-up at all.)
		if (Later.Num() > 0)
		{
			Samples = MoveTemp(Later);
		}
	}
	TArray<FSandboxMatch> Best;
	FSandboxMotionMatcher::BestByVariant(Body, Samples, Variants.Num(), Settings, Best);
	TArray<bool> Allowed;
	TArray<bool> GetUps;
	TArray<bool> Rolls;
	// With the roll (getup.roll, decision 50) a body gets up by the clips from the back and the front only: one on its side rolls first.
	const bool bNoSides = Tuning.GetUp.Roll > 0.5;
	for (const FSandboxMotionVariant& Variant : Variants)
	{
		// (Decision 387: a body that a turn has brought over, its front down, rises by a clip from the front, flat or propped on a hand.)
		Allowed.Add(Variant.bMatch && !(bNoSides && (Variant.Lies == TEXT("left") || Variant.Lies == TEXT("right"))) &&
			(!GetUpRun.bTurnedOver || Variant.Lies == TEXT("front")));
		GetUps.Add(Variant.Kind == TEXT("getup"));
		Rolls.Add(Variant.Kind == TEXT("roll"));
	}
	FSandboxMatch Chosen;
	FSandboxMatch Next;
	FSandboxMotionMatcher::Choose(Best, Allowed, Chosen, Next);
	if (!Chosen.bValid)
	{
		OutError = TEXT("the motion library has no get-up the matcher may choose ('match' in motion.library)");
		return false;
	}
	OutKey = Variants[Chosen.Variant].Key;
	OutTimeS = Chosen.TimeS;
	OutFrame = FSandboxMotionMatcher::Frame(Chosen, StartSpace.GetRotation(), Body.SupportZ);
	InOutStart.bMatched = true;
	InOutStart.CostCm = Chosen.CostCm;
	InOutStart.PlacesCm = Chosen.PlacesCm;
	InOutStart.UpDeg = Chosen.UpDeg;
	InOutStart.YawDeg = FMath::RadiansToDegrees(Chosen.YawRad);
	if (Next.bValid)
	{
		InOutStart.Next = Variants[Next.Variant].Name;
		InOutStart.NextCostCm = Next.CostCm;
	}
	FSandboxMatch Any;
	FSandboxMatch Unused;
	FSandboxMotionMatcher::Choose(Best, GetUps, Any, Unused);
	if (Any.bValid)
	{
		InOutStart.BestAny = Variants[Any.Variant].Name;
		InOutStart.BestAnyCostCm = Any.CostCm;
	}
	FSandboxMatch Roll;
	FSandboxMotionMatcher::Choose(Best, Rolls, Roll, Unused);
	if (Roll.bValid)
	{
		InOutStart.BestRoll = Variants[Roll.Variant].Name;
		InOutStart.BestRollCostCm = Roll.CostCm;
	}
	return true;
}

void USandboxBodyController::MeasureStart(const FSandboxClipPose& Clip, double TimeS, const FTransform& Frame, FSandboxGetUpStart& InOutStart)
{
	// Read only: the bodies' transforms, the mesh's pose, the clip.
	const FSandboxSensedBody* PelvisBody = SenseBody(Tuning.Rig.Pelvis);
	FTransform InClip;
	if (PelvisBody && PelvisBody->IsValidBodyInstance() && Clip.ReachedBodyAt(Tuning.Rig.Pelvis, TimeS, InClip))
	{
		InOutStart.PelvisOffCm = FVector::Dist((InClip * Frame).GetLocation(), PelvisBody->GetUnrealWorldTransform().GetLocation());
	}
	FString Ignored;
	if (ReadMotionSpec(Ignored))
	{
		FSandboxMatchBody Body;
		MatchBody(Body);
		const FSandboxMatchSettings Settings = MatchSettings();
		double Total = 0.0;
		double Squared = 0.0;
		bool bAll = true;
		for (int32 Index = 0; Index < MotionSpec.FeatureBones.Num(); ++Index)
		{
			if (!Clip.ReachedBodyAt(MotionSpec.FeatureBones[Index], TimeS, InClip))
			{
				bAll = false;
				break;
			}
			Total += Settings.Weights[Index];
			Squared += Settings.Weights[Index] * FVector::DistSquared((InClip * Frame).GetLocation(), Body.Places[Index]);
		}
		InOutStart.OffCm = bAll && Total > 0.0 ? FMath::Sqrt(Squared / Total) : -1.0;
	}
	// The pose: each joint's bone as the body has it now against the clip's, both relative to the bone's parent.
	TArray<FSandboxPoseBone> Bones;
	Clip.Evaluate(TimeS, Bones);
	const TArray<FTransform>& Space = Mesh->GetComponentSpaceTransforms();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	double SumDeg = 0.0;
	int32 Counted = 0;
	for (const FSandboxPoseBone& Bone : Bones)
	{
		if (!Space.IsValidIndex(Bone.MeshBoneIndex))
		{
			continue;
		}
		const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
		const FQuat ParentRotation = Space.IsValidIndex(Parent) ? Space[Parent].GetRotation() : FQuat::Identity;
		const FQuat Own = (ParentRotation.Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
		SumDeg += FMath::RadiansToDegrees(Own.AngularDistance(Bone.Rotation));
		++Counted;
	}
	InOutStart.PoseDeg = Counted > 0 ? SumDeg / Counted : -1.0;
}

void USandboxBodyController::MeasureGetUpShape(const FTransform& PelvisNow, double Ease, double DeltaTime)
{
	// The plank, measured (read only): the feet carry the body while its centre of mass is outside them (the world holds it up); and
	// the body's shape as the pelvis comes up through 70 cm. The body rose like a plank over feet left behind it (the owner's look of
	// 26 November).
	if (Ease >= 1.0 && IsPlank(Sense.Balance, WeightN))
	{
		GetUpView.PlankS += DeltaTime;
		GetUpView.PlankMaxCm = FMath::Max(GetUpView.PlankMaxCm, -Sense.Balance.CenterOfMassMarginCm);
	}
	if (GetUpView.RiseFeetCm < 0.0 && PelvisNow.GetLocation().Z - GetUpFloorZ() >= 70.0)
	{
		const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
		const FSandboxSensedBody* Feet[2] = { SenseBody(Tuning.Rig.FootLeft), SenseBody(Tuning.Rig.FootRight) };
		if (Chest && Chest->IsValidBodyInstance() && Feet[0] && Feet[0]->IsValidBodyInstance() && Feet[1] && Feet[1]->IsValidBodyInstance())
		{
			const FVector Trunk = Chest->GetUnrealWorldTransform().GetLocation() - PelvisNow.GetLocation();
			GetUpView.RiseTrunkDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Size2D(), Trunk.Z));
			GetUpView.RiseFeetCm = FMath::Max(FVector::Dist2D(Feet[0]->GetUnrealWorldTransform().GetLocation(), PelvisNow.GetLocation()),
				FVector::Dist2D(Feet[1]->GetUnrealWorldTransform().GetLocation(), PelvisNow.GetLocation()));
		}
	}
}

double USandboxBodyController::GetUpRestS() const
{
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	if (Limits.RestPerNsS <= 0.0)
	{
		return Limits.RestS;
	}
	// N7: a slip is got up from soon, a knockdown later.
	const double Rest = Limits.RestS + Limits.RestPerNsS * FellByNs;
	return Limits.RestMaxS > 0.0 ? FMath::Max(Limits.RestS, FMath::Min(Rest, Limits.RestMaxS)) : Rest;
}

const TCHAR* GiveUpName(ESandboxGiveUp Kind)
{
	switch (Kind)
	{
	case ESandboxGiveUp::PosedFromOutside: return TEXT("posed_from_outside");
	case ESandboxGiveUp::HeldUp: return TEXT("held_up");
	case ESandboxGiveUp::NoClip: return TEXT("no_clip");
	case ESandboxGiveUp::Hit: return TEXT("hit");
	case ESandboxGiveUp::Lost: return TEXT("lost");
	case ESandboxGiveUp::HeldDown: return TEXT("held_down");
	case ESandboxGiveUp::Waited: return TEXT("waited");
	case ESandboxGiveUp::Dragged: return TEXT("dragged");
	case ESandboxGiveUp::NotLed: return TEXT("not_led");
	case ESandboxGiveUp::Afraid: return TEXT("afraid");
	case ESandboxGiveUp::Protect: return TEXT("protect");
	case ESandboxGiveUp::Offered: return TEXT("offered");
	default: return TEXT("other");
	}
}

bool USandboxBodyController::CanBeginGetUp(FString& OutWhy) const
{
	// Decision 18 (getup.drag): not while dragged, nor until the body has been still of it for getup.drag_free_s.
	if (Tuning.GetUp.Drag > 0.5 && DraggedLastS >= 0.0 && ElapsedS - DraggedLastS < Tuning.GetUp.DragFreeS)
	{
		OutWhy = FString::Printf(TEXT("it is dragged (%.2f s ago)"), ElapsedS - DraggedLastS);
		return false;
	}
	// L3, C44 (behaviour.knockdown_face): not while it holds its face after a knockdown. Never with the switch at 0.
	if (bKnockFaceOn)
	{
		OutWhy = FString::Printf(TEXT("it holds its face (%.2f s more)"), KnockFaceUntilS - ElapsedS);
		return false;
	}
	// Decision 517 (life.hurt_trunk_lying): not while a hand lies on a struck belly or chest, nor while one is about to go to it.
	if (bHurtTrunkLying && (HurtTrunkPalmSide >= 0 || (!bHurtTrunkTried && ElapsedS - HurtTrunkAtS <= Tuning.Life.HurtTrunkWithinS)))
	{
		OutWhy = TEXT("it holds where it was hit");
		return false;
	}
	// R10, step 6 in part (behaviour.protect): not while it covers the struck place after a hit.
	if (Tuning.Behaviour.Protect > 0.5 && ElapsedS < ProtectUntilS)
	{
		OutWhy = FString::Printf(TEXT("it covers where it was hit (%.2f s more)"), ProtectUntilS - ElapsedS);
		return false;
	}
	// R10's gate (behaviour.protect_held_leg): nor while a leg struck waits to be covered (begun in the wait, the attempt was given up for
	// the cover a moment later: the second reading). Never with the switch at 0.
	if (bLegCoverPending)
	{
		OutWhy = TEXT("a leg struck waits to be covered");
		return false;
	}
	// R10, step 8's rest (give_hand): not while it offers a hand that has not been taken (it waits for the hand; taken, it rises on it).
	if (Offer.bActive && !Offer.bTaken)
	{
		OutWhy = TEXT("it offers a hand");
		return false;
	}
	// R10: nor while the protective pose's muscles are still let go (begun then, the get-up's muscles would be blended toward them for
	// protect_blend_s; the independent reading's find). 0 whenever every behaviour's switch is 0.
	if (ProtectShare > 0.0)
	{
		OutWhy = FString::Printf(TEXT("its cover is being let go (%.2f)"), ProtectShare);
		return false;
	}
	// R10, step 5 (behaviour.stay_down; decision 41): not while it is afraid and the player stands near, nor for getup.rest_s after that.
	if (Tuning.Behaviour.StayDown > 0.5)
	{
		if (bStayDownWanted)
		{
			OutWhy = FString::Printf(TEXT("it is afraid (%.2f) and the player is %.0f cm away"), BehaviourView.Fear, BehaviourView.ViewerLastCm);
			return false;
		}
		if (StayDownReleasedS >= 0.0 && ElapsedS - StayDownReleasedS < Tuning.GetUp.RestS && !bGetUpCommanded)
		{
			OutWhy = FString::Printf(TEXT("the player went away or its fear went down %.2f s ago"), ElapsedS - StayDownReleasedS);
			return false;
		}
	}
	return true;
}

namespace
{
	/** The trunk's three bodies are one surface to a palm laid on it: a hand on the belly lies on the pelvis's and the chest's shapes as well. */
	bool IsTrunkBone(FName Bone)
	{
		static const FName Trunk[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
		return Bone == Trunk[0] || Bone == Trunk[1] || Bone == Trunk[2];
	}
}

void USandboxBodyController::StartCover(ECoverPlace Place, double HitNs, FName Bone, double UnjudgedNs)
{
	static const TCHAR* const PlaceNames[] = { TEXT("head"), TEXT("trunk"), TEXT("groin"), TEXT("leg") };
	FSandboxBehaviourView::FCover& Cover = BehaviourView.Covers.AddDefaulted_GetRef();
	Cover.Place = PlaceNames[static_cast<int32>(Place)];
	Cover.HitS = ElapsedS;
	Cover.HitNs = HitNs;
	CoverPlace = Place;
	CoverBone = Bone;
	ProtectUntilS = ElapsedS + Tuning.Behaviour.ProtectHoldS;
	// behaviour.protect_held_leg: the leg holds there are as a leg's cover begins, whichever way it began (the third reading); only one
	// taken since lets the cover go. Read only otherwise.
	if (Place == ECoverPlace::Leg)
	{
		LegHoldsAtCover = LegHoldsNow();
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: hit of %.1f N*s on the %s (%s) at %.2f s while %s: it covers it until %.2f s"),
		HitNs, *Cover.Place, *Bone.ToString(), ElapsedS, FSandboxBodyTuning::StateName(States.Now), ProtectUntilS);
	// L3, C43 (behaviour.cover_palms): the struck place, for the palms to be laid on over the cover's pose: where the blow met the
	// struck body if it was this frame's (an impulse given at the body's middle has none: then the trunk's front, or a leg's), kept on
	// that body. Nothing with the switch at 0.
	bCoverPalmsWanted = false;
	// (Palms that lie on an earlier cover's place are let go: the new place is taken when the hands are free.)
	for (int32 Side = 0; Side < 2 && bCoverPalmsOn; ++Side)
	{
		if (bCoverPalm[Side])
		{
			ReleasePalm(Side);
			bCoverPalm[Side] = false;
		}
	}
	bCoverPalmsOn = false;
	if (Tuning.Behaviour.CoverPalms > 0.5 && Tuning.Behaviour.PalmHold > 0.5 && Place == ECoverPlace::Head && Tuning.Behaviour.CoverHeadPalms > 0.5)
	{
		// Decision 139: both palms together on the back of the head, the elbows before the face. The back of the head is the head's
		// surface seen from behind the trunk's own front; not when it faces the floor (the hands would go under the head).
		const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
		FVector Up;
		FVector Front;
		FVector On;
		FVector Out;
		if (Head && Head->IsValidBodyInstance() && TrunkOwnWays(Up, Front) && FindSurface(*Head->Engine, Head->GetCOMPosition(), -Front, On, Out) &&
			Out.Z > -Tuning.Behaviour.CoverHeadFloorShare)
		{
			const FTransform HeadNow = Head->GetUnrealWorldTransform();
			CoverPalmBone = Tuning.Rig.Head;
			CoverPalmPointLocal = HeadNow.InverseTransformPositionNoScale(On);
			CoverPalmOutLocal = HeadNow.InverseTransformVectorNoScale(Out);
			bCoverPalmsWanted = true;
		}
	}
	else if (Tuning.Behaviour.CoverPalms > 0.5 && Tuning.Behaviour.PalmHold > 0.5 && Place != ECoverPlace::Head)
	{
		const FSandboxSensedBody* Struck = SenseBody(Bone);
		FVector Up;
		FVector Front;
		if (Struck && Struck->IsValidBodyInstance() && TrunkOwnWays(Up, Front))
		{
			const FVector Middle = Struck->GetCOMPosition();
			// (Only a point taken in this tick is this blow's: a leg's cover begins protect_leg_wait_s after its blow, the curl after
			// the body has come to lie.)
			// (0.02 s: the hits of a physics step are felt in the next tick, 1/90 s later.)
			const FVector Near = FrameBone == Bone && ElapsedS - FramePointS < 0.02 ? FramePointCm : Middle;
			FVector Way = FVector::DistSquared(Near, Middle) >= 4.0 ? Near - Middle : Front;
			// behaviour.cover_leg_across: a limb's place without the blow's point is on its side toward the trunk's front across its
			// length (its length the way from its joint to its middle), not at its end (a thigh drawn up points along that front).
			if (Tuning.Behaviour.CoverLegAcross > 0.5 && !IsTrunkBone(Bone) && FVector::DistSquared(Near, Middle) < 4.0)
			{
				const FVector Length = (Middle - Struck->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
				const FVector Across = (Front - Length * (Front | Length)).GetSafeNormal();
				const FVector UpAcross = (Up - Length * (Up | Length)).GetSafeNormal();
				Way = !Across.IsNearlyZero() ? Across : !UpAcross.IsNearlyZero() ? UpAcross : Way;
			}
			FName OnBone = Bone;
			FVector On;
			FVector Out;
			const bool bFound = IsTrunkBone(Bone) ? FindTrunkSurface(Near, Way, OnBone, On, Out) : FindSurface(*Struck->Engine, Near, Way, On, Out);
			const FSandboxSensedBody* OnBody = bFound ? SenseBody(OnBone) : nullptr;
			// Not a place on the trunk's back: the palms would be aimed at it through the trunk (the reach is a distance only).
			if (OnBody && OnBody->IsValidBodyInstance() && (!IsTrunkBone(OnBone) || FVector::DotProduct(Out, Front) > -0.2))
			{
				const FTransform OnNow = OnBody->GetUnrealWorldTransform();
				CoverPalmBone = OnBone;
				CoverPalmPointLocal = OnNow.InverseTransformPositionNoScale(On);
				CoverPalmOutLocal = OnNow.InverseTransformVectorNoScale(Out);
				bCoverPalmsWanted = true;
			}
		}
	}
	// A get_up in force is interrupted: it protects, then goes on, at most behaviour.command_tries times (an attempt given up for it is
	// counted in GiveUpGetUp).
	if (States.Now != ESandboxBodyState::GetUp)
	{
		InterruptCommand(TEXT("hit"));
	}
	if (States.Now == ESandboxBodyState::GetUp)
	{
		Cover.bGaveUp = true;
		// getup.strict_release (a): the hit takes the world's pull before the attempt is given up, as it would while led (decision 20).
		// Without it the attempt ended inside FeelFrame before the get-up's flinch judged the hit, and the pull faded from its full share
		// over carry_release_s (the audit's reader, 28 November 2026).
		// (Not in a roll: nothing of the world pulls on a body that rolls, UpdateRoll.)
		if (Tuning.GetUp.StrictRelease > 0.5 && IsLed() && !GetUpRun.bRolling && Tuning.GetUp.CarryYieldNs > 0.0 && UnjudgedNs > 0.0)
		{
			TakeCarryByHit(UnjudgedNs, TEXT("as it gives the attempt up to cover itself"), Bone);
		}
		GiveUpGetUp(ESandboxGiveUp::Protect, FString::Printf(TEXT("hit on the %s with %.1f N*s"), *Cover.Place, HitNs));
		bProtectGivenUp = true;
	}
}

void USandboxBodyController::UpdateHeldLegCover()
{
	SANDBOX_SCOPE(UpdateHeldLegCover);
	// R10's gate (behaviour.protect_held_leg; C35): two hands that came for the ankles pressed 40.6 N*s into the feet 0.11 s before their
	// grips closed, and the leg was covered for it (the arms then held every limb, and a struggle never reached the legs). A leg struck
	// waits protect_leg_wait_s: a hand that takes hold of a leg meanwhile made no blow. A leg's cover is let go when a hand takes hold of
	// a leg: the arms cannot cover a leg a hand holds.
	// Only a hold taken since answers, by its hand and its bone: a hand that held an ankle before the other leg was kicked is no sign the
	// kick was a hand (the second reading), and a hand that lets one ankle go and takes the other leg is (the third).
	const bool bProtectOn = Tuning.Behaviour.Protect > 0.5;
	const bool bOn = bProtectOn && Tuning.Behaviour.ProtectHeldLeg > 0.5;
	if (bLegCoverPending)
	{
		if (!bProtectOn)
		{
			// The cover switched off during the wait: nothing is covered, as with it off (the third reading).
			bLegCoverPending = false;
		}
		else if (bOn && HasNewLegHold(LegHoldsAtHit))
		{
			bLegCoverPending = false;
			++BehaviourView.LegCoversWithheld;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a leg struck at %.2f s (%.1f N*s) is taken hold of by %.2f s: not covered"),
				LegCoverHitS, LegCoverHitNs, ElapsedS);
		}
		// Due, or this rule switched off during the wait (then it is covered at once, as with it off).
		else if (ElapsedS >= LegCoverDueS - KINDA_SMALL_NUMBER || !bOn)
		{
			bLegCoverPending = false;
			// A cover begun since the leg was struck (the same blow on another place, or another blow) keeps the arms (the second reading:
			// a head covered meanwhile lost its arms to the leg, and one blow interrupted a command twice). Down or rising was judged at the
			// hit (FeelFrame); now only an upright body is not covered (a get-up given up meanwhile for another reason still is).
			const bool bCoveredSince = BehaviourView.Covers.Num() > 0 && BehaviourView.Covers.Last().HitS > LegCoverHitS;
			if (!bCoveredSince && !IsUpright())
			{
				StartCover(ECoverPlace::Leg, LegCoverHitNs, LegCoverBone);
				// Its times are measured from the hit, the wait included (C34).
				BehaviourView.Covers.Last().HitS = LegCoverHitS;
			}
		}
	}
	if (bOn && CoverPlace == ECoverPlace::Leg && ElapsedS < ProtectUntilS && BehaviourView.Covers.Num() > 0 &&
		BehaviourView.Covers.Last().LetGoForHoldS < 0.0 && HasNewLegHold(LegHoldsAtCover))
	{
		ProtectUntilS = ElapsedS;
		BehaviourView.Covers.Last().LetGoForHoldS = ElapsedS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: a hand takes hold of a covered leg at %.2f s: the cover is let go"), ElapsedS);
	}
}

TArray<FSandboxBodyHold> USandboxBodyController::LegHoldsNow() const
{
	TArray<FSandboxBodyHold> Legs;
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		if (GroupOf(Hold.Bone) == ESandboxMuscleGroup::Legs)
		{
			Legs.Add(Hold);
		}
	}
	return Legs;
}

bool USandboxBodyController::HasNewLegHold(const TArray<FSandboxBodyHold>& Before) const
{
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		if (GroupOf(Hold.Bone) == ESandboxMuscleGroup::Legs &&
			!Before.ContainsByPredicate([&Hold](const FSandboxBodyHold& Other) { return Other.Holder == Hold.Holder && Other.Bone == Hold.Bone; }))
		{
			return true;
		}
	}
	return false;
}

FVector USandboxBodyController::TrunkForward() const
{
	// The trunk's own forward: across the line of the hips (left to right) and the line of the trunk (the belly's rule, IsIntoBelly).
	static const FName PelvisName(TEXT("pelvis"));
	static const FName NeckName(TEXT("neck_01"));
	static const FName ThighLeftName(TEXT("thigh_l"));
	static const FName ThighRightName(TEXT("thigh_r"));
	const FSandboxSensedBody* Pelvis = SenseBody(PelvisName);
	const FSandboxSensedBody* Neck = SenseBody(NeckName);
	const FSandboxSensedBody* ThighLeft = SenseBody(ThighLeftName);
	const FSandboxSensedBody* ThighRight = SenseBody(ThighRightName);
	if (!Pelvis || !Neck || !ThighLeft || !ThighRight || !Pelvis->IsValidBodyInstance() || !Neck->IsValidBodyInstance() ||
		!ThighLeft->IsValidBodyInstance() || !ThighRight->IsValidBodyInstance())
	{
		return FVector::ZeroVector;
	}
	const FVector Line = Neck->GetUnrealWorldTransform().GetLocation() - Pelvis->GetUnrealWorldTransform().GetLocation();
	const FVector Hips = ThighRight->GetUnrealWorldTransform().GetLocation() - ThighLeft->GetUnrealWorldTransform().GetLocation();
	return FVector::CrossProduct(Hips, Line).GetSafeNormal();
}

bool USandboxBodyController::IsFromFront(const FVector& HitNs) const
{
	const FVector Forward = TrunkForward();
	return !Forward.IsZero() && FVector::DotProduct(HitNs.GetSafeNormal(), Forward) < -0.5;
}

void USandboxBodyController::MeasureCover()
{
	// C34 (read only): the gap from the nearer of each side's forearm and hand to the place covered after a hit, while the cover is held
	// (the place's points below); a limb is taken as a ball 4 cm in radius.
	if (BehaviourView.Covers.Num() == 0 || ElapsedS > ProtectUntilS)
	{
		return;
	}
	static const FName Limbs[2][2] = { { FName(TEXT("lowerarm_l")), FName(TEXT("hand_l")) }, { FName(TEXT("lowerarm_r")), FName(TEXT("hand_r")) } };
	static const FName Thighs[2] = { FName(TEXT("thigh_l")), FName(TEXT("thigh_r")) };
	static const FName Calves[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
	const FSandboxSensedBody* HeadBody = SenseBody(Tuning.Rig.Head);
	const FSandboxSensedBody* ChestBody = SenseBody(Tuning.Rig.Chest);
	if (!HeadBody || !HeadBody->IsValidBodyInstance() || !ChestBody || !ChestBody->IsValidBodyInstance())
	{
		return;
	}
	// The place as points with a radius: the head's middle; the chest's; the groin, 8 cm forward of between the hip joints (the thighs' origins), 5 cm;
	// a leg, the nearer of the struck side's thigh and calf, 7 cm.
	TArray<FVector, TInlineAllocator<2>> Points;
	double PlaceRadiusCm = 7.0;
	if (CoverPlace == ECoverPlace::Head)
	{
		Points.Add(HeadBody->GetCOMPosition());
		PlaceRadiusCm = Tuning.Perception.HeadRadiusCm;
	}
	else if (CoverPlace == ECoverPlace::Trunk)
	{
		Points.Add(ChestBody->GetCOMPosition());
		PlaceRadiusCm = Tuning.Perception.TrunkRadiusCm;
	}
	else if (CoverPlace == ECoverPlace::Groin)
	{
		// The front of the groin: 8 cm forward of the point between the hip joints, which lies deep in the pelvis (measured there, a hand
		// on the groin read 14 to 16 cm off).
		Points.Add((Mesh->GetBoneLocation(Thighs[0]) + Mesh->GetBoneLocation(Thighs[1])) * 0.5 + TrunkForward() * 8.0);
		PlaceRadiusCm = 5.0;
	}
	else
	{
		const int32 Side = BoneTable.SideOf(CoverBone) == 1 ? 1 : 0;
		for (const FName& Segment : { Thighs[Side], Calves[Side] })
		{
			const FSandboxSensedBody* SegmentBody = SenseBody(Segment);
			if (SegmentBody && SegmentBody->IsValidBodyInstance())
			{
				Points.Add(SegmentBody->GetCOMPosition());
			}
		}
	}
	constexpr double LimbRadiusCm = 4.0;
	FSandboxBehaviourView::FCover& Cover = BehaviourView.Covers.Last();
	double Gaps[2] = { TNumericLimits<double>::Max(), TNumericLimits<double>::Max() };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (const FName& Limb : Limbs[Side])
		{
			const FSandboxSensedBody* LimbBody = SenseBody(Limb);
			if (LimbBody && LimbBody->IsValidBodyInstance())
			{
				for (const FVector& Point : Points)
				{
					Gaps[Side] = FMath::Min(Gaps[Side], FVector::Dist(LimbBody->GetCOMPosition(), Point) - PlaceRadiusCm - LimbRadiusCm);
				}
			}
		}
		Cover.GapCm[Side] = FMath::Min(Cover.GapCm[Side], Gaps[Side]);
	}
	if (Cover.OneWithinS < 0.0 && FMath::Min(Gaps[0], Gaps[1]) <= 10.0)
	{
		Cover.OneWithinS = ElapsedS - Cover.HitS;
	}
	if (Cover.BothWithinS < 0.0 && FMath::Max(Gaps[0], Gaps[1]) <= 15.0)
	{
		Cover.BothWithinS = ElapsedS - Cover.HitS;
	}
	// The head's fastest way down from 0.1 s after the hit (the hit's own throw left out) while covered: C16's limit at the floor.
	if (ElapsedS - Cover.HitS >= 0.1)
	{
		Cover.HeadDownMps = FMath::Max(Cover.HeadDownMps, -HeadBody->GetUnrealWorldVelocity().Z * 0.01);
	}
}

void USandboxBodyController::TellCommand(ESandboxCommand Command)
{
	FSandboxBehaviourView::FCommand& Record = BehaviourView.Commands.AddDefaulted_GetRef();
	Record.Name = Command == ESandboxCommand::GetUp ? TEXT("get_up") : Command == ESandboxCommand::GiveHand ? TEXT("give_hand") : TEXT("stop");
	Record.TellS = ElapsedS;
	const int32 Index = BehaviourView.Commands.Num() - 1;
	const auto Answer = [this, Index](const FString& Text)
	{
		BehaviourView.Commands[Index].Answer = Text;
		BehaviourView.Commands[Index].AnsweredS = ElapsedS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the command %s is %s"), ElapsedS, *BehaviourView.Commands[Index].Name, *Text);
	};
	// Audit 10 (life.command_look): a body on its feet looks at who told it, whatever its answer is. The look is the blow's.
	if (Tuning.Life.CommandLook > 0.5 && Tuning.Behaviour.LookAtBlow > 0.5 && IsUpright() && !IsPosedFromOutside() && LookBlowDueS < 0.0)
	{
		FVector ViewerCm;
		if (NearestViewer(Tuning.Behaviour.LookViewerCm, ViewerCm))
		{
			LookBlowPointCm = ViewerCm;
			bLookBlowAtViewer = true;
			bLookBlowLying = false;
			LookBlowDueS = ElapsedS + Tuning.Behaviour.LookDelayS;
			LookBlowUntilS = LookBlowDueS + Tuning.Life.CommandLookS;
			LookBlowNextDueS = -1.0;
			// Not counted among the looks at a blow.
			bLookBlowMade = true;
			++BehaviourView.CommandLooks;
		}
	}
	if (Tuning.Behaviour.Commands <= 0.5)
	{
		Answer(TEXT("refused: off"));
		return;
	}
	if (Command == ESandboxCommand::Stop)
	{
		if (Offer.bActive)
		{
			EndOffer(TEXT("stopped"));
		}
		if (bGetUpCommanded)
		{
			EndCommand(TEXT("stopped"));
		}
		Answer(TEXT("done"));
		return;
	}
	// give_hand (step 8's rest; decision 47): a body on the floor offers a hand (the owner's word of 29 November: from the floor at any
	// moment). Covering a struck place, it offers it once the cover is over; getting up with its pelvis under offer_turn_back_cm (or in its
	// roll), or falling, it offers it once it lies, a get-up turned back for it (TurnBackGetUp); refused standing, higher up, held by two
	// hands, pressed down or unable, as get_up is. (In a session in the headset X was refused four times in four: the body covered for 3 s
	// after a blow, then began to get up 0.5 s after it let the cover go.)
	if (Command == ESandboxCommand::GiveHand)
	{
		const bool bRising = States.Now == ESandboxBodyState::GetUp;
		// Early enough to be turned back: its roll, or the pelvis still low (a get-up already turned back for fear is lowering anyway).
		// (Decision 202: and its palms coming onto the tabletop, the body still lying over it.)
		const bool bTurnBack = bRising && (GetUpRun.bRolling || TableRun.bPalming || GetUpRun.bLowering || PelvisOverFloorCm() < Tuning.Behaviour.OfferTurnBackCm);
		// A leg struck a moment ago whose cover is still to begin (behaviour.protect_held_leg) is a cover running, waited out as well.
		const bool bCoveringNow = Tuning.Behaviour.Protect > 0.5 && (ElapsedS < ProtectUntilS || bLegCoverPending);
		// A hand already taken, the body rising on it (or about to): not turned back under the hand that holds it (the reading's find).
		const FString WhyNot = Tuning.Behaviour.GiveHand <= 0.5 ? TEXT("off") : IsUpright() ? TEXT("standing") :
			(bRising && !bTurnBack) || (Offer.bActive && Offer.bTaken) ? TEXT("getting up") : Sense.Holds.Num() >= 2 ? TEXT("held") :
			(Tuning.GetUp.HoldForceN > 0.0 && SustainedN.Size() >= Tuning.GetUp.HoldForceN) ? TEXT("pressed") : bHeldUp || !bGetUpAllowed || bGetUpBroken ? TEXT("unable") :
			FString();
		if (!WhyNot.IsEmpty())
		{
			Answer(FString(TEXT("refused: ")) + WhyNot);
			return;
		}
		if (Offer.bActive)
		{
			EndOffer(TEXT("replaced"));
		}
		if (bGetUpCommanded)
		{
			EndCommand(TEXT("replaced"));
		}
		Offer = FOfferRun();
		Offer.bActive = true;
		Offer.CommandIndex = Index;
		Offer.bWaitLying = States.Now != ESandboxBodyState::Lying;
		// A cover running as it is told is waited out (a hit after it, which covers anew until later, ends the offer: UpdateOffer); a leg's
		// cover still to begin runs at most protect_leg_wait_s and protect_hold_s from now.
		Offer.WaitCoverUntilS = !bCoveringNow ? -1.0 : FMath::Max(ElapsedS < ProtectUntilS ? ProtectUntilS : -1.0,
			bLegCoverPending ? ElapsedS + Tuning.Behaviour.ProtectLegWaitS + Tuning.Behaviour.ProtectHoldS : -1.0);
		// Getting up: turned back a spoken word's reaction after the command (C39), as the arm moves for a lying body.
		Offer.TurnBackAtS = bRising && !GetUpRun.bLowering ? ElapsedS + Tuning.Behaviour.CommandReactS : -1.0;
		Offer.UntilS = FMath::Max(ElapsedS, Offer.WaitCoverUntilS) + Tuning.Behaviour.OfferS;
		FSandboxBehaviourView::FOffer& Offered = BehaviourView.Offers.AddDefaulted_GetRef();
		Offered.TellS = ElapsedS;
		Offered.Waited = Offer.bWaitLying ? TEXT("lying") : bCoveringNow ? TEXT("cover") : TEXT("");
		Offer.Record = BehaviourView.Offers.Num() - 1;
		BehaviourView.Commands[Index].Answer = TEXT("accepted");
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the command give_hand is accepted: the body offers a hand for %.1f s%s"), ElapsedS, Tuning.Behaviour.OfferS,
			Offer.bWaitLying ? TEXT(" once it lies") : bCoveringNow ? TEXT(" once its cover is over") : TEXT(""));
		return;
	}
	// get_up: from the floor only, and not while something keeps it there (decision 41's cases: held by two, pressed, held up).
	const FString Why = IsUpright() ? TEXT("standing") : States.Now == ESandboxBodyState::Falling ? TEXT("falling") : Sense.Holds.Num() >= 2 ? TEXT("held") :
		(Tuning.GetUp.HoldForceN > 0.0 && SustainedN.Size() >= Tuning.GetUp.HoldForceN) ? TEXT("pressed") : bHeldUp || !bGetUpAllowed || bGetUpBroken ? TEXT("unable") :
		FString();
	if (!Why.IsEmpty())
	{
		Answer(FString(TEXT("refused: ")) + Why);
		return;
	}
	if (bGetUpCommanded)
	{
		EndCommand(TEXT("replaced"));
	}
	if (Offer.bActive)
	{
		EndOffer(TEXT("replaced"));
	}
	bGetUpCommanded = true;
	CommandRecord = Index;
	CommandInterruptedS = -1.0e9;
	// C39: the reaction is timed from the command; a body that had lain still for long would otherwise begin in the next tick (the
	// independent reading of 28 November: 0.011 s, under a person's 0.2).
	LyingS = 0.0;
	BehaviourView.Commands[Index].Answer = TEXT("accepted");
	UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the command get_up is accepted"), ElapsedS);
	// Already getting up: that is its motion. The disposition set aside: a get-up turned back goes on up.
	if (States.Now == ESandboxBodyState::GetUp)
	{
		BehaviourView.Commands[Index].FirstMotionS = ElapsedS;
	}
	if (States.Now == ESandboxBodyState::GetUp && GetUpRun.bLowering)
	{
		GetUpRun.bLowering = false;
		// Turned up again as it was turned back: over lower_turn_s, never in one frame (found by the independent reading).
		GetUpRun.RaiseFromS = ElapsedS;
		GetUpRun.RaiseFromRate = ClipHold.Rate;
		if (BehaviourView.Lowerings.Num() > 0 && BehaviourView.Lowerings.Last().EndedS < 0.0)
		{
			BehaviourView.Lowerings.Last().EndedS = ElapsedS;
			BehaviourView.Lowerings.Last().Ended = TEXT("commanded up");
		}
	}
}

void USandboxBodyController::InterruptCommand(const TCHAR* What)
{
	// One blow that covers two places, or gives an attempt up and then covers, interrupts once (the independent reading of the fixes).
	if (bGetUpCommanded && BehaviourView.Commands.IsValidIndex(CommandRecord) && ElapsedS - CommandInterruptedS > Tuning.Perception.ReactS)
	{
		CommandInterruptedS = ElapsedS;
		const int32 Times = ++BehaviourView.Commands[CommandRecord].Interrupted;
		if (Times > FMath::RoundToInt32(Tuning.Behaviour.CommandTries))
		{
			EndCommand(FString::Printf(TEXT("given up: interrupted %d times, the last by a %s"), Times, What));
		}
	}
}

void USandboxBodyController::EndCommand(const FString& Answer)
{
	if (bGetUpCommanded && BehaviourView.Commands.IsValidIndex(CommandRecord))
	{
		BehaviourView.Commands[CommandRecord].Answer = Answer;
		BehaviourView.Commands[CommandRecord].AnsweredS = ElapsedS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the command get_up is %s"), ElapsedS, *Answer);
	}
	bGetUpCommanded = false;
	CommandRecord = INDEX_NONE;
}

bool USandboxBodyController::IsAfraid() const
{
	return Tuning.Behaviour.Fear > 0.5 && BehaviourView.Fear > 0.0 && BehaviourView.Fear >= Tuning.Behaviour.FearStayDown;
}

double USandboxBodyController::StirNow() const
{
	// Read only of its own clock, as the fear: the stir at its last rise, gone in a straight line over stir_fade_s from then.
	const FSandboxLifeTuning& Life = Tuning.Life;
	if (Life.Stir <= 0.5 || StirLastS < 0.0 || Life.StirFadeS <= 0.0)
	{
		return 0.0;
	}
	return StirAtLast * FMath::Clamp(1.0 - (ElapsedS - StirLastS) / Life.StirFadeS, 0.0, 1.0);
}

void USandboxBodyController::AddStir(double Amount, bool bAtLeast)
{
	if (Tuning.Life.Stir <= 0.5 || Amount <= 0.0)
	{
		return;
	}
	// From what is left of it now: added to it (a hit, a stagger), or raised to at least this much (a fall, a get-up).
	const double Now = StirNow();
	StirAtLast = bAtLeast ? FMath::Max(Now, FMath::Min(Amount, 1.0)) : FMath::Min(Now + Amount, 1.0);
	StirLastS = ElapsedS;
	BehaviourView.StirMax = FMath::Max(BehaviourView.StirMax, StirAtLast);
}

void USandboxBodyController::UpdateStir(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStir);
	// Nothing at all while the switch is 0 and nothing of it is left on the pose.
	const FSandboxLifeTuning& Life = Tuning.Life;
	if (Life.Stir <= 0.5 && StirShow <= 0.0)
	{
		return;
	}
	// What a body that stands and whose pose is its own shows of the stir, eased: never in a step when a hit raises the stir, and
	// going as the body flinches, staggers or leaves its feet (in a stagger the breath's sway of the trunk moved the capture point and
	// with it the steps: of ten scenarios on an edge six changed their outcome; lying the body breathes by behaviour.breath, and a
	// get-up's pose is the clip's).
	const double Goal = States.Now == ESandboxBodyState::Standing && !IsPosedFromOutside() ? StirNow() : 0.0;
	const double Step = Life.StirInS > 0.0 ? DeltaTime / Life.StirInS : 1.0;
	StirShow += FMath::Clamp(Goal - StirShow, -Step, Step);
	BehaviourView.StirShowMax = FMath::Max(BehaviourView.StirShowMax, StirShow);
	if (StirShow <= 0.0)
	{
		// Gone: the next breath starts from a breath out.
		StirShow = 0.0;
		StirBreathPhase = 0.0;
		return;
	}
	const FSandboxBehaviourTuning& Breath = Tuning.Behaviour;
	const double RatePerMin = Breath.BreathRestPerMin + (Breath.BreathEffortPerMin - Breath.BreathRestPerMin) * StirShow;
	StirBreathPhase = FMath::Fmod(StirBreathPhase + UE_DOUBLE_TWO_PI * RatePerMin / 60.0 * DeltaTime, UE_DOUBLE_TWO_PI);
}

void USandboxBodyController::UpdateLieRest(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateLieRest);
	const FSandboxLifeTuning& Life = Tuning.Life;
	const bool bLying = States.Now == ESandboxBodyState::Lying;
	// (The independent reading: also no palm on the body or being let go, the knockdown's on the face among them, whose arms the
	// settle's muscles would weaken; no command to get up; no pose from outside.)
	const bool bFree = !bProtectPose && ProtectShare <= 0.0 && !bHeldUp && Sense.Holds.IsEmpty() && !Offer.bActive && !PalmRun[0].bOn && !PalmRun[1].bOn &&
		!PalmRun[0].bLetting && !PalmRun[1].bLetting && FaceHoldSide < 0 && !bGetUpCommanded && !IsPosedFromOutside();
	// Fixed: a settled body turned this far from its back (its front under about 17 degrees above level) is no longer on it.
	constexpr double TurnedZ = 0.3;
	// Free of them for lie_rest_after_s: a body whose cover was just let go gets up first, if it may.
	LieFreeSinceS = !bLying || !bFree ? -1.0 : LieFreeSinceS < 0.0 ? ElapsedS : LieFreeSinceS;
	if (Life.LieRest > 0.5 && bLying && bFree && !bLieRestPose && ElapsedS - LieFreeSinceS >= Life.LieRestAfterS)
	{
		// On its back: by where the trunk's front points, not by the way it fell (a body rolls). Fixed: within about 37 degrees of
		// straight up.
		constexpr double FlatZ = 0.6;
		const FVector Front = TrunkForward();
		if (Front.Z >= FlatZ)
		{
			bLieRestMirror = IdleDraw(FSandboxChance::EPurpose::LieRest, LieRestDraws) >= 0.5;
			bLieRestPose = true;
			LieRestSinceS = ElapsedS;
			++BehaviourView.LieRests;
			BehaviourView.LieRestWay = TEXT("back");
			BehaviourView.bLieRestMirrored = bLieRestMirror;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the lying body settles%s"), ElapsedS, bLieRestMirror ? TEXT(" (mirrored)") : TEXT(""));
			PoseBlendOverrideS = Life.LieRestBlendS;
			ApplyPose();
			PoseBlendOverrideS = -1.0;
		}
	}
	else if (bLieRestPose && bLying && (!bFree || TrunkForward().Z < TurnedZ))
	{
		// A cover, a hold, a hand offered: each has its own pose; the fall's is under them again. And a body rolled off its back.
		bLieRestPose = false;
		if (!bProtectPose)
		{
			PoseBlendOverrideS = Life.LieRestBlendS;
			ApplyPose();
			PoseBlendOverrideS = -1.0;
		}
	}
	else if (bLieRestPose && !bLying && States.Now != ESandboxBodyState::GetUp)
	{
		bLieRestPose = false;
	}
	// Its muscles: up while the limbs are brought there and for lie_rest_hold_s, then the lying body's own again. Only while it lies.
	const double Goal = bLieRestPose && bLying && ElapsedS - LieRestSinceS < Life.LieRestBlendS + Life.LieRestHoldS ? 1.0 : 0.0;
	if (!bLying)
	{
		LieRestShare = 0.0;
	}
	else if (LieRestShare != Goal)
	{
		const double Step = Life.LieRestBlendS > 0.0 ? DeltaTime / Life.LieRestBlendS : 1.0;
		LieRestShare = Goal > LieRestShare ? FMath::Min(LieRestShare + Step, 1.0) : FMath::Max(LieRestShare - Step, 0.0);
		PushTuningToControls();
	}
	BehaviourView.bLieSettlingNow = LieRestShare > 0.0;
}

void USandboxBodyController::DrawVariation()
{
	// 1 plus or minus the spread; the fixed answer of a run without a seed is the middle, so every factor is 1 to the bit.
	const bool bOn = Tuning.Life.Vary > 0.5;
	const auto Around = [this, bOn](double Spread)
	{
		return bOn ? 1.0 + Spread * (2.0 * Chance.Draw(FSandboxChance::EPurpose::Vary, 0.5) - 1.0) : 1.0;
	};
	VaryFlinchNow = Around(Tuning.Life.VaryFlinch);
	VaryArmGoal[0] = Around(Tuning.Life.VaryArms);
	VaryArmGoal[1] = Around(Tuning.Life.VaryArms);
	VaryDelayNow = Around(Tuning.Life.VaryTimes);
	VaryHoldNow = Around(Tuning.Life.VaryTimes);
	if (bOn && Chance.GetSeed() != 0)
	{
		++BehaviourView.Variations;
	}
	BehaviourView.VaryFlinch = VaryFlinchNow;
	BehaviourView.VaryArmLeft = VaryArmGoal[0];
	BehaviourView.VaryArmRight = VaryArmGoal[1];
	BehaviourView.VaryDelay = VaryDelayNow;
	BehaviourView.VaryHold = VaryHoldNow;
}

void USandboxBodyController::UpdateVariation(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateVariation);
	if (!bVaryDrawn)
	{
		bVaryDrawn = true;
		DrawVariation();
	}
	// The arms' factors come in over a moment: drawn at a hit, a new one at once would be a jump of an arm already raised.
	const double Follow = Tuning.Life.VaryInS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Tuning.Life.VaryInS) : 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (VaryArmNow[Side] != VaryArmGoal[Side])
		{
			VaryArmNow[Side] += (VaryArmGoal[Side] - VaryArmNow[Side]) * Follow;
		}
	}
	// Audit 10 (life.arm_swing): while a foot is in the air, the arm on its side has less of the balance pose and the other more.
	// Not while a user holds either arm over the pose (a palm on a struck place, a guard, a catch), nor while a hand holds the body.
	static const ESandboxLimb SwingArms[2] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm };
	const bool bArmsFree = LimbClaims.Holder(SwingArms[0]) == ESandboxLimbUser::None && LimbClaims.Holder(SwingArms[1]) == ESandboxLimbUser::None &&
		Sense.Holds.IsEmpty() && !FallRun.bActive;
	const double Swung = Tuning.Life.ArmSwing > 0.0 && Swing.bActive && States.Now == ESandboxBodyState::Stagger && bArmsFree ? Tuning.Life.ArmSwing : 0.0;
	const double SwingFollow = Tuning.Life.ArmSwingInS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Tuning.Life.ArmSwingInS) : 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Goal = Swung > 0.0 ? (Side == Swing.Side ? 1.0 - Swung : 1.0 + Swung) : 1.0;
		if (ArmSwingNow[Side] != Goal)
		{
			ArmSwingNow[Side] += (Goal - ArmSwingNow[Side]) * SwingFollow;
			if (FMath::Abs(Goal - ArmSwingNow[Side]) < 1.0e-4)
			{
				ArmSwingNow[Side] = Goal;
			}
		}
	}
	const double Apart = FMath::Abs(ArmSwingNow[0] - ArmSwingNow[1]);
	BehaviourView.ArmSwingMax = FMath::Max(BehaviourView.ArmSwingMax, Apart);
	// Fixed (measuring only): from this difference of the factors the arms count as swung apart.
	constexpr double ApartFrom = 0.1;
	BehaviourView.ArmSwingS += Apart >= ApartFrom ? DeltaTime : 0.0;
}

void USandboxBodyController::ScaleSideTurns(TArray<FSandboxPoseTurn>& Turns, bool bWithSwing) const
{
	const double Scales[2] = { VaryArmNow[0] * (bWithSwing ? ArmSwingNow[0] : 1.0), VaryArmNow[1] * (bWithSwing ? ArmSwingNow[1] : 1.0) };
	if (Scales[0] == 1.0 && Scales[1] == 1.0)
	{
		return;
	}
	for (FSandboxPoseTurn& Turn : Turns)
	{
		const FSandboxBoneFacts Bone = BoneTable.OfIndex(Turn.MeshBoneIndex);
		if (!Bone.bArmChain)
		{
			continue;
		}
		const double Scale = Bone.Side == 0 ? Scales[0] : Bone.Side == 1 ? Scales[1] : 1.0;
		if (Scale == 1.0)
		{
			continue;
		}
		FQuat Short = Turn.Turn;
		Short.EnforceShortestArcWith(FQuat::Identity);
		FVector Axis;
		double Angle = 0.0;
		Short.ToAxisAndAngle(Axis, Angle);
		// Fixed: past half a turn a scaled turn is the turn the other way round (the factors' ranges allow 1.9 times 2).
		constexpr double MostRad = 2.9670597283903604;
		Turn.Turn = FQuat(Axis, FMath::Min(Angle * Scale, MostRad));
	}
}

bool USandboxBodyController::IsCalm() const
{
	return States.Now == ESandboxBodyState::Standing && !IsPosedFromOutside() && !IsPushedOrHeld() && Sense.Holds.IsEmpty() &&
		(LastHitS < 0.0 || ElapsedS - LastHitS >= Tuning.Life.IdleAfterS);
}

double USandboxBodyController::IdleDraw(FSandboxChance::EPurpose Purpose, int32& Count)
{
	// Fixed: the golden ratio's sequence, which never repeats and fills 0 to 1 evenly. A run without a seed (a scenario's) takes it
	// in place of a draw, so that it shows the idle life too and gives the same hashes every time.
	constexpr double Golden = 0.6180339887498949;
	const double Fixed = FMath::Frac(0.5 + Golden * static_cast<double>(++Count));
	return Chance.Draw(Purpose, Fixed);
}

FVector USandboxBodyController::IdleLookPointCm() const
{
	// Fixed: how far away the point looked at is; only its direction matters to the gaze.
	constexpr double LookAwayCm = 300.0;
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	const FSandboxSensedBody* Head = Mesh ? SenseBody(Tuning.Rig.Head) : nullptr;
	// Fixed: where the eyes are taken to be over the support when the head's body cannot be read.
	constexpr double EyeCm = 150.0;
	const FVector Eye = Head && Head->IsValidBodyInstance() ? Head->GetCOMPosition() : SupportLocation + FVector(0.0, 0.0, EyeCm);
	const double Yaw = FMath::DegreesToRadians(IdleLookYawDeg);
	const double Pitch = FMath::DegreesToRadians(IdleLookPitchDeg);
	const FVector Way(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch));
	return Eye + SupportRotation.RotateVector(Way) * LookAwayCm;
}

void USandboxBodyController::UpdateIdleLife(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateIdleLife);
	const FSandboxLifeTuning& Life = Tuning.Life;
	const bool bLook = Life.IdleLook > 0.5;
	const bool bShift = Life.IdleShift > 0.5;
	// Audit 10 (life.hurt_leg): a leg that a hit hurt, for that long.
	const bool bHurt = Life.HurtLeg > 0.5 && Life.HurtLegCm > 0.0 && HurtLegSide >= 0 && ElapsedS - HurtLegAtS < Life.HurtLegS;
	if (!bLook && !bShift && !bHurt && IdleLookUntilS < 0.0 && IdleShiftNowCm == 0.0 && IdleShiftMidCm == 0.0)
	{
		return;
	}
	const bool bCalm = IsCalm();
	IdleCalmS = bCalm ? IdleCalmS + DeltaTime : 0.0;
	const bool bSettled = bCalm && IdleCalmS >= Life.IdleAfterS;

	// The look about: begun only by a settled body whose gaze nothing else asks for; ended by its time or by anything that happens.
	// (A gaze steered by what the body sees, a session with -Perception, is asked for all the time.)
	const bool bGazeSteered = bPerceptionAllowed && Tuning.Perception.Enabled > 0.5 && Tuning.Perception.Gaze > 0.5;
	if (IdleLookUntilS >= 0.0 && (!bLook || !bCalm || bGazeSteered || LookBlowDueS >= 0.0 || ElapsedS >= IdleLookUntilS))
	{
		IdleLookUntilS = -1.0;
		IdleLookDueS = -1.0;
	}
	if (!bLook || !bSettled)
	{
		IdleLookDueS = -1.0;
	}
	else if (IdleLookUntilS < 0.0)
	{
		if (IdleLookDueS < 0.0)
		{
			IdleLookDueS = ElapsedS + Life.IdleLookEveryS + Life.IdleLookEveryMoreS * IdleDraw(FSandboxChance::EPurpose::IdleLook, IdleLookDraws);
		}
		else if (ElapsedS >= IdleLookDueS && !bGazeSteered && LookBlowDueS < 0.0 && !bStirLook)
		{
			// To either side, never under a third of the range (a look of two degrees is no look); mostly level or a little down.
			// Fixed, the shape of the spread and no sizes (those are idle_look_yaw_deg, idle_look_pitch_deg and idle_look_s): the
			// least share of the range to a side; the pitch from all of it down to a third of it up; the look's time from 0.6 to
			// 1.4 of its length.
			constexpr double LeastSide = 1.0 / 3.0;
			constexpr double MostDown = -1.0;
			constexpr double MostUp = 1.0 / 3.0;
			constexpr double Shortest = 0.6;
			constexpr double Longest = 1.4;
			const double Side = 2.0 * IdleDraw(FSandboxChance::EPurpose::IdleLook, IdleLookDraws) - 1.0;
			IdleLookYawDeg = FMath::Sign(Side == 0.0 ? 1.0 : Side) * Life.IdleLookYawDeg * FMath::Lerp(LeastSide, 1.0, FMath::Abs(Side));
			IdleLookPitchDeg = Life.IdleLookPitchDeg * FMath::Lerp(MostDown, MostUp, IdleDraw(FSandboxChance::EPurpose::IdleLook, IdleLookDraws));
			IdleLookUntilS = ElapsedS + Life.IdleLookS * FMath::Lerp(Shortest, Longest, IdleDraw(FSandboxChance::EPurpose::IdleLook, IdleLookDraws));
			++BehaviourView.IdleLooks;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: looks about at %.3f s, %.0f degrees to the side and %.0f up, for %.2f s"), ElapsedS, IdleLookYawDeg,
				IdleLookPitchDeg, IdleLookUntilS - ElapsedS);
		}
	}

	// The shift of the weight: a settled body leans toward one foot and, a pause later, toward the other; anything that happens
	// brings it back to the middle.
	const FSandboxSensedBody* HurtFoot = bHurt ? SenseBody(FootBoneName[HurtLegSide]) : nullptr;
	const FSandboxSensedBody* GoodFoot = bHurt ? SenseBody(FootBoneName[1 - HurtLegSide]) : nullptr;
	const bool bSpared = bHurt && States.Now == ESandboxBodyState::Standing && !IsPosedFromOutside() && !IsPushedOrHeld() && Sense.Holds.IsEmpty() && HurtFoot && GoodFoot &&
		HurtFoot->IsValidBodyInstance() && GoodFoot->IsValidBodyInstance();
	if (bSpared)
	{
		// The hurt leg is spared: the weight goes toward the other foot, by the idle shift's own lean (the idle's shifts wait). (A knee
		// bent by a pose besides was tried: the feet's assist held the foot the pose lifted, with a fifth of the body's weight.)
		FVector ShiftLocation;
		FQuat ShiftRotation;
		SupportFrame(ShiftLocation, ShiftRotation);
		const double Across = FVector::DotProduct(GoodFoot->GetUnrealWorldTransform().GetLocation() - HurtFoot->GetUnrealWorldTransform().GetLocation(),
			ShiftRotation.RotateVector(FVector(1.0, 0.0, 0.0)));
		IdleShiftGoalCm = (Across >= 0.0 ? 1.0 : -1.0) * Life.HurtLegCm;
		IdleShiftDueS = -1.0;
		BehaviourView.HurtLegShiftS += DeltaTime;
	}
	else if (!bShift || !bSettled)
	{
		IdleShiftGoalCm = 0.0;
		IdleShiftDueS = -1.0;
	}
	else if (IdleShiftDueS < 0.0)
	{
		IdleShiftDueS = ElapsedS + Life.IdleShiftEveryS + Life.IdleShiftEveryMoreS * IdleDraw(FSandboxChance::EPurpose::IdleShift, IdleShiftDraws);
	}
	else if (ElapsedS >= IdleShiftDueS)
	{
		IdleShiftSide = -IdleShiftSide;
		// Fixed, the shape of the spread: a shift is from this share of idle_shift_cm to all of it.
		constexpr double LeastShift = 0.6;
		IdleShiftGoalCm = IdleShiftSide * Life.IdleShiftCm * FMath::Lerp(LeastShift, 1.0, IdleDraw(FSandboxChance::EPurpose::IdleShift, IdleShiftDraws));
		IdleShiftDueS = -1.0;
		++BehaviourView.IdleShifts;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: shifts its weight %.1f cm to the side at %.3f s"), IdleShiftGoalCm, ElapsedS);
	}
	// Eased twice (a follow of a follow), so that the lean neither starts nor stops in one frame. Fixed: each follow's time is this
	// part of idle_shift_in_s, with which the two in a row are there, to a tenth, after that time.
	constexpr double FollowsIn = 4.0;
	const double Follow = Life.IdleShiftInS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime * FollowsIn / Life.IdleShiftInS) : 1.0;
	IdleShiftMidCm += (IdleShiftGoalCm - IdleShiftMidCm) * Follow;
	IdleShiftNowCm += (IdleShiftMidCm - IdleShiftNowCm) * Follow;
	if (IdleShiftGoalCm == 0.0 && FMath::Abs(IdleShiftNowCm) < 1.0e-4 && FMath::Abs(IdleShiftMidCm) < 1.0e-4)
	{
		IdleShiftNowCm = 0.0;
		IdleShiftMidCm = 0.0;
	}
	if (IdleShiftNowCm == 0.0)
	{
		IdleShiftWorldCm = FVector2D::ZeroVector;
	}
	else
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		SupportFrame(SupportLocation, SupportRotation);
		const FVector World = SupportRotation.RotateVector(FVector(IdleShiftNowCm, 0.0, 0.0));
		IdleShiftWorldCm = FVector2D(World.X, World.Y);
		BehaviourView.IdleShiftMaxCm = FMath::Max(BehaviourView.IdleShiftMaxCm, FMath::Abs(IdleShiftNowCm));
	}
}

void USandboxBodyController::UpdateHeadLevel(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeadLevel);
	// Nothing at all while the switch is 0 and nothing of it is left on the neck.
	const FSandboxLifeTuning& Life = Tuning.Life;
	if (Life.HeadLevel <= 0.0 && HeadLevelShare <= 0.0)
	{
		return;
	}
	const FSandboxSensedBody* Chest = Mesh ? SenseBody(Tuning.Rig.Chest) : nullptr;
	// On its feet only: a fall has its own head (fall.head*), and a get-up's neck is the clip's.
	const bool bOnFeet = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
	// Made again after the owner's answer (decision 369, fix 2): not while a guard is up (its wrist's place is worked out from the
	// head's, and the neck's turn threw it 114 degrees in a frame), nor while a wall or a push holds the body (a body pushed
	// sideways into a wall fell: the head brought upright takes the weight off the wall). Either lets the neck go as slowly as it
	// came; only leaving the feet lets it go at once.
	const bool bFeet = bOnFeet && IsUpright();
	const bool bOn = Life.HeadLevel > 0.0 && bFeet && !IsPosedFromOutside() && Chest && Chest->IsValidBodyInstance() && NeckMeshIndex != INDEX_NONE &&
		GuardSide < 0 && GuardSecond < 0 && !IsPushedOrHeld();
	const double TimeS = bOn || bFeet ? Life.HeadLevelInS : Life.HeadLevelOutS;
	const double Step = TimeS > 0.0 ? DeltaTime / TimeS : 1.0;
	HeadLevelShare = FMath::Clamp(HeadLevelShare + (bOn ? Step : -Step), 0.0, 1.0);
	if (HeadLevelShare <= 0.0 || !Chest || !Chest->IsValidBodyInstance())
	{
		HeadLevelShare = 0.0;
		bHeadLevelRead = false;
		return;
	}
	// The world's up as the chest sees it, brought to the component's frame of the reference pose: the turn from the component's up
	// to it is the turn that, laid on the neck as the gaze's is, stands the head's top up again whatever the chest's tilt.
	const FVector Up = ChestRefRotation.RotateVector(Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(FVector::UpVector)).GetSafeNormal();
	if (Up.IsNearlyZero())
	{
		return;
	}
	if (!bHeadLevelRead)
	{
		HeadLevelUp = Up;
		bHeadLevelRead = true;
	}
	else
	{
		const double Follow = Life.HeadLevelFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Life.HeadLevelFollowS) : 1.0;
		HeadLevelUp = (HeadLevelUp + (Up - HeadLevelUp) * Follow).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	}
}

void USandboxBodyController::AddFear(double Amount, bool bHit)
{
	// From what is left of it now, to at most 1; it falls from here over fear_fade_s (UpdateFear).
	UpdateFear();
	FearAtLast = FMath::Min(BehaviourView.Fear + Amount, 1.0);
	FearLastS = ElapsedS;
	BehaviourView.Fear = FearAtLast;
	BehaviourView.FearMax = FMath::Max(BehaviourView.FearMax, FearAtLast);
	// Hits are counted by contact where they are felt (FeelFrame); a threat here.
	if (!bHit)
	{
		++BehaviourView.FearThreats;
	}
}

void USandboxBodyController::UpdateFear()
{
	SANDBOX_SCOPE(UpdateFear);
	// Read only of its own clock: the fear at its last rise, gone in a straight line over fear_fade_s from then.
	const FSandboxBehaviourTuning& Limits = Tuning.Behaviour;
	if (FearLastS < 0.0)
	{
		BehaviourView.Fear = 0.0;
		return;
	}
	const double Since = ElapsedS - FearLastS;
	const double Left = Limits.FearFadeS > 0.0 ? FMath::Clamp(1.0 - Since / Limits.FearFadeS, 0.0, 1.0) : (Since <= KINDA_SMALL_NUMBER ? 1.0 : 0.0);
	BehaviourView.Fear = Limits.Fear > 0.5 ? FearAtLast * Left : 0.0;
	if (BehaviourView.Fear > 0.0 && ElapsedS >= FearSeriesNextS - KINDA_SMALL_NUMBER)
	{
		KeepLatest(BehaviourView.FearSeries, LogLimit);
		BehaviourView.FearSeries.Add(FVector2D(ElapsedS, BehaviourView.Fear));
		FearSeriesNextS = ElapsedS + 0.25;
	}
}

void USandboxBodyController::UpdateStayDown(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStayDown);
	const FSandboxBehaviourTuning& Limits = Tuning.Behaviour;
	// Near, and with the margin once near (so that the line is not crossed back and forth); measured by MeasureViewer this tick.
	const double ViewerCm = BehaviourView.ViewerLastCm;
	bViewerNear = ViewerCm >= 0.0 && ViewerCm < Limits.NearCm + (bViewerNear ? Limits.NearMarginCm : 0.0);
	// get_up (step 8 in part) and give_hand (its rest) set the disposition aside: in the tick they are told, or with
	// behaviour.command_cover_react command_react_s after (a person answers a spoken word in 0.2 to 1.0 s, C39; the cover was let go in the
	// command's own tick, and the get-up that followed waited for the body to lie still after it: 1.1 to 1.7 s in four of the 150).
	// The wish to stay down is set aside at once (no get-up is turned back or held back for it: the second reading found a get-up the command
	// had stopped lowering turned back again 0.15 s later); only the pose waits for the command to be heard.
	const bool bHeardLater = Limits.CommandCoverReact > 0.5;
	const auto Heard = [this, &Limits, bHeardLater](double TellS) { return !bHeardLater || ElapsedS - TellS >= Limits.CommandReactS - KINDA_SMALL_NUMBER; };
	const bool bCommandAside = bGetUpCommanded && (!BehaviourView.Commands.IsValidIndex(CommandRecord) || Heard(BehaviourView.Commands[CommandRecord].TellS));
	const bool bOfferAside = Offer.bActive && (!BehaviourView.Offers.IsValidIndex(Offer.Record) || Heard(BehaviourView.Offers[Offer.Record].TellS));
	const bool bAfraidNear = Limits.StayDown > 0.5 && IsAfraid() && bViewerNear;
	const bool bWanted = bAfraidNear && !bGetUpCommanded && !Offer.bActive;
	// The pose's own wish: the same, but a command set aside only once heard (with the switch at 0, exactly bWanted).
	const bool bPoseWanted = bAfraidNear && !bCommandAside && !bOfferAside;
	if (bStayDownWanted && !bWanted)
	{
		StayDownReleasedS = ElapsedS;
	}
	bStayDownWanted = bWanted;
	if (States.Now == ESandboxBodyState::GetUp || IsUpright())
	{
		bAfraidGivenUp = false;
		bOfferedGivenUp = false;
		bProtectGivenUp = false;
		bGaveUpToCover = false;
	}
	MeasureCover();
	if (bWanted && States.Now == ESandboxBodyState::Lying)
	{
		BehaviourView.HeldBackS += DeltaTime;
	}

	// A get-up under way when the player comes near the afraid body: turned back after the reaction to what it sees (perception.react_s).
	if (bWanted && States.Now == ESandboxBodyState::GetUp && !GetUpRun.bLowering)
	{
		if (StayDownNearSinceS < 0.0)
		{
			StayDownNearSinceS = ElapsedS;
		}
		if (ElapsedS - StayDownNearSinceS >= Tuning.Perception.ReactS - KINDA_SMALL_NUMBER)
		{
			const double NearS = StayDownNearSinceS;
			StayDownNearSinceS = -1.0;
			TurnBackGetUp(ESandboxGiveUp::Afraid, NearS, FString::Printf(TEXT("afraid (%.2f), the player %.0f cm away"), BehaviourView.Fear, ViewerCm));
		}
	}
	else if (States.Now != ESandboxBodyState::GetUp || !bWanted)
	{
		StayDownNearSinceS = -1.0;
	}

	// How fast the pelvis and the head come down while lowered and for a second after (read only).
	if (BehaviourView.Lowerings.Num() > 0 && ((States.Now == ESandboxBodyState::GetUp && GetUpRun.bLowering) || ElapsedS <= LoweringWatchUntilS))
	{
		FSandboxBehaviourView::FLowering& Lowering = BehaviourView.Lowerings.Last();
		const FSandboxSensedBody* PelvisBody = SenseBody(Tuning.Rig.Pelvis);
		const FSandboxSensedBody* HeadBody = SenseBody(Tuning.Rig.Head);
		if (PelvisBody && PelvisBody->IsValidBodyInstance() && -PelvisBody->GetUnrealWorldVelocity().Z * 0.01 > Lowering.PelvisDownMps)
		{
			Lowering.PelvisDownMps = -PelvisBody->GetUnrealWorldVelocity().Z * 0.01;
			Lowering.PelvisDownAtS = ElapsedS;
		}
		if (HeadBody && HeadBody->IsValidBodyInstance() && -HeadBody->GetUnrealWorldVelocity().Z * 0.01 > Lowering.HeadDownMps)
		{
			Lowering.HeadDownMps = -HeadBody->GetUnrealWorldVelocity().Z * 0.01;
			Lowering.HeadDownAtS = ElapsedS;
		}
	}

	// The protective pose: lying (or going down from an attempt it gave up afraid or to cover a struck place) while it stays down, or for
	// protect_hold_s after a hit that starts a cover (StartCover: the head, the trunk, the groin, a leg; step 6 in part).
	const bool bDownNow = States.Now == ESandboxBodyState::Lying || (States.Now == ESandboxBodyState::Falling && (bAfraidGivenUp || bProtectGivenUp));
	const bool bCovering = Limits.Protect > 0.5 && ElapsedS < ProtectUntilS;
	const bool bPose = (bPoseWanted || bCovering) && bDownNow && !bHeldUp;
	// Covering after a hit, the struck place's pose; staying down, the head's.
	const ECoverPlace WantedPlace = bCovering ? CoverPlace : ECoverPlace::Head;
	if (bPose != bProtectPose || (bPose && WantedPlace != ProtectPosePlace))
	{
		// C39 (behaviour.command_cover_react): the pose let go, in this tick, for a command heard is that command's first change of a target
		// (not while a hit's cover holds it: the second reading; only when the pose would still be held to stay down but for the command, the
		// body down and not held up: a cover that timed out, a leg taken hold of or a body held up is no answer to it, the third).
		const int32 AsideRecord = bGetUpCommanded ? CommandRecord : Offer.bActive ? Offer.CommandIndex : INDEX_NONE;
		if (bHeardLater && bProtectPose && !bPose && !bCovering && bAfraidNear && bDownNow && !bHeldUp && (bCommandAside || bOfferAside) &&
			BehaviourView.Commands.IsValidIndex(AsideRecord) && BehaviourView.Commands[AsideRecord].CoverLetGoS < 0.0)
		{
			BehaviourView.Commands[AsideRecord].CoverLetGoS = ElapsedS;
		}
		bProtectPose = bPose;
		ProtectPosePlace = WantedPlace;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s %s"), ElapsedS, bPose ? TEXT("the body covers itself") : TEXT("the body lets its cover go"));
		PoseBlendOverrideS = Limits.ProtectBlendS;
		ApplyPose();
		PoseBlendOverrideS = -1.0;
	}
	if (bPose)
	{
		BehaviourView.ProtectS += DeltaTime;
	}
	// Its muscles come up to hold the pose and go down again over the pose's blend (exact: nothing while the share is 0).
	const double WantedShare = bPose ? 1.0 : 0.0;
	if (ProtectShare != WantedShare)
	{
		const double Step = Limits.ProtectBlendS > 0.0 ? DeltaTime / Limits.ProtectBlendS : 1.0;
		ProtectShare = WantedShare > ProtectShare ? FMath::Min(ProtectShare + Step, 1.0) : FMath::Max(ProtectShare - Step, 0.0);
		PushTuningToControls();
	}
	// Audit 10 (life.cover_tire): a cover held with no hit tires: its legs, trunk and neck let go, the arms stay.
	CoverSinceS = !bPose ? -1.0 : CoverSinceS < 0.0 ? ElapsedS : CoverSinceS;
	const double TireGoal = Tuning.Life.CoverTire > 0.5 && bPose && !bCovering && ElapsedS - CoverSinceS >= Tuning.Life.CoverTireAfterS ? 1.0 : 0.0;
	if (CoverTireNow != TireGoal)
	{
		const double Step = Tuning.Life.CoverTireInS > 0.0 ? DeltaTime / Tuning.Life.CoverTireInS : 1.0;
		CoverTireNow = TireGoal > CoverTireNow ? FMath::Min(CoverTireNow + Step, 1.0) : FMath::Max(CoverTireNow - Step, 0.0);
		PushTuningToControls();
	}
	BehaviourView.CoverTireMax = FMath::Max(BehaviourView.CoverTireMax, CoverTireNow);
	BehaviourView.CoverTiredS += CoverTireNow >= 0.5 ? DeltaTime : 0.0;
	// Decision 435 (life.cover_peek): a body that stays down afraid under the head's cover peeks now and then at the one it fears.
	const FSandboxLifeTuning& Life = Tuning.Life;
	FVector PeekViewerCm;
	const bool bPeekCan = Life.CoverPeek > 0.5 && bPose && ProtectPosePlace == ECoverPlace::Head && !bCovering && bAfraidNear && CoverSinceS >= 0.0 &&
		ElapsedS - CoverSinceS >= Life.CoverPeekAfterS && NearestViewer(Limits.NearCm + Limits.NearMarginCm, PeekViewerCm);
	if (!bPeekCan)
	{
		CoverPeekDueS = -1.0;
		CoverPeekUntilS = -1.0;
	}
	else if (CoverPeekUntilS >= 0.0)
	{
		if (ElapsedS >= CoverPeekUntilS)
		{
			CoverPeekUntilS = -1.0;
			CoverPeekDueS = ElapsedS + FMath::Lerp(Life.CoverPeekEveryMinS, FMath::Max(Life.CoverPeekEveryMaxS, Life.CoverPeekEveryMinS),
				IdleDraw(FSandboxChance::EPurpose::CoverPeek, CoverPeekDraws));
		}
	}
	else if (CoverPeekDueS < 0.0)
	{
		CoverPeekDueS = ElapsedS + Life.CoverPeekEveryMinS * IdleDraw(FSandboxChance::EPurpose::CoverPeek, CoverPeekDraws);
	}
	else if (ElapsedS >= CoverPeekDueS)
	{
		CoverPeekDueS = -1.0;
		CoverPeekUntilS = ElapsedS + Life.CoverPeekS;
		++BehaviourView.CoverPeeks;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the covered body peeks at the player at %.3f s, for %.2f s"), ElapsedS, Life.CoverPeekS);
	}
	const double PeekGoal = CoverPeekUntilS >= 0.0 ? 1.0 : 0.0;
	if (CoverPeekShare != PeekGoal)
	{
		const double Step = Life.CoverPeekInS > 0.0 ? DeltaTime / Life.CoverPeekInS : 1.0;
		CoverPeekShare = PeekGoal > CoverPeekShare ? FMath::Min(CoverPeekShare + Step, 1.0) : FMath::Max(CoverPeekShare - Step, 0.0);
		PushTuningToControls();
	}
	BehaviourView.CoverPeekMax = FMath::Max(BehaviourView.CoverPeekMax, CoverPeekShare);
}

FVector USandboxBodyController::HoldsPullN() const
{
	FVector SumN = FVector::ZeroVector;
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		SumN += Hold.PullN;
	}
	return SumN;
}

void USandboxBodyController::UpdateDrag(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateDrag);
	// Read only of the holds and the pelvis. A drag: holds that together pull with drag_force_n, or that move the pelvis along their
	// pull faster than drag_mps (a lighter pull of a body that slides).
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	// Over the floor only (decision 18 is a drag along the floor; an independent reader's find): hands that pull a rising body up by its
	// wrists see its pelvis rise along their pull, and a lift is a hold of another kind (held up, FR-47).
	const FVector PullN = HoldsPullN() * FVector(1.0, 1.0, 0.0);
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	const double AlongMps = Pelvis && Pelvis->IsValidBodyInstance() && !PullN.IsNearlyZero() ?
		FVector::DotProduct(Pelvis->GetUnrealWorldVelocity() * FVector(1.0, 1.0, 0.0), PullN.GetSafeNormal()) * 0.01 : 0.0;
	// The pelvis's speed counts only for two holds or more (decision 18 is two hands): one hand whose pull a yielding arm lets the body
	// follow (getup.arm_answer) moves the pelvis along it too, and is a hindrance, not a drag.
	const bool bDragging = Sense.Holds.Num() > 0 && (PullN.Size() >= Limits.DragForceN || (Sense.Holds.Num() >= 2 && Limits.DragMps > 0.0 && AlongMps >= Limits.DragMps));
	DragS = bDragging ? DragS + DeltaTime : 0.0;
	if (bDragging && DragS >= Limits.DragS)
	{
		DraggedLastS = ElapsedS;
		GetUpView.DraggedS += DeltaTime;
	}
	// What the carry gives against the holds while they pull this hard (read only; the measure of decision 18's "no force against the
	// hands").
	if (Sense.Holds.Num() > 0 && PullN.Size() >= Limits.DragForceN && Carry.IsCreated() && Carry.GetShare() > 0.0)
	{
		const FSandboxCarrySettings Settings = CarrySettings();
		double AgainstN = 0.0;
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			AgainstN += FMath::Max(-FVector::DotProduct(Carry.ForceOn(Index, Settings, Carry.GetShare()), PullN.GetSafeNormal()), 0.0);
		}
		GetUpView.CarryAgainstHoldsMaxN = FMath::Max(GetUpView.CarryAgainstHoldsMaxN, AgainstN);
		GetUpView.CarryAgainstHoldsNs += AgainstN * DeltaTime;
	}
	if (States.Now == ESandboxBodyState::GetUp && bDragging && DragS >= Limits.DragS)
	{
		GiveUpGetUp(ESandboxGiveUp::Dragged, FString::Printf(TEXT("dragged with %.0f N, the pelvis at %.2f m/s along the pull"), PullN.Size(), AlongMps));
		// The world lets go of the body at once (decision 18), not over the release: it goes down on its muscles and is dragged.
		CarryShare = 0.0;
		Carry.Apply(CarrySettings(), 0.0);
	}
}

bool USandboxBodyController::IsBraced() const
{
	return AskedTone == static_cast<int32>(ESandboxTone::Braced) || (BraceFromS >= 0.0 && ElapsedS >= BraceFromS && ElapsedS < BraceUntilS) ||
		(AnticipateFromS >= 0.0 && ElapsedS < AnticipateUntilS);
}

namespace
{
	const FName HeldChain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	const ESandboxLimb ArmLimbs[2] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm };
	const ESandboxLimb LegLimbs[2] = { ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
}

void USandboxBodyController::UpdateLimbClaims(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateLimbClaims);
	// R10, step 3: every user's ask, made from its own state as this tick's decisions are taken (after the fall's run and the get-up's,
	// before the held arm, the steps and the fall's reach of this tick, whose asks are then a tick old in the record). Read only: nothing
	// here changes a target; the held arm asks whether it holds its arm (UpdateHeldArms).
	LimbClaims.BeginTick();
	// A scenario's own targets (SetFootTarget from outside), and the fall's reach (N6), which places the hands through the same call.
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const ESandboxLimb EndLimbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	for (int32 End = 0; End < 4 && PlacedFeet.Num() > 0; ++End)
	{
		if (PlacedFeet.Contains(Mesh->GetBoneIndex(Ends[End])))
		{
			LimbClaims.Ask(EndLimbs[End], End < 2 && bFallAiming ? ESandboxLimbUser::Fall : ESandboxLimbUser::Script);
		}
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// R3's catch, coming in, holding or easing out.
		if (FallRun.bCatching[Side] || FallRun.bReleasing[Side])
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Fall);
		}
		// The steps' feet, swinging or planted, of a body that stands (a lying body keeps the placement its standing left: the struggle
		// found its legs held by balance in the record).
		if (Placement[Side].Mode != EPlacement::None && IsUpright())
		{
			LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::Balance);
		}
	}
	// The cover of a struck place, and a get-up turned back and lowered (the whole body: the protective pose, or the clip run back).
	const bool bCovering = Tuning.Behaviour.Protect > 0.5 && ElapsedS < ProtectUntilS;
	const bool bLowering = States.Now == ESandboxBodyState::GetUp && GetUpRun.bLowering;
	if ((bProtectPose && bCovering) || bLowering)
	{
		LimbClaims.AskAll(ESandboxLimbUser::Protect);
	}
	// Staying down covered while afraid with the player near.
	if (bProtectPose && !bCovering)
	{
		LimbClaims.AskAll(ESandboxLimbUser::Disposition);
	}
	if (GuardSide == 0 || GuardSide == 1)
	{
		LimbClaims.Ask(ArmLimbs[GuardSide], ESandboxLimbUser::Guard);
	}
	// L7 (perception.guard_both): the second guarding arm too.
	if (GuardSecond == 0 || GuardSecond == 1)
	{
		LimbClaims.Ask(ArmLimbs[GuardSecond], ESandboxLimbUser::Guard);
	}
	// R5, C37: the hand that holds the face is an arm to the face, as the guard's; C38's two hands at the belly the same. Laid as a palm
	// (L3), they are the palm's (decision 140, item 3: above the cover and the guard).
	if (FaceHoldSide == 0 || FaceHoldSide == 1)
	{
		LimbClaims.Ask(ArmLimbs[FaceHoldSide], PalmRun[FaceHoldSide].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
	}
	if (bBellyHoldOn && bBellyHoldPlaced)
	{
		LimbClaims.Ask(ArmLimbs[0], PalmRun[0].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
		LimbClaims.Ask(ArmLimbs[1], PalmRun[1].bOn ? ESandboxLimbUser::Palm : ESandboxLimbUser::Guard);
	}
	// Audit 10 (life.hold_hand, life.hurt_leg): the hand at what holds the trunk and the hand on a hurt thigh are palms too.
	if (HoldHandSide >= 0 && PalmRun[HoldHandSide].bOn)
	{
		LimbClaims.Ask(ArmLimbs[HoldHandSide], ESandboxLimbUser::Palm);
	}
	if (HurtLegPalmSide >= 0 && PalmRun[HurtLegPalmSide].bOn)
	{
		LimbClaims.Ask(ArmLimbs[HurtLegPalmSide], ESandboxLimbUser::Palm);
	}
	if (HurtTrunkPalmSide >= 0 && PalmRun[HurtTrunkPalmSide].bOn)
	{
		LimbClaims.Ask(ArmLimbs[HurtTrunkPalmSide], ESandboxLimbUser::Palm);
	}
	// L3: the palms on the face after a knockdown and over a cover on the floor (nothing while neither is on).
	for (int32 Side = 0; Side < 2 && (bKnockFaceOn || bCoverPalmsOn); ++Side)
	{
		if ((bKnockFaceOn && bKnockPalm[Side]) || (bCoverPalmsOn && bCoverPalm[Side]))
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
	}
	// And a hold's hand while it is let go (ReleaseHoldHand), as R3's catch easing out: it still has weight; a palm's the same, as a palm.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (PalmRun[Side].bLetting)
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
		else if (bHoldReleasing[Side])
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Guard);
		}
	}
	// R2's held arm: a hand on its chain while a clip leads the body (UpdateHeldArms answers it if it holds the arm). Not the arm of a hand
	// offered and taken: that hand helps the body up (give_hand), and the arm goes with the clip, held where the player's hand has it.
	// The same for the arm by which a pull leads the body through a walk (balance.pull_walk): it goes with the hand.
	const bool bArmAnsweredGettingUp = States.Now == ESandboxBodyState::GetUp && !GetUpRun.bRolling && !GetUpRun.Path.IsEmpty();
	if ((bArmAnsweredGettingUp || PullWalk.bActive) && FMath::RoundToInt32(Tuning.GetUp.ArmAnswer) > 0)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Offer.bActive && Offer.bTaken && Side == Offer.Side)
			{
				continue;
			}
			for (const FSandboxBodyHold& Each : Sense.Holds)
			{
				if (Each.Bone == HeldChain[Side][0] || Each.Bone == HeldChain[Side][1] || Each.Bone == HeldChain[Side][2])
				{
					LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer);
					break;
				}
			}
		}
	}
	// A commanded get-up under way, and the arm of a hand offered (its side as chosen by the last tick).
	if (bGetUpCommanded && States.Now == ESandboxBodyState::GetUp)
	{
		LimbClaims.AskAll(ESandboxLimbUser::Command);
	}
	if (Offer.bActive && Offer.bPlaced && (Offer.Side == 0 || Offer.Side == 1))
	{
		LimbClaims.Ask(ArmLimbs[Offer.Side], ESandboxLimbUser::Command);
	}
	// A struggle's attempt: the limbs it pulls in, as the hold's answer (the arms and the legs held).
	for (int32 Side = 0; Side < 2 && StruggleRun.bAttempting; ++Side)
	{
		if (bStrugglePlaced[Side])
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer);
		}
		if (bStrugglePlaced[2 + Side])
		{
			LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::HoldAnswer);
		}
	}
	// Decision 202: the palms on the tabletop, laid and being let go.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (TableRun.bPlaced[Side] || TableRun.bReleasing[Side])
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Palm);
		}
		if ((TableRun.bStepPlaced || TableRun.bStepReleasing) && TableRun.StepSide == Side)
		{
			LimbClaims.Ask(LegLimbs[Side], ESandboxLimbUser::Palm);
		}
		// Decision 203: the graded guard's arms.
		if (bGradedPlaced[Side])
		{
			LimbClaims.Ask(ArmLimbs[Side], ESandboxLimbUser::Guard);
		}
	}
	LimbClaims.EndTick(ElapsedS, DeltaTime);
	// Measuring only (decision 137): palms that hold a place of a body that lies, or are being let go from one.
	BehaviourView.bPalmsHoldLyingNow = States.Now == ESandboxBodyState::Lying &&
		(bKnockFaceOn || bCoverPalmsOn || ((PalmRun[0].bOn || PalmRun[0].bLetting || PalmRun[1].bOn || PalmRun[1].bLetting) && !IsUpright()));
}

void USandboxBodyController::PlaceOfferArm(int32 Side, const FVector& Point, double Weight)
{
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(HeldChain[Side][0]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	const FSandboxSensedBody* Upper = Root != INDEX_NONE ? SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
	if (!Animation || !Upper || !Upper->IsValidBodyInstance())
	{
		return;
	}
	// The elbow's pole as R3's catch chooses it (the mesh's space): back and out, unless that lies nearly along the line from the shoulder
	// to the point; then out and down, or out and up, whichever lies more across it; only its part across the line. Chosen as the arm is
	// placed and kept as it is let go (worked out again for the point it is let go from, it turned the upper arm's target over by 129
	// degrees in a frame, offer_phase_hold).
	// A new pole only as an offer first places its arm: placed again after a release (a hand that left reach and came back), the pole is
	// kept, so that the target does not turn over between the two (the independent reading).
	if ((Weight > 0.0 && !Offer.bPoleSet) || OfferPole[Side].IsNearlyZero())
	{
		OfferPole[Side] = ArmPoleAcross(Side, Point);
		Offer.bPoleSet = Weight > 0.0;
	}
	Animation->SetLimbBend(End, OfferPole[Side], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderLimits;
	FSandboxJointLimits ElbowLimits;
	if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
	{
		Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
	}
	Animation->SetLimbTarget(End, Point, Weight, Tuning.Behaviour.OfferBlendS);
	OfferTarget[Side] = Point;
}

FVector USandboxBodyController::ArmPoleAcross(int32 Side, const FVector& Point) const
{
	const FSandboxSensedBody* Upper = SenseBody(HeldChain[Side][2]);
	const FVector Shoulder = Upper && Upper->IsValidBodyInstance() ? Upper->GetUnrealWorldTransform().GetLocation() : Mesh->GetBoneLocation(HeldChain[Side][2]);
	const bool bLeft = Side == 0;
	const FVector Reach = Mesh->GetComponentTransform().InverseTransformVectorNoScale(Point - Shoulder).GetSafeNormal();
	const FVector Ways[3] = { FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector(bLeft ? 0.6 : -0.6, 0.0, -1.0).GetSafeNormal(),
		FVector(bLeft ? 1.0 : -1.0, 0.0, 0.3).GetSafeNormal() };
	constexpr double AlongArm = 0.8;
	FVector Across = Ways[0];
	if (FMath::Abs(Ways[0] | Reach) >= AlongArm)
	{
		Across = FMath::Abs(Ways[1] | Reach) <= FMath::Abs(Ways[2] | Reach) ? Ways[1] : Ways[2];
	}
	const FVector Pole = (Across - Reach * (Across | Reach)).GetSafeNormal();
	return Pole.IsNearlyZero() ? Across : Pole;
}

void USandboxBodyController::PlaceHeldArm(int32 Side, const FVector& Point, double Weight)
{
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(HeldChain[Side][0]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (!Animation || Root == INDEX_NONE)
	{
		return;
	}
	if (HeldArmPole[Side].IsNearlyZero())
	{
		HeldArmPole[Side] = ArmPoleAcross(Side, Point);
	}
	Animation->SetLimbBend(End, HeldArmPole[Side], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits ShoulderLimits;
	FSandboxJointLimits ElbowLimits;
	if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), ShoulderLimits) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), ElbowLimits))
	{
		Animation->SetLimbRanges(End, ShoulderLimits, ElbowLimits);
	}
	Animation->SetLimbTarget(End, Point, Weight, Tuning.Poses.BlendS);
}

void USandboxBodyController::PlaceStruggleLimb(int32 Limb, const FVector& Point, double Weight, bool bNewPole)
{
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Ends[Limb]);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	const FSandboxSensedBody* Upper = Root != INDEX_NONE ? SenseBody(Skeleton.GetBoneName(Root)) : nullptr;
	if (!Animation || !Upper || !Upper->IsValidBodyInstance())
	{
		return;
	}
	if (bNewPole || StrugglePole[Limb].IsNearlyZero())
	{
		if (Limb < 2)
		{
			StrugglePole[Limb] = ArmPoleAcross(Limb, Point);
		}
		else
		{
			// A leg drawn up: the knee forward and a little out (the mesh's space, forward +y), only its part across the line from the hip.
			const FVector Reach = Mesh->GetComponentTransform().InverseTransformVectorNoScale(Point - Upper->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector Across = FVector(Limb == 2 ? 0.2 : -0.2, 1.0, 0.0).GetSafeNormal();
			const FVector Pole = (Across - Reach * (Across | Reach)).GetSafeNormal();
			StrugglePole[Limb] = Pole.IsNearlyZero() ? Across : Pole;
		}
	}
	Animation->SetLimbBend(End, StrugglePole[Limb], FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
	FSandboxJointLimits RootLimits;
	FSandboxJointLimits MiddleLimits;
	if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), RootLimits) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), MiddleLimits))
	{
		Animation->SetLimbRanges(End, RootLimits, MiddleLimits);
	}
	Animation->SetLimbTarget(End, Point, Weight, Tuning.Behaviour.StruggleBlendS);
	StruggleTarget[Limb] = Point;
}

namespace
{
	// Decision 492: a struggling limb's target nearer its root than this is moved along the straight line (no direction to turn); a
	// fixed tolerance of the arithmetic, under any limb's reach.
	constexpr double MinArcRadiusCm = 2.0;
	// A turn of the target by more than this goes over the top (the vertical's side), so that a heel or a hand turned to the other side
	// of its root rises over it rather than sweeping into the floor or the other limb; the nearer way below it. Fixed: only says "the
	// far side".
	constexpr double ArcOverDeg = 120.0;
}

void USandboxBodyController::UpdateStruggle(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStruggle);
	static const FName Ends[4] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")), FName(TEXT("foot_l")), FName(TEXT("foot_r")) };
	static const FName Chains[4][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) },
		{ FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) }, { FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
	static const ESandboxLimb Limbs[4] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm, ESandboxLimb::LeftLeg, ESandboxLimb::RightLeg };
	const FSandboxBehaviourTuning& Limits = Tuning.Behaviour;
	// A drag of a body that lies begins (hands that pull it with struggle_from_n in all for perception.react_s: decision 18's drag, which
	// waits for the pelvis to move at walking pace, came 1.7 s into a drag by the wrists): whether it struggles in it is drawn once
	// (decision 44: a share struggle_chance of drags; with no seed, the fixed answer: it does).
	// A body that lies, held by two hands at least (decisions 18 and 44: one hand does not drag a lying body; the hand that took a hand
	// offered helps it up). It struggles only while it lies: a get-up that begins ends the struggle (the independent reading found attempts
	// in the get-up, against the clip and the held arm's answer).
	const bool bDown = States.Now == ESandboxBodyState::Lying;
	double PullN = 0.0;
	for (const FSandboxBodyHold& Each : Sense.Holds)
	{
		PullN += Each.ForceN;
	}
	StrugglePulledS = bDown && Sense.Holds.Num() >= 2 && PullN >= Limits.StruggleFromN ? StrugglePulledS + DeltaTime : 0.0;
	// Which way the hands pull it, over the floor (a free leg digs in against it).
	FVector PullWay = FVector::ZeroVector;
	for (const FSandboxBodyHold& Each : Sense.Holds)
	{
		PullWay += Each.PullN;
	}
	PullWay.Z = 0.0;
	const bool bDragged = Limits.Struggle > 0.5 && bDown && StrugglePulledS >= Tuning.Perception.ReactS - KINDA_SMALL_NUMBER;
	if (bDragged && !StruggleRun.bActive)
	{
		StruggleRun = FStruggleRun();
		StruggleRun.bActive = true;
		StruggleRun.bStruggles = Chance.Choose(FSandboxChance::EPurpose::Struggle, Limits.StruggleChance, /*bFixedAnswer*/ true);
		StruggleRun.NextAttemptS = ElapsedS + Tuning.Perception.ReactS;
		FSandboxBehaviourView::FStruggle& Record = BehaviourView.Struggles.AddDefaulted_GetRef();
		Record.StartS = ElapsedS;
		Record.HoldsAtStart = Sense.Holds.Num();
		Record.bStruggles = StruggleRun.bStruggles;
		StruggleRun.Record = BehaviourView.Struggles.Num() - 1;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s it is dragged by %d hand(s) and %s"), ElapsedS, Sense.Holds.Num(),
			StruggleRun.bStruggles ? TEXT("struggles") : TEXT("does not struggle"));
	}
	if (StruggleRun.bActive)
	{
		FSandboxBehaviourView::FStruggle& Record = BehaviourView.Struggles[StruggleRun.Record];
		StruggleRun.NoHoldS = Sense.Holds.Num() == 0 ? StruggleRun.NoHoldS + DeltaTime : 0.0;
		if (PullWay.Size() >= Limits.StruggleFromN)
		{
			StruggleRun.DragWay = PullWay.GetSafeNormal();
		}
		// Free: every grip off, by the grips' own rules or let go, once it has struggled.
		if (Sense.Holds.Num() == 0 && Record.FreedS < 0.0 && Record.Attempts > 0)
		{
			Record.FreedS = ElapsedS;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s no hand holds it any more (%d attempt(s))"), ElapsedS, Record.Attempts);
		}
		// Over once nothing has held it for struggle_every_s, or the switch is off, or it no longer lies (it gets up, or stands).
		if (StruggleRun.NoHoldS >= Limits.StruggleEveryS || Limits.Struggle <= 0.5 || States.Now != ESandboxBodyState::Lying)
		{
			Record.EndedS = ElapsedS;
			StruggleRun.bActive = false;
			StruggleRun.bAttempting = false;
		}
	}
	// The attempts: each with a vigour drawn from struggle_vigour_min to 1 (with no seed, 1).
	if (StruggleRun.bActive && StruggleRun.bStruggles && Sense.Holds.Num() > 0)
	{
		if (!StruggleRun.bAttempting && ElapsedS >= StruggleRun.NextAttemptS - KINDA_SMALL_NUMBER)
		{
			StruggleRun.bAttempting = true;
			StruggleRun.AttemptUntilS = ElapsedS + Limits.StruggleAttemptS;
			StruggleRun.NextAttemptS = StruggleRun.AttemptUntilS + Limits.StruggleEveryS;
			StruggleRun.Vigour = FMath::Lerp(Limits.StruggleVigourMin, 1.0, Chance.Draw(FSandboxChance::EPurpose::Vigour, 1.0));
			FSandboxBehaviourView::FStruggle& Record = BehaviourView.Struggles[StruggleRun.Record];
			++Record.Attempts;
			Record.Vigours.Add(StruggleRun.Vigour);
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s it struggles (attempt %d, vigour %.2f)"), ElapsedS, Record.Attempts, StruggleRun.Vigour);
		}
		if (StruggleRun.bAttempting && ElapsedS >= StruggleRun.AttemptUntilS - KINDA_SMALL_NUMBER)
		{
			StruggleRun.bAttempting = false;
		}
	}
	else
	{
		StruggleRun.bAttempting = false;
	}
	// Each held limb pulled in while an attempt lasts (the hold's answer, as the arbiter gives it): an arm's hand toward its shoulder, a
	// leg's foot toward its hip, along the line to where it is held; let go over struggle_blend_s after, carried with the chest or the
	// pelvis until its weight has gone (unless another user has placed the limb since).
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	const FSandboxSensedBody* Pelvis = SenseBody(Tuning.Rig.Pelvis);
	bool bChanged = false;
	for (int32 Limb = 0; Limb < 4 && Animation; ++Limb)
	{
		const FSandboxBodyHold* Hold = nullptr;
		for (const FSandboxBodyHold& Each : Sense.Holds)
		{
			if (Each.Bone == Chains[Limb][0] || Each.Bone == Chains[Limb][1] || Each.Bone == Chains[Limb][2])
			{
				Hold = &Each;
				break;
			}
		}
		const FSandboxSensedBody* Frame = Limb < 2 ? Chest : Pelvis;
		const bool bFrame = Frame && Frame->IsValidBodyInstance();
		// A free leg digs in: its heel set on the floor, struggle_leg_in_cm from its hip, away from where the hands pull (the struggle's
		// own pull against them, by the floor's friction under the heel).
		const bool bDigIn = Limb >= 2 && !Hold && !StruggleRun.DragWay.IsNearlyZero();
		const bool bWant = StruggleRun.bAttempting && (Hold || bDigIn) && LimbClaims.WouldHold(Limbs[Limb], ESandboxLimbUser::HoldAnswer);
		const int32 End = Mesh->GetBoneIndex(Ends[Limb]);
		if (bWant)
		{
			const FVector Root = Mesh->GetBoneLocation(Chains[Limb][2]);
			FVector Point;
			if (Hold)
			{
				Point = Root + (Hold->PointCm - Root).GetSafeNormal() * (Limb < 2 ? Limits.StrugglePullInCm : Limits.StruggleLegInCm);
			}
			else
			{
				// The limb's end is the ankle, which stands FootStandHeightCm over the sole (on the floor itself, the leg was asked to push
				// the ankle into the floor: the independent reading).
				Point = Root - StruggleRun.DragWay * Limits.StruggleLegInCm;
				Point.Z = GetUpFloorZ() + FootStandHeightCm[Limb - 2];
			}
			if (!bStrugglePlaced[Limb])
			{
				PlaceStruggleLimb(Limb, Point, StruggleRun.Vigour, /*bNewPole*/ true);
				bStrugglePlaced[Limb] = true;
				bStruggleReleasing[Limb] = false;
			}
			else
			{
				// behaviour.struggle_target_mps: the target goes on toward where the attempt asks no faster than this (the way a free leg
				// digs in against turns at once when a grip of two goes).
				if (Limits.StruggleTargetMps > 0.0)
				{
					const double StepCm = Limits.StruggleTargetMps * 100.0 * DeltaTime;
					const FVector From = StruggleTarget[Limb] - Root;
					const FVector To = Point - Root;
					// Decision 492 (behaviour.struggle_target_arc): round the root, not across it. Along the straight line a heel's target
					// turned from where the hand held it to where the free leg digs in passed 6 cm from the hip, and the thigh turned 70.8
					// degrees in a tick.
					if (Limits.StruggleTargetArc > 0.5 && From.Size() > MinArcRadiusCm && To.Size() > MinArcRadiusCm)
					{
						const FVector FromDir = From.GetSafeNormal();
						const FVector ToDir = To.GetSafeNormal();
						const double AngleRad = FMath::Acos(FMath::Clamp(FVector::DotProduct(FromDir, ToDir), -1.0, 1.0));
						// Over the top past ArcOverDeg (the plane of the target and the vertical, turned upward first), or the nearer way.
						FVector Axis = FVector::CrossProduct(FromDir, ToDir);
						if (AngleRad > FMath::DegreesToRadians(ArcOverDeg) || Axis.SizeSquared() < KINDA_SMALL_NUMBER)
						{
							Axis = FVector::CrossProduct(FromDir, FVector::UpVector);
						}
						const double ArcRad = StepCm / From.Size();
						FVector Dir = ToDir;
						if (Axis.Normalize() && AngleRad > ArcRad)
						{
							Dir = FQuat(Axis, ArcRad).RotateVector(FromDir);
						}
						Point = Root + Dir * (From.Size() + FMath::Clamp(To.Size() - From.Size(), -StepCm, StepCm));
					}
					else
					{
						Point = StruggleTarget[Limb] + (Point - StruggleTarget[Limb]).GetClampedToMaxSize(StepCm);
					}
				}
				Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
				StruggleTarget[Limb] = Point;
			}
		}
		else if (bStrugglePlaced[Limb])
		{
			// Taken by a user that places the limb itself (a scenario's target, the fall's, the steps', the guard's): that user's target is
			// the limb's now, and the struggle does not write over it (the independent reading); a leg's settings go at once.
			const ESandboxLimbUser Holder = LimbClaims.Holder(Limbs[Limb]);
			const bool bPlacer = PlacesLimbItself(Holder);
			bStrugglePlaced[Limb] = false;
			if (bPlacer)
			{
				bStruggleReleasing[Limb] = false;
				if (Limb >= 2)
				{
					Animation->ClearLimbSettings(End);
				}
			}
			else
			{
				PlaceStruggleLimb(Limb, StruggleTarget[Limb], 0.0, /*bNewPole*/ false);
				bStruggleReleasing[Limb] = true;
				if (bFrame)
				{
					StruggleReleaseInFrame[Limb] = Frame->GetUnrealWorldTransform().InverseTransformPositionNoScale(StruggleTarget[Limb]);
				}
			}
		}
		else if (bStruggleReleasing[Limb])
		{
			const ESandboxLimbUser Holder = LimbClaims.Holder(Limbs[Limb]);
			// (An offered arm takes it back by placing it again, which ends this release: UpdateOffer. Stopped here while the offer had not
			// placed it, its target was left at a point of the world.)
			const bool bOthers = PlacesLimbItself(Holder) || (Limb < 2 && HeldArmAnswer[Limb] != 0);
			if (bOthers || !bFrame || Animation->GetLimbWeight(End) <= 0.0)
			{
				bStruggleReleasing[Limb] = false;
				// A leg's own settings go with it, whoever has it now (the steps' feet and a scenario's leg target set none, and a limb with
				// settings is solved as an arm: the body staggered and fell after a struggle).
				if (Limb >= 2)
				{
					Animation->ClearLimbSettings(End);
				}
			}
			else
			{
				Animation->MoveLimbTarget(End, Frame->GetUnrealWorldTransform().TransformPositionNoScale(StruggleReleaseInFrame[Limb]), nullptr, nullptr, 0.0, 0.0);
			}
		}
		// The limb's muscles: in by the vigour while it is pulled in, out over struggle_blend_s (nothing at all while every share is 0).
		const double Wanted = bStrugglePlaced[Limb] ? StruggleRun.Vigour : 0.0;
		if (StruggleShare[Limb] != Wanted)
		{
			const double Step = Limits.StruggleBlendS > 0.0 ? DeltaTime / Limits.StruggleBlendS : 1.0;
			StruggleShare[Limb] = Wanted > StruggleShare[Limb] ? FMath::Min(StruggleShare[Limb] + Step, Wanted) : FMath::Max(StruggleShare[Limb] - Step, Wanted);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		PushTuningToControls();
	}
}

void USandboxBodyController::ReleaseOfferArm(int32 Side)
{
	// Let go from its last target, as R3's catch is (moved to where its hand is instead, the target stepped by the hand's gap to it and the
	// upper arm's turned over by 131 degrees in a frame, offer_phase_hold), and that point carried with the chest until the weight has
	// gone (a target let go at a point of the world jumps while the body moves under it: docs/pitfalls.md).
	// Taken by a user that places the arm itself (a scenario's target, the fall's catch, the guard's, the held arm's answer, the struggle's):
	// that user's target is the arm's now, and the release does not write over it (the independent reading of the window's diff: a catch
	// begun in the tick a cover gave the get-up up was faded to 0 by the offer's release).
	const ESandboxLimbUser Holder = LimbClaims.Holder(ArmLimbs[Side]);
	if (PlacesLimbItself(Holder) || HeldArmAnswer[Side] != 0 ||
		bStrugglePlaced[Side])
	{
		bOfferReleasing[Side] = false;
		return;
	}
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	if (!Chest || !Chest->IsValidBodyInstance())
	{
		return;
	}
	OfferReleaseInChest[Side] = Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(OfferTarget[Side]);
	bOfferReleasing[Side] = true;
	PlaceOfferArm(Side, OfferTarget[Side], 0.0);
}

void USandboxBodyController::EndOffer(const FString& How)
{
	if (!Offer.bActive)
	{
		return;
	}
	// The arm goes back to the pose over offer_blend_s, from the point it reached for, carried with the chest (ReleaseOfferArm).
	if (Offer.bPlaced && (Offer.Side == 0 || Offer.Side == 1))
	{
		ReleaseOfferArm(Offer.Side);
	}
	if (BehaviourView.Offers.IsValidIndex(Offer.Record) && BehaviourView.Offers[Offer.Record].Ended.IsEmpty())
	{
		BehaviourView.Offers[Offer.Record].Ended = How;
		BehaviourView.Offers[Offer.Record].EndedS = ElapsedS;
	}
	// Before a hand took it the command is the offer's own; after, it is the get-up's (EndCommand answers it).
	if (!Offer.bTaken && BehaviourView.Commands.IsValidIndex(Offer.CommandIndex))
	{
		BehaviourView.Commands[Offer.CommandIndex].Answer = How;
		BehaviourView.Commands[Offer.CommandIndex].AnsweredS = ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the hand offered is %s"), ElapsedS, *How);
	Offer = FOfferRun();
}

void USandboxBodyController::UpdateOffer(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateOffer);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxBehaviourTuning& Limits = Tuning.Behaviour;
	if (Offer.bActive && !Offer.bTaken)
	{
		// Told while it got up: the get-up is turned back a reaction after the command, its first motion for it (C39).
		if (Offer.TurnBackAtS >= 0.0 && ElapsedS >= Offer.TurnBackAtS - KINDA_SMALL_NUMBER)
		{
			Offer.TurnBackAtS = -1.0;
			if (States.Now == ESandboxBodyState::GetUp && !GetUpRun.bLowering)
			{
				if (BehaviourView.Commands.IsValidIndex(Offer.CommandIndex) && BehaviourView.Commands[Offer.CommandIndex].FirstMotionS < 0.0)
				{
					BehaviourView.Commands[Offer.CommandIndex].FirstMotionS = ElapsedS;
				}
				TurnBackGetUp(ESandboxGiveUp::Offered, BehaviourView.Offers.IsValidIndex(Offer.Record) ? BehaviourView.Offers[Offer.Record].TellS : ElapsedS,
					GetUpRun.bRolling ? TEXT("a hand is offered as it rolls") : TEXT("a hand is offered, and the get-up has no way down but at once"));
			}
		}
		// Told before it lay (falling, or getting up and turned back for it): it waits until it lies, and its time runs from then.
		if (Offer.bWaitLying && States.Now == ESandboxBodyState::Lying)
		{
			Offer.bWaitLying = false;
			Offer.UntilS = FMath::Max(ElapsedS, Offer.WaitCoverUntilS) + Limits.OfferS;
		}
		const bool bWaitingToLie = Offer.bWaitLying && (States.Now == ESandboxBodyState::Falling ||
			(States.Now == ESandboxBodyState::GetUp && (GetUpRun.bLowering || Offer.TurnBackAtS >= 0.0)));
		// A cover that ran as it was told is waited out; a hit after it, which covers anew until later, ends it (as any cover did before).
		const bool bNewCover = Limits.Protect > 0.5 && ElapsedS < ProtectUntilS && ProtectUntilS > Offer.WaitCoverUntilS + KINDA_SMALL_NUMBER;
		// Ended before a hand took it: switched off, a cover after a hit, the body no longer lying (nor on its way down to it), its time up
		// (counted once it lies: the reading found it running out while the body was lowered).
		const FString Why = Limits.GiveHand <= 0.5 || Limits.Commands <= 0.5 ? FString(TEXT("interrupted: switched off")) :
			bNewCover ? FString(TEXT("interrupted: hit")) :
			States.Now != ESandboxBodyState::Lying && !bWaitingToLie ? FString::Printf(TEXT("interrupted: %s"), FSandboxBodyTuning::StateName(States.Now)) :
			!Offer.bWaitLying && ElapsedS >= Offer.UntilS ? FString(TEXT("not taken")) : FString();
		if (!Why.IsEmpty())
		{
			EndOffer(Why);
		}
	}
	if (Offer.bActive && !Offer.bTaken)
	{
		FSandboxBehaviourView::FOffer& Record = BehaviourView.Offers[Offer.Record];
		// Taken: the hand it reaches for holds the offering arm (another hand that held the arm before is no taking: the independent
		// reading). It gets up on it as told get_up, the offer's command its command (done when it stands).
		bool bTaken = false;
		for (const FSandboxBodyHold& Each : Sense.Holds)
		{
			bTaken = bTaken || ((Offer.Side == 0 || Offer.Side == 1) && !Offer.Hand.IsNone() && Each.Holder == Offer.Hand &&
				(Each.Bone == HeldChain[Offer.Side][0] || Each.Bone == HeldChain[Offer.Side][1] || Each.Bone == HeldChain[Offer.Side][2]));
		}
		if (bTaken)
		{
			Offer.bTaken = true;
			Offer.TakenS = ElapsedS;
			Record.TakenS = ElapsedS;
			Record.Ended = TEXT("taken");
			Record.EndedS = ElapsedS;
			// The arm stays placed: it holds on to the hand that took it while it rises (left to the clip, it went where the clip has it,
			// against the helping hand, whose grip slipped a second into the get-up and whose pull slowed the clip to 0.29).
			bGetUpCommanded = true;
			CommandRecord = Offer.CommandIndex;
			CommandInterruptedS = -1.0e9;
			LyingS = 0.0;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s a hand takes the hand offered: the body gets up on it"), ElapsedS);
		}
		else
		{
			// The player's nearest open hand within reach of a shoulder; the arm and the hand, once chosen by the first hand in reach, stay
			// those (the other hand passing nearer on its way to the other forearm turned the arm's target over by 126 degrees in a frame,
			// offer_phase_hold).
			int32 BestSide = -1;
			double BestCm = Limits.OfferReachCm;
			FVector BestPoint = FVector::ZeroVector;
			FName BestHand;
			for (const FSandboxSeen& Thing : Sense.Seen)
			{
				// Open to be chosen; once chosen, followed whatever its grip (it closes to take the hand: let go as it closed, the arm was
				// released a tick before the take).
				if (Thing.Kind != ESandboxSeenKind::Hand || (Offer.Hand.IsNone() && Thing.Grip >= Limits.OfferOpenGrip) || (!Offer.Hand.IsNone() && Thing.Name != Offer.Hand))
				{
					continue;
				}
				for (int32 Side = 0; Side < 2; ++Side)
				{
					if (Offer.Side >= 0 && Side != Offer.Side)
					{
						continue;
					}
					const double Cm = FVector::Dist(Thing.LocationCm, Mesh->GetBoneLocation(HeldChain[Side][2]));
					if (Cm <= BestCm)
					{
						BestCm = Cm;
						BestSide = Side;
						BestPoint = Thing.LocationCm;
						BestHand = Thing.Name;
					}
				}
			}
			// The arm moves a spoken word's reaction after the command (C39; behaviour.command_react_s, as for get_up), not in the next tick,
			// and not before the body lies and the cover it was told in is over.
			const bool bReacted = ElapsedS - Record.TellS >= Limits.CommandReactS - KINDA_SMALL_NUMBER && !Offer.bWaitLying &&
				!(Limits.Protect > 0.5 && ElapsedS < ProtectUntilS) && !bLegCoverPending;
			if (bReacted && BestSide >= 0 && LimbClaims.WouldHold(ArmLimbs[BestSide], ESandboxLimbUser::Command))
			{
				if (Offer.Side < 0)
				{
					Offer.Side = BestSide;
					Offer.Hand = BestHand;
					Record.Side = BestSide == 0 ? TEXT("left") : TEXT("right");
				}
				// Placed again only once a release of that arm has let go: placed while the release still had weight, the target moved from
				// where the release had it to the player's hand with the weight on (the first reading of the window's code). The arm goes down,
				// then reaches again, within offer_blend_s.
				// Any weight left on the hand is a release's (while the arbiter gives the offer the arm, no user above it places it): the offer's,
				// the struggle's, R2's held arm's (the fourth reading), as the catch waits for any (FSandboxFallRun).
				const int32 HandEnd = Mesh->GetBoneIndex(Hands[BestSide]);
				const USandboxAnimInstance* Fading = AnimInstance();
				const bool bStillLetGo = !Offer.bPlaced && Fading && Fading->GetLimbWeight(HandEnd) > 0.0;
				if (!Offer.bPlaced && !bStillLetGo)
				{
					// Placed (again): its own release, and a struggle's that had the arm, are over (the offer's target is the arm's).
					bOfferReleasing[BestSide] = false;
					bStruggleReleasing[BestSide] = false;
					PlaceOfferArm(BestSide, BestPoint, 1.0);
					Offer.bPlaced = true;
					if (Record.ReachS < 0.0)
					{
						Record.ReachS = ElapsedS;
						UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the %s hand reaches for the player's open hand, %.0f cm from its shoulder"),
							ElapsedS, *Record.Side, BestCm);
					}
					if (BehaviourView.Commands.IsValidIndex(Offer.CommandIndex) && BehaviourView.Commands[Offer.CommandIndex].FirstMotionS < 0.0)
					{
						BehaviourView.Commands[Offer.CommandIndex].FirstMotionS = ElapsedS;
					}
				}
				else if (USandboxAnimInstance* Animation = Offer.bPlaced ? AnimInstance() : nullptr)
				{
					Animation->MoveLimbTarget(Mesh->GetBoneIndex(Hands[BestSide]), BestPoint, nullptr, nullptr, 0.0, 0.0);
					OfferTarget[BestSide] = BestPoint;
				}
				// C39 for give_hand (read only): the body's hand's least gap to the hand it reaches for (while it reaches: not while it waits for
				// a release to let go, the fourth reading).
				const FSandboxSensedBody* HandBody = SenseBody(Hands[BestSide]);
				if (Offer.bPlaced && HandBody && HandBody->IsValidBodyInstance())
				{
					const double GapCm = FVector::Dist(HandBody->GetCOMPosition(), BestPoint);
					Record.GapMinCm = Record.GapMinCm < 0.0 ? GapCm : FMath::Min(Record.GapMinCm, GapCm);
				}
			}
			else if (Offer.bPlaced)
			{
				// No open hand in reach (or the arm another's): the arm goes back until one is.
				ReleaseOfferArm(Offer.Side);
				Offer.bPlaced = false;
			}
		}
	}
	else if (Offer.bActive && Offer.bTaken)
	{
		// The get-up it began, as the command's: its slowest pace (decision 47: a helping pull does not slow it). The offer is over with
		// that get-up, however it ends (a later attempt for the command is a get_up's, with its rest, and no help: the independent
		// reading found a taken offer kept for the command's every attempt, each begun at once, still or not).
		if (States.Now == ESandboxBodyState::GetUp && BehaviourView.Offers.IsValidIndex(Offer.Record))
		{
			BehaviourView.Offers[Offer.Record].PaceMin = FMath::Min(BehaviourView.Offers[Offer.Record].PaceMin, HoldPace);
			Offer.bGetUpBegun = true;
		}
		// The arm holds on to the hand that took it, which it follows, while that hand holds it.
		bool bStillHeld = false;
		for (const FSandboxBodyHold& Each : Sense.Holds)
		{
			bStillHeld = bStillHeld || (Each.Holder == Offer.Hand &&
				(Each.Bone == HeldChain[Offer.Side][0] || Each.Bone == HeldChain[Offer.Side][1] || Each.Bone == HeldChain[Offer.Side][2]));
		}
		const FSandboxSeen* Taker = Sense.Seen.FindByPredicate([this](const FSandboxSeen& Thing) { return Thing.Name == Offer.Hand; });
		// The arm is the offer's while no user above it asks for it (the struggle's attempt, a cover, the fall's catch); lost, it is let go
		// (not written over, ReleaseOfferArm), and placed again once it is the offer's (the independent reading: a struggle's release
		// faded the arm out and the offer's moves of a target with no weight left it free for good).
		const bool bArmOurs = LimbClaims.WouldHold(ArmLimbs[Offer.Side], ESandboxLimbUser::Command);
		if (bStillHeld && Taker && bArmOurs)
		{
			// Placed again only once a release of the arm has let go (as above).
			const USandboxAnimInstance* Fading = AnimInstance();
			const bool bStillLetGo = !Offer.bPlaced && Fading && Fading->GetLimbWeight(Mesh->GetBoneIndex(Hands[Offer.Side])) > 0.0;
			if (!Offer.bPlaced && !bStillLetGo)
			{
				bOfferReleasing[Offer.Side] = false;
				bStruggleReleasing[Offer.Side] = false;
				PlaceOfferArm(Offer.Side, Taker->LocationCm, 1.0);
				Offer.bPlaced = true;
			}
			else if (USandboxAnimInstance* Animation = Offer.bPlaced ? AnimInstance() : nullptr)
			{
				Animation->MoveLimbTarget(Mesh->GetBoneIndex(Hands[Offer.Side]), Taker->LocationCm, nullptr, nullptr, 0.0, 0.0);
				OfferTarget[Offer.Side] = Taker->LocationCm;
			}
		}
		else if (Offer.bPlaced)
		{
			ReleaseOfferArm(Offer.Side);
			Offer.bPlaced = false;
		}
		if (!bGetUpCommanded || (Offer.bGetUpBegun && States.Now != ESandboxBodyState::GetUp))
		{
			if (Offer.bPlaced)
			{
				ReleaseOfferArm(Offer.Side);
			}
			Offer = FOfferRun();
		}
	}
	// An arm let go: its fading target is carried with the chest until its weight has gone, unless another user has placed the arm since
	// (the held arm's answer once a hand took it, a scenario's target, the fall's, the guard's).
	if (USandboxAnimInstance* Animation = AnimInstance())
	{
		const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (!bOfferReleasing[Side])
			{
				continue;
			}
			const int32 End = Mesh->GetBoneIndex(Hands[Side]);
			const ESandboxLimbUser Holder = LimbClaims.Holder(ArmLimbs[Side]);
			const bool bOthers = HeldArmAnswer[Side] != 0 || PlacesLimbItself(Holder) ||
				bStrugglePlaced[Side];
			if (bOthers || Animation->GetLimbWeight(End) <= 0.0 || !Chest || !Chest->IsValidBodyInstance())
			{
				bOfferReleasing[Side] = false;
				continue;
			}
			Animation->MoveLimbTarget(End, Chest->GetUnrealWorldTransform().TransformPositionNoScale(OfferReleaseInChest[Side]), nullptr, nullptr, 0.0, 0.0);
		}
	}
	// The offering arm's muscles: in while its hand is placed, out over offer_blend_s (nothing at all while both shares are 0).
	bool bChanged = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Wanted = Offer.bActive && Offer.bPlaced && Offer.Side == Side ? 1.0 : 0.0;
		if (OfferShare[Side] != Wanted)
		{
			const double Step = Limits.OfferBlendS > 0.0 ? DeltaTime / Limits.OfferBlendS : 1.0;
			OfferShare[Side] = Wanted > OfferShare[Side] ? FMath::Min(OfferShare[Side] + Step, 1.0) : FMath::Max(OfferShare[Side] - Step, 0.0);
			bChanged = true;
		}
	}
	if (bChanged)
	{
		PushTuningToControls();
	}
}

void USandboxBodyController::UpdateHeldArms(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHeldArms);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	// Only while a clip leads the body (not in a roll, not standing: R5 and R6 take the standing and the lying body), and only while the
	// arbiter of limbs gives the arm to the hold's answer (R10, step 3). A get-up turned back and lowered asks for every limb as protection,
	// which comes first: the arm that yielded to a hand there had its upper arm's target turn over by 159 degrees in a frame as the body
	// went down under it (protect_phase_lowering_hold), and the held arm goes with the body (decision 63's rule, now the arbiter's).
	const bool bGettingUp = States.Now == ESandboxBodyState::GetUp && !GetUpRun.bRolling && !GetUpRun.Path.IsEmpty();
	// R4, the legs that follow a pull (balance.pull_walk): the arm by which the body is led through a walk yields as well, whatever the
	// answer's mode: led by the wrist, a person's arm goes out to the hand, and the clip's swinging arm held against it tore the grip off.
	const bool bPullLed = PullWalk.bActive && States.Now != ESandboxBodyState::GetUp;
	bool bChanged = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxBodyHold* Hold = nullptr;
		// The arm of a hand offered and taken is not answered: the hand helps (give_hand; the same rule in UpdateLimbClaims).
		const bool bHelped = Offer.bActive && Offer.bTaken && Side == Offer.Side;
		if ((bGettingUp || bPullLed) && !bHelped && LimbClaims.WouldHold(ArmLimbs[Side], ESandboxLimbUser::HoldAnswer))
		{
			for (const FSandboxBodyHold& Each : Sense.Holds)
			{
				if (Each.Bone == HeldChain[Side][0] || Each.Bone == HeldChain[Side][1] || Each.Bone == HeldChain[Side][2])
				{
					Hold = &Each;
					break;
				}
			}
		}
		const int32 Mode = FMath::RoundToInt32(Limits.ArmAnswer);
		// Mode 0 (switched off while an arm is held): the arm is let go as for a hold that ends.
		const int32 Answer = !Hold || Mode <= 0 ? 0 : bPullLed ? 1 : Mode == 2 ? 1 : Mode == 3 ? 2 : IsBraced() ? 2 : 1;
		const double Scale = Answer == 1 ? Limits.ArmYieldScale : Answer == 2 ? Limits.ArmPullScale : 1.0;
		if (Answer != HeldArmAnswer[Side] || Scale != HeldArmScale[Side])
		{
			bChanged = true;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the %s arm %s"), ElapsedS, Side == 0 ? TEXT("left") : TEXT("right"),
				Answer == 1 ? TEXT("yields to the hand that holds it") : Answer == 2 ? TEXT("is pulled in against the hand that holds it") : TEXT("is its own again"));
		}
		// The arm taken by a user that places it itself (a scenario's target, the fall's, the guard's): that user's target is the limb's
		// now, and the hold's answer drops its own without writing over it (the independent reading of the arbiter). Taken by a pose's user
		// (protection's lowering) or let go, the answer eases it back to the pose as before.
		const ESandboxLimbUser Holder = LimbClaims.Holder(ArmLimbs[Side]);
		const bool bTakenByPlacer = PlacesLimbItself(Holder);
		if (Answer == 0)
		{
			const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
			const bool bChest = Chest && Chest->IsValidBodyInstance();
			if (HeldArmAnswer[Side] != 0 && !bTakenByPlacer)
			{
				// Let go over a pose's blend: the clip's arm comes back, never in a step. From where it was placed, carried with the chest
				// until its weight has gone (let go from where the hand was, at that point of the world, it turned the upper arm's target
				// over by 150 degrees in a frame as a get-up given up for a drag went down under it: R10's struggle_phase_hold).
				PlaceHeldArm(Side, HeldArmPlaced[Side], 0.0);
				bHeldArmReleasing[Side] = bChest;
				if (bChest)
				{
					HeldArmReleaseInChest[Side] = Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(HeldArmPlaced[Side]);
				}
			}
			else if (bHeldArmReleasing[Side])
			{
				USandboxAnimInstance* Animation = AnimInstance();
				const int32 End = Mesh->GetBoneIndex(Hands[Side]);
				// Not once another user has placed the arm (a placer, a hand offered, a struggle).
				const bool bOthers = bTakenByPlacer || (Offer.bActive && Offer.bPlaced && Offer.Side == Side) || bStrugglePlaced[Side];
				if (!Animation || !bChest || bOthers || Animation->GetLimbWeight(End) <= 0.0)
				{
					bHeldArmReleasing[Side] = false;
				}
				else
				{
					Animation->MoveLimbTarget(End, Chest->GetUnrealWorldTransform().TransformPositionNoScale(HeldArmReleaseInChest[Side]), nullptr, nullptr, 0.0, 0.0);
				}
			}
		}
		else
		{
			bHeldArmReleasing[Side] = false;
		}
		if (Answer != 0)
		{
			FVector Target = Hold->PointCm;
			if (Answer == 1)
			{
				// Yield: after the hand that holds it, along its pull.
				Target += Hold->PullN.GetSafeNormal() * Limits.ArmReachCm;
				GetUpView.ArmYieldS += DeltaTime;
			}
			else
			{
				// Pull in: the hand toward its shoulder, the elbow bent; where, is worked out once as the pull-in begins and then held in
				// the chest's space (worked out anew each tick, the way from the shoulder to the holding point turned round as that point
				// passed the shoulder, and the arm's target jumped 160 degrees in a frame).
				const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
				const FTransform ChestNow = Chest && Chest->IsValidBodyInstance() ? Chest->GetUnrealWorldTransform() : FTransform::Identity;
				if (Answer != HeldArmAnswer[Side])
				{
					const FSandboxSensedBody* Shoulder = SenseBody(HeldChain[Side][2]);
					const FVector From = Shoulder && Shoulder->IsValidBodyInstance() ? Mesh->GetBoneLocation(HeldChain[Side][2]) : Hold->PointCm;
					HeldArmInChest[Side] = ChestNow.InverseTransformPositionNoScale(From + (Hold->PointCm - From).GetSafeNormal() * Limits.ArmPullInCm);
				}
				Target = ChestNow.TransformPositionNoScale(HeldArmInChest[Side]);
				GetUpView.ArmPullS += DeltaTime;
			}
			// The placed point follows the answer's point over arm_follow_s from where the hand was when the hold began, so that neither
			// the answer's start nor a change of answer (by state, as the body braces or not) moves the target in a step.
			if (HeldArmAnswer[Side] == 0)
			{
				const FSandboxSensedBody* HandBody = SenseBody(Hands[Side]);
				HeldArmPlaced[Side] = HandBody && HandBody->IsValidBodyInstance() ? HandBody->GetCOMPosition() : Target;
			}
			const double Follow = Limits.ArmFollowS > 0.0 ? FMath::Min(DeltaTime / Limits.ArmFollowS, 1.0) : 1.0;
			HeldArmPlaced[Side] += (Target - HeldArmPlaced[Side]) * Follow;
			if (HeldArmAnswer[Side] == 0)
			{
				// Taken in over a pose's blend, then moved where it follows (the blend is not begun again each tick); placed as R3's catch
				// places an arm, its pole chosen across the reach now and kept (a reach's fixed pole lay along the line to a hand that
				// dragged the wrist up and away, and the upper arm's target turned over by 138 degrees in a frame: struggle_phase_hold).
				bHeldArmReleasing[Side] = false;
				HeldArmPole[Side] = ArmPoleAcross(Side, Target);
				PlaceHeldArm(Side, HeldArmPlaced[Side], 1.0);
			}
			else if (USandboxAnimInstance* Animation = AnimInstance())
			{
				// Decision 392: the kept pole is carried with the reach, the part of it along the reach taken out every tick. (Kept where it
				// was chosen, it came onto the line of a reach that had turned far: a body on its knees dragged forward by the wrists, the
				// upper arm's target turned over by 160 degrees in a frame, getup_drag_wrists_crouch.)
				const FSandboxSensedBody* Upper = SenseBody(HeldChain[Side][2]);
				const FVector Shoulder = Upper && Upper->IsValidBodyInstance() ? Upper->GetUnrealWorldTransform().GetLocation() : Mesh->GetBoneLocation(HeldChain[Side][2]);
				const FVector Reach = Mesh->GetComponentTransform().InverseTransformVectorNoScale(HeldArmPlaced[Side] - Shoulder).GetSafeNormal();
				const FVector Carried = (HeldArmPole[Side] - Reach * (HeldArmPole[Side] | Reach)).GetSafeNormal();
				if (!Carried.IsNearlyZero() && !Reach.IsNearlyZero())
				{
					HeldArmPole[Side] = Carried;
					Animation->SetLimbBend(Mesh->GetBoneIndex(Hands[Side]), Carried, FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
				}
				Animation->MoveLimbTarget(Mesh->GetBoneIndex(Hands[Side]), HeldArmPlaced[Side], nullptr, nullptr, 0.0, 0.0);
			}
		}
		HeldArmAnswer[Side] = Answer;
		HeldArmScale[Side] = Scale;
	}
	if (bChanged)
	{
		PushTuningToControls();
	}
}

double USandboxBodyController::PelvisOverFloorCm() const
{
	const FSandboxSensedBody* PelvisNow = Mesh ? SenseBody(Tuning.Rig.Pelvis) : nullptr;
	return PelvisNow && PelvisNow->IsValidBodyInstance() ? PelvisNow->GetCOMPosition().Z - GetUpFloorZ() : 0.0;
}

void USandboxBodyController::TurnBackGetUp(ESandboxGiveUp Kind, double NearS, const FString& AtOnceWhy)
{
	FSandboxBehaviourView::FLowering& Lowering = BehaviourView.Lowerings.AddDefaulted_GetRef();
	Lowering.NearS = NearS;
	Lowering.DecidedS = ElapsedS;
	Lowering.FromClipS = ClipHold.TimeS;
	Lowering.For = Kind == ESandboxGiveUp::Offered ? TEXT("offer") : TEXT("afraid");
	// Back to where the attempt began, the pose it lay in. (Back to the clip's own start instead, a body that began sitting against
	// a chair, 0.97 s into its clip, was pulled toward where the clip lies, 40 cm off, lost and dropped: its head met the floor at
	// 3.1 m/s. Where it began sitting, the world's pull is let go slowly after it, behaviour.lower_release_s.)
	Lowering.ToClipS = GetUpView.Starts.IsValidIndex(GetUpRun.StartIndex) ? GetUpView.Starts[GetUpRun.StartIndex].TimeS : 0.0;
	Lowering.FromPelvisCm = PelvisOverFloorCm();
	GetUpRun.LowerKind = Kind;
	if (Tuning.Behaviour.LowerRate <= 0.0 || GetUpRun.bRolling || GetUpRun.Path.IsEmpty() || ClipHold.Path != GetUpRun.Path || ClipHold.TimeS <= Lowering.ToClipS + KINDA_SMALL_NUMBER)
	{
		// At once: in a roll (no clip to run back), or with no way to lower; the world's pull goes over behaviour.lower_release_s, as after any attempt turned back (UpdateCarry; getup.carry_release_s for a body that lies with getup.strict_release 2).
		GiveUpGetUp(Kind, AtOnceWhy);
		return;
	}
	GetUpRun.bLowering = true;
	GetUpRun.LowerToS = Lowering.ToClipS;
	GetUpRun.LowerFromRate = ClipHold.Rate;
	if (Kind == ESandboxGiveUp::Offered)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the get-up is turned back for the hand offered (the pelvis %.0f cm up): the clip runs back from %.2f s to %.2f s"),
			ElapsedS, Lowering.FromPelvisCm, ClipHold.TimeS, GetUpRun.LowerToS);
	}
	else
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the get-up is turned back (afraid %.2f, the player %.0f cm away): the clip runs back from %.2f s to %.2f s"),
			ElapsedS, BehaviourView.Fear, BehaviourView.ViewerLastCm, ClipHold.TimeS, GetUpRun.LowerToS);
	}
}

void USandboxBodyController::GiveUpGetUp(ESandboxGiveUp Kind, const FString& Reason)
{
	if (States.Now != ESandboxBodyState::GetUp)
	{
		return;
	}
	ReleaseTurnPalms(true);
	// getup.strict_release: a hit the get-up's flinch judged in this tick, which UpdateGetUp would take later in it, takes the pull now when
	// the attempt is given up in between (a leg's cover come due, an afraid give-up, a drag; the independent reading of the window).
	// (Not in a roll: a hit while it rolls has no authority to take, UpdateRoll.)
	if (Tuning.GetUp.StrictRelease > 0.5 && IsLed() && !GetUpRun.bRolling && Tuning.GetUp.CarryYieldNs > 0.0 && FlinchStartedS >= States.EnteredS && FlinchStartedS > CarryYieldSeenS)
	{
		CarryYieldSeenS = FlinchStartedS;
		TakeCarryByHit(FlinchImpulseNs.Size(), TEXT("as the attempt is given up"), FlinchBone);
	}
	++GetUpView.GivenUpBy[static_cast<int32>(Kind)];
	GetUpView.GivenUp = Reason;
	bGaveUpToCover = Kind == ESandboxGiveUp::Protect;
	// R10, step 8 in part: an attempt made for get_up and given up interrupts the command.
	InterruptCommand(TEXT("get-up given up"));
	// R10, step 5: a turned-back attempt ends here, lowered or not; its fall is watched for a second more, and an attempt given up afraid
	// is protected while it goes down.
	const bool bTurnedBack = Kind == ESandboxGiveUp::Afraid || Kind == ESandboxGiveUp::Offered;
	if (bTurnedBack || GetUpRun.bLowering)
	{
		if (BehaviourView.Lowerings.Num() > 0 && BehaviourView.Lowerings.Last().EndedS < 0.0)
		{
			BehaviourView.Lowerings.Last().EndedS = ElapsedS;
			BehaviourView.Lowerings.Last().Ended = bTurnedBack ? (GetUpRun.bLowering ? TEXT("lowered") : TEXT("at_once")) : Reason;
		}
		LoweringWatchUntilS = ElapsedS + 1.0;
		bAfraidGivenUp = Kind == ESandboxGiveUp::Afraid;
		bOfferedGivenUp = Kind == ESandboxGiveUp::Offered;
		GetUpRun.bLowering = false;
	}
	if (GetUpView.Starts.IsValidIndex(GetUpRun.StartIndex))
	{
		GetUpView.Starts[GetUpRun.StartIndex].EndedS = ElapsedS;
		GetUpView.Starts[GetUpRun.StartIndex].Ended = Reason;
	}
	// A roll given up is the roll's end too; the next roll goes the other way (StartRoll).
	if (GetUpRun.bRolling && GetUpView.Rolls.Num() > 0)
	{
		GetUpView.Rolls.Last().DurationS = ElapsedS - States.EnteredS;
		GetUpView.Rolls.Last().Ended = Reason;
	}
	// R10: an attempt given up afraid or to cover a struck place is no failure of its clip or its roll: the next attempt is not pushed off
	// them (found by the independent reading of 28 November: the matcher charged the clip that fit, and the next roll went the other way).
	const bool bClipFailed = !bTurnedBack && Kind != ESandboxGiveUp::Protect;
	if (bClipFailed)
	{
		GivenUpRollWay = GetUpRun.bRolling || GetUpRun.bRolled ? (GetUpRun.bRollToFront ? 1 : 0) : INDEX_NONE;
	}
	GetUpRun.bRolling = false;
	// An attempt given up in its roll had no clip: the clip given up before it keeps its penalty.
	if (!GetUpRun.Path.IsEmpty() && bClipFailed)
	{
		GivenUpClip = GetUpRun.Path;
	}
	ReleaseClipPose();
	// getup.give_up_lie_cm: a body still on the floor has nothing to fall from; the fall's pose would only fold it (its crouch drew
	// the knees of a body face down under it, and the cover tipped it over).
	if (Tuning.GetUp.GiveUpLieCm > 0.0)
	{
		const double PelvisCm = PelvisOverFloorCm();
		if (PelvisCm < Tuning.GetUp.GiveUpLieCm)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("the get-up is given up: %s; the pelvis %.0f cm over the floor"), *Reason, PelvisCm));
			return;
		}
	}
	EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the get-up is given up: %s"), *Reason));
}

void USandboxBodyController::UpdateGetUp(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateGetUp);
	if (States.Now != ESandboxBodyState::GetUp)
	{
		return;
	}
	if (!GetUpRun.bRolling && (bTurnPalm[0] || bTurnPalm[1]))
	{
		// (Decision 389: at once when the place has left the arm's reach, a body pressed down or pulled away as its clip begins.)
		if (ElapsedS >= TurnPalmReleaseAtS)
		{
			ReleaseTurnPalms();
		}
		else if (!TurnPalmsInReach())
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the turn lets its hand go at %.3f s (its place is out of the arm's reach)"), ElapsedS);
			ReleaseTurnPalms(true);
		}
	}
	if (GetUpRun.bRolling)
	{
		UpdateRoll(DeltaTime);
		return;
	}
	// Decision 202: the palms coming onto the tabletop before the clip (UpdateTablePalms).
	if (TableRun.bPalming)
	{
		return;
	}
	FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	const FSandboxClipPose* Clip = FindClip(GetUpRun.Path);
	if (!Body || !Body->IsValidBodyInstance() || !Clip || ClipHold.Path != GetUpRun.Path)
	{
		GiveUpGetUp(ESandboxGiveUp::NoClip, TEXT("its clip is gone"));
		return;
	}
	if (bHeldUp)
	{
		// R10, step 5: a body lowered by its clip run back that touches nothing hangs on the world's pull near the floor at the lowering's
		// end (the clip's start laid a few centimetres up by the fit to the floor): it is let down there, as lowered. One a hand holds up
		// is held up, as any get-up.
		if (GetUpRun.bLowering && Sense.Holds.Num() == 0)
		{
			GiveUpGetUp(GetUpRun.LowerKind, FString::Printf(TEXT("lowered back to %.2f s of its clip, where it hung on the world's pull"), ClipHold.TimeS));
			return;
		}
		GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
		return;
	}
	// Every get-up is led (the clip-following path went with R2's rest): one whose carry could not be made is given up, and the
	// body stays down (decision 17 fails the run that asked for it).
	if (bCarryBroken)
	{
		// Counted here too: a carry that broke in a roll given up before its clip leaves the next attempt to be given up before
		// UpdateCarry sees it in this state.
		CountLed(false);
		bGetUpBroken = true;
		UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *CarryBrokenReason);
		GiveUpGetUp(ESandboxGiveUp::NotLed, CarryBrokenReason);
		return;
	}
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	// Led, the world pulls every body toward the clip, and what it gives it would give against a blow too: a hit takes the pull in
	// proportion to its impulse (decision 20). Each hit is judged once.
	// (Every get-up that reaches this point is led: IsLed() holds below.)
	if (Limits.CarryYieldNs > 0.0 && FlinchStartedS >= States.EnteredS && FlinchStartedS > CarryYieldSeenS)
	{
		CarryYieldSeenS = FlinchStartedS;
		// How far the blow moves the struck body from where the carry has it, for a second (read only, in every mode).
		HitWatchBone = FlinchBone;
		HitWatchUntilS = ElapsedS + 1.0;
		// Decision 20: the hit takes authority in proportion to its impulse, all of it at carry_yield_ns, and the parts of a blow
		// add up; it comes back by getup.hit_back_s (UpdateCarry). No attempt is given up for it: the blow moves the body, and
		// the get-up's own rules decide what follows (thrown off its clip by lost_cm, standing still too long). (Before it, a hit of
		// carry_yield_ns gave the attempt up; getup.hit_by_impulse chose between the two until the audit of 28 November 2026.)
		TakeCarryByHit(FlinchImpulseNs.Size(), TEXT("while led"), FlinchBone);
	}
	// The muscles and the assist come up from nothing (MuscleScale, PushTuningToControls).
	const double Ease = GetUpEase();
	if (!GetUpRun.bEased)
	{
		PushTuningToControls();
		const bool bHitOver = IsHitOverInState();
		// After a roll the assist's ease runs from the clip's start (CarryEase), after the muscles' (an independent reader's find:
		// pushed until the muscles were up, the assist of the clip-following path stayed where the roll had left it, at 0).
		// Without a roll the two are the same number.
		GetUpRun.bEased = Ease >= 1.0 && CarryEase() >= 1.0 && bHitOver;
	}

	// The pelvis's assist is aimed at where the clip has the pelvis now, and the feet's at where it has the feet:
	// a clip brings the feet under the body while the hands carry it, and feet that the floor's friction kept where
	// they were left the body leaning like a plank from feet half a metre behind it.
	FTransform Goal = Clip->PelvisAt(ClipHold.TimeS) * GetUpRun.Frame;
	Goal.SetScale3D(FVector::OneVector);
	// R2, step 10 (getup.fit_floor): the reference raised or lowered so that what the recording has on its floor lies on it with this
	// body's shapes, followed over fit_ease_s.
	if (Limits.FitFloor > 0.0)
	{
		const double Wanted = Limits.FitFloor * FitAtCm(ClipHold.TimeS);
		GetUpRun.FitCm = Limits.FitEaseS > 0.0 ? GetUpRun.FitCm + (Wanted - GetUpRun.FitCm) * FMath::Min(DeltaTime / Limits.FitEaseS, 1.0) : Wanted;
		Goal.AddToTranslation(FVector(0.0, 0.0, GetUpRun.FitCm));
		if (GetUpView.Starts.IsValidIndex(GetUpRun.StartIndex))
		{
			FSandboxGetUpStart& Start = GetUpView.Starts[GetUpRun.StartIndex];
			Start.FitMinCm = FMath::Min(Start.FitMinCm, GetUpRun.FitCm);
			Start.FitMaxCm = FMath::Max(Start.FitMaxCm, GetUpRun.FitCm);
		}
	}
	Pelvis->Target = Goal;
	SetAssistTarget(*Pelvis);
	for (FAssist& Assist : Assists)
	{
		FTransform InClip;
		if (Assist.Slot == EAssistSlot::Feet && Clip->BodyAt(Assist.Bone, ClipHold.TimeS, InClip))
		{
			Assist.Target = InClip * GetUpRun.Frame;
			if (Limits.FitFloor > 0.0)
			{
				Assist.Target.AddToTranslation(FVector(0.0, 0.0, GetUpRun.FitCm));
			}
			Assist.Target.SetScale3D(FVector::OneVector);
			SetAssistTarget(Assist);
		}
	}

	const FTransform Now = Body->GetUnrealWorldTransform();
	const double LagCm = FVector::Dist(Now.GetLocation(), Goal.GetLocation());
	if (LagCm > (GetUpRun.bOverSurface ? Limits.OverLostCm : Limits.LostCm))
	{
		GiveUpGetUp(ESandboxGiveUp::Lost, FString::Printf(TEXT("the pelvis is %.0f cm from where the clip has it"), LagCm));
		return;
	}
	// R10, step 5 (behaviour.stay_down): turned back, the clip runs back to where the attempt began at lower_rate of its pace, led as it
	// rose (the body is lowered, not dropped), and the attempt is then given up. A hit acts on it as on any get-up above (decision 20, and
	// the lost pelvis); a press or a hold takes the world's pull away in proportion (UpdateCarry) but does not slow the clip's way back,
	// and a hold that drags gives it up (UpdateDrag). Bounded by getup.wait_s as a waiting clip is.
	if (GetUpRun.bLowering)
	{
		if (BehaviourView.Lowerings.Num() > 0 && Limits.WaitS > 0.0 && ElapsedS - BehaviourView.Lowerings.Last().DecidedS > Limits.WaitS)
		{
			GiveUpGetUp(GetUpRun.LowerKind, FString::Printf(TEXT("lowered for %.1f s without reaching where it began"), ElapsedS - BehaviourView.Lowerings.Last().DecidedS));
			return;
		}
		// From the pace it had to its pace back, over lower_turn_s (the reference slows, stops and turns, never reversed in one frame).
		const double TurnShare = Tuning.Behaviour.LowerTurnS > 0.0 && BehaviourView.Lowerings.Num() > 0 ?
			FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ElapsedS - BehaviourView.Lowerings.Last().DecidedS) / Tuning.Behaviour.LowerTurnS, 0.0, 1.0)) : 1.0;
		// The pace back is bounded so that the clip's pelvis comes down no faster than lower_max_mps (where the recording rose fast).
		double BackRate = Limits.Rate * Tuning.Behaviour.LowerRate;
		if (Tuning.Behaviour.LowerMaxMps > 0.0 && ClipHold.TimeS > 0.05)
		{
			const double ClipRiseCmPerS = (Clip->PelvisAt(ClipHold.TimeS).GetLocation().Z - Clip->PelvisAt(ClipHold.TimeS - 0.05).GetLocation().Z) / 0.05;
			if (ClipRiseCmPerS > 1.0)
			{
				BackRate = FMath::Min(BackRate, Tuning.Behaviour.LowerMaxMps * 100.0 / ClipRiseCmPerS);
			}
		}
		ClipHold.Rate = FMath::Lerp(GetUpRun.LowerFromRate, -BackRate, TurnShare);
		// Down to the clip's start: from there the muscles take it down. (Ended once the chest was 25 or 35 cm over the floor instead,
		// the head of a body let go kneeling came down at 1.4 to 1.8 m/s; by the pelvis's height, at 2.0 to 2.9: decision 59; the value
		// behaviour.lower_end_cm went in the audit of 28 November 2026.) The chest's height is read for the log only.
		const FSandboxSensedBody* ChestNow = SenseBody(Tuning.Rig.Chest);
		const double ChestUpCm = ChestNow && ChestNow->IsValidBodyInstance() ? ChestNow->GetCOMPosition().Z - GetUpFloorZ() : TNumericLimits<double>::Max();
		if (ClipHold.TimeS <= GetUpRun.LowerToS + KINDA_SMALL_NUMBER)
		{
			GiveUpGetUp(GetUpRun.LowerKind, GetUpRun.LowerKind == ESandboxGiveUp::Offered ?
				FString::Printf(TEXT("lowered back to %.2f s of its clip, the chest %.0f cm up, for the hand offered"), ClipHold.TimeS, ChestUpCm) :
				FString::Printf(TEXT("lowered back to %.2f s of its clip, the chest %.0f cm up, afraid (%.2f) with the player %.0f cm away"),
					ClipHold.TimeS, ChestUpCm, BehaviourView.Fear, BehaviourView.ViewerLastCm));
		}
		return;
	}
	// How far each foot is from where the clip has it (for the log and the reasons; a led body is brought to the clip, feet and all,
	// and the clip is not laid over where the body happens to be).
	double FootLagCm[2] = { 0.0, 0.0 };
	for (const FAssist& Assist : Assists)
	{
		const FSandboxSensedBody* Foot = Assist.Slot == EAssistSlot::Feet && Assist.Side >= 0 ? SenseBody(Assist.Bone) : nullptr;
		if (Foot && Foot->IsValidBodyInstance())
		{
			FootLagCm[Assist.Side] = (Foot->GetUnrealWorldTransform().GetLocation() - Assist.Target.GetLocation()).Size();
		}
	}
	// What presses on the body is the force felt in every frame of the last moments from other simulated bodies, as for a held push
	// (FeelFrame). Pressed down harder than it will push against (getup.hold_force_n), the body does not go on: its clip waits,
	// below, and the attempt is given up when it has waited too long.
	const double PressedN = SustainedN.Size();
	// Decision 14: led, the clip's pace goes down in proportion to the press and the holds together, to a stop at hold_force_n; down at
	// once, back by the release's clock, so that a hand that pulls is felt in the frame it pulls in.
	const double PaceForceN = HoldPaceForceN();
	{
		const double Span = Limits.HoldForceN - Limits.HoldSlowFromN;
		const double Wanted = Limits.HoldForceN > 0.0 && Span > 0.0 ? 1.0 - FMath::Clamp((PaceForceN - Limits.HoldSlowFromN) / Span, 0.0, 1.0) : 1.0;
		HoldPace = Wanted < HoldPace || Limits.CarryReleaseS <= 0.0 ? Wanted : FMath::Min(Wanted, HoldPace + DeltaTime / Limits.CarryReleaseS);
		GetUpView.PaceMin = FMath::Min(GetUpView.PaceMin, HoldPace);
	}
	// A press of hold_force_n holds the body down whatever share of it slows the clip (getup.hold_press_pace), as before.
	const bool bHeldDown = Limits.HoldForceN > 0.0 && (HoldPace <= 0.0 || SustainedContactN.Size() >= Limits.HoldForceN);
	GetUpView.PressedMaxN = FMath::Max(GetUpView.PressedMaxN, PressedN);
	// How long and how hard a hand held the body while it got up (read only).
	MeasureGetUpHolds(DeltaTime);
	MeasureGetUpShape(Now, Ease, DeltaTime);
	// A line of the log four times a second: where the body is against the clip.
	if (FMath::FloorToInt32(ElapsedS * 4.0) != FMath::FloorToInt32((ElapsedS - DeltaTime) * 4.0))
	{
		const FVector Off = Now.GetLocation() - Goal.GetLocation();
		const FVector Leans = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		UE_LOG(LogSandbox, Display, TEXT("Body controller: getting up at %.2f s: clip %.2f s, pelvis %.0f cm off (%.0f, %.0f, %.0f) at %.0f cm up, turned %.0f deg from the clip's, feet %.0f and %.0f cm off, floor on feet %.0f and %.0f N, assist %.2f"),
			ElapsedS, ClipHold.TimeS, LagCm, Off.X, Off.Y, Off.Z, Now.GetLocation().Z - LastSupportHeightCm,
			FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Leans.Z, -1.0, 1.0))), FootLagCm[0], FootLagCm[1],
			Sense.Balance.bValid ? Sense.Balance.FootForceN[0] : 0.0, Sense.Balance.bValid ? Sense.Balance.FootForceN[1] : 0.0, AssistLoad.ForceShare);
		if (Carry.GetShare() > 0.0)
		{
			FVector NetN;
			const double SumN = Carry.LoadN(CarrySettings(), Carry.GetShare(), &NetN);
			UE_LOG(LogSandbox, Display, TEXT("Body controller: led at %.2f s: the world gives %.0f N in all, net (%.0f, %.0f, %.0f) of a weight of %.0f N; hardest: %s"),
				ElapsedS, SumN, NetN.X, NetN.Y, NetN.Z, WeightN, *Carry.Describe(CarrySettings(), Carry.GetShare(), 4));
		}
	}
	// Led, the clip runs at its own rate and stops at the time by which it stands: the body is brought along, and a body that cannot
	// be (something is in the way) is told by the pelvis's distance above. The clip stops while the muscles come up, at its end, while
	// the trunk rises from a tabletop and for a press that holds it down; holds slow it (HoldPace).
	const bool bThrough = ClipHold.TimeS >= FMath::Min(Limits.EndS, Clip->GetLengthS()) - KINDA_SMALL_NUMBER;
	// (Decision 202, the push from a tabletop: and while the trunk rises from it.)
	const bool bPushing = GetUpRun.bTablePush && ClipHold.CrossShare < 1.0;
	// (Decision 209: after the push from a tabletop, its own pace: at the get-up's, the knees stayed bent long after the body left the table.)
	const double OwnRate = GetUpRun.bTablePush ? Limits.TableRate : Limits.Rate;
	ClipHold.Rate = Ease < 1.0 || bHeldDown || bThrough || bPushing ? 0.0 : OwnRate * HoldPace;
	// getup.lag_pace (C49): the clip goes no faster than a body that lags its pelvis's tilt can follow (the tilt as the log's line
	// above reads it).
	// Only in the attempt's first getup.lag_pace_s (a body that cannot follow is not kept from the waits that give it up).
	if (Tuning.GetUp.LagPace > 0.5 && ClipHold.Rate > 0.0 && Tuning.GetUp.LagPaceToDeg > Tuning.GetUp.LagPaceFromDeg &&
		ElapsedS - GetUpRun.ClipStartedS < Tuning.GetUp.LagPaceS)
	{
		// Fixed: the window's end the slowing fades over (a pace that came back in a tick would jump every target's speed).
		constexpr double LagPaceFadeS = 0.5;
		const double Since = ElapsedS - GetUpRun.ClipStartedS;
		const double Fade = 1.0 - FMath::SmoothStep(0.0, 1.0, (Since - (Tuning.GetUp.LagPaceS - LagPaceFadeS)) / LagPaceFadeS);
		const FVector Leans = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Leans.Z, -1.0, 1.0)));
		const double Behind = FMath::SmoothStep(0.0, 1.0, (TiltDeg - Tuning.GetUp.LagPaceFromDeg) / (Tuning.GetUp.LagPaceToDeg - Tuning.GetUp.LagPaceFromDeg));
		ClipHold.Rate *= FMath::Lerp(1.0, Tuning.GetUp.LagPaceMin, Behind * Fade);
	}
	// The owner on the rise's film (5 December 2026: "the rise onto the feet at the end faster: after a slow rise he quickly shifts
	// his feet, the contrast in speed is plain"): over the clip's last life.rise_end_s the clip runs life.rise_end_rate times
	// faster, the pelvis's rise still held by life.rise_pace_rise_mps below.
	if (Tuning.Life.RiseEndRate > 1.0 && Tuning.Life.RiseEndS > 0.0 && ClipHold.Rate > 0.0)
	{
		// Fixed: the stretch of the clip the quicker pace comes in over, so that no target's speed jumps.
		constexpr double EndInS = 0.25;
		const double FromEndS = FMath::Min(Limits.EndS, Clip->GetLengthS()) - Tuning.Life.RiseEndS;
		const double In = FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ClipHold.TimeS - FromEndS) / EndInS, 0.0, 1.0));
		ClipHold.Rate *= FMath::Lerp(1.0, Tuning.Life.RiseEndRate, In);
	}
	// Audit 10 (life.rise_pace): no faster than a man of his age comes up: by how fast the clip's pelvis rises and its feet move.
	if (Tuning.Life.RisePace > 0.5 && ClipHold.Rate > 0.0)
	{
		// Fixed: the stretch of the clip its speed is read over.
		constexpr double AheadS = 0.05;
		const double FromS = ClipHold.TimeS;
		const double ToS = FMath::Min(FromS + AheadS, FMath::Min(Limits.EndS, Clip->GetLengthS()));
		if (ToS > FromS + KINDA_SMALL_NUMBER)
		{
			const double RiseCmPerS = FMath::Max((Clip->PelvisAt(ToS).GetLocation().Z - Clip->PelvisAt(FromS).GetLocation().Z) / (ToS - FromS), 0.0);
			double FootCmPerS = 0.0;
			for (const FName Foot : { Tuning.Rig.FootLeft, Tuning.Rig.FootRight })
			{
				FTransform From;
				FTransform To;
				if (Clip->BodyAt(Foot, FromS, From) && Clip->BodyAt(Foot, ToS, To))
				{
					FootCmPerS = FMath::Max(FootCmPerS, FVector::Dist(From.GetLocation(), To.GetLocation()) / (ToS - FromS));
				}
			}
			double Scale = 1.0;
			if (Tuning.Life.RisePaceRiseMps > 0.0 && RiseCmPerS * ClipHold.Rate > Tuning.Life.RisePaceRiseMps * 100.0)
			{
				Scale = Tuning.Life.RisePaceRiseMps * 100.0 / (RiseCmPerS * ClipHold.Rate);
			}
			if (Tuning.Life.RisePaceFootMps > 0.0 && FootCmPerS * ClipHold.Rate * Scale > Tuning.Life.RisePaceFootMps * 100.0)
			{
				Scale = Tuning.Life.RisePaceFootMps * 100.0 / (FootCmPerS * ClipHold.Rate);
			}
			Scale = FMath::Max(Scale, Tuning.Life.RisePaceMin);
			if (Scale < 1.0)
			{
				ClipHold.Rate *= Scale;
				BehaviourView.RisePaceS += DeltaTime;
				BehaviourView.RisePaceLeast = FMath::Min(BehaviourView.RisePaceLeast, Scale);
			}
		}
	}
	// Audit 10 (life.rise_hit): struck, the rise stops where it is for a moment and goes on.
	if (RiseHitS >= 0.0)
	{
		// The clip is not stopped in a tick (RiseHitStopInS): a pose that ran at its pace and stands still the next tick is a jump of
		// every target's speed.
		const double StopInS = RiseHitStopInS;
		const double Since = ElapsedS - RiseHitS;
		const double PauseS = Tuning.Life.RiseHitPauseS;
		const double BackS = Tuning.Life.RiseHitBackS;
		const double Pace = Since < StopInS ? 1.0 - Since / StopInS : Since < StopInS + PauseS ? 0.0 :
			BackS > 0.0 ? FMath::SmoothStep(0.0, 1.0, (Since - StopInS - PauseS) / BackS) : 1.0;
		RiseHitPace = Pace;
		if (Since >= StopInS + PauseS + BackS)
		{
			RiseHitS = -1.0;
			RiseHitPace = 1.0;
		}
		else if (ClipHold.Rate > 0.0)
		{
			ClipHold.Rate *= Pace;
			BehaviourView.RiseHitHeldS += DeltaTime;
		}
	}
	// R10, step 8 in part: a lowering ended by get_up turns up again over lower_turn_s; a clip held still (pressed down, through its end)
	// stays still, and the way back never goes below where the attempt began (the independent reading of the fixes).
	if (GetUpRun.RaiseFromS >= 0.0)
	{
		if (ClipHold.Rate <= 0.0)
		{
			GetUpRun.RaiseFromS = -1.0;
		}
		else
		{
			const double RaiseShare = Tuning.Behaviour.LowerTurnS > 0.0 ? FMath::Clamp((ElapsedS - GetUpRun.RaiseFromS) / Tuning.Behaviour.LowerTurnS, 0.0, 1.0) : 1.0;
			ClipHold.Rate = FMath::Lerp(GetUpRun.RaiseFromRate, ClipHold.Rate, FMath::SmoothStep(0.0, 1.0, RaiseShare));
			if (ClipHold.Rate < 0.0 && ClipHold.TimeS <= GetUpRun.LowerToS + KINDA_SMALL_NUMBER)
			{
				ClipHold.Rate = 0.0;
			}
			if (RaiseShare >= 1.0)
			{
				GetUpRun.RaiseFromS = -1.0;
			}
		}
	}
	if (FMath::Abs(ClipHold.Rate) < 0.1 * Limits.Rate)
	{
		GetUpView.PausedS += DeltaTime;
		(Ease < 1.0 ? GetUpView.PausedEaseS : bThrough ? GetUpView.PausedEndS : GetUpView.PausedBehindS) += DeltaTime;
	}
	// A clip slowed by a hold to under a tenth of its pace (decision 14) reads as a pause and is bounded as one: held this
	// slow for stall_s, the attempt is given up as one held down. (Without it a pace just above 0 crept on for tens of seconds,
	// neither stalled nor waiting.)
	const bool bCrawling = !bThrough && Ease >= 1.0 && HoldPace < 0.1;
	if (Ease >= 1.0 && (bHeldDown || bCrawling) && !bThrough)
	{
		GetUpView.BehindHeldS += bHeldDown || bCrawling ? DeltaTime : 0.0;
	}
	if (Ease >= 1.0 && (bHeldDown || bThrough || bCrawling))
	{
		GetUpRun.StallS += DeltaTime;
		GetUpRun.WaitedS += DeltaTime;
		GetUpView.StallS = GetUpRun.WaitedS;
		if (PressedN <= 0.0)
		{
			GetUpRun.FreeWaitS += DeltaTime;
		}
	}
	else
	{
		GetUpRun.StallS = 0.0;
	}
	if (bThrough)
	{
		const FVector Up = (Now.GetRotation() * Goal.GetRotation().Inverse()).RotateVector(FVector::UpVector);
		const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z, -1.0, 1.0)));
		const bool bOnFeet = Sense.Balance.bValid && Sense.Balance.FootForceN[0] > 0.0 && Sense.Balance.FootForceN[1] > 0.0;
		// (getup.stood_one_foot_s: upright at the clip's end on one foot that carries the weight, the other off the floor (caught on a
		// chair's rail, or set down short), for that long: it has stood, and the standing body's own step sets the other foot down,
		// rather than the attempt given up and the upright body let fall.)
		// (For that long without a break, upright and one foot carrying the weight: not one frame's bounce after a wait; the fifth reading.)
		const bool bOneFootNow = Tuning.GetUp.StoodOneFootS > 0.0 && Sense.Balance.bValid && !bHeldDown && TiltDeg <= Limits.UprightDeg &&
			FMath::Max(Sense.Balance.FootForceN[0], Sense.Balance.FootForceN[1]) >= Tuning.GetUp.StoodOneFootShare * WeightN;
		GetUpRun.OneFootS = bOneFootNow ? GetUpRun.OneFootS + DeltaTime : 0.0;
		const bool bOnOneFoot = bOneFootNow && GetUpRun.OneFootS >= Tuning.GetUp.StoodOneFootS - KINDA_SMALL_NUMBER;
		// Decision 388: an upright body that has waited out getup.stall_s at its clip's end with one foot under more than half its
		// weight has stood. (The world's pull, which never comes down while the clip waits, carried 0.4 of the weight and the other
		// foot touched the floor without load: neither both feet nor one foot with stood_one_foot_share, so after 3 s the attempt was
		// given up and a body that stood upright fell, struggle_phase_hit.) Half the weight, fixed: it says "on its feet, not hanging".
		constexpr double WaitedOutShare = 0.5;
		const bool bWaitedOut = GetUpRun.StallS > Limits.StallS && Sense.Balance.bValid && !bCrawling &&
			FMath::Max(Sense.Balance.FootForceN[0], Sense.Balance.FootForceN[1]) >= WaitedOutShare * WeightN;
		if (!bHeldDown && TiltDeg <= Limits.UprightDeg && (bOnFeet || bOnOneFoot || bWaitedOut))
		{
			++GetUpView.Successes;
			GetUpView.DurationS = ElapsedS - GetUpView.StartedS;
			if (GetUpView.Starts.IsValidIndex(GetUpRun.StartIndex))
			{
				GetUpView.Starts[GetUpRun.StartIndex].EndedS = ElapsedS;
				GetUpView.Starts[GetUpRun.StartIndex].Ended = TEXT("stood");
			}
			GivenUpClip.Reset();
			GivenUpRollWay = INDEX_NONE;
			ReleaseClipPose();
			EnterState(ESandboxBodyState::Standing, FString::Printf(TEXT("got up in %.2f s%s"), GetUpView.DurationS,
				bOnFeet || bOnOneFoot ? TEXT("") : TEXT("; upright on one foot when the wait at the clip's end ran out")));
			return;
		}
	}
	if (GetUpRun.StallS > Limits.StallS)
	{
		if (bHeldDown || bCrawling)
		{
			GiveUpGetUp(ESandboxGiveUp::HeldDown, FString::Printf(TEXT("held down with %.0f N for %.1f s, at %.2f s of the clip"), FMath::Max(PaceForceN, SustainedContactN.Size()), GetUpRun.StallS, ClipHold.TimeS));
			return;
		}
		GiveUpGetUp(ESandboxGiveUp::Waited, FString::Printf(TEXT("the clip stood at %.2f s for %.1f s waiting for the body (pelvis %.0f cm, feet %.0f and %.0f cm from it)"),
			ClipHold.TimeS, GetUpRun.StallS, LagCm, FootLagCm[0], FootLagCm[1]));
		return;
	}
	// A clip that moves on by a frame now and then never stands still that long, and the body holds one pose for as
	// long as it does (13 s, with its back under a table's edge). All its waiting with nothing pressing on the body is
	// bounded too (getup.wait_s); a body that a hand slows is not hurried by this.
	if (Limits.WaitS > 0.0 && GetUpRun.FreeWaitS > Limits.WaitS)
	{
		GiveUpGetUp(ESandboxGiveUp::Waited, FString::Printf(TEXT("the clip waited %.1f s in all for the body and is at %.2f s (pelvis %.0f cm, feet %.0f and %.0f cm from it)"),
			GetUpRun.FreeWaitS, ClipHold.TimeS, LagCm, FootLagCm[0], FootLagCm[1]));
	}
}

FSandboxCarrySettings USandboxBodyController::CarrySettings() const
{
	FSandboxCarrySettings Settings;
	if (bOwnLead)
	{
		// A lead the body began by itself (a pull's walk) has its own springs and caps.
		Settings.LinearNPerMPerKg = Tuning.Balance.OwnLeadCarryNPerMPerKg;
		Settings.AngularNmPerRadPerKg = Tuning.Balance.OwnLeadCarryNmPerRadPerKg;
		Settings.DampingS = Tuning.Balance.OwnLeadCarryDampingS;
		Settings.MaxWeights = Tuning.Balance.OwnLeadCarryMaxWeights;
		Settings.MaxUpWeights = Tuning.Balance.OwnLeadCarryMaxUpWeights;
		Settings.MaxNmPerKg = Tuning.Balance.OwnLeadCarryMaxNmPerKg;
		return Settings;
	}
	Settings.LinearNPerMPerKg = Tuning.GetUp.CarryNPerMPerKg;
	Settings.AngularNmPerRadPerKg = Tuning.GetUp.CarryNmPerRadPerKg;
	Settings.DampingS = Tuning.GetUp.CarryDampingS;
	Settings.MaxWeights = Tuning.GetUp.CarryMaxWeights;
	Settings.MaxUpWeights = Tuning.GetUp.CarryMaxUpWeights;
	Settings.MaxNmPerKg = Tuning.GetUp.CarryMaxNmPerKg;
	// The caps stay whole under a press (CapShare 1); only the springs' share goes down with it. With the caps taken down as well,
	// 2 bodies of 50 stood under a press of 300 N (15 without, 13 before the led get-up) and one hand still did not hold.
	return Settings;
}

void USandboxBodyController::CountLed(bool bLed)
{
	// Decision 17: every attempt that asked for the led get-up is counted, once, as led or not, with the reason. Read only.
	if (!GetUpRun.bCarryAsked || GetUpRun.bLedCounted)
	{
		return;
	}
	GetUpRun.bLedCounted = true;
	if (bLed)
	{
		++GetUpView.LedAttempts;
		return;
	}
	++GetUpView.NotLedAttempts;
	GetUpView.NotLed = CarryBrokenReason;
	UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up at %.2f s cannot be led: %s; it is given up and the body stays down"),
		ElapsedS, *GetUpView.NotLed);
}

void USandboxBodyController::MeasureGetUpHolds(double DeltaTime)
{
	if (Sense.Holds.Num() > 0)
	{
		GetUpView.HeldS += DeltaTime;
		for (const FSandboxBodyHold& Hold : Sense.Holds)
		{
			GetUpView.HoldMaxN = FMath::Max(GetUpView.HoldMaxN, Hold.ForceN);
		}
	}
}

bool USandboxBodyController::IsHitOverInState() const
{
	return FlinchStartedS < States.EnteredS || ElapsedS - FlinchStartedS >= Tuning.Reactions.FlinchRecoveryS;
}

void USandboxBodyController::BeginAttemptHolds()
{
	HoldPace = 1.0;
	HitFree = 1.0;
	LiftFree = 1.0;
	for (double& Kept : CarryBodyFree)
	{
		Kept = 1.0;
	}
	// (L4: and what a hit freed of each part, getup.hit_frees_part.)
	for (double& Kept : CarryHitFree)
	{
		Kept = 1.0;
	}
	ClearGiveUpMarks();
}

void USandboxBodyController::ClearGiveUpMarks()
{
	// getup.strict_release: the marks of an attempt given up afraid or to cover a place belong to the fall from it. Cleared otherwise only
	// by UpdateStayDown, before a get-up begins in the tick: an attempt begun and given up in one tick for another reason was then taken
	// for one given up afraid (its release over lower_release_s, the protective pose, the covers of a body going down; the audit's reader).
	if (Tuning.GetUp.StrictRelease > 0.5)
	{
		bAfraidGivenUp = false;
		bOfferedGivenUp = false;
		bProtectGivenUp = false;
	}
}

void USandboxBodyController::TakeCarryByHit(double ImpulseNs, const TCHAR* When, FName StruckBone)
{
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	if (Limits.CarryYieldNs <= 0.0)
	{
		return;
	}
	// L4's half while getting up (getup.hit_frees_part): the struck body and its neighbours are let go of the world's pull at once and
	// whole, on every way a hit takes the pull (while led, as an attempt is given up, as it is given up to cover the struck place).
	const int32 Struck = Limits.HitFreesPart > 0.5 && !StruckBone.IsNone() ? Carry.IndexOf(StruckBone) : INDEX_NONE;
	if (Struck != INDEX_NONE)
	{
		if (CarryHitFree.Num() != Carry.Num())
		{
			CarryHitFree.Init(1.0, Carry.Num());
		}
		// The struck body, then getup.hit_frees_links steps of the carry's tree from it (its parent and children, theirs, ...).
		const TArray<int32>& Parents = Carry.GetParents();
		TArray<bool, TInlineAllocator<32>> Freed;
		Freed.Init(false, Carry.Num());
		Freed[Struck] = true;
		for (int32 Step = 0; Step < FMath::RoundToInt32(Limits.HitFreesLinks); ++Step)
		{
			TArray<bool, TInlineAllocator<32>> Next = Freed;
			for (int32 Index = 0; Index < Carry.Num(); ++Index)
			{
				const int32 Parent = Parents.IsValidIndex(Index) ? Parents[Index] : INDEX_NONE;
				if (Parent != INDEX_NONE && Parent < Carry.Num() && (Freed[Index] || Freed[Parent]))
				{
					Next[Index] = true;
					Next[Parent] = true;
				}
			}
			Freed = Next;
		}
		// Whole from getup.hit_frees_full_ns, in proportion below it (a hand that closes on the trunk is felt as hits of a few N*s).
		const double Kept = Limits.HitFreesFullNs > 0.0 ? 1.0 - FMath::Clamp(ImpulseNs / Limits.HitFreesFullNs, 0.0, 1.0) : 0.0;
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			if (Freed[Index])
			{
				CarryHitFree[Index] = FMath::Min(CarryHitFree[Index], Kept);
			}
		}
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the struck %s and the bodies next to it are let go of the world's pull at %.3f s"), *StruckBone.ToString(), ElapsedS);
	}
	// What a hit takes beyond the whole share is owed (decision 34): the share stays at 0 until its clock has given that much back (a
	// blow of 200 N*s keeps the world off for 2.3 times hit_back_s). At most ten shares are owed.
	constexpr double MostOwed = -10.0;
	HitFree = FMath::Max(HitFree - ImpulseNs / Limits.CarryYieldNs, MostOwed);
	// The get-up's figure counts the hits of a get-up, not those of the fade after it (getup.strict_release).
	if (IsLed())
	{
		GetUpView.HitFreeMin = FMath::Min(GetUpView.HitFreeMin, FMath::Max(HitFree, 0.0));
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s %s leaves %.2f of the world's pull (%.2f)"), ImpulseNs, When, FMath::Max(HitFree, 0.0), HitFree);
}

void USandboxBodyController::UpdateCarry(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateCarry);
	// Decision 243's trial: a clip asked for from outside that leads the standing body (SetClipPose with a lead).
	const bool bClipLed = IsClipLed();
	// R4 after decision 248 (balance.clip_lead_assist_off): the assist let go as a lead begins and given back as it ends, in the tick it does
	// (a lead's end by its release or a hit also pushes them as it stands the body anew, EnterState).
	if (IsClipLedAssistOff() != bAssistLetForLead)
	{
		bAssistLetForLead = IsClipLedAssistOff();
		PushTuningToControls();
	}
	bool bLed = IsLed() || bClipLed;
	if (bLed && !Carry.IsCreated())
	{
		FString Error;
		if (!Carry.Create(Control, Mesh, Error))
		{
			bCarryBroken = true;
			CarryBrokenReason = FString::Printf(TEXT("the carry's springs could not be made: %s"), *Error);
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: the get-up is not led: %s"), *Error);
			bLed = false;
		}
	}
	// Audit 10 (getup.carry_step_mps): what counts as a step of a target, and how many there were.
	Carry.SetStepLimit(Tuning.GetUp.CarryStepMps * 100.0);
	BehaviourView.CarrySteps = Carry.GetSteps();
	if (States.Now == ESandboxBodyState::GetUp)
	{
		CountLed(bLed);
	}
	if (!bLed && CarryShare <= 0.0)
	{
		// Nothing is carried and nothing fades: a run that never got up does nothing here.
		bCarryAimed = false;
		return;
	}
	if (bCarryBroken)
	{
		return;
	}
	// Decision 274 (balance.clip_lead_finish): a lead that finishes its step after a hit is dropped as the clip sets that foot down, or at the
	// longest.
	if (bClipLed && ClipLead.FinishSide != INDEX_NONE && !ClipLead.bFinishToStop)
	{
		const int32 Swinging = ClipSwingingFoot();
		if (Swinging != ClipLead.FinishSide || ElapsedS >= ClipLead.FinishUntilS - 1.0e-6)
		{
			DropClipLead(Swinging != ClipLead.FinishSide ? FString(TEXT("the step the hit found is finished")) : FString(TEXT("the step the hit found took too long")));
			return;
		}
	}
	const FSandboxClipPose* Clip = bClipLed ? FindClip(ClipLead.Path) : bLed ? FindClip(GetUpRun.Path) : nullptr;
	if (Clip && bClipLed)
	{
		if (!bCarryAimed)
		{
			Carry.ForgetTargets();
		}
		// Decision 244's trial (balance.clip_lead_anchor_s): a foot the clip sets down is where the body's foot came down. The clip's frame
		// is moved along the floor, over anchor_s, by how far the body's foot is from the clip's as the clip plants it, so that the pelvis is
		// led over the foot that stands and not away from it (led as laid, the foot that bore the weight slid while the body went on). The
		// first lead's feet are where it was laid; a lead that goes on from another anchors to the foot it begins on.
		if (Tuning.Balance.ClipLeadAnchorS > 0.0 || Tuning.Balance.ClipLeadFeetHeld > 0.5 || Tuning.Balance.ClipLeadFootIk > 0.5 ||
			LeadValues().FeetOwn > 0.5)
		{
			const FName FootBones[2] = { Tuning.Rig.FootLeft, Tuning.Rig.FootRight };
			const double BackS = 1.0 / 30.0;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FTransform Now;
				FTransform Before;
				const FSandboxSensedBody* Foot = SenseBody(FootBones[Side]);
				if (!Foot || !Clip->ReachedBodyAt(FootBones[Side], ClipHold.TimeS, Now) ||
					!Clip->ReachedBodyAt(FootBones[Side], FMath::Max(ClipHold.TimeS - BackS, 0.0), Before))
				{
					continue;
				}
				const double SpeedMps = FVector::Dist2D(Now.GetLocation(), Before.GetLocation()) * ClipLead.Scale * 0.01 / BackS;
				const bool bPlanted = SpeedMps < Tuning.Balance.ClipLeadPlantMps;
				// (balance.clip_lead_feet_held) The assist's foot is anchored where the body's foot is as the clip sets it down, and at the lead's start.
				if (bPlanted && (!ClipLead.bPlantsSeen || !ClipLead.bPlanted[Side]) && Tuning.Balance.ClipLeadFeetHeld > 0.5)
				{
					AnchorFeet(Side);
				}
				// (balance.clip_lead_feet_own) Where the body's foot is as the clip sets it down, or as the body's touches while the clip's slows
				// (clip_lead_touch_mps), and at the lead's start.
				// (A foot that bears a fifth of the weight is down: a fixed design constant, decision 261.)
				constexpr double BearingShare = 0.2;
				const bool bTouched = Tuning.Balance.ClipLeadTouchMps > 0.0 && WeightN > 0.0 && SpeedMps < Tuning.Balance.ClipLeadTouchMps &&
					Sense.Balance.FootForceN[Side] >= BearingShare * WeightN;
				const bool bHold = bPlanted || bTouched;
				if (bHold && !ClipLead.bOwnHeld[Side])
				{
					ClipLead.FootHold[Side] = Foot->GetUnrealWorldTransform();
					ClipLead.FootHold[Side].SetScale3D(FVector::OneVector);
				}
				// Held while the clip's foot is down or the body's bears on it while the clip's is slow; let go as the clip's moves on.
				ClipLead.bOwnHeld[Side] = bHold;
				// (balance.clip_lead_foot_ik) The legs place the feet: one in the air where the clip has it, higher by the lift; one set down where it came down.
				if (Tuning.Balance.ClipLeadFootIk > 0.5)
				{
					if (!bPlanted)
					{
						const FVector World = ClipLead.Frame.TransformPosition(Now.GetLocation() * ClipLead.Scale);
						const double Lift = Tuning.Balance.ClipLeadSwingLiftCm * FMath::Clamp((SpeedMps - Tuning.Balance.ClipLeadPlantMps) / 0.5, 0.0, 1.0);
						PlaceFoot(Side, EPlacement::Swing, World + FVector(0.0, 0.0, Lift), EFrame::Actual, Tuning.Balance.ClipLeadFootIkBlendS);
					}
					else if (!ClipLead.bPlantsSeen || !ClipLead.bPlanted[Side])
					{
						PlaceFoot(Side, EPlacement::Planted, FlatFootPoint(Side), EFrame::Actual, Tuning.Balance.ClipLeadFootIkBlendS);
					}
				}
				if (Tuning.Balance.ClipLeadAnchorS > 0.0 && bPlanted && (ClipLead.bPlantsSeen ? !ClipLead.bPlanted[Side] : ClipLead.bContinued))
				{
					const FVector ClipWorld = ClipLead.Frame.TransformPosition(Now.GetLocation() * ClipLead.Scale);
					const FVector BodyAt = Foot->GetUnrealWorldTransform().GetLocation();
					ClipLead.PendingCm = FVector(BodyAt.X - ClipWorld.X, BodyAt.Y - ClipWorld.Y, 0.0);
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the clip sets the %s foot down at %.2f s; its frame goes %.1f cm along the floor to the body's foot"),
						Side == 0 ? TEXT("left") : TEXT("right"), ClipHold.TimeS, ClipLead.PendingCm.Size());
				}
				ClipLead.bPlanted[Side] = bPlanted;
				ClipLead.bLifted = ClipLead.bLifted || (!bPlanted && ClipLead.bPlantsSeen);
			}
			ClipLead.bPlantsSeen = true;
			const FVector Move = Tuning.Balance.ClipLeadAnchorS > 0.0 ? ClipLead.PendingCm * FMath::Min(DeltaTime / Tuning.Balance.ClipLeadAnchorS, 1.0) : FVector::ZeroVector;
			ClipLead.Frame.AddToTranslation(Move);
			ClipLead.PendingCm -= Move;
		}
		// Decision 247 (balance.clip_lead_trunk_upright): the bodies above the pelvis turned back about the pelvis's target.
		const FQuat Upright = ClipLeadUpright();
		FTransform PelvisGoal;
		const bool bUpright = !Upright.Equals(FQuat::Identity) && Clip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, PelvisGoal);
		if (bUpright)
		{
			PelvisGoal.SetLocation(PelvisGoal.GetLocation() * ClipLead.Scale);
			PelvisGoal = PelvisGoal * ClipLead.Frame;
		}
		// R4's steps every way (balance.clip_lead_legs_own): how far, along the floor, each foot that feet_own holds stands from where the clip
		// has it; its calf's and thigh's targets go that way too (a foot held while the leg above it was led to the clip's place was dragged
		// by its own leg: the neutral starts' stance is 43 cm on a diagonal, the body's side by side).
		FVector LegsOwn[2] = { FVector::ZeroVector, FVector::ZeroVector };
		if (LeadValues().LegsOwn > 0.0 && LeadValues().FeetOwn > 0.5)
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FTransform ClipFoot;
				if (ClipLead.bOwnHeld[Side] && Clip->ReachedBodyAt(Side == 0 ? Tuning.Rig.FootLeft : Tuning.Rig.FootRight, ClipHold.TimeS, ClipFoot))
				{
					const FVector ClipAt = ClipLead.Frame.TransformPosition(ClipFoot.GetLocation() * ClipLead.Scale);
					const FVector Hold = ClipLead.FootHold[Side].GetLocation();
					LegsOwn[Side] = FVector(Hold.X - ClipAt.X, Hold.Y - ClipAt.Y, 0.0) * LeadValues().LegsOwn;
				}
			}
		}
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			FTransform InClip;
			if (Clip->ReachedBodyAt(Carry.BoneAt(Index), ClipHold.TimeS, InClip))
			{
				InClip.SetLocation(InClip.GetLocation() * ClipLead.Scale);
				FTransform Goal = InClip * ClipLead.Frame;
				if (!LegsOwn[0].IsZero() || !LegsOwn[1].IsZero())
				{
					// The calf whole, the thigh half: it hangs from the pelvis, which the clip leads (fixed design shares, decision 261).
					constexpr double CalfShare = 1.0;
					constexpr double ThighShare = 0.5;
					const FName Bone = Carry.BoneAt(Index);
					for (int32 Side = 0; Side < 2; ++Side)
					{
						const double Share = Bone == CalfBoneName[Side] ? CalfShare : Bone == ThighBoneName[Side] ? ThighShare : 0.0;
						Goal.AddToTranslation(LegsOwn[Side] * Share);
					}
				}
				if (bUpright)
				{
					const bool bBelow = Carry.BoneAt(Index) == Tuning.Rig.Pelvis || BoneTable.Of(Carry.BoneAt(Index)).bLegSegment;
					if (!bBelow)
					{
						const FVector About = PelvisGoal.GetLocation();
						Goal = FTransform((Upright * Goal.GetRotation()).GetNormalized(), About + Upright.RotateVector(Goal.GetLocation() - About));
					}
				}
				// Decision 245 (balance.clip_lead_feet_own): a foot the clip has down stays where the body's foot came down, along the floor; its
				// height and its turn are the clip's, flat. (Held whole as it came down, a foot set down on its toe was held on it, 14 cm up, to
				// the end of the walk.)
				if (LeadValues().FeetOwn > 0.5)
				{
					for (int32 Side = 0; Side < 2; ++Side)
					{
						if (ClipLead.bOwnHeld[Side] && Carry.BoneAt(Index) == (Side == 0 ? Tuning.Rig.FootLeft : Tuning.Rig.FootRight))
						{
							const FVector Hold = ClipLead.FootHold[Side].GetLocation();
							Goal.SetLocation(FVector(Hold.X, Hold.Y, Goal.GetLocation().Z));
						}
					}
				}
				// Decision 245 (balance.clip_lead_start_blend_s): from where each body was as the lead began, eased.
				if (LeadValues().StartBlendS > 0.0 && !ClipLead.bContinued)
				{
					if (ClipLead.StartS < 0.0)
					{
						ClipLead.StartS = ElapsedS;
					}
					const FSandboxSensedBody* Now = SenseBody(Carry.BoneAt(Index));
					if (!ClipLead.StartBodies.Contains(Carry.BoneAt(Index)) && Now && Now->IsValidBodyInstance())
					{
						FTransform Was = Now->GetUnrealWorldTransform();
						Was.SetScale3D(FVector::OneVector);
						ClipLead.StartBodies.Add(Carry.BoneAt(Index), Was);
					}
					const double Over = FMath::SmoothStep(0.0, 1.0, FMath::Min((ElapsedS - ClipLead.StartS) / LeadValues().StartBlendS, 1.0));
					if (const FTransform* Was = Over < 1.0 ? ClipLead.StartBodies.Find(Carry.BoneAt(Index)) : nullptr)
					{
						Goal = FTransform(FQuat::Slerp(Was->GetRotation(), Goal.GetRotation(), Over).GetNormalized(), FMath::Lerp(Was->GetLocation(), Goal.GetLocation(), Over));
					}
				}
				// Decision 244's trial (balance.clip_lead_unload_share): above the legs, toward the foot that stands while the clip waits.
				if (!ClipLead.ShiftCm.IsNearlyZero())
				{
					if (!BoneTable.Of(Carry.BoneAt(Index)).bLegSegment)
					{
						Goal.AddToTranslation(ClipLead.ShiftCm);
					}
				}
				// Audit 10 (balance.clip_lead_cross_s): a lead that goes on from another clip crosses from where the clip before had
				// each body, moved on as it went, to where this clip has it. (At once, the targets of the hands and the feet stepped
				// by centimetres in the handover's frame, and the carry's damping toward its target's velocity, which is that step
				// over a frame, struck every body: a hand from 2.3 to 6.3 m/s in one frame and back, a foot 4 cm along the floor.)
				if (Tuning.Balance.ClipLeadCrossS > 0.0 && ClipLead.bContinued)
				{
					if (ClipLead.CrossFromS < 0.0)
					{
						FTransform Onward;
						if (Carry.TargetOnward(Index, DeltaTime, Onward))
						{
							ClipLead.CrossOff.Add(Index, FTransform((Onward.GetRotation() * Goal.GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity),
								Onward.GetLocation() - Goal.GetLocation()));
						}
					}
					const double Left = ClipLead.CrossFromS < 0.0 ? 1.0 : 1.0 - FMath::SmoothStep(0.0, 1.0, (ElapsedS - ClipLead.CrossFromS) / Tuning.Balance.ClipLeadCrossS);
					if (const FTransform* Off = Left > 0.0 ? ClipLead.CrossOff.Find(Index) : nullptr)
					{
						Goal = FTransform((FQuat::Slerp(FQuat::Identity, Off->GetRotation(), Left) * Goal.GetRotation()).GetNormalized(), Goal.GetLocation() + Off->GetLocation() * Left);
					}
				}
				// Decision 481 (balance.pull_walk_held_yield): while a turned walk's stop past a hand that holds on sets its foot down, no body
				// but that foot, its calf and its toes is led further along the walk's way than it is. (Led on, the stop's carry pushed the body
				// past the hand with 1000 to 2300 N for 0.54 s while the hand pulled back with up to 1070 N, and the body, let go, reeled back
				// off it. Held back above the legs alone, the standing leg was led on and the body stepped more.)
				if (Tuning.Balance.PullWalkHeldYield > 0.5 && PullWalk.bActive && PullWalk.bPastHeld &&
					ClipLead.FinishSide != INDEX_NONE && !PullWalk.Dir.IsNearlyZero())
				{
					const FName At = Carry.BoneAt(Index);
					const FSandboxSensedBody* Now = SenseBody(At);
					if (Now && Now->IsValidBodyInstance() && At != FootBoneName[ClipLead.FinishSide] && At != CalfBoneName[ClipLead.FinishSide] &&
						(ToeBoneName[ClipLead.FinishSide].IsNone() || At != ToeBoneName[ClipLead.FinishSide]))
					{
						const FVector Way(PullWalk.Dir.GetSafeNormal(), 0.0);
						const double AheadCm = FVector::DotProduct(Goal.GetLocation() - Now->GetUnrealWorldTransform().GetLocation(), Way);
						if (AheadCm > 0.0)
						{
							Goal.AddToTranslation(-Way * AheadCm);
						}
					}
				}
				Carry.SetTarget(Index, Goal, DeltaTime);
			}
		}
		if (ClipLead.bContinued && ClipLead.CrossFromS < 0.0)
		{
			ClipLead.CrossFromS = ElapsedS;
		}
		// Up over poses.blend_s to the lead's share.
		const double Step = Tuning.Poses.BlendS > 0.0 ? DeltaTime / Tuning.Poses.BlendS : 1.0;
		CarryShare = FMath::Min(CarryShare + Step, ClipLead.Share);
		// (Read only, decision 244's trial: every 0.05 s of the clip, how far the pelvis and each foot are from where the clip has them,
		// along the clip's way (+ ahead) and across it, and the floor's push on each foot.)
		const int32 Tenth = FMath::FloorToInt32(ClipHold.TimeS / 0.05);
		if (Tenth != ClipLeadLogged)
		{
			ClipLeadLogged = Tenth;
			const FVector Way = ClipLead.Frame.GetRotation().RotateVector(FVector::YAxisVector);
			FString Line;
			const FName Bones[3] = { Tuning.Rig.Pelvis, Tuning.Rig.FootLeft, Tuning.Rig.FootRight };
			for (const FName& Bone : Bones)
			{
				const int32 Index = Carry.IndexOf(Bone);
				FVector Goal;
				FVector At;
				if (Index != INDEX_NONE && Carry.ComOf(Index, Goal, At))
				{
					const FVector Off = At - Goal;
					const double Along = FVector::DotProduct(FVector(Off.X, Off.Y, 0.0), Way);
					const double Across = FVector::CrossProduct(Way, FVector(Off.X, Off.Y, 0.0)).Z;
					Line += FString::Printf(TEXT(" %s %+.1f along %+.1f across %+.1f up;"), *Bone.ToString(), Along, Across, Off.Z);
				}
			}
			FVector NetN = FVector::ZeroVector;
			Carry.LoadN(CarrySettings(), Carry.GetShare(), &NetN);
			const TCHAR* Modes[4] = { TEXT("none"), TEXT("swing"), TEXT("planted"), TEXT("other") };
			UE_LOG(LogSandbox, Display, TEXT("Body controller: led at %.2f s:%s feet %.0f and %.0f N; the carry %+.0f N along, %+.0f N up; placements %s, %s; clip feet %s, %s"),
				ClipHold.TimeS, *Line, Sense.Balance.FootForceN[0], Sense.Balance.FootForceN[1], FVector::DotProduct(FVector(NetN.X, NetN.Y, 0.0), Way), NetN.Z,
				Modes[FMath::Min(static_cast<int32>(Placement[0].Mode), 3)], Modes[FMath::Min(static_cast<int32>(Placement[1].Mode), 3)],
				ClipLead.bPlanted[0] ? TEXT("down") : TEXT("air"), ClipLead.bPlanted[1] ? TEXT("down") : TEXT("air"));
		}
	}
	else if (Clip)
	{
		if (!bCarryAimed)
		{
			Carry.ForgetTargets();
		}
		// Decision 22 (getup.start_blend_s): from where each body lay to where the clip has it, by the clip layer's own cross.
		const double WholeOver = GetUpRun.bStartBlend && ClipHold.CrossShare < 1.0 ? FMath::SmoothStep(0.0, 1.0, ClipHold.CrossShare) : 1.0;
		// L6 (getup.start_order): each body's target goes with its own part of the start.
		const bool bByPart = GetUpRun.bStartBlend && ClipHold.CrossShare < 1.0 && ClipHold.FromPart.Num() > 0;
		const FReferenceSkeleton& CarrySkeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			FTransform InClip;
			if (Clip->ReachedBodyAt(Carry.BoneAt(Index), ClipHold.TimeS, InClip))
			{
				FTransform Goal = InClip * GetUpRun.Frame;
				if (Tuning.GetUp.FitFloor > 0.0)
				{
					Goal.AddToTranslation(FVector(0.0, 0.0, GetUpRun.FitCm));
				}
				const double StartOver = bByPart ? StartPartOver(StartPartOf(CarrySkeleton.FindBoneIndex(Carry.BoneAt(Index)))) : WholeOver;
				const FTransform* Lay = StartOver < 1.0 ? GetUpRun.StartBodies.Find(Carry.BoneAt(Index)) : nullptr;
				if (Lay)
				{
					Goal = FTransform(FQuat::Slerp(Lay->GetRotation(), Goal.GetRotation(), StartOver).GetNormalized(),
						FMath::Lerp(Lay->GetLocation(), Goal.GetLocation(), StartOver));
				}
				Carry.SetTarget(Index, Goal, DeltaTime);
			}
		}
		// C27 of the reference itself, as the body's own is measured (MeasureGetUpShape): read only.
		if (GetUpView.RiseClipTrunkDeg < 0.0)
		{
			FTransform Pelvis;
			FTransform Chest;
			FTransform Feet[2];
			if (Clip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, Pelvis) && Clip->ReachedBodyAt(Tuning.Rig.Chest, ClipHold.TimeS, Chest) &&
				Clip->ReachedBodyAt(Tuning.Rig.FootLeft, ClipHold.TimeS, Feet[0]) && Clip->ReachedBodyAt(Tuning.Rig.FootRight, ClipHold.TimeS, Feet[1]))
			{
				const FVector PelvisCm = (Pelvis * GetUpRun.Frame).GetLocation();
				const double FitCm = Tuning.GetUp.FitFloor > 0.0 ? GetUpRun.FitCm : 0.0;
				if (PelvisCm.Z + FitCm - GetUpFloorZ() >= 70.0)
				{
					const FVector Trunk = (Chest * GetUpRun.Frame).GetLocation() - PelvisCm;
					GetUpView.RiseClipTrunkDeg = FMath::RadiansToDegrees(FMath::Atan2(Trunk.Size2D(), Trunk.Z));
					GetUpView.RiseClipFeetCm = FMath::Max(FVector::Dist2D((Feet[0] * GetUpRun.Frame).GetLocation(), PelvisCm),
						FVector::Dist2D((Feet[1] * GetUpRun.Frame).GetLocation(), PelvisCm));
				}
			}
		}
		// Up with the get-up's ease (after a roll, from when the clip began); a share left from a get-up that has just ended is not
		// taken down by a new one.
		CarryShare = FMath::Max(CarryShare, CarryEase());
	}
	else if (bLed && TableRun.bPalming && TableRun.LayBodies.Num() > 0)
	{
		// Decision 202: while the palms come onto the tabletop the world holds every body where it lay (as a clip's start holds it at its
		// first tick, decision 22), the palms' arms left out (TableCarryShare): an arm whose hand the edge or the tabletop holds back
		// pushed the body over the tabletop. Up with the get-up's ease.
		if (!bCarryAimed)
		{
			Carry.ForgetTargets();
		}
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			if (const FTransform* Lay = TableRun.LayBodies.Find(Carry.BoneAt(Index)))
			{
				Carry.SetTarget(Index, *Lay, DeltaTime);
			}
		}
		CarryShare = FMath::Max(CarryShare, GetUpEase());
	}
	else
	{
		// Down by its own clock, the last targets kept: let go in one step, the body would drop what the world still held.
		if (bCarryAimed)
		{
			Carry.ForgetTargets();
		}
		// R10, step 5: after an attempt given up afraid the world's pull goes over behaviour.lower_release_s, so that a body lowered to a
		// pose it began from sitting sinks the rest of the way instead of dropping (exact otherwise: the get-up's own release).
		// (Not after a cover of a struck place, behaviour.protect: a hit takes authority away, and the get-up's own release is kept; the independent
		// reading's find.)
		// getup.strict_release 2 (c): a body that lies keeps the rest only for the get-up's own release (the budget of a lying body is 0).
		const bool bLyingRelease = Tuning.GetUp.StrictRelease > 1.5 && States.Now == ESandboxBodyState::Lying;
		// The same after an attempt turned back for a hand offered (decision 94), lowered by the same way.
		const double ReleaseS = (bAfraidGivenUp || bOfferedGivenUp) && !bLyingRelease && Tuning.Behaviour.LowerReleaseS > 0.0 ? Tuning.Behaviour.LowerReleaseS : Tuning.GetUp.CarryReleaseS;
		CarryShare = ReleaseS > 0.0 ? FMath::Max(CarryShare - DeltaTime / ReleaseS, 0.0) : 0.0;
	}
	bCarryAimed = Clip != nullptr || (bLed && TableRun.bPalming && TableRun.LayBodies.Num() > 0);
	// A press or a hold from outside takes the world's pull away, in proportion: what a hand does to a body getting up is for the
	// body's own muscles to answer. At the force that holds a get-up down (getup.hold_force_n) nothing is left of it. It goes at
	// once and comes back by the release's clock. (Without this, one hand that held the chest was torn off and two that pressed
	// did not slow the body: the world got it up against them.)
	//
	// A hold is not part of that press (decision 14): it takes the springs off its own chain instead, the held body and the bodies
	// between it and the pelvis, at once; the rest of the body is led as before. (R1's hold, part of the press, took the pull off the
	// whole body; getup.hold_by_body chose between the two until the audit of 28 November 2026.)
	const FSandboxGetUpTuning& Limits = Tuning.GetUp;
	const double Pressed = Limits.HoldForceN > 0.0 ? FMath::Clamp(SustainedContactN.Size() / Limits.HoldForceN, 0.0, 1.0) : 0.0;
	const double Free = 1.0 - Pressed;
	// Nothing of the pull comes back once the attempt has ended and the share only goes down (a hand still holding a body that gave
	// up, or a blow that felled it, was pulled at again as the shares recovered over the fade; found in the review of the whole night,
	// 27 November 2026).
	const bool bFading = !bLed;
	CarryFree = Free < CarryFree || Limits.CarryReleaseS <= 0.0 ? Free : bFading ? CarryFree : FMath::Min(Free, CarryFree + DeltaTime / Limits.CarryReleaseS);
	// How far a blow moves the struck body from where the carry has it, for a second after it (read only, in every mode).
	if (Clip && States.Now == ESandboxBodyState::GetUp && HitWatchUntilS >= ElapsedS)
	{
		const int32 Struck = Carry.IndexOf(HitWatchBone);
		FVector TargetComCm;
		FVector ComCm;
		if (Struck != INDEX_NONE && Carry.ComOf(Struck, TargetComCm, ComCm))
		{
			GetUpView.HitOffCm = FMath::Max(GetUpView.HitOffCm, FVector::Dist(TargetComCm, ComCm));
		}
	}
	// Decision 20: what the hits left of the share, which then comes back by its own clock.
	// R7's question (getup.lift_cap_share, 0.9 in the files): a carry that holds the whole body in the air (both feet carrying nothing, the world giving
	// more than that share of its weight upward) eases off over lift_drop_s, and comes back over lift_back_s once it does not.
	if (Limits.LiftCapShare > 0.0 && !bFading && Sense.Balance.bValid)
	{
		FVector LiftNetN = FVector::ZeroVector;
		Carry.LoadN(CarrySettings(), Carry.GetShare(), &LiftNetN);
		// (Once easing, it eases on down to lift_release_share of the cap: a limiter without a gap switched on and off every frame; the reading.)
		const double CapN = (LiftFree < 1.0 ? Limits.LiftReleaseShare : 1.0) * Limits.LiftCapShare * WeightN;
		const bool bLifting = Sense.Balance.FootForceN[0] <= 0.0 && Sense.Balance.FootForceN[1] <= 0.0 && LiftNetN.Z > CapN;
		LiftFree = bLifting ? FMath::Max(LiftFree - (Limits.LiftDropS > 0.0 ? DeltaTime / Limits.LiftDropS : 1.0), 0.0)
			: FMath::Min(LiftFree + (Limits.LiftBackS > 0.0 ? DeltaTime / Limits.LiftBackS : 1.0), 1.0);
	}
	const double Share = FMath::SmoothStep(0.0, 1.0, CarryShare) * CarryFree * FMath::Clamp(HitFree, 0.0, 1.0) * LiftFree;
	// R4's stumble within the lead (balance.clip_stumble_led): the share comes back at the stumble's pace, and the stumble is over once the
	// share is whole or the lead has ended.
	bLedStumble = bLedStumble && IsClipLed();
	const double HitBackS = bLedStumble ? Tuning.Balance.ClipStumbleLedBackS : Limits.HitBackS;
	if (!bFading)
	{
		HitFree = HitBackS > 0.0 ? FMath::Min(HitFree + DeltaTime / HitBackS, 1.0) : 1.0;
		bLedStumble = bLedStumble && HitFree < 1.0;
	}
	// R2, step 10 (getup.fit_free_z): a body the clip has on its floor that touches the world is carried by the floor, not pulled up or
	// down by the world.
	TArray<double> Verticals;
	if (Limits.FitFreeZ > 0.5)
	{
		// Without a clip (the fade after an attempt) every body has its vertical spring back.
		if (Clip)
		{
			FreeVerticals(Verticals);
		}
		else
		{
			Verticals.Init(1.0, Carry.Num());
		}
	}
	// Decision 244's trial (balance.clip_lead_vertical): a body a clip leads bears its weight on its legs; the world lifts it by this share.
	if (bClipLed && Tuning.Balance.ClipLeadVertical < 1.0)
	{
		Verticals.Init(Tuning.Balance.ClipLeadVertical, Carry.Num());
	}
	if (CarryBodyFree.Num() != Carry.Num())
	{
		CarryBodyFree.Init(1.0, Carry.Num());
	}
	TArray<double, TInlineAllocator<32>> Held;
	Held.Init(0.0, Carry.Num());
	double HeldN = 0.0;
	// Counted while any pull is left, the fade after an attempt included.
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		const int32 Index = Carry.IndexOf(Hold.Bone);
		if (Index != INDEX_NONE && Limits.HoldChainFullN > 0.0)
		{
			FSandboxCarry::ChainHolds(Carry.GetParents(), Index, FMath::RoundToInt32(Limits.HoldChain), Hold.ForceN / Limits.HoldChainFullN, Held);
			HeldN += Hold.ForceN;
		}
		// L4 (getup.hit_frees_part): a part a hand holds is the hold's to answer (above), not the hit's: the hand that struck it as it
		// took hold does not leave it without the pull.
		if (Index != INDEX_NONE && CarryHitFree.IsValidIndex(Index))
		{
			CarryHitFree[Index] = 1.0;
		}
	}
	// What every body keeps at most, in a chain or not (getup.hold_rest_full_n; 0: the rest is led whole).
	const double RestKept = Limits.HoldRestFullN > 0.0 ? 1.0 - FMath::Clamp(HeldN / Limits.HoldRestFullN, 0.0, 1.0) : 1.0;
	for (int32 Index = 0; Index < Carry.Num(); ++Index)
	{
		const double Wanted = FMath::Min(1.0 - (1.0 - Limits.HoldChainShare) * Held[Index], RestKept);
		double& Kept = CarryBodyFree[Index];
		Kept = Wanted < Kept || Limits.CarryReleaseS <= 0.0 ? Wanted : bFading ? Kept : FMath::Min(Wanted, Kept + DeltaTime / Limits.CarryReleaseS);
	}
	// L4 (getup.hit_frees_part): a struck part's own share, coming back over hit_back_s.
	// Decision 202: the arms whose palms lie on the tabletop are the palms' (nothing at all while none does).
	const bool bTableArms = TableRun.bPlaced[0] || TableRun.bPlaced[1] || TableRun.bReleasing[0] || TableRun.bReleasing[1] ||
		TableRun.bStepPlaced || TableRun.bStepReleasing;
	if (bTableArms && CarryHitFree.Num() != Carry.Num())
	{
		TArray<double, TInlineAllocator<32>> Shares;
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			Shares.Add(CarryBodyFree[Index] * TableCarryShare(Carry.BoneAt(Index)));
		}
		Carry.Apply(CarrySettings(), Share, Shares, Verticals);
		return;
	}
	if (CarryHitFree.Num() == Carry.Num())
	{
		TArray<double, TInlineAllocator<32>> Shares;
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			Shares.Add(CarryBodyFree[Index] * CarryHitFree[Index] * (bTableArms ? TableCarryShare(Carry.BoneAt(Index)) : 1.0));
			// (Not while the pull fades after an attempt, as HitFree does not come back then.)
			if (!bFading)
			{
				CarryHitFree[Index] = HitBackS > 0.0 ? FMath::Min(CarryHitFree[Index] + DeltaTime / HitBackS, 1.0) : 1.0;
			}
		}
		Carry.Apply(CarrySettings(), Share, Shares, Verticals);
		return;
	}
	Carry.Apply(CarrySettings(), Share, CarryBodyFree, Verticals);
}

double USandboxBodyController::HoldPaceForceN() const
{
	// The press from contacts and what the hands pull with (decision 14): their sum as vectors, as SustainedN adds them (decision 31's
	// sum of their sizes, getup.hold_sum, went on 29 November, decision 87). The press counts at getup.hold_press_pace of its force.
	const double PressShare = Tuning.GetUp.HoldPressPace;
	// R10, step 8's rest (decision 47): in the get-up a hand offered and taken began, a hand that pulls within offer_along_deg of straight up
	// helps the body up: it does not slow the clip (every get-up clip lifts the body; a pull down or along the floor is a hold as ever).
	const bool bHelped = Offer.bActive && Offer.bTaken && States.Now == ESandboxBodyState::GetUp;
	const double CosAlong = FMath::Cos(FMath::DegreesToRadians(Tuning.Behaviour.OfferAlongDeg));
	// Only the hand that took the hand offered helps (decision 47 speaks of that pull; any other hand is a hold as ever).
	const FName Helper = Offer.Hand;
	const auto Helps = [bHelped, CosAlong, Helper](const FSandboxBodyHold& Hold)
	{
		return bHelped && Hold.Holder == Helper && !Hold.PullN.IsNearlyZero() && Hold.PullN.GetSafeNormal().Z >= CosAlong;
	};
	FVector SumN = SustainedContactN * PressShare;
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		SumN += Helps(Hold) ? FVector::ZeroVector : Hold.PullN;
	}
	return SumN.Size();
}

double USandboxBodyController::MuscleScale(ESandboxMuscleGroup Group) const
{
	// A body that begins to get up was limp a moment ago: its muscles come up from nothing.
	if (States.Now == ESandboxBodyState::GetUp)
	{
		// A hit taken while getting up weakens the struck part for a moment, as a flinch does.
		const bool bHit = Group == FlinchGroup && FlinchStartedS >= States.EnteredS && Tuning.Reactions.FlinchRecoveryS > 0.0;
		const double Recovered = bHit ? FMath::Clamp((ElapsedS - FlinchStartedS) / Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0) : 1.0;
		return GetUpEase() * FMath::Lerp(Tuning.Reactions.FlinchWeakening, 1.0, Recovered);
	}
	// L4, on the floor (reactions.lying_flinch): a body that lies gives at the struck group as a standing one does (1, exactly,
	// with no such hit).
	if (InDownFlinchState() && LyingFlinches > 0 && Group == LyingFlinchGroup &&
		Tuning.Reactions.FlinchRecoveryS > 0.0 && ElapsedS - LyingFlinchS < Tuning.Reactions.FlinchRecoveryS)
	{
		return FMath::Lerp(Tuning.Reactions.FlinchWeakening, 1.0, FMath::Clamp((ElapsedS - LyingFlinchS) / Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0));
	}
	// A flinch that turns into a stagger keeps its weakening: it fades by its own clock from the hit, so that the
	// change of state does not hand the hit muscles their full strength back in one step.
	if ((States.Now != ESandboxBodyState::Flinch && States.Now != ESandboxBodyState::Stagger) || Group != FlinchGroup || FlinchStartedS < 0.0 || FlinchStartedS > ElapsedS)
	{
		return 1.0;
	}
	// Weak at the moment of the hit, back to full strength in a straight line.
	const double Recovered = Tuning.Reactions.FlinchRecoveryS > 0.0 ? FMath::Clamp((ElapsedS - FlinchStartedS) / Tuning.Reactions.FlinchRecoveryS, 0.0, 1.0) : 1.0;
	return FMath::Lerp(Tuning.Reactions.FlinchWeakening, 1.0, Recovered);
}

void USandboxBodyController::TellEvent(const FSandboxBodyEvent& Event)
{
	KeepLatest(Events, LogLimit);
	Events.Add(Event);
	OnBodyEvent.Broadcast(Event);
}

void USandboxBodyController::TellHolds(TConstArrayView<FSandboxBodyHold> InHolds)
{
	const auto Has = [](TConstArrayView<FSandboxBodyHold> List, const FSandboxBodyHold& Hold)
	{
		return List.ContainsByPredicate([&Hold](const FSandboxBodyHold& Other) { return Other.Holder == Hold.Holder && Other.Bone == Hold.Bone; });
	};
	const auto Tell = [this](ESandboxBodyEventType Type, const FSandboxBodyHold& Hold)
	{
		FSandboxBodyEvent Event;
		Event.Type = Type;
		Event.TimeS = ElapsedS;
		Event.Bone = Hold.Bone;
		Event.Holder = Hold.Holder;
		Event.State = States.Now;
		Event.PreviousState = States.Now;
		TellEvent(Event);
	};
	// Those that ended first, then those that began: a hand that lets go of one part and takes another in
	// the same frame reads in that order.
	for (const FSandboxBodyHold& Old : Sense.Holds)
	{
		if (!Has(InHolds, Old))
		{
			Tell(ESandboxBodyEventType::Released, Old);
		}
	}
	for (const FSandboxBodyHold& New : InHolds)
	{
		if (!Has(Sense.Holds, New))
		{
			Tell(ESandboxBodyEventType::Grabbed, New);
		}
	}
	Sense.Holds = InHolds;
}

void USandboxBodyController::EnterState(ESandboxBodyState NewState, const FString& Reason)
{
	SANDBOX_TIMED_SCOPE(EnterState, BodyEnterState);
	// AQ-10: what the state that ends leaves, the machine's change (the state, its time, its log), then every step that hears the
	// transition, in the order they ran in before.
	LeaveState(NewState, Reason);
	const FSandboxStateTransition Transition = States.Enter(NewState, ElapsedS, Reason);
	if (!Transition.bAllowed)
	{
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: %s to %s is not in the table of transitions (FSandboxBodyStateMachine); made all the same"),
			FSandboxBodyTuning::StateName(Transition.From), FSandboxBodyTuning::StateName(Transition.To));
	}
	EnteredStir(Transition);
	EnteredCommand(Transition);
	EnteredCounts(Transition);
	EnteredTell(Transition, Reason);
	EnteredFalling(Transition);
	EnteredTuning(Transition);
	EnteredFallingFeet(Transition);
	EnteredMarks(Transition);
	EnteredAssist(Transition);
}

// What the state that ends leaves before the change: the lead a fall or a stagger ends, the stagger's hold, the get-up's hands.
void USandboxBodyController::LeaveState(ESandboxBodyState NewState, const FString& Reason)
{
	// R4 after decision 248 (balance.clip_lead_yield): a body that falls or staggers while a clip leads is its own (a knockdown by a fist's
	// speed, a leg swept, a step asked for), the lead ended first.
	if (Tuning.Balance.ClipLeadYield > 0.5 && IsClipLed() && (NewState == ESandboxBodyState::Falling || NewState == ESandboxBodyState::Stagger))
	{
		DropClipLead(FString::Printf(TEXT("going to %s: %s"), FSandboxBodyTuning::StateName(NewState), *Reason));
	}
	// The stagger's hold as it is this tick (the hit that begins a stagger was felt after the tick's first update of it).
	UpdateStaggerHold(true);
	const ESandboxBodyState OldState = States.Now;
	// Decision 202: a get-up that ends (stood or given up) lets go of the tabletop (nothing at all while no palm was laid on it).
	// Decision 387: the hands a turn laid on the floor are let go with the get-up, however it ends.
	if (OldState == ESandboxBodyState::GetUp && NewState != ESandboxBodyState::GetUp)
	{
		ReleaseTurnPalms(true);
	}
	if (OldState == ESandboxBodyState::GetUp && NewState != ESandboxBodyState::GetUp && TableRun.Any())
	{
		EndTablePalms();
	}
}

// Audit 10 (life.stir): what stirs the body as it enters a state (AQ-10: a step that hears the transition).
void USandboxBodyController::EnteredStir(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// Audit 10 (life.stir): a stagger, a fall and a get-up that ends standing stir the body.
	if (Tuning.Life.Stir > 0.5)
	{
		if (NewState == ESandboxBodyState::Stagger && OldState != ESandboxBodyState::Stagger)
		{
			AddStir(Tuning.Life.StirStagger, false);
		}
		else if (NewState == ESandboxBodyState::Falling)
		{
			AddStir(Tuning.Life.StirFall, true);
			// Where a blow came from before the fall is not where anyone is after it.
			bStirLook = false;
		}
		else if (NewState == ESandboxBodyState::Standing && OldState == ESandboxBodyState::GetUp)
		{
			AddStir(Tuning.Life.StirGetUp, true);
		}
	}
}

// R10, step 8 in part: a get_up in force is done when the body stands from its get-up.
void USandboxBodyController::EnteredCommand(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// R10, step 8 in part: a get_up in force is done when the body stands from its get-up.
	if (bGetUpCommanded && NewState == ESandboxBodyState::Standing && OldState == ESandboxBodyState::GetUp)
	{
		EndCommand(TEXT("done"));
	}
}

// The counts a state begins anew: the rest, a new stagger's follows.
void USandboxBodyController::EnteredCounts(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	RestS = 0.0;
	if (NewState == ESandboxBodyState::Stagger && OldState != ESandboxBodyState::Stagger)
	{
		// L2: a new stagger has its own count of follows (read only with balance.follow_step).
		StaggerFollows = 0;
	}
}

// The change told to the log and to every listener of the body's events.
void USandboxBodyController::EnteredTell(const FSandboxStateTransition& Transition, const FString& Reason)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: %s at %.3f s (%s)"), FSandboxBodyTuning::StateName(NewState), ElapsedS, *Reason);
	{
		FSandboxBodyEvent Event;
		Event.Type = ESandboxBodyEventType::StateChanged;
		Event.TimeS = ElapsedS;
		Event.State = NewState;
		Event.PreviousState = OldState;
		Event.Reason = Reason;
		TellEvent(Event);
	}
}

// A fall begun: what felled it, the strengths it eases from, its measures, what it ends and its way.
void USandboxBodyController::EnteredFalling(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState NewState = Transition.To;
	if (NewState == ESandboxBodyState::Falling)
	{
		FellByNs = RecentHitS >= 0.0 && ElapsedS - RecentHitS <= 1.0 ? RecentHitNs : 0.0;
		// The strengths the muscles have now, which go over to the fall's (balance.fall_ease_s): each muscle's own, as last
		// handed to its drive, the leg of a step under way and a flinch's weakening included. (Taken from the groups'
		// values, a fall during a swing dropped the swinging leg to half its stiffness in one step.)
		for (FMuscle& Muscle : Muscles)
		{
			Muscle.FallFromStiffness = Muscle.StiffnessNmPerRad;
			Muscle.FallFromDamping = Muscle.DampingNmsPerRad;
			Muscle.FallFromVelocityShare = Muscle.PoseVelocityShare;
		}
		bFallEaseFromSet = true;
		// R3's measures of the fall (read only): what reached it while an arm reached for the floor, and how many arms caught.
		// (Not for a run begun at the sign, fall.ready, that goes on into this fall: its arms caught already; the ninth reading.)
		if (!FallRun.bActive)
		{
			FallRun.HitsWhileCatching = 0;
			FallRun.bHeldWhileCatching = false;
			FallRun.LastHitSeenS = LastHitS;
			FallRun.ArmsCaught = 0;
		}
		// The strategies' goals let go of as in any fall, not held to the end of a reflex's delay (N4).
		MechanicsUntilS = -1.0;
		// L2: a fall ends what the steps before it left to do.
		LastBalanceStepSide = -1;
		FollowDueS = -1.0;
		StepChosen.bPending = false;
		// (Decision 532: and a foot's pull from under a thing, with the side it gave the next regrouping.)
		PullFootSide = -1;
		PullFootPulledSide = -1;
		// The pose of the fall is chosen once, as the fall starts (ApplyTuning below asks for it).
		ChooseFallWay();
		static const TCHAR* const WayNames[] = { TEXT("backward"), TEXT("forward"), TEXT("to the left"), TEXT("to the right") };
		UE_LOG(LogSandbox, Display, TEXT("Body controller: going down %s"), WayNames[static_cast<int32>(FallWay)]);
	}
}

// Each state has its own tuning.
void USandboxBodyController::EnteredTuning(const FSandboxStateTransition& Transition)
{
	// Each state has its own values. The store has checked every state that sets any, so this reads.
	FSandboxBodyTuning NewTuning;
	FString Error;
	if (!ReadStateTuning(NewTuning, Error) || !ApplyTuning(NewTuning, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Body controller keeps the previous state's tuning: %s"), *Error);
	}
}

// A fall lets go of the feet held at points of the floor.
void USandboxBodyController::EnteredFallingFeet(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// A falling body has no use for a foot held at a point of the floor: its legs would keep reaching for it
	// as the body goes down, and feed it.
	if (NewState == ESandboxBodyState::Falling)
	{
		// Audit 10 (life.fall_step): what the fall begins from, kept for its first tick (the swing is ended here; the independent
		// reading: asked there, no foot was ever in the air; and a get-up given up is no fall from the feet).
		FallSwingSide = Swing.bActive ? static_cast<int32>(Swing.Side) : -1;
		bFallFromFeet = OldState == ESandboxBodyState::Standing || OldState == ESandboxBodyState::Flinch || OldState == ESandboxBodyState::Stagger;
		ReleaseFootTargets();
	}
}

// What a state ends of the stances, signs and steps before it.
void USandboxBodyController::EnteredMarks(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	if (OldState == ESandboxBodyState::GetUp && NewState == ESandboxBodyState::Standing)
	{
		// The feet stand where the get-up left them: brought back together like after a step.
		RegroupLeft = FMath::RoundToInt32(Tuning.Balance.RegroupMaxSteps);
	}
	// L5 (fall.ready; the ninth reading's fourth finding): a sign of a fall is done with once the body stands, in the tick it does, so
	// that a hit in the next tick does not begin a run on a plain flinch with the old sign (MeasureFallSign counts it as stood).
	if (NewState == ESandboxBodyState::Standing && FallSignS >= 0.0)
	{
		++FallSignView.Stood;
		FallSignS = -1.0;
	}
	// Audit 10 (life.rise_hit): the stop is the get-up's.
	if (NewState != ESandboxBodyState::GetUp)
	{
		RiseHitS = -1.0;
		RiseHitPace = 1.0;
	}
	// Audit 10 (life.regroup_soon): a step for balance counts for the stand it was made in.
	if (NewState == ESandboxBodyState::Falling || NewState == ESandboxBodyState::Lying || NewState == ESandboxBodyState::GetUp)
	{
		LastStaggerLandS = -1.0;
	}
	// Decision 201 (getup.keep_risen_stance_cm): a body stands in the stance it rose in until anything else makes it leave Standing.
	if (NewState != ESandboxBodyState::Standing)
	{
		bRisenStance = false;
	}
	else if (OldState == ESandboxBodyState::GetUp)
	{
		bRisenStance = true;
	}
}

// Back to standing: the assist takes hold again from where the body is.
void USandboxBodyController::EnteredAssist(const FSandboxStateTransition& Transition)
{
	const ESandboxBodyState OldState = Transition.From;
	const ESandboxBodyState NewState = Transition.To;
	// Back to standing from a stagger, a flinch, a get-up or a clip's lead, the assist takes hold again,
	// at full strength. Its anchors of pelvis, chest and head start where those bodies are and glide to their
	// places over the support, so that the pull grows from nothing instead of arriving at once.
	if ((OldState == ESandboxBodyState::Stagger || OldState == ESandboxBodyState::Flinch || OldState == ESandboxBodyState::GetUp || bClipLeadEnding) && NewState == ESandboxBodyState::Standing)
	{
		// The feet are anchored where they stand: without the assist's pull they may have turned or slid a little.
		// (After a flinch too: a foot that had slid 7 cm under a push to the pelvis was pulled back by its spring, and
		// the pelvis's anchor was taken from where the feet had been.)
		AnchorFeet(INDEX_NONE);
		FVector SupportLocation;
		FQuat SupportRotation;
		SupportFrame(SupportLocation, SupportRotation);
		for (FAssist& Assist : Assists)
		{
			const FSandboxSensedBody* Body = Assist.Slot != EAssistSlot::Feet ? SenseBody(Assist.Bone) : nullptr;
			if (!Body || !Body->IsValidBodyInstance())
			{
				continue;
			}
			FTransform Now = Body->GetUnrealWorldTransform();
			Now.SetScale3D(FVector::OneVector);
			// The lean is added on top of the anchor (AssistGoal); the glide starts from the body less the lean.
			Now.AddToTranslation(-FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0));
			Assist.FollowTo = FTransform((SupportRotation * Assist.SupportRotation).GetNormalized(), SupportLocation + SupportRotation.RotateVector(Assist.SupportLocation));
			// Over the floor from where the body is, but at the standing height: the legs' frames are lowered from
			// it as far as the feet need (UpdateLowering), and an anchor at the height of a pelvis that the legs
			// already hold lower would lower them twice, at once (the knees gave, both feet left the floor).
			Now.SetLocation(FVector(Now.GetLocation().X, Now.GetLocation().Y, Assist.FollowTo.GetLocation().Z));
			Assist.FollowFrom = Now;
			Assist.FollowElapsedS = 0.0;
			Assist.FollowS = GlideSeconds(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation(),
				OldState == ESandboxBodyState::GetUp && Tuning.Balance.GlideLoadedSoles > 0.5);
			// Decision 115: after a stagger, over balance.settle_follow_s when it is set, whatever room the support leaves. (Bounded
			// by balance.anchor_room_share, the anchors took a body that had stepped back from a blow into its thigh five seconds
			// to come upright over its new feet: "it stands leaning slightly forward". Every glide that fast made five scenarios fail.)
			if (OldState == ESandboxBodyState::Stagger && Tuning.Balance.SettleFollowS > 0.0)
			{
				Assist.FollowS = Tuning.Balance.SettleFollowS;
			}
			Assist.Target = Now;
			SetAssistTarget(Assist);
			if (Assist.Slot == EAssistSlot::Pelvis)
			{
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the pelvis's anchor glides %.1f cm back over the support in %.2f s"),
					FVector::Dist2D(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation()), Assist.FollowS);
			}
		}
		// What is left of a weight shift is where the body is now, and so in the anchors already: kept on top of
		// them, it moved the legs' upright frame 5 cm off the body, the far leg was asked for more than its length
		// and kicked the body off the floor (4800 N).
		ShiftCm = FVector2D::ZeroVector;
		ShiftGoalCm = FVector2D::ZeroVector;
		bShiftHeld = false;
		// The legs go over to the posture over the anchors, which starts where the body is, from the frame they were
		// solved in until now. (From a frame worked out anew, every frame moved with the anchors' jump to the body:
		// 16 cm after a step to the side, and the legs struck the floor with 5000 N each.)
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FFootPlacement& Foot = Placement[Side];
			if (Foot.Mode != EPlacement::Planted)
			{
				continue;
			}
			// The leg's point goes over to where the foot is now, as the frame does. Kept where the foot was set
			// down, a foot that had slid 15 cm on its edge after a step across was pulled back toward it by its leg,
			// which pushed the body off its support and into the next stagger; moved there at once, the leg's reach
			// jumped past its length and the knee straightened in one step.
			const FVector Was = Foot.GlidedPoint();
			FVector Now = Was;
			for (const FAssist& Assist : Assists)
			{
				if (Assist.Slot == EAssistSlot::Feet && Assist.Side == Side)
				{
					Now = FVector(Assist.Target.GetLocation().X, Assist.Target.GetLocation().Y, Was.Z);
				}
			}
			PlaceFoot(Side, EPlacement::Planted, Now, EFrame::Anchor, Tuning.Balance.AnchorFollowS, nullptr, true);
			Foot.GlideFrom = Was;
			Foot.GlideElapsedS = 0.0;
			Foot.GlideS = Tuning.Balance.AnchorFollowS;
		}
	}
}

void USandboxBodyController::ApplyImpulse(FName Bone, const FVector& ImpulseNs)
{
	FBodyInstance* Body = bStarted ? Mesh->GetBodyInstance(Bone) : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	// 1 N*s = 1 kg*m/s = 100 kg*cm/s in Unreal units.
	Body->AddImpulse(ImpulseNs * 100.0, /*bVelChange*/ false);
	FeelImpulse(Bone, ImpulseNs, Body->GetCOMPosition());
}

bool USandboxBodyController::SetFootTarget(FName Foot, const FVector& WorldLocation, double Weight, FString& OutError, double BlendS)
{
	USandboxAnimInstance* Animation = bStarted ? AnimInstance() : nullptr;
	if (!Animation)
	{
		OutError = TEXT("The body is not started, or its mesh has no sandbox animation instance");
		return false;
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Foot);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (Root == INDEX_NONE || !Mesh->GetBodyInstance(Foot) || !Mesh->GetBodyInstance(Skeleton.GetBoneName(Middle)) ||
		!Mesh->GetBodyInstance(Skeleton.GetBoneName(Root)))
	{
		OutError = FString::Printf(TEXT("'%s' is not the end of two segments with bodies"), *Foot.ToString());
		return false;
	}
	// An arm bends its elbow back and out, a leg its knee forward. (A knee's numbers are the ones the placement always had.)
	if (GroupOf(Foot) == ESandboxMuscleGroup::Arms)
	{
		const bool bLeft = BoneTable.SideOf(Foot) == 0;
		Animation->SetLimbBend(End, FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector::XAxisVector);
		FSandboxJointLimits Shoulder;
		FSandboxJointLimits Elbow;
		if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), Shoulder) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), Elbow))
		{
			Animation->SetLimbRanges(End, Shoulder, Elbow);
		}
	}
	Animation->SetLimbTarget(End, WorldLocation, Weight, BlendS >= 0.0 ? BlendS : Tuning.Poses.BlendS);
	PlacedFeet.Remove(End);
	if (Weight > 0.0)
	{
		PlacedFeet.Add(End, WorldLocation);
	}
	return true;
}

void USandboxBodyController::ReleaseFootTargets()
{
	USandboxAnimInstance* Animation = Mesh ? AnimInstance() : nullptr;
	if (Animation)
	{
		// Eased out like any placement: a leg let go in one step would snap back. As fast as the fall's pose comes in:
		// let go more slowly, the legs of a body that fell after a step were still straight when it met the floor.
		for (const TPair<int32, FVector>& Placed : PlacedFeet)
		{
			Animation->SetLimbTarget(Placed.Key, Placed.Value, 0.0, Tuning.Poses.FallBlendS);
		}
	}
	PlacedFeet.Reset();
	// The controller's own placements too, and a step under way ends where it is.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		ReleaseFoot(Side, Tuning.Poses.FallBlendS);
	}
	Swing.bActive = false;
	Pending.bActive = false;
	bShiftHeld = false;
}

FTransform USandboxBodyController::FrameTransform(EFrame Frame, int32 Side, bool bLowered) const
{
	const FTransform Component = Mesh->GetComponentTransform();
	const FAssist* PelvisAssist = FindPelvisAssist();
	const FSandboxSensedBody* Body = PelvisAssist ? SenseBody(PelvisAssist->Bone) : nullptr;
	if (Frame == EFrame::Actual || !Body || !Body->IsValidBodyInstance())
	{
		return Component;
	}
	// The component sits on the simulated pelvis: carry that relation over to a pelvis where it should be.
	FTransform PelvisNow = Body->GetUnrealWorldTransform();
	PelvisNow.SetScale3D(FVector::OneVector);
	const FTransform Relative = Component.GetRelativeTransform(PelvisNow);
	FTransform Pelvis = AssistGoal(*PelvisAssist);
	// A weight shift before a step moves the goal toward the stance foot.
	Pelvis.AddToTranslation(FVector(ShiftCm, 0.0));
	if (Frame == EFrame::Here || Frame == EFrame::Stance)
	{
		const FVector Goal = Pelvis.GetLocation();
		const FVector Now = PelvisNow.GetLocation();
		// L2, decision 123: from a chosen step's blow until its foot lands the planted legs may yield, so that the body goes
		// with the push and the step catches it (balance.chosen_step_brake, chosen_step_hold; 1 and 1 are every stagger's).
		// (Braked and pulled back as in every stagger, the body pushed with 40 N*s into the back went 0.56 m/s at the blow
		// and 0.07 m/s as the foot came down: the step landed ahead of a body that had stopped, "a push and then a step".)
		const bool bChosenUnderWay = StepChosen.bPending || (Swing.bActive && StepLog.Num() > 0 && StepLog.Last().bChosen);
		// While the quick follow swings, the leg ahead brakes the body (a brake goes by the speed and cannot turn it round)
		// and does not pull it back toward the stance it left: the anchors have not yet glided to the new support, and
		// that pull threw the body back 0.1 s into the follow's swing (it stopped and went back at 0.18 m/s, two more steps).
		// The slow follow after a chosen step too: a body stopped over its front foot by legs that yielded took its weight
		// shift in 0.011 s, and the pull back toward the stance it had left took it 60 cm back while the follow swung.
		const bool bQuickFollowSwing = Swing.bActive && StepLog.Num() > 0 && (StepLog.Last().bQuickFollow || (StepLog.Last().bFollow && bFollowAfterChosen));
		double Hold = (bChosenUnderWay || bQuickFollowSwing) ? Tuning.Balance.ChosenStepHold : 1.0;
		// And after such a step lands the pull comes back over balance.chosen_step_hold_back_s, as the anchors glide to the
		// new support. (Back at once as the quick follow came down, the anchor 20 cm behind pulled the body back out of
		// its new stance: a step of 45 cm back.)
		if (!Swing.bActive && !StepChosen.bPending && StepLog.Num() > 0 && (StepLog.Last().bChosen || StepLog.Last().bQuickFollow) &&
			Tuning.Balance.ChosenStepHoldBackS > 0.0 && States.Now == ESandboxBodyState::Stagger)
		{
			const double Since = ElapsedS - StepLog.Last().LandS;
			if (Since >= 0.0 && Since < Tuning.Balance.ChosenStepHoldBackS)
			{
				Hold = FMath::Lerp(Tuning.Balance.ChosenStepHold, 1.0, Since / Tuning.Balance.ChosenStepHoldBackS);
			}
		}
		// R4 (balance.asked_step_stance_follow): an asked step that carries the body solves the standing leg nearer to the carried goal.
		const bool bAskedCarry = Tuning.Balance.AskedStepCarry > 0.0 && Swing.bActive && StepLog.Num() > 0 && StepLog.Last().bAsked &&
			!StepLog.Last().bChosen && !StepLog.Last().bRegroup;
		const double StanceFollow = bAskedCarry ? Tuning.Balance.AskedStepStanceFollow : Tuning.Balance.StanceFollow;
		const double Follow = Frame == EFrame::Here ? 1.0 : (Hold >= 1.0 ? StanceFollow : 1.0 - (1.0 - StanceFollow) * Hold);
		// In a stagger the planted legs also brake the body: the pelvis is solved for behind where it would be by the
		// body's speed times balance.stagger_damping_s, so that the leg ahead pushes back while the body moves, and
		// only the pull toward the anchor is left once it stops. (Without it, a step that caught the capture point
		// 11 cm inside the new support did not stop the body: the weight stayed on the trailing leg, which pushed the
		// body on past the leading foot; a pull toward the anchor strong enough to stop it turned the body round and
		// sent it out the other side.)
		FVector2D Behind = FVector2D::ZeroVector;
		if (Frame == EFrame::Stance && States.Now == ESandboxBodyState::Stagger)
		{
			Behind = FVector2D(Sense.Balance.Velocity.X, Sense.Balance.Velocity.Y) * (Tuning.Balance.StaggerDampingS * (bChosenUnderWay ? Tuning.Balance.ChosenStepBrake : 1.0));
		}
		Pelvis.SetLocation(FVector(FMath::Lerp(Goal.X, Now.X, Follow) - Behind.X, FMath::Lerp(Goal.Y, Now.Y, Follow) - Behind.Y, Goal.Z));
	}
	FTransform Solved = Relative * Pelvis;

	// No higher than standing, but low enough for the planted legs to reach their feet (UpdateLowering).
	if (bLowered && LowerCm > 0.0)
	{
		Solved.AddToTranslation(FVector(0.0, 0.0, -LowerCm));
	}
	return Solved;
}

double USandboxBodyController::GlideSeconds(const FVector& From, const FVector& To, bool bLoadedSoles) const
{
	const double FollowS = Tuning.Balance.AnchorFollowS;
	const FVector2D Way(To.X - From.X, To.Y - From.Y);
	const double DistanceCm = Way.Size();
	const double HeightCm = StandingComHeightM * 100.0;
	if (DistanceCm < KINDA_SMALL_NUMBER || Tuning.Balance.AnchorRoomShare <= 0.0 || HeightCm <= 0.0)
	{
		return FollowS;
	}
	// The support: both soles, each where it lies (a foot just set down may not be quite on the floor yet). Asked so (the glide that
	// ends a get-up, with balance.glide_loaded_soles; decision 201), only the soles that carry weight when one does: a foot in the
	// air is no room.
	const bool bLoadedOnly = bLoadedSoles && Sense.Balance.bValid && (Sense.Balance.FootForceN[0] > 0.0 || Sense.Balance.FootForceN[1] > 0.0);
	TArray<FVector2D> Points;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bLoadedOnly && Sense.Balance.FootForceN[Side] <= 0.0)
		{
			continue;
		}
		TArray<FVector2D> Sole;
		FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Side] }, Tuning.Balance.SoleToleranceCm, Sole);
		Points.Append(Sole);
	}
	TArray<FVector2D> Support;
	FSandboxBodyProbe::ConvexHull2D(Points, Support);
	// Standing, where the assist pulls the body along, no less than what the ankles bring back: a glide's end that
	// lies outside the support as the soles are now (one foot raised on its edge) has no room at all, and was given
	// the shortest glide instead of the longest (20 cm in 0.5 s, the body carried over the middle of its feet and out
	// the other side). In a stagger the assist does not pull the body (its anchor only sets the legs' frames), and
	// slower glides there held the legs to the old stance: more falls in the push matrix, one solver blow-up.
	double RoomCm = FSandboxBodyProbe::DistanceToEdgeAlong(Support, FVector2D(To.X, To.Y), Way);
	if (States.Now == ESandboxBodyState::Standing)
	{
		RoomCm = FMath::Max(RoomCm, Tuning.Balance.RecoverableCm);
	}
	// A smooth step peaks at 1.5 times its mean speed; the capture point runs that speed / omega ahead.
	const double MaxSpeedCmS = Tuning.Balance.AnchorRoomShare * RoomCm * FMath::Sqrt(GravityCmS2 / HeightCm);
	return MaxSpeedCmS > 0.0 ? FMath::Max(FollowS, 1.5 * DistanceCm / MaxSpeedCmS) : FollowS;
}

double USandboxBodyController::LoweringFor(const FTransform& Frame, int32 Leg, const FVector& Foot) const
{
	if (LegLengthCm[Leg] <= 0.0)
	{
		return 0.0;
	}
	const FVector Hip = Frame.TransformPosition(HipReferenceCs[Leg]);
	const double ReachCm = Tuning.Balance.LegExtensionMax * LegLengthCm[Leg];
	const double AcrossSquared = FMath::Square(Hip.X - Foot.X) + FMath::Square(Hip.Y - Foot.Y);
	const double DownCm = FMath::Sqrt(FMath::Max(ReachCm * ReachCm - AcrossSquared, 0.0));
	return FMath::Max((Hip.Z - Foot.Z) - DownCm, 0.0);
}

void USandboxBodyController::UpdateLowering(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateLowering);
	// A leg asked to reach further than it can goes straight and lifts its foot off the floor (in a wide stance), so
	// the pelvis is held as low as the planted leg that needs it most. The same height for both legs, or they would
	// fight over it. While a foot swings, the swinging leg's reach to its target comes in as the foot travels over:
	// the stance knee bends before the foot comes down, so that the foot reaches the floor and the height does not
	// change when it lands. The height follows with a lag either way: a pelvis that drops at once unloads the
	// stance foot, and one that rises at once (a foot lifted for the next step) throws the body up.
	double GoalCm = 0.0;
	for (int32 Leg = 0; Leg < 2; ++Leg)
	{
		if (Placement[Leg].Mode == EPlacement::Planted)
		{
			double NeedCm = LoweringFor(FrameTransform(Placement[Leg].Frame, Leg, false), Leg, Placement[Leg].Point);
			// The foot a regrouping step is about to lift holds the pelvis down only by the share of the weight it still
			// carries: as the weight goes over to the stance foot the body rises on that leg, as a person comes up out
			// of a lunge. (Held down for a leg that carried nothing, the body sat 15 cm low on the bent stance leg with
			// its centre of mass over that foot's heel, and could not come further forward.)
			if (Pending.bActive && Pending.Plan.bRegroup && Leg == Pending.Plan.Side && WeightN > 0.0)
			{
				NeedCm *= FMath::Clamp(Sense.Balance.FootForceN[Leg] / (0.5 * WeightN), 0.0, 1.0);
			}
			GoalCm = FMath::Max(GoalCm, NeedCm);
		}
	}
	if (Swing.bActive)
	{
		GoalCm = FMath::Max(GoalCm, LoweringFor(FrameTransform(EFrame::Stance, Swing.Side, false), Swing.Side, Swing.Target) * Swing.Across);
	}
	if (Placement[0].Mode == EPlacement::None && Placement[1].Mode == EPlacement::None)
	{
		LowerCm = 0.0;
		return;
	}
	GoalCm = FMath::Min(GoalCm, Tuning.Balance.LowerMaxCm);
	const double Follow = Tuning.Balance.LowerS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Tuning.Balance.LowerS) : 1.0;
	LowerCm += (GoalCm - LowerCm) * Follow;
}

void USandboxBodyController::PlaceFoot(int32 Side, EPlacement Mode, const FVector& Point, EFrame Frame, double BlendS, const EFrame* From, bool bFromLast)
{
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation || Side < 0 || Side > 1)
	{
		return;
	}
	FFootPlacement& Foot = Placement[Side];
	if (Foot.Mode == EPlacement::None)
	{
		// Audit 10 (balance.clip_lead_end_bend): under a clip's pose, as a lead ends, the knee starts where that pose has it.
		Animation->SetLimbBendFromPose(FootBoneIndex[Side], bPlacingAfterLead && Tuning.Balance.ClipLeadEndBend > 0.5);
		// From the pose: the placement's weight eases in, in its frame from the start.
		Animation->SetLimbTarget(FootBoneIndex[Side], Point, 1.0, BlendS);
		Foot.FromFrame = Frame;
		Foot.FrameElapsedS = 0.0;
		Foot.FrameBlendS = 0.0;
		Foot.bFromLastFrame = false;
	}
	else if (Foot.Frame != Frame || From || bFromLast)
	{
		// From one frame to another: the frame itself goes over, so that the leg's target does not jump.
		Foot.FromFrame = From ? *From : Foot.Frame;
		Foot.FrameElapsedS = 0.0;
		Foot.FrameBlendS = BlendS;
		Foot.bFromLastFrame = bFromLast && Foot.bHasLastFrame;
		Foot.FromTransform = Foot.LastFrame;
	}
	// A foot that stays planted keeps settling (a new frame or point dropped what was left of it at once, and the
	// leg stamped the foot down by 4 cm in one frame).
	if (!(Foot.Mode == EPlacement::Planted && Mode == EPlacement::Planted))
	{
		Foot.SettleCm = 0.0;
		Foot.SettleElapsedS = 0.0;
		Foot.SettleS = 0.0;
		Foot.GlideS = 0.0;
	}
	Foot.Mode = Mode;
	Foot.Frame = Frame;
	Foot.Point = Point;
}

FVector USandboxBodyController::FlatFootPoint(int32 Side) const
{
	const FSandboxSensedBody* Foot = SenseBody(FootBoneName[Side]);
	const FVector At = Foot && Foot->IsValidBodyInstance() ? Foot->GetUnrealWorldTransform().GetLocation() : Placement[Side].Point;
	return FVector(At.X, At.Y, Sense.Balance.SupportHeightCm + FootStandHeightCm[Side]);
}

FVector2D USandboxBodyController::CaptureWithHeldPush(const FSandboxBalanceView& View) const
{
	return View.CapturePoint + (WeightN > 0.0 ? SustainedMomentNCm / WeightN : FVector2D::ZeroVector);
}

void USandboxBodyController::AnchorFeet(int32 Side)
{
	for (FAssist& Assist : Assists)
	{
		if (Assist.Slot == EAssistSlot::Feet && (Side == INDEX_NONE || Assist.Side == Side))
		{
			Assist.Target = FlatFootTransform(Assist);
			SetAssistTarget(Assist);
		}
	}
}

FTransform USandboxBodyController::FlatFootTransform(const FAssist& Assist) const
{
	const FSandboxSensedBody* Foot = SenseBody(Assist.Bone);
	if (!Foot || !Foot->IsValidBodyInstance() || Assist.Side < 0)
	{
		return Assist.Target;
	}
	const FTransform At = Foot->GetUnrealWorldTransform();
	FQuat Tilt, Yaw;
	(At.GetRotation() * Assist.StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Yaw);
	// The floor is where the sole's lowest point is, whichever way the foot is tilted.
	TArray<FVector2D> Sole;
	const double SoleZ = FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ Assist.Bone }, Tuning.Balance.SoleToleranceCm, Sole);
	const FVector Location = At.GetLocation();
	const double Z = Sole.Num() > 0 ? SoleZ + FootStandHeightCm[Assist.Side] : Location.Z;
	return FTransform((Yaw * Assist.StartRotation).GetNormalized(), FVector(Location.X, Location.Y, Z));
}

void USandboxBodyController::ReleaseFoot(int32 Side, double BlendS)
{
	FFootPlacement& Foot = Placement[Side];
	if (Foot.Mode == EPlacement::None)
	{
		return;
	}
	if (USandboxAnimInstance* Animation = Mesh ? AnimInstance() : nullptr)
	{
		// Let go from the leg as it is now, held in the frame of the body as it is now: a point fixed in the
		// world would have the leg reach for it while the body goes down, and feed the fall.
		const FSandboxSensedBody* Body = SenseBody(FootBoneName[Side]);
		FVector Point = Body && Body->IsValidBodyInstance() ? Body->GetUnrealWorldTransform().GetLocation() : Foot.Point;
		const FTransform Frame = Mesh->GetComponentTransform();
		if (Tuning.Balance.ReleaseSmooth > 0.5 && Foot.bHasLastFrame)
		{
			// From the target the leg was solved for, held in the body: the target itself does not jump, and goes with the
			// body as it goes down.
			Point = Frame.TransformPosition(Foot.LastFrame.InverseTransformPosition(Foot.LastPoint));
			Animation->SetLimbTarget(FootBoneIndex[Side], Point, 0.0, BlendS);
			Animation->MoveLimbTarget(FootBoneIndex[Side], Point, &Frame, Foot.bHasLastEndFrame ? &Foot.LastEndFrame : nullptr, Foot.LastEndLimitWeight, Tuning.Balance.LegExtensionMax);
		}
		else
		{
			Animation->SetLimbTarget(FootBoneIndex[Side], Point, 0.0, BlendS);
			Animation->MoveLimbTarget(FootBoneIndex[Side], Point, &Frame);
		}
		// balance.clip_lead_end_bend: the knee that starts from the pose is the placement's after a lead, not the leg's from then on
		// (the second reading of the night's diff: it stayed set for the leg let go in a later fall and for a foot placed by a scenario
		// or the get-up's step, which do not go through PlaceFoot).
		Animation->SetLimbBendFromPose(FootBoneIndex[Side], false);
	}
	Foot = FFootPlacement();
}

void USandboxBodyController::UpdatePlacements(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePlacements);
	USandboxAnimInstance* Animation = AnimInstance();
	if (!Animation)
	{
		return;
	}
	// R4, the legs (balance.leg_anatomic_hinge): every leg's knee placed about its anatomical axis (0: as before, bit for bit).
	Animation->SetLegAnatomicHinge(Tuning.Balance.LegAnatomicHinge > 0.5);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FFootPlacement& Foot = Placement[Side];
		if (Foot.Mode == EPlacement::None)
		{
			continue;
		}
		Foot.FrameElapsedS += DeltaTime;
		Foot.SettleElapsedS += DeltaTime;
		Foot.GlideElapsedS += DeltaTime;
		const FVector Point = Foot.SettledPoint();
		const double Weight = Foot.FrameBlendS <= 0.0 || Foot.FrameElapsedS >= Foot.FrameBlendS ? 1.0
			: FMath::SmoothStep(0.0, 1.0, Foot.FrameElapsedS / Foot.FrameBlendS);
		// A foot in the air is kept level, as it would be under an upright pelvis, so that it lands flat.
		const FQuat Level = FrameTransform(EFrame::Here, -1).GetRotation();
		const FQuat* EndFrame = Foot.Mode == EPlacement::Swing ? &Level : nullptr;
		// Held to the ankle's range in the air, let go of it as the foot settles on the floor.
		double EndLimitWeight = Foot.Mode == EPlacement::Swing ? 1.0 : Foot.SettleLeft();
		FQuat EasedLevel = Level;
		if (Tuning.Balance.LiftSmooth > 0.5)
		{
			// Both come in over the lift, and the level goes out with the settling: whole from the first frame of a swing
			// they turned the ankle's target at once.
			const double Ease = Foot.Mode != EPlacement::Swing ? Foot.SettleLeft()
				: Swing.EaseS > 0.0 ? FMath::SmoothStep(0.0, 1.0, FMath::Min(Swing.ElapsedS / Swing.EaseS, 1.0)) : 1.0;
			EasedLevel = FQuat::Slerp(Mesh->GetComponentQuat(), Level, Ease).GetNormalized();
			EndFrame = Ease > 0.0 ? &EasedLevel : nullptr;
			EndLimitWeight = Ease;
		}
		Foot.LastPoint = Point;
		Foot.LastEndLimitWeight = EndLimitWeight;
		Foot.bHasLastEndFrame = EndFrame != nullptr;
		Foot.LastEndFrame = EndFrame ? *EndFrame : FQuat::Identity;
		if (Weight >= 1.0 && Foot.Frame == EFrame::Actual)
		{
			// The component as the animation sees it when it evaluates: the most recent there is.
			Animation->MoveLimbTarget(FootBoneIndex[Side], Point, nullptr, EndFrame, EndLimitWeight, Tuning.Balance.LegExtensionMax);
			Foot.LastFrame = Mesh->GetComponentTransform();
			Foot.bHasLastFrame = true;
			continue;
		}
		FTransform Frame = FrameTransform(Foot.Frame, Side);
		if (Weight < 1.0)
		{
			const FTransform From = Foot.bFromLastFrame ? Foot.FromTransform : FrameTransform(Foot.FromFrame, Side);
			Frame = FTransform(FQuat::Slerp(From.GetRotation(), Frame.GetRotation(), Weight).GetNormalized(),
				FMath::Lerp(From.GetLocation(), Frame.GetLocation(), Weight));
		}
		Animation->MoveLimbTarget(FootBoneIndex[Side], Point, &Frame, EndFrame, EndLimitWeight, Tuning.Balance.LegExtensionMax);
		Foot.LastFrame = Frame;
		Foot.bHasLastFrame = true;
	}
}

void USandboxBodyController::PlannedSupport(TArray<FVector2D>& OutPolygon) const
{
	OutPolygon.Reset();
	if (!Swing.bActive)
	{
		return;
	}
	TArray<FVector2D> Points;
	FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[1 - Swing.Side] }, Tuning.Balance.SoleToleranceCm, Points);
	Points.Append(Swing.TargetSole);
	FSandboxBodyProbe::ConvexHull2D(Points, OutPolygon);
}

bool USandboxBodyController::PlanStep(int32 Side, double TimeS, FSandboxStepRecord& OutPlan, TArray<FVector2D>& OutTargetSole,
	const TArray<FVector2D>* LiftSole, const FVector* LiftFrom, int32 KeepCross, const FVector2D* KeepAim, const FVector2D* LeastMove) const
{
	const int32 Other = 1 - Side;
	const FSandboxSensedBody* Foot = SenseBody(FootBoneName[Side]);
	const FSandboxSensedBody* Stance = SenseBody(FootBoneName[Other]);
	if (!Foot || !Stance || !Foot->IsValidBodyInstance() || !Stance->IsValidBodyInstance() || !Sense.Balance.bValid)
	{
		return false;
	}
	const double Tolerance = Tuning.Balance.SoleToleranceCm;
	TArray<FVector2D> SwingSole, StanceSole;
	if (LiftSole)
	{
		SwingSole = *LiftSole;
	}
	else
	{
		FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Side] }, Tolerance, SwingSole);
	}
	FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Other] }, Tolerance, StanceSole);
	if (SwingSole.Num() == 0 || StanceSole.Num() == 0)
	{
		return false;
	}
	const FSandboxBalanceTuning& Limits = Tuning.Balance;

	// The capture point the step has to catch, and where it will be when the foot lands.
	const FVector2D Point = CaptureWithHeldPush(Sense.Balance);
	const FVector2D Pivot = FSandboxBodyProbe::NearestPointOfPolygon(StanceSole, Point);
	const FVector2D Landing = CaptureAtLanding(Other, TimeS);
	FVector2D Way = (Landing - Pivot).GetSafeNormal();
	if (Way.IsNearlyZero())
	{
		Way = (Point - FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y)).GetSafeNormal();
	}
	FVector2D Wanted = Landing + Way * Limits.StepMarginCm;

	// The sole's middle goes there; the bone moves with it.
	FVector2D SoleMiddle = FVector2D::ZeroVector;
	for (const FVector2D& Corner : SwingSole)
	{
		SoleMiddle += Corner;
	}
	SoleMiddle /= SwingSole.Num();
	if (LeastMove && !LeastMove->IsNearlyZero())
	{
		// L2, a chosen step: the capture point is inside the support and asks for little or nothing. The foot goes the
		// way of the push, on its own side of the body, by the least length or by what the capture point asks along that
		// way if it is more. (Sent to the capture point's line, it would come in under the body's middle.)
		const FVector2D Along = LeastMove->GetSafeNormal();
		Wanted = SoleMiddle + Along * FMath::Max(LeastMove->Size(), FVector2D::DotProduct(Wanted - SoleMiddle, Along));
		// And the offsets tried around that point lie along the push and across it: the capture point's own way is
		// undefined while it is inside the stance sole, and an offset kept from the lift would turn with it.
		Way = Along;
	}

	// A foot that steps to its own side of the other keeps a stance's width from it. One whose target lies past the
	// other foot's line crosses over (the owner's decision): it goes in front of the other foot, or behind it when
	// the step goes back, and lands at least balance.cross_offset_cm ahead or behind, since calves and feet collide.
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
	const FVector2D Outward = FVector2D(Left3.X, Left3.Y) * (Side == 0 ? 1.0 : -1.0);
	const FVector2D Forward = CrossForward(Other);
	const FVector From = LiftFrom ? *LiftFrom : Foot->GetUnrealWorldTransform().GetLocation();
	const FVector StanceBone = Stance->GetUnrealWorldTransform().GetLocation();
	const FVector2D FromToStance = FVector2D(From.X, From.Y) - FVector2D(StanceBone.X, StanceBone.Y);
	// In front or behind: the side that needs the smaller correction, in front when the two are near alike (a push
	// straight to the side). Chosen for the step as cut to the reach: chosen before, a foot far behind the other
	// was sent 60 cm forward to land in front of it.
	const auto Choose = [&Limits](double AheadCm)
	{
		const double FrontCm = FMath::Max(Limits.CrossOffsetCm - AheadCm, 0.0);
		const double BehindCm = FMath::Max(Limits.CrossOffsetCm + AheadCm, 0.0);
		return FrontCm <= BehindCm + 0.5 * Limits.CrossOffsetCm ? 1 : -1;
	};
	// The limits on a move: the reach, the stance's width on its own side, ahead of or behind the other foot on the
	// far side. Which side of the other foot the step lands on is decided once (Cross, -1 to 1, or anything else to
	// decide it here), when the foot lifts; a step aimed anew keeps it, or its swing's path would jump from one side
	// of the other foot to the other.
	const auto Constrain = [&](FVector2D Move, int32 InCross, FSandboxStepRecord& Flags)
	{
		Flags.bWidthLimited = false;
		Flags.bReachLimited = Move.Size() > Limits.StepReachCm;
		if (Flags.bReachLimited)
		{
			Move = Move.GetSafeNormal() * Limits.StepReachCm;
		}
		double Apart = FVector2D::DotProduct(FromToStance + Move, Outward);
		const bool bKept = InCross >= -1 && InCross <= 1;
		const bool bAcross = bKept ? InCross != 0 : Apart < 0.0;
		int32 Cross = 0;
		if (!bAcross)
		{
			if (Apart < Limits.StepWidthMinCm)
			{
				Flags.bWidthLimited = true;
				Move += Outward * (Limits.StepWidthMinCm - Apart);
			}
		}
		else
		{
			// Kept on the far side it was aimed at.
			if (Apart > 0.0)
			{
				Move -= Outward * Apart;
				Apart = 0.0;
			}
			// And no further past the other foot than balance.cross_past_cm: a leg reaches across the body only so far,
			// and the step across is the first of two (the other foot, unloaded by it, steps out next). Sent to catch the
			// capture point alone, it was cut to the reach in three of four long chains of steps and landed short.
			if (-Apart > Limits.CrossPastCm)
			{
				Move += Outward * (-Apart - Limits.CrossPastCm);
				Apart = -Limits.CrossPastCm;
				Flags.bReachLimited = true;
			}
			Cross = bKept ? InCross : Choose(FVector2D::DotProduct(FromToStance + Move, Forward));
			// Ahead of (or behind) the other foot by the offset, while it is not a stance's width to the side of it.
			const double Ahead = FVector2D::DotProduct(FromToStance + Move, Forward) * Cross;
			if (-Apart < Limits.StepWidthMinCm && Ahead < Limits.CrossOffsetCm)
			{
				Move += Forward * (Cross * (Limits.CrossOffsetCm - Ahead));
				Flags.bWidthLimited = true;
			}
		}
		Flags.Cross = Cross;
		// The swing goes round the other foot when it starts on one side of it and ends on the other: over to the far
		// side on the side it lands, back from the far side on the side the foot is.
		const double FromApart = FVector2D::DotProduct(FromToStance, Outward);
		Flags.Pass = 0;
		if ((FromApart < 0.0) != bAcross)
		{
			Flags.Pass = bAcross ? Cross : Choose(FVector2D::DotProduct(FromToStance, Forward));
		}
		// Within reach whatever the corrections asked for.
		if (Move.Size() > Limits.StepReachCm)
		{
			Move = Move.GetSafeNormal() * Limits.StepReachCm;
			Flags.bReachLimited = true;
		}
		// (Not after a hit of life.straddle_below_ns or more in the last two seconds: a body struck that hard takes whatever step
		// reaches. Held to the ellipse, a body struck with 160 to 200 N*s into a wall fell in 9 runs of 20 for 4.)
		constexpr double HardHitS = 2.0;
		const bool bHardHit = RecentHitS >= 0.0 && ElapsedS - RecentHitS <= HardHitS && RecentHitNs >= Tuning.Life.StraddleBelowNs;
		// Decision 370 (life.straddle_side_cm, straddle_fore_cm): and no further from the other foot than a person's legs stand
		// apart, an ellipse across the body and along it. Not for a step that begins or ends with the feet crossed: the step out
		// of a cross is the one that catches a body struck to a side (held to the ellipse, a body struck with 200 N*s into a
		// wall fell in 6 runs of 10 for 3).
		if (Tuning.Life.StraddleSideCm > 0.0 && Tuning.Life.StraddleForeCm > 0.0 && !bHardHit)
		{
			const FVector2D Apart2 = FromToStance + Move;
			const FVector2D AlongBody(-Outward.Y, Outward.X);
			const double Share = FMath::Sqrt(FMath::Square(FVector2D::DotProduct(Apart2, Outward) / Tuning.Life.StraddleSideCm) +
				FMath::Square(FVector2D::DotProduct(Apart2, AlongBody) / Tuning.Life.StraddleForeCm));
			if (Share > 1.0)
			{
				// Brought in along the line to the other foot. (Kept whole the way the body goes and brought in across it, a
				// step to a side out of a lunge came down under a body that was not caught: 10 falls in 48 runs for 0.)
				Move = Apart2 / Share - FromToStance;
				Flags.bReachLimited = true;
			}
		}
		return Move;
	};
	// How far inside the support a move would put the capture point at landing: the least over the way from where
	// it is now to where it is predicted. The prediction (running away from the stance sole's nearest point) is the
	// best the stance foot can do and can be far off in direction when the capture point is near that sole; scored
	// on the prediction alone, a capture point 5 cm ahead of both feet sent the stepping foot 8 cm back.
	const FVector2D Midway = 0.5 * (Point + Landing);
	const auto MarginOf = [&](const FVector2D& Move)
	{
		TArray<FVector2D> Points = StanceSole;
		for (const FVector2D& Corner : SwingSole)
		{
			Points.Add(Corner + Move);
		}
		TArray<FVector2D> Hull;
		FSandboxBodyProbe::ConvexHull2D(Points, Hull);
		if (Hull.Num() == 0)
		{
			return -1.0e6;
		}
		return FMath::Min3(FSandboxBodyProbe::MarginInsidePolygon(Hull, Landing), FSandboxBodyProbe::MarginInsidePolygon(Hull, Midway),
			FSandboxBodyProbe::MarginInsidePolygon(Hull, Point));
	};

	// The aimed point, and around it a few others along the capture point's way and across it: the one that leaves
	// the capture point at least balance.step_margin_goal_cm inside the new support, as near the aimed point as
	// can be. (Aimed at the point alone, a step to the side and back put the feet in a line along the way, the
	// capture point landed on the edge of their narrow hull, and the body stepped ten times before it stood.) A step
	// aimed anew keeps the offset it was given at the lift (KeepAim), so that its target does not hop between them.
	const FVector2D Across(-Way.Y, Way.X);
	FSandboxStepRecord Nominal;
	FVector2D Move = Constrain(Wanted - SoleMiddle, KeepCross, Nominal);
	const int32 Cross = Nominal.Cross;
	FVector2D BestAim = FVector2D::ZeroVector;
	if (KeepAim)
	{
		BestAim = *KeepAim;
		Move = Constrain(Wanted + Way * BestAim.X + Across * BestAim.Y - SoleMiddle, Cross, Nominal);
	}
	else if (Limits.StepMarginGoalCm > 0.0)
	{
		double BestScore = -1.0e9;
		static const double Offsets[] = { 0.0, -5.0, 5.0, -10.0, 10.0, -15.0, 15.0 };
		for (const double AlongCm : { 0.0, 5.0, 10.0, 15.0, -5.0 })
		{
			for (const double AcrossCm : Offsets)
			{
				FSandboxStepRecord Flags;
				const FVector2D Candidate = Constrain(Wanted + Way * AlongCm + Across * AcrossCm - SoleMiddle, Cross, Flags);
				// Of two offsets alike, the one toward the other foot: a rule that mirror-image pushes mirror.
				const double Inward = FVector2D::DotProduct(Across, Outward) > 0.0 ? -AcrossCm : AcrossCm;
				const double Score = FMath::Min(MarginOf(Candidate), Limits.StepMarginGoalCm) - 0.05 * (FMath::Abs(AlongCm) + FMath::Abs(AcrossCm))
					+ 0.001 * Inward;
				if (Score > BestScore + KINDA_SMALL_NUMBER)
				{
					BestScore = Score;
					BestAim = FVector2D(AlongCm, AcrossCm);
					Move = Candidate;
					Nominal = Flags;
				}
			}
		}
	}
	OutPlan.bWidthLimited = Nominal.bWidthLimited;
	OutPlan.bReachLimited = Nominal.bReachLimited;
	OutPlan.Cross = Nominal.Cross;
	OutPlan.Pass = Nominal.Pass;
	OutPlan.AimOffsetCm = BestAim;

	// Down at the height the foot's bone has standing flat on the floor the body stands on. (The height of the
	// foot's anchor was that of a foot planted on its toe, 4 cm up, and the step never reached the floor.)
	const double PlantedZ = Sense.Balance.SupportHeightCm + FootStandHeightCm[Side];
	OutPlan.Side = Side;
	OutPlan.Foot = FootBoneName[Side];
	OutPlan.From = From;
	OutPlan.Target = FVector(From.X + Move.X, From.Y + Move.Y, PlantedZ);
	OutPlan.CapturePoint = Point;
	OutPlan.CaptureAtLanding = Landing;

	// What the step would give: the stance sole and this one at its target, and the capture point in it.
	OutTargetSole = SwingSole;
	for (FVector2D& Corner : OutTargetSole)
	{
		Corner += Move;
	}
	FVector2D Unused;
	OutPlan.PlannedMarginCm = LandingMarginCm(Side, OutTargetSole, TimeS, Unused);
	return true;
}

FVector2D USandboxBodyController::CrossForward(int32 StanceSide) const
{
	// The foot's own turn, not the support's: after steps across, the two feet can point apart, and the calves to be
	// passed stand along the stance foot.
	const FAssist* FootAssist = Assists.FindByPredicate([StanceSide](const FAssist& Assist) { return Assist.Slot == EAssistSlot::Feet && Assist.Side == StanceSide; });
	const FSandboxSensedBody* Foot = SenseBody(FootBoneName[StanceSide]);
	FQuat Yaw = FQuat::Identity;
	if (FootAssist && Foot && Foot->IsValidBodyInstance())
	{
		FQuat Tilt;
		(Foot->GetUnrealWorldTransform().GetRotation() * FootAssist->StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Yaw);
	}
	// The character faces +y at Start.
	const FVector Forward3 = Yaw.RotateVector(FVector(0.0, 1.0, 0.0));
	return FVector2D(Forward3.X, Forward3.Y).GetSafeNormal();
}

FVector2D USandboxBodyController::CaptureAtLanding(int32 StanceSide, double TimeS) const
{
	// Moved by a held push as the decision moves it; it runs away from the stance sole (the centre of pressure as
	// far toward it as the foot reaches) by e^(omega t).
	const FVector2D Point = CaptureWithHeldPush(Sense.Balance);
	TArray<FVector2D> StanceSole;
	FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[StanceSide] }, Tuning.Balance.SoleToleranceCm, StanceSole);
	if (StanceSole.Num() == 0 || !Sense.Balance.bValid)
	{
		return Point;
	}
	const FVector2D Pivot = FSandboxBodyProbe::NearestPointOfPolygon(StanceSole, Point);
	const double HeightCm = FMath::Max(Sense.Balance.CenterOfMass.Z - Sense.Balance.SupportHeightCm, 1.0);
	const double Growth = FMath::Exp(FMath::Sqrt(GravityCmS2 / HeightCm) * TimeS);
	return Pivot + (Point - Pivot) * Growth;
}

double USandboxBodyController::LandingMarginCm(int32 Side, const TArray<FVector2D>& TargetSole, double TimeS, FVector2D& OutLanding) const
{
	const int32 Other = 1 - Side;
	TArray<FVector2D> Points;
	FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Other] }, Tuning.Balance.SoleToleranceCm, Points);
	Points.Append(TargetSole);
	TArray<FVector2D> Planned;
	FSandboxBodyProbe::ConvexHull2D(Points, Planned);
	OutLanding = CaptureAtLanding(Other, TimeS);
	return Planned.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(Planned, OutLanding) : 0.0;
}

void USandboxBodyController::UpdateShift(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateShift);
	ShiftGoalCm = FVector2D::ZeroVector;
	// The centre of mass's lead of a weight shift lasts while a step is pending or swings, and is let go with the shift.
	if (!Pending.bActive && !Swing.bActive)
	{
		ShiftComCm = FVector2D::ZeroVector;
	}
	if (Pending.bActive)
	{
		// From the middle of the two soles toward the middle of the stance sole: sideways when the feet stand side
		// by side, forward or back too when one stands ahead of the other.
		TArray<FVector2D> Soles[2];
		for (int32 Each = 0; Each < 2; ++Each)
		{
			FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Each] }, Tuning.Balance.SoleToleranceCm, Soles[Each]);
		}
		if (Soles[0].Num() > 0 && Soles[1].Num() > 0)
		{
			const auto Middle = [](const TArray<FVector2D>& Sole)
			{
				FVector2D Sum = FVector2D::ZeroVector;
				for (const FVector2D& Corner : Sole)
				{
					Sum += Corner;
				}
				return Sum / Sole.Num();
			};
			const int32 Stance = 1 - Pending.Plan.Side;
			ShiftGoalCm = (Middle(Soles[Stance]) - Middle(Soles[Pending.Plan.Side])) * (0.5 * Tuning.Balance.StepShiftShare);
			// R4 (balance.shift_com_gain): led on by what the centre of mass still lacks of the stance sole's middle (not for a regrouping step,
			// which has its own lead below).
			if (Tuning.Balance.ShiftComGain > 0.0 && !Pending.Plan.bRegroup && Sense.Balance.bValid)
			{
				const FVector2D Lacks = Middle(Soles[Stance]) - FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y);
				ShiftComCm += Lacks * (Tuning.Balance.ShiftComGain * DeltaTime);
				if (ShiftComCm.Size() > Tuning.Balance.ShiftComMaxCm)
				{
					ShiftComCm = ShiftComCm.GetSafeNormal() * Tuning.Balance.ShiftComMaxCm;
				}
				ShiftGoalCm += ShiftComCm;
			}
			if (Pending.Plan.bRegroup && Pending.TargetSole.Num() > 0)
			{
				// A regrouping step starts from wherever the recovery steps left the feet (a lunge of 50 cm), and ends
				// with the feet side by side. The body goes to the stance foot, short of its middle on the side the other
				// foot will come down on (balance.regroup_inside_share of the way to that foot's place): on one leg it
				// then leans toward the foot that is coming, as in a walking step, not away from it. The goal is moved
				// further for as long as the capture point is not there (RegroupLead).
				// The whole sole of the stance foot, also the part a raised heel has lifted off the floor.
				TArray<FVector2D> WholeSole;
				FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Stance] }, WholeSoleToleranceCm, WholeSole);
				const FVector2D StanceMiddle = WholeSole.Num() > 0 ? Middle(WholeSole) : Middle(Soles[Stance]);
				const FVector2D Between = (StanceMiddle + Middle(Soles[Pending.Plan.Side])) * 0.5;
				RegroupPoint = FMath::Lerp(StanceMiddle, Middle(Pending.TargetSole), Tuning.Balance.RegroupInsideShare);
				RegroupBaseCm = RegroupPoint - Between;
				ShiftGoalCm = RegroupBaseCm + RegroupLead(DeltaTime);
			}
		}
	}
	else if (Swing.bActive && bShiftHeld && StepLog.Num() > 0 && StepLog.Last().bRegroup)
	{
		// A regrouping step ends with the feet side by side under the body: the body is held where the shift took it
		// while the foot swings, the same way. (Let go along the step like any other shift, the goal went back toward
		// the place the foot had left.)
		ShiftGoalCm = RegroupBaseCm + RegroupLead(DeltaTime);
	}
	else if (Swing.bActive && bShiftHeld)
	{
		// The weight stays on the stance foot while the other swings, and what of the shift lies along the step
		// goes over to the new foot as it comes down. (Let go along the step from the start, the body went with it,
		// and a prediction of where over 0.4 s of swing, grown by e^(omega t) = 3.7, put it 10 to 15 cm past the
		// new feet. Held whole, a step to the side landed 51 cm from the stance foot with the pelvis still over
		// it: the new leg could not reach its foot and pushed the body away.) A step forward or back from feet
		// side by side has no shift along it.
		const FVector2D Along = FVector2D(Swing.Target.X - Swing.From.X, Swing.Target.Y - Swing.From.Y).GetSafeNormal();
		const FVector2D AlongCm = Along * FVector2D::DotProduct(ShiftAtLiftCm, Along);
		ShiftGoalCm = ShiftAtLiftCm - AlongCm * Swing.Descent;
	}
	// R4 (balance.asked_step_carry): an asked step carries the body with it as the foot travels.
	if (Swing.bActive && Tuning.Balance.AskedStepCarry > 0.0 && StepLog.Num() > 0 && StepLog.Last().bAsked && !StepLog.Last().bChosen &&
		!StepLog.Last().bRegroup)
	{
		ShiftGoalCm += FVector2D(Swing.Target.X - Swing.From.X, Swing.Target.Y - Swing.From.Y) * (Tuning.Balance.AskedStepCarry * Swing.Across);
	}
	if (Swing.bActive && Tuning.Balance.ChosenStepCarry > 0.0 && StepLog.Num() > 0 && StepLog.Last().bChosen)
	{
		// L2: a chosen step carries the body with it. The pelvis's goal goes the way of the step, by
		// balance.chosen_step_carry of its length, as the foot travels: the stance leg pushes the body after the foot,
		// as a person pushed in the back goes with the push. (Left where it stood, the body was braked by its legs, the
		// foot came down ahead of it, and the other foot could follow only after a weight shift of half a second: "it
		// just takes a step", the owner, where a pushed person catches the balance with the feet.)
		ShiftGoalCm += FVector2D(Swing.Target.X - Swing.From.X, Swing.Target.Y - Swing.From.Y) * (Tuning.Balance.ChosenStepCarry * Swing.Across);
	}
	// Out of the shift as the anchors glide to the new support (balance.anchor_follow_s): let go sooner, the
	// pelvis's goal went back toward the old support first and the legs threw the body sideways.
	const double LagS = ShiftGoalCm.IsZero() ? Tuning.Balance.AnchorFollowS : Tuning.Balance.StepShiftS;
	const double Follow = LagS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / LagS) : 1.0;
	ShiftCm += (ShiftGoalCm - ShiftCm) * Follow;
	if (ShiftGoalCm.IsZero() && ShiftCm.Size() < 1.0e-4)
	{
		ShiftCm = FVector2D::ZeroVector;
	}
}

FVector2D USandboxBodyController::RegroupLead(double DeltaTime)
{
	// The pelvis's goal is moved for as long as the capture point is not where the body is to stand: the legs' frames
	// follow the body, and the leg left behind in a lunge holds it back, so a goal set once is not reached.
	// By the distance still to go, plus a part that grows while it stays (balance.regroup_shift_gain_per_s), no
	// further than balance.regroup_lead_max_cm: a goal far beyond the stance foot folds the leg under it.
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	const FVector2D ErrorCm = RegroupPoint - Sense.Balance.CapturePoint;
	// L2: a follow's goal grows by its own rate (balance.follow_shift_gain_per_s). It brings the body back onto a heel,
	// which leaves a few centimetres to stop in where a step forward onto the toes leaves 17: at the regrouping step's
	// rate a body struck in the face was carried through its rear foot at 0.5 m/s and made four more steps.
	const double GainPerS = bRegroupIsFollow ? Limits.FollowShiftGainPerS : Limits.RegroupShiftGainPerS;
	RegroupIntegralCm += ErrorCm * (GainPerS * DeltaTime);
	if (RegroupIntegralCm.Size() > Limits.RegroupLeadMaxCm)
	{
		RegroupIntegralCm = RegroupIntegralCm.GetSafeNormal() * Limits.RegroupLeadMaxCm;
	}
	FVector2D LeadCm = ErrorCm * Limits.RegroupLeadGain + RegroupIntegralCm;
	if (LeadCm.Size() > Limits.RegroupLeadMaxCm)
	{
		LeadCm = LeadCm.GetSafeNormal() * Limits.RegroupLeadMaxCm;
	}
	return LeadCm;
}

void USandboxBodyController::StartSwing(const FSandboxStepRecord& Plan, const TArray<FVector2D>& TargetSole, double DurationS, bool bReaim)
{
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	const int32 Side = Plan.Side;
	const int32 Other = 1 - Side;
	KeepLatest(StepLog, LogLimit);
	FSandboxStepRecord& Record = StepLog.Add_GetRef(Plan);
	Record.Number = ++StaggerSteps;
	Record.StartS = ElapsedS;
	Swing.bActive = true;
	Swing.LiftCm = Tuning.Balance.StepLiftCm;
	Swing.Side = Side;
	Swing.ElapsedS = 0.0;
	// The swing leg's placement goes from the stance's frame to the body's own over the ease, which turns the leg's targets
	// by about the pelvis's tilt. In a body tilted by 21 degrees and going down, over 0.05 s the knee's target went 22 degrees
	// in a frame while the leg's strength doubled: the suite's largest jump of a command (439 N*m, a calf, two frames into a
	// second step). With balance.step_ease_tilt_deg_per_s the ease is as long as the tilt over that rate, when that is longer.
	// (The tilt is this tick's, measured in UpdateState before the steps; -1 while the body is not judged.)
	// Never longer than the swing's first 0.8, its earliest landing: an ease still under way as the foot lands would end in
	// one frame (the landed leg's strength and the settling foot's level take over whole), the jump the rule is for.
	Swing.EaseS = Limits.StepEaseS;
	const double TiltEaseS = Limits.StepEaseTiltDegPerS > 0.0 ? FMath::Min(LastTiltDeg / Limits.StepEaseTiltDegPerS, 0.8 * DurationS) : 0.0;
	if (TiltEaseS > Swing.EaseS)
	{
		Swing.EaseS = TiltEaseS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the step begun at %.3f s with the pelvis tilted by %.1f degrees eases in over %.3f s"),
			ElapsedS, LastTiltDeg, Swing.EaseS);
	}
	Swing.From = Record.From;
	Swing.Target = Record.Target;
	// Where the leg was solved for until now. (Started from where the foot was, the target of a leg whose foot had been
	// carried 20 cm from its point while the body was off the floor jumped by that much, and the stiffened swing leg
	// snapped its calf at 31 to 48 rad/s.)
	Swing.StartOffset = Placement[Side].Mode != EPlacement::None ? Placement[Side].SettledPoint() - Record.From : FVector::ZeroVector;
	Swing.Point = Record.From + Swing.StartOffset;
	Swing.VelocityCmS = FVector::ZeroVector;
	Swing.Across = 0.0;
	Swing.Descent = 0.0;
	Swing.DurationS = DurationS;
	Swing.TargetSole = TargetSole;
	// The sole at the lift, which the aim moves: the target sole less the plan's move.
	const FVector2D Move(Record.Target.X - Record.From.X, Record.Target.Y - Record.From.Y);
	Swing.LiftSole = TargetSole;
	for (FVector2D& Corner : Swing.LiftSole)
	{
		Corner -= Move;
	}
	Swing.bReaim = bReaim;
	Swing.LeastMove = FVector2D::ZeroVector;
	Swing.Cross = Record.Cross;
	Swing.Pass = Record.Pass;
	if (Swing.Pass != 0)
	{
		// The swing passes the other foot's bone this far ahead of it (or behind).
		const FVector StanceAt = Mesh->GetBodyInstance(FootBoneName[Other])->GetUnrealWorldTransform().GetLocation();
		Swing.PassPoint = FVector2D(StanceAt.X, StanceAt.Y) + CrossForward(Other) * (Swing.Pass * Limits.CrossOffsetCm);
	}
	PlaceFoot(Side, EPlacement::Swing, Swing.Point, EFrame::Actual, Swing.EaseS, nullptr, Limits.LiftSmooth > 0.5);
	// The other leg carries the body while the foot is in the air.
	const FVector StancePoint = Placement[Other].Mode != EPlacement::None ? Placement[Other].Point : FlatFootPoint(Other);
	PlaceFoot(Other, EPlacement::Planted, StancePoint, EFrame::Stance, Limits.StepEaseS);
	PushTuningToControls();
	UE_LOG(LogSandbox, Display, TEXT("Body controller: step %d with %s at %.3f s, %.1f cm toward (%.1f, %.1f)%s%s"),
		Record.Number, *Record.Foot.ToString(), ElapsedS, (Record.Target - Record.From).Size2D(), Record.Target.X, Record.Target.Y,
		Record.bReachLimited ? TEXT(", cut to the reach") : TEXT(""),
		Record.Pass > 0 ? TEXT(", round the other foot in front") : Record.Pass < 0 ? TEXT(", round the other foot behind")
			: Record.Cross != 0 ? TEXT(", on the far side") : Record.bWidthLimited ? TEXT(", kept to its side") : TEXT(""));
}

bool USandboxBodyController::RequestStep(FName Foot, const FVector& WorldTarget, FString& OutError)
{
	const int32 Side = Foot == FootBoneName[0] ? 0 : Foot == FootBoneName[1] ? 1 : -1;
	if (!bStarted || !IsUpright() || IsStepUnderWay() || Side < 0 || !AnimInstance())
	{
		OutError = Side < 0 ? FString::Printf(TEXT("'%s' is not a foot of the rig"), *Foot.ToString())
			: TEXT("the body is not upright under control, or a step is under way");
		return false;
	}
	FSandboxStepRecord Plan;
	TArray<FVector2D> Sole;
	if (!PlanStep(Side, Tuning.Balance.StepTimeS, Plan, Sole))
	{
		OutError = TEXT("the feet have no soles to step with");
		return false;
	}
	// The plan's own target is replaced by the one asked for; its sole moves with it.
	const FVector2D Shift(WorldTarget.X - Plan.Target.X, WorldTarget.Y - Plan.Target.Y);
	for (FVector2D& Corner : Sole)
	{
		Corner += Shift;
	}
	Plan.Target = FVector(WorldTarget.X, WorldTarget.Y, Plan.Target.Z);
	Plan.bReachLimited = false;
	Plan.bWidthLimited = false;
	Plan.Cross = 0;
	Plan.Pass = 0;
	Plan.bAsked = true;
	// A step is a step, asked for or not: the body is on one leg while it lasts, and stands again only once its
	// balance is back (the stagger's own way out).
	if (States.Now != ESandboxBodyState::Stagger)
	{
		RecoveredS = 0.0;
		StaggerSteps = 0;
		EnterState(ESandboxBodyState::Stagger, FString::Printf(TEXT("a step with %s was asked for"), *Foot.ToString()));
	}
	// First the weight goes over onto the other foot (UpdateStep lifts this one when the step would hold): both
	// legs are solved over the pelvis's goal, which moves toward the stance foot.
	Pending.bActive = true;
	Pending.Plan = Plan;
	Pending.TargetSole = Sole;
	Pending.ElapsedS = 0.0;
	Pending.LiftedS = 0.0;
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	for (int32 Each = 0; Each < 2; ++Each)
	{
		const FVector Point = Placement[Each].Mode != EPlacement::None ? Placement[Each].Point : FlatFootPoint(Each);
		PlaceFoot(Each, EPlacement::Planted, Point, EFrame::Stance, Limits.StepEaseS);
	}
	return true;
}

FVector USandboxBodyController::StanceError(FVector OutFootAt[2], FVector& OutStance) const
{
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	OutFootAt[0] = SupportLocation;
	OutFootAt[1] = SupportLocation;
	for (const FAssist& Assist : Assists)
	{
		if (Assist.Slot == EAssistSlot::Feet && Assist.Side >= 0)
		{
			OutFootAt[Assist.Side] = Assist.Target.GetLocation();
		}
	}
	OutStance = SupportRotation.RotateVector(FVector(StanceRightFromLeft, 0.0));
	return (OutFootAt[1] - OutFootAt[0]) - OutStance;
}

double USandboxBodyController::GetStanceErrorCm() const
{
	FVector FootAt[2];
	FVector Stance;
	return bStarted ? StanceError(FootAt, Stance).Size2D() : 0.0;
}

bool USandboxBodyController::GetFeetOffsetsCm(FVector2D& OutNow, FVector2D& OutStance) const
{
	const FSandboxSensedBody* Left = bStarted ? SenseBody(FootBoneName[0]) : nullptr;
	const FSandboxSensedBody* Right = bStarted ? SenseBody(FootBoneName[1]) : nullptr;
	if (!Left || !Right || !Left->IsValidBodyInstance() || !Right->IsValidBodyInstance())
	{
		return false;
	}
	FVector SupportLocation;
	FQuat SupportRotation;
	SupportFrame(SupportLocation, SupportRotation);
	const FVector Off = SupportRotation.UnrotateVector(Right->GetUnrealWorldTransform().GetLocation() - Left->GetUnrealWorldTransform().GetLocation());
	OutNow = FVector2D(Off.X, Off.Y);
	OutStance = StanceRightFromLeft;
	return true;
}

void USandboxBodyController::UpdateRegroup(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateRegroup);
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	// Only a body that stands quietly after steps of its own brings its feet together: both feet on the floor, at
	// rest, the capture point inside the support, and nothing pushing it (a body braced against a held push keeps
	// the stance it braced in).
	constexpr double BracedCm = 1.0;
	// L2 (balance.regroup_always): not while a wall, a table or a thing holds the body: the weight would have to go over
	// onto one foot against what it leans on (pushed into a wall, the body stood two seconds on the foot by the wall and fell).
	const bool bHeldByWorld = Limits.RegroupAlways > 0.5 && Limits.RegroupHeldN > 0.0 && HeldByWorldN >= Limits.RegroupHeldN;
	const bool bQuiet = States.Now == ESandboxBodyState::Standing && RegroupLeft > 0 && Limits.RegroupWaitS > 0.0 && PlacedFeet.Num() == 0 &&
		LeanCm.Size() < BracedCm && !bHeldByWorld &&
		!IsStepUnderWay() && Sense.Balance.bValid && Sense.Balance.FootForceN[0] > 0.0 && Sense.Balance.FootForceN[1] > 0.0 &&
		Sense.Balance.Velocity.Size2D() <= Limits.RecoverSpeedMps * 100.0 && LastDecisionMarginCm > 0.0;
	RegroupQuietS = bQuiet ? RegroupQuietS + DeltaTime : 0.0;
	if (!bQuiet)
	{
		return;
	}
	FVector FootAt[2];
	FVector Stance;
	const FVector Off = StanceError(FootAt, Stance);
	// (R4, balance.clip_lead_drop_regroup_wait_s: soon after a lead's drop, a stance not too wide is closed sooner, as the end of the step the
	// hit broke off rather than a step of its own after it.)
	const bool bSoon = Limits.ClipLeadDropRegroupWaitS > 0.0 && IsNeededStepsOnly() && Off.Size2D() <= Limits.ClipLeadDropRegroupMaxCm;
	// Audit 10 (life.regroup_soon): soon after a step for balance of this stand the stance is closed as the end of the recovery.
	const FSandboxLifeTuning& Life = Tuning.Life;
	const bool bSoonAfterStep = Life.RegroupSoon > 0.5 && !bRisenStance && !ClipLead.bActive && LastStaggerLandS >= 0.0 &&
		ElapsedS - LastStaggerLandS <= Life.RegroupSoonWithinS && Off.Size2D() <= Life.RegroupSoonMaxCm;
	double WaitS = bSoon ? FMath::Min(Limits.ClipLeadDropRegroupWaitS, Limits.RegroupWaitS) : Limits.RegroupWaitS;
	if (bSoonAfterStep && Life.RegroupSoonWaitS < WaitS)
	{
		WaitS = Life.RegroupSoonWaitS;
	}
	if (RegroupQuietS < WaitS - KINDA_SMALL_NUMBER)
	{
		return;
	}
	const bool bAskedSoon = bSoonAfterStep && RegroupQuietS < Limits.RegroupWaitS - KINDA_SMALL_NUMBER;
	RegroupQuietS = 0.0;
	// (Decision 201, getup.keep_risen_stance_cm: after a get-up the stance it rose in is a stance too, within its own tolerance.)
	const bool bKeepRisen = bRisenStance && Tuning.GetUp.KeepRisenStanceCm > 0.0 && Off.Size2D() <= Tuning.GetUp.KeepRisenStanceCm;
	if (Off.Size2D() <= Limits.RegroupToleranceCm || bKeepRisen)
	{
		RegroupLeft = 0;
		PullFootPulledSide = -1;
		return;
	}
	// Either foot can close the stance. The one to move is the one whose move leaves the feet under the body: the
	// middle of the stance it would make is nearer the centre of mass.
	const FVector Targets[2] = { FootAt[1] - Stance, FootAt[0] + Stance };
	const FVector Middle[2] = { FootAt[1] - Stance * 0.5, FootAt[0] + Stance * 0.5 };
	int32 Side = FVector::DistSquared2D(Middle[0], Sense.Balance.CenterOfMass) <= FVector::DistSquared2D(Middle[1], Sense.Balance.CenterOfMass) ? 0 : 1;
	// L2 (balance.follow_step): the foot that did not step last comes to the one that did, so that the body stays where
	// its steps took it. (By the rule above, after a step back of 47 cm the same foot came forward again and the body
	// ended 6 cm from where it had stood.)
	// Only after a step of this stand that came down a moment ago: the last step of the log may be one from before a fall
	// (a body that had got up was told to bring a foot to the one that had stepped before it fell; the step never
	// reached the floor and the body walked for the rest of the run).
	if (Limits.FollowStep > 0.5 && LastBalanceStepSide >= 0 && ElapsedS - LastBalanceStepS <= 10.0)
	{
		Side = 1 - LastBalanceStepSide;
	}
	LastBalanceStepSide = -1;
	// Decision 532 (life.pull_foot_out_cm): after a foot was pulled out from under a thing, the other foot comes to it (the rule above
	// brought the pulled foot back forward, onto the thing again).
	constexpr double PulledWithinS = 5.0;
	// (Not after a step for balance taken since the pull: the follow's rule above has the foot that did not step come to it.)
	if (PullFootPulledSide >= 0 && ElapsedS - PullFootPulledS <= PulledWithinS && LastBalanceStepS <= PullFootPulledS)
	{
		Side = 1 - PullFootPulledSide;
	}
	PullFootPulledSide = -1;
	--RegroupLeft;
	if (RequestRegroupStep(Side, Targets[Side], false))
	{
		BehaviourView.RegroupsSoon += bAskedSoon ? 1 : 0;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the feet stand %.1f cm from their stance; %s steps back to its place"),
			Off.Size2D(), *FootBoneName[Side].ToString());
	}
}

void USandboxBodyController::UpdatePullFoot()
{
	SANDBOX_SCOPE(UpdatePullFoot);
	// Decision 532 (life.pull_foot_out_cm): the struck foot steps away from where the thing struck it, once the flinch has let the body
	// be; then the regrouping step closes the stance. Given up half a second after it was due (a body that steps for its balance, falls
	// or is led has other things to do with its feet).
	constexpr double GiveUpS = 0.5;
	if (ElapsedS < PullFootDueS)
	{
		return;
	}
	// Not while a hand holds the body, the world or a push holds it, or its pose is set from outside: on one leg against what holds it
	// (the regrouping step's own gate, which a body pushed into a wall fell through).
	const bool bCan = (States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch) && IsUpright() && !IsStepUnderWay() &&
		!Swing.bActive && !Pending.bActive && !StepChosen.bPending && !bStepNeeded && PlacedFeet.Num() == 0 && !ClipLead.bActive && !InMechanics() &&
		Sense.Holds.IsEmpty() && !IsPushedOrHeld() && !IsPosedFromOutside();
	const FSandboxSensedBody* Foot = SenseBody(FootBoneName[PullFootSide]);
	const FSandboxSensedBody* OtherFoot = SenseBody(FootBoneName[1 - PullFootSide]);
	if (bCan && Foot && Foot->IsValidBodyInstance() && OtherFoot && OtherFoot->IsValidBodyInstance())
	{
		const FVector At = Foot->GetUnrealWorldTransform().GetLocation();
		FVector Way = At - PullFootFromCm;
		Way.Z = 0.0;
		// Never toward the other foot (a thing on the foot's outer edge would send it onto or across the other one): what of the way
		// goes inward is taken out, and with nothing left the foot steps away from the body's middle.
		FVector Inward = OtherFoot->GetUnrealWorldTransform().GetLocation() - At;
		Inward.Z = 0.0;
		Inward = Inward.GetSafeNormal();
		const double InwardCm = Way | Inward;
		if (InwardCm > 0.0)
		{
			Way -= Inward * InwardCm;
		}
		if (Way.SizeSquared() < 1.0)
		{
			Way = At - Sense.Balance.CenterOfMass;
			Way.Z = 0.0;
		}
		const FVector Target = At + Way.GetSafeNormal() * Tuning.Life.PullFootOutCm;
		if (RequestRegroupStep(PullFootSide, Target, false))
		{
			RegroupLeft = FMath::RoundToInt32(Tuning.Balance.RegroupMaxSteps);
			PullFootPulledSide = PullFootSide;
			PullFootPulledS = ElapsedS;
			++BehaviourView.FootPulls;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: pulls %s out from under what struck it, %.0f cm, at %.3f s"),
				*FootBoneName[PullFootSide].ToString(), Tuning.Life.PullFootOutCm, ElapsedS);
			PullFootSide = -1;
			return;
		}
	}
	if (ElapsedS - PullFootDueS > GiveUpS)
	{
		++BehaviourView.FootPullsDropped;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the pull of %s from under what struck it given up at %.3f s"), *FootBoneName[PullFootSide].ToString(), ElapsedS);
		PullFootSide = -1;
	}
}

bool USandboxBodyController::RequestRegroupStep(int32 Side, const FVector& Target, bool bFollow)
{
	FString Error;
	if (!RequestStep(FootBoneName[Side], Target, Error))
	{
		return false;
	}
	Pending.Plan.bRegroup = true;
	Pending.Plan.bFollow = bFollow;
	bRegroupIsFollow = bFollow;
	RegroupIntegralCm = FVector2D::ZeroVector;
	// The whole sole where it will stand: a foot left behind in a lunge stands on its toes, and the part of its
	// sole that touches the floor is not what it will stand on.
	TArray<FVector2D> WholeSole;
	FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Side] }, WholeSoleToleranceCm, WholeSole);
	const FSandboxSensedBody* Foot = SenseBody(FootBoneName[Side]);
	if (WholeSole.Num() > 0 && Foot && Foot->IsValidBodyInstance())
	{
		const FVector At = Foot->GetUnrealWorldTransform().GetLocation();
		const FVector2D Move(Target.X - At.X, Target.Y - At.Y);
		for (FVector2D& Corner : WholeSole)
		{
			Corner += Move;
		}
		Pending.TargetSole = WholeSole;
	}
	return true;
}

bool USandboxBodyController::IsPushedOrHeld() const
{
	// Braced against a push (the lean it has taken up), held by the world besides the floor under its feet, or pushed or
	// pulled by something that keeps at it (a hand held against the chest, a hand that holds an arm): the body does not
	// shift its weight for a follow against that. (With a hand pressed to its chest it was asked to follow, was pushed off
	// the shift, stepped, and went on so for the rest of the run.)
	constexpr double BracedCm = 1.0;
	const double HeldN = Tuning.Balance.RegroupHeldN;
	return LeanCm.Size() >= BracedCm || (HeldN > 0.0 && (HeldByWorldN >= HeldN || SustainedN.Size() >= HeldN));
}

void USandboxBodyController::UpdateLed()
{
	SANDBOX_SCOPE(UpdateLed);
	// R4, the legs (C29, FR-45, decision 48: after the reflex's delay a standing body yields and its legs follow the pull). What
	// the holds pull the body with, level: a hand that pulls a standing body along leads it, a chosen step at a time, the way of
	// the pull. The steps are L2's chosen steps (never across the other foot, the feet taking turns, the weight over first), so
	// a step that is needed still comes first and a body that falls is let go.
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	FVector2D PullN = FVector2D::ZeroVector;
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		PullN += FVector2D(Hold.PullN.X, Hold.PullN.Y);
	}
	const bool bPulled = Limits.LedFromN > 0.0 && IsUpright() && PlacedFeet.Num() == 0 && PullN.Size() >= Limits.LedFromN;
	if (!bPulled)
	{
		if (bLedByPull)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: no longer led by a pull at %.3f s (%d steps asked)"), ElapsedS, LedAsks);
		}
		LedSinceS = -1.0;
		bLedByPull = false;
		return;
	}
	if (LedSinceS < 0.0)
	{
		LedSinceS = ElapsedS;
	}
	if (ElapsedS - LedSinceS < Limits.LedWaitS - KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (!bLedByPull)
	{
		bLedByPull = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: led by a pull of %.0f N toward (%.2f, %.2f) from %.3f s"), PullN.Size(),
			PullN.GetSafeNormal().X, PullN.GetSafeNormal().Y, ElapsedS);
	}
	if (Swing.bActive || Pending.bActive || StepChosen.bPending || bStepNeeded || InMechanics())
	{
		return;
	}
	StepChosen.bPending = true;
	StepChosen.bBegun = false;
	StepChosen.bAgain = false;
	StepChosen.bLed = true;
	StepChosen.Way = PullN.GetSafeNormal();
	StepChosen.Ns = PullN.Size();
	StepChosen.LeastCm = Limits.LedStepCm;
	StepChosen.AskedS = ElapsedS;
	++LedAsks;
}

USandboxBodyController::FLeadValues USandboxBodyController::LeadValues() const
{
	const FSandboxBalanceTuning& B = Tuning.Balance;
	FLeadValues Values;
	Values.Scale = bOwnLead ? B.OwnLeadScale : B.ClipLeadScale;
	Values.LayByStance = bOwnLead ? B.OwnLeadLayByStance : B.ClipLeadLayByStance;
	Values.FeetOwn = bOwnLead ? B.OwnLeadFeetOwn : B.ClipLeadFeetOwn;
	Values.StartBlendS = bOwnLead ? B.OwnLeadStartBlendS : B.ClipLeadStartBlendS;
	Values.UnloadShare = bOwnLead ? B.OwnLeadUnloadShare : B.ClipLeadUnloadShare;
	Values.UnloadFirst = bOwnLead ? B.OwnLeadUnloadFirst : B.ClipLeadUnloadFirst;
	Values.LayPelvis = bOwnLead ? B.OwnLeadLayPelvis : B.ClipLeadLayPelvis;
	Values.LegsOwn = bOwnLead ? B.OwnLeadLegsOwn : B.ClipLeadLegsOwn;
	Values.TrunkUpright = bOwnLead ? B.OwnLeadTrunkUpright : B.ClipLeadTrunkUpright;
	return Values;
}

bool USandboxBodyController::ReadWalkSpec()
{
	if (!bWalkSpecTried)
	{
		bWalkSpecTried = true;
		const FString& Path = Tuning.Balance.PullWalkWays;
		const FString File = FPaths::IsRelative(Path) ? FPaths::Combine(FPaths::ProjectDir(), Path) : Path;
		FString Error;
		bWalkSpecRead = FSandboxWalkSpec::Read(File, WalkSpec, Error);
		if (!bWalkSpecRead)
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: %s"), *Error);
		}
	}
	return bWalkSpecRead;
}

void USandboxBodyController::StopPullWalk(const TCHAR* Why)
{
	if (!PullWalk.bActive || PullWalk.bStopping || !WalkSpec.Ways.IsValidIndex(PullWalk.Way))
	{
		return;
	}
	// The start is left where a recorded stop joins it next: a stance later at most.
	const FSandboxWalkWay& Way = WalkSpec.Ways[PullWalk.Way];
	const int32 Next = FSandboxWalkSpec::NextJoin(Way, ClipHold.TimeS);
	if (Way.Joins.IsValidIndex(Next))
	{
		const FSandboxWalkJoin& Join = Way.Joins[Next];
		ChainClipPose(WalkSpec.ClipPath(Join.Stop), Join.LeaveS, Join.FromS, true);
		PullWalk.StopStandsS = Join.StandsS;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull goes to its stop at %.3f s (%s; pulled with %.0f N along its way, the held point at %.2f m/s, pace %.2f): the start at %.2f s is left at %.2f s for %s from %.2f s"),
			ElapsedS, Why, PullWalk.FeltN | PullWalk.Dir, (PullWalk.HoldVel | PullWalk.Dir) * 0.01, ClipHold.Rate, ClipHold.TimeS, Join.LeaveS, *Join.Stop, Join.FromS);
	}
	PullWalk.bStopping = true;
}

void USandboxBodyController::TurnPullWalk(double DeltaTime)
{
	if (FMath::IsNearlyZero(PullWalk.TurnLeftDeg) || !PullWalk.bActive || !IsClipLed() || DeltaTime <= 0.0)
	{
		return;
	}
	const FSandboxClipPose* Clip = FindClip(ClipHold.Path);
	FTransform Pelvis;
	if (!Clip || !Clip->ReachedBodyAt(Tuning.Rig.Pelvis, ClipHold.TimeS, Pelvis))
	{
		return;
	}
	// By the clip's own time: a walk led slowly turns as slowly, step for step.
	const double Step = FMath::Sign(PullWalk.TurnLeftDeg) * FMath::Min(FMath::Abs(PullWalk.TurnLeftDeg), PullWalk.TurnDegPerS * DeltaTime * FMath::Max(ClipHold.Rate, 0.0));
	// About the clip's pelvis, level: the feet the clip has down stay where the body's stand (feet_own), the next ones land turned.
	const FVector About = ClipLead.Frame.TransformPosition(Pelvis.GetLocation() * ClipLead.Scale);
	// (Positive to the body's left, which is a turn from +y toward +x.)
	const FQuat Turn(FVector::UpVector, -FMath::DegreesToRadians(Step));
	ClipLead.Frame = ClipLead.Frame * FTransform(Turn, About - Turn.RotateVector(About));
	PullWalk.TurnLeftDeg -= Step;
}

void USandboxBodyController::UpdatePullWalk(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePullWalk);
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	// The own lead's values stand until its carry has gone (a get-up's carry is the get-up's).
	const bool bWasOwnLead = bOwnLead;
	bOwnLead = bOwnLead && (ClipLead.bActive || CarryShare > 0.0) && States.Now != ESandboxBodyState::GetUp;
	if (bWasOwnLead && !bOwnLead)
	{
		// (The legs' muscles have the files' velocity share again: the lead's last push of the controls was the own lead's.)
		PushTuningToControls();
	}
	if (DeltaTime <= 0.0)
	{
		return;
	}
	if (Limits.PullWalk <= 0.5)
	{
		// (Switched off in a walk: the walk ends as one whose hand has stopped, not led on by nobody to its start's end.)
		const bool bWalked = PullWalk.bActive;
		PullWalk = FPullWalk();
		if (bWalked)
		{
			DropClipLead(TEXT("balance.pull_walk is switched off"));
		}
		return;
	}
	// Shares that only say "along": a pull is along a way within 60 degrees of it, and back along it within 60 degrees of its opposite.
	constexpr double AlongCos = 0.5;
	// The walk is led with the carry's whole share, as the scenarios' led walks are: how hard the carry pulls is balance.own_lead_carry_*.
	constexpr double WholeShare = 1.0;
	// How long the held point's velocity and the pull are smoothed over: a hand's waver and a footfall's jolt are no change of the pull.
	constexpr double VelocitySmoothS = 0.1;
	constexpr double ForceSmoothS = 0.05;
	const auto Follow = [&](const FSandboxBodyHold& Hold)
	{
		const FVector2D At(Hold.PointCm.X, Hold.PointCm.Y);
		PullWalk.HoldVel = FMath::Lerp(PullWalk.HoldVel, (At - PullWalk.HoldLast) / DeltaTime, FMath::Min(DeltaTime / VelocitySmoothS, 1.0));
		PullWalk.HoldLast = At;
		PullWalk.HoldVelUp = FMath::Lerp(PullWalk.HoldVelUp, (Hold.PointCm.Z - PullWalk.HoldUpLast) / DeltaTime, FMath::Min(DeltaTime / VelocitySmoothS, 1.0));
		PullWalk.HoldUpLast = Hold.PointCm.Z;
		PullWalk.FeltN = FMath::Lerp(PullWalk.FeltN, FVector2D(Hold.PullN.X, Hold.PullN.Y), FMath::Min(DeltaTime / ForceSmoothS, 1.0));
	};
	// The hold of a walk under way whose hand has turned: a new walk begins from the walk itself.
	const FSandboxBodyHold* Turned = nullptr;
	if (PullWalk.bActive)
	{
		if (!IsClipLed())
		{
			// Ended by its stop's end, or dropped by a hit or a fall: the body is its own.
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull is over at %.3f s"), ElapsedS);
			if (!ClipHold.Path.IsEmpty() && !ClipHold.bReleased)
			{
				// (A lead a hit has left no share of is no lead, and its clip would stay as a pose nobody lets go.)
				ReleaseClipPose();
			}
			PullWalk = FPullWalk();
			return;
		}
		TurnPullWalk(DeltaTime);
		if (PullWalk.bStopping)
		{
			// The stop is walked at the pace the walk had of late (at the clip's own, a body led slowly hurried off as it was let go):
			// over to it from the pace the pull's end left.
			constexpr double StopPaceS = 0.3;
			ClipHold.Rate = FMath::FInterpConstantTo(ClipHold.Rate, PullWalk.Pace > 0.0 ? PullWalk.Pace : 1.0, DeltaTime, 1.0 / StopPaceS);
			// Decision 434: a turned walk's stop behind a hand that stopped and holds on is a recorded stop of a brisk walk, 0.7 m past
			// the hand in the median and 1.2 m at most, the held arm drawn back in a lunge. Once its pelvis is past the held point by
			// pull_walk_turn_stop_past_cm the hand holds it back: the foot in the air is set down, led, and the lead is dropped.
			if (PullWalk.bHeldStop && Limits.PullWalkTurnStopPastCm > 0.0 && ClipLead.FinishSide == INDEX_NONE)
			{
				const FSandboxBodyHold* Held = Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == PullWalk.Holder && Hold.Bone == PullWalk.Bone; });
				const FSandboxSensedBody* PelvisBody = SenseBody(Tuning.Rig.Pelvis);
				const double PastCm = Held && PelvisBody && PelvisBody->IsValidBodyInstance() ? (FVector2D(PelvisBody->GetUnrealWorldTransform().GetLocation()) - FVector2D(Held->PointCm.X, Held->PointCm.Y)) | PullWalk.Dir : 0.0;
				if (PastCm > Limits.PullWalkTurnStopPastCm)
				{
					const int32 Swinging = ClipSwingingFoot();
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the turned walk's stop is %.0f cm past the hand that holds on at %.3f s: %s"), PastCm, ElapsedS,
						Swinging == INDEX_NONE ? TEXT("its lead is dropped") : Swinging == 0 ? TEXT("its left foot is set down before its lead is dropped") : TEXT("its right foot is set down before its lead is dropped"));
					if (Swinging == INDEX_NONE)
					{
						DropClipLead(TEXT("the hand holds back the body that has passed it"));
						return;
					}
					ClipLead.FinishSide = Swinging;
					ClipLead.FinishUntilS = ElapsedS + Tuning.Balance.ClipLeadFinishMaxS;
					ClipLead.bFinishToStop = false;
					PullWalk.StopStandsS = TNumericLimits<double>::Max();
					PullWalk.bPastHeld = true;
					return;
				}
			}
			// A stop that only stands leads nothing any more: the body is its own again, and a new pull can lead it.
			if (ClipChain.Path.IsEmpty() && ClipHold.Path != PullWalk.StartPath && ClipHold.TimeS >= PullWalk.StopStandsS)
			{
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk's stop stands at %.3f s (%.2f s of it): the lead is let go"), ElapsedS, ClipHold.TimeS);
				ReleaseClipPose();
				PullWalk = FPullWalk();
				return;
			}
			// (On to what begins a walk: a pull that is enough again leads the body anew from where its stop has it.)
		}
		else if (!WalkSpec.Ways.IsValidIndex(PullWalk.Way))
		{
			return;
		}
		else
		{
			if (ClipHold.Path != PullWalk.StartPath)
			{
				// The start has run out under a pull that goes on: its last join's stop leads, as after any end of the pull.
				const FSandboxWalkJoin& Last = WalkSpec.Ways[PullWalk.Way].Joins.Last();
				PullWalk.StopStandsS = Last.StandsS;
				PullWalk.bStopping = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk after the pull has no more of its start at %.3f s: it goes to its stop under the pull"), ElapsedS);
				return;
			}
			const FSandboxBodyHold* Held = Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == PullWalk.Holder && Hold.Bone == PullWalk.Bone; });
			if (!Held)
			{
				// Decision 480 (balance.pull_walk_early_release_s): a hand that lets go as the walk begins threw or yanked the body; the
				// body answers by its own legs and states. (Walked out, a throw let go 0.02 s into the start was a calm walk of 2.4 s
				// that the lead took to 1.3 m/s, faster than the throw had sent the body.)
				// (Timed from the walk's begin on a body that stood: the clip's own time runs at the walk's rate, and a walk led on from another
				// begins its clip at 0 too, mid-stride.)
				if (Limits.PullWalkEarlyReleaseS > 0.0 && PullWalk.BegunFromStandS >= 0.0 && ElapsedS - PullWalk.BegunFromStandS < Limits.PullWalkEarlyReleaseS)
				{
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the hand let go %.2f s into the walk at %.3f s: the lead is dropped"), ElapsedS - PullWalk.BegunFromStandS, ElapsedS);
					const FVector2D ThrownWay = PullWalk.Dir;
					const double ThrownN = FMath::Max(PullWalk.FeltN | PullWalk.Dir, 0.0);
					// A turned walk's pose fades over the turn's time as at every drop of one (decision 436).
					bTurnedRelease = PullWalk.bTurned;
					PullWalk = FPullWalk();
					bLeadDroppedEarly = true;
					// Not a drop in the middle of a led step (balance.clip_lead_drop_*'s rules): the body answers the throw with its chosen
					// step and the other foot's follow.
					const double BeforeS = ClipLeadDropForStepsS();
					DropClipLead(TEXT("the hand let go as the walk began"));
					ClipLeadEarlyDropS = ClipLeadLastDropS;
					ClipLeadBeforeEarlyS = BeforeS;
					bLeadDroppedEarly = false;
					bTurnedRelease = false;
					// The throw is answered by a step its way, as a pull that leads asks for one (UpdateLed): dropped and left to the balance's
					// own needs, a body thrown at 0.5 m/s stood where it was without a step.
					if (!ThrownWay.IsNearlyZero() && !Swing.bActive && !Pending.bActive && !StepChosen.bPending && !bStepNeeded && !InMechanics())
					{
						StepChosen.bPending = true;
						StepChosen.bBegun = false;
						StepChosen.bAgain = false;
						StepChosen.bLed = true;
						StepChosen.Way = ThrownWay.GetSafeNormal();
						StepChosen.Ns = ThrownN;
						StepChosen.LeastCm = Limits.LedStepCm;
						StepChosen.AskedS = ElapsedS;
					}
					return;
				}
				// (The recorded stop, not the body's own legs: let go in a stride with the lead dropped, of sixteen pulls two bodies fell
				// and three staggered on to the run's end.)
				StopPullWalk(TEXT("the hand has let go"));
				return;
			}
			Follow(*Held);
			const FSandboxWalkWay& Way = WalkSpec.Ways[PullWalk.Way];
			// An arm with slack in it goes as the hand does, so the held point's speed is the hand's; an arm pulled taut goes as the body
			// does, and then the pull says the body lags. A hand that has stopped: the held point slow and no pull forward. A body that has
			// passed the hand is pulled back.
			const double AlongN = PullWalk.FeltN | PullWalk.Dir;
			const double AlongCmPerS = PullWalk.HoldVel | PullWalk.Dir;
			const bool bSlack = AlongCmPerS < Limits.PullWalkStopMps * 100.0 && AlongN < Limits.PullWalkStopN;
			// Decision 434: a turned walk's body walks toward the hand that leads it, its held arm out in front, and a stride that comes
			// down on the arm pulls it back for a moment: it has passed the hand only once its pelvis is within pull_walk_turn_passed_cm
			// of the held point along the way, or ahead of it (on the force alone a body a stride behind the hand was taken for one that
			// had passed it, and its lead dropped mid-walk).
			const FSandboxSensedBody* PelvisBody = SenseBody(Tuning.Rig.Pelvis);
			const double AheadCm = PelvisBody && PelvisBody->IsValidBodyInstance() ? (FVector2D(PelvisBody->GetUnrealWorldTransform().GetLocation()) - FVector2D(Held->PointCm.X, Held->PointCm.Y)) | PullWalk.Dir : 0.0;
			const bool bPassed = !PullWalk.bTurned || AheadCm > -Limits.PullWalkTurnPassedCm;
			const bool bBack = AlongN <= -Limits.PullWalkFromN && bPassed;
			// A hand that has turned: the held point goes another way at a walk's pace. (The pull's own direction says nothing of a turn: a
			// body that has caught the hand up is pulled a little to a side by a hand that still goes its way, and one beside a hand that has
			// stopped is pulled across the way it came; read as a turn, that sent the body on through a recorded stop past the hand.)
			const double AsideCmPerS = FMath::Abs(PullWalk.HoldVel ^ PullWalk.Dir);
			const bool bAside = PullWalk.HoldVel.Size() >= Limits.PullWalkMinMps * 100.0 &&
				FMath::RadiansToDegrees(FMath::Atan2(AsideCmPerS, AlongCmPerS)) > Limits.PullWalkConeDeg;
			PullWalk.SlowS = bSlack ? PullWalk.SlowS + DeltaTime : 0.0;
			PullWalk.BackS = bBack ? PullWalk.BackS + DeltaTime : 0.0;
			PullWalk.AsideS = bAside ? PullWalk.AsideS + DeltaTime : 0.0;
			if (PullWalk.BackS >= Limits.PullWalkStopS || PullWalk.SlowS >= Limits.PullWalkStopS)
			{
				// A hand that has stopped and holds on stops the body as a held arm does: the lead ends at once and the body is its own,
				// on its own legs (a recorded stop walked on from here went half a metre and more past the hand, which then pulled the
				// standing body back off its feet, or lost its grip).
				const bool bBackNow = PullWalk.BackS >= Limits.PullWalkStopS;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk's pelvis is %.0f cm along its way from the held point (pulled with %.0f N along it)"), AheadCm, AlongN);
				// Decision 434 (balance.pull_walk_turn_stop): a turned walk walks on toward a hand that stops; dropped there, its body went
				// on on its own legs and fell in 3 of 75 pulls (the step under way finished by the lead first made no difference). Once it
				// walks (its start past its first join) it brakes as a person does behind one who leads, by its recorded stop.
				if (PullWalk.bTurned && !bBackNow && Limits.PullWalkTurnStop > 0.5 && ClipHold.TimeS >= Way.Joins[0].LeaveS - KINDA_SMALL_NUMBER)
				{
					StopPullWalk(TEXT("the hand has stopped and holds on"));
					PullWalk.bHeldStop = true;
					++PullWalkHeldStops;
					return;
				}
				// In its first step it sets the foot it has in the air down, led, and its lead is dropped then (decision 274's finish, its
				// whole share, not through the stop): the stop after a tug of 30 cm walked the body 1.3 m on, and dropped with a foot in the
				// air, half turned, it stood in a lunge and stepped about for five seconds.
				const int32 Swinging = PullWalk.bTurned && !bBackNow && Limits.PullWalkTurnStop > 0.5 ? ClipSwingingFoot() : INDEX_NONE;
				if (Swinging != INDEX_NONE)
				{
					ClipLead.FinishSide = Swinging;
					ClipLead.FinishUntilS = ElapsedS + Tuning.Balance.ClipLeadFinishMaxS;
					ClipLead.bFinishToStop = false;
					PullWalk.bHeldStop = true;
					PullWalk.bStopping = true;
					++PullWalkHeldStops;
					PullWalk.StopStandsS = TNumericLimits<double>::Max();
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the turned walk sets its %s foot down at %.3f s before its lead is dropped (the hand has stopped and holds on in its first step)"),
						Swinging == 0 ? TEXT("left") : TEXT("right"), ElapsedS);
					return;
				}
				bTurnedRelease = PullWalk.bTurned;
				PullWalk = FPullWalk();
				DropClipLead(bBackNow ? TEXT("the hand holds back the body that has passed it") : TEXT("the hand has stopped and holds on"));
				bTurnedRelease = false;
				return;
			}
			const double Span = Limits.PullWalkFullN - Limits.PullWalkTautN;
			const double Taut = Span > 0.0 ? FMath::Clamp((AlongN - Limits.PullWalkTautN) / Span, 0.0, 1.0) : (AlongN >= Limits.PullWalkTautN ? 1.0 : 0.0);
			ClipHold.Rate = FMath::Clamp(AlongCmPerS / FMath::Max(Way.SpeedMps * 100.0, 1.0) + Limits.PullWalkCatchUp * Taut, Limits.PullWalkRateMin, Limits.PullWalkRateMax);
			// (The pace of late, for the stop: a hand that halts a moment before it opens is not the walk's pace.)
			constexpr double PaceSmoothS = 0.5;
			PullWalk.Pace = PullWalk.Pace > 0.0 ? FMath::Lerp(PullWalk.Pace, ClipHold.Rate, FMath::Min(DeltaTime / PaceSmoothS, 1.0)) : ClipHold.Rate;
			// (A turn is read once the held point's smoothed velocity has come round to the new way: a walk begun as the turn was first
			// seen was laid 30 degrees short of it.)
			constexpr double TurnSettleS = 1.5 * VelocitySmoothS;
			if (PullWalk.AsideS < Limits.PullWalkStopS + TurnSettleS)
			{
				return;
			}
			// (On to what begins a walk: the way the hand has turned, once the pull is that way too; until then this walk goes on.)
			Turned = Held;
		}
	}
	// A pull that begins a walk: the hold that pulls hardest along the floor, on a body that stands with nothing else under way.
	const FSandboxBodyHold* Pulling = Turned;
	double PullN = Turned ? FVector2D(Turned->PullN.X, Turned->PullN.Y).Size() : 0.0;
	// (The hold a pull is tracked by is kept while it pulls enough: two hands that pull alike would begin the tracking anew by turns.)
	const FSandboxBodyHold* Kept = Turned || PullWalk.SinceS < 0.0 ? nullptr :
		Sense.Holds.FindByPredicate([this](const FSandboxBodyHold& Hold) { return Hold.Holder == PullWalk.Holder && Hold.Bone == PullWalk.Bone; });
	const bool bKeeps = Kept && FVector2D(Kept->PullN.X, Kept->PullN.Y).Size() >= Limits.PullWalkFromN;
	if (bKeeps)
	{
		Pulling = Kept;
		PullN = FVector2D(Kept->PullN.X, Kept->PullN.Y).Size();
	}
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		const double LevelN = FVector2D(Hold.PullN.X, Hold.PullN.Y).Size();
		if (!Turned && !bKeeps && LevelN > PullN)
		{
			PullN = LevelN;
			Pulling = &Hold;
		}
	}
	// (A body that staggers under the pull, between two of its own steps, as well: a pull that goes on leads it from there.)
	const bool bOnFeet = (States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger) && IsUpright();
	// Decision 450 (balance.pull_walk_hit_ends): after a hit that ended a walk the body answers by its own states; a pull leads it again
	// once it stands, no lead left (switched off, at once).
	if (bPullWalkHitEnded && (Limits.PullWalkHitEnds <= 0.5 || (States.Now == ESandboxBodyState::Standing && !IsClipLed() && !PullWalk.bActive)))
	{
		bPullWalkHitEnded = false;
	}
	// Decision 522 (balance.lead_trip_ns): a tripped body is not led by a pull again until every hand has let go of it, or it has gone down
	// and is its own (a body that kept its feet was walked into the thing again by the same pull, trip after trip).
	if (bLeadTripped && (Sense.Holds.Num() == 0 || States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp))
	{
		bLeadTripped = false;
	}
	const bool bFree = PullWalk.bActive ? bOnFeet : bOnFeet && !bPullWalkHitEnded && !bLeadTripped && !IsClipLed() && ClipHold.Path.IsEmpty() && !Swing.bActive &&
		(States.Now == ESandboxBodyState::Stagger || (PlacedFeet.Num() == 0 && !Pending.bActive));
	if (!Pulling || PullN < Limits.PullWalkFromN)
	{
		PullWalk.SinceS = Turned ? PullWalk.SinceS : -1.0;
		return;
	}
	if (PullWalk.SinceS < 0.0 || PullWalk.Holder != Pulling->Holder || PullWalk.Bone != Pulling->Bone)
	{
		// (A walk that goes to its stop stays as it is: only what is known of the pull begins anew.)
		PullWalk.HoldVel = FVector2D::ZeroVector;
		PullWalk.SinceS = ElapsedS;
		PullWalk.Holder = Pulling->Holder;
		PullWalk.Bone = Pulling->Bone;
		PullWalk.HoldLast = FVector2D(Pulling->PointCm.X, Pulling->PointCm.Y);
		PullWalk.HoldUpLast = Pulling->PointCm.Z;
		PullWalk.HoldVelUp = 0.0;
		PullWalk.FeltN = FVector2D(Pulling->PullN.X, Pulling->PullN.Y);
		return;
	}
	if (!Turned)
	{
		Follow(*Pulling);
	}
	// (The pull is followed whatever the body does; a walk begins once the body can be led. Before the walk the held part gives to the
	// hand, an arm stretching out: its point goes as the hand does. A tug is not told from a pull as it begins: the walk a tug begins
	// ends as the hand stops and holds on, in the first step.)
	if (!bFree || ElapsedS - PullWalk.SinceS < Limits.PullWalkWaitS - KINDA_SMALL_NUMBER || PullWalk.HoldVel.Size() < Limits.PullWalkMinMps * 100.0)
	{
		return;
	}
	// The way is the one the hand goes, if the pull is that way too (a hand that pushes the held part back is no pull along).
	const FVector2D Dir = PullWalk.HoldVel.GetSafeNormal();
	if ((PullWalk.FeltN.GetSafeNormal() | Dir) < AlongCos || !ReadWalkSpec())
	{
		return;
	}
	// A pull along the floor: a held point that goes up or down as much as along is an arm lifted, or the body's own arm moving in a
	// hand that stays, and neither leads the legs (an arm lifted by its forearm went 56 degrees from level and began a walk forward
	// that ended with the feet one before the other; a guarding arm drawn back in a hand that held it, 46 degrees, a walk back; the
	// sixteen pulls of the suite and the pull table's go 1 to 35 degrees from level as their walks begin). (A walk under way has shown it.)
	const double SteepDeg = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(PullWalk.HoldVelUp), PullWalk.HoldVel.Size()));
	if (!PullWalk.bActive && SteepDeg > Limits.PullWalkLevelDeg)
	{
		return;
	}
	// (A walk that goes to its stop is not turned back on itself: what pulls it back is the hand it has passed. Nor is a turned walk's
	// stop behind a hand that stopped and holds on led anew at all, decision 434: braking, its body drags the hand that holds it, and that
	// began a walk back to the hand and a second stop away from it.)
	if (PullWalk.bActive && ((Dir | PullWalk.Dir) < -AlongCos || PullWalk.bHeldStop))
	{
		return;
	}
	const FVector Facing = BodyFacing();
	const FVector2D Facing2(Facing.X, Facing.Y);
	// (The body's left is the facing turned from +y toward +x.)
	const double AngleDeg = -FMath::RadiansToDegrees(FMath::Atan2(Facing2 ^ Dir, Facing2 | Dir));
	double OffDeg = 0.0;
	const int32 WayIndex = WalkSpec.NearestWay(AngleDeg, OffDeg);
	if (!WalkSpec.Ways.IsValidIndex(WayIndex))
	{
		return;
	}
	// Decision 434 (balance.pull_walk_turn): a pull to a side is walked facing the hand, as a person pulled by the wrist walks: the way's
	// turned walk, a walk straight ahead laid part of the way round from the facing, its lay turning the rest over its first steps.
	const int32 TurnIndex = Limits.PullWalkTurn > 0.5 ? WalkSpec.TurnedWay(WayIndex) : INDEX_NONE;
	const int32 LedIndex = TurnIndex != INDEX_NONE ? TurnIndex : WayIndex;
	const FSandboxWalkWay& Way = WalkSpec.Ways[LedIndex];
	const bool bWalkFromStanding = !PullWalk.bActive;
	if (PullWalk.bActive)
	{
		// The lead ends where it is, its feet planted there, and the new walk is laid from that stance.
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk%s is left at %.3f s (%.2f s of it) for %s"), PullWalk.bStopping ? TEXT("'s stop") : TEXT(""), ElapsedS, ClipHold.TimeS,
			PullWalk.bStopping ? TEXT("a pull that leads again") : TEXT("the way the hand has turned"));
		ReleaseClipPose();
		const FPullWalk Tracked = PullWalk;
		PullWalk = FPullWalk();
		PullWalk.SinceS = Tracked.SinceS;
		PullWalk.Holder = Tracked.Holder;
		PullWalk.Bone = Tracked.Bone;
		PullWalk.HoldLast = Tracked.HoldLast;
		PullWalk.HoldUpLast = Tracked.HoldUpLast;
		PullWalk.HoldVelUp = Tracked.HoldVelUp;
		PullWalk.HoldVel = Tracked.HoldVel;
		PullWalk.FeltN = Tracked.FeltN;
	}
	// The clip is laid so that its own way lies along the pull: by the pull's way turned back by the way's angle.
	FString Error;
	bOwnLead = true;
	// (A turned walk's own way is straight ahead: laid with the first share of the angle from the facing to the pull, the rest to come.)
	const double TurnRestDeg = TurnIndex != INDEX_NONE ? (1.0 - Limits.PullWalkTurnFirstShare) * AngleDeg : 0.0;
	OwnLayFacing = TurnIndex != INDEX_NONE ? FQuat(FVector::UpVector, FMath::DegreesToRadians(TurnRestDeg)).RotateVector(FVector(Dir.X, Dir.Y, 0.0)) :
		FQuat(FVector::UpVector, FMath::DegreesToRadians(Way.AngleDeg)).RotateVector(FVector(Dir.X, Dir.Y, 0.0));
	bLaysOwnClip = true;
	bool bLed = SetClipPose(WalkSpec.ClipPath(Way.Start), 0.0, 1.0, Error, WholeShare);
	bLaysOwnClip = false;
	OwnLayFacing = FVector::ZeroVector;
	if (bLed && !IsClipLed())
	{
		// (The pose was taken and cannot lead: nothing of it stays.)
		ReleaseClipPose();
		bLed = false;
		Error = TEXT("the clip cannot lead the body");
	}
	if (!bLed)
	{
		bOwnLead = false;
		PullWalk = FPullWalk();
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: the pull's walk cannot be led: %s"), *Error);
		return;
	}
	// Until the pull is over the start runs on; it is never run out of: its last join is its end.
	const FSandboxWalkJoin& Last = Way.Joins.Last();
	ChainClipPose(WalkSpec.ClipPath(Last.Stop), Last.LeaveS, Last.FromS, true);
	// (The legs' muscles take the own lead's velocity share now, whatever else the lead's start pushes.)
	PushTuningToControls();
	PullWalk.bActive = true;
	PullWalk.BegunFromStandS = bWalkFromStanding ? ElapsedS : -1.0;
	PullWalk.StartPath = ClipHold.Path;
	PullWalk.Way = LedIndex;
	PullWalk.Dir = Dir;
	PullWalk.bTurned = TurnIndex != INDEX_NONE;
	PullWalk.TurnLeftDeg = TurnRestDeg;
	PullWalk.TurnDegPerS = Limits.PullWalkTurnS > 0.0 ? FMath::Abs(TurnRestDeg) / Limits.PullWalkTurnS : 0.0;
	if (TurnIndex != INDEX_NONE && Limits.PullWalkTurnS <= 0.0)
	{
		// (No time to turn over: the whole turn at once.)
		PullWalk.TurnDegPerS = FMath::Abs(TurnRestDeg) / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
	}
	++PullWalks;
	if (TurnIndex != INDEX_NONE)
	{
		++PullWalkTurns;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the walk is turned to the hand: '%s' laid %.0f degrees round from the facing, %.0f degrees more over %.2f s of the clip"),
			*Way.Name, AngleDeg - TurnRestDeg, TurnRestDeg, Limits.PullWalkTurnS);
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: a pull of %.0f N on %s leads the body from %.3f s: the hand goes %.2f m/s, %.0f degrees to the left of the facing, the way '%s' (%.0f degrees off it), through %s; the held point goes %.0f degrees from level"),
		PullN, *Pulling->Bone.ToString(), ElapsedS, PullWalk.HoldVel.Size() * 0.01, AngleDeg, *Way.Name, OffDeg, *Way.Start, SteepDeg);
}

void USandboxBodyController::UpdateFollow(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFollow);
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	if (FollowDueS < 0.0)
	{
		return;
	}
	// How long a follow that is due may wait to be asked for: a body that goes on stepping for longer keeps its feet
	// where they are, and the regrouping step sees to them later.
	constexpr double KeepS = 1.0;
	// (R4, balance.clip_lead_drop_needed_s: nor on a body just let go in the middle of a led step; a follow stood it on one foot while it
	// went on.)
	if (Limits.FollowStep <= 0.5 || !IsUpright() || PlacedFeet.Num() > 0 || ElapsedS > FollowDueS + KeepS || IsNeededStepsOnly())
	{
		FollowDueS = -1.0;
		return;
	}
	if (IsPushedOrHeld())
	{
		// Let go at once, not kept due: while a follow is due the body does not go back to standing, and a body that is
		// pushed needs to (standing, it leans into the push; staggering on, it was pushed off its feet again).
		FollowDueS = -1.0;
		return;
	}
	if (ElapsedS < FollowDueS - KINDA_SMALL_NUMBER || States.Now != ESandboxBodyState::Stagger || IsStepUnderWay() || bStepNeeded || StepChosen.bPending ||
		!Sense.Balance.bValid || Sense.Balance.FootForceN[0] <= 0.0 || Sense.Balance.FootForceN[1] <= 0.0)
	{
		return;
	}
	// R4 (balance.follow_wait_tilt_deg_per_s): not while the trunk still swings over the stance leg.
	if (Limits.FollowWaitTiltDegPerS > 0.0)
	{
		const FAssist* Pelvis = FindPelvisAssist();
		const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
		if (Body && Body->IsValidBodyInstance())
		{
			const FVector Spin = Body->GetUnrealWorldAngularVelocityInRadians();
			if (FMath::RadiansToDegrees(FVector2D(Spin.X, Spin.Y).Size()) > Limits.FollowWaitTiltDegPerS)
			{
				return;
			}
		}
	}
	// The quick follow (the owner, 29 November 2026: "the second foot must follow the first faster, as when a person has
	// been pushed; it should catch its balance with its feet, not just take a step"). A body that was pushed is still on
	// its way as its first foot comes down: the other foot lifts at once, with no weight shift, and swings as fast as a
	// recovery step to stand beside the first, if the capture point will be inside the support that gives when it
	// lands (balance.follow_quick_margin_cm). Tried in every tick for balance.follow_quick_s after the follow is due;
	// a body that is not carried over its first foot in that time follows the slow way below, with a weight shift.
	// Only after a chosen step, where the capture point was inside the support all along. After a step that was needed
	// the body is still being caught: followed at once after 80 N*s into the chest, it took five more steps where the
	// follow with its weight shift takes one.
	if (bQuickFollowAllowed && Limits.FollowQuickS > 0.0 && ElapsedS <= FollowDueS + Limits.FollowQuickS)
	{
		FVector QuickFootAt[2];
		FVector QuickStance;
		StanceError(QuickFootAt, QuickStance);
		const FVector SteppedAt = FlatFootPoint(1 - FollowSide);
		const FVector QuickTarget = FollowSide == 0 ? SteppedAt - QuickStance : SteppedAt + QuickStance;
		const FSandboxSensedBody* Foot = SenseBody(FootBoneName[FollowSide]);
		const double AwayCm = Foot && Foot->IsValidBodyInstance() ? FVector::Dist2D(Foot->GetUnrealWorldTransform().GetLocation(), QuickTarget) : 0.0;
		if (AwayCm <= (StepChosen.bAgain ? Limits.FollowQuickWidthCm : Limits.RegroupToleranceCm))
		{
			FollowDueS = -1.0;
			return;
		}
		FSandboxStepRecord Plan;
		TArray<FVector2D> Sole;
		if (PlanStep(FollowSide, Limits.StepTimeS, Plan, Sole))
		{
			// Decision 123: the quick follow is for a body the push still carries, going the way its first foot stepped as that
			// foot came down (0.35 m/s after 40 N*s into the back). One that is not (0.14 m/s after the step back from 30 N*s
			// into the chest, its capture point running forward, away from the back foot) is followed the slow way, with its
			// weight shift: the follow the owner said yes to on the first film. (Asked of it, the quick follow put the second
			// foot 15 cm forward, where a body that comes back over its front foot needed it, and a regrouping step after.)
			if (StepLog.Num() > 0)
			{
				const FSandboxStepRecord& First = StepLog.Last();
				const FVector2D StepWay = FVector2D(First.Target.X - First.From.X, First.Target.Y - First.From.Y).GetSafeNormal();
				const double AlongMps = FVector2D::DotProduct(FVector2D(Sense.Balance.Velocity.X, Sense.Balance.Velocity.Y), StepWay) / 100.0;
				if (!StepWay.IsNearlyZero() && AlongMps < Limits.FollowQuickCarriedMps)
				{
					FollowDueS = FMath::Min(FollowDueS, ElapsedS - Limits.FollowQuickS);
					return;
				}
			}
			// And it catches the body as well as standing beside the first foot: set down by balance.follow_quick_catch of
			// the way from beside the first foot to where a recovery step to the capture point would go. (Set down beside
			// it, the second foot stood under a body that went on at 0.3 m/s; and lifted with no weight shift, it left the
			// body over neither foot, which fell toward the lifted foot's side while it swung: a third step that way.)
			const FVector RecoveryAt = Plan.Target;
			FVector CatchTarget = QuickTarget;
			if (Limits.FollowQuickCatch > 0.0)
			{
				CatchTarget = FMath::Lerp(QuickTarget, FVector(Plan.Target.X, Plan.Target.Y, QuickTarget.Z), Limits.FollowQuickCatch);
				// Across the stance within balance.follow_quick_width_cm of its width from the first foot (decision 125's bound):
				// pushed sideways, the catch put the second foot 18.7 cm from the first for a stance of 26.4.
				const FVector2D Across = FVector2D(QuickTarget.X - SteppedAt.X, QuickTarget.Y - SteppedAt.Y);
				const double WidthCm = Across.Size();
				if (WidthCm > 1.0)
				{
					const FVector2D AcrossDir = Across / WidthCm;
					const FVector2D Offset(CatchTarget.X - SteppedAt.X, CatchTarget.Y - SteppedAt.Y);
					const double Now = FVector2D::DotProduct(Offset, AcrossDir);
					const double Kept = FMath::Clamp(Now, WidthCm - Limits.FollowQuickWidthCm, WidthCm + Limits.FollowQuickWidthCm);
					// And along the stance, fore and aft of the first foot, no more than balance.follow_quick_fore_aft_cm, so
					// that the catch ends with the feet even (the owner, 30 November 2026: "better that the catch of balance
					// ends with the feet even"; set where a recovery step would go, the second foot came down 17 cm short of
					// the first after 40 N*s into the back, and a regrouping step was made two seconds later).
					const FVector2D AlongDir(-AcrossDir.Y, AcrossDir.X);
					const double Along = FVector2D::DotProduct(Offset, AlongDir);
					const double AlongKept = FMath::Clamp(Along, -Limits.FollowQuickForeAftCm, Limits.FollowQuickForeAftCm);
					const FVector2D Moved2 = AcrossDir * (Kept - Now) + AlongDir * (AlongKept - Along);
					CatchTarget += FVector(Moved2, 0.0);
				}
			}
			const FVector2D Moved(CatchTarget.X - Plan.Target.X, CatchTarget.Y - Plan.Target.Y);
			for (FVector2D& Corner : Sole)
			{
				Corner += Moved;
			}
			FVector2D Landing;
			const double MarginCm = LandingMarginCm(FollowSide, Sole, Limits.StepTimeS, Landing);
			if (MarginCm >= Limits.FollowQuickMarginCm)
			{
				Plan.Target = FVector(CatchTarget.X, CatchTarget.Y, Plan.Target.Z);
				Plan.bReachLimited = false;
				Plan.bWidthLimited = false;
				Plan.Cross = 0;
				Plan.Pass = 0;
				Plan.AimOffsetCm = FVector2D::ZeroVector;
				Plan.bAsked = true;
				Plan.bRegroup = true;
				Plan.bFollow = true;
				Plan.bQuickFollow = true;
				Plan.CaptureAtLanding = Landing;
				Plan.PlannedMarginCm = MarginCm;
				FollowDueS = -1.0;
				++StaggerFollows;
				// The foot it comes to is anchored where it stands now, as for the slow follow.
				AnchorFeet(1 - FollowSide);
				bShiftHeld = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: %s follows at once, %.1f cm to beside the foot that stepped (the capture point %.1f cm inside the support to come), at %.3f s; a recovery step would go to (%.1f, %.1f), set down at (%.1f, %.1f); the capture point (%.1f, %.1f), the body going (%.2f, %.2f) m/s"),
					*FootBoneName[FollowSide].ToString(), AwayCm, MarginCm, ElapsedS, RecoveryAt.X, RecoveryAt.Y, CatchTarget.X, CatchTarget.Y,
					Sense.Balance.CapturePoint.X, Sense.Balance.CapturePoint.Y, Sense.Balance.Velocity.X / 100.0, Sense.Balance.Velocity.Y / 100.0);
				StartSwing(Plan, Sole, Limits.StepTimeS, false);
				return;
			}
		}
		return;
	}
	FollowDueS = -1.0;
	// The foot that stepped is anchored where it stands now: its anchor was set as it touched the floor, and a foot that
	// touches while the body still travels slides on (15 cm after a push of 80 N*s; the other foot then came to where
	// the anchor was, 18 cm behind the foot it was to stand beside, and a regrouping step had to put that right).
	AnchorFeet(1 - FollowSide);
	FVector FootAt[2];
	FVector Stance;
	const FVector Off = StanceError(FootAt, Stance);
	// After the second of two blows (decision 124) the passed foot comes back unless it is within balance.follow_quick_width_cm
	// already: 9 to 12 cm off counted as beside it by the regrouping step's tolerance, the body stood, and a regrouping step
	// brought the foot back 0.7 s later, the pause the owner had asked away ("at the end the right foot set back to the left").
	if (Off.Size2D() <= (StepChosen.bAgain && bFollowAfterChosen ? Limits.FollowQuickWidthCm : Limits.RegroupToleranceCm))
	{
		return;
	}
	const FVector Targets[2] = { FootAt[1] - Stance, FootAt[0] + Stance };
	if (RequestRegroupStep(FollowSide, Targets[FollowSide], true))
	{
		++StaggerFollows;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: the feet stand %.1f cm from their stance; %s follows the foot that stepped, at %.3f s"),
			Off.Size2D(), *FootBoneName[FollowSide].ToString(), ElapsedS);
	}
}

void USandboxBodyController::UpdateStep(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStep);
	const FSandboxBalanceTuning& Limits = Tuning.Balance;
	if (!IsUpright())
	{
		// A body that falls has let go of its feet already (EnterState).
		Swing.bActive = false;
		return;
	}
	// Legs placed from outside (a scenario's foot_target) are not the controller's to step with.
	if (PlacedFeet.Num() > 0 || !AnimInstance())
	{
		return;
	}

	if (Pending.bActive)
	{
		// The foot lifts once the weight is over the stance foot (the capture point within
		// balance.step_shift_ready_cm of its sole: it can carry the body alone while the other swings), or when
		// the shift has taken long enough.
		Pending.ElapsedS += DeltaTime;
		FVector2D Landing;
		if (Pending.Plan.bFollow)
		{
			// L2: the foot that follows is aimed, in every tick, at the place beside where the other foot stands now. While
			// the weight comes over, that foot may be drawn in under the body (16 cm after a step back of 51); aimed at
			// where it stood when the follow was asked for, a regrouping step had to put the stance right afterwards. The
			// lift below is judged on this target, the one the foot will go to.
			FVector FootAt[2];
			FVector Stance;
			StanceError(FootAt, Stance);
			const int32 StanceSide = 1 - Pending.Plan.Side;
			const FVector StanceAt = FlatFootPoint(StanceSide);
			const FVector NewTarget = Pending.Plan.Side == 0 ? StanceAt - Stance : StanceAt + Stance;
			const FVector2D Moved(NewTarget.X - Pending.Plan.Target.X, NewTarget.Y - Pending.Plan.Target.Y);
			for (FVector2D& Corner : Pending.TargetSole)
			{
				Corner += Moved;
			}
			Pending.Plan.Target = FVector(NewTarget.X, NewTarget.Y, Pending.Plan.Target.Z);
		}
		// A follow's swing takes balance.follow_time_s (a foot that catches up, not a step that is placed).
		double AskedTimeS = Pending.Plan.bFollow ? Limits.FollowTimeS : Limits.StepAskedTimeS;
		const double MarginCm = LandingMarginCm(Pending.Plan.Side, Pending.TargetSole, AskedTimeS, Landing);
		TArray<FVector2D> StanceSole;
		FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[1 - Pending.Plan.Side] }, Limits.SoleToleranceCm, StanceSole);
		const FVector2D Point = CaptureWithHeldPush(Sense.Balance);
		bool bOver = StanceSole.Num() > 0 && FSandboxBodyProbe::MarginInsidePolygon(StanceSole, Point) >= -Limits.StepShiftReadyCm;
		// R4 (balance.lift_by_com): and the centre of mass itself over the stance sole.
		if (bOver && Limits.LiftByCom > 0.5)
		{
			const double NeedCm = Limits.LiftComInsideCm > 0.0 ? Limits.LiftComInsideCm : -Limits.StepShiftReadyCm;
			bOver = FSandboxBodyProbe::MarginInsidePolygon(StanceSole, FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y)) >= NeedCm;
		}
		if (Pending.Plan.bChosen)
		{
			// L2 (balance.chosen_step): a chosen step waits for its weight shift as an asked one does, but no longer than
			// balance.chosen_step_shift_max_s, and gives way to a step that is needed. It is planned anew as the foot
			// lifts (the body has gone with the push meanwhile) and is aimed anew while it swings, as a recovery step is.
			if (bStepNeeded)
			{
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the chosen step gives way after %.2f s: a step is needed (capture point %.1f cm outside the support)"),
					Pending.ElapsedS, -LastDecisionMarginCm);
			}
			else if (bOver || Pending.ElapsedS >= Limits.ChosenStepShiftMaxS - KINDA_SMALL_NUMBER)
			{
				Pending.bActive = false;
				FSandboxStepRecord Plan;
				TArray<FVector2D> Sole;
				// The foot that was to carry the body may have left the floor meanwhile (a hand that holds an arm turned the
				// body onto the other foot): then that foot steps, the one that is free.
				int32 StepSide = Pending.Plan.Side;
				if (Sense.Balance.FootForceN[1 - StepSide] <= 0.0 && Sense.Balance.FootForceN[StepSide] > 0.0)
				{
					StepSide = 1 - StepSide;
				}
				if (Sense.Balance.FootForceN[1 - StepSide] > 0.0 &&
					PlanStep(StepSide, Limits.StepTimeS, Plan, Sole, nullptr, nullptr, 2, nullptr, &PendingLeastMove))
				{
					Plan.bChosen = true;
					Plan.bLed = Pending.Plan.bLed;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: weight shifted for %.3f s%s; the chosen step begins"), Pending.ElapsedS,
						bOver ? TEXT("") : TEXT(", not yet over the stance foot"));
					// The shift is held while the foot swings, unless the body went the other way and the other foot steps.
					bShiftHeld = StepSide == Pending.Plan.Side;
					ShiftAtLiftCm = ShiftCm;
					StartSwing(Plan, Sole, Limits.StepTimeS, true);
					Swing.LeastMove = PendingLeastMove;
				}
				else
				{
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the chosen step is not made: no foot carries the body for it (left %.0f N, right %.0f N), at %.3f s"),
						Sense.Balance.FootForceN[0], Sense.Balance.FootForceN[1], ElapsedS);
				}
			}
			else
			{
				return;
			}
		}
		else if (Pending.Plan.bRegroup)
		{
			// A regrouping step is not needed for balance, so its foot lifts only when the step will hold: the capture
			// point, where it will be when the foot lands, inside the support the step gives by balance.regroup_margin_cm.
			// That is a body on its way onto the stance foot, as a person pushes off the foot left behind, not one that
			// has come to rest over it. (Waiting for the centre of mass to stand over the stance sole took 0.5 to 1.2 s
			// and a pelvis's goal far beyond that foot; out of a deep lunge the body did not get there at all.) A body
			// that does not get that far keeps its feet where they are.
			bOver = MarginCm >= Limits.RegroupMarginCm;
			// Decision 370 (life.follow_lifted_s): a follow's foot that has left the floor already steps. The rule above keeps a loaded
			// foot down until the step will hold; from a wide straddle the body rose over the other foot with this one hanging
			// clear of the floor, the foreseen capture point (run away from the stance sole for the whole swing, as if nothing
			// held the body) never came inside, and the body tipped back onto the foot it had lifted.
			// The owner on the next film (the lift made "no difference"): what reads as dragging is before the swing. The foot, carrying
			// 230 N and then 35 N as the body rose over the other, slid 15 cm along the floor in 0.3 s before it had left it. A foot
			// that carries no more than life.follow_lifted_below_n counts as lifted.
			// Only a follow from a wide stance, life.follow_lifted_wide_cm or more to go: begun so early, the short follow after a
			// chosen step (16 cm, after 40 N*s into the back) left the body to a second step of 56 cm.
			const FSandboxSensedBody* PendingFoot = SenseBody(FootBoneName[Pending.Plan.Side]);
			const bool bWideFollow = Tuning.Life.FollowLiftedWideCm > 0.0 && PendingFoot && PendingFoot->IsValidBodyInstance() &&
				FVector::Dist2D(PendingFoot->GetUnrealWorldTransform().GetLocation(), Pending.Plan.Target) >= Tuning.Life.FollowLiftedWideCm;
			const double LiftedBelowN = bWideFollow ? Tuning.Life.FollowLiftedBelowN : 0.0;
			const bool bInAir = Sense.Balance.FootForceN[Pending.Plan.Side] <= LiftedBelowN && Sense.Balance.FootForceN[1 - Pending.Plan.Side] > LiftedBelowN;
			// The owner on that step's film (5 December 2026: "at the end he strangely drags the right foot to the left"): the foot came
			// in from 53 cm in 0.3 s, lifted as any step's, 8 cm, under a leg that stayed straight while the pelvis rose. Such a
			// follow lifts its foot life.follow_lifted_lift_cm, which bends the knee.
			Pending.bLiftedFollow = false;
			Pending.LiftedS = bInAir ? Pending.LiftedS + DeltaTime : 0.0;
			if (!bOver && Pending.Plan.bFollow && Tuning.Life.FollowLiftedS > 0.0 && Pending.LiftedS >= Tuning.Life.FollowLiftedS - KINDA_SMALL_NUMBER && !bStepNeeded)
			{
				// Only a body that is over where it will stand: the capture point as it is now inside the support the step gives.
				// (A body the push still carries has its rear foot off the floor too: followed at once, 0.15 s after its first
				// step came down, a body pushed with 80 N*s from a quarter was not caught by the foot set beside the first, and fell.)
				TArray<FVector2D> ToCome = StanceSole;
				ToCome.Append(Pending.TargetSole);
				TArray<FVector2D> Hull;
				FSandboxBodyProbe::ConvexHull2D(ToCome, Hull);
				const double NowCm = Hull.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(Hull, Point) : -1.0e6;
				if (NowCm >= Limits.RegroupMarginCm)
				{
					bOver = true;
					Pending.bLiftedFollow = bWideFollow;
					AskedTimeS = FMath::Min(AskedTimeS, Tuning.Life.FollowLiftedTimeS);
					++BehaviourView.LiftedFollows;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the step's foot has carried nothing for %.2f s: it steps, at %.3f s (the capture point %.1f cm inside the support to come, foreseen %.1f cm outside it)"),
						Pending.LiftedS, ElapsedS, NowCm, -MarginCm);
				}
			}
			// Decision 123: a follow after a chosen step shifts the weight for balance.follow_shift_min_s at least. (A body
			// whose legs yielded to the push came to rest over its front foot with its capture point there for a moment: the
			// shift was "done" in 0.011 s, the other foot lifted, and the body, its centre of mass still between the feet,
			// fell toward the lifted foot while it swung: a step of 38 cm back.)
			if (bOver && Pending.Plan.bFollow && bFollowAfterChosen && Pending.ElapsedS < Limits.FollowShiftMinS - KINDA_SMALL_NUMBER)
			{
				bOver = false;
			}
			// Audit 10 (life.regroup_shift_min_s): the same for a regrouping step that is no follow. (After a hand let go of an
			// arm the shift was "done" in 0.011 s with the stepping foot under 55% of the weight; the body went over the other
			// foot and out, and stepped 40 to 48 cm to the side with both arms out, in two runs of five.)
			if (bOver && !Pending.Plan.bFollow && Tuning.Life.RegroupShiftMinS > 0.0 && Pending.ElapsedS < Tuning.Life.RegroupShiftMinS - KINDA_SMALL_NUMBER)
			{
				bOver = false;
			}
			// L2 (balance.regroup_always, and every follow): a step that is needed is not kept waiting by one that is not.
			// (The body stood two seconds on one foot with the capture point 20 to 35 cm outside its support, waiting
			// for a weight shift that a wall did not let it make, and fell.)
			if (!bOver && bStepNeeded && (Limits.RegroupAlways > 0.5 || Pending.Plan.bFollow))
			{
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the step to the stance is given up after %.2f s: a step is needed (capture point %.1f cm outside the support)"),
					Pending.ElapsedS, -LastDecisionMarginCm);
			}
			else if (!bOver && Pending.Plan.bFollow && IsPushedOrHeld())
			{
				// A push or a hold that came after the follow was asked for: the body does not go on shifting its weight
				// against it; it stands (and leans into the push), and the regrouping step sees to the feet later.
				Pending.bActive = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the follow is given up after %.2f s: something pushes or holds the body"), Pending.ElapsedS);
				return;
			}
			else if (!bOver)
			{
				if (Pending.ElapsedS >= Limits.RegroupShiftMaxS - KINDA_SMALL_NUMBER)
				{
					Pending.bActive = false;
					if (!Pending.Plan.bFollow)
					{
						// A follow that is given up leaves the stance to the regrouping step of a body that stands quietly.
						RegroupLeft = 0;
					}
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the weight did not come over the stance foot in %.2f s; the feet stay where they are (capture point (%.1f, %.1f), wanted at (%.1f, %.1f); at landing (%.1f, %.1f), %.1f cm inside the support to come; swing foot carries %.0f N; pelvis lowered %.1f cm)"),
						Pending.ElapsedS, Point.X, Point.Y, RegroupPoint.X, RegroupPoint.Y, Landing.X, Landing.Y, MarginCm, Sense.Balance.FootForceN[Pending.Plan.Side], LowerCm);
				}
				return;
			}
		}
		if (!Pending.bActive)
		{
			// Given up above for a step that is needed (it is planned below, in this tick), or a chosen step that has begun.
		}
		else if (bOver || Pending.ElapsedS >= Limits.StepShiftMaxS - KINDA_SMALL_NUMBER)
		{
			Pending.bActive = false;
			if (Pending.Plan.bFollow)
			{
				// The foot the follow comes to is anchored where it stands as the other lifts (the target above was taken from there).
				const int32 StanceSide = 1 - Pending.Plan.Side;
				AnchorFeet(StanceSide);
			}
			Pending.Plan.CapturePoint = CaptureWithHeldPush(Sense.Balance);
			Pending.Plan.CaptureAtLanding = Landing;
			Pending.Plan.PlannedMarginCm = MarginCm;
			Pending.Plan.From = Mesh->GetBodyInstance(FootBoneName[Pending.Plan.Side])->GetUnrealWorldTransform().GetLocation();
			UE_LOG(LogSandbox, Display, TEXT("Body controller: weight shifted for %.3f s%s"), Pending.ElapsedS,
				bOver ? TEXT("") : TEXT(", not yet over the stance foot; the foot lifts anyway"));
			bShiftHeld = true;
			ShiftAtLiftCm = ShiftCm;
			StartSwing(Pending.Plan, Pending.TargetSole, AskedTimeS, false);
			if (Pending.bLiftedFollow && Tuning.Life.FollowLiftedLiftCm > 0.0)
			{
				Swing.LiftCm = FMath::Max(Swing.LiftCm, Tuning.Life.FollowLiftedLiftCm);
			}
		}
		else
		{
			return;
		}
	}

	if (!Swing.bActive)
	{
		// Recovery steps are the stagger's; a standing body steps only when asked to (RequestStep).
		// L2 (balance.chosen_step): or a step that a blow chose while no step was needed. A step that is needed takes the
		// chosen one's place.
		if (StepChosen.bPending && bStepNeeded)
		{
			StepChosen.bPending = false;
		}
		const bool bChosenNow = StepChosen.bPending && States.Now == ESandboxBodyState::Stagger;
		if (States.Now != ESandboxBodyState::Stagger || !(bStepNeeded || bChosenNow))
		{
			return;
		}
		const FVector2D LeastMove = bChosenNow ? StepChosen.Way * StepChosen.LeastCm : FVector2D::ZeroVector;
		// A chosen step again (decision 124) goes its least move beyond the foot that stepped last, the way of the push: the
		// second blow carries the body further. (Measured from where the other foot stood, it went 8.6 cm and stopped short of
		// the first foot: the body went 9 cm in all, and the second blow was hardly seen again.)
		FVector2D LeastMoves[2] = { LeastMove, LeastMove };
		if (bChosenNow && StepChosen.bAgain && StepLog.Num() > 0)
		{
			const FVector Last = FlatFootPoint(StepLog.Last().Side);
			for (int32 Each = 0; Each < 2; ++Each)
			{
				const FVector Here = FlatFootPoint(Each);
				const double BehindCm = FVector2D::DotProduct(FVector2D(Last.X - Here.X, Last.Y - Here.Y), StepChosen.Way);
				LeastMoves[Each] = StepChosen.Way * (StepChosen.LeastCm + FMath::Max(BehindCm, 0.0));
			}
		}
		FSandboxStepRecord Plans[2];
		TArray<FVector2D> Soles[2];
		// Only a foot whose other foot is on the floor can step: the body has to stand on something meanwhile.
		// (A blow that lifts one foot leaves that foot as the only one that can.)
		bool bPlanned[2] = { false, false };
		for (int32 Each = 0; Each < 2; ++Each)
		{
			bPlanned[Each] = Sense.Balance.FootForceN[1 - Each] > 0.0 &&
				PlanStep(Each, Limits.StepTimeS, Plans[Each], Soles[Each], nullptr, nullptr, 2, nullptr, bChosenNow ? &LeastMoves[Each] : nullptr);
			// L2: a chosen step is never made across the other foot. A push from a side takes the load off the far foot
			// for a moment, and the near foot, the one that should step out, has then nothing to stand on meanwhile: the
			// far foot's step across was the only one that could be planned (the push matrix's chest pushed to the left at
			// 30 N*s: a step across, and two more to undo it). Such a plan does not count; the request is kept and tried
			// again in the next tick, until the foot on the push's side can step or the request's time is up.
			// A chosen step again (decision 124) may pass the other foot the way of the push, never cross it: the foot that
			// stayed in front steps back past the one that stepped, as a person struck twice does.
			if (bChosenNow && bPlanned[Each] && (Plans[Each].Cross != 0 || (Plans[Each].Pass != 0 && !StepChosen.bAgain)))
			{
				bPlanned[Each] = false;
			}
			// And it is the other foot's: the foot that has just stepped does not step again; the request waits for the other
			// to bear its weight. (In the tick of the second blow the foot that had just landed carried nothing yet, the
			// other foot "could not" step, and the same foot stepped back again, 23 cm further, with the other 44 cm behind.)
			if (bChosenNow && StepChosen.bAgain && StepLog.Num() > 0 && Each == StepLog.Last().Side)
			{
				bPlanned[Each] = false;
			}
		}
		if (!bPlanned[0] && !bPlanned[1])
		{
			return;
		}
		int32 Side = 0;
		if (StaggerSteps > 0 && StepLog.Num() > 0 && bPlanned[1 - StepLog.Last().Side])
		{
			// Step after step, the feet take turns.
			Side = 1 - StepLog.Last().Side;
		}
		else if (Limits.LegStep > 0.5 && StruckLeg >= 0 && ElapsedS - StruckLegS <= 0.5 && bPlanned[StruckLeg])
		{
			// L2 (balance.leg_step; decision 97): a leg struck from the front or from behind a moment ago steps itself.
			Side = StruckLeg;
		}
		else if (bChosenNow && bPlanned[0] && bPlanned[1] && Limits.StraightStepFoot > 0.5 &&
			FMath::Abs(Plans[0].PlannedMarginCm - Plans[1].PlannedMarginCm) <= 5.0 && [this]()
			{
				// L2: a chosen step straight ahead or back (within 17 degrees of it) is made by the foot the tuning names,
				// unless the other foot's step would leave the capture point 5 cm further inside (a body held by one arm).
				FVector SupportLocation;
				FQuat SupportRotation;
				SupportFrame(SupportLocation, SupportRotation);
				const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
				return FMath::Abs(FVector2D::DotProduct(StepChosen.Way, FVector2D(Left3.X, Left3.Y))) <= 0.3;
			}())
		{
			Side = Limits.StraightStepFoot > 1.5 ? 1 : 0;
		}
		else if (bPlanned[0] && bPlanned[1])
		{
			// The first step is made by the foot that catches the capture point better, and of two that catch it
			// alike, by the one that has less far to go. Mirror-image pushes have to choose mirror-image feet, so
			// near-equal figures count as equal, and then the foot on the side the capture point runs to steps, or,
			// straight ahead or back, the one that carries less.
			constexpr double SameCm = 1.0;
			const double Way[2] = { (Plans[0].Target - Plans[0].From).Size2D(), (Plans[1].Target - Plans[1].From).Size2D() };
			// A step across the other foot is not held back: with the weight already on the near foot, lifting it
			// leaves the body on the far one, from which the capture point runs away much faster (40 cm out instead
			// of 15 after a push to the pelvis's side: to 81 cm by the landing instead of 51).
			if (FMath::Abs(Plans[0].PlannedMarginCm - Plans[1].PlannedMarginCm) > SameCm)
			{
				Side = Plans[0].PlannedMarginCm > Plans[1].PlannedMarginCm ? 0 : 1;
			}
			else if (Limits.StraightStepFoot > 0.5 && [this, &Plans]()
				{
					// L2 (balance.straight_step_foot): two feet that catch the capture point alike, and it runs ahead or back
					// within 17 degrees: the named foot, before the shorter way is asked (the owner named the right foot for a
					// push of 80 N*s into the chest; by the shorter way it was the left by a centimetre).
					FVector SupportLocation;
					FQuat SupportRotation;
					SupportFrame(SupportLocation, SupportRotation);
					const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
					const FVector2D Runs = Plans[0].CaptureAtLanding - FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y);
					return !Runs.IsNearlyZero() && FMath::Abs(FVector2D::DotProduct(Runs.GetSafeNormal(), FVector2D(Left3.X, Left3.Y))) <= 0.3;
				}())
			{
				Side = Limits.StraightStepFoot > 1.5 ? 1 : 0;
			}
			else if (FMath::Abs(Way[0] - Way[1]) > SameCm)
			{
				Side = Way[0] < Way[1] ? 0 : 1;
			}
			else
			{
				FVector SupportLocation;
				FQuat SupportRotation;
				SupportFrame(SupportLocation, SupportRotation);
				const FVector Left3 = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
				const FVector2D Runs = Plans[0].CaptureAtLanding - FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y);
				const double Sideways = FVector2D::DotProduct(Runs.GetSafeNormal(), FVector2D(Left3.X, Left3.Y));
				constexpr double StraightCos = 0.1;
				// L2 (balance.straight_step_foot): straight ahead or back, the foot the tuning names (0: the one that carries less).
				const int32 StraightSide = Limits.StraightStepFoot > 1.5 ? 1 : Limits.StraightStepFoot > 0.5 ? 0 : (Sense.Balance.FootForceN[0] <= Sense.Balance.FootForceN[1] ? 0 : 1);
				Side = FMath::Abs(Sideways) > StraightCos ? (Sideways > 0.0 ? 0 : 1) : StraightSide;
			}
		}
		else
		{
			Side = bPlanned[0] ? 0 : 1;
		}
		const int32 Other = 1 - Side;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: feet to step with: left %s (margin %.1f cm%s), right %s (margin %.1f cm%s)"),
			bPlanned[0] ? TEXT("can") : TEXT("cannot"), Plans[0].PlannedMarginCm, Plans[0].Cross != 0 ? TEXT(", across") : TEXT(""),
			bPlanned[1] ? TEXT("can") : TEXT("cannot"), Plans[1].PlannedMarginCm, Plans[1].Cross != 0 ? TEXT(", across") : TEXT(""));
		// The other foot has to be on the floor to carry the body, and after a step it has to have taken weight.
		const double OtherMinN = StaggerSteps > 0 ? Limits.FootContactMinN : 0.0;
		if (!bPlanned[Side] || Sense.Balance.FootForceN[Other] <= OtherMinN)
		{
			return;
		}
		if (bChosenNow)
		{
			// L2: the foot is chosen now; the weight goes over onto the other one first (lifted at once, with half the body's
			// weight on it, the foot came down 8 cm away and the body tipped to its side). The legs are solved over the
			// pelvis's goal, which moves toward the stance foot (UpdateShift), as for a step asked for.
			StepChosen.bPending = false;
			Plans[Side].bChosen = true;
			Plans[Side].bLed = StepChosen.bLed;
			Pending.bActive = true;
			Pending.Plan = Plans[Side];
			Pending.TargetSole = Soles[Side];
			Pending.ElapsedS = 0.0;
	Pending.LiftedS = 0.0;
			PendingLeastMove = LeastMoves[Side];
			for (int32 Each = 0; Each < 2; ++Each)
			{
				const FVector Point = Placement[Each].Mode != EPlacement::None ? Placement[Each].Point : FlatFootPoint(Each);
				PlaceFoot(Each, EPlacement::Planted, Point, EFrame::Stance, Limits.StepEaseS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: %s will make the chosen step, for %s %.1f %s (at least %.1f cm the way of the push); the weight goes over first, at %.3f s"),
				*FootBoneName[Side].ToString(), StepChosen.bLed ? TEXT("a pull of") : TEXT("a blow of"), StepChosen.Ns, StepChosen.bLed ? TEXT("N") : TEXT("N*s"), StepChosen.LeastCm, ElapsedS);
			return;
		}
		StartSwing(Plans[Side], Soles[Side], Limits.StepTimeS, true);
	}

	// The swing: the foot's point travels to the target, eased in and out, over an arc, and ends a little below
	// the floor, so that the leg sets the foot down on it whatever the pelvis has done meanwhile.
	Swing.ElapsedS += DeltaTime;
	const double DurationS = FMath::Max(Swing.DurationS, DeltaTime);
	const double Progress = FMath::Clamp(Swing.ElapsedS / DurationS, 0.0, 1.0);
	// Over the target by StepOverShare of the swing: up in the first half of that, then across at the top, then
	// down to below the floor in the rest.
	const double Over = FMath::Clamp(Limits.StepOverShare, KINDA_SMALL_NUMBER, 1.0 - KINDA_SMALL_NUMBER);
	// A recovery step is aimed anew, over the time it has left, until its foot starts down. Aimed once at the lift,
	// the capture point was taken to run away from the stance foot, which a blow had lifted off the floor for the
	// first 0.15 s: the step went 17 cm to the side of where the capture point went.
	if (Swing.bReaim && Progress < Over)
	{
		FSandboxStepRecord Aim;
		TArray<FVector2D> AimSole;
		const FVector2D KeepAim = StepLog.Last().AimOffsetCm;
		// A chosen step keeps its least move while no step is needed. Once one is (another blow, from another side), it is
		// aimed as any recovery step: at the capture point.
		if (PlanStep(Swing.Side, FMath::Max(DurationS - Swing.ElapsedS, 0.0), Aim, AimSole, &Swing.LiftSole, &Swing.From, Swing.Cross, &KeepAim,
			Swing.LeastMove.IsNearlyZero() || bStepNeeded ? nullptr : &Swing.LeastMove))
		{
			// balance.reaim_max_cm_per_s: a new aim moves the foot's point (the target times how far across the swing is) no faster
			// than that; the target and its sole go that far toward the aim, and the rest of the way in later ticks while the step is
			// still aimed. (A push held for a second let go while the foot was over its target: the capture point lost the push's
			// share at once, the aim went back 21 cm in a tick, the foot's point with it, and the thigh's target turned 28 degrees
			// in a frame.)
			const FVector2D Move(Aim.Target.X - Swing.Target.X, Aim.Target.Y - Swing.Target.Y);
			const double AcrossNow = FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / Over, 1.0));
			if (Limits.ReaimMaxCmPerS > 0.0 && Move.Size() * AcrossNow > Limits.ReaimMaxCmPerS * DeltaTime)
			{
				const FVector2D Kept = Move.GetSafeNormal() * (Limits.ReaimMaxCmPerS * DeltaTime / AcrossNow);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: the step in the air aimed anew by %.1f cm in a tick at %.3f s, %.0f%% across; its target moves %.1f cm"),
					Move.Size(), ElapsedS, 100.0 * AcrossNow, Kept.Size());
				for (FVector2D& Corner : AimSole)
				{
					Corner -= Move - Kept;
				}
				Aim.Target.X = Swing.Target.X + Kept.X;
				Aim.Target.Y = Swing.Target.Y + Kept.Y;
			}
			Swing.Target = Aim.Target;
			Swing.TargetSole = AimSole;
			FSandboxStepRecord& Record = StepLog.Last();
			Record.Target = Aim.Target;
			Record.bReachLimited = Aim.bReachLimited;
			Record.bWidthLimited = Aim.bWidthLimited;
			Record.Cross = Aim.Cross;
		}
	}
	const double Across =FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / Over, 1.0));
	// Down from balance.step_descent_share of the swing, which may begin before the foot is over its target: down only
	// after it (in the last 20% of a 0.25 s swing), the foot met the floor at 1.7 m/s with 1400 N, the slanted leg threw
	// the pelvis back, and a 30 N*s push caught with 10 cm to spare took a second step out of the other side.
	const double DescentFrom = FMath::Clamp(Limits.StepDescentShare, KINDA_SMALL_NUMBER, 1.0 - KINDA_SMALL_NUMBER);
	const double Descent = Progress > DescentFrom ? FMath::SmoothStep(0.0, 1.0, (Progress - DescentFrom) / (1.0 - DescentFrom)) : 0.0;
	// The foot leaves the floor at rest and speeds up. (Raised along a sine, it started at its fastest, 1.8 m/s, and the
	// leg drove its toe into the floor as it lifted: up to 3800 N, the stance foot thrown off the floor.)
	const double Rise = FMath::SmoothStep(0.0, 1.0, FMath::Min(Progress / (0.5 * Over), 1.0));
	// The swing leg stiffens over the swing's ease (Swing.EaseS: balance.step_ease_s, longer for a tilted pelvis), not at once.
	if (Swing.ElapsedS <= Swing.EaseS + DeltaTime)
	{
		PushTuningToControls();
	}
	const FVector LastPoint = Swing.Point;
	Swing.Across = Across;
	Swing.Descent = Descent;
	Swing.Point = FMath::Lerp(Swing.From, Swing.Target, Across) +
		FVector(0.0, 0.0, Swing.LiftCm * Rise * (1.0 - Descent) - Limits.StepPressCm * Descent);
	if (Swing.Pass != 0)
	{
		// Across the other foot: over the floor along a quadratic curve through the pass point (halfway), so that
		// the foot goes round the other foot instead of through it.
		const FVector2D From2(Swing.From.X, Swing.From.Y);
		const FVector2D Target2(Swing.Target.X, Swing.Target.Y);
		const FVector2D Control2 = 2.0 * Swing.PassPoint - 0.5 * (From2 + Target2);
		const FVector2D Curve = From2 * FMath::Square(1.0 - Across) + Control2 * (2.0 * Across * (1.0 - Across)) + Target2 * FMath::Square(Across);
		Swing.Point.X = Curve.X;
		Swing.Point.Y = Curve.Y;
	}
	Swing.Point += Swing.StartOffset * (1.0 - Across);
	Swing.VelocityCmS = DeltaTime > 0.0 ? (Swing.Point - LastPoint) / DeltaTime : FVector::ZeroVector;
	Placement[Swing.Side].Point = Swing.Point;
	// The swinging foot's assist follows the swing's point, moving: the world gives it no pull (PushTuningToControls), only its turn.
	for (const FAssist& Assist : Assists)
	{
		if (IsSwingFoot(Assist))
		{
			FPhysicsControlTarget Target;
			Target.TargetPosition = Swing.Point;
			Target.TargetVelocity = Swing.VelocityCmS;
			Target.TargetOrientation = Assist.Target.Rotator();
			Target.bApplyControlPointToTarget = true;
			Control->SetControlTarget(Assist.Control, Target);
		}
	}

	// Down once the foot touches the floor on its way down over the target, or when the swing has run twice its
	// time. A toe that brushes the floor on the way across is not a landing. Waiting for the swing's end instead,
	// a foot that touched early with its toe (a step back) or its edge (a step to the side) was driven on into the
	// floor by the stiffened swing leg: 2900 N, both feet off the floor, the foot thrown off again.
	const bool bTouched = Progress >= FMath::Min(Over, DescentFrom) && Sense.Balance.FootForceN[Swing.Side] > 0.0;
	if (bTouched || Swing.ElapsedS >= 2.0 * DurationS)
	{
		Swing.bActive = false;
		bShiftHeld = false;
		FSandboxStepRecord& Record = StepLog.Last();
		if (Record.bRegroup)
		{
			// The anchors glide to the new support from where the body is (FollowSupport), which is where the shift
			// took it: what is left of the shift would be counted twice.
			ShiftCm = FVector2D::ZeroVector;
		}
		const FSandboxSensedBody* Landed = SenseBody(FootBoneName[Swing.Side]);
		Record.LandS = ElapsedS;
		if (!Record.bRegroup && !Record.bAsked && States.Now == ESandboxBodyState::Stagger)
		{
			LastStaggerLandS = ElapsedS;
		}
		Record.bTouched = bTouched;
		Record.Landed = Landed ? Landed->GetUnrealWorldTransform().GetLocation() : Swing.Target;
		Record.CaptureAtTouch = CaptureWithHeldPush(Sense.Balance);
		Record.MarginAtTouchCm = LastDecisionMarginCm;
		// L2 (balance.follow_step): after a step for balance the other foot follows; a later such step moves the follow to its own landing.
		// Not after a step that was asked for from outside (a scenario's step event, a session's): that step is the whole of what was asked.
		if (Limits.FollowStep > 0.5 && !Record.bRegroup && !Record.bAsked && States.Now == ESandboxBodyState::Stagger && (Record.Cross != 0 || (Record.Pass != 0 && !Record.bChosen)))
		{
			// A step across the other foot is not followed: the legs stand crossed, and the foot that would follow has to
			// come round the one it follows. The regrouping step sees to crossed legs, by the foot whose move leaves the
			// stance under the body. (Followed, a body pushed sideways on a floor that grips took three more steps and was
			// still stepping when the run ended.) A chosen step that passed the other foot is followed: only the second of two
			// blows makes one (decision 124), and the foot it passed comes back beside it (not followed, the body stood and a
			// regrouping step brought that foot back 0.9 s later).
			FollowDueS = -1.0;
			LastBalanceStepSide = -1;
		}
		else if (Limits.FollowStep > 0.5 && !Record.bRegroup && !Record.bAsked && States.Now == ESandboxBodyState::Stagger)
		{
			constexpr int32 MaxFollows = 2;
			// After a chosen step the follow is due at once (the quick follow is tried from the landing on); after a step
			// that was needed, balance.follow_wait_s later. (Asked for 0.02 s after the landing of a step that caught
			// 80 N*s, the follow lifted at once on a body still going back, and it took five more steps, once fell,
			// with command jumps of 540 N*m; a tenth of a second later the same follow takes one step.)
			FollowDueS = StaggerFollows < MaxFollows ? ElapsedS + (Record.bChosen ? 0.0 : Limits.FollowWaitS) : -1.0;
			FollowSide = 1 - Swing.Side;
			bFollowAfterChosen = Record.bChosen;
			// R4 (balance.quick_follow_after_needed): the quick follow may be tried after a needed step too (its gate alone; the
			// hold-back of the planted legs, the slow follow's shift and the width a follow is judged by stay a chosen step's).
			bQuickFollowAllowed = Record.bChosen || Limits.QuickFollowAfterNeeded > 0.5;
			LastBalanceStepSide = Swing.Side;
			LastBalanceStepS = ElapsedS;
		}
		else if (Record.bRegroup)
		{
			// The stance has been seen to: the next regrouping step, if one is needed, is the foot's whose move leaves the feet under the body.
			LastBalanceStepSide = -1;
		}
		// Both feet stand where they are now, and both legs are solved as the stance leg was: the pelvis upright
		// at its height, balance.stance_follow of the way from its anchor (which glides to the new support from
		// now on) to where it is. Fully at the anchor, a leg reaching back toward a foot behind a body that is
		// ahead of its anchor is asked for too short a reach and lifts that foot. Over AnchorFollowS, so that no
		// leg's target jumps.
		// A body that is standing (a step asked for) goes straight over to the posture over its anchors.
		const int32 Other = 1 - Swing.Side;
		const EFrame Planted = States.Now == ESandboxBodyState::Stagger ? EFrame::Stance : EFrame::Anchor;
		// Where the other foot stands now: it may have turned or slid under the body while this one swung.
		const FSandboxSensedBody* OtherFoot = SenseBody(FootBoneName[Other]);
		const FVector OtherAt = OtherFoot ? OtherFoot->GetUnrealWorldTransform().GetLocation() : Placement[Other].Point;
		// Both points go over from where the legs were solved for to where the feet are, over AnchorFollowS as the frames
		// do. (Moved at once, a stance foot that had been carried 20 cm off its point while the body was off the floor
		// had its leg's target jump by that much, and the next step lifted that leg from there.)
		const FVector WasPoint[2] = { Placement[0].GlidedPoint(), Placement[1].GlidedPoint() };
		const bool bWasPlaced[2] = { Placement[0].Mode != EPlacement::None, Placement[1].Mode != EPlacement::None };
		PlaceFoot(Swing.Side, EPlacement::Planted, FVector(Record.Landed.X, Record.Landed.Y, Swing.Target.Z), Planted, Limits.AnchorFollowS, nullptr, true);
		// From the height the bone touched at down to the planted one: the sole comes down onto the floor.
		// A swing that ran out of time without touching the floor has not landed where its bone hangs: it settles from where its leg
		// was solved for. (Settled from the bone, 11 cm over the point the leg was going to, the target rose that much in a tick, the
		// next step of the same foot began there, and the thigh's command jumped by 502 N*m: FR-67, the get-up held by two hands.)
		Placement[Swing.Side].SettleCm = (Limits.SettleSmooth > 0.5 || !bTouched) ? WasPoint[Swing.Side].Z - Swing.Target.Z : FMath::Max(Record.Landed.Z - Swing.Target.Z, 0.0);
		Placement[Swing.Side].SettleS = Limits.StepSettleS;
		// The planned sole where the foot landed: what the decisions count as its support while it settles.
		LandedSole = Swing.TargetSole;
		for (FVector2D& Corner : LandedSole)
		{
			Corner += FVector2D(Record.Landed.X - Swing.Target.X, Record.Landed.Y - Swing.Target.Y);
		}
		LandedSoleSide = Swing.Side;
		LandedSoleUntilS = ElapsedS + Limits.StepSettleS;
		LandedSoleAtS = ElapsedS;
		bLandedSoleTouched = bTouched;
		PlaceFoot(Other, EPlacement::Planted, FVector(OtherAt.X, OtherAt.Y, FlatFootPoint(Other).Z), Planted, Limits.AnchorFollowS, nullptr, true);
		for (int32 Each = 0; Each < 2; ++Each)
		{
			if (bWasPlaced[Each])
			{
				// The landed foot glides only across: its height is the settling's.
				FFootPlacement& Foot = Placement[Each];
				Foot.GlideFrom = Each == Swing.Side ? FVector(WasPoint[Each].X, WasPoint[Each].Y, Foot.Point.Z) : WasPoint[Each];
				Foot.GlideElapsedS = 0.0;
				Foot.GlideS = Limits.AnchorFollowS;
			}
		}
		// The assist's control of the landed foot was led along the swing, with the swing's velocity: it is planted
		// where the foot is now (FollowSupport may have done so as the foot touched, before the swing's last
		// guidance in the same tick overwrote it).
		if (Landed && Landed->IsValidBodyInstance())
		{
			AnchorFeet(Swing.Side);
		}
		PushTuningToControls();
		UE_LOG(LogSandbox, Display, TEXT("Body controller: step %d landed at %.3f s, %.1f cm from its target%s"),
			Record.Number, ElapsedS, FVector::Dist2D(Record.Landed, Record.Target), bTouched ? TEXT("") : TEXT(" (never touched the floor)"));
	}
}

void USandboxBodyController::OnBodyHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	SANDBOX_TIMED_SCOPE(OnBodyHit, BodyHit);
	// An arm resting against the character's own side is neither a hit nor support.
	if (!bStarted || !OtherComponent || OtherComponent == Mesh)
	{
		// L3 (behaviour.palm_hold): but what a hand that lays its palm presses on the struck body with is summed, for the hold's own
		// use (nothing at all while no palm holds).
		if (bStarted && OtherComponent == Mesh && (PalmRun[0].bPlaced || PalmRun[1].bPlaced))
		{
			static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
			for (int32 Side = 0; Side < 2; ++Side)
			{
				// Counted from the hand's side only: a contact between two of the body's parts is told to both of them (the
				// reading of 29 November: taken from either side, every press was summed twice). A hand that lies on the other
				// hand of the same hold touches too.
				const FName Other = Hit.MyBoneName == Hands[Side] ? Hit.BoneName : NAME_None;
				const bool bOnOtherHand = Other == Hands[1 - Side] && PalmRun[1 - Side].bPlaced &&
					(PalmRun[1 - Side].Bone == PalmRun[Side].Bone || (IsTrunkBone(PalmRun[1 - Side].Bone) && IsTrunkBone(PalmRun[Side].Bone)));
				if (PalmRun[Side].bPlaced && !Other.IsNone() && (Other == PalmRun[Side].Bone || (IsTrunkBone(Other) && IsTrunkBone(PalmRun[Side].Bone))))
				{
					PalmRun[Side].FrameNs += NormalImpulse.Size() * 0.01;
				}
				else if (PalmRun[Side].bPlaced && bOnOtherHand)
				{
					// Kept apart (the second reading of 29 November): summed with the body's, every hold of two palms read the
					// hands' press on each other as a press on the trunk, the same figure for both hands.
					PalmRun[Side].FrameHandNs += NormalImpulse.Size() * 0.01;
				}
			}
		}
		return;
	}
	// One report per pair of bodies and substep, in kg*cm/s. The impulse vector's sign follows the order
	// the solver holds the pair in; the normal is always given from this body's side, so the two together
	// give impulses that add up properly when one hand touches several of the character's bodies.
	const FVector ImpulseNs = Hit.ImpactNormal * (NormalImpulse.Size() * 0.01);

	// A hit is a contact with another body that moves under physics: a hand, a thrown prop. The floor
	// under the feet pushes back with the character's whole weight in every step and is no hit: it is what
	// the body stands on, and is kept for the sense of balance.
	// With reactions.thing_support, so is a thing with mass that pushes up on the body no harder in a substep
	// than standing or lying on it does (the owner's rule: a steady force from below is support, a sharp
	// impulse from the side or above is a hit). The body does not know what the thing is; a hand under a foot
	// reads the same.
	const bool bSimulated = OtherComponent->IsSimulatingPhysics(Hit.BoneName);
	const double SizeNs = ImpulseNs.Size();
	// What supports has a weight of its own and is not itself on its way up: a thing that stands, lies or is shoved aside
	// does, a hand has no weight (its gravity is off) and a thing thrown from below comes up at more than this. How hard
	// it pushes does not tell them apart: a fall onto a table is a hard push, and so is an uppercut.
	const bool bHasWeight = bSimulated && OtherComponent->IsGravityEnabled();
	// Decision 504 (reactions.fell_by_speed_min_kg): a light thing's speed fells nothing by itself.
	const bool bLightThing = Tuning.Reactions.FellBySpeedMinKg > 0.0 && bHasWeight && OtherComponent->GetMass() < Tuning.Reactions.FellBySpeedMinKg;
	const bool bThingSupports = bSimulated && Tuning.Reactions.ThingSupport > 0.5 && SizeNs > 0.0 && bHasWeight && ImpulseNs.Z >= 0.7 * SizeNs &&
		OtherComponent->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint, Hit.BoneName).Z <= Tuning.Reactions.ThingSupportMaxUpMps * 100.0;
	if (!bSimulated || bThingSupports)
	{
		if (IsFootBone(Hit.MyBoneName))
		{
			const FVector ThingCmS = bThingSupports ? OtherComponent->GetPhysicsLinearVelocityAtPoint(Hit.ImpactPoint, Hit.BoneName) : FVector::ZeroVector;
			const double PushNs = FMath::Max(ImpulseNs.Z, 0.0);
			SupportVelocitySum += FVector2D(ThingCmS.X, ThingCmS.Y) * PushNs;
			SupportVelocityWeight += PushNs;
		}
		bWorldTouched = true;
		// The trunk or the head on the floor: what a fall ends with (UpdateState lets the muscles go after it).
		const ESandboxMuscleGroup Group = GroupOf(Hit.MyBoneName);
		// L2 (balance.regroup_always), a sum only: what the world presses on besides the feet and the shins (a wall against
		// a shoulder, a table's edge against a thigh).
		if ((Group != ESandboxMuscleGroup::Legs && Group != ESandboxMuscleGroup::Toes) || Hit.MyBoneName == ThighBoneName[0] || Hit.MyBoneName == ThighBoneName[1])
		{
			HeldFrameNs += SizeNs;
		}
		bTrunkTouched = bTrunkTouched || Group == ESandboxMuscleGroup::Spine || Group == ESandboxMuscleGroup::Neck;
		if (Group == ESandboxMuscleGroup::Arms && bFallAiming)
		{
			const FSandboxBoneFacts Bone = BoneTable.Of(Hit.MyBoneName);
			if (Bone.bHandOrForearm)
			{
				bHandTouchedFrame[Bone.Side == 1 ? 1 : 0] = true;
			}
		}
		// R3: a hand or a forearm that meets the world while the body falls (kept apart from N6's, which only its reach reads).
		if (Group == ESandboxMuscleGroup::Arms && FallRun.bActive)
		{
			const FSandboxBoneFacts Bone = BoneTable.Of(Hit.MyBoneName);
			if (Bone.bHandOrForearm)
			{
				FallRun.bTouchFrame[Bone.Side == 1 ? 1 : 0] = true;
			}
		}
		const FSandboxSensedBody* Body = SenseBody(Hit.MyBoneName);
		if (Body && Sense.SupportImpulseNs.IsValidIndex(Body->InstanceBodyIndex))
		{
			Sense.SupportImpulseNs[Body->InstanceBodyIndex] += ImpulseNs;
		}
		return;
	}
	// Decision 199 (reactions.hit_by_speed): what of this contact the thing brought coming at the body too slowly to strike it is a press.
	if (Tuning.Reactions.HitBySpeed > 0.5 && SizeNs > 0.0)
	{
		const double ShareNow = HitShareBySpeed(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
		// One contact, by how it began: within the flinch's window after it began, the speed it came at then holds.
		FComingContact* Contact = ComingContacts.FindByPredicate([OtherComponent](const FComingContact& Seen) { return Seen.Component.Get() == OtherComponent; });
		if (!Contact)
		{
			Contact = &ComingContacts.AddDefaulted_GetRef();
			Contact->Component = OtherComponent;
			Contact->LastS = -1.0e9;
		}
		if (ElapsedS - Contact->LastS > Tuning.Thresholds.FlinchWindowS)
		{
			Contact->StartS = ElapsedS;
			Contact->StartShare = ShareNow;
		}
		Contact->LastS = ElapsedS;
		// Decision 506 (reactions.fell_by_speed_driven_share): a light thing that has brought more than that share of its own momentum
		// has a hand behind it and keeps the rules of speed; only a free one loses them (decision 504).
		bool bLightFree = bLightThing;
		if (bLightThing && Tuning.Reactions.FellBySpeedDrivenShare > 0.0)
		{
			// One blow: begun anew with the contact, and also the flinch's window after it began (a thing that rests on the body and
			// presses would otherwise add up to a driven one).
			if (Contact->BlowStartS < Contact->StartS || ElapsedS - Contact->BlowStartS > Tuning.Thresholds.FlinchWindowS)
			{
				Contact->BlowStartS = ElapsedS;
				Contact->BlowNs = 0.0;
				Contact->ComesMps = 0.0;
				Contact->HeadMps = 0.0;
				Contact->LegMps[0] = 0.0;
				Contact->LegMps[1] = 0.0;
			}
			const double ThingMps = ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
			Contact->BlowNs += SizeNs;
			Contact->ComesMps = FMath::Max(Contact->ComesMps, ThingMps);
			if (GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Neck)
			{
				Contact->HeadMps = FMath::Max(Contact->HeadMps, ThingMps);
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (Hit.MyBoneName == CalfBoneName[Side] || Hit.MyBoneName == FootBoneName[Side] || (IsFootBone(Hit.MyBoneName) && BoneTable.SideOf(Hit.MyBoneName) == Side))
				{
					Contact->LegMps[Side] = FMath::Max(Contact->LegMps[Side], ThingMps);
				}
			}
			bLightFree = Contact->BlowNs <= Tuning.Reactions.FellBySpeedDrivenShare * OtherComponent->GetMass() * Contact->ComesMps;
		}
		const double Share = ElapsedS - Contact->StartS <= Tuning.Thresholds.FlinchWindowS ? FMath::Max(Contact->StartShare, ShareNow) : ShareNow;
		FrameSlowNs += SizeNs * (1.0 - Share);
		// FR-46 by speed (reactions.sweep_fell_from_mps): how fast the thing came at a lower leg (read here, judged with the leg's blow; read
		// in every run for the sweep table, which reports it: nothing here moves a body).
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (Hit.MyBoneName == CalfBoneName[Side] || Hit.MyBoneName == FootBoneName[Side] || (IsFootBone(Hit.MyBoneName) && BoneTable.SideOf(Hit.MyBoneName) == Side))
				{
					const double Mps = ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
					// One blow's speed, as the leg's sum: begun anew after the flinch's window without a contact, and also that long after
					// it began (a foot that keeps pressing on a shin would otherwise keep the speed it came with for good; the second reading).
					if (ElapsedS - LegComesS[Side] > Tuning.Thresholds.FlinchWindowS || ElapsedS - LegComesStartS[Side] > Tuning.Thresholds.FlinchWindowS)
					{
						LegComesMps[Side] = 0.0;
						LegComesStartS[Side] = ElapsedS;
					}
					LegComesMps[Side] = FMath::Max(LegComesMps[Side], bLightFree ? 0.0 : bLightThing ? FMath::Max(Mps, Contact->LegMps[Side]) : Mps);
					LegComesS[Side] = ElapsedS;
					LegComesMaxMps[Side] = FMath::Max(LegComesMaxMps[Side], Mps);
				}
			}
			// Decision 507 (reactions.sharp_leg_thing_ns): how fast a thing with weight came at a leg (read only while the switch is on).
			if (Tuning.Reactions.SharpLegThingNs > 0.0 && bHasWeight && GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Legs)
			{
				if (ElapsedS - LegThingComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - LegThingComesStartS > Tuning.Thresholds.FlinchWindowS)
				{
					LegThingComesMps = 0.0;
					LegThingComesStartS = ElapsedS;
				}
				LegThingComesMps = FMath::Max(LegThingComesMps, ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				LegThingComesS = ElapsedS;
			}
			// Decision 525 (behaviour.look_thing_ns): how fast a thing with weight that no hand holds came at the body (read only while on).
			if (Tuning.Behaviour.LookThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")))
			{
				if (ElapsedS - LookThingComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - LookThingComesStartS > Tuning.Thresholds.FlinchWindowS)
				{
					LookThingComesMps = 0.0;
					LookThingComesStartS = ElapsedS;
				}
				LookThingComesMps = FMath::Max(LookThingComesMps, ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				LookThingComesS = ElapsedS;
			}
			// Decision 530 (behaviour.look_down_struck): a thing with weight that no hand holds on a leg or a foot (a hand has no gravity; a
			// bat the player swings down on a thigh is his blow, looked at as his).
			if (Tuning.Behaviour.LookDownStruck > 0.5 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				(GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Legs || GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Toes))
			{
				DownThingS = ElapsedS;
			}
			// Decision 522 (balance.lead_trip_ns): a led leg that runs into a thing with weight, not a light one, trips the body: the lead is
			// dropped at once, the step under way not finished (the thing is in its way), and the body is its own.
			// (A thing in the way, not one thrown at the leg: one that comes at it faster than a person's foot meets a thing that lies still is a
			// hit, answered by the hit's rules. Fixed: it only tells "lying in the way" from "thrown".)
			// (Not a thing the player holds, SandboxHeld: that is a push of the player's, not a thing lying in the way. A toe counts as the leg.)
			constexpr double TripThingMaxMps = 1.0;
			const ESandboxMuscleGroup TripGroup = GroupOf(Hit.MyBoneName);
			if (Tuning.Balance.LeadTripNs > 0.0 && bHasWeight && !bLightThing && IsClipLed() && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				(TripGroup == ESandboxMuscleGroup::Legs || TripGroup == ESandboxMuscleGroup::Toes) &&
				ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs) < TripThingMaxMps)
			{
				// (Summed over the window from its first contact, as every sum here: a foot that keeps pushing a thing slowly along is not
				// tripped by the push's length.)
				if (ElapsedS - LeadTripLastS > Tuning.Thresholds.FlinchWindowS || ElapsedS - LeadTripStartS > Tuning.Thresholds.FlinchWindowS)
				{
					LeadTripSumNs = 0.0;
					LeadTripStartS = ElapsedS;
				}
				LeadTripSumNs += SizeNs;
				LeadTripLastS = ElapsedS;
				if (LeadTripSumNs >= Tuning.Balance.LeadTripNs)
				{
					++LeadTrips;
					bLeadTripped = true;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the led %s runs into %s with %.1f N*s at %.3f s: the body is tripped"),
						*Hit.MyBoneName.ToString(), *GetNameSafe(OtherComponent), LeadTripSumNs, ElapsedS);
					LeadTripSumNs = 0.0;
					// (Dropped in the tick, as a hit's drop is: changing the body's state inside the contact's dispatch let the contacts
					// after it in the same dispatch see a body no longer led; the night's last reading.)
					bLeadTripDue = true;
					LeadTripWhy = FString::Printf(TEXT("its %s ran into a thing on its way"), *Hit.MyBoneName.ToString());
				}
			}
			// Decision 519 (reactions.sharp_arm_thing_ns): how fast a free thing with weight came at an arm (read only while the switch is on).
			if (Tuning.Reactions.SharpArmThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld")) &&
				GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Arms)
			{
				if (ElapsedS - ArmThingComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - ArmThingComesStartS > Tuning.Thresholds.FlinchWindowS)
				{
					ArmThingComesMps = 0.0;
					ArmThingComesStartS = ElapsedS;
				}
				ArmThingComesMps = FMath::Max(ArmThingComesMps, ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs));
				ArmThingComesS = ElapsedS;
			}
			// A knockdown by speed (reactions.knockdown_head_from_mps): how fast the thing came at the head, as at a lower leg above (read in
			// every run, control.head_comes_upright_mps).
			if (GroupOf(Hit.MyBoneName) == ESandboxMuscleGroup::Neck)
			{
				const double Mps = ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
				if (ElapsedS - HeadComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - HeadComesStartS > Tuning.Thresholds.FlinchWindowS)
				{
					HeadComesMps = 0.0;
					HeadComesStartS = ElapsedS;
				}
				HeadComesMps = FMath::Max(HeadComesMps, bLightFree ? 0.0 : bLightThing ? FMath::Max(Mps, Contact->HeadMps) : Mps);
				HeadComesS = ElapsedS;
				// Decision 501 (reactions.sharp_head_thing_ns, knockdown_head_speed_hands_only): the same, kept apart for a thing with
				// weight and for a hand (read only while either switch is on).
				if (Tuning.Reactions.SharpHeadThingNs > 0.0 || Tuning.Reactions.KnockdownHeadSpeedHandsOnly > 0.5)
				{
					double& ComesMps = bHasWeight ? HeadThingComesMps : HeadHandComesMps;
					double& ComesS = bHasWeight ? HeadThingComesS : HeadHandComesS;
					double& ComesStartS = bHasWeight ? HeadThingComesStartS : HeadHandComesStartS;
					if (ElapsedS - ComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - ComesStartS > Tuning.Thresholds.FlinchWindowS)
					{
						ComesMps = 0.0;
						ComesStartS = ElapsedS;
					}
					ComesMps = FMath::Max(ComesMps, Mps);
					ComesS = ElapsedS;
				}
				if (States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger)
				{
					HeadComesMaxMps = FMath::Max(HeadComesMaxMps, Mps);
				}
			}
			// A sharp blow on the trunk (reactions.sharp_from_mps): how fast the thing came at the trunk, as at the head above (read only
			// while the switch is on).
			// Decision 515: a thing with weight that no hand holds is kept apart while reactions.sharp_trunk_thing_ns is over 0. A hand that
			// holds a thing tags it "SandboxHeld", once a hand (FSandboxGrabJoint); the body reads the tag as it reads the thing's gravity.
			if (Tuning.Reactions.SharpFromMps > 0.0 && IsTrunkBone(Hit.MyBoneName))
			{
				const double Mps = ComesMpsOf(OtherComponent, Hit.ImpactPoint, ImpulseNs / SizeNs);
				// Decision 520 (reactions.sharp_trunk_light_ns): a light thing no hand drives is kept apart from both, first.
				const bool bLight = Tuning.Reactions.SharpTrunkLightNs > 0.0 && bLightFree && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld"));
				const bool bFreeThing = !bLight && Tuning.Reactions.SharpTrunkThingNs > 0.0 && bHasWeight && !OtherComponent->ComponentHasTag(TEXT("SandboxHeld"));
				double& ComesMps = bLight ? TrunkLightComesMps : bFreeThing ? TrunkThingComesMps : TrunkComesMps;
				double& ComesS = bLight ? TrunkLightComesS : bFreeThing ? TrunkThingComesS : TrunkComesS;
				double& ComesStartS = bLight ? TrunkLightComesStartS : bFreeThing ? TrunkThingComesStartS : TrunkComesStartS;
				if (ElapsedS - ComesS > Tuning.Thresholds.FlinchWindowS || ElapsedS - ComesStartS > Tuning.Thresholds.FlinchWindowS)
				{
					ComesMps = 0.0;
					ComesStartS = ElapsedS;
				}
				ComesMps = FMath::Max(ComesMps, Mps);
				ComesS = ElapsedS;
			}
		}
	}
	ContactImpulseNs += ImpulseNs.Size();
	++ContactReports;
	FeelImpulse(Hit.MyBoneName, ImpulseNs, Hit.ImpactPoint);
}

void USandboxBodyController::FeelImpulse(FName Bone, const FVector& ImpulseNs, const FVector& PointCm)
{
	FrameImpulseNs += ImpulseNs;
	FrameSizeNs += ImpulseNs.Size();
	FrameMomentNsCm += FVector2D(ImpulseNs.X, ImpulseNs.Y) * (PointCm.Z - LastSupportHeightCm);
	if (ImpulseNs.Size() > FrameBoneImpulseNs)
	{
		FrameBoneImpulseNs = ImpulseNs.Size();
		FrameBone = Bone;
		FramePointBone = Bone;
		FramePointCm = PointCm;
		FramePointS = ElapsedS;
	}
}

bool USandboxBodyController::IsIntoBelly(FName Bone, const FVector& PointCm, const FVector& HitNs) const
{
	// The trunk only (an arm that hangs in front of the belly is an arm), from the front, and between two
	// shares of the line from the pelvis's joint to the neck's: the belly and the solar plexus, not the chest.
	static const FName PelvisName(TEXT("pelvis"));
	static const FName NeckName(TEXT("neck_01"));
	if (Bone != PelvisName && GroupOf(Bone) != ESandboxMuscleGroup::Spine)
	{
		return false;
	}
	const FSandboxSensedBody* Pelvis = SenseBody(PelvisName);
	const FSandboxSensedBody* Neck = SenseBody(NeckName);
	if (!Pelvis || !Neck || !Pelvis->IsValidBodyInstance() || !Neck->IsValidBodyInstance())
	{
		return false;
	}
	const FVector Low = Pelvis->GetUnrealWorldTransform().GetLocation();
	const FVector Line = Neck->GetUnrealWorldTransform().GetLocation() - Low;
	if (Line.SizeSquared() < 1.0)
	{
		return false;
	}
	const double Along = FVector::DotProduct(PointCm - Low, Line) / Line.SizeSquared();
	if (Along < Tuning.Reactions.DoubleOverFrom || Along > Tuning.Reactions.DoubleOverTo)
	{
		return false;
	}
	// From the front: the trunk's own forward, which is across the line of the hips (left to right) and the
	// line of the trunk. A hit that pushes the trunk backward comes from the front.
	static const FName ThighLeftName(TEXT("thigh_l"));
	static const FName ThighRightName(TEXT("thigh_r"));
	const FSandboxSensedBody* ThighLeft = SenseBody(ThighLeftName);
	const FSandboxSensedBody* ThighRight = SenseBody(ThighRightName);
	if (!ThighLeft || !ThighRight || !ThighLeft->IsValidBodyInstance() || !ThighRight->IsValidBodyInstance())
	{
		return false;
	}
	const FVector Hips = ThighRight->GetUnrealWorldTransform().GetLocation() - ThighLeft->GetUnrealWorldTransform().GetLocation();
	const FVector Forward = FVector::CrossProduct(Hips, Line).GetSafeNormal();
	return FVector::DotProduct(HitNs.GetSafeNormal(), Forward) < -0.5;
}

double USandboxBodyController::KneeGiveScale(FName ChildBone) const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (KneeGiveAmount[Side] > 0.0 && (ChildBone == ThighBoneName[Side] || ChildBone == CalfBoneName[Side]))
		{
			// As weak as it gets at the blow, whatever the blow, and back in a straight line over a time that grows with the
			// blow. (Weak by a share that grew with the blow, for one time, a blow of 40 N*s bent the knee 11 degrees for
			// 7 without it: a straight leg that is only half weak still carries the body.)
			// (Kept weak through the first half of that time and brought back over the second, a blow of 40 N*s bent the knee
			// 40 degrees for 28, but a kick of 39 N*s at the back of the knee then took three or four steps where it takes
			// two, another way with every length of the time, and once with a command jump of 513 N*m: not kept.)
			const double LastsS = Tuning.Reactions.KneeGiveS * KneeGiveAmount[Side];
			const double Left = LastsS > 0.0 ? FMath::Clamp(1.0 - (ElapsedS - KneeGiveS[Side]) / LastsS, 0.0, 1.0) : 0.0;
			if (Left > 0.0)
			{
				// (Decision 441, reactions.knee_give_hip: the hip takes that share of it.)
				const double Share = ChildBone == ThighBoneName[Side] ? Tuning.Reactions.KneeGiveHip : 1.0;
				return 1.0 - Left * (1.0 - Tuning.Reactions.KneeGiveWeakening) * Share;
			}
		}
	}
	return 1.0;
}

bool USandboxBodyController::InDownFlinchState() const
{
	if (States.Now == ESandboxBodyState::Lying)
	{
		// (A flinch begun as it went down, reactions.rising_flinch, runs out its recovery lying: let go in a tick it was a target's jump.)
		return Tuning.Reactions.LyingFlinch > 0.5 || (Tuning.Reactions.RisingFlinch > 0.5 && IsLyingFlinching());
	}
	// (A body that gets up has its own flinch, FeelFrame's: what was missing is the fall from an attempt it gave up.)
	return Tuning.Reactions.RisingFlinch > 0.5 && States.Now == ESandboxBodyState::Falling && (bProtectGivenUp || bAfraidGivenUp || bOfferedGivenUp);
}

bool USandboxBodyController::MayBeginDownFlinch() const
{
	if (States.Now == ESandboxBodyState::Lying)
	{
		return Tuning.Reactions.LyingFlinch > 0.5;
	}
	return InDownFlinchState();
}

bool USandboxBodyController::IsLyingFlinching() const
{
	return LyingFlinches > 0 && ElapsedS - LyingFlinchS <= Tuning.Reactions.FlinchRecoveryS + 0.05;
}

bool USandboxBodyController::IsKneeGiving() const
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// 0.05 s past its end, so that the muscles are handed their full strength once more.
		if (KneeGiveAmount[Side] > 0.0 && ElapsedS - KneeGiveS[Side] <= Tuning.Reactions.KneeGiveS * KneeGiveAmount[Side] + 0.05)
		{
			return true;
		}
	}
	return false;
}

int32 USandboxBodyController::ChosenStepPlace(FName Bone, const FVector& PointCm, const FVector& HitNs) const
{
	static const FName PelvisName(TEXT("pelvis"));
	static const FName NeckName(TEXT("neck_01"));
	const ESandboxMuscleGroup Group = GroupOf(Bone);
	if (Group == ESandboxMuscleGroup::Neck)
	{
		// The head, from the front: a blow that pushes it back along the trunk's own forward.
		const FVector Ahead = TrunkForward();
		return !Ahead.IsZero() && FVector::DotProduct(HitNs.GetSafeNormal(), Ahead) < -0.5 ? 2 : 0;
	}
	if (Bone != PelvisName && Group != ESandboxMuscleGroup::Spine)
	{
		return 0;
	}
	const FSandboxSensedBody* Pelvis = SenseBody(PelvisName);
	const FSandboxSensedBody* Neck = SenseBody(NeckName);
	if (!Pelvis || !Neck || !Pelvis->IsValidBodyInstance() || !Neck->IsValidBodyInstance())
	{
		return 0;
	}
	// How far up the trunk, as IsIntoBelly measures it: the chest and the upper back, from any side, not the belly, the
	// small of the back or the pelvis.
	const FVector Low = Pelvis->GetUnrealWorldTransform().GetLocation();
	const FVector Line = Neck->GetUnrealWorldTransform().GetLocation() - Low;
	if (Line.SizeSquared() < 1.0)
	{
		return 0;
	}
	return FVector::DotProduct(PointCm - Low, Line) / Line.SizeSquared() >= Tuning.Balance.ChosenStepAbove ? 1 : 0;
}

void USandboxBodyController::FeelFrame(double DeltaTime)
{
	SANDBOX_SCOPE(FeelFrame);
	const FSandboxReactionTuning& Reactions = Tuning.Reactions;
	const FVector Felt = FrameImpulseNs;
	// Decision 522: a trip felt in this frame's contacts drops the lead here.
	if (bLeadTripDue)
	{
		bLeadTripDue = false;
		if (IsClipLed())
		{
			DropClipLead(LeadTripWhy);
		}
	}

	// The hit: what this frame brought beyond the pressure felt so far. A blow is all hit; a hand that keeps
	// pressing is hit only while its force rises, and its pressure alone makes nobody flinch.
	FVector HitNs = Felt - PressureN * DeltaTime;
	// Decision 199 (reactions.hit_by_speed): of it only the share that came at the body fast enough to strike is a hit; the rest is a
	// press (it stays in what is felt, the pressure and the press that holds a get-up back).
	if (Tuning.Reactions.HitBySpeed > 0.5 && FrameSizeNs > 0.0 && FrameSlowNs > 0.0)
	{
		HitNs *= FMath::Clamp(1.0 - FrameSlowNs / FrameSizeNs, 0.0, 1.0);
	}
	// A sharp blow on the trunk (reactions.sharp_from_mps): a thing that came at the trunk fast is felt by the reactions as a hit of at
	// least sharp_ns, graded by its speed; what the body is pushed by stays what the contact gave (only this sum, which the reactions read).
	if (Reactions.SharpFromMps > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(FrameBone) && ElapsedS - TrunkComesS <= Tuning.Thresholds.FlinchWindowS && TrunkComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), TrunkComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 515 (reactions.sharp_trunk_thing_ns): a thing with weight that no hand drives and that came at the trunk fast is felt as a
	// hit of at least sharp_trunk_thing_ns, graded by its speed as the fist's above; what the body is pushed by stays what the contact gave.
	if (Reactions.SharpTrunkThingNs > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(FrameBone) && ElapsedS - TrunkThingComesS <= Tuning.Thresholds.FlinchWindowS && TrunkThingComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkThingComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpTrunkThingNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), TrunkThingComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 520 (reactions.sharp_trunk_light_ns): the same for a light thing that no hand drives, with its own least.
	if (Reactions.SharpTrunkLightNs > 0.0 && Reactions.SharpFullMps > Reactions.SharpFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		IsTrunkBone(FrameBone) && ElapsedS - TrunkLightComesS <= Tuning.Thresholds.FlinchWindowS && TrunkLightComesMps > Reactions.SharpFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (TrunkLightComesMps - Reactions.SharpFromMps) / (Reactions.SharpFullMps - Reactions.SharpFromMps));
		const double Least = Reactions.SharpTrunkLightNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a light thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), TrunkLightComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 501 (reactions.sharp_head_thing_ns): a thing with weight that came at the head fast is felt by the reactions as a hit of
	// at least sharp_head_thing_ns, graded by its speed as the trunk's above; what the body is pushed by stays what the contact gave.
	if (Reactions.SharpHeadThingNs > 0.0 && Reactions.SharpHeadFullMps > Reactions.SharpHeadFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		GroupOf(FrameBone) == ESandboxMuscleGroup::Neck && ElapsedS - HeadThingComesS <= Tuning.Thresholds.FlinchWindowS &&
		HeadThingComesMps > Reactions.SharpHeadFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (HeadThingComesMps - Reactions.SharpHeadFromMps) / (Reactions.SharpHeadFullMps - Reactions.SharpHeadFromMps));
		const double Least = Reactions.SharpHeadThingNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), HeadThingComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 507 (reactions.sharp_leg_thing_ns): the same for a thing with weight that came at a leg fast.
	if (Reactions.SharpLegThingNs > 0.0 && Reactions.SharpLegFullMps > Reactions.SharpLegFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		GroupOf(FrameBone) == ESandboxMuscleGroup::Legs && ElapsedS - LegThingComesS <= Tuning.Thresholds.FlinchWindowS &&
		LegThingComesMps > Reactions.SharpLegFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (LegThingComesMps - Reactions.SharpLegFromMps) / (Reactions.SharpLegFullMps - Reactions.SharpLegFromMps));
		const double Least = Reactions.SharpLegThingNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), LegThingComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// Decision 519 (reactions.sharp_arm_thing_ns): the same for a free thing with weight that came at an arm fast.
	if (Reactions.SharpArmThingNs > 0.0 && Reactions.SharpArmFullMps > Reactions.SharpArmFromMps && !Felt.IsZero() && (HitNs | Felt) > 0.0 &&
		GroupOf(FrameBone) == ESandboxMuscleGroup::Arms && ElapsedS - ArmThingComesS <= Tuning.Thresholds.FlinchWindowS &&
		ArmThingComesMps > Reactions.SharpArmFromMps)
	{
		const double Grade = FMath::SmoothStep(0.0, 1.0, (ArmThingComesMps - Reactions.SharpArmFromMps) / (Reactions.SharpArmFullMps - Reactions.SharpArmFromMps));
		const double Least = Reactions.SharpArmThingNs * Grade;
		const FVector Before = ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : EventHitNs;
		const double Short = Least - (Before + HitNs).Size();
		if (Short > 0.0)
		{
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a thing's sharp blow of %.1f N*s on %s at %.1f m/s, felt as %.1f N*s at %.3f s"), (Before + HitNs).Size(),
				*FrameBone.ToString(), ArmThingComesMps, Least, ElapsedS);
			HitNs = HitNs.GetSafeNormal() * (HitNs.Size() + Short);
		}
	}
	// A blow: a frame that by itself brings what makes a standing body flinch.
	const bool bBlowFrame = !Felt.IsZero() && HitNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (HitNs | Felt) > 0.0;
	if (!Felt.IsZero())
	{
		// For whoever listens: a hit in any state, by the rule of the flinch below, on a sum of its own so that
		// telling changes nothing of what the body does.
		// One contact is one hit: a shove of a tenth of a second, or a hand that lands and keeps pressing, is
		// told once, when it has brought as much as makes a standing body flinch; a hand held against the body
		// presses now more and now less, and that is not a row of hits. A new hit is a contact after nothing was
		// felt for the flinch's window, or a blow that lands while something is pressing already: a frame that is
		// a hit by itself, after the force of the hit told before it has stopped rising.
		if (ElapsedS - EventFeltS > Tuning.Thresholds.FlinchWindowS)
		{
			EventHitNs = FVector::ZeroVector;
			bEventHitTold = false;
			bLookContactTold = false;
			bHurtLegTold = false;
			bHurtTrunkTold = false;
			bHurtTrunkLyingTold = false;
			bRiseHitTold = false;
			FearContactNs = 0.0;
			StirContactNs = 0.0;
		}
		EventFeltS = ElapsedS;
		EventHitNs += HitNs;
		// R4 after decision 248 (balance.clip_lead_yield): a contact whose hit reaches clip_lead_drop_ns ends a lead before anything below
		// answers it, so that the knockdowns, the flinch and the balance of this tick are the body's own.
		if (Tuning.Balance.ClipLeadYield > 0.5 && IsClipLed() && EventHitNs.Size() >= Tuning.Balance.ClipLeadDropNs && (EventHitNs | Felt) > 0.0)
		{
			// Decision 274 (balance.clip_lead_finish): the step the clip has under way is finished first, by what the hit leaves of the lead
			// (once: a lead already finishing is dropped by the next such hit).
			const int32 Swinging = Tuning.Balance.ClipLeadFinish > 0.5 && ClipLead.FinishSide == INDEX_NONE && !ClipLead.bStumble && !bLedStumble ? ClipSwingingFoot() : INDEX_NONE;
			// Decision 450 (balance.pull_walk_hit_ends): a pull's walk ends as every lead does, its step finished and not walked on to its stop.
			const bool bPullWalkHit = Tuning.Balance.PullWalkHitEnds > 0.5 && PullWalk.bActive;
			if (bPullWalkHit && !bPullWalkHitEnded)
			{
				bPullWalkHitEnded = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s on %s at %.3f s ends the walk after the pull"), EventHitNs.Size(), *FrameBone.ToString(), ElapsedS);
			}
			// R4's stumble within the lead (balance.clip_stumble_led, after decision 268): a hit from behind on a body that runs neither ends
			// the lead nor is its step finished at the share it leaves: the lead goes on and yields to what the contact brings from now on
			// (below, TakeCarryByHit), by the stumble's own figure, and has the share back at the stumble's pace (UpdateCarry). A body the
			// share no longer holds up is dropped by the lead's own rules (its pelvis below the clip's, a fall).
			double FromWayDeg = 0.0;
			double AlongMps = 0.0;
			if (Tuning.Balance.ClipStumbleLed > 0.5 && !bPullWalkHit && ClipLead.FinishSide == INDEX_NONE && EventHitNs.Size() < Tuning.Balance.ClipStumbleLedMaxNs &&
				IsStumbleHit(EventHitNs, FromWayDeg, AlongMps))
			{
				if (!bLedStumble)
				{
					bLedStumble = true;
					++ClipStumbles;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: the body stumbles within its lead at %.3f s: a hit of %.1f N*s on %s, %.0f degrees from the led way, the pelvis going %.2f m/s along it"),
						ElapsedS, EventHitNs.Size(), *FrameBone.ToString(), FromWayDeg, AlongMps);
				}
			}
			else if (Swinging != INDEX_NONE)
			{
				const double FullNs = Tuning.Balance.ClipLeadFinishFullNs;
				const double Kept = FullNs > 0.0 ? 1.0 - FMath::Clamp(EventHitNs.Size() / FullNs, 0.0, 1.0) : 0.0;
				ClipLead.Share *= Kept;
				ClipLead.FinishSide = Swinging;
				ClipLead.FinishUntilS = ElapsedS + Tuning.Balance.ClipLeadFinishMaxS;
				++ClipLeadFinishes;
				if (ClipLeadFinishedS < 0.0)
				{
					ClipLeadFinishedS = ElapsedS;
				}
				// Through the stop only where the clip is chained to one, or is the stop a chain went on to (a walk that loops is let go as its
				// step is down).
				ClipLead.bFinishToStop = Tuning.Balance.ClipLeadFinishToStop > 0.5 && !bPullWalkHit && (!ClipChain.Path.IsEmpty() || ClipLead.bContinued);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s on %s at %.3f s: the lead finishes the step of its %s foot with %.2f of its share"),
					EventHitNs.Size(), *FrameBone.ToString(), ElapsedS, Swinging == 0 ? TEXT("left") : TEXT("right"), ClipLead.Share);
			}
			else
			{
				// (Read while the lead still has its way.)
				ArmStumble(EventHitNs);
				DropClipLead(FString::Printf(TEXT("a hit of %.1f N*s on %s"), EventHitNs.Size(), *FrameBone.ToString()));
			}
		}
		// R10, step 4 (behaviour.fear): a contact that is a hit (as large as makes a standing body flinch) raises fear by its whole hit,
		// counted once as its sum grows. The static world never reaches here (OnBodyHit), so the body's own landing is no such hit.
		// Audit 10 (life.stir): the same hit stirs the body, counted the same way.
		if (Tuning.Life.Stir > 0.5 && EventHitNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && EventHitNs.Size() > StirContactNs)
		{
			AddStir((EventHitNs.Size() - StirContactNs) * Tuning.Life.StirPerNs, false);
			StirContactNs = EventHitNs.Size();
		}
		if (Tuning.Behaviour.Fear > 0.5 && EventHitNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && EventHitNs.Size() > FearContactNs)
		{
			const double NewNs = EventHitNs.Size() - FearContactNs;
			BehaviourView.FearHits += FearContactNs <= 0.0 ? 1 : 0;
			FearContactNs = EventHitNs.Size();
			BehaviourView.FearHitNs += NewNs;
			AddFear(NewNs * Tuning.Behaviour.FearPerNs, true);
		}
		if (bEventHitTold && (HitNs | Felt) <= 0.0)
		{
			bEventRiseOver = true;
		}
		const bool bFirstOfContact = !bEventHitTold && EventHitNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (EventHitNs | Felt) > 0.0;
		const bool bBlowIntoContact = bEventHitTold && bBlowFrame && bEventRiseOver;
		// A hit braces the body after the reflex's delay (N3). The brace is a tone, so it comes and goes by the tone's own time.
		if (Tuning.Tone.BraceFromNs > 0.0 && (bBlowIntoContact ? HitNs : EventHitNs).Size() >= Tuning.Tone.BraceFromNs && (bFirstOfContact || bBlowIntoContact) &&
			States.Now != ESandboxBodyState::Lying && States.Now != ESandboxBodyState::Falling)
		{
			if (BraceUntilS < ElapsedS)
			{
				BraceFromS = ElapsedS + FMath::Max(Tuning.Tone.BraceDelayS, Tuning.Reactions.ReflexDelayS);
			}
			BraceUntilS = ElapsedS + Tuning.Tone.BraceDelayS + Tuning.Tone.BraceHoldS;
		}
		// Audit 10 (life.hurt_leg): a hit on a leg of a body on its feet hurts that leg for a while. By a crossing of its own, as the
		// look's below: a hit is told when its contact's sum reaches thresholds.flinch_impulse_ns, and a kick that arrives over several
		// frames is told under hurt_leg_from_ns and not again.
		const bool bHurtContact = !bHurtLegTold && EventHitNs.Size() >= Tuning.Life.HurtLegFromNs && (EventHitNs | Felt) > 0.0;
		if (bHurtContact)
		{
			bHurtLegTold = true;
		}
		const bool bHurtBlow = bBlowIntoContact && HitNs.Size() >= Tuning.Life.HurtLegFromNs;
		if (Tuning.Life.HurtLeg > 0.5 && (bHurtContact || bHurtBlow) && IsUpright() && States.Now != ESandboxBodyState::GetUp &&
			GroupOf(FrameBone) == ESandboxMuscleGroup::Legs)
		{
			const int32 Side = BoneTable.SideOf(FrameBone);
			const FSandboxSensedBody* Leg = Side >= 0 ? SenseBody(FrameBone) : nullptr;
			if (Leg && Leg->IsValidBodyInstance())
			{
				const FTransform LegNow = Leg->GetUnrealWorldTransform();
				FVector Out = -(bHurtBlow ? HitNs : EventHitNs).GetSafeNormal2D();
				if (Out.IsNearlyZero())
				{
					Out = (FramePointCm - Leg->GetCOMPosition()).GetSafeNormal2D();
				}
				HurtLegSide = Side;
				HurtLegAtS = ElapsedS;
				HurtLegBone = FrameBone;
				HurtLegLocal = LegNow.InverseTransformPositionNoScale(FramePointCm);
				HurtLegOutLocal = LegNow.InverseTransformVectorNoScale(Out);
				bHurtLegPalmTried = false;
				++BehaviourView.HurtLegs;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s on %s hurts the %s leg at %.3f s"), (bHurtBlow ? HitNs : EventHitNs).Size(),
					*FrameBone.ToString(), Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS);
			}
		}
		// Audit 10 (life.hurt_trunk): a hit on the chest or a shoulder of a body on its feet is a place a hand goes to afterwards.
		// By a crossing of its own, as the hurt leg's above. From the front only: a hand does not reach its own back.
		const bool bTrunkContact = !bHurtTrunkTold && EventHitNs.Size() >= Tuning.Life.HurtTrunkFromNs && (EventHitNs | Felt) > 0.0;
		if (bTrunkContact)
		{
			bHurtTrunkTold = true;
		}
		const bool bTrunkBlow = bBlowIntoContact && HitNs.Size() >= Tuning.Life.HurtTrunkFromNs;
		if (Tuning.Life.HurtTrunk > 0.5 && (bTrunkContact || bTrunkBlow) && IsUpright() && States.Now != ESandboxBodyState::GetUp)
		{
			static const FName Places[] = { FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05")), FName(TEXT("clavicle_l")),
				FName(TEXT("clavicle_r")), FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
			const FSandboxSensedBody* Place = MakeArrayView(Places).Contains(FrameBone) ? SenseBody(FrameBone) : nullptr;
			const FVector Out = -(bTrunkBlow ? HitNs : EventHitNs).GetSafeNormal2D();
			// Fixed: "from the front" is a blow that came from within about 70 degrees of where the trunk faces.
			constexpr double FrontMost = 0.35;
			if (Place && Place->IsValidBodyInstance() && (Out | TrunkForward().GetSafeNormal2D()) > FrontMost)
			{
				const FTransform PlaceNow = Place->GetUnrealWorldTransform();
				HurtTrunkBone = FrameBone;
				HurtTrunkAtS = ElapsedS;
				HurtTrunkLocal = PlaceNow.InverseTransformPositionNoScale(FramePointCm);
				HurtTrunkOutLocal = PlaceNow.InverseTransformVectorNoScale(Out);
				bHurtTrunkTried = false;
				bHurtTrunkLying = false;
			}
		}
		// Decision 517 (life.hurt_trunk_lying): a lying body struck on the belly or the chest from above, by a crossing of its own at a
		// line of its own (under the cover's, so that the hits the cover does not answer are answered). The way out of the place is the
		// blow's back along it, not flattened: a body on its back is struck from above. Nothing but the crossing's flag with the switch at 0.
		const bool bLyingTrunkContact = !bHurtTrunkLyingTold && EventHitNs.Size() >= Tuning.Life.HurtTrunkLyingFromNs && (EventHitNs | Felt) > 0.0;
		if (bLyingTrunkContact)
		{
			bHurtTrunkLyingTold = true;
		}
		const bool bLyingTrunkBlow = bBlowIntoContact && HitNs.Size() >= Tuning.Life.HurtTrunkLyingFromNs;
		if (Tuning.Life.HurtTrunkLying > 0.5 && (bLyingTrunkContact || bLyingTrunkBlow) && States.Now == ESandboxBodyState::Lying && HurtTrunkPalmSide < 0)
		{
			static const FName Places[] = { FName(TEXT("spine_02")), FName(TEXT("spine_03")), FName(TEXT("spine_04")), FName(TEXT("spine_05")) };
			const FSandboxSensedBody* Place = MakeArrayView(Places).Contains(FrameBone) ? SenseBody(FrameBone) : nullptr;
			const FVector Out = -(bLyingTrunkBlow ? HitNs : EventHitNs).GetSafeNormal();
			// Fixed: "from above the front" is a blow that came from within about 70 degrees of where the trunk faces (the standing
			// one's figure); a hand does not reach its own back on the floor either.
			constexpr double LyingFrontMost = 0.35;
			if (Place && Place->IsValidBodyInstance() && (Out | TrunkForward().GetSafeNormal()) > LyingFrontMost)
			{
				const FTransform PlaceNow = Place->GetUnrealWorldTransform();
				HurtTrunkBone = FrameBone;
				HurtTrunkAtS = ElapsedS;
				HurtTrunkLocal = PlaceNow.InverseTransformPositionNoScale(FramePointCm);
				HurtTrunkOutLocal = PlaceNow.InverseTransformVectorNoScale(Out);
				bHurtTrunkTried = false;
				bHurtTrunkLying = true;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: a hit of %.1f N*s on the lying body's %s at %.3f s: a hand is to go to it"),
					(bLyingTrunkBlow ? HitNs : EventHitNs).Size(), *FrameBone.ToString(), ElapsedS);
			}
		}
		// Audit 10 (life.rise_hit): a rising body stops for a hit it feels, by a crossing of its own too (the independent reading of
		// the night's diff: judged in the frame the hit is told, a punch told at 5 to 8 N*s never stopped the rise). A hit while the
		// clip is stopped or coming back goes on down from the pace it has: begun again from its full pace, the clip ran for a tick.
		const bool bRiseContact = !bRiseHitTold && EventHitNs.Size() >= Tuning.Life.RiseHitFromNs && (EventHitNs | Felt) > 0.0;
		if (bRiseContact)
		{
			bRiseHitTold = true;
		}
		if (Tuning.Life.RiseHit > 0.5 && States.Now == ESandboxBodyState::GetUp && (bRiseContact || (bBlowIntoContact && HitNs.Size() >= Tuning.Life.RiseHitFromNs)))
		{
			RiseHitS = ElapsedS - RiseHitStopInS * (1.0 - RiseHitPace);
			++BehaviourView.RiseHits;
		}
		if (bFirstOfContact || bBlowIntoContact)
		{
			LastHitS = ElapsedS;
			if (GroupOf(FrameBone) == ESandboxMuscleGroup::Neck)
			{
				LastHeadHitS = ElapsedS;
			}
			{
				// N7: what felled the body, for how long it lies (getup.rest_per_ns_s) and the fall's curl (fall.curl_from_ns).
				const double HitSizeNs = (bBlowIntoContact ? HitNs : EventHitNs).Size();
				// (L5: when the largest hit of the chain came, read by fall.plain_blow_ns.)
				if (ElapsedS - RecentHitS > 1.0 || HitSizeNs >= RecentHitNs)
				{
					RecentHitPeakS = ElapsedS;
				}
				RecentHitNs = ElapsedS - RecentHitS > 1.0 ? HitSizeNs : FMath::Max(RecentHitNs, HitSizeNs);
				RecentHitS = ElapsedS;
				if (States.Now == ESandboxBodyState::Falling || States.Now == ESandboxBodyState::Lying)
				{
					FellByNs = FMath::Max(FellByNs, HitSizeNs);
				}
			}
			FSandboxBodyEvent Event;
			Event.Type = ESandboxBodyEventType::Hit;
			Event.TimeS = ElapsedS;
			Event.Bone = FrameBone;
			Event.ImpulseNs = bBlowIntoContact ? HitNs : EventHitNs;
			Event.State = States.Now;
			Event.PreviousState = States.Now;
			bEventHitTold = true;
			bEventRiseOver = false;
			TellEvent(Event);
		}
		{
			// R5 (behaviour.look_at_blow): after a hit an upright body looks toward who struck, the player's head if one is near, else
			// back along the blow from where it landed, at the head's height. A new hit while it looks turns it to the new one. Once a
			// contact's sum reaches look_from_ns, as the face hold's does (the hit is told when it reaches flinch_impulse_ns, 5 N*s: a
			// punch over several frames was told at 5 to 8 and never looked at; the fifth window's reading of its claims), or a blow
			// into a contact that is as large by itself.
			// The contact counts as told at the crossing, whatever the body is doing then: told only when a look was made, a hand that
			// crossed it on a lying body and kept pressing through the get-up started a look seconds later (the reading of `c65bd47`).
			// Decision 525 (behaviour.look_thing_ns): a thing thrown at it is looked at from a lighter sum than a touch.
			const bool bLookThing = Tuning.Behaviour.LookThingNs > 0.0 && ElapsedS - LookThingComesS <= Tuning.Thresholds.FlinchWindowS &&
				LookThingComesMps >= Tuning.Behaviour.LookThingFromMps && EventHitNs.Size() >= Tuning.Behaviour.LookThingNs;
			const bool bLookContact = !bLookContactTold && (EventHitNs.Size() >= Tuning.Behaviour.LookFromNs || bLookThing) && (EventHitNs | Felt) > 0.0;
			if (bLookContact)
			{
				bLookContactTold = true;
			}
			const bool bLookBlow = bBlowIntoContact && HitNs.Size() >= Tuning.Behaviour.LookFromNs;
			const FVector LookNs = bLookBlow ? HitNs : EventHitNs;
			const FVector BlowWay = LookNs.GetSafeNormal2D();
			const FSandboxSensedBody* LookHead = SenseBody(Tuning.Rig.Head);
			// Decision 530 (behaviour.look_down_struck): a blow more down than across on a leg or a foot, from a thing that touched it within the
			// flinch's window, is looked at where it struck.
			const ESandboxMuscleGroup StruckGroup = GroupOf(FrameBone);
			const bool bLookDown = Tuning.Behaviour.LookDownStruck > 0.5 && (StruckGroup == ESandboxMuscleGroup::Legs || StruckGroup == ESandboxMuscleGroup::Toes) &&
				-LookNs.Z > LookNs.Size2D() && ElapsedS - DownThingS <= Tuning.Thresholds.FlinchWindowS;
			// Decision 533 (behaviour.look_lying_struck): such a blow on a body that lies on its back is looked at too (on its front the look
			// down the body would bow the face into the floor; the back read as behaviour.palm_lower_lying reads it).
			constexpr double LookLyingFrontZ = 0.3;
			const bool bLookLying = bLookDown && States.Now == ESandboxBodyState::Lying && Tuning.Behaviour.LookLyingStruck > 0.5 &&
				TrunkForward().Z >= LookLyingFrontZ;
			if (Tuning.Behaviour.LookAtBlow > 0.5 && (bLookContact || bLookBlow) && (CanLookAtBlow() || bLookLying) && (!BlowWay.IsNearlyZero() || bLookDown) && LookHead &&
				LookHead->IsValidBodyInstance())
			{
				FVector Point = FramePointCm - BlowWay * Tuning.Behaviour.LookReachCm;
				Point.Z = LookHead->GetCOMPosition().Z;
				FVector ViewerCm;
				bool bAtViewer = NearestViewer(Tuning.Behaviour.LookViewerCm, ViewerCm);
				if (bLookDown)
				{
					Point = FramePointCm;
					bAtViewer = false;
					// Decision 532 (life.pull_foot_out_cm): a foot or its toes struck from above is pulled out from under the thing.
					// Only on a body that stands or flinches (a look down while getting up is no pull), and the first contact's: a thing that
					// rocks on the foot does not put the pull off.
					if (Tuning.Life.PullFootOutCm > 0.0 && PullFootSide < 0 && (States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch) &&
						(StruckGroup == ESandboxMuscleGroup::Toes || BoneTable.Of(FrameBone).bFootPrefix))
					{
						const FSandboxSensedBody* Feet[2] = { SenseBody(FootBoneName[0]), SenseBody(FootBoneName[1]) };
						if (Feet[0] && Feet[1] && Feet[0]->IsValidBodyInstance() && Feet[1]->IsValidBodyInstance())
						{
							const double Away[2] = { FVector::DistSquared2D(Feet[0]->GetCOMPosition(), FramePointCm),
								FVector::DistSquared2D(Feet[1]->GetCOMPosition(), FramePointCm) };
							PullFootSide = Away[0] <= Away[1] ? 0 : 1;
							PullFootDueS = ElapsedS + Tuning.Life.PullFootOutAfterS;
							PullFootFromCm = FramePointCm;
						}
					}
				}
				// Looking already: the head stays on the last one until the new look is due (with the start put off, it swung back toward
				// the front for the delay and then turned again; the fifth window's last reading).
				const bool bLookingNow = LookBlowDueS >= 0.0 && ElapsedS >= LookBlowDueS && ElapsedS < LookBlowUntilS;
				// (A lying body's look and an upright one's do not follow each other as the next look: one of them begins afresh.)
				if (bLookingNow && bLookLying == bLookBlowLying)
				{
					LookBlowNextCm = Point;
					bLookBlowNextAtViewer = bAtViewer;
					bLookBlowNextDown = bLookDown;
					LookBlowNextDueS = ElapsedS + Tuning.Behaviour.LookDelayS * VaryDelayNow;
				}
				else
				{
					LookBlowPointCm = Point;
					bLookBlowAtViewer = bAtViewer;
					bLookBlowDown = bLookDown;
					bLookBlowLying = bLookLying;
					LookBlowDueS = ElapsedS + Tuning.Behaviour.LookDelayS * VaryDelayNow;
					LookBlowNextDueS = -1.0;
					bLookBlowMade = false;
				}
				// Audit 10 (life.vary): sooner or later, shorter or longer, by this answer's factors.
				LookBlowUntilS = ElapsedS + Tuning.Behaviour.LookDelayS * VaryDelayNow + Tuning.Behaviour.LookHoldS * VaryHoldNow;
				// Audit 10 (life.stir): where it came from is remembered, for the glances back while the body is stirred.
				StirLookCm = Point;
				bStirLookAtViewer = bAtViewer;
				bStirLook = Tuning.Life.Stir > 0.5;
				StirGlanceDueS = -1.0;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: looks toward who struck (%s) after a hit of %.1f N*s at %.3f s"),
					bLookDown ? TEXT("down at the struck place") : bAtViewer ? TEXT("the player's head") : TEXT("back along the blow"), LookNs.Size(), ElapsedS);
			}
		}

		// Doubling over: a hit from the front into the belly or the solar plexus, as a sum over one contact of
		// its own (a punch with weight behind it brings its impulse over a tenth of a second and more). Only an
		// upright body doubles over; one that falls, lies or gets up feels the hit as it feels any other.
		if (ElapsedS - BellyFeltS > Tuning.Thresholds.FlinchWindowS)
		{
			BellyHitNs = 0.0;
			bBellyDoubled = false;
		}
		if ((HitNs | Felt) > 0.0 && IsIntoBelly(FrameBone, FramePointCm, HitNs))
		{
			BellyFeltS = ElapsedS;
			BellyHitNs += HitNs.Size();
			MaxBellyHitNs = FMath::Max(MaxBellyHitNs, BellyHitNs);
			const bool bUpright = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
			// R5/R10, C38's strong half (behaviour.belly_curl; FR-54): a blow of belly_curl_from_ns or more into the belly or the groin of an
			// upright body: once it lies, it curls up covering the struck place (R10's cover of the trunk or the groin).
			// A later strong blow while one waits renews the wait from itself (kept from the first, a second kick that felled the body
			// 3.9 s later found the wait over before it lay; the fifth window's last reading).
			if (Tuning.Behaviour.BellyCurl > 0.5 && bUpright && BellyHitNs >= Tuning.Behaviour.BellyCurlFromNs)
			{
				static const FName PelvisBone(TEXT("pelvis"));
				bBellyCurlPending = true;
				BellyCurlS = ElapsedS;
				BellyCurlNs = BellyHitNs;
				BellyCurlBone = FrameBone;
				BellyCurlPlace = FrameBone == PelvisBone && IsFromFront(HitNs) ? ECoverPlace::Groin : ECoverPlace::Trunk;
			}
			if (Reactions.DoubleOverNs > 0.0 && !bBellyDoubled && bUpright && BellyHitNs >= Reactions.DoubleOverNs)
			{
				bBellyDoubled = true;
				// After the reflex's delay (N4), counted from the hit that started the clocks.
				DoubledFromS = Reactions.ReflexDelayS > 0.0 ? (InMechanics() ? MechanicsUntilS : ElapsedS + Reactions.ReflexDelayS) : ElapsedS;
				DoubledUntilS = DoubledFromS + Reactions.DoubleOverS;
				++DoubleOvers;
				// R5, C38 (behaviour.belly_hold; FR-54): both hands to the struck place while doubled over, held on the struck body.
				const FSandboxSensedBody* Struck = SenseBody(FrameBone);
				// L3 (behaviour.palm_hold): a blow that doubles the body over takes the hand from a face it holds, and both hands go
				// to the belly once that one is free (the owner, of a blow to the face and then one into the belly: the hand to the
				// face, then both to the belly). Without it the hand stayed on the face of a body that folded under it.
				if (Tuning.Behaviour.PalmHold > 0.5 && Tuning.Behaviour.BellyHold > 0.5 && !bBellyHoldOn && GuardSide < 0 && (FaceHoldSide >= 0 || FaceHoldDueS >= 0.0))
				{
					FaceHoldDueS = -1.0;
					FaceHoldUntilS = FMath::Min(FaceHoldUntilS, ElapsedS);
				}
				if (Tuning.Behaviour.BellyHold > 0.5 && !bBellyHoldOn && (FaceHoldSide < 0 || Tuning.Behaviour.PalmHold > 0.5) && GuardSide < 0 && Struck && Struck->IsValidBodyInstance())
				{
					bBellyHoldOn = true;
					bBellyHoldPlaced = false;
					BellyHoldBone = FrameBone;
					BellyHoldLocal = Struck->GetUnrealWorldTransform().InverseTransformPositionNoScale(FramePointCm);
					// The way the blow came from, in the struck body's frame: the hands stay at the front of a body that turns (kept in the
					// world, a body that turned 90 degrees put one hand's point inside its trunk).
					BellyHoldAwayLocal = Struck->GetUnrealWorldTransform().InverseTransformVectorNoScale((-HitNs).GetSafeNormal());
					BellyHoldFromS = DoubledFromS + Tuning.Behaviour.FaceHoldDelayS;
				}
				UE_LOG(LogSandbox, Display, TEXT("Body controller: doubled over at %.3f s (hit of %.1f N*s into the belly, on %s)"), ElapsedS, BellyHitNs, *FrameBone.ToString());
				FSandboxBodyEvent Event;
				Event.Type = ESandboxBodyEventType::DoubledOver;
				Event.TimeS = ElapsedS;
				Event.Bone = FrameBone;
				Event.ImpulseNs = HitNs.GetSafeNormal() * BellyHitNs;
				Event.State = States.Now;
				Event.PreviousState = States.Now;
				TellEvent(Event);
			}
		}

		// L2 (balance.chosen_step; decision 96): a blow into the upper trunk, or into the face, asks for a step the way of the
		// push: the level part of one contact's sum, as the belly's and the head's are summed (a punch brings its impulse over
		// a tenth of a second). Asked for once a contact, of an upright body; UpdateState and UpdateStep make it.
		if (Tuning.Balance.ChosenStep > 0.5)
		{
			// A sum of one blow: begun anew after the flinch's window without a contact, and also that long after it began,
			// so that a hand that keeps pressing, now more and now less, does not add up to a blow over seconds.
			// A new contact: nothing at all was felt for a window before this frame, wherever on the body. (Kept as a time: a
			// flag set where the sum begins anew was lost by a hand that brushed a forearm first, for the sum begins anew on
			// every frame that is not on the upper trunk or the face; a reader's find.)
			if (ElapsedS - ChosenTouchS > Tuning.Thresholds.FlinchWindowS)
			{
				ChosenContactS = ElapsedS;
			}
			ChosenTouchS = ElapsedS;
			if (ElapsedS - ChosenFeltS > Tuning.Thresholds.FlinchWindowS || ElapsedS - ChosenStartS > Tuning.Thresholds.FlinchWindowS)
			{
				ChosenHitNs = FVector::ZeroVector;
				bChosenAsked = false;
				ChosenStartS = ElapsedS;
			}
			// balance.chosen_step_push: a new contact's first window is counted whole. A hand's shove brings its impulse over a
			// tenth of a second, and after its first frame what it brings is felt as pressure: of 30 N*s the hit is 6, and the
			// body stood through a shove it steps off as a blow. A hand that has been pressing longer than a window is counted by
			// its hits alone, as before: a hold is leaned into, not stepped away from. (Whatever simulated thing touches counts:
			// the player's capsule too. A light touch within a window before the shove uses the window up.)
			const bool bPush = Tuning.Balance.ChosenStepPush > 0.5;
			const bool bWhole = bPush && ElapsedS - ChosenContactS <= Tuning.Thresholds.FlinchWindowS;
			const FVector CountNs = bWhole ? Felt : HitNs;
			const int32 Place = (CountNs | Felt) > 0.0 ? ChosenStepPlace(FrameBone, FramePointCm, CountNs) : 0;
			if (Place != 0)
			{
				ChosenFeltS = ElapsedS;
				ChosenHitNs += CountNs;
				const double FromNs = Place == 1 ? Tuning.Balance.ChosenStepFromNs : Tuning.Balance.ChosenStepHeadFromNs;
				const FVector2D Level(ChosenHitNs.X, ChosenHitNs.Y);
				const bool bUpright = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
				// (R4, balance.clip_lead_drop_needed_s: not on a body just let go in the middle of a led step; it still carries the step's
				// speed, and a step the way of the blow went against it.)
				if (!bChosenAsked && bUpright && FromNs > 0.0 && Level.Size() >= FromNs - 1.0e-6 && !IsNeededStepsOnly())
				{
					bChosenAsked = true;
					// A second such blow while the body still catches its balance from the first fells it (the owner, 29
					// November 2026, of two blows of 30 N*s into the chest 0.4 s apart: "it must fall"): the body staggers,
					// and the first came no longer than reactions.second_blow_within_s ago.
					// With balance.chosen_step_push a second blow is one of another contact: one long shove, whose first window
					// asked for the step, is not two blows when its later hits add up again.
					const bool bSecond = Tuning.Reactions.SecondBlowWithinS > 0.0 && States.Now == ESandboxBodyState::Stagger &&
						ElapsedS - LastUpperBlowS <= Tuning.Reactions.SecondBlowWithinS && (!bPush || ChosenContactS > LastUpperBlowS);
					const double SinceS = ElapsedS - LastUpperBlowS;
					LastUpperBlowS = ElapsedS;
					if (bSecond)
					{
						EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("a second blow of %.1f N*s into %s %.2f s after the first, while it caught its balance"),
							Level.Size(), Place == 1 ? TEXT("the upper trunk") : TEXT("the face"), SinceS));
					}
					else
					{
						StepChosen.bPending = true;
						StepChosen.bBegun = false;
						StepChosen.bAgain = false;
						StepChosen.bLed = false;
						StepChosen.Way = Level.GetSafeNormal();
						StepChosen.Ns = Level.Size();
						StepChosen.LeastCm = FMath::Max(Tuning.Balance.ChosenStepMinCm, Tuning.Balance.ChosenStepCmPerNs * StepChosen.Ns);
						StepChosen.AskedS = ElapsedS;
						UE_LOG(LogSandbox, Display, TEXT("Body controller: a blow of %.1f N*s into %s at %.3f s asks for a step of %.1f cm or more toward (%.2f, %.2f)"),
							StepChosen.Ns, Place == 1 ? TEXT("the upper trunk") : TEXT("the face"), ElapsedS, StepChosen.LeastCm, StepChosen.Way.X, StepChosen.Way.Y);
					}
				}
			}
		}

		// L2 (balance.leg_step, decision 97; reactions.knee_give, FR-64): a blow on a leg from the front or from behind. The leg
		// is remembered, to make the step that follows; struck from behind at the knee, it gives.
		if ((Tuning.Balance.LegStep > 0.5 || Tuning.Reactions.KneeGive > 0.5 || Tuning.Reactions.SweepFellFromNs > 0.0 || Tuning.Reactions.SweepFellFromMps > 0.0) &&
			(HitNs | Felt) > 0.0 &&
			GroupOf(FrameBone) == ESandboxMuscleGroup::Legs)
		{
			const int32 Side = BoneTable.SideOf(FrameBone) == 1 ? 1 : 0;
			const FVector Ahead = TrunkForward();
			const bool bUpright = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
			// One blow's sum, as the chosen step's and the knee's: begun anew after the flinch's window without a contact, and
			// also that long after it began (a thing that keeps pressing on a shin added up to a blow in half a second and
			// named that leg for every step; found by the reading of 29 November, night).
			if (ElapsedS - LegFeltS[Side] > Tuning.Thresholds.FlinchWindowS || ElapsedS - LegStartS[Side] > Tuning.Thresholds.FlinchWindowS)
			{
				LegHitNs[Side] = FVector::ZeroVector;
				LegStartS[Side] = ElapsedS;
			}
			LegFeltS[Side] = ElapsedS;
			LegHitNs[Side] += HitNs;
			const FVector2D Level(LegHitNs[Side].X, LegHitNs[Side].Y);
			// Along the trunk's forward: -1 a blow from the front, +1 one from behind.
			const double Along = Ahead.IsZero() || Level.IsNearlyZero() ? 0.0 : FVector2D::DotProduct(Level.GetSafeNormal(), FVector2D(Ahead.X, Ahead.Y).GetSafeNormal());
			// Below the knee: there the blow carries the foot off its place, and the leg's own step puts it back under the
			// body (after a kick at the shin the other foot crossed over instead, and nine steps followed). A thigh struck
			// from the front leaves its foot where it stood; made to step first, that leg took a step of 39 cm with its
			// muscles still weak from the blow and six more followed, where the other foot's step and this leg's follow do.
			if (Tuning.Balance.LegStep > 0.5 && bUpright && FMath::Abs(Along) > 0.5 && Level.Size() >= Tuning.Balance.LegStepFromNs &&
				FrameBone != ThighBoneName[Side])
			{
				StruckLeg = Side;
				StruckLegS = ElapsedS;
			}
			// FR-46 (reactions.sweep_fell_from_ns; window 8): a lower leg struck from a side while its foot carries the body is swept from
			// under it, and the body falls, as FR-64's knee from behind does. By the mechanics alone no kick from a side felled it: up to 153
			// N*s at the knee and 115 at the shin were stepped off (the sweep table, Tools\kick-table.ps1, 1 December).
			// (Or by how fast the thing came at it, reactions.sweep_fell_from_mps: the player's foot brings a sum that does not tell a weak
			// kick from a strong one.)
			const bool bSweptBySum = Tuning.Reactions.SweepFellFromNs > 0.0 && Level.Size() >= Tuning.Reactions.SweepFellFromNs;
			// (A blow, not a touch: at least a flinch's sum, so that the blow's way is told; with a sum near nothing the way reads as across.)
			const bool bSweptBySpeed = Tuning.Reactions.SweepFellFromMps > 0.0 && ElapsedS - LegComesS[Side] <= Tuning.Thresholds.FlinchWindowS &&
				LegComesMps[Side] >= Tuning.Reactions.SweepFellFromMps && Level.Size() >= Tuning.Thresholds.FlinchImpulseNs;
			if ((bSweptBySum || bSweptBySpeed) && bUpright && FMath::Abs(Along) <= 0.5 && (FrameBone == CalfBoneName[Side] || IsFootBone(FrameBone)) &&
				Sense.Balance.bValid && WeightN > 0.0 && Sense.Balance.FootForceN[Side] >= Tuning.Reactions.SweepLoadShare * WeightN)
			{
				++SweepFells;
				EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the %s leg swept from under it by a blow of %.1f N*s at %.1f m/s from the side on %s"),
					Side == 0 ? TEXT("left") : TEXT("right"), Level.Size(), LegComesMps[Side], *FrameBone.ToString()));
			}
			const FSandboxSensedBody* Knee = SenseBody(CalfBoneName[Side]);
			if (Tuning.Reactions.KneeGive > 0.5 && bUpright && Along > 0.5 && !IsFootBone(FrameBone) && Knee && Knee->IsValidBodyInstance() &&
				FMath::Abs(FramePointCm.Z - Knee->GetUnrealWorldTransform().GetLocation().Z) <= Tuning.Reactions.KneeGiveReachCm)
			{
				// One blow's sum, as the chosen step's: not a press that goes on.
				if (ElapsedS - KneeFeltS[Side] > Tuning.Thresholds.FlinchWindowS || ElapsedS - KneeStartS[Side] > Tuning.Thresholds.FlinchWindowS)
				{
					KneeHitNs[Side] = 0.0;
					KneeStartS[Side] = ElapsedS;
				}
				KneeFeltS[Side] = ElapsedS;
				KneeHitNs[Side] += HitNs.Size();
				const double Amount = FMath::Clamp(KneeHitNs[Side] / Tuning.Reactions.KneeGiveFullNs, 0.0, 1.0);
				// What is left of an earlier give: a later, weaker blow does not make the leg stronger.
				const double LeftNow = KneeGiveAmount[Side] > 0.0
					? KneeGiveAmount[Side] * FMath::Clamp(1.0 - (ElapsedS - KneeGiveS[Side]) / (Tuning.Reactions.KneeGiveS * KneeGiveAmount[Side]), 0.0, 1.0) : 0.0;
				if (KneeHitNs[Side] >= Tuning.Reactions.KneeGiveFromNs && Amount > LeftNow)
				{
					if (LeftNow <= 0.0)
					{
						++KneeGives;
						UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s knee gives at %.3f s (a blow of %.1f N*s from behind on %s)"),
							Side == 0 ? TEXT("left") : TEXT("right"), ElapsedS, KneeHitNs[Side], *FrameBone.ToString());
					}
					KneeGiveAmount[Side] = Amount;
					KneeGiveS[Side] = ElapsedS;
				}
				// A hard blow there takes the leg from under the body: it falls (FR-64), as a blow to the head knocks it down. By
				// its weight alone the body did not: with the leg limp for up to 1.8 s after 80 to 120 N*s the pelvis sank 13 to
				// 20 cm, the other leg stepped two to five times and the body stood.
				if (Tuning.Reactions.KneeFellFromNs > 0.0 && KneeHitNs[Side] >= Tuning.Reactions.KneeFellFromNs && IsUpright())
				{
					++KneeFells;
					EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("the %s leg knocked from under it by a blow of %.1f N*s from behind at the knee"),
						Side == 0 ? TEXT("left") : TEXT("right"), KneeHitNs[Side]));
				}
			}
		}

		// getup.strict_release (a): what of this hit the get-up's flinch below has not judged yet, its sum so far and this frame (read only
		// here): a cover that gives the attempt up takes the world's pull by it first.
		const double UnjudgedNs = ((ElapsedS - HitStartedS > Tuning.Thresholds.FlinchWindowS ? FVector::ZeroVector : HitImpulseNs) + HitNs).Size();
		// getup.strict_release (b): while the world's pull fades after an attempt (over the get-up's own release, or lower_release_s after
		// one given up afraid), a hit takes it as it does while led, in any state: summed as the get-up's flinch sums a hit, and judged once
		// it is as large as makes a standing body flinch. Before the covers below, so that a hit that gives an attempt up in this frame
		// (judged there, by UnjudgedNs) is not taken twice.
		if (Tuning.GetUp.StrictRelease > 0.5)
		{
			if (IsLed() || CarryShare <= 0.0)
			{
				FadeHitNs = FVector::ZeroVector;
				FadeHitStartedS = -1.0;
			}
			else
			{
				if (FadeHitStartedS < 0.0 || ElapsedS - FadeHitStartedS > Tuning.Thresholds.FlinchWindowS)
				{
					FadeHitNs = FVector::ZeroVector;
					FadeHitStartedS = ElapsedS;
				}
				FadeHitNs += HitNs;
				if (FadeHitNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (FadeHitNs | Felt) > 0.0)
				{
					// R4 after decision 248 (balance.clip_lead_yield): a hit that a lead answers frees the struck part as a hit in the get-up does.
					const bool bLeadAnswers = Tuning.Balance.ClipLeadYield > 0.5 && IsClipLed();
					const double HitFreeBefore = HitFree;
					TakeCarryByHit(FadeHitNs.Size(), bLeadAnswers ? TEXT("while a clip leads") : TEXT("as the world's pull fades"), bLeadAnswers ? FrameBone : NAME_None);
					// R4's stumble within the lead (balance.clip_stumble_led): the share its contact leaves is by the contact's whole sum over the
					// stumble's own figure, and what is owed beyond the whole share keeps the lead off for clip_stumble_led_free_s at most.
					if (bLeadAnswers && bLedStumble && Tuning.Balance.ClipStumbleLedYieldNs > 0.0)
					{
						const double BackS = Tuning.Balance.ClipStumbleLedBackS;
						const double MostOwed = BackS > 0.0 ? Tuning.Balance.ClipStumbleLedFreeS / BackS : 0.0;
						HitFree = FMath::Min(HitFreeBefore, FMath::Max(1.0 - EventHitNs.Size() / Tuning.Balance.ClipStumbleLedYieldNs, -MostOwed));
						UE_LOG(LogSandbox, Display, TEXT("Body controller: the stumble's contact of %.1f N*s leaves %.2f of the world's pull (%.2f)"), EventHitNs.Size(), FMath::Max(HitFree, 0.0), HitFree);
					}
					// (Decision 274: a lead that finishes its step after a hit has the share the hit left it, ClipLead.Share; the struck part is
					// let go all the same.)
					if (bLeadAnswers && ClipLead.FinishSide != INDEX_NONE)
					{
						HitFree = HitFreeBefore;
					}
					FadeHitNs = FVector::ZeroVector;
					FadeHitStartedS = -1.0;
				}
			}
		}

		// A knockdown: a hit on the head, from any side, summed over one contact as the belly's is. A kick that
		// meets the head throws it back on its neck, and the legs go from under the body: it falls. (By momentum
		// alone a kick felled the body from three points of the head out of nine: the foot slides off.) Only an
		// upright body is knocked down.
		if (ElapsedS - HeadFeltS > Tuning.Thresholds.FlinchWindowS)
		{
			HeadHitNs = 0.0;
			bHeadFelled = false;
			bHeadCoverCounted = false;
		}
		if ((HitNs | Felt) > 0.0 && GroupOf(FrameBone) == ESandboxMuscleGroup::Neck)
		{
			HeadFeltS = ElapsedS;
			HeadHitNs += HitNs.Size();
			MaxHeadHitNs = FMath::Max(MaxHeadHitNs, HeadHitNs);
			// R10, step 6 in part (behaviour.protect; decision 45): a hit on the head of protect_from_head_ns or more in one contact, while
			// the body lies or gets up (or goes down from an attempt it gave up so), gives the attempt up and covers the head.
			const bool bDownOrRising = States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp ||
				(States.Now == ESandboxBodyState::Falling && (bProtectGivenUp || bAfraidGivenUp || bOfferedGivenUp));
			if (Tuning.Behaviour.Protect > 0.5 && !bHeadCoverCounted && bDownOrRising && HeadHitNs >= Tuning.Behaviour.ProtectFromHeadNs)
			{
				bHeadCoverCounted = true;
				StartCover(ECoverPlace::Head, HeadHitNs, FrameBone, UnjudgedNs);
			}
			const bool bUpright = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
			// (Or by how fast the thing came at the head, reactions.knockdown_head_from_mps: a fist's sum on the head does not grow with its
			// speed. A blow, not a touch: at least a flinch's sum.)
			const bool bFelledBySum = Reactions.KnockdownHeadNs > 0.0 && HeadHitNs >= Reactions.KnockdownHeadNs;
			// (Decision 501, reactions.knockdown_head_speed_hands_only: by a hand's speed only; a thing with weight fells by its sum.)
			const bool bHandsOnly = Reactions.KnockdownHeadSpeedHandsOnly > 0.5;
			const double ComesS = bHandsOnly ? HeadHandComesS : HeadComesS;
			const double ComesMps = bHandsOnly ? HeadHandComesMps : HeadComesMps;
			const bool bFelledBySpeed = Reactions.KnockdownHeadFromMps > 0.0 && ElapsedS - ComesS <= Tuning.Thresholds.FlinchWindowS &&
				ComesMps >= Reactions.KnockdownHeadFromMps && HeadHitNs >= Tuning.Thresholds.FlinchImpulseNs;
			if ((bFelledBySum || bFelledBySpeed) && !bHeadFelled && bUpright)
			{
				bHeadFelled = true;
				++Knockdowns;
				KnockdownsBySpeed += bFelledBySum ? 0 : 1;
				KnockdownFallS = ElapsedS;
				// Decision 540 (fall.knockout_back): a blow that pushes the head back against the way the trunk faces, the face's or the
				// chin's from ahead.
				KnockoutBackS = -1.0;
				if (Tuning.FallAim.KnockoutBack > 0.5)
				{
					const FVector Facing = TrunkForward().GetSafeNormal2D();
					const FVector Level = HitNs.GetSafeNormal2D();
					if (!Facing.IsZero() && !Level.IsZero() && -(Level | Facing) >= Tuning.FallAim.KnockoutFrontShare)
					{
						KnockoutBackS = ElapsedS;
					}
				}
				// (A run begun at the sign is under way already: the knockdown is left as it is from now on, fall.plain_falls.)
				if (FallRun.bActive && Tuning.FallAim.PlainFalls > 0.5)
				{
					// (The turn and the head's raise ease out over their own time: TurnSide is kept, the second reading.)
					FallRun.bPlainFall = true;
				}
				EnterState(ESandboxBodyState::Falling, bFelledBySum ? FString::Printf(TEXT("knocked down by a hit of %.1f N*s on the head"), HeadHitNs)
					: FString::Printf(TEXT("knocked down by a hit of %.1f N*s on the head at %.1f m/s"), HeadHitNs, ComesMps));
				// L3, C44 (behaviour.knockdown_face): once it lies it takes its face in both palms.
				if (Tuning.Behaviour.KnockdownFace > 0.5 && Tuning.Behaviour.PalmHold > 0.5)
				{
					bKnockFacePending = true;
					KnockFaceS = ElapsedS;
					bKnockByFall = false;
				}
			}
			// R5, C37 (behaviour.face_hold; FR-55): a moderate hit to the face of a body that stays up is held by a hand for a moment, the
			// hand of the side the blow came from, after a reflex's delay; a knockdown or anything that takes the arm first cancels it.
			// Not a blow from behind (the hand would reach behind its own head) and not one with no level part. With such holds allowed,
			// the far hand allowed and the guard's elbow, the arm's target turned 160 degrees in a frame (the fifth window measured the
			// three changes together, not one by one: 15 degrees after them).
			const FVector TrunkAhead = TrunkForward();
			const bool bFromBehind = !TrunkAhead.IsZero() && FVector::DotProduct(HitNs.GetSafeNormal(), TrunkAhead) > 0.3;
			// L3 (behaviour.palm_hold, palm_hold_behind): by the palm the back of the head is held too, the elbow up and out.
			const bool bByPalm = Tuning.Behaviour.PalmHold > 0.5;
			if (Tuning.Behaviour.FaceHold > 0.5 && bUpright && !bHeadFelled && FaceHoldDueS < 0.0 && FaceHoldSide < 0 && !bBellyHoldOn && HeadHitNs >= Tuning.Behaviour.FaceHoldFromNs &&
				(!bFromBehind || (bByPalm && Tuning.Behaviour.PalmHoldBehind > 0.5)))
			{
				FaceHoldDueS = ElapsedS + Tuning.Behaviour.FaceHoldDelayS * VaryDelayNow;
				// The side the blow came from, level, in the world as it landed (the reading's eighth finding had it kept in the head's
				// frame; taken back with the changes above, measured together with them).
				FaceHoldFrom = (-HitNs).GetSafeNormal2D();
				FaceHoldNs = HeadHitNs;
				if (bByPalm)
				{
					// L3, item 3: the place on the head's surface and the hand are taken now, at the hit (0.15 s later the head has swung
					// away from the blow and the far shoulder is the nearer): the hand of the side the blow came from, by the level share
					// of its way across the trunk; either hand for a blow from straight ahead or behind, the one whose shoulder is nearer.
					static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
					const FSandboxSensedBody* HeadBody = SenseBody(Tuning.Rig.Head);
					FVector On;
					FVector Way;
					FaceHoldPalmSide = -1;
					// An impulse given at the head's middle has no place of its own on it (a fist's blow has: where it met the head). A
					// blow from a side or the front then has the face's side at the jaw's height, 7 cm lower and 4 cm forward: the palm
					// on the cheek, which the arm of that side reaches, where the ear's height asks for an elbow above the shoulder.
					FVector Near = FramePointCm;
					if (HeadBody && HeadBody->IsValidBodyInstance() && !bFromBehind && FVector::DistSquared(FramePointCm, HeadBody->GetCOMPosition()) < 4.0)
					{
						Near += TrunkAhead * 4.0 - FVector::UpVector * 7.0;
					}
					const bool bFound = HeadBody && HeadBody->IsValidBodyInstance() && FindSurface(*HeadBody->Engine, Near, -HitNs, On, Way);
					if (bFound)
					{
						const FTransform HeadNow = HeadBody->GetUnrealWorldTransform();
						FaceHoldPointLocal = HeadNow.InverseTransformPositionNoScale(On);
						FaceHoldOutLocal = HeadNow.InverseTransformVectorNoScale(Way);
						// C41 (decision 457; behaviour.palm_head_high_cm): a place as high as the ear or over it is held as the back of
						// the head is, the elbow up and out. With the cheek's elbow, forward and down, the arm of that side does not reach
						// the side of its own head at the ear's height (docs/pitfalls.md): a fist there 2.1 cm over the head's middle had the
						// hand stand over the head with its fingers spread, the palm 1.4 cm off at best.
						const bool bAtEar = On.Z > HeadBody->GetCOMPosition().Z + Tuning.Behaviour.PalmHeadHighCm;
						bFaceHoldBehind = bFromBehind || bAtEar;
						UE_LOG(LogSandbox, Display, TEXT("Body controller: the struck place of the head %.1f cm over its middle%s"), On.Z - HeadBody->GetCOMPosition().Z, bAtEar ? TEXT(", held with the elbow up") : TEXT(""));
						const FVector Right = FVector::CrossProduct(FVector::UpVector, TrunkAhead).GetSafeNormal();
						const double Across = FVector::DotProduct(FaceHoldFrom, Right);
						if (FMath::Abs(Across) >= Tuning.Behaviour.PalmSideShare)
						{
							FaceHoldPalmSide = Across > 0.0 ? 1 : 0;
						}
						else
						{
							const FSandboxSensedBody* Left = SenseBody(Shoulders[0]);
							const FSandboxSensedBody* RightArm = SenseBody(Shoulders[1]);
							FaceHoldPalmSide = Left && RightArm && FVector::DistSquared(Left->GetUnrealWorldTransform().GetLocation(), On) + 1.0 <
								FVector::DistSquared(RightArm->GetUnrealWorldTransform().GetLocation(), On) ? 0 : 1;
						}
					}
				}
			}
		}

		// R10, step 6 (behaviour.protect; decision 45): the trunk, the groin (the pelvis struck from the front) and the legs, each a sum of
		// one contact as the head's is, from protect_from_ns; while lying or getting up the struck place is covered.
		if (Tuning.Behaviour.Protect > 0.5)
		{
			static const FName PelvisName(TEXT("pelvis"));
			for (int32 Place = 0; Place < 3; ++Place)
			{
				if (ElapsedS - PlaceFeltS[Place] > Tuning.Thresholds.FlinchWindowS)
				{
					PlaceHitNs[Place] = 0.0;
					bPlaceCounted[Place] = false;
				}
			}
			const ESandboxMuscleGroup Group = GroupOf(FrameBone);
			const int32 Place = FrameBone == PelvisName ? (IsFromFront(HitNs) ? 1 : 0) : Group == ESandboxMuscleGroup::Spine ? 0 :
				Group == ESandboxMuscleGroup::Legs ? 2 : INDEX_NONE;
			if (Place != INDEX_NONE && (HitNs | Felt) > 0.0)
			{
				PlaceFeltS[Place] = ElapsedS;
				PlaceHitNs[Place] += HitNs.Size();
				const bool bDownOrRising = States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp ||
					(States.Now == ESandboxBodyState::Falling && (bProtectGivenUp || bAfraidGivenUp || bOfferedGivenUp));
				if (!bPlaceCounted[Place] && bDownOrRising && PlaceHitNs[Place] >= Tuning.Behaviour.ProtectFromNs)
				{
					bPlaceCounted[Place] = true;
					if (Place == 2 && Tuning.Behaviour.ProtectHeldLeg > 0.5)
					{
						// R10's gate (behaviour.protect_held_leg): a leg waits, in case what struck it is a hand that takes hold of it. A second
						// hit while one waits keeps the first's time and holds (the third reading), its sum the larger.
						if (!bLegCoverPending)
						{
							bLegCoverPending = true;
							LegCoverDueS = ElapsedS + Tuning.Behaviour.ProtectLegWaitS;
							LegCoverHitS = ElapsedS;
							LegCoverHitNs = PlaceHitNs[Place];
							LegCoverBone = FrameBone;
							LegHoldsAtHit = LegHoldsNow();
						}
						else
						{
							LegCoverHitNs = FMath::Max(LegCoverHitNs, PlaceHitNs[Place]);
						}
					}
					else
					{
						StartCover(Place == 0 ? ECoverPlace::Trunk : Place == 1 ? ECoverPlace::Groin : ECoverPlace::Leg, PlaceHitNs[Place], FrameBone,
							States.Now == ESandboxBodyState::GetUp ? UnjudgedNs : 0.0);
					}
				}
			}
		}

		// What is felt is the hit as a whole: hits that follow each other closely are added up.
		if (ElapsedS - HitStartedS > Tuning.Thresholds.FlinchWindowS)
		{
			HitImpulseNs = FVector::ZeroVector;
			HitStartedS = ElapsedS;
		}
		HitImpulseNs += HitNs;
		// A pressure that falls away is no hit, however fast: only what pushes along with this frame counts.
		if (States.Now == ESandboxBodyState::Standing && HitImpulseNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			FlinchGroup = GroupOf(FrameBone);
			FlinchBone = FrameBone;
			FlinchImpulseNs = HitImpulseNs;
			FlinchStartedS = ElapsedS;
			// Audit 10 (life.vary): this flinch's size and arms; the delays and holds drawn here are the next hit's (this one's
			// were set above, from the draw before).
			DrawVariation();
			if (Reactions.ReflexDelayS > 0.0)
			{
				// Mechanics first (N4): the flinch's pose and weakening, new goals of the strategies and a decision to step wait
				// for the reflex. The state is a flinch at once, so that the assist lets go of the body as in any flinch: held
				// by it while the body waits, a blow was taken back and the step it called for was not needed.
				MechanicsUntilS = ElapsedS + Reactions.ReflexDelayS;
				FlinchStartedS = MechanicsUntilS;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: hit of %.1f N*s on %s at %.3f s; mechanics alone until %.3f s"), HitImpulseNs.Size(), *FrameBone.ToString(), ElapsedS, MechanicsUntilS);
			}
			bFlinchWeakeningOver = false;
			if (Tuning.Balance.RegroupAlways > 0.5)
			{
				// L2 (decision 97): whatever a hit does to the feet, they are brought back to a stance after it (a kick under
				// the knee left them 38 cm apart and 37 fore and aft: no stagger, so no regrouping step was allowed).
				RegroupLeft = FMath::RoundToInt32(Tuning.Balance.RegroupMaxSteps);
			}
			EnterState(ESandboxBodyState::Flinch, FString::Printf(TEXT("hit of %.1f N*s on %s"), HitImpulseNs.Size(), *FrameBone.ToString()));
			HitImpulseNs = FVector::ZeroVector;
		}
		else if (States.Now == ESandboxBodyState::GetUp && HitImpulseNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			// Getting up, a hit is felt as it is standing: the struck part gives way and its muscles are weak for a
			// moment (the flinch's pose offset and weakening, each by its own clock). The body does not leave the
			// get-up for it: it goes on if it can, and is given up if the hit has thrown it off (UpdateGetUp).
			FlinchGroup = GroupOf(FrameBone);
			FlinchBone = FrameBone;
			FlinchImpulseNs = HitImpulseNs;
			FlinchStartedS = ElapsedS;
			GetUpRun.bEased = false;
			++GetUpView.Hits;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: hit of %.1f N*s on %s while getting up, at %.3f s"), HitImpulseNs.Size(), *FrameBone.ToString(), ElapsedS);
			HitImpulseNs = FVector::ZeroVector;
		}
		else if (MayBeginDownFlinch() && HitImpulseNs.Size() >= Tuning.Thresholds.FlinchImpulseNs && (HitImpulseNs | Felt) > 0.0)
		{
			// L4, on the floor (reactions.lying_flinch): lying, a hit is felt as it is standing: the struck part gives way and its
			// muscles are weak for a moment, under a cover too. The body does not leave its state for it; what else a hit does to a
			// lying body (a cover, fear, a get-up put off) is decided where it was.
			// One contact is one flinch (the sixth reading: with the sum set back in the frame it was told, a push spread over
			// frames was a new flinch every second frame, each of a few N*s): while the same contact lasts, its sum grows and
			// the flinch grows with it, on the clock it began by. A new contact takes the place of one that still recovers
			// only if what it asks for now is no less (a later, weaker blow does not hand the first part its strength back).
			const double Full = FMath::Max(Reactions.FlinchPoseFullNs, KINDA_SMALL_NUMBER);
			const double LeftNow = LyingFlinches > 0 && Reactions.FlinchRecoveryS > 0.0
				? FMath::Clamp(LyingFlinchNs.Size() / Full, 0.0, 1.0) * FMath::Clamp(1.0 - (ElapsedS - LyingFlinchS) / Reactions.FlinchRecoveryS, 0.0, 1.0) : 0.0;
			if (HitStartedS == LyingFlinchContactS)
			{
				if (HitImpulseNs.Size() > LyingFlinchNs.Size())
				{
					// (The part that gives is the one this frame struck when this frame brought more than all before it: a tap on
					// an arm and then a kick into the belly within the window is the belly's flinch; the seventh reading.)
					if (HitNs.Size() >= LyingFlinchNs.Size())
					{
						LyingFlinchGroup = GroupOf(FrameBone);
						LyingFlinchBone = FrameBone;
					}
					LyingFlinchNs = HitImpulseNs;
				}
			}
			else if (FMath::Clamp(HitImpulseNs.Size() / Full, 0.0, 1.0) >= LeftNow)
			{
				LyingFlinchGroup = GroupOf(FrameBone);
				LyingFlinchBone = FrameBone;
				LyingFlinchNs = HitImpulseNs;
				LyingFlinchS = ElapsedS;
				LyingFlinchContactS = HitStartedS;
				++LyingFlinches;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: hit of %.1f N*s on %s while lying, at %.3f s: the struck part gives"), HitImpulseNs.Size(), *FrameBone.ToString(), ElapsedS);
			}
		}
	}

	// How much of the doubled-over pose is on: it comes in and goes out by its own clock, never in one step (a
	// target that jumps puts energy into the body). A body that lies or gets up lets it go.
	if (DeltaTime > 0.0)
	{
		const bool bHeld = ElapsedS < DoubledUntilS && ElapsedS >= DoubledFromS && States.Now != ESandboxBodyState::Lying && States.Now != ESandboxBodyState::GetUp;
		DoubledWeight = bHeld
			? FMath::Min(DoubledWeight + DeltaTime / Reactions.DoubleOverInS, 1.0)
			: FMath::Max(DoubledWeight - DeltaTime / Reactions.DoubleOverOutS, 0.0);
	}

	// The pressure follows the felt force.
	if (DeltaTime > 0.0)
	{
		const double Follow = Reactions.PressureS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Reactions.PressureS) : 1.0;
		PressureN += (Felt / DeltaTime - PressureN) * Follow;
		if (PressureN.Size() < 1.0e-6)
		{
			PressureN = FVector::ZeroVector;
		}

		// The sustained force: the least of the last frames, so that only a push felt in all of them counts.
		const int32 Frames = FMath::Max(FMath::CeilToInt32(Reactions.HeldPushS / DeltaTime), 1);
		if (RecentForceN.Num() != Frames)
		{
			RecentForceN.Init(FVector::ZeroVector, Frames);
			RecentMomentNCm.Init(FVector2D::ZeroVector, Frames);
			RecentContactN.Init(FVector::ZeroVector, Frames);
			RecentNext = 0;
		}
		RecentForceN[RecentNext] = Felt / DeltaTime;
		RecentMomentNCm[RecentNext] = FrameMomentNsCm / DeltaTime;
		// The press from contacts alone, apart from the holds (read only; the led get-up takes it, decision 14).
		RecentContactN[RecentNext] = Felt / DeltaTime;
		if (Reactions.HoldFelt > 0.5)
		{
			// A hold reaches the body through a joint and no contact tells of it: what the hands pull with is told
			// (TellHolds) and counts as a push that is kept up, for the lean, for the step and for a get-up that is pressed.
			for (const FSandboxBodyHold& Hold : Sense.Holds)
			{
				RecentForceN[RecentNext] += Hold.PullN;
				RecentMomentNCm[RecentNext] += FVector2D(Hold.PullN.X, Hold.PullN.Y) * (Hold.PointCm.Z - LastSupportHeightCm);
			}
		}
		RecentNext = (RecentNext + 1) % Frames;
		int32 Least = 0;
		int32 LeastContact = 0;
		for (int32 Index = 1; Index < Frames; ++Index)
		{
			if (RecentForceN[Index].SizeSquared() < RecentForceN[Least].SizeSquared())
			{
				Least = Index;
			}
			if (RecentContactN[Index].SizeSquared() < RecentContactN[LeastContact].SizeSquared())
			{
				LeastContact = Index;
			}
		}
		SustainedN = RecentForceN[Least];
		SustainedMomentNCm = RecentMomentNCm[Least];
		SustainedContactN = RecentContactN[LeastContact];
	}

	FrameImpulseNs = FVector::ZeroVector;
	FrameSizeNs = 0.0;
	FrameSlowNs = 0.0;
	FrameMomentNsCm = FVector2D::ZeroVector;
	FrameBone = NAME_None;
	FrameBoneImpulseNs = 0.0;
}

void USandboxBodyController::SeeComingThings()
{
	SANDBOX_SCOPE(SeeComingThings);
	ComingThings.Reset();
	// (Contacts over are forgotten: a new one with the same thing begins anew in any case.)
	ComingContacts.RemoveAll([this](const FComingContact& Contact)
	{
		return !Contact.Component.IsValid() || ElapsedS - Contact.LastS > Tuning.Thresholds.FlinchWindowS;
	});
	UWorld* World = GetWorld();
	if (!World || !Mesh)
	{
		return;
	}
	const FBoxSphereBounds Bounds = Mesh->Bounds;
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SandboxComingThings), false);
	QueryParams.AddIgnoredComponent(static_cast<const UPrimitiveComponent*>(Mesh));
	World->OverlapMultiByObjectType(Overlaps, Bounds.Origin, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllDynamicObjects),
		FCollisionShape::MakeSphere(Bounds.SphereRadius + Tuning.Reactions.HitSeenMarginCm), QueryParams);
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const UPrimitiveComponent* Component = Overlap.GetComponent();
		if (!Component || Component == Mesh || !Component->IsSimulatingPhysics() ||
			ComingThings.ContainsByPredicate([Component](const FComingThing& Thing) { return Thing.Component.Get() == Component; }))
		{
			continue;
		}
		const FBodyInstance* Body = Component->GetBodyInstance();
		if (!Body || !Body->IsValidBodyInstance())
		{
			continue;
		}
		FComingThing& Thing = ComingThings.AddDefaulted_GetRef();
		Thing.Component = Component;
		Thing.VelocityCmS = Body->GetUnrealWorldVelocity();
		Thing.AngularRadS = Body->GetUnrealWorldAngularVelocityInRadians();
		Thing.ComCm = Body->GetCOMPosition();
	}
}

bool USandboxBodyController::IsKnockoutBackFall() const
{
	return Tuning.FallAim.KnockoutBack > 0.5 && KnockoutBackS >= 0.0 && KnockoutBackS == KnockdownFallS && States.Now == ESandboxBodyState::Falling;
}

double USandboxBodyController::ComesMpsOf(const UPrimitiveComponent* Other, const FVector& PointCm, const FVector& Dir) const
{
	const FComingThing* Thing = ComingThings.FindByPredicate([Other](const FComingThing& Seen) { return Seen.Component.Get() == Other; });
	if (!Thing)
	{
		return 0.0;
	}
	const FVector AtPoint = Thing->VelocityCmS + FVector::CrossProduct(Thing->AngularRadS, PointCm - Thing->ComCm);
	return FVector::DotProduct(AtPoint, Dir) * 0.01;
}

double USandboxBodyController::HitShareBySpeed(const UPrimitiveComponent* Other, const FVector& PointCm, const FVector& Dir) const
{
	const FComingThing* Thing = ComingThings.FindByPredicate([Other](const FComingThing& Seen) { return Seen.Component.Get() == Other; });
	if (!Thing)
	{
		return 1.0;
	}
	// Its velocity at the point of contact as the step began, along the push it gives the body: how fast it came at it.
	const FVector AtPoint = Thing->VelocityCmS + FVector::CrossProduct(Thing->AngularRadS, PointCm - Thing->ComCm);
	const double ComesMps = FVector::DotProduct(AtPoint, Dir) * 0.01;
	const double NoneMps = Tuning.Reactions.HitNoneMps;
	const double Span = Tuning.Reactions.HitFullMps - NoneMps;
	return Span > 0.0 ? FMath::Clamp((ComesMps - NoneMps) / Span, 0.0, 1.0) : (ComesMps > NoneMps ? 1.0 : 0.0);
}

bool USandboxBodyController::IsFallReady() const
{
	return Tuning.FallAim.Ready > 0.5 && FallSignS >= 0.0 && (States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger);
}

double USandboxBodyController::FallSignMarginCm() const
{
	// Within fall.sign_step_support_s before a step's planned landing (not after it: a swing past its time has not landed, and may never),
	// or after a landing that touched the floor while that foot's sole does not yet bear the support's share (decision 479, after a fresh
	// reader of the code: the sign needs only 0.03 s, and a foot just down counts in the support from 20 N).
	const double WindowS = Tuning.FallAim.SignStepSupportS;
	if (WindowS <= 0.0 || !Sense.Balance.IsSupported())
	{
		return Sense.Balance.CaptureMarginCm;
	}
	const TArray<FVector2D>* Sole = nullptr;
	if (Swing.bActive)
	{
		if (Swing.TargetSole.Num() > 0 && Swing.ElapsedS <= Swing.DurationS && Swing.DurationS - Swing.ElapsedS <= WindowS)
		{
			Sole = &Swing.TargetSole;
		}
	}
	else if (bLandedSoleTouched && LandedSoleAtS >= 0.0 && ElapsedS - LandedSoleAtS <= WindowS && LandedSole.Num() > 0)
	{
		Sole = &LandedSole;
	}
	if (Sole == nullptr)
	{
		return Sense.Balance.CaptureMarginCm;
	}
	TArray<FVector2D> ToCome = Sense.Balance.SupportPolygon;
	ToCome.Append(*Sole);
	TArray<FVector2D> Hull;
	FSandboxBodyProbe::ConvexHull2D(ToCome, Hull);
	return Hull.Num() > 2 ? FMath::Max(Sense.Balance.CaptureMarginCm, FSandboxBodyProbe::MarginInsidePolygon(Hull, Sense.Balance.CapturePoint)) : Sense.Balance.CaptureMarginCm;
}

void USandboxBodyController::MeasureFallSign(float DeltaTime)
{
	// L5, step 1: read only. The sign is looked for while the body flinches or staggers; what it was a sign of is told by the state
	// the body is in once it does neither: falling (the sign came before the fall was called, by so long) or standing (it stood).
	const FSandboxFallAimTuning& Limits = Tuning.FallAim;
	if (Limits.SignOutsideCm <= 0.0)
	{
		return;
	}
	const bool bUp = States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
	if (bUp)
	{
		// (R4 after decision 267, balance.clip_lead_drop_ready_s: no sign so soon after a lead's drop; the led step's speed puts the capture
		// point outside the one foot it stands on.)
		const bool bJustLetGo = Tuning.Balance.ClipLeadDropReadyS > 0.0 && ClipLeadLastDropS >= 0.0 &&
			ElapsedS - ClipLeadLastDropS < Tuning.Balance.ClipLeadDropReadyS;
		const bool bOut = !bJustLetGo && Sense.Balance.bValid && Sense.Balance.IsSupported() && FallSignMarginCm() <= -Limits.SignOutsideCm;
		FallSignHeldS = bOut ? FallSignHeldS + DeltaTime : 0.0;
		if (FallSignS < 0.0 && bOut && FallSignHeldS >= Limits.SignHoldS - KINDA_SMALL_NUMBER)
		{
			FallSignS = ElapsedS;
			++FallSignView.Signs;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a sign of a fall at %.3f s: the capture point %.1f cm outside the support for %.2f s"),
				ElapsedS, -FallSignMarginCm(), FallSignHeldS);
		}
	}
	else
	{
		FallSignHeldS = 0.0;
		if (States.Now == ESandboxBodyState::Falling && bFallSignWasUp)
		{
			if (FallSignS >= 0.0)
			{
				// (To when the fall was called, not to this tick: most falls are called in UpdateState, after this measure has run,
				// and were seen a tick late; the seventh reading.)
				FallSignView.LeadS.Add(FMath::Max(States.EnteredS - FallSignS, 0.0));
			}
			else
			{
				++FallSignView.FallsWithout;
			}
			FallSignS = -1.0;
		}
		// (A sign followed by standing is counted by EnterState, in the tick the body stands.)
	}
	bFallSignWasUp = bUp;
}

void USandboxBodyController::UpdateState(float DeltaTime)
{
	SANDBOX_SCOPE(UpdateState);
	MeasureFallSign(DeltaTime);
	// A body whose pose is asked for from outside (SetClipPose) does not judge its balance, by the capture point or
	// by its posture: it cannot step for it, the pose may be one of lying down, and whoever asks for it holds the body.
	// (Carried through a get-up by its pelvis, it took itself for fallen as the pelvis was laid down, and hung limp.)
	// Audit 10 (life.lead_fall): but a standing body that a clip leads and whose pelvis has sunk under where the clip has it, by the
	// standing body's own limit, is going down, and the lead is dropped for it: the body then judges itself in this tick and falls by
	// its own rule. (A walker struck with 200 N*s lay on the floor for 2 s in the state Standing, its lead finishing the clip's stop
	// with none of its share, and fell by name only when the clip ended: no catch, no fall's pose, and the feet planted under a body
	// that lay. Held to the clip's pelvis, not the standing one: a stumble's clip takes the pelvis down itself.)
	if (Tuning.Life.LeadFall > 0.5 && IsUpright() && IsClipLed())
	{
		const FSandboxClipPose* LedClip = FindClip(ClipLead.Path);
		const FAssist* LedPelvis = FindPelvisAssist();
		const FSandboxSensedBody* LedBody = LedPelvis ? SenseBody(LedPelvis->Bone) : nullptr;
		FTransform ClipPelvis;
		if (LedClip && LedBody && LedBody->IsValidBodyInstance() && LedClip->ReachedBodyAt(LedPelvis->Bone, ClipHold.TimeS, ClipPelvis))
		{
			const double LedDropCm = ClipLead.Frame.TransformPositionNoScale(ClipPelvis.GetLocation() * ClipLead.Scale).Z - LedBody->GetUnrealWorldTransform().GetLocation().Z;
			if (LedDropCm > Tuning.Thresholds.FallPelvisDropCm)
			{
				DropClipLead(FString::Printf(TEXT("the pelvis %.1f cm below where the clip has it"), LedDropCm));
			}
		}
	}
	// R4's stumble within the lead (balance.clip_stumble_led_fall_deg): a stumbling body whose trunk has gone this far over is falling, and
	// the lead is dropped for it. (Its pelvis stays up as it dives, so the rule above does not see it: shoved as its run brakes, the body
	// lay level in the air with a leg behind it, and the share that came back stood it up in a frame; decision 268's "breaks off the fall".)
	if (bLedStumble && IsClipLed() && Tuning.Balance.ClipStumbleLedFallDeg > 0.0)
	{
		const FSandboxSensedBody* StumblePelvis = SenseBody(Tuning.Rig.Pelvis);
		const FSandboxSensedBody* StumbleChest = SenseBody(Tuning.Rig.Chest);
		if (StumblePelvis && StumbleChest && StumblePelvis->IsValidBodyInstance() && StumbleChest->IsValidBodyInstance())
		{
			const FVector Trunk = (StumbleChest->GetUnrealWorldTransform().GetLocation() - StumblePelvis->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const double OverDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Trunk.Z, -1.0, 1.0)));
			if (OverDeg > Tuning.Balance.ClipStumbleLedFallDeg)
			{
				DropClipLead(FString::Printf(TEXT("the stumbling body's trunk %.0f degrees from upright"), OverDeg));
			}
		}
	}
	const bool bJudged = IsUpright() && !IsPosedFromOutside();
	if (bJudged)
	{
		// The capture point decides. Inside the support, or outside by no more than the ankles and the hips
		// can bring back, the body stands. Further out it needs a step, and staggers. Beyond a step's reach
		// balance is lost. A step being needed holds only after decision_s, so that a foot that loses its load
		// for one frame decides nothing.
		const FSandboxBalanceTuning& Limits = Tuning.Balance;
		LastDecisionMarginCm = DecisionMarginCm();
		// Where the capture point will be when a step started now has landed: it runs away from the support's
		// edge by e^(omega t) (linear inverted pendulum).
		// While a step is under way, the margin is to the support the step will give, and the capture point runs
		// away only for the rest of the swing.
		const double HeightCm = FMath::Max(Sense.Balance.CenterOfMass.Z - Sense.Balance.SupportHeightCm, 1.0);
		const double StepLeftS = Swing.bActive ? FMath::Max(Swing.DurationS - Swing.ElapsedS, 0.0) : Limits.StepTimeS;
		const double Growth = FMath::Exp(FMath::Sqrt(GravityCmS2 / HeightCm) * StepLeftS);
		const double AtLandingCm = -LastDecisionMarginCm * Growth;
		// A step being needed has to last a moment. Balance beyond a step's reach is lost at once: the capture
		// point is the whole body's momentum, which a blow gives it in one step, and waiting would only let
		// the assist take back what the body could not.
		StepNeededS = LastDecisionMarginCm < -Limits.RecoverableCm ? StepNeededS + DeltaTime : 0.0;
		LostS = AtLandingCm > Limits.StepReachCm ? LostS + DeltaTime : 0.0;
		// Beyond one step's reach the body does not wait either, and it does not give up: it steps as far as it can,
		// and again, and falls when its posture gives way (below), as a person does. (Deciding here that balance was
		// lost, it let go at once and went over like a plank, without having moved a foot.)
		const bool bCanStep = PlacedFeet.Num() == 0;
		bStepNeeded = StepNeededS >= Limits.DecisionS - KINDA_SMALL_NUMBER || (bCanStep && LostS > 0.0);
		// A staggering body that has come to rest off its support needs a step too. The allowance above
		// (balance.recoverable_cm, measured to the whole soles) is for a body in motion, which the ankles and the hips
		// bring back; at rest the capture point is the centre of mass, nothing brings it back, and a body whose centre
		// of mass is not over what touches the floor is kept up by the stagger's upright hold on the pelvis alone. Such
		// a body did not step (2.4 cm outside its whole soles, under the allowance) and did not stand (6 cm outside the
		// edges of the soles it stood on, so never "over its support"): after two steps across it stayed on crossed
		// legs, one foot before the other, in Stagger for good. In a recovery that goes well this lasts 0.09 s at most.
		const bool bRestsOff = States.Now == ESandboxBodyState::Stagger && bCanStep && !IsStepUnderWay() && Sense.Balance.bValid && Sense.Balance.IsSupported() &&
			Sense.Balance.FootForceN[0] > 0.0 && Sense.Balance.FootForceN[1] > 0.0 &&
			Sense.Balance.Velocity.Size2D() <= Limits.RecoverSpeedMps * 100.0 &&
			Sense.Balance.CenterOfMassMarginCm <= 0.0 && Sense.Balance.CaptureMarginCm <= 0.0;
		const double RestedOffS = RestOffSupportS;
		RestOffSupportS = bRestsOff ? RestOffSupportS + DeltaTime : 0.0;
		if (Limits.RestStepS > 0.0 && RestOffSupportS >= Limits.RestStepS - KINDA_SMALL_NUMBER)
		{
			bStepNeeded = true;
			if (RestedOffS < Limits.RestStepS - KINDA_SMALL_NUMBER)
			{
				UE_LOG(LogSandbox, Display, TEXT("Body controller: at rest for %.2f s with the centre of mass %.1f cm outside the support (capture point %.1f cm %s the whole soles): a step is needed, at %.3f s"),
					RestOffSupportS, -Sense.Balance.CenterOfMassMarginCm, FMath::Abs(LastDecisionMarginCm), LastDecisionMarginCm >= 0.0 ? TEXT("inside") : TEXT("outside"), ElapsedS);
			}
		}
		// AQ-10: the decision is the machine's (FSandboxBodyStateMachine::JudgeCapture), on what this tick measured.
		const FSandboxBodyStateMachine::ECapture Capture = FSandboxBodyStateMachine::JudgeCapture(LostS > 0.0, bCanStep, bStepNeeded,
			States.Now == ESandboxBodyState::Stagger, InMechanics());
		if (Capture == FSandboxBodyStateMachine::ECapture::Falls)
		{
			bStepNeeded = false;
			EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("capture point %.1f cm outside the support, %.0f cm by the time a step lands: beyond a step"),
				-LastDecisionMarginCm, AtLandingCm));
		}
		else if (Capture == FSandboxBodyStateMachine::ECapture::Staggers)
		{
			// A body whose legs are placed from outside (a scenario's foot_target) cannot step: a step it needs is held
			// by the assist and reported, as before the stagger existed. (Staggering, it lost the assist's pull and fell
			// over the foot it had been told to hold up.)
			RecoveredS = 0.0;
			StaggerSteps = 0;
			RegroupLeft = FMath::RoundToInt32(Limits.RegroupMaxSteps);
			EnterState(ESandboxBodyState::Stagger, FString::Printf(TEXT("capture point %.1f cm outside the support: a step is needed"), -LastDecisionMarginCm));
		}
		else if (StepChosen.bPending)
		{
			// L2 (balance.chosen_step): a blow into the upper trunk chose a step while none was needed. The body staggers for
			// it as for a needed one (the assist lets go, the legs brake) and UpdateStep starts it; after a reflex's delay
			// when there is one (N4). One that cannot begin within half a second of the blow is dropped.
			constexpr double KeepS = 0.5;
			// It waits balance.chosen_step_wait_s, the time the decision on a needed step takes: a blow that calls for a step
			// by the capture point is answered as it always was, in the same tick. (Begun at once, the stagger started a
			// tick earlier, and two pushes of 200 N*s into the chest were run off with 9 and 13 steps where the body had fallen.)
			// Decision 124 (balance.chosen_step_again): a blow that chooses a step while the body still staggers from a chosen
			// step, with no foot in the air, is answered by a step of its own, and the follow that waited is given up: both
			// blows are seen, the second carrying the body a step further. (Dropped, the second of two blows of 30 N*s 0.4 s
			// apart came on a body that had just stepped, and nothing of it showed: "the second push is not even seen".)
			const bool bAgain = Limits.ChosenStepAgain > 0.5 && States.Now == ESandboxBodyState::Stagger && !StepChosen.bBegun && bCanStep && !bStepNeeded &&
				!Swing.bActive && StepLog.Num() > 0 && (StepLog.Last().bChosen || StepChosen.bLed) && StepLog.Last().LandS >= 0.0;
			if (bAgain)
			{
				StepChosen.bBegun = true;
				StepChosen.bAgain = true;
				FollowDueS = -1.0;
				if (Pending.bActive && Pending.Plan.bRegroup)
				{
					Pending.bActive = false;
				}
				bShiftHeld = false;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: %s %.1f %s while staggering from a chosen step chooses another, at %.3f s"),
					StepChosen.bLed ? TEXT("a pull of") : TEXT("a blow of"), StepChosen.Ns, StepChosen.bLed ? TEXT("N") : TEXT("N*s"), ElapsedS);
			}
			else if (!bCanStep || bStepNeeded || (States.Now == ESandboxBodyState::Stagger && !StepChosen.bBegun) ||
				ElapsedS - StepChosen.AskedS > KeepS + FMath::Max(Tuning.Reactions.ReflexDelayS, 0.0))
			{
				// A body that staggers already steps as its balance asks. (One that staggers for this very step keeps it
				// until UpdateStep can start it, or until its time is up.)
				StepChosen.bPending = false;
			}
			else if (!StepChosen.bBegun && !InMechanics() && ElapsedS - StepChosen.AskedS >= Limits.ChosenStepWaitS - KINDA_SMALL_NUMBER)
			{
				RecoveredS = 0.0;
				StaggerSteps = 0;
				RegroupLeft = FMath::RoundToInt32(Limits.RegroupMaxSteps);
				StepChosen.bBegun = true;
				EnterState(ESandboxBodyState::Stagger, StepChosen.bLed ? FString::Printf(TEXT("led by a pull of %.0f N: a step is chosen"), StepChosen.Ns) :
					FString::Printf(TEXT("a blow of %.1f N*s into the upper trunk: a step is chosen"), StepChosen.Ns));
			}
		}
	}
	else
	{
		bStepNeeded = false;
		StepNeededS = 0.0;
		LostS = 0.0;
		RestOffSupportS = 0.0;
		StepChosen.bPending = false;
	}

	LastTiltDeg = -1.0;
	if (bJudged && IsUpright())
	{
		// Whatever the capture point says, the posture itself can give way: the legs fold (the pelvis sinks) or
		// the body bends over too far to stand.
		const FAssist* Pelvis = FindPelvisAssist();
		const FSandboxSensedBody* Body = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
		if (Body && Body->IsValidBodyInstance())
		{
			const FTransform Now = Body->GetUnrealWorldTransform();
			// Below the height the legs' posture holds it at: in a wide stance after a step that is lower than
			// standing by LowerCm, on purpose (a lunge of 50 cm held the pelvis 20 cm down and was taken for a fall).
			const double DropCm = Pelvis->Target.GetLocation().Z - LowerCm - Now.GetLocation().Z;
			// How far the direction that pointed up when standing has turned away from up.
			const FVector Up = Now.GetRotation().RotateVector(Pelvis->Target.GetRotation().UnrotateVector(FVector::UpVector));
			const double TiltDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Up.Z, -1.0, 1.0)));
			LastTiltDeg = TiltDeg;
			LastDropCm = DropCm;

			const FSandboxThresholdTuning& Limits = Tuning.Thresholds;
			// R4, decision 11 (thresholds.fall_tilt_by_pose): judged against the pose asked of the muscles, a body asked to double over may
			// tilt by that share of the trunk's forward bend the pose asks for now, beyond the stance's limit.
			double AllowedTiltDeg = Limits.FallTiltDeg;
			// Only a tilt along the trunk's own front-back line, within 60 degrees of it, not across it (a doubled-over body shoved sideways
			// gets no more than the stance's). The doubling itself tips the pelvis back as the blow pushes the body back: the belly punches
			// and the kick leaned 173 to 174 degrees from the trunk's forward as they crossed 35 degrees (the fifth window, logged), so a
			// forward-only test took the allowance from the very bodies it is for. (Judged by where the chest is over the pelvis, the test
			// was always true: a body that tilts as a whole has its chest the way it leans; the independent reading of the fifth window.)
			const FVector Ahead = TrunkForward();
			const FVector2D Lean(Up.X, Up.Y);
			const FVector2D Front(Ahead.X, Ahead.Y);
			const bool bBendsForward = !Lean.IsNearlyZero() && !Front.IsNearlyZero() && FMath::Abs(FVector2D::DotProduct(Lean.GetSafeNormal(), Front.GetSafeNormal())) > 0.5;
			if (Limits.FallTiltByPose > 0.0 && DoubledWeight > 0.0 && bBendsForward)
			{
				double TrunkBendDeg = 0.0;
				for (int32 Joint = 0; Joint < SandboxPoseJointCount; ++Joint)
				{
					if (FCString::Strncmp(SandboxPoseJoints[Joint], TEXT("spine_"), 6) == 0)
					{
						TrunkBendDeg += FMath::Max(-Tuning.Poses.DoubleOver.Joints[Joint].Swing1Deg, 0.0);
					}
				}
				AllowedTiltDeg += Limits.FallTiltByPose * FMath::SmoothStep(0.0, 1.0, DoubledWeight) * TrunkBendDeg;
			}
			const FSandboxBodyStateMachine::EPosture Posture = FSandboxBodyStateMachine::JudgePosture(DropCm, Limits.FallPelvisDropCm, TiltDeg, AllowedTiltDeg);
			if (Posture == FSandboxBodyStateMachine::EPosture::Sinks)
			{
				EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("pelvis %.1f cm below its standing height"), DropCm));
			}
			else if (Posture == FSandboxBodyStateMachine::EPosture::Tilts)
			{
				EnterState(ESandboxBodyState::Falling, FString::Printf(TEXT("pelvis tilted by %.1f degrees (%.1f allowed)"), TiltDeg, AllowedTiltDeg));
			}
		}
	}

	if (States.Now == ESandboxBodyState::Flinch)
	{
		if (FSandboxBodyStateMachine::FlinchRecovered(ElapsedS, States.EnteredS, FlinchStartedS, Tuning.Reactions.FlinchRecoveryS))
		{
			bFlinchWeakeningOver = true;
			EnterState(ESandboxBodyState::Standing, TEXT("recovered from the hit"));
		}
		else
		{
			// The hit muscles regain strength every tick.
			PushTuningToControls();
		}
	}
	else if (States.Now == ESandboxBodyState::Stagger)
	{
		// A flinch that turned into a stagger goes on weakening the hit muscles, by its own clock, until they are
		// back to full strength (the last push of them is at full strength).
		if (!bFlinchWeakeningOver)
		{
			PushTuningToControls();
			bFlinchWeakeningOver = ElapsedS - FlinchStartedS >= Tuning.Reactions.FlinchRecoveryS;
		}
		// Balance is back once the centre of mass is over the support and the capture point within what the
		// ankles and hips bring back, for a while.
		// And both feet are on the floor: the assist anchors them where they are when the body stands again, and a
		// foot that had bounced off the floor after its step was anchored 3 cm up in the air, tilted, and the
		// pelvis's anchor with it.
		// And the body has come to rest over its feet (balance.recover_speed_mps): the assist's springs take hold
		// again at full strength, and a body still on its way was thrown by them into the next stagger.
		// L2 (balance.follow_step): and no follow is due: the other foot comes first (UpdateFollow lets a due one go after a while).
		// (AQ-10: judged by the machine, FSandboxBodyStateMachine::StaggerRecoveredNow.)
		FSandboxBodyStateMachine::FStaggerRecovery Recovery;
		Recovery.bBalanceValid = Sense.Balance.bValid;
		Recovery.bSupported = Sense.Balance.IsSupported();
		Recovery.CenterOfMassMarginCm = Sense.Balance.CenterOfMassMarginCm;
		Recovery.DecisionMarginCm = LastDecisionMarginCm;
		Recovery.RecoverableCm = Tuning.Balance.RecoverableCm;
		Recovery.bStepNeeded = bStepNeeded;
		Recovery.bStepUnderWay = IsStepUnderWay();
		Recovery.FootForceN[0] = Sense.Balance.FootForceN[0];
		Recovery.FootForceN[1] = Sense.Balance.FootForceN[1];
		Recovery.SpeedCmS = Sense.Balance.Velocity.Size2D();
		Recovery.RecoverSpeedCmS = Tuning.Balance.RecoverSpeedMps * 100.0;
		Recovery.bFollowDue = FollowDueS >= 0.0;
		Recovery.bChosenStepPending = StepChosen.bPending;
		const bool bRecovered = FSandboxBodyStateMachine::StaggerRecoveredNow(Recovery);
		RecoveredS = bRecovered ? RecoveredS + DeltaTime : 0.0;
		if (RecoveredS >= Tuning.Balance.RecoverS - KINDA_SMALL_NUMBER && bFlinchWeakeningOver)
		{
			EnterState(ESandboxBodyState::Standing, FString::Printf(TEXT("centre of mass over the support for %.2f s"), RecoveredS));
		}
	}
	else if (States.Now == ESandboxBodyState::Falling)
	{
		// The speed of the body as a whole: the root mean square over its bodies, weighted by mass. A hand
		// that trembles against the floor does not keep an 80 kg character from being at rest; a moving
		// trunk does.
		const bool bAtRest = IsAtRest();
		RestS = bAtRest ? RestS + DeltaTime : 0.0;
		// Or the fall is over because the trunk or the head has met the floor: the pose of the fall was for that
		// moment, and the muscles let go a little after it (thresholds.impact_let_go_s), at rest or not. (Held until
		// the body was at rest, the pose made a stiff shape of it: knocked over by the head, it stood on its head
		// with its legs in the air for a second.) A body that is held up has not fallen.
		if (bTrunkTouched && TrunkTouchedS < 0.0)
		{
			TrunkTouchedS = ElapsedS;
		}
		const bool bLetGo = Tuning.Thresholds.ImpactLetGoS > 0.0 && TrunkTouchedS >= 0.0 && !bHeldUp &&
			ElapsedS - TrunkTouchedS >= Tuning.Thresholds.ImpactLetGoS - KINDA_SMALL_NUMBER;
		// fall.dragged_lies: a body on the floor that the holds drag (UpdateDrag's DragS, a tick old) is no longer falling, whatever its
		// arms prop: it lies and is dragged (decision 18), and the lying body answers the drag.
		const bool bDragged = Tuning.FallAim.DraggedLies > 0.5 && DragS >= Tuning.GetUp.DragS && Sense.Holds.Num() > 0 &&
			(FallRun.TouchS[0] >= 0.0 || FallRun.TouchS[1] >= 0.0 || TrunkTouchedS >= 0.0);
		// (AQ-10: judged by the machine, FSandboxBodyStateMachine::JudgeLying.)
		const FSandboxBodyStateMachine::ELies Lies = FSandboxBodyStateMachine::JudgeLying(bAtRest, RestS, Tuning.Thresholds.RestTimeS, bLetGo, bDragged);
		if (Lies == FSandboxBodyStateMachine::ELies::AtRest)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("at rest for %.2f s"), RestS));
		}
		else if (Lies == FSandboxBodyStateMachine::ELies::LetGo)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("the trunk met the floor %.2f s ago"), ElapsedS - TrunkTouchedS));
		}
		else if (Lies == FSandboxBodyStateMachine::ELies::Dragged)
		{
			EnterState(ESandboxBodyState::Lying, FString::Printf(TEXT("dragged along the floor for %.2f s, a hand or the trunk on it"), DragS));
		}
	}
	else
	{
		TrunkTouchedS = -1.0;
	}
	bTrunkTouched = false;

	// A body that has lain still for a while gets up, unless something holds it up or it has been told to stay down.
	// R10, step 8 in part: a get_up in force ends when the body can no longer get up (its get-up broken where the attempt was given up),
	// or when commands are switched off.
	if (bGetUpCommanded && (bGetUpBroken || Tuning.Behaviour.Commands <= 0.5))
	{
		EndCommand(bGetUpBroken ? TEXT("given up: unable") : TEXT("ended: commands switched off"));
	}
	if (States.Now == ESandboxBodyState::Lying)
	{
		// R10, step 8 in part: told to get up, before the first attempt for the command it waits behaviour.command_react_s from the command
		// (C39) and lies still for perception.react_s (begun while it still moved after its cover was let go, the largest target step went from
		// 44 to 99 degrees); after an attempt given up it rests as always (with the short rest every time, a body by the chair tried seven
		// times in quick succession and never stood: the stand of 150 with a command, 28 November).
		LyingS = IsAtRest() && !bHeldUp ? LyingS + DeltaTime : 0.0;
		const bool bQuickRest = bGetUpCommanded && BehaviourView.Commands.IsValidIndex(CommandRecord) && BehaviourView.Commands[CommandRecord].FirstMotionS < 0.0;
		// A hand offered and taken (give_hand): it rises on it command_react_s after the hand took it, still or not (the hand that pulls
		// moves the body; it would never lie still under it).
		const bool bOfferTaken = Offer.bActive && Offer.bTaken && bGetUpCommanded;
		const bool bRested = bOfferTaken ? ElapsedS - Offer.TakenS >= Tuning.Behaviour.CommandReactS - KINDA_SMALL_NUMBER : bQuickRest
			? LyingS >= FMath::Min(Tuning.Perception.ReactS, GetUpRestS()) - KINDA_SMALL_NUMBER &&
				ElapsedS - BehaviourView.Commands[CommandRecord].TellS >= Tuning.Behaviour.CommandReactS - KINDA_SMALL_NUMBER
			: LyingS >= GetUpRestS() - KINDA_SMALL_NUMBER;
		FString Why;
		if (bGetUpAllowed && !bGetUpBroken && !IsPosedFromOutside() && Tuning.GetUp.RestS > 0.0 && bRested &&
			!CanBeginGetUp(Why))
		{
			// Held back (decision 18; R10 adds its reasons in CanBeginGetUp): it begins as soon as it may, its rest already lain.
			if (HeldBackWhy.IsEmpty())
			{
				UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the get-up waits: %s"), ElapsedS, *Why);
			}
			HeldBackWhy = Why;
		}
		else if (bGetUpAllowed && !bGetUpBroken && !IsPosedFromOutside() && Tuning.GetUp.RestS > 0.0 && bRested)
		{
			// R10, C33 (read only, whenever fear is on): an attempt begun while afraid with the player near (not one it was told to make).
			if (Tuning.Behaviour.Fear > 0.5 && IsAfraid() && bViewerNear && !bGetUpCommanded)
			{
				++BehaviourView.BegunNearAfraid;
			}
			HeldBackWhy.Reset();
			LyingS = 0.0;
			FString Error;
			if (!StartGetUp(Error))
			{
				bGetUpBroken = true;
				UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Error);
				if (bGetUpCommanded)
				{
					EndCommand(TEXT("given up: unable"));
				}
			}
			else if (bGetUpCommanded && BehaviourView.Commands.IsValidIndex(CommandRecord) && BehaviourView.Commands[CommandRecord].FirstMotionS < 0.0)
			{
				// C39: the first motion for the command.
				BehaviourView.Commands[CommandRecord].FirstMotionS = ElapsedS;
			}
		}
	}
	else
	{
		LyingS = 0.0;
	}
}

void USandboxBodyController::FollowParams()
{
	SANDBOX_SCOPE(FollowParams);
	ParamsRevision = Params->GetRevision();

	// The store has already put a new set through the body's own checks, so a failure here is not expected.
	FSandboxBodyTuning NewTuning;
	FString Error;
	if (!ReadStateTuning(NewTuning, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Body controller keeps its tuning: %s"), *Error);
		return;
	}
	if (!(NewTuning.Rig == TunedRig))
	{
		UE_LOG(LogSandbox, Warning, TEXT("Body controller: the rig bones changed in the tuning files; that takes effect when the body is next started"));
	}
	if (NewTuning.HasSameValues(Tuning))
	{
		if (!NewTuning.HasSameTexts(Tuning))
		{
			UE_LOG(LogSandbox, Warning, TEXT("Body controller: a text value changed alone (a clip's path, the motion library) with no number changed is dropped: the body goes on with the clips it has"));
		}
		return;
	}
	if (!ApplyTuning(NewTuning, Error))
	{
		UE_LOG(LogSandbox, Error, TEXT("Body controller keeps its tuning: %s"), *Error);
		return;
	}
	++TuningChangeCount;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: new tuning values applied (change %d)"), TuningChangeCount);
}

void USandboxBodyController::ApplySurface()
{
	if (bSurfaceApplied && AppliedSurface == Tuning.Surface)
	{
		return;
	}
	const auto Write = [this](TObjectPtr<UPhysicalMaterial>& Material, const TCHAR* Name, double Friction)
	{
		if (!Material)
		{
			Material = NewObject<UPhysicalMaterial>(this, MakeUniqueObjectName(this, UPhysicalMaterial::StaticClass(), Name), RF_Transient);
		}
		Material->Friction = static_cast<float>(Friction);
		Material->Restitution = static_cast<float>(Tuning.Surface.Restitution);
		Material->FrictionCombineMode = static_cast<EFrictionCombineMode::Type>(FMath::RoundToInt32(Tuning.Surface.FrictionCombine));
		Material->RestitutionCombineMode = static_cast<EFrictionCombineMode::Type>(FMath::RoundToInt32(Tuning.Surface.RestitutionCombine));
		Material->bOverrideFrictionCombineMode = true;
		Material->bOverrideRestitutionCombineMode = true;
		// The solver has its own copy of a material, made when the material is first asked for and brought up to
		// date only by this call (the editor makes it after a property was edited; nothing does at run time).
		FChaosEngineInterface::UpdateMaterial(Material->GetPhysicsMaterial(), Material);
	};
	Write(SurfaceMaterial, TEXT("SandboxBodySurface"), Tuning.Surface.Friction);
	Write(FeetSurfaceMaterial, TEXT("SandboxFeetSurface"), Tuning.Surface.FeetFriction);

	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (!Body || !Body->IsValidBodyInstance())
		{
			continue;
		}
		const FName Bone = Mesh->GetBoneName(Body->InstanceBoneIndex);
		UPhysicalMaterial* Material = IsFootBone(Bone) ? FeetSurfaceMaterial : SurfaceMaterial;
		if (Body->GetPhysMaterialOverride() != Material)
		{
			Body->SetPhysMaterialOverride(Material);
		}
	}
	AppliedSurface = Tuning.Surface;
	bSurfaceApplied = true;
}

void USandboxBodyController::StartCollectingPushes()
{
	const UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	if (Chaos::FPhysicsSolver* Solver = Scene && !PushHandle.IsValid() ? Scene->GetSolver() : nullptr)
	{
		PushHandle = Solver->AddPostAdvanceCallback(FSolverPostAdvance::FDelegate::CreateWeakLambda(this, [this](Chaos::FReal SubstepS) { AddPushes(SubstepS); }));
	}
}

void USandboxBodyController::StopCollectingPushes()
{
	const UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	if (Chaos::FPhysicsSolver* Solver = Scene && PushHandle.IsValid() ? Scene->GetSolver() : nullptr)
	{
		Solver->RemovePostAdvanceCallback(PushHandle);
	}
	PushHandle.Reset();
}

void USandboxBodyController::AddPushes(double SubstepS)
{
	// The solver's own contact points with their own impulses: a contact event has the nearest point of a contact with the
	// impulse of all of it, 8.6 cm from where the floor's push on a standing body goes through.
	const UWorld* World = GetWorld();
	FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr;
	Chaos::FPhysicsSolver* Solver = Scene ? Scene->GetSolver() : nullptr;
	if (!bStarted || !Mesh || !Solver || !Solver->GetEvolution() || SubstepS <= 0.0)
	{
		return;
	}
	PushImpulseNs.SetNumZeroed(Mesh->Bodies.Num());
	PushMomentNsCm.SetNumZeroed(Mesh->Bodies.Num());
	PushSizeNs.SetNumZeroed(Mesh->Bodies.Num());
	TMap<const Chaos::FGeometryParticleHandle*, int32, TInlineSetAllocator<64>> Own;
	for (int32 Index = 0; Index < Mesh->Bodies.Num(); ++Index)
	{
		const FBodyInstance* Body = Mesh->Bodies[Index];
		if (Body && Body->GetPhysicsActor())
		{
			Own.Add(Body->GetPhysicsActor()->GetHandle_LowLevel(), Index);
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

void USandboxBodyController::UpdateWeight(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateWeight);
	bool bWanted = false;
	for (int32 Group = 0; Group < UE_ARRAY_COUNT(WeightShareNow); ++Group)
	{
		bWanted = bWanted || Tuning.Muscle(static_cast<ESandboxMuscleGroup>(Group)).WeightShare > 0.0;
	}
	bWanted = bWanted || Tuning.Weight.AnkleAsTorque > 0.5 || Tuning.Weight.InternalShare > 0.0;
	if (!bWanted && !bWeightOn)
	{
		return;
	}
	if (!bWeightOn)
	{
		bWeightOn = true;
		StartCollectingPushes();
		// The share of the weight held is the whole of it for a body that stands; a body in the air loses it as it falls.
		WeightHeld = Sense.Balance.IsSupported() ? 1.0 : 0.0;
		return; // nothing has been collected yet
	}
	const double Follow = Tuning.Weight.FollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Tuning.Weight.FollowS) : 1.0;
	const bool bByPlace = Tuning.Weight.LegsBy > 0.5;
	bool bAny = false;
	for (int32 Group = 0; Group < UE_ARRAY_COUNT(WeightShareNow); ++Group)
	{
		double Goal = Tuning.Muscle(static_cast<ESandboxMuscleGroup>(Group)).WeightShare;
		// A body that is not upright is carried by what it lies or falls on, not by its muscles: the weight torques go, all of them.
		// (Kept for the arms, the spine and the neck, they held a fallen body's limbs up and kept it from rest for more than 3 s.)
		if (!IsUpright() && (bByPlace || static_cast<ESandboxMuscleGroup>(Group) != ESandboxMuscleGroup::Legs))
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
	Bodies.SetNum(WeightBodies.Num());
	for (int32 Index = 0; Index < WeightBodies.Num(); ++Index)
	{
		FWeightBody& Each = WeightBodies[Index];
		const FSandboxSensedBody* Body = SenseBody(Each.Bone);
		if (!Body || !Body->IsValidBodyInstance())
		{
			// What was collected this frame is not carried into the next one.
			for (FVector& Pushed : PushImpulseNs) { Pushed = FVector::ZeroVector; }
			for (FVector& Pushed : PushMomentNsCm) { Pushed = FVector::ZeroVector; }
			for (double& Pushed : PushSizeNs) { Pushed = 0.0; }
			return;
		}
		const int32 Instance = Body->InstanceBodyIndex;
		const bool bCollected = PushImpulseNs.IsValidIndex(Instance);
		const FVector Com = Body->GetCOMPosition();
		const FVector PushN = bCollected ? PushImpulseNs[Instance] * PerS : FVector::ZeroVector;
		const double SizeN = bCollected ? PushSizeNs[Instance] * PerS : 0.0;
		const FVector OffsetNcm = bCollected ? (PushMomentNsCm[Instance] - Com * PushSizeNs[Instance]) * PerS : FVector::ZeroVector;
		HeldN += PushN.Z;
		Each.PushN += (PushN - Each.PushN) * Follow;
		Each.PushSizeN += (SizeN - Each.PushSizeN) * Follow;
		Each.PushOffsetNcm += (OffsetNcm - Each.PushOffsetNcm) * Follow;

		FSandboxWeightTorques::FBody& Out = Bodies[Index];
		Out.Parent = Each.Parent;
		Out.JointCm = Body->GetUnrealWorldTransform().GetLocation();
		Out.CenterOfMassCm = Com;
		Out.MassKg = Body->GetBodyMass();
		if (Each.PushSizeN > 0.1)
		{
			Out.PushN = Each.PushN;
			Out.PushAtCm = Com + Each.PushOffsetNcm / Each.PushSizeN;
		}
	}
	const double HeldGoal = WeightN > 0.0 ? FMath::Clamp(HeldN / WeightN, 0.0, 1.0) : 0.0;
	WeightHeld += (HeldGoal - WeightHeld) * Follow;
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
			if (Sense.Balance.FootForceN[Side] > 0.0)
			{
				FSandboxBodyProbe::SupportPolygon(Mesh, TArray<FName>{ FootBoneName[Side] }, WholeSoleToleranceCm, Soles[Side]);
			}
		}
		double FirstShare = 0.0;
		FVector2D At[2];
		FSandboxWeightTorques::ShareBetweenFeet(Soles[0], Soles[1], FVector2D(Sense.Balance.CenterOfMass.X, Sense.Balance.CenterOfMass.Y), FirstShare, At);
		const double Goals[2] = { Soles[0].Num() > 0 ? FirstShare * WeightN * WeightHeld : 0.0, Soles[1].Num() > 0 ? (1.0 - FirstShare) * WeightN * WeightHeld : 0.0 };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Goals[Side] > 0.0)
			{
				FootPushAt[Side] = FootPushN[Side] > 1.0 ? FMath::Lerp(FootPushAt[Side], At[Side], Follow) : At[Side];
			}
			FootPushN[Side] += (Goals[Side] - FootPushN[Side]) * Follow;
			const int32 Index = WeightBodies.IndexOfByPredicate([this, Side](const FWeightBody& Body) { return Body.Bone == FootBoneName[Side]; });
			if (Index != INDEX_NONE)
			{
				Bodies[Index].PushN = FVector(0.0, 0.0, FootPushN[Side]);
				Bodies[Index].PushAtCm = FVector(FootPushAt[Side], Sense.Balance.SupportHeightCm);
			}
		}
		const double LoadN = FootPushN[0] + FootPushN[1];
		// Feet that bear a fifth of the weight between them stand on the floor (a fixed design constant, decision 261).
		constexpr double StandingShare = 0.2;
		if (IsUpright() && LoadN > StandingShare * WeightN && (Tuning.Weight.InternalShare > 0.0 || Tuning.Weight.AnkleAsTorque > 0.5))
		{
			FVector ForceN = FVector::ZeroVector;
			FVector TorqueNm = FVector::ZeroVector;
			if (Tuning.Weight.InternalShare > 0.0)
			{
				InternalAssist(ForceN, TorqueNm, TrunkNm);
				// No more than the soles' friction carries.
				ForceN = ForceN.GetClampedToMaxSize2D(0.6 * LoadN);
				// R4 (assist.internal_hips): the upright torque goes down the standing legs, hip, knee and ankle, each leg by its share of the
				// load, as a torque on each joint's lower body opposite to the one the trunk is given; the floor answers it under the sole.
				if (Tuning.Weight.InternalHips > 0.5)
				{
					// (Values 1 and 2 by the joints they reach, below.)
					// By the floor's push on each foot now (a foot in the air carries none: given by the weight's smoothed share, a lifted
					// leg's hip threw it while it swung), followed over muscles.weight_follow_s so that a foot whose contact flickers does
					// not make the hip's torque jump; with no foot on the floor the torque stays the floor's shifted push, below.
					const double FloorN = Sense.Balance.bValid ? FMath::Max(Sense.Balance.FootForceN[0], 0.0) + FMath::Max(Sense.Balance.FootForceN[1], 0.0) : 0.0;
					// (Held while no foot is on the floor: decayed then, a hop or a flickering contact left part of the torque with
					// neither the legs nor the floor once a foot came down.)
					for (int32 Side = 0; Side < 2 && FloorN > 0.0; ++Side)
					{
						const double Goal = FMath::Max(Sense.Balance.FootForceN[Side], 0.0) / FloorN;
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
						const FName Chain[3] = { ThighBoneName[Side], CalfBoneName[Side], FootBoneName[Side] };
						const int32 Joints = Tuning.Weight.InternalHips > 1.5 ? 1 : 3;
						for (int32 Link = 0; Link < Joints; ++Link)
						{
							const FName& Bone = Chain[Link];
							const int32 Index = WeightBodies.IndexOfByPredicate([&Bone](const FWeightBody& Body) { return Body.Bone == Bone; });
							if (Index != INDEX_NONE && WeightBodies[Index].Muscle != INDEX_NONE)
							{
								TrunkNm.FindOrAdd(WeightBodies[Index].Muscle) -= TorqueNm * LegShare;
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
			const FAssist* Pelvis = FindPelvisAssist();
			const FSandboxSensedBody* PelvisBody = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
			const double HeightM = PelvisBody ? FMath::Max(PelvisBody->GetCOMPosition().Z - Sense.Balance.SupportHeightCm, 0.0) * 0.01 : 0.0;
			FVector2D ShiftCm2 = StrategyShiftCm;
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
				const int32 Index = WeightBodies.IndexOfByPredicate([this, Side](const FWeightBody& Body) { return Body.Bone == FootBoneName[Side]; });
				const double Share = Side == 0 ? ShiftedShare : 1.0 - ShiftedShare;
				if (Index != INDEX_NONE && Soles[Side].Num() > 0)
				{
					Shifted[Index].PushN = FVector(ForceN.X * Share, ForceN.Y * Share, LoadN * Share);
					Shifted[Index].PushAtCm = FVector(ShiftedAt[Side], Sense.Balance.SupportHeightCm);
				}
			}
		}
	}

	TArray<FVector> Torques;
	const double GravityMps2 = GravityCmS2 * 0.01;
	if (!FSandboxWeightTorques::Compute(Bodies, FVector(0.0, 0.0, -GravityMps2 * WeightHeld), Torques))
	{
		return;
	}
	TArray<FVector> ShiftedTorques;
	if (Shifted.Num() > 0)
	{
		FSandboxWeightTorques::Compute(Shifted, FVector(0.0, 0.0, -GravityMps2 * WeightHeld), ShiftedTorques);
	}
	for (int32 Index = 0; Index < WeightBodies.Num(); ++Index)
	{
		if (WeightBodies[Index].Muscle == INDEX_NONE)
		{
			continue;
		}
		FMuscle& Muscle = Muscles[WeightBodies[Index].Muscle];
		const double CapNm = Tuning.Muscle(Muscle.Group).MaxTorqueNm;
		FVector TorqueNm = Torques[Index] * WeightShareNow[static_cast<int32>(Muscle.Group)];
		if (ShiftedTorques.IsValidIndex(Index) && Muscle.Group == ESandboxMuscleGroup::Legs)
		{
			TorqueNm += ShiftedTorques[Index] - Torques[Index];
		}
		if (const FVector* Trunk = TrunkNm.Find(WeightBodies[Index].Muscle))
		{
			TorqueNm += *Trunk;
		}
		// The shock of a landing is not answered with more than the joint has.
		if (CapNm > 0.0)
		{
			TorqueNm = TorqueNm.GetClampedToMaxSize(CapNm);
		}
		const double StepNm = (TorqueNm - Muscle.WeightNm).Size();
		if (StepNm > WeightStepMaxNm && !Muscle.WeightNm.IsZero())
		{
			WeightStepMaxNm = StepNm;
			WeightStepBone = Muscle.ChildBone;
			WeightStepAtS = ElapsedS;
		}
		WeightMaxNm = FMath::Max(WeightMaxNm, TorqueNm.Size());
		const bool bHad = !Muscle.WeightNm.IsZero();
		Muscle.WeightNm = TorqueNm;
		if (bHad || !TorqueNm.IsZero())
		{
			GiveWeightTorque(Muscle);
		}
	}
	if (!bWanted && !bAny)
	{
		bWeightOn = false;
		StopCollectingPushes();
		for (FMuscle& Muscle : Muscles)
		{
			Muscle.WeightNm = FVector::ZeroVector;
			GiveWeightTorque(Muscle);
		}
	}
}

void USandboxBodyController::InternalAssist(FVector& OutForceN, FVector& OutTorqueNm, TMap<int32, FVector>& OutJointNm) const
{
	for (const FAssist& Assist : Assists)
	{
		const FSandboxSensedBody* Body = Assist.Slot != EAssistSlot::Feet ? SenseBody(Assist.Bone) : nullptr;
		if (!Body || !Body->IsValidBodyInstance())
		{
			continue;
		}
		// The assist's own spring law (UpdateAssistLoad).
		const FSandboxAssistTuning& Slot = AssistTuning(Assist.Slot);
		const double Share = Tuning.Weight.InternalShare;
		if (Slot.HorizontalNPerM > 0.0)
		{
			const FVector ErrorM = (AssistGoal(Assist).TransformPositionNoScale(Body->GetMassSpaceLocal().GetLocation()) - Body->GetCOMPosition()) * 0.01;
			const FVector VelocityMps = Body->GetUnrealWorldVelocity() * 0.01 - FVector(SupportVelocityCmS, 0.0) * 0.01;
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
			const FVector ErrorRad = (Assist.Target.GetRotation() * Body->GetUnrealWorldTransform().GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity).ToRotationVector();
			FVector CommandNm = (ErrorRad - Body->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS) * Slot.AngularNmPerRad * Share;
			if (Slot.MaxTorqueNm > 0.0)
			{
				CommandNm = CommandNm.GetClampedToMaxSize(Slot.MaxTorqueNm);
			}
			// Tilting only: a turn about the vertical is the feet's friction's.
			CommandNm.Z = 0.0;
			OutTorqueNm += CommandNm;
			// Every joint between this body and the pelvis carries it.
			int32 Index = WeightBodies.IndexOfByPredicate([&Assist](const FWeightBody& Each) { return Each.Bone == Assist.Bone; });
			while (Index != INDEX_NONE && WeightBodies[Index].Muscle != INDEX_NONE)
			{
				OutJointNm.FindOrAdd(WeightBodies[Index].Muscle) += CommandNm;
				Index = WeightBodies[Index].Parent;
			}
		}
	}
}

bool USandboxBodyController::CanLookAtBlow() const
{
	return IsUpright() || (Tuning.Life.RiseHit > 0.5 && States.Now == ESandboxBodyState::GetUp);
}

double USandboxBodyController::HeadOffTargetDeg() const
{
	// The head's turn seen from the chest, as the simulation has it, against the same in the target pose Physics Control has cached
	// (cached only once it has been updated). A head hung or turned by the pose, the gaze or a flinch is on its target: 0.
	const FSandboxSensedBody* Head = Mesh ? SenseBody(Tuning.Rig.Head) : nullptr;
	const FSandboxSensedBody* Chest = Mesh ? SenseBody(Tuning.Rig.Chest) : nullptr;
	if (!bStarted || !Control || ElapsedS <= 0.0 || !Head || !Chest || !Head->IsValidBodyInstance() || !Chest->IsValidBodyInstance())
	{
		return 0.0;
	}
	const FQuat Asked = Control->GetCachedBoneTransform(Mesh, Tuning.Rig.Chest).GetRotation().Inverse() * Control->GetCachedBoneTransform(Mesh, Tuning.Rig.Head).GetRotation();
	const FQuat Now = Chest->GetUnrealWorldTransform().GetRotation().Inverse() * Head->GetUnrealWorldTransform().GetRotation();
	return FMath::RadiansToDegrees(Asked.AngularDistance(Now));
}

void USandboxBodyController::RequestTone(ESandboxTone Level, double Seconds)
{
	AskedTone = Seconds > 0.0 ? static_cast<int32>(Level) : -1;
	AskedToneUntilS = ElapsedS + Seconds;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: tone %d asked for %.2f s at %.3f s"), AskedTone, Seconds, ElapsedS);
}

void USandboxBodyController::UpdateTone(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTone);
	const FSandboxToneTuning& Tone = Tuning.Tone;
	if (AskedTone >= 0 && ElapsedS >= AskedToneUntilS)
	{
		AskedTone = -1;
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
	const bool bReacting = Tone.RelaxedCalmOnly > 0.5 && (States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger || IsStepping() || IsClipLed());
	// (An arm a hand holds is placed toward it, UpdateHeldArms, and so counts as used: kept relaxed, the held arm of
	// grab_pull_standing took a command jump of 461 N*m, past C25's 439; the review of 7 December. The yanked arm that leads the
	// chest, decision 232's, is relaxed only until its placement begins.)
	const bool bArmsUsed = Tone.RelaxedCalmOnly > 0.5 && (!IsHandFree(0) || !IsHandFree(1));
	for (int32 Group = 0; Group < 5; ++Group)
	{
		// A level asked for from outside, or the standing level of the group. (The states' own strengths are the states'.)
		const bool bUprightState = States.Now != ESandboxBodyState::Falling && States.Now != ESandboxBodyState::Lying;
		const bool bBraced = bUprightState && ((BraceFromS >= 0.0 && ElapsedS >= BraceFromS && ElapsedS < BraceUntilS) ||
			(AnticipateFromS >= 0.0 && ElapsedS < AnticipateUntilS));
		// R4, step 2 (tone.upright_only): the standing level is the upright body's; falling, lying and getting up every group is ready.
		const int32 OwnLevel = FMath::Clamp(FMath::RoundToInt32(Tone.Standing[Group]), 0, SandboxToneCount - 1);
		const int32 StandingLevel = Tone.UprightOnly > 0.5 && !IsUpright() ? static_cast<int32>(ESandboxTone::Ready) :
			((bReacting || bArmsUsed) && Group == static_cast<int32>(ESandboxMuscleGroup::Arms)) || (bReacting && Group == static_cast<int32>(ESandboxMuscleGroup::Neck)) ?
			FMath::Max(static_cast<int32>(ESandboxTone::Ready), OwnLevel) : OwnLevel;
		const int32 Level = AskedTone >= 0 ? AskedTone : bBraced ? static_cast<int32>(ESandboxTone::Braced) : StandingLevel;
		double GoalStiffness = Tone.Stiffness[Level][Group];
		double GoalDampingNow = Tone.Damping[Level][Group];
		// Reaching for the floor in a fall, the arms are tense; once a hand has touched they give way (fall.arm_*).
		if (bFallAiming && Group == static_cast<int32>(ESandboxMuscleGroup::Arms))
		{
			const bool bTouched = HandTouchedS[0] >= 0.0 || HandTouchedS[1] >= 0.0;
			GoalStiffness = bTouched ? Tuning.FallAim.YieldStiffness : Tuning.FallAim.ReachStiffness;
			GoalDampingNow = bTouched ? Tuning.FallAim.YieldDamping : Tuning.FallAim.ReachDamping;
		}
		// R3, item a (fall.arm_curve): falling, the arms' tone is a curve of the sensed time to impact: loose far from the floor, braced as
		// it comes, and giving way once a hand, a forearm or the trunk has met the world.
		else if (FallRun.bActive && Tuning.FallAim.ArmCurve > 0.5 && !FallRun.bPlainFall && Group == static_cast<int32>(ESandboxMuscleGroup::Arms))
		{
			const FSandboxFallAimTuning& Fall = Tuning.FallAim;
			const bool bTouched = FallRun.TouchS[0] >= 0.0 || FallRun.TouchS[1] >= 0.0 || TrunkTouchedS >= 0.0;
			const bool bNear = Sense.FallSense.bValid && Sense.FallSense.TimeToImpactS <= Fall.ArmBraceFromS;
			GoalStiffness = bTouched ? Fall.ArmTouchStiffness : bNear ? Fall.ArmBraceStiffness : Fall.ArmFarStiffness;
			GoalDampingNow = bTouched ? Fall.ArmTouchDamping : bNear ? Fall.ArmBraceDamping : Fall.ArmFarDamping;
		}
		// R3, item e (fall.sit): sitting down going backward, the legs give under the weight as the sit comes in.
		if (FallRun.bActive && (Tuning.FallAim.Sit > 0.5 || FallRun.bCrouch) && FallRun.SitShare > 0.0 && Group == static_cast<int32>(ESandboxMuscleGroup::Legs))
		{
			GoalStiffness = FMath::Lerp(GoalStiffness, Tuning.FallAim.SitLegStiffness, FMath::SmoothStep(0.0, 1.0, FallRun.SitShare));
		}
		// R3, item c (fall.head): falling, the neck is braced.
		if (FallRun.bActive && ((Tuning.FallAim.Head > 0.5 && !FallRun.bPlainFall) || FallRun.bCrouch) && Group == static_cast<int32>(ESandboxMuscleGroup::Neck))
		{
			GoalStiffness = Tuning.FallAim.HeadStiffness;
			GoalDampingNow = Tuning.FallAim.HeadDamping;
		}
		// Audit 10 (life.neck_reflex): on its feet, a head thrown far from where the pose has it raises the neck's tone.
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && Tuning.Life.NeckReflex > 0.5)
		{
			const bool bOnFeet = States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch || States.Now == ESandboxBodyState::Stagger;
			double Share = 0.0;
			const bool bHeadStruck = LastHeadHitS >= 0.0 && ElapsedS - LastHeadHitS < Tuning.Life.NeckReflexAfterHeadHitS;
			// Not while the chest goes the way it faces faster than life.neck_reflex_forward_mps: a body shoved from behind may be
			// on its way down forward, and a head tied to that trunk goes down with it and meets the floor first (two fists
			// through the back: 3.75 m/s, for a head laid down at 0.14 m/s without the reflex; the closing's C15 and C16).
			bool bGoingForward = false;
			if (Tuning.Life.NeckReflexForwardMps > 0.0)
			{
				const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
				bGoingForward = Chest && Chest->IsValidBodyInstance() &&
					(Chest->GetUnrealWorldVelocity() | TrunkForward().GetSafeNormal2D()) > Tuning.Life.NeckReflexForwardMps * 100.0;
			}
			if (bOnFeet && IsUpright() && !IsPosedFromOutside() && !FallRun.bActive && !bHeadStruck && !bGoingForward)
			{
				Share = FMath::SmoothStep(Tuning.Life.NeckReflexFromDeg, Tuning.Life.NeckReflexFullDeg, HeadOffTargetDeg());
			}
			if (Share > 0.0)
			{
				GoalStiffness *= 1.0 + (Tuning.Life.NeckReflexStiffness - 1.0) * Share;
				GoalDampingNow *= 1.0 + (Tuning.Life.NeckReflexDamping - 1.0) * Share;
				BehaviourView.NeckReflexMax = FMath::Max(BehaviourView.NeckReflexMax, Share);
				BehaviourView.NeckReflexS += DeltaTime;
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
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && Tuning.Reactions.HeadSteadyDamping > 1.0)
		{
			const bool bCalm = IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside() && AskedTone < 0 && !bBraced &&
				!(FallRun.bActive) && (LastHitS < 0.0 || ElapsedS - LastHitS >= Tuning.Reactions.HeadSteadyAfterHitS || IsCalmAfterLeadDrop());
			if (bCalm)
			{
				GoalDampingNow *= Tuning.Reactions.HeadSteadyDamping;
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
		if (Group == static_cast<int32>(ESandboxMuscleGroup::Neck) && IsKnockoutBackFall() && ElapsedS - KnockoutBackS < Tuning.FallAim.KnockoutNeckS)
		{
			ToneStiffness[Group] = GoalStiffness * Tuning.FallAim.KnockoutNeckShare;
			ToneDamping[Group] = GoalDampingNow * Tuning.FallAim.KnockoutNeckShare;
			bChanged = true;
		}
		// R4, the arms and the neck (tone.relaxed_joints.*): a person's relaxed joints while upright and relaxed or limp by the
		// group's own level. Relaxing goes with tone.fall_s, bracing with tone.rise_s (the share going down is the tone going up).
		if (bRelaxedJoints || RelaxShare[Group] > 0.0)
		{
			const double Goal = bRelaxedJoints && IsUpright() && AskedTone < 0 && Level <= static_cast<int32>(ESandboxTone::Relaxed) ? 1.0 : 0.0;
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

void USandboxBodyController::UpdateFallAim(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFallAim);
	const FSandboxFallAimTuning& Aim = Tuning.FallAim;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bHandTouchedFrame[Side] && bFallAiming && HandTouchedS[Side] < 0.0)
		{
			HandTouchedS[Side] = ElapsedS;
			if (FallHandTouchS < 0.0)
			{
				FallHandTouchS = ElapsedS;
			}
		}
		bHandTouchedFrame[Side] = false;
	}
	const bool bWant = Aim.Aim > 0.5 && States.Now == ESandboxBodyState::Falling && !bHeldUp && TrunkTouchedS < 0.0 && Sense.Balance.bValid &&
		(Aim.ReachBack > 0.5 || FallWay != EFallWay::Back);
	if (!bWant)
	{
		if (bFallAiming)
		{
			StopFallAim();
		}
		return;
	}
	// The way the body goes down, as ChooseFallWay takes it, but every tick and smoothed: a fall turns as it goes.
	const FAssist* Pelvis = FindPelvisAssist();
	const FSandboxSensedBody* PelvisBody = Pelvis ? SenseBody(Pelvis->Bone) : nullptr;
	if (!PelvisBody || !PelvisBody->IsValidBodyInstance())
	{
		return;
	}
	const FQuat Turned = PelvisBody->GetUnrealWorldTransform().GetRotation() * Pelvis->Target.GetRotation().Inverse();
	const FVector Up = Turned.RotateVector(FVector::UpVector);
	constexpr double LeanPerMps = 0.5;
	FVector2D Way = FVector2D(Up.X, Up.Y) / LeanPerMps + FVector2D(Sense.Balance.Velocity.X, Sense.Balance.Velocity.Y) * 0.01;
	if (!Way.Normalize())
	{
		return;
	}
	const bool bStarting = !bFallAiming;
	if (bStarting)
	{
		FallSkipSide = GuardSide;
		FallWayNow = Way;
		FallFloorZ = LastSupportHeightCm;
		HandTouchedS[0] = HandTouchedS[1] = -1.0;
		FallHandTouchS = -1.0;
		bFallAiming = true;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: reaching for the floor at %.3f s (way %.2f, %.2f)"), ElapsedS, Way.X, Way.Y);
	}
	else
	{
		const double Share = Aim.WayFollowS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Aim.WayFollowS) : 1.0;
		FallWayNow += (Way - FallWayNow) * Share;
		FallWayNow.Normalize();
	}
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]);
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		// Nor a hand a hold of the face or the belly has, or is letting go: it reaches once it is free (placed then, as a hand not placed
		// yet is). Placed at once, the hold's let-go in the next tick set this arm's target to its own point at no weight and the reach
		// faded on it (the fifth window's third reading; fall.aim is 0 in the files).
		const bool bHeld = Side == FaceHoldSide || (bBellyHoldOn && bBellyHoldPlaced) || bHoldReleasing[Side] || PalmRun[Side].bLetting;
		if (!Animation || !Shoulder || End == INDEX_NONE || HandTouchedS[Side] >= 0.0 || Side == FallSkipSide || Side == GuardSide || bHeld)
		{
			// A hand on the floor stays where its target was.
			continue;
		}
		const FVector From = Shoulder->GetUnrealWorldTransform().GetLocation();
		const FVector Point(From.X + FallWayNow.X * Aim.ReachAheadCm, From.Y + FallWayNow.Y * Aim.ReachAheadCm, FallFloorZ + Aim.HandHeightCm);
		if (bStarting || !PlacedFeet.Contains(End))
		{
			FString Error;
			SetFootTarget(Hands[Side], Point, 1.0, Error, Aim.ReachBlendS);
		}
		else
		{
			Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
			PlacedFeet.Add(End, Point);
		}
	}
}

void USandboxBodyController::UpdatePerception(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePerception);
	// It reads the bodies and what it is told, and writes only its own account: measuring changes nothing.
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	PerceptionView.bOn = true;
	++PerceptionView.TellFrames;
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	const FSandboxSensedBody* Trunk = SenseBody(Tuning.Rig.Chest);
	if (!Head || !Head->IsValidBodyInstance() || !Trunk || !Trunk->IsValidBodyInstance())
	{
		return;
	}
	const FTransform HeadNow = Head->GetUnrealWorldTransform();
	const FVector Facing = HeadNow.GetRotation().RotateVector(HeadForwardLocal);
	const double CosHalf = FMath::Cos(FMath::DegreesToRadians(Look.ViewHalfAngleDeg));
	const struct { const FSandboxSensedBody* Body; FName Name; double RadiusCm; bool bHead; } Parts[] = {
		{ Head, Tuning.Rig.Head, Look.HeadRadiusCm, true }, { Trunk, Tuning.Rig.Chest, Look.TrunkRadiusCm, false } };
	TArray<FSeenTrack> Next;
	Next.Reserve(Sense.Seen.Num());
	bool bAnyInView = false;
	// Decision 203 (perception.guard_graded): the nearest fist the body has noticed, its gap to the face (read only).
	GradedFistGapCm = -1.0;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer)
		{
			continue;
		}
		const FSeenTrack* Before = SeenTracks.FindByPredicate([&Thing](const FSeenTrack& Track) { return Track.Name == Thing.Name; });
		FSeenTrack Track = Before ? *Before : FSeenTrack{ Thing.Name };
		const FVector To = Thing.LocationCm - Head->GetCOMPosition();
		const bool bInView = !To.IsNearlyZero() && (To.GetSafeNormal() | Facing) >= CosHalf;
		bAnyInView = bAnyInView || bInView;
		Track.InViewS = bInView ? Track.InViewS + DeltaTime : 0.0;
		const bool bNoticed = bInView && Track.InViewS >= Look.NoticeS - KINDA_SMALL_NUMBER;
		if (bNoticed && !Track.bNoticed)
		{
			++PerceptionView.Noticed;
		}
		Track.bNoticed = Track.bNoticed || bNoticed;
		if (Track.bNoticed && Thing.Kind == ESandboxSeenKind::Hand && Thing.Grip >= Look.GuardFistGrip)
		{
			const double FistGapCm = FMath::Max((Thing.LocationCm - Head->GetCOMPosition()).Size() - Look.HeadRadiusCm -
				(Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm), 0.0);
			GradedFistGapCm = GradedFistGapCm < 0.0 ? FistGapCm : FMath::Min(GradedFistGapCm, FistGapCm);
		}
		// A threat: closing on the head or the trunk fast, with little time left, or held near the face. Only what is noticed.
		bool bThreat = false;
		FSandboxThreatEvent Worst;
		Worst.TimeToContactS = TNumericLimits<double>::Max();
		for (const auto& Part : Parts)
		{
			const FVector Gap = Thing.LocationCm - Part.Body->GetCOMPosition();
			const double DistanceCm = Gap.Size();
			const double GapCm = DistanceCm - Part.RadiusCm - (Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm);
			const double ClosingCmS = DistanceCm > 1.0 ? -((Thing.VelocityCmS - Part.Body->GetUnrealWorldVelocity()) | Gap) / DistanceCm : 0.0;
			// At the speed it closes with now. (With the gain of that speed counted in, from one frame to the next, a hand that had just
			// started read 0.09 s for 0.22: the start's jolt is no measure of what follows.)
			const double TimeS = ClosingCmS > 0.0 ? FMath::Max(GapCm, 0.0) / ClosingCmS : TNumericLimits<double>::Max();
			// On a course that meets the part: the nearest the two come, at the speed they close with now, within their sizes. (Asked of
			// the closing speed alone, a hand that would pass half a metre from the head counted.)
			const FVector Relative = Thing.VelocityCmS - Part.Body->GetUnrealWorldVelocity();
			const double RelativeSq = Relative.SizeSquared();
			const double Along = RelativeSq > 1.0 ? FMath::Max(-(Gap | Relative) / RelativeSq, 0.0) : 0.0;
			const double MissCm = (Gap + Relative * Along).Size() - Part.RadiusCm - (Thing.RadiusCm > 0.0 ? Thing.RadiusCm : Look.ThingRadiusCm);
			const bool bOnCourse = MissCm <= 0.0;
			const bool bComing = bOnCourse && ClosingCmS >= Look.ThreatSpeedMps * 100.0 && TimeS <= Look.ThreatTimeS;
			// Once a threat, it stays one while it still closes in twice the time: a speed or a time on its threshold made one hand many threats.
			constexpr double KeptTimes = 2.0;
			const bool bStill = Track.bThreat && bOnCourse && ClosingCmS > 0.0 && TimeS <= KeptTimes * Look.ThreatTimeS;
			const bool bNear = Part.bHead && GapCm <= Look.ThreatNearCm;
			if (bNoticed && (bComing || bStill || bNear) && (!bThreat || TimeS < Worst.TimeToContactS))
			{
				bThreat = true;
				Worst.Part = Part.Name;
				Worst.TimeToContactS = TimeS;
				Worst.GapCm = GapCm;
				Worst.ClosingMps = ClosingCmS * 0.01;
				Worst.bNear = !bComing && !bStill;
			}
		}
		Track.TimeToContactS = bThreat ? Worst.TimeToContactS : TNumericLimits<double>::Max();
		if (bThreat && !Track.bThreat)
		{
			Worst.Name = Thing.Name;
			Worst.TimeS = ElapsedS;
			PerceptionView.Threats.Add(Worst);
			// R10, step 4 (behaviour.fear): each threat seen raises fear.
			if (Tuning.Behaviour.Fear > 0.5)
			{
				AddFear(Tuning.Behaviour.FearPerThreat, false);
			}
			// Decision 518 (perception.guard_things): a thing thrown at the head raises the event guard though the graded guard answers fists.
			const bool bEventGuard = Look.GuardGraded <= 0.5 || (Look.GuardThings > 0.5 && Thing.Kind == ESandboxSeenKind::Thing);
			if (Look.Guard > 0.5 && bEventGuard && Worst.Part == Tuning.Rig.Head && (Worst.bNear || Worst.TimeToContactS >= Look.GuardTimeS) && GuardSide < 0 &&
				(!Worst.bNear || Look.AnticipateNear > 0.5) &&
				Look.Anticipate > 0.5 && AnticipateDueS < 0.0 && ElapsedS >= AnticipateUntilS)
			{
				// Only with an anticipation that falls due: the guard rises with it, or not at all (left over, it rose later for another threat).
				// The near arm: the threat's side of the chest (the mesh's left is +x).
				const FVector Across = Trunk->GetUnrealWorldTransform().GetRotation().UnrotateVector(Thing.LocationCm - Trunk->GetCOMPosition());
				const FVector Side = ChestRefRotation.RotateVector(Across);
				GuardWantedSide = Side.X >= 0.0 ? 0 : 1;
				GuardWantedOn = Thing.Name;
			}
			// C12 (perception.anticipate_near): a hand only near the face, not coming at it, is anticipated as a blow only at 1.
			const bool bAnticipates = Look.Anticipate > 0.5 && (!Worst.bNear || Look.AnticipateNear > 0.5);
			if (bAnticipates && AnticipateDueS < 0.0 && ElapsedS >= AnticipateUntilS)
			{
				AnticipateDueS = ElapsedS + Look.ReactS;
			}
			else if (bAnticipates && AnticipateFromS >= 0.0 && ElapsedS < AnticipateUntilS)
			{
				// Another threat while it holds: it holds on, rather than letting go before that one lands.
				AnticipateUntilS = FMath::Max(AnticipateUntilS, ElapsedS + Look.ReactS + Look.AnticipateHoldS);
				AnticipatePoseUntilS = FMath::Max(AnticipatePoseUntilS, AnticipateUntilS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: %s is a threat to %s at %.3f s (%.2f s to the contact, %.1f cm, %.2f m/s%s)"), *Thing.Name.ToString(), *Worst.Part.ToString(),
				ElapsedS, Worst.TimeToContactS < 1.0e6 ? Worst.TimeToContactS : -1.0, Worst.GapCm, Worst.ClosingMps, Worst.bNear ? TEXT(", near the face") : TEXT(""));
			Track.bNearOnly = Worst.bNear;
		}
		else if (bThreat && Track.bNearOnly && !Worst.bNear)
		{
			// C12 (perception.anticipate_near 0): a hand that was only near the face and now comes at it is anticipated as it begins to come.
			Track.bNearOnly = false;
			if (Look.Anticipate > 0.5 && Look.AnticipateNear <= 0.5 && AnticipateDueS < 0.0 && ElapsedS >= AnticipateUntilS)
			{
				AnticipateDueS = ElapsedS + Look.ReactS;
			}
			else if (Look.Anticipate > 0.5 && Look.AnticipateNear <= 0.5 && AnticipateFromS >= 0.0 && ElapsedS < AnticipateUntilS)
			{
				// Another that comes while one holds: it holds on, as at a threat's onset.
				AnticipateUntilS = FMath::Max(AnticipateUntilS, ElapsedS + Look.ReactS + Look.AnticipateHoldS);
				AnticipatePoseUntilS = FMath::Max(AnticipatePoseUntilS, AnticipateUntilS);
			}
		}
		Track.bNearOnly = Track.bNearOnly && bThreat;
		Track.bThreat = bThreat;
		Next.Add(Track);
	}
	SeenTracks = MoveTemp(Next);
	if (bAnyInView)
	{
		++PerceptionView.SeenFrames;
	}
	if (Look.Gaze > 0.5)
	{
		UpdateGaze(DeltaTime, Facing);
	}
}

double USandboxBodyController::NearestViewerCm() const
{
	// Over the floor, to the nearest body: a player who stands 60 cm from a body that lies is 60 cm from it, whatever the head's height.
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		if (Thing.Kind != ESandboxSeenKind::Viewer || !Mesh)
		{
			continue;
		}
		for (const FSandboxSensedBody& Each : SensedBodies())
		{
			if (const FSandboxSensedBody* Body = &Each; Body->IsValidBodyInstance())
			{
				const double DistanceCm = FVector::Dist2D(Thing.LocationCm, Body->GetCOMPosition());
				BestCm = BestCm < 0.0 ? DistanceCm : FMath::Min(BestCm, DistanceCm);
			}
		}
	}
	return BestCm;
}

void USandboxBodyController::MeasureViewer()
{
	SANDBOX_SCOPE(MeasureViewer);
	// Read only: what it was told and where its bodies are.
	const double ViewerCm = NearestViewerCm();
	BehaviourView.ViewerLastCm = ViewerCm;
	if (ViewerCm < 0.0)
	{
		return;
	}
	++BehaviourView.ViewerFrames;
	BehaviourView.ViewerMinCm = BehaviourView.ViewerMinCm < 0.0 ? ViewerCm : FMath::Min(BehaviourView.ViewerMinCm, ViewerCm);
	if (ElapsedS >= ViewerSeriesNextS - KINDA_SMALL_NUMBER)
	{
		KeepLatest(BehaviourView.ViewerSeries, LogLimit);
		BehaviourView.ViewerSeries.Add(FVector2D(ElapsedS, ViewerCm));
		ViewerSeriesNextS = ElapsedS + 0.25;
	}
}

void USandboxBodyController::UpdateGaze(double DeltaTime, const FVector& Facing)
{
	SANDBOX_SCOPE(UpdateGaze);
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	if (!Head || NeckMeshIndex == INDEX_NONE)
	{
		return;
	}
	const FVector Eye = Head->GetCOMPosition();
	// What it attends to: a threat first, the one nearest its contact; else the nearest thing it has noticed that moves. It stays on a
	// thing for gaze_dwell_s before another may take its place, unless that one is a threat.
	const FSandboxSeen* Threat = nullptr;
	const FSandboxSeen* Mover = nullptr;
	const FSandboxSeen* Current = nullptr;
	double MoverCm = TNumericLimits<double>::Max();
	double ThreatS = TNumericLimits<double>::Max();
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		const FSeenTrack* Track = SeenTracks.FindByPredicate([&Thing](const FSeenTrack& Each) { return Each.Name == Thing.Name; });
		if (!Track || Track->InViewS < Look.NoticeS - KINDA_SMALL_NUMBER)
		{
			continue;
		}
		if (Thing.Name == GazeOn)
		{
			Current = &Thing;
		}
		if (Track->bThreat && (!Threat || Track->TimeToContactS < ThreatS))
		{
			Threat = &Thing;
			ThreatS = Track->TimeToContactS;
		}
		const double DistanceCm = FVector::Dist(Thing.LocationCm, Eye);
		if (Thing.VelocityCmS.Size() >= Look.GazeMoveMps * 100.0 && DistanceCm < MoverCm)
		{
			Mover = &Thing;
			MoverCm = DistanceCm;
		}
	}
	const bool bDwelling = Current && ElapsedS - GazeOnSinceS < Look.GazeDwellS;
	// Only an upright body whose pose is its own looks about: falling, lying, getting up or posed from outside, the head goes back.
	const bool bLooks = IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside();
	// After a threat, the place it is held at (N5 step 3): felt, so looked at whether it was in view or not.
	const FSandboxBodyHold* Held = nullptr;
	if (bLooks && !Threat)
	{
		for (const FSandboxBodyHold& Hold : Sense.Holds)
		{
			// A hold on the head moves with the head: the neck would chase it. The strongest other is looked at.
			if (GroupOf(Hold.Bone) != ESandboxMuscleGroup::Neck && (!Held || Hold.ForceN > Held->ForceN))
			{
				Held = &Hold;
			}
		}
	}
	const FSandboxSeen* Target = !bLooks || Held ? nullptr : Threat ? Threat : bDwelling ? Current : Mover ? Mover : Current;
	const FName TargetName = Held ? Held->Holder : Target ? Target->Name : NAME_None;
	const FVector TargetCm = Held ? Held->PointCm : Target ? Target->LocationCm : FVector::ZeroVector;
	if (TargetName != GazeOn)
	{
		GazeOn = TargetName;
		GazeOnSinceS = ElapsedS;
		++PerceptionView.GazeShifts;
	}
	// The way to it, seen from the chest as the reference pose has it: yaw about up, pitch about the side.
	double GoalYawDeg = 0.0;
	double GoalPitchDeg = 0.0;
	if (Target || Held)
	{
		GazeGoalToward(TargetCm, GoalYawDeg, GoalPitchDeg);
		GazePointCm = TargetCm;
		GazePointAtS = ElapsedS;
		const double ErrorDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Facing | (TargetCm - Eye).GetSafeNormal(), -1.0, 1.0)));
		++PerceptionView.GazeFrames;
		PerceptionView.GazeErrorSumDeg += ErrorDeg;
		if (Held)
		{
			++PerceptionView.GazeHoldFrames;
			PerceptionView.GazeHoldErrorSumDeg += ErrorDeg;
		}
	}
	const bool bAtLimit = FMath::Abs(GoalYawDeg) > Look.GazeMaxYawDeg || FMath::Abs(GoalPitchDeg) > Look.GazeMaxPitchDeg;
	PerceptionView.GazeAtLimitFrames += bAtLimit ? 1 : 0;
	GoalYawDeg = FMath::Clamp(GoalYawDeg, -Look.GazeMaxYawDeg, Look.GazeMaxYawDeg);
	GoalPitchDeg = FMath::Clamp(GoalPitchDeg, -Look.GazeMaxPitchDeg, Look.GazeMaxPitchDeg);
	StepGaze(DeltaTime, GoalYawDeg, GoalPitchDeg);
}

void USandboxBodyController::UpdateAnticipation(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateAnticipation);
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	// Due: unless the blow has landed already (too late), or the body is no longer upright, it braces and draws its head in.
	if (AnticipateDueS >= 0.0 && ElapsedS >= AnticipateDueS - KINDA_SMALL_NUMBER)
	{
		const double ThreatS = AnticipateDueS - Look.ReactS;
		AnticipateDueS = -1.0;
		if (LastHitS < ThreatS - KINDA_SMALL_NUMBER && IsUpright() && States.Now != ESandboxBodyState::GetUp && bAnticipationJudged)
		{
			AnticipateFromS = ElapsedS;
			AnticipateUntilS = ElapsedS + Look.AnticipateHoldS;
			AnticipatePoseUntilS = AnticipateUntilS;
			bAnticipationJudged = false;
			++PerceptionView.Anticipations;
			// Not an arm that holds the face or the belly (R5's C37, C38): the hand stays where it holds; nor one they are letting go.
			// Nor an arm that a fall's run begun at the sign (fall.ready) catches with: both would write its target (the ninth reading).
			if (GuardWantedSide >= 0 && GuardSide < 0 && GuardWantedSide != FaceHoldSide && !bBellyHoldOn && !bHoldReleasing[GuardWantedSide] && !PalmRun[GuardWantedSide].bLetting &&
				GuardWantedSide != HoldHandSide && GuardWantedSide != HurtLegPalmSide && GuardWantedSide != HurtTrunkPalmSide &&
				!(FallRun.bActive && FallRun.bCatching[GuardWantedSide]))
			{
				GuardSide = GuardWantedSide;
				GuardOn = GuardWantedOn;
				GuardUntilS = ElapsedS + Look.GuardHoldS;
				GuardPointCm = FVector::ZeroVector;
				bGuardPlaced = false;
				++PerceptionView.Guards;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: raises its %s arm against %s at %.3f s"), GuardSide == 0 ? TEXT("left") : TEXT("right"), *GuardOn.ToString(), ElapsedS);
			}
			UE_LOG(LogSandbox, Display, TEXT("Body controller: braces for what it sees coming at %.3f s"), ElapsedS);
		}
		// The arm a threat to the head asked for is raised now or not at all.
		GuardWantedSide = -1;
	}
	// What followed: a contact (and how long after the brace), or none within a second (a false alarm).
	if (!bAnticipationJudged && AnticipateFromS >= 0.0)
	{
		if (LastHitS >= AnticipateFromS - KINDA_SMALL_NUMBER)
		{
			PerceptionView.AnticipationLeadSumS += LastHitS - AnticipateFromS;
			++PerceptionView.AnticipationLeads;
			bAnticipationJudged = true;
			// The brace and the pose hold on through the contact; with the hit's flinch the pose is taken as the larger of the two (UpdatePoseTurns).
		}
		else if (ElapsedS - AnticipateFromS > 1.0)
		{
			++PerceptionView.FalseAlarms;
			bAnticipationJudged = true;
		}
	}
	if (GuardSide >= 0)
	{
		UpdateGuard();
	}
	// The pose: in over anticipate_pose_s while it holds, out again after; never in one step.
	const bool bHolding = AnticipateFromS >= 0.0 && ElapsedS < AnticipatePoseUntilS && IsUpright();
	const double StepShare = Look.AnticipatePoseS > 0.0 ? DeltaTime / Look.AnticipatePoseS : 1.0;
	AnticipateWeight = FMath::Clamp(AnticipateWeight + (bHolding ? StepShare : -StepShare), 0.0, 1.0);
	if (!bHolding && AnticipateWeight <= 0.0 && bAnticipationJudged && ElapsedS >= AnticipateUntilS)
	{
		AnticipateFromS = -1.0;
	}
}

bool USandboxBodyController::PlaceArm(FName Hand, const FVector& WorldLocation, double Weight, double BlendS, bool bElbowDown, bool bAnatomicHinge)
{
	USandboxAnimInstance* Animation = bStarted ? AnimInstance() : nullptr;
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Hand);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (!Animation || Root == INDEX_NONE)
	{
		return false;
	}
	const bool bLeft = BoneTable.SideOf(Hand) == 0;
	// A reach bends the elbow back and out; a guard keeps it down, so that the forearm stands before the face.
	Animation->SetLimbBend(End, bElbowDown ? FVector(bLeft ? 0.3 : -0.3, 0.2, -1.0).GetSafeNormal() : FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector::XAxisVector,
		/*bEaseTwice*/ bElbowDown, bAnatomicHinge);
	FSandboxJointLimits Shoulder;
	FSandboxJointLimits Elbow;
	if (FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Root), Shoulder) && FSandboxPoseRig::ReadJointLimits(Mesh, Skeleton.GetBoneName(Middle), Elbow))
	{
		Animation->SetLimbRanges(End, Shoulder, Elbow);
	}
	Animation->SetLimbTarget(End, WorldLocation, Weight, BlendS);
	return true;
}

void USandboxBodyController::UpdateGuard()
{
	SANDBOX_SCOPE(UpdateGuard);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	const FSandboxSeen* Thing = Sense.Seen.FindByPredicate([this](const FSandboxSeen& Each) { return Each.Name == GuardOn; });
	if (ElapsedS >= GuardUntilS || !IsUpright() || States.Now == ESandboxBodyState::GetUp || IsPosedFromOutside() || !Head || (!Thing && !bGuardPlaced))
	{
		StopGuard();
		return;
	}
	// Toward the threat as it is now, guard_reach_cm from the face; where it was last if it is no longer told.
	const FVector Face = Head->GetCOMPosition();
	USandboxAnimInstance* Animation = AnimInstance();
	if (Look.GuardBoth > 0.5)
	{
		// L7: both forearms before the face, the palms to the threat, by the threat's way from the face (kept when it is no longer told).
		if (Thing)
		{
			GuardTowardCm = (Thing->LocationCm - Face).GetSafeNormal();
		}
		const FVector Toward = GuardTowardCm.IsNearlyZero() ? FVector(0.0, 1.0, 0.0) : GuardTowardCm;
		FVector Left = FVector::CrossProduct(Toward, FVector::UpVector).GetSafeNormal();
		Left = Left.IsNearlyZero() ? FVector(1.0, 0.0, 0.0) : Left;
		const auto PointOf = [&](int32 Side) { return Face + Toward * Look.GuardNearCm + Left * (Side == 0 ? Look.GuardSpreadCm : -Look.GuardSpreadCm) + FVector::UpVector * Look.GuardUpCm; };
		// A guarding arm that a hand takes hold of is let go to that hand (R2's held arm answers it): the second at once, the first with
		// the whole guard. (A guard that held its arm against the hand that holds it would pull against the hand.)
		if (GuardSecond >= 0 && IsArmHeld(GuardSecond))
		{
			if (bGuardSecondPlaced && Animation)
			{
				const int32 Held = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[GuardSecond]);
				if (Held != INDEX_NONE)
				{
					Animation->SetLimbTarget(Held, GuardSecondPointCm, 0.0, Look.GuardBlendS);
				}
			}
			++PerceptionView.GuardArmsHeld;
			GuardSecond = -1;
			bGuardSecondPlaced = false;
			bGuardSecondBlocked = true;
		}
		if (IsArmHeld(GuardSide))
		{
			++PerceptionView.GuardArmsHeld;
			StopGuard();
			return;
		}
		// The second arm, if nothing else has it (a hold, a palm, a catch, a hand that holds it).
		const int32 Other = 1 - GuardSide;
		if (GuardSecond < 0 && !bGuardSecondBlocked && IsHandFree(Other) && !IsArmHeld(Other) && Other != FaceHoldSide && !bBellyHoldOn && !PalmRun[Other].bLetting &&
			!bHoldReleasing[Other] && !(FallRun.bActive && FallRun.bCatching[Other]))
		{
			GuardSecond = Other;
			bGuardSecondPlaced = false;
			++PerceptionView.GuardsBoth;
		}
		SetPalmAxes();
		for (const int32 Side : { GuardSide, GuardSecond })
		{
			if (Side < 0 || !Animation)
			{
				continue;
			}
			const int32 Each = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
			const FVector Point = PointOf(Side);
			bool& bPlaced = Side == GuardSide ? bGuardPlaced : bGuardSecondPlaced;
			if (!bPlaced)
			{
				PlaceArm(Hands[Side], Point, 1.0, Look.GuardBlendS, /*bElbowDown*/ true);
				FSandboxPoseRig::ReadJointLimits(Mesh, Hands[Side], PalmWristLimits[Side]);
				bPlaced = true;
			}
			else if (Each != INDEX_NONE)
			{
				Animation->MoveLimbTarget(Each, Point, nullptr, nullptr, 0.0, 0.0);
			}
			if (Each != INDEX_NONE && !PalmLocal[Side].IsNearlyZero())
			{
				Animation->SetLimbEndAim(Each, FVector::UpVector, Toward, HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], Look.GuardPalmShare);
			}
			(Side == GuardSide ? GuardPointCm : GuardSecondPointCm) = Point;
		}
		return;
	}
	const FVector Point = Thing ? Face + (Thing->LocationCm - Face).GetSafeNormal() * Look.GuardReachCm : GuardPointCm;
	const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[GuardSide]);
	if (!bGuardPlaced)
	{
		PlaceArm(Hands[GuardSide], Point, 1.0, Look.GuardBlendS, /*bElbowDown*/ true);
		bGuardPlaced = true;
	}
	else if (Animation && End != INDEX_NONE)
	{
		Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
	}
	GuardPointCm = Point;
}

void USandboxBodyController::StopGuard()
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	if (GuardSide >= 0 && bGuardPlaced)
	{
		// Let go at its last point. (Carried with the chest as the holds' hands are, the side counted as being let go and a new threat on it
		// within guard_blend_s got no raised arm, where the guard rises again 0.15 s after it: taken back, the fifth window's last reading.
		// A guarding body that falls keeps this hand up there for the blend; perception only.)
		if (USandboxAnimInstance* Animation = AnimInstance())
		{
			const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[GuardSide]);
			if (End != INDEX_NONE)
			{
				Animation->SetLimbTarget(End, GuardPointCm, 0.0, Tuning.Perception.GuardBlendS);
			}
		}
	}
	// L7 (perception.guard_both): the second arm let go the same way.
	if (GuardSecond >= 0 && bGuardSecondPlaced)
	{
		if (USandboxAnimInstance* Animation = AnimInstance())
		{
			const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[GuardSecond]);
			if (End != INDEX_NONE)
			{
				Animation->SetLimbTarget(End, GuardSecondPointCm, 0.0, Tuning.Perception.GuardBlendS);
			}
		}
	}
	GuardSecond = -1;
	bGuardSecondPlaced = false;
	bGuardSecondBlocked = false;
	GuardTowardCm = FVector::ZeroVector;
	GuardSide = -1;
	GuardOn = NAME_None;
	bGuardPlaced = false;
}

bool USandboxBodyController::IsGradedArmFree(int32 Side) const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const USandboxAnimInstance* Animation = AnimInstance();
	const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	if (End == INDEX_NONE)
	{
		return false;
	}
	// Its own placement aside, nothing else places the arm (a hold of the face or the belly, a palm, a catch, a hand offered, the event
	// guard, a palm on a tabletop, a hand that holds it, the protective pose), and the hand is not let go from another's hold.
	const bool bOwn = bGradedPlaced[Side];
	const bool bOthers = !bOwn && (Animation->GetLimbWeight(End) > 0.0 || Animation->GetLimbGoalWeight(End) > 0.0);
	return !bOthers && !IsArmHeld(Side) && Side != FaceHoldSide && !bBellyHoldOn && !PalmRun[Side].bOn && !PalmRun[Side].bLetting &&
		!bHoldReleasing[Side] && !(FallRun.bActive && FallRun.bCatching[Side]) && !(Offer.bActive && Offer.Side == Side) && GuardSide != Side &&
		GuardSecond != Side && !TableRun.bPlaced[Side] && !TableRun.bReleasing[Side] && !bProtectPose;
}

void USandboxBodyController::UpdateGradedGuard(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateGradedGuard);
	// Decision 203 (decision 187): "better by the distance: with a fist about 50 cm from the face the hands are as if ready, raised a little
	// nearer the chest; with the fist close the hands are before the face, something like an opened, relaxed fist". Both arms, by the nearest
	// fist's gap to the face, along the trunk's own front: the hands never go toward the fist (the event guard "reached its fingers forward").
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	if (!Animation || !Head || !Head->IsValidBodyInstance() || !Chest || !Chest->IsValidBodyInstance())
	{
		return;
	}
	const bool bOn = Look.GuardGraded > 0.5 && IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside();
	const double GapCm = GradedFistGapCm;
	if (GapCm >= 0.0)
	{
		PerceptionView.GradedFistMinCm = PerceptionView.GradedFistMinCm < 0.0 ? GapCm : FMath::Min(PerceptionView.GradedFistMinCm, GapCm);
	}
	// Ready from far to near, before the face from its own far to near (1 nearer still).
	const double ReadyWanted = bOn && GapCm >= 0.0 ? 1.0 - FMath::SmoothStep(Look.GuardReadyNearCm, Look.GuardReadyFarCm, GapCm) : 0.0;
	const double FaceWanted = bOn && GapCm >= 0.0 ? 1.0 - FMath::SmoothStep(Look.GuardFaceNearCm, Look.GuardFaceFarCm, GapCm) : 0.0;
	// The trunk's own ways: its front over the floor (across the line of the shoulders and the trunk's line: the hips' line, TrunkForward's,
	// swung round in a step and turned the hands' targets over by 173 degrees), the world's up, and its left.
	const FSandboxSensedBody* Hips = SenseBody(Tuning.Rig.Pelvis);
	FVector Front = Hips && Hips->IsValidBodyInstance() ? FVector::CrossProduct(Mesh->GetBoneLocation(FName(TEXT("upperarm_r"))) - Mesh->GetBoneLocation(FName(TEXT("upperarm_l"))),
		Chest->GetUnrealWorldTransform().GetLocation() - Hips->GetUnrealWorldTransform().GetLocation()) : TrunkForward();
	Front.Z = 0.0;
	Front = Front.GetSafeNormal();
	if (Front.IsNearlyZero())
	{
		return;
	}
	// (Unreal's axes: front cross up is the left, as the event guard has it.)
	const FVector Left = FVector::CrossProduct(Front, FVector::UpVector).GetSafeNormal();
	SetPalmAxes();
	bool bReady = false;
	bool bFace = false;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
		if (End == INDEX_NONE)
		{
			continue;
		}
		if (bGradedReleasing[Side])
		{
			// Being let go: forgotten once its weight has gone (unless another user has placed the arm since: its settings are that user's).
			if (Animation->GetLimbWeight(End) <= 0.0 || Animation->GetLimbGoalWeight(End) > 0.0)
			{
				if (Animation->GetLimbGoalWeight(End) <= 0.0)
				{
					Animation->ClearLimbSettings(End);
				}
				bGradedReleasing[Side] = false;
			}
			continue;
		}
		// An arm that something else has taken is that user's from this tick: its levels go to nothing, its limb is not touched.
		if (!IsGradedArmFree(Side))
		{
			GradedReady[Side] = 0.0;
			GradedFace[Side] = 0.0;
			if (bGradedPlaced[Side])
			{
				bGradedPlaced[Side] = false;
				++PerceptionView.GuardArmsHeld;
			}
			continue;
		}
		// Up quickly, down slowly, never in one step.
		const auto Ease = [&](double& Level, double Wanted)
		{
			const double TimeS = Wanted > Level ? Look.GuardRiseS : Look.GuardFallS;
			Level += (Wanted - Level) * (TimeS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / TimeS) : 1.0);
			Level = FMath::Clamp(Level, 0.0, 1.0);
		};
		Ease(GradedReady[Side], ReadyWanted);
		Ease(GradedFace[Side], FaceWanted);
		const double Weight = FMath::Max(GradedReady[Side], GradedFace[Side]);
		const double Out = Side == 0 ? 1.0 : -1.0;
		const FVector ReadyPoint = Chest->GetCOMPosition() + Front * Look.GuardReadyForeCm + FVector::UpVector * Look.GuardReadyUpCm + Left * (Out * Look.GuardReadySpreadCm);
		// Before the face: at the face's height, but ahead of the chest, not of the head (a head thrown back by a blow put the point above and
		// behind the shoulder, and the upper arm's target turned over by 173 degrees).
		const FVector ChestAt = Chest->GetCOMPosition();
		const FVector FacePoint = FVector(ChestAt.X, ChestAt.Y, Head->GetCOMPosition().Z) + Front * Look.GuardFaceForeCm - FVector::UpVector * Look.GuardFaceDownCm +
			Left * (Out * Look.GuardFaceSpreadCm);
		// The hand rises from where it hangs (kept in the chest's frame from the moment the guard took the arm) toward the ready point and
		// on before the face, the placement whole: weighted in part between the hanging arm and the raised one, the arm swung forward and
		// out first, "reaching" again.
		if (!bGradedPlaced[Side] && Weight > Look.GuardGradedStart)
		{
			const FSandboxSensedBody* HandBody = SenseBody(Hands[Side]);
			const FVector HandAt = HandBody && HandBody->IsValidBodyInstance() ? HandBody->GetUnrealWorldTransform().GetLocation() : ReadyPoint;
			const FSandboxSensedBody* HipsAt = SenseBody(Tuning.Rig.Pelvis);
			GradedRestLocal[Side] = (HipsAt && HipsAt->IsValidBodyInstance() ? HipsAt->GetUnrealWorldTransform() : Chest->GetUnrealWorldTransform()).InverseTransformPositionNoScale(HandAt);
			PlaceArm(Hands[Side], HandAt, 1.0, Look.GuardRiseS, /*bElbowDown*/ true);
			// The elbow back, down and a little out, across the line to the hand wherever it is: the guard's "down" lies along that line for a
			// hand that hangs below its shoulder, the bend was undefined, and the lowered hand was thrown out to the side.
			Animation->SetLimbBend(End, FVector(Side == 0 ? Look.GuardElbowOut : -Look.GuardElbowOut, -Look.GuardElbowBack, -Look.GuardElbowDown).GetSafeNormal(),
				FVector::XAxisVector, /*bEaseTwice*/ true);
			FSandboxPoseRig::ReadJointLimits(Mesh, Hands[Side], PalmWristLimits[Side]);
			bGradedPlaced[Side] = true;
			GradedPointCm[Side] = HandAt;
		}
		// Where the hand hangs: where it hung as the guard took the arm, in the pelvis's frame (the pose's own hang: let go anywhere else, the
		// arm swung out on its way back to the pose; kept in the chest's frame, it went forward as the trunk turned to the fist and the lowered
		// arm reached toward it). Before the arm is taken, from the shoulder straight down, a little ahead and out.
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FName Upper = Skeleton.GetBoneName(Skeleton.GetParentIndex(Skeleton.GetParentIndex(End)));
		const double ArmCm = ReferenceArmCm(Skeleton, Hands[Side]);
		const FTransform HipsNow = Hips && Hips->IsValidBodyInstance() ? Hips->GetUnrealWorldTransform() : Chest->GetUnrealWorldTransform();
		const FVector RestPoint = Look.GuardRestKept > 0.5 && bGradedPlaced[Side] ? HipsNow.TransformPositionNoScale(GradedRestLocal[Side]) :
			Mesh->GetBoneLocation(Upper) - FVector::UpVector * (ArmCm * Look.GuardRestArmShare) + Front * Look.GuardRestForeCm + Left * (Out * Look.GuardRestOutCm);
		const FVector Point = FMath::Lerp(FMath::Lerp(RestPoint, ReadyPoint, FMath::Clamp(Weight, 0.0, 1.0)), FacePoint, FMath::Clamp(GradedFace[Side], 0.0, 1.0));
		if (!bGradedPlaced[Side])
		{
			GradedReady[Side] = Weight > 0.0 ? GradedReady[Side] : 0.0;
			continue;
		}
		// (Both levels under the start: they ease toward nothing and never reach it, and an arm asked for nothing more stayed held out.)
		if (Weight <= Look.GuardGradedStart)
		{
			// Back where it hangs: let go from there over the fall's time (over the rise's 0.1 s the arm swung out to the side and back), its
			// settings forgotten once its weight has gone.
			Animation->SetLimbTarget(End, RestPoint, 0.0, Look.GuardFallS);
			bGradedPlaced[Side] = false;
			bGradedReleasing[Side] = true;
			GradedReady[Side] = 0.0;
			GradedFace[Side] = 0.0;
			continue;
		}
		Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
		// The palm toward the face's middle and the fingers up as the hand comes before the face (not toward the fist).
		if (!PalmLocal[Side].IsNearlyZero())
		{
			const FVector PalmWay = (-Front * 0.5 - Left * (Out * 0.85)).GetSafeNormal();
			Animation->SetLimbEndAim(End, FVector::UpVector, PalmWay, HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], Look.GuardGradedPalmShare * GradedFace[Side],
				Tuning.Behaviour.PalmAimFadeFromDeg, Tuning.Behaviour.PalmAimFadeToDeg);
		}
		GradedPointCm[Side] = Point;
		bReady = bReady || GradedReady[Side] >= 0.5;
		bFace = bFace || GradedFace[Side] >= 0.5;
	}
	PerceptionView.GradedReadyS += bReady ? DeltaTime : 0.0;
	PerceptionView.GradedFaceS += bFace ? DeltaTime : 0.0;
}

bool USandboxBodyController::FindSurface(const FBodyInstance& Body, const FVector& NearCm, const FVector& FromWay, FVector& OutPointCm, FVector& OutWay) const
{
	// From a point 30 cm out toward where the blow came from, the nearest point of the body's shapes: the surface as the blow met it,
	// also for an impulse given at the body's middle (10 cm behind the head's centre of mass is still inside the head). Read only.
	const FVector Outside = NearCm + FromWay.GetSafeNormal() * 30.0;
	FVector On = NearCm;
	const float Far = SandboxShapes::DistanceToBody(Body, Outside, On);
	if (Far > UE_KINDA_SMALL_NUMBER)
	{
		OutPointCm = On;
		OutWay = (Outside - On).GetSafeNormal();
		return !OutWay.IsNearlyZero();
	}
	return false;
}

double USandboxBodyController::PalmArmScale(FName ChildBone) const
{
	// (A body that lies holds its arms with about a seventh of a standing body's spring, 6 N*m/rad for 40: at twice that, an arm of a body slumped against a wall
	// could not lift its hand to its head, 21 cm short; FR-62, decision 171.)
	const double Strength = States.Now == ESandboxBodyState::Lying && Tuning.Behaviour.PalmArmStrengthLying > 0.0 ? Tuning.Behaviour.PalmArmStrengthLying
		: Tuning.Behaviour.PalmArmStrength;
	return 1.0 + (Strength - 1.0) * PalmArmShare(ChildBone);
}

double USandboxBodyController::PalmArmShare(FName ChildBone) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((PalmRun[Side].bPlaced || bPalmAimCarried[Side]) && (ChildBone == Chain[Side][0] || ChildBone == Chain[Side][1] || ChildBone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = AnimInstance();
			const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			const double Weight = End != INDEX_NONE ? FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 0.0;
			// (Not over a cover's pose, whose arms have the cover's own strength, three times the body's: twice that pressed
			// the palms on a covered belly with 107 to 125 N.)
			// (By the cover's share, not its flag: the flag goes as the cover ends, in the tick the palms are let go, while the
			// cover's strength still fades for protect_blend_s; the second reading.)
			// (And by all of it: switched at the share's end, the arm gained 40% in a tick, 0.34 s into being let go; the third reading.)
			return Weight * (1.0 - FMath::Clamp(ProtectShare, 0.0, 1.0));
		}
	}
	return 0.0;
}

bool USandboxBodyController::IsPalmArmStrong() const
{
	return PalmRun[0].bPlaced || PalmRun[1].bPlaced || bPalmAimCarried[0] || bPalmAimCarried[1] || bPalmArmWasStrong;
}

bool USandboxBodyController::IsArmHeld(int32 Side) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (const FSandboxBodyHold& Each : Sense.Holds)
	{
		if (Each.Bone == Chain[Side][0] || Each.Bone == Chain[Side][1] || Each.Bone == Chain[Side][2])
		{
			return true;
		}
	}
	return false;
}

void USandboxBodyController::StartPalm(int32 Side, FName Bone, const FVector& PointLocal, const FVector& OutLocal, bool bBehind, bool bHeadCover)
{
	FPalmHold& Hold = PalmRun[Side];
	Hold = FPalmHold();
	Hold.bOn = true;
	Hold.bBehind = bBehind;
	Hold.bHeadCover = bHeadCover;
	Hold.Bone = Bone;
	Hold.PointLocal = PointLocal;
	Hold.OutLocal = OutLocal;
}

bool USandboxBodyController::UpdatePalm(int32 Side, double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePalm);
	// L3, item 1: the palm's middle on a point of the struck body's surface, facing it. The wrist is what the placement moves, so its
	// target is the place, a little inside the surface, less the hand's length to the palm's middle along the surface and the hand's
	// thickness out of it; the hand is turned to lie that way; and the target is moved slowly by what the palm still misses (the arm
	// sags under its own weight).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	FPalmHold& Hold = PalmRun[Side];
	const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
	const FSandboxSensedBody* Struck = SenseBody(Hold.Bone);
	const FSandboxSensedBody* Hand = SenseBody(Hands[Side]);
	const FSandboxSensedBody* Upper = SenseBody(Uppers[Side]);
	const FSandboxSensedBody* Lower = SenseBody(Lowers[Side]);
	SetPalmAxes();
	if ((!Hold.bOn && !Hold.bLetting) || !Animation || End == INDEX_NONE || !Struck || !Struck->IsValidBodyInstance() || !Hand || !Hand->IsValidBodyInstance() ||
		!Upper || !Upper->IsValidBodyInstance() || !Lower || !Lower->IsValidBodyInstance() || PalmLocal[Side].IsNearlyZero())
	{
		return false;
	}
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	const FVector Out = StruckNow.TransformVectorNoScale(Hold.OutLocal).GetSafeNormal();
	const FVector Goal = StruckNow.TransformPositionNoScale(Hold.PointLocal) - Out * Life.PalmPressCm;
	// The hand lies along the forearm's way over the surface: from about where the elbow will be (below and a little behind the
	// shoulder; up and out for the back of the head) toward the place, less its part out of the surface.
	const FVector Shoulder = Upper->GetUnrealWorldTransform().GetLocation();
	const double UpperCm = FVector::Dist(Shoulder, Lower->GetUnrealWorldTransform().GetLocation());
	// The trunk's own up and forward: the world's for a body that is upright (as it was measured), the body's own for one that
	// lies (from the pelvis to between the shoulders, and square to the line of the shoulders).
	FVector UpWay = FVector::UpVector;
	FVector Ahead = TrunkForward();
	if (!IsUpright())
	{
		const FSandboxSensedBody* Other = SenseBody(Uppers[1 - Side]);
		const FSandboxSensedBody* Hips = SenseBody(FName(TEXT("pelvis")));
		if (Other && Other->IsValidBodyInstance() && Hips && Hips->IsValidBodyInstance())
		{
			const FVector OtherShoulder = Other->GetUnrealWorldTransform().GetLocation();
			const FVector Along = ((Shoulder + OtherShoulder) * 0.5 - Hips->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
			const FVector ToRight = (Side == 0 ? OtherShoulder - Shoulder : Shoulder - OtherShoulder).GetSafeNormal();
			const FVector Front = FVector::CrossProduct(ToRight, Along).GetSafeNormal();
			if (!Along.IsNearlyZero() && !Front.IsNearlyZero())
			{
				UpWay = Along;
				Ahead = Front;
			}
		}
	}
	const FVector Outward = FVector::CrossProduct(UpWay, Ahead).GetSafeNormal() * (Side == 0 ? -1.0 : 1.0);
	if (!Hold.bPlaced)
	{
		Hold.bHigh = FVector::DotProduct(Goal - Shoulder, UpWay) > 0.0;
	}
	// (A place above the shoulder is reached from before the chest and below: the palm on a struck cheek has its wrist by the chin
	// and its fingers toward the ear. Reached from below the shoulder, the wrist would be 15 cm from it, a fold the elbow cannot make.)
	// (The back of the head: out, up and forward by behaviour.palm_behind_elbow_*; decision 133: up and out, the forearm lay across the
	// back of the head and the fingers stood out past the far ear.)
	// (A covered head's elbows: in the trunk's own frame, which for a body that lies is not the mesh's: given in the mesh's, the elbows of
	// a body on its back went out to the sides of the head, not up before the face.)
	const FVector HeadElbowWay = (Outward * Life.PalmHeadElbowOut + UpWay * Life.PalmHeadElbowUp + Ahead * Life.PalmHeadElbowFore).GetSafeNormal();
	const FVector ElbowAbout = Shoulder + (Hold.bHeadCover ? HeadElbowWay
		: Hold.bBehind ? (Outward * Life.PalmBehindElbowOut + UpWay * Life.PalmBehindElbowUp + Ahead * Life.PalmBehindElbowFore).GetSafeNormal()
		: Hold.bHigh ? Outward * 0.3 - UpWay * 0.5 + Ahead * 0.7 : Outward * 0.1 - UpWay * 0.3 - Ahead * 0.5) * UpperCm;
	// (A place below the shoulder, on the trunk: the forearm lies across the trunk's front and the hand points to the body's middle,
	// a little down. Pointed down, with the elbow behind, the forearm met the flank and held the palm 8 cm off the belly.)
	// (Only on the trunk: on a limb, a struck thigh, the hand lies along its own forearm's way, as on the head.)
	FVector Along = Hold.bHeadCover || Hold.bBehind || Hold.bHigh || !IsTrunkBone(Hold.Bone) ? Goal - ElbowAbout : -Outward - UpWay * 0.25;
	Along = (Along - Out * (Along | Out)).GetSafeNormal();
	if (Along.IsNearlyZero())
	{
		Along = (UpWay - Out * (UpWay | Out)).GetSafeNormal();
	}
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return false;
	}
	const FTransform HandNow = Hand->GetUnrealWorldTransform();
	const FVector PalmWay = HandNow.GetRotation().RotateVector(PalmLocal[Side]);
	const FVector PalmLine = HandNow.TransformPositionNoScale(HandAlongLocal[Side] * Life.PalmAlongCm);
	if (HandThickCm[Side] < 0.0)
	{
		// The hand's own thickness at the palm's middle, from its shape, once: 20 cm out of the palm and back to the nearest point of it.
		FVector OnHand;
		const float Far = SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + PalmWay * 20.0, OnHand);
		HandThickCm[Side] = Far > 0.0f ? FMath::Clamp(20.0 - static_cast<double>(Far), 0.0, 5.0) : 1.5;
		{
			FVector Unused;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s hand's shape at the palm's middle: %.1f cm out of the palm, %.1f cm out of its back; %.1f cm beyond the palm's middle along the hand"),
				Side == 0 ? TEXT("left") : TEXT("right"), 20.0 - Far, 20.0 - SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine - PalmWay * 20.0, Unused),
				30.0 - SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + HandNow.GetRotation().RotateVector(HandAlongLocal[Side]) * 30.0, Unused));
		}
		FSandboxPoseRig::ReadJointLimits(Mesh, Hands[Side], PalmWristLimits[Side]);
	}
	const double ThickCm = HandThickCm[Side];
	// Where the palm's middle is now, on the hand's surface, and how far from the struck body's (0 inside it or on it).
	const FVector PalmNow = PalmLine + PalmWay * ThickCm;
	FVector OnStruck;
	float GapCm = SandboxShapes::DistanceToBody(*Struck->Engine, PalmNow, OnStruck);
	if (IsTrunkBone(Hold.Bone))
	{
		static const FName Trunk[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
		for (const FName& Each : Trunk)
		{
			const FSandboxSensedBody* Body = SenseBody(Each);
			const float EachGap = Body && Body->IsValidBodyInstance() && Each != Hold.Bone ? SandboxShapes::DistanceToBody(*Body->Engine, PalmNow, OnStruck) : -1.0f;
			GapCm = EachGap >= 0.0f && (GapCm < 0.0f || EachGap < GapCm) ? EachGap : GapCm;
		}
	}
	if (Hold.bPlaced && Hold.FullS < 0.0 && Animation->GetLimbWeight(End) >= 0.999)
	{
		Hold.FullS = ElapsedS;
	}
	// What the hand's body presses on the struck body with (the frame's contacts, summed by OnBodyHit), smoothed over a tenth of a second.
	const bool bContact = Hold.FrameNs > 0.0;
	// (A hand that lies on the other hand of the same hold has arrived as well: it is moved in no further.)
	const bool bOnHand = Hold.FrameHandNs > 0.0;
	{
		const double Follow = DeltaTime > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / 0.1) : 1.0;
		Hold.PressN += ((DeltaTime > 0.0 ? Hold.FrameNs / DeltaTime : 0.0) - Hold.PressN) * Follow;
		Hold.FrameNs = 0.0;
		Hold.FrameHandNs = 0.0;
	}
	// The rest of L3 (decision 133): the palm comes to a point palm_approach_cm out of the surface first, and goes in from there once it
	// is near that point (or palm_approach_max_s after its weight is whole, or as soon as the hand touches the struck body).
	const bool bApproach = Life.PalmApproachCm > 0.0;
	if (bApproach && Hold.bPlaced && Hold.ApproachShare > 0.0)
	{
		if (Hold.ApproachInFromS < 0.0)
		{
			const FVector OutThere = Goal + Out * (Life.PalmPressCm + Life.PalmApproachCm);
			if (bContact || (Hold.FullS >= 0.0 && (FVector::Dist(PalmNow, OutThere) <= Life.PalmApproachNearCm || ElapsedS - Hold.FullS >= Life.PalmApproachMaxS)))
			{
				Hold.ApproachInFromS = ElapsedS;
			}
		}
		if (Hold.ApproachInFromS >= 0.0)
		{
			const double InShare = Life.PalmApproachInS > 0.0 ? FMath::Clamp((ElapsedS - Hold.ApproachInFromS) / Life.PalmApproachInS, 0.0, 1.0) : 1.0;
			Hold.ApproachShare = 1.0 - FMath::SmoothStep(0.0, 1.0, InShare);
		}
	}
	const double ApproachOutCm = bApproach ? Life.PalmApproachCm * Hold.ApproachShare : 0.0;
	// Whether the hand is still on the struck body's own frame (it has come as far as its target takes it): the servo adds up only then.
	// (Added up while the arm still travelled, it took the way the arm had yet to go, 7 to 10 cm, and pressed 36 N when the hand came.)
	const bool bHandStill = Life.PalmSeekStillCmPerS <= 0.0 ||
		(Hand->GetUnrealWorldVelocity() - Struck->Engine->GetUnrealWorldVelocityAtPoint(PalmNow)).Size() <= Life.PalmSeekStillCmPerS;
	if (Hold.bPlaced && Life.PalmServoPerS > 0.0 && Hold.FullS >= 0.0 && ElapsedS - Hold.FullS >= Life.PalmServoAfterS && bApproach && Hold.ApproachShare > 0.0 && bHandStill)
	{
		// While it comes to the point out there, the servo takes what the palm misses of that point, all of it: what the pose leaves
		// between the target and the hand (its trunk is not the body's, and the arm sags) is the same out there and on the place.
		const FVector Miss = Goal + Out * ApproachOutCm - PalmNow;
		const FVector Servo = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Miss * FMath::Min(Life.PalmServoPerS * DeltaTime, 1.0);
		Hold.ServoLocal = StruckNow.InverseTransformVectorNoScale(Servo.GetClampedToMaxSize(Life.PalmServoMaxCm));
	}
	else if (Hold.bPlaced && Life.PalmServoPerS > 0.0 && Hold.FullS >= 0.0 && ElapsedS - Hold.FullS >= Life.PalmServoAfterS && (!bApproach || Hold.ApproachShare <= 0.0))
	{
		FVector Miss = Goal - PalmNow;
		const bool bSeek = Life.PalmSeekCmPerS > 0.0;
		if (bSeek || bContact || bOnHand || (GapCm >= 0.0f && GapCm <= 0.2f))
		{
			// A hand that touches is moved along the surface only: pressed no harder for what is left of the way in (its heel or its
			// fingers meet a round head before the palm's middle does).
			Miss -= Out * (Miss | Out);
		}
		if (bSeek && (bContact || bOnHand || Hold.PressN >= Life.PalmPressMinN || !bHandStill))
		{
			// (Nor while the hand still travels: the miss along the surface added up the way the arm had yet to go, as the press did;
			// the reading of 30 November, evening.)
			// Held by contact: a hand that touches stays where it touches. (Moved along the surface by what its palm's middle
			// missed, the target went on along the head while the hand held on by its edge, 10 to 16 cm, and the hand slid off.)
			Miss = FVector::ZeroVector;
		}
		FVector Servo = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Miss * FMath::Min(Life.PalmServoPerS * DeltaTime, 1.0);
		if (Hold.PressN > Life.PalmPressMaxN)
		{
			// And one that presses too hard is taken back out.
			Servo += Out * Life.PalmEaseCmPerS * DeltaTime;
		}
		else if (bSeek && Hold.PressN < Life.PalmPressMinN && !bOnHand && bHandStill)
		{
			// Held by contact (decision 140): a hand that presses too little, or not at all, is moved in until it presses; the arm
			// sags and the head sways, and a palm put at a point by the place rested off it (the back of the head, 1.1 cm; the thigh).
			Servo -= Out * Life.PalmSeekCmPerS * DeltaTime;
		}
		Hold.ServoLocal = StruckNow.InverseTransformVectorNoScale(Servo.GetClampedToMaxSize(Life.PalmServoMaxCm));
	}
	const FVector Moved = StruckNow.TransformVectorNoScale(Hold.ServoLocal) + Out * ApproachOutCm;
	FVector Wrist = Goal - Along * Life.PalmAlongCm + Out * ThickCm + Moved;
	{
		// Never nearer its own shoulder than the elbow can fold to (palm_reach_min_share of the arm's length): out along the line
		// from the shoulder. The hand then bends at the wrist to reach the place: it lies from that wrist toward the place, over
		// the surface, and the wrist is put where such a hand begins (twice: the second wrist is again a little too near).
		const double ArmCm = UpperCm + FVector::Dist(Lower->GetUnrealWorldTransform().GetLocation(), HandNow.GetLocation());
		const double LeastCm = Life.PalmReachMinShare * ArmCm;
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FVector FromShoulder = Wrist - Shoulder;
			if (FromShoulder.SizeSquared() >= LeastCm * LeastCm || FromShoulder.IsNearlyZero())
			{
				break;
			}
			Wrist = Shoulder + FromShoulder.GetSafeNormal() * LeastCm;
			FVector Bent = Goal + Out * ThickCm + Moved - Wrist;
			Bent = (Bent - Out * (Bent | Out)).GetSafeNormal();
			if (Bent.IsNearlyZero())
			{
				break;
			}
			Along = Bent;
			if (Pass == 0)
			{
				Wrist = Goal - Along * Life.PalmAlongCm + Out * ThickCm + Moved;
			}
		}
	}
	if (!Hold.bPlaced)
	{
		// Solved for the whole target and blended by the joints' turns, the elbow about its own axis (the guard's and the catch's ways:
		// no hand on its way past the shoulder, no hinge turned over); the elbow down and back by the trunk, or up and out.
		// The pole has to lie across the line from the shoulder to the wrist: for a wrist above its shoulder "down" is along that
		// line, the bend was undefined and the upper arm's target turned over by 160 to 178 degrees in the middle of a hold of the
		// cheek. So the elbow of a hand at the head goes forward before the chest, that of a hand at the trunk back by the side.
		const bool bLeft = Side == 0;
		const FVector Pole = !Hold.PoleOwn.IsNearlyZero() ? FVector(bLeft ? Hold.PoleOwn.X : -Hold.PoleOwn.X, Hold.PoleOwn.Y, Hold.PoleOwn.Z)
			: Hold.bHeadCover ? Mesh->GetComponentTransform().InverseTransformVectorNoScale(HeadElbowWay)
			: Hold.bBehind ? FVector(bLeft ? Life.PalmBehindElbowOut : -Life.PalmBehindElbowOut, Life.PalmBehindElbowFore, Life.PalmBehindElbowUp)
			: Hold.bHigh ? FVector(bLeft ? Life.PalmElbowOut : -Life.PalmElbowOut, Life.PalmElbowFore, -1.0)
			: FVector(bLeft ? Life.PalmElbowLowOut : -Life.PalmElbowLowOut, -Life.PalmElbowBack, -Life.PalmElbowLowDown);
		Animation->SetLimbBend(End, Pole.GetSafeNormal(), FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
		FSandboxJointLimits ShoulderRange;
		FSandboxJointLimits ElbowRange;
		if (FSandboxPoseRig::ReadJointLimits(Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Mesh, Lowers[Side], ElbowRange))
		{
			Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
		}
		Animation->SetLimbTarget(End, Wrist, 1.0, Life.PalmBlendS);
		Hold.bPlaced = true;
		FramePalm(Side, End, Wrist);
		++BehaviourView.PalmHolds;
		const FSandboxSensedBody* PlaceBody = SenseBody(Hold.Bone);
		const FVector FromMiddle = PlaceBody ? Goal - PlaceBody->GetCOMPosition() : FVector::ZeroVector;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s palm on %s at %.3f s (the wrist %.1f cm from its shoulder, the hand %.1f cm thick, the palm %.1f cm from the place, the place %s cm from the body's middle%s)"),
			bLeft ? TEXT("left") : TEXT("right"), *Hold.Bone.ToString(), ElapsedS, FVector::Dist(Wrist, Shoulder), ThickCm, FVector::Dist(PalmNow, Goal),
			*FromMiddle.ToCompactString(), Hold.bHigh ? TEXT(", high") : TEXT(""));
	}
	else
	{
		Animation->MoveLimbTarget(End, Wrist, nullptr, nullptr, 0.0, 0.0);
		FramePalm(Side, End, Wrist);
	}
	// Audit 10 (life.hurt_palm_tilt_deg, asked by the hands on a struck thigh or chest): the hand aimed into the surface, fingers
	// first. (The forearm lies on the trunk or beside the thigh and a hand held flat in its line is 3 to 4 cm of air from the place:
	// two readers of the films saw a hand that hovers. A person's wrist bends and the palm lies down.)
	FVector AimAlong = Along;
	FVector AimPalm = -Out;
	if (Hold.TiltDeg > 0.0)
	{
		const double Tilt = FMath::DegreesToRadians(Hold.TiltDeg);
		AimAlong = (Along * FMath::Cos(Tilt) - Out * FMath::Sin(Tilt)).GetSafeNormal();
		AimPalm = -(Out * FMath::Cos(Tilt) + Along * FMath::Sin(Tilt)).GetSafeNormal();
	}
	Animation->SetLimbEndAim(End, AimAlong, AimPalm, HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], Hold.AimShare, Life.PalmAimFadeFromDeg, Life.PalmAimFadeToDeg);
	Hold.WristCm = Wrist;
	Hold.AlongWorld = AimAlong;
	Hold.PalmWorld = AimPalm;
	if (Hold.bLetting)
	{
		return true;
	}
	// Measuring only.
	if (GapCm >= 0.0f)
	{
		BehaviourView.PalmGapMinCm[Side] = BehaviourView.PalmGapMinCm[Side] < 0.0 ? GapCm : FMath::Min(BehaviourView.PalmGapMinCm[Side], static_cast<double>(GapCm));
		BehaviourView.PalmTouchS[Side] += GapCm <= 1.0f ? DeltaTime : 0.0;
	}
	Hold.GapCm = GapCm;
	BehaviourView.PalmHeldS[Side] += DeltaTime;
	BehaviourView.PalmContactS[Side] += bContact ? DeltaTime : 0.0;
	BehaviourView.PalmPressMaxN[Side] = FMath::Max(BehaviourView.PalmPressMaxN[Side], Hold.PressN);
	return true;
}

bool USandboxBodyController::TrunkOwnWays(FVector& OutUp, FVector& OutFront) const
{
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxSensedBody* Left = SenseBody(Shoulders[0]);
	const FSandboxSensedBody* Right = SenseBody(Shoulders[1]);
	const FSandboxSensedBody* Hips = SenseBody(FName(TEXT("pelvis")));
	if (!Left || !Left->IsValidBodyInstance() || !Right || !Right->IsValidBodyInstance() || !Hips || !Hips->IsValidBodyInstance())
	{
		return false;
	}
	const FVector LeftAt = Left->GetUnrealWorldTransform().GetLocation();
	const FVector RightAt = Right->GetUnrealWorldTransform().GetLocation();
	OutUp = ((LeftAt + RightAt) * 0.5 - Hips->GetUnrealWorldTransform().GetLocation()).GetSafeNormal();
	OutFront = FVector::CrossProduct((RightAt - LeftAt).GetSafeNormal(), OutUp).GetSafeNormal();
	return !OutUp.IsNearlyZero() && !OutFront.IsNearlyZero();
}

bool USandboxBodyController::FindTrunkSurface(const FVector& NearCm, const FVector& FromWay, FName& OutBone, FVector& OutPointCm, FVector& OutWay) const
{
	// Whichever of the trunk's bodies has the outermost surface there (FindSurface looks from 30 cm out along the way: the nearest
	// to there is the outermost).
	static const FName TrunkBones[3] = { FName(TEXT("pelvis")), FName(TEXT("spine_02")), FName(TEXT("spine_04")) };
	double Least = TNumericLimits<double>::Max();
	for (const FName& Each : TrunkBones)
	{
		const FSandboxSensedBody* Body = SenseBody(Each);
		FVector EachOn;
		FVector EachWay;
		if (Body && Body->IsValidBodyInstance() && FindSurface(*Body->Engine, NearCm, FromWay, EachOn, EachWay))
		{
			const double Far = FVector::DistSquared(NearCm + FromWay.GetSafeNormal() * 30.0, EachOn);
			if (Far < Least)
			{
				Least = Far;
				OutBone = Each;
				OutPointCm = EachOn;
				OutWay = EachWay;
			}
		}
	}
	return Least < TNumericLimits<double>::Max();
}

bool USandboxBodyController::ArmCarries(int32 Side) const
{
	// The arm under a body that lies on its side: its shoulder is the lower by behaviour.palm_under_arm_cm or more. (The world does not push on such a
	// hand, the trunk lies on the arm: asked for anyway, its palm stayed 11 cm from the face for the whole hold.)
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxSensedBody* Own = SenseBody(Shoulders[Side]);
	const FSandboxSensedBody* Other = SenseBody(Shoulders[1 - Side]);
	if (Own && Other && Own->IsValidBodyInstance() && Other->IsValidBodyInstance() && !IsUpright() &&
		Own->GetUnrealWorldTransform().GetLocation().Z < Other->GetUnrealWorldTransform().GetLocation().Z - Tuning.Behaviour.PalmUnderArmCm)
	{
		return true;
	}
	// By how hard the world pushes on its hand or forearm (a hand that only lies on the floor is pushed on with its own weight
	// and may be taken; after a fall backward at a wall both hands lay so, and nothing was held), and for a while after the
	// last such tick (one tick's force dips while the body bounces: the fourth reading of 29 November). Kept by the tick.
	return ElapsedS - ArmCarriedS[Side] <= Tuning.Behaviour.PalmCarryHoldS;
}

void USandboxBodyController::UpdateCoverPalms(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateCoverPalms);
	// L3, item 6 (C43): while a body that lies covers a struck trunk, groin or leg, the palms are laid on the struck place over the
	// cover's pose. Let go with the cover, when the body is no longer lying, for a struggle, a pose from outside or a knockdown's
	// face hold, or when a hand from outside takes a holding arm (an offered hand waits for the cover's end).
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Forearms[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
	const bool bHeadPalms = CoverPlace == ECoverPlace::Head && Life.CoverHeadPalms > 0.5;
	const bool bCovering = Life.Protect > 0.5 && Life.CoverPalms > 0.5 && ElapsedS < ProtectUntilS && bProtectPose && (CoverPlace != ECoverPlace::Head || bHeadPalms) &&
		States.Now == ESandboxBodyState::Lying;
	// (Not let go for an offered hand: the offer waits for the cover's end, and the palms go with the cover.)
	const bool bFree = !StruggleRun.bAttempting && !IsPosedFromOutside() && !bKnockFaceOn;
	const FSandboxSensedBody* Struck = SenseBody(CoverPalmBone);
	if (bCoverPalmsWanted && !bCoverPalmsOn)
	{
		if (ElapsedS >= ProtectUntilS || States.Now == ESandboxBodyState::GetUp || IsUpright() || (CoverPlace == ECoverPlace::Head && !bHeadPalms) || !Struck || !Struck->IsValidBodyInstance())
		{
			bCoverPalmsWanted = false;
		}
		else if (bHeadPalms && ElapsedS >= ProtectUntilS - Life.PalmTurnOutS - Life.PalmReleaseS)
		{
			// (Not in the last of the cover, where a head's palms are let go: laid and let go in one tick, the hold was counted and never
			// made; the reading of 30 November, evening.)
			bCoverPalmsWanted = false;
		}
		else if (bCovering && bFree && ProtectShare >= 0.5)
		{
			const FTransform StruckNow = Struck->GetUnrealWorldTransform();
			const FVector Place = StruckNow.TransformPositionNoScale(CoverPalmPointLocal);
			const FVector Out = StruckNow.TransformVectorNoScale(CoverPalmOutLocal).GetSafeNormal();
			FVector Up = FVector::UpVector;
			FVector Front = Out;
			// The trunk's own ways when they can be had; otherwise the world's up and the way out of the place.
			FVector OwnUp;
			FVector OwnFront;
			if (TrunkOwnWays(OwnUp, OwnFront))
			{
				Up = OwnUp;
				Front = OwnFront;
			}
			const FVector LeftWay = -FVector::CrossProduct(Up, Front).GetSafeNormal();
			// Which hands: free, not held, not carrying the body, and within the arm's reach of the place.
			bool bUse[2] = { false, false };
			bool bWait = false;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]);
				const FSandboxSensedBody* Forearm = SenseBody(Forearms[Side]);
				const FSandboxSensedBody* Hand = SenseBody(Side == 0 ? FName(TEXT("hand_l")) : FName(TEXT("hand_r")));
				if (!Shoulder || !Forearm || !Hand || !Shoulder->IsValidBodyInstance() || !Forearm->IsValidBodyInstance() || !Hand->IsValidBodyInstance())
				{
					continue;
				}
				const FVector ShoulderAt = Shoulder->GetUnrealWorldTransform().GetLocation();
				const double ReachCm = FVector::Dist(ShoulderAt, Forearm->GetUnrealWorldTransform().GetLocation()) +
					FVector::Dist(Forearm->GetUnrealWorldTransform().GetLocation(), Hand->GetUnrealWorldTransform().GetLocation()) + Life.PalmAlongCm;
				// Within the arm's reach, short of the straight arm a palm cannot lie flat with (a fixed design constant, decision 261).
				constexpr double ReachShare = 0.95;
				bUse[Side] = !IsArmHeld(Side) && !ArmCarries(Side) && FVector::Dist(ShoulderAt, Place) <= ReachShare * ReachCm;
				// A hand that could come but is still being let go by another hold (the face held after a knockdown) is waited
				// for: the palms are laid together.
				bWait = bWait || (bUse[Side] && !IsHandFree(Side));
			}
			if (bWait || (!bUse[0] && !bUse[1]))
			{
				// (No hand reaches the place yet: a leg drawn up by the cover's pose comes within reach.)
				return;
			}
			const bool bBoth = bUse[0] && bUse[1];
			int32 Laid = 0;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				bCoverPalm[Side] = false;
				if (!bUse[Side])
				{
					continue;
				}
				// Two palms on one place lie one above the other along the trunk's own up (on a leg as well), each a little to
				// its own side; one palm lies on the place itself.
				// (The back of a covered head: side by side, each cover_head_spread_cm to its own side, the palms together.)
				const FVector Near = bHeadPalms ? Place + (bBoth ? (Side == 0 ? LeftWay : -LeftWay) * Life.CoverHeadSpreadCm : FVector::ZeroVector)
					: bBoth ? Place + (Side == 0 ? LeftWay : -LeftWay) * Life.PalmStackSideCm + Up * (Side == 0 ? Life.PalmStackCm : -Life.PalmStackCm) : Place;
				FName OnBone = CoverPalmBone;
				FVector On;
				FVector Way;
				const bool bFound = IsTrunkBone(CoverPalmBone) ? FindTrunkSurface(Near, Out, OnBone, On, Way) : FindSurface(*Struck->Engine, Near, Out, On, Way);
				const FSandboxSensedBody* OnBody = bFound ? SenseBody(OnBone) : nullptr;
				if (OnBody && OnBody->IsValidBodyInstance())
				{
					const FTransform OnNow = OnBody->GetUnrealWorldTransform();
					StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false, /*bHeadCover*/ bHeadPalms);
					bCoverPalm[Side] = true;
					++Laid;
				}
			}
			bCoverPalmsWanted = false;
			bCoverPalmsOn = Laid > 0;
			if (bCoverPalmsOn)
			{
				++BehaviourView.CoverPalmHolds;
				BehaviourView.CoverPalmHands = Laid;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: lays %d palm(s) on the struck %s over its cover at %.3f s"), Laid, *CoverPalmBone.ToString(), ElapsedS);
			}
		}
	}
	if (!bCoverPalmsOn)
	{
		return;
	}
	bool bKeep = bCovering && bFree;
	if (bKeep && bHeadPalms && ElapsedS >= ProtectUntilS - Life.PalmTurnOutS - Life.PalmReleaseS)
	{
		// The palms of a covered head are let go before the cover is, so that the arms are back in the cover's pose (the hands at the
		// head) as it fades: let go with it, an upper arm raised over the head went toward one by the side and its target turned over
		// by 170 to 179 degrees in a frame.
		bKeep = false;
	}
	if (bKeep && bHeadPalms && bCoverPalm[0] && bCoverPalm[1])
	{
		// Measuring only: the elbows' distance while both palms hold the back of the head (decision 139: as close as they go).
		const FSandboxSensedBody* LeftFore = SenseBody(Forearms[0]);
		const FSandboxSensedBody* RightFore = SenseBody(Forearms[1]);
		if (LeftFore && RightFore && LeftFore->IsValidBodyInstance() && RightFore->IsValidBodyInstance())
		{
			const double GapCm = FVector::Dist(LeftFore->GetUnrealWorldTransform().GetLocation(), RightFore->GetUnrealWorldTransform().GetLocation());
			const double Before = BehaviourView.CoverHeadBothS;
			BehaviourView.CoverHeadBothS += DeltaTime;
			BehaviourView.CoverHeadElbowGapMeanCm = Before > 0.0 ? (BehaviourView.CoverHeadElbowGapMeanCm * Before + GapCm * DeltaTime) / BehaviourView.CoverHeadBothS : GapCm;
			BehaviourView.CoverHeadElbowGapMinCm = BehaviourView.CoverHeadElbowGapMinCm < 0.0 ? GapCm : FMath::Min(BehaviourView.CoverHeadElbowGapMinCm, GapCm);
		}
	}
	for (int32 Side = 0; Side < 2 && bKeep; ++Side)
	{
		if (bCoverPalm[Side])
		{
			bKeep = !IsArmHeld(Side) && UpdatePalm(Side, DeltaTime);
		}
	}
	if (bKeep)
	{
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bCoverPalm[Side])
		{
			ReleasePalm(Side);
			bCoverPalm[Side] = false;
		}
	}
	bCoverPalmsOn = false;
}

void USandboxBodyController::UpdateKnockdownFace(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateKnockdownFace);
	// L3, item 7 (C44): a body felled by a blow to its head lays both palms on its face once it lies, each on its own half of the
	// face, and keeps them there for knockdown_face_s; the get-up waits for it (CanBeginGetUp). Let go when the time is up, when the
	// body is no longer lying, when a cover or an offered hand takes the arms, or when a hand from outside takes one.
	const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	const bool bLies = States.Now == ESandboxBodyState::Lying;
	// (A command heard, get_up or give_hand, ends the hold at once: the get-up would else wait for the hold with nothing told to
	// whoever commanded; the second reading of 29 November.)
	const bool bFree = !bProtectPose && ElapsedS >= ProtectUntilS && !Offer.bActive && !bGetUpCommanded && !StruggleRun.bAttempting && !IsPosedFromOutside() &&
		Head && Head->IsValidBodyInstance();
	if (!bHeadWaysSet && Head)
	{
		// The head's own ways from the reference pose, where the mesh faces +y, its left is +x and its top +z.
		bHeadWaysSet = true;
		const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Bone = Skeleton.FindBoneIndex(Tuning.Rig.Head);
		if (Bone != INDEX_NONE)
		{
			const FQuat Ref = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Bone).GetRotation();
			HeadFaceLocal = Ref.UnrotateVector(FVector::YAxisVector);
			HeadLeftLocal = Ref.UnrotateVector(FVector::XAxisVector);
			HeadTopLocal = Ref.UnrotateVector(FVector::ZAxisVector);
		}
	}
	if (bKnockFacePending)
	{
		if (Life.KnockdownFace <= 0.5 || ElapsedS - KnockFaceS > Life.KnockdownFaceWaitS || States.Now == ESandboxBodyState::GetUp || IsUpright())
		{
			bKnockFacePending = false;
		}
		// (After the later of the two, the body lying and the blow: a head that strikes while the body already lies waits too.)
		else if (bLies && bFree && ElapsedS - FMath::Max(States.EnteredS, KnockFaceS) >= Life.KnockdownFaceAfterS && !HeadFaceLocal.IsNearlyZero() &&
			(IsHandFree(0) || IsArmHeld(0) || ArmCarries(0)) && (IsHandFree(1) || IsArmHeld(1) || ArmCarries(1)))
		{
			const FTransform HeadNow = Head->GetUnrealWorldTransform();
			const FVector Face = HeadNow.GetRotation().RotateVector(HeadFaceLocal);
			const FVector Left = HeadNow.GetRotation().RotateVector(HeadLeftLocal);
			const FVector Top = HeadNow.GetRotation().RotateVector(HeadTopLocal);
			// FR-62 (decision 141, behaviour.fall_hurt_side): after a fall the place is the side of the head that can be reached: not one
			// that faces the floor, nor the one the world struck it from (a face against a wall). The face, if it is free, with both palms
			// as after a knockdown; else the free side or the back of the head with the one hand whose shoulder is nearer, held as the
			// other palms are. (The face alone, against a wall or face down the hands could not come to it: 33 to 47 cm away.)
			int32 FallSide = -1;
			if (bKnockByFall && Life.FallHurtSide > 0.5)
			{
				bFallHurtSpent = true;
				const FVector Struck = HeadNow.GetRotation().RotateVector(KnockPushLocal);
				const FVector Ways[4] = { Face, -Face, Left, -Left };
				const auto Free = [&Struck](const FVector& Way) { return Way.Z > -0.5 && (Struck.IsNearlyZero() || FVector::DotProduct(Way, -Struck) < 0.5); };
				if (!Free(Face))
				{
					double Best = TNumericLimits<double>::Max();
					FVector BestOn = FVector::ZeroVector;
					FVector BestOut = FVector::ZeroVector;
					int32 BestWay = -1;
					for (int32 Way = 1; Way < 4; ++Way)
					{
						FVector On;
						FVector Out;
						if (!Free(Ways[Way]) || !FindSurface(*Head->Engine, Head->GetCOMPosition(), Ways[Way], On, Out))
						{
							continue;
						}
						for (int32 Side = 0; Side < 2; ++Side)
						{
							const FSandboxSensedBody* Shoulder = SenseBody(Side == 0 ? FName(TEXT("upperarm_l")) : FName(TEXT("upperarm_r")));
							if (!Shoulder || !Shoulder->IsValidBodyInstance() || !IsHandFree(Side) || IsArmHeld(Side) || ArmCarries(Side))
							{
								continue;
							}
							const double Far = FVector::Dist(Shoulder->GetUnrealWorldTransform().GetLocation(), On);
							if (Far < Best)
							{
								Best = Far;
								FallSide = Side;
								BestOn = On;
								BestOut = Out;
								BestWay = Way;
							}
						}
					}
					if (FallSide < 0)
					{
						UE_LOG(LogSandbox, Display, TEXT("Body controller: no side of its head can be reached by a free hand at %.3f s: it holds nothing"), ElapsedS);
					}
					if (FallSide >= 0)
					{
						bKnockPalm[0] = FallSide == 0;
						bKnockPalm[1] = FallSide == 1;
						StartPalm(FallSide, Tuning.Rig.Head, HeadNow.InverseTransformPositionNoScale(BestOn), HeadNow.InverseTransformVectorNoScale(BestOut), /*bBehind*/ BestWay == 1);
					}
					else
					{
						// No side can be reached: nothing is held, and the get-up waits no longer.
						bKnockFacePending = false;
					}
				}
			}
			if (FallSide >= 0)
			{
				bKnockFacePending = false;
				bKnockFaceOn = true;
				KnockFaceUntilS = ElapsedS + Life.KnockdownFaceS;
				++BehaviourView.KnockdownFaceHolds;
				++BehaviourView.FallHurtSideHolds;
				KnockFaceBeganS = ElapsedS;
				KnockNearestCm = TNumericLimits<double>::Max();
				KnockNearerS = ElapsedS;
				BehaviourView.KnockdownFaceFromS = ElapsedS;
				BehaviourView.KnockdownFaceToS = ElapsedS;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: holds the side of its head it can reach with its %s palm at %.3f s (its head met the world at %.3f s)"),
					FallSide == 0 ? TEXT("left") : TEXT("right"), ElapsedS, KnockFaceS);
			}
			// Not a face that lies to the floor: the hands cannot come between.
			else if (bKnockFacePending && Face.Z > -0.5)
			{
				// A hand of an arm the body lies on, or that a hand from outside holds, is not taken (the second reading: lying
				// on its side the body was asked for the arm under it, 11 cm short for 2.5 s at twice its strength); one palm
				// is a hold too.
				int32 Laid = 0;
				for (int32 Side = 0; Side < 2; ++Side)
				{
					const FVector OwnSide = Side == 0 ? Left : -Left;
					FVector On;
					FVector Way;
					bKnockPalm[Side] = IsHandFree(Side) && !IsArmHeld(Side) && !ArmCarries(Side) &&
						FindSurface(*Head->Engine, Head->GetCOMPosition() + Face * 4.0 - Top * 3.0 + OwnSide * Life.KnockdownFaceSpreadCm, Face + OwnSide * 0.4, On, Way);
					if (bKnockPalm[Side])
					{
						StartPalm(Side, Tuning.Rig.Head, HeadNow.InverseTransformPositionNoScale(On), HeadNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
						++Laid;
					}
				}
				if (Laid > 0)
				{
					bKnockFacePending = false;
					bKnockFaceOn = true;
					KnockFaceUntilS = ElapsedS + Life.KnockdownFaceS;
					++BehaviourView.KnockdownFaceHolds;
					KnockFaceBeganS = ElapsedS;
					KnockNearestCm = TNumericLimits<double>::Max();
					KnockNearerS = ElapsedS;
					BehaviourView.KnockdownFaceFromS = ElapsedS;
					BehaviourView.KnockdownFaceToS = ElapsedS;
					UE_LOG(LogSandbox, Display, TEXT("Body controller: holds its face with both palms on the floor at %.3f s (knocked down at %.3f s)"), ElapsedS, KnockFaceS);
				}
			}
		}
	}
	if (!bKnockFaceOn)
	{
		return;
	}
	bool bKeep = bLies && bFree && ElapsedS < KnockFaceUntilS && Life.KnockdownFace > 0.5;
	double NearestCm = TNumericLimits<double>::Max();
	for (int32 Side = 0; Side < 2 && bKeep; ++Side)
	{
		if (bKnockPalm[Side])
		{
			bKeep = !IsArmHeld(Side) && UpdatePalm(Side, DeltaTime);
			NearestCm = PalmRun[Side].GapCm >= 0.0 ? FMath::Min(NearestCm, PalmRun[Side].GapCm) : NearestCm;
		}
	}
	// A hold whose palms cannot come to the face is given up (the body lies against a wall or over furniture), and the get-up
	// waits no longer: no palm has ever been near in this hold, and none has come nearer for a while or the time to arrive is
	// over. (By the nearest any palm has come, not by this tick's gap: a palm that arrived and was nudged off for a tick is no
	// reason; the fourth reading.)
	if (NearestCm < KnockNearestCm)
	{
		KnockNearestCm = NearestCm;
		KnockNearerS = ElapsedS;
	}
	if (bKeep && KnockNearestCm > Life.KnockdownFaceGiveUpCm &&
		((Life.KnockdownFaceGiveUpS > 0.0 && ElapsedS - KnockNearerS >= Life.KnockdownFaceGiveUpS) ||
		 (Life.KnockdownFaceReachS > 0.0 && ElapsedS - KnockFaceBeganS >= Life.KnockdownFaceReachS)))
	{
		bKeep = false;
		++BehaviourView.KnockdownFaceGivenUp;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: gives up holding its face at %.3f s: no palm came within %.0f cm of it (the nearest %.1f cm)"),
			ElapsedS, Life.KnockdownFaceGiveUpCm, KnockNearestCm < TNumericLimits<double>::Max() ? KnockNearestCm : -1.0);
	}
	if (bKeep)
	{
		BehaviourView.KnockdownFaceToS = ElapsedS;
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bKnockPalm[Side])
		{
			ReleasePalm(Side);
			bKnockPalm[Side] = false;
		}
	}
	bKnockFaceOn = false;
}

void USandboxBodyController::ReleasePalm(int32 Side)
{
	// The hold is over for its user from here; the hand's turn is taken out first, then the arm is let go (UpdatePalmLetting).
	FPalmHold& Hold = PalmRun[Side];
	if (Hold.bPlaced && !Hold.bLetting)
	{
		Hold.bOn = false;
		Hold.bLetting = true;
		return;
	}
	if (!Hold.bLetting)
	{
		Hold = FPalmHold();
	}
}

void USandboxBodyController::UpdatePalmLetting(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePalmLetting);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FPalmHold& Hold = PalmRun[Side];
		if (!Hold.bLetting)
		{
			continue;
		}
		Hold.AimShare = Tuning.Behaviour.PalmTurnOutS > 0.0 ? FMath::Max(Hold.AimShare - DeltaTime / Tuning.Behaviour.PalmTurnOutS, 0.0) : 0.0;
		if (Hold.AimShare > 0.0 && UpdatePalm(Side, DeltaTime))
		{
			continue;
		}
		// Nothing of the turn is left on the limb as it is let go (a limb let go keeps its aim: USandboxAnimInstance::SetLimbTarget).
		USandboxAnimInstance* Animation = AnimInstance();
		static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
		const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
		if (End != INDEX_NONE)
		{
			Animation->SetLimbEndAim(End, Hold.AlongWorld, Hold.PalmWorld, HandAlongLocal[Side], PalmLocal[Side], PalmWristLimits[Side], 0.0);
		}
		// behaviour.palm_lower_lying: a body that lies takes a hand from above its chest down onto its trunk first, and lets it go from
		// there (let go from the face, the arm went to its pose by its joints' angles: the hand rose into the air on the way).
		const FSandboxSensedBody* LowPelvis = SenseBody(Tuning.Rig.Pelvis);
		const FSandboxSensedBody* LowChest = SenseBody(Tuning.Rig.Chest);
		// Only on its back (as life.supine_arms reads it: the trunk's front 17 degrees or more over level; on its front the trunk's front
		// is the floor) and with the arm the body's own: no cover under way or asked for (the cover's pose takes the arms: the two together
		// turned the arm 99.6 degrees in a tick), no hand from outside on it, no offered hand, command, struggle or pose from outside (each
		// of which lets the hold go for an arm it wants now: the review of 8 December). Any of them during the way down lets go at once.
		constexpr double LowerFrontZ = 0.3;
		const bool bLowerable = Tuning.Behaviour.PalmLowerLying > 0.5 && Tuning.Behaviour.PalmLowerS > 0.0 && States.Now == ESandboxBodyState::Lying &&
			End != INDEX_NONE && LowPelvis && LowChest && LowPelvis->IsValidBodyInstance() && LowChest->IsValidBodyInstance() &&
			TrunkForward().Z >= LowerFrontZ && ElapsedS >= ProtectUntilS && !bProtectPose && !IsArmHeld(Side) && !Offer.bActive &&
			!bGetUpCommanded && !StruggleRun.bAttempting && !IsPosedFromOutside();
		if (bLowerable)
		{
			const FVector PelvisCm = LowPelvis->GetCOMPosition();
			const FVector ChestCm = LowChest->GetCOMPosition();
			const FTransform ChestFrame = LowChest->GetUnrealWorldTransform();
			const FVector Along = (ChestCm - PelvisCm).GetSafeNormal();
			if (Hold.LowerS < 0.0 && FVector::DotProduct(Hold.WristCm - ChestCm, Along) > 0.0)
			{
				// Where the way down begins is kept in the chest's frame: left at a point of the world, a body that slid under it dragged the
				// start of the way behind it (the review of 8 December).
				Hold.LowerS = 0.0;
				Hold.LowerFromCm = ChestFrame.InverseTransformPositionNoScale(Hold.WristCm);
			}
			if (Hold.LowerS >= 0.0)
			{
				Hold.LowerS += DeltaTime;
				const FVector Front = TrunkForward();
				FVector Out = FVector::CrossProduct(Along, Front).GetSafeNormal();
				// To the hand's own side of the trunk (the cross product's sign is the body's, not the side's: taken from the hand's shoulder).
				static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
				if (const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]))
				{
					if (FVector::DotProduct(Shoulder->GetCOMPosition() - ChestCm, Out) < 0.0)
					{
						Out = -Out;
					}
				}
				const FVector Onto = (PelvisCm + ChestCm) * 0.5 + Front * Tuning.Behaviour.PalmLowerOutCm + Out * Tuning.Behaviour.PalmLowerSideCm;
				const double Share = FMath::Clamp(Hold.LowerS / Tuning.Behaviour.PalmLowerS, 0.0, 1.0);
				Hold.WristCm = FMath::Lerp(ChestFrame.TransformPositionNoScale(Hold.LowerFromCm), Onto, FMath::SmoothStep(0.0, 1.0, Share));
				// The point moved, the weight's blend left as the palm had it (a palm let go before its blend was whole is not raised to its
				// whole weight in a tick).
				Animation->MoveLimbTarget(End, Hold.WristCm, nullptr, nullptr, 0.0, 0.0);
				if (Share < 1.0)
				{
					continue;
				}
			}
		}
		// Let go slowly from the last target, carried with the chest (ReleaseHoldHand); the arm's strength goes with its weight
		// (bPalmAimCarried: a palm's arm being let go, until CarryHoldReleases sees its weight gone).
		ReleaseHoldHand(Side, Hold.WristCm, Tuning.Behaviour.PalmReleaseS);
		bPalmAimCarried[Side] = bHoldReleasing[Side];
		bPalmFramed[Side] = false;
		Hold = FPalmHold();
	}
}


void USandboxBodyController::UpdateFaceHold(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateFaceHold);
	// R5, C37 (behaviour.face_hold): the hand of the side a moderate blow to the face came from goes to that side of the face for
	// face_hold_s, following the head, and lets go from where it last was (never at once). Only an upright body that is not posed from
	// outside, and not on an arm the guard has.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
	const FSandboxSensedBody* Head = SenseBody(Tuning.Rig.Head);
	// A guard on the other arm leaves this one be; a guard never takes this one (UpdateAnticipation), and the start takes no arm that
	// is still placed by anything.
	// (L3: nor while a hand from outside holds the arm that holds, the palm's hold only.)
	const bool bCan = Life.FaceHold > 0.5 && IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside() && Head &&
		Head->IsValidBodyInstance() && (FaceHoldSide < 0 || GuardSide != FaceHoldSide) &&
		(FaceHoldSide < 0 || !PalmRun[FaceHoldSide].bOn || !IsArmHeld(FaceHoldSide));
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	if (FaceHoldDueS >= 0.0 && ElapsedS >= FaceHoldDueS - KINDA_SMALL_NUMBER)
	{
		FaceHoldDueS = -1.0;
		if (bCan && FaceHoldSide < 0 && !bBellyHoldOn && !FaceHoldFrom.IsNearlyZero())
		{
			// The struck side of the face, and the hand whose shoulder is nearer to it; not an arm whose placement (a guard let go, a
			// catch) is still fading, which a new point would make jump.
			const FVector Point = Head->GetCOMPosition() + FaceHoldFrom * Life.FaceHoldReachCm;
			// The nearer hand only (no reach across the face); with the nearer arm busy there is no hold.
			double Nearest = TNumericLimits<double>::Max();
			int32 Chosen = -1;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]);
				const double Far = Shoulder ? FVector::DistSquared(Shoulder->GetCOMPosition(), Point) : TNumericLimits<double>::Max();
				if (Far < Nearest)
				{
					Nearest = Far;
					Chosen = Side;
				}
			}
			// L3 (behaviour.palm_hold): the hand taken at the hit, by the side the blow came from; with it busy there is no hold.
			const bool bByPalm = Life.PalmHold > 0.5;
			if (bByPalm)
			{
				Chosen = FaceHoldPalmSide;
			}
			// Not a hand placed by anything, now or asked for in this tick (a guard placed earlier in the tick has its goal but no weight
			// yet), nor one being let go.
			if (!Animation || Chosen < 0 || Skeleton.FindBoneIndex(Hands[Chosen]) == INDEX_NONE || !IsHandFree(Chosen))
			{
				Chosen = -1;
			}
			if (Chosen >= 0 && bByPalm && IsArmHeld(Chosen))
			{
				Chosen = -1;
			}
			if (Chosen >= 0)
			{
				FaceHoldSide = Chosen;
				FaceHoldUntilS = ElapsedS + (bByPalm ? Life.PalmHoldS : Life.FaceHoldS) * VaryHoldNow;
				bFaceHoldPlaced = false;
				++BehaviourView.FaceHolds;
				BehaviourView.FaceHoldHand = Chosen;
				if (bByPalm)
				{
					StartPalm(Chosen, Tuning.Rig.Head, FaceHoldPointLocal, FaceHoldOutLocal, bFaceHoldBehind);
				}
				UE_LOG(LogSandbox, Display, TEXT("Body controller: holds its face with its %s hand after a hit of %.1f N*s at %.3f s"), FaceHoldSide == 0 ? TEXT("left") : TEXT("right"), FaceHoldNs, ElapsedS);
			}
		}
	}
	if (FaceHoldSide < 0)
	{
		return;
	}
	const int32 End = Skeleton.FindBoneIndex(Hands[FaceHoldSide]);
	if (!bCan || ElapsedS >= FaceHoldUntilS || !Animation || End == INDEX_NONE)
	{
		if (PalmRun[FaceHoldSide].bOn)
		{
			ReleasePalm(FaceHoldSide);
		}
		else if (bFaceHoldPlaced && Animation && End != INDEX_NONE)
		{
			ReleaseHoldHand(FaceHoldSide, FaceHoldPointCm, Life.FaceHoldBlendS);
		}
		FaceHoldSide = -1;
		bFaceHoldPlaced = false;
		return;
	}
	if (PalmRun[FaceHoldSide].bOn)
	{
		// L3: the palm on the struck place of the head, kept on the head as it moves.
		if (!UpdatePalm(FaceHoldSide, DeltaTime))
		{
			ReleasePalm(FaceHoldSide);
			FaceHoldSide = -1;
			bFaceHoldPlaced = false;
			return;
		}
		bFaceHoldPlaced = true;
		FaceHoldPointCm = PalmRun[FaceHoldSide].WristCm;
		// (The hold's older measure, which the suite bounds: the palm's gap takes the place of the hand's distance to its point.)
		if (PalmRun[FaceHoldSide].GapCm >= 0.0)
		{
			BehaviourView.FaceHoldGapMinCm = BehaviourView.FaceHoldGapMinCm < 0.0 ? PalmRun[FaceHoldSide].GapCm : FMath::Min(BehaviourView.FaceHoldGapMinCm, PalmRun[FaceHoldSide].GapCm);
		}
		return;
	}
	// The struck side as the blow came from, level in the world; the point follows the head's middle.
	const FVector Point = Head->GetCOMPosition() + FaceHoldFrom * Life.FaceHoldReachCm;
	if (!bFaceHoldPlaced)
	{
		// The elbow bent about its own anatomical axis, as R3's catch and the offered hand (see where the hold begins for what was measured).
		PlaceArm(Hands[FaceHoldSide], Point, 1.0, Life.FaceHoldBlendS, /*bElbowDown*/ true, /*bAnatomicHinge*/ true);
		bFaceHoldPlaced = true;
	}
	else
	{
		Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
	}
	FaceHoldPointCm = Point;
	// Measuring only: how close the hand has come to its point.
	if (const FSandboxSensedBody* HandBody = SenseBody(Hands[FaceHoldSide]))
	{
		const double GapCm = FVector::Dist(HandBody->GetCOMPosition(), Point);
		BehaviourView.FaceHoldGapMinCm = BehaviourView.FaceHoldGapMinCm < 0.0 ? GapCm : FMath::Min(BehaviourView.FaceHoldGapMinCm, GapCm);
	}
}

void USandboxBodyController::UpdateHurtLeg(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHurtLeg);
	// Audit 10 (life.hurt_leg): the hand of a kicked thigh's side is laid on the struck place, as a person holds what hurts. The
	// thigh only, and only within the arm's reach: the shin and the knee are a bend of the whole trunk away.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Tuning.Life;
	const bool bHurt = Life.HurtLeg > 0.5 && HurtLegSide >= 0 && ElapsedS - HurtLegAtS < Life.HurtLegS;
	const FSandboxSensedBody* Struck = bHurt && !HurtLegBone.IsNone() ? SenseBody(HurtLegBone) : nullptr;
	const bool bCan = bHurt && Life.HurtLegPalmS > 0.0 && Tuning.Behaviour.PalmHold > 0.5 && IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside() &&
		Struck && Struck->IsValidBodyInstance();
	// Decision 371 (life.hurt_leg_bend): the trunk bends to the thigh while the hand lies on it. (The wrist of an arm that hangs
	// is at the hip joint's height: an upright body reaches no thigh, and the hand hung beside it with its palm turned back.)
	if (DeltaTime > 0.0)
	{
		const bool bBend = bCan && Life.HurtLegBend > 0.0 && HurtLegPalmSide >= 0;
		HurtLegBendSide = bBend ? HurtLegPalmSide : HurtLegBendSide;
		HurtLegBendShare = bBend ? (Life.HurtLegBendInS > 0.0 ? FMath::Min(HurtLegBendShare + DeltaTime / Life.HurtLegBendInS, 1.0) : 1.0)
			: (Life.HurtLegBendOutS > 0.0 ? FMath::Max(HurtLegBendShare - DeltaTime / Life.HurtLegBendOutS, 0.0) : 0.0);
	}
	// The place of the hand: on the thigh's surface, from the bruise up toward the hip until it is within the arm
	// (hurt_leg_reach_share of its length to the wrist, the palm's middle beyond it; the whole arm with the share at 0): a person
	// holds a thigh above the bruise sooner than bend down to it. How far up (a share of the way, HurtLegUpMost at most), the
	// place, its way out of the surface and how far it is from the shoulder; with AtUp from 0 on, the place at that share.
	const auto FindPlace = [this, &Life](const FSandboxSensedBody& Thigh, const FVector& ShoulderCm, int32 Side, double AtUp, double& OutUp, FVector& OutOn, FVector& OutWay, double& OutFarCm)
	{
		constexpr int32 Tries = 7;
		const FTransform ThighNow = Thigh.GetUnrealWorldTransform();
		const FVector BruiseCm = ThighNow.TransformPositionNoScale(HurtLegLocal);
		FVector Out = ThighNow.TransformVectorNoScale(HurtLegOutLocal).GetSafeNormal();
		// Along the thigh's own line, from the hip to the knee, and out of it square to that line. (Out the way the blow came,
		// a kick from below, the place lay 7 cm lower and moved along the thigh as the thigh leaned.)
		static const FName Shins[2] = { FName(TEXT("calf_l")), FName(TEXT("calf_r")) };
		const FSandboxSensedBody* Shin = SenseBody(Shins[HurtLegSide == 1 ? 1 : 0]);
		const FVector Line = Shin && Shin->IsValidBodyInstance() ? (Shin->GetUnrealWorldTransform().GetLocation() - ThighNow.GetLocation()).GetSafeNormal() : FVector::ZeroVector;
		const double BruiseAlongCm = (BruiseCm - ThighNow.GetLocation()) | Line;
		// (With the share at 0, as it was before decision 371: toward the hip joint, out the way the blow came, and the place
		// inside the thigh held to the reach.)
		const bool bAsBefore = Life.HurtLegReachShare <= 0.0 || Line.IsNearlyZero();
		Out = bAsBefore ? Out : (Out - Line * (Out | Line)).GetSafeNormal();
		if (Life.HurtLegTurn > 0.0 && !Out.IsNearlyZero() && !bAsBefore)
		{
			// Round the thigh from the bruise's side toward the body's own side, where the arm hangs (hurt_leg_turn): the forearm
			// of a hand on the thigh's front has to cross before the belly, and the belly of a trunk that bends is in its way (the
			// lower arm lay against spine_02 and the hand stayed 11 cm to the side of its place).
			FVector Under = FVector::CrossProduct(FVector::UpVector, TrunkForward()).GetSafeNormal() * (Side == 0 ? -1.0 : 1.0);
			Under = Under - Line * (Under | Line);
			Under = (Under - Out * (Under | Out)).GetSafeNormal();
			Out = (Out * (1.0 - Life.HurtLegTurn) + Under * Life.HurtLegTurn).GetSafeNormal();
		}
		const double ReachCm = ArmLengthCm[Side] * (Life.HurtLegReachShare > 0.0 ? Life.HurtLegReachShare : 1.0) + HurtLegPalmMiddleCm;
		bool bFound = false;
		for (int32 Try = 0; Try <= (AtUp >= 0.0 ? 0 : Tries); ++Try)
		{
			const double Up = AtUp >= 0.0 ? AtUp : HurtLegUpMost * static_cast<double>(Try) / static_cast<double>(Tries);
			FVector On = BruiseCm;
			FVector Way = Out;
			const FVector Inside = bAsBefore ? FMath::Lerp(BruiseCm, ThighNow.GetLocation(), Up) : ThighNow.GetLocation() + Line * (BruiseAlongCm * (1.0 - Up));
			if (Out.IsNearlyZero() || !FindSurface(*Thigh.Engine, Inside, Out, On, Way))
			{
				if (bAsBefore)
				{
					break;
				}
				continue;
			}
			bFound = true;
			OutUp = Up;
			OutOn = On;
			OutWay = Way;
			OutFarCm = FVector::Dist(ShoulderCm, bAsBefore ? Inside : On);
			if (OutFarCm <= ReachCm)
			{
				break;
			}
		}
		return bFound;
	};
	if (HurtLegPalmSide >= 0)
	{
		// The hand is out: it stays for hurt_leg_palm_s, while the body is on its feet and the palm can be laid.
		const int32 Hand = HurtLegPalmSide;
		const FSandboxSensedBody* HandShoulder = SenseBody(Shoulders[Hand]);
		if (bCan && Life.HurtLegReachShare > 0.0 && PalmRun[Hand].bOn && HandShoulder && HandShoulder->IsValidBodyInstance())
		{
			// The place follows the body: down the thigh as the trunk bends to it, up as the body straightens.
			// Fixed: the place goes the whole of its way along the thigh in half a second.
			constexpr double AlongPerS = HurtLegUpMost / 0.5;
			const FTransform StruckNow = Struck->GetUnrealWorldTransform();
			double Up = HurtLegUp;
			double FarCm = 0.0;
			FVector On;
			FVector Way;
			if (FindPlace(*Struck, HandShoulder->GetUnrealWorldTransform().GetLocation(), Hand, -1.0, Up, On, Way, FarCm))
			{
				HurtLegUp = FMath::FInterpConstantTo(HurtLegUp, Up, DeltaTime, AlongPerS);
				double Unused = 0.0;
				if (FindPlace(*Struck, HandShoulder->GetUnrealWorldTransform().GetLocation(), Hand, HurtLegUp, Unused, On, Way, FarCm))
				{
					PalmRun[Hand].PointLocal = StruckNow.InverseTransformPositionNoScale(On);
					PalmRun[Hand].OutLocal = StruckNow.InverseTransformVectorNoScale(Way);
				}
				// (Out of a straight arm's reach with the trunk as far down as it goes: counted, and the hand is taken off.)
				const bool bFar = FarCm > ArmLengthCm[Hand] + HurtLegPalmMiddleCm && (Life.HurtLegBend <= 0.0 || HurtLegBendShare >= 1.0);
				HurtLegFarS = bFar ? HurtLegFarS + DeltaTime : 0.0;
			}
		}
		if (bCan && ElapsedS >= DoubledUntilS && ElapsedS < HurtLegPalmUntilS && !IsArmHeld(Hand) && PalmRun[Hand].bOn && HurtLegFarS < HurtLegFarMostS && UpdatePalm(Hand, DeltaTime))
		{
			BehaviourView.HurtLegPalmS += DeltaTime;
			return;
		}
		ReleasePalm(Hand);
		HurtLegPalmSide = -1;
		return;
	}
	const int32 Side = HurtLegSide;
	// (Nor on a body that is doubled over, as the chest's hand: the hand that is out gives way to the doubling above, and one begun
	// in it was taken off a tick later with its one try spent; the third reading of the night's diff.)
	if (!bCan || bHurtLegPalmTried || HurtLegBone != ThighBoneName[Side] || ElapsedS - HurtLegAtS < Life.HurtLegPalmDelayS || FaceHoldSide >= 0 || bBellyHoldOn ||
		HoldHandSide >= 0 || HurtTrunkPalmSide >= 0 || Swing.bActive || ElapsedS < DoubledUntilS)
	{
		return;
	}
	// (With the bend: a body that stands. One that still catches its balance has its trunk for that.)
	if (Life.HurtLegBend > 0.0 && States.Now != ESandboxBodyState::Standing)
	{
		return;
	}
	// The hand of that side, once it is free (a guard's or a catch's arm is let go first); one try a hit.
	const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]);
	if (!Shoulder || !Shoulder->IsValidBodyInstance() || IsArmHeld(Side) || !IsHandFree(Side) || GuardSide == Side || PalmRun[Side].bOn || PalmRun[Side].bLetting)
	{
		return;
	}
	bHurtLegPalmTried = true;
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	if (ArmLengthCm[Side] <= 0.0)
	{
		ArmLengthCm[Side] = ReferenceArmCm(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton(), Hands[Side]);
	}
	HurtLegUp = 0.0;
	HurtLegFarS = 0.0;
	double FarCm = 0.0;
	FVector On;
	FVector Way;
	// (Without the bend the place has to be within a straight arm now; with it the trunk comes down to the place.)
	if (!FindPlace(*Struck, Shoulder->GetUnrealWorldTransform().GetLocation(), Side, -1.0, HurtLegUp, On, Way, FarCm) ||
		(Life.HurtLegBend <= 0.0 && FarCm > ArmLengthCm[Side] + HurtLegPalmMiddleCm))
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no hand to the hurt %s at %.3f s (%.0f cm from the shoulder, an arm of %.0f cm)"), *HurtLegBone.ToString(),
			ElapsedS, FarCm, ArmLengthCm[Side]);
		return;
	}
	StartPalm(Side, HurtLegBone, StruckNow.InverseTransformPositionNoScale(On), StruckNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	PalmRun[Side].TiltDeg = Life.HurtLegTiltDeg;
	UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s hand on the hurt %s at %.3f s (%.0f cm from the shoulder)"), Side == 0 ? TEXT("left") : TEXT("right"),
		*HurtLegBone.ToString(), ElapsedS, FarCm);
	if (!UpdatePalm(Side, DeltaTime))
	{
		ReleasePalm(Side);
		return;
	}
	HurtLegPalmSide = Side;
	HurtLegPalmUntilS = ElapsedS + Life.HurtLegPalmS;
	++BehaviourView.HurtLegPalms;
}

void USandboxBodyController::UpdateHurtTrunk(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHurtTrunk);
	// Audit 10 (life.hurt_trunk): once it stands again, a body struck on the chest or a shoulder from the front lays a hand on the
	// place, as a person holds what hurts; by the palm's machinery (L3), as the hurt thigh's hand.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Tuning.Life;
	const FSandboxSensedBody* Struck = HurtTrunkBone.IsNone() ? nullptr : SenseBody(HurtTrunkBone);
	// Decision 517 (life.hurt_trunk_lying): a lying body's struck place is held while it lies, no cover, struggle or held face has the
	// arms, and no cover has begun since (the cover takes the place: its own palms lie on it).
	const bool bLying = bHurtTrunkLying;
	const ESandboxBodyState HoldState = bLying ? ESandboxBodyState::Lying : ESandboxBodyState::Standing;
	const bool bLyingFree = !bLying || ((Tuning.Behaviour.Protect <= 0.5 || ElapsedS >= ProtectUntilS) && ProtectShare <= 0.0 && !bCoverPalmsOn &&
		!bKnockFaceOn && !StruggleRun.bAttempting && !Offer.bActive && !bGetUpCommanded);
	const bool bCan = (bLying ? Life.HurtTrunkLying > 0.5 && States.Now == ESandboxBodyState::Lying : Life.HurtTrunk > 0.5 && IsUpright() && States.Now != ESandboxBodyState::GetUp) &&
		Tuning.Behaviour.PalmHold > 0.5 && !IsPosedFromOutside() && bLyingFree && Struck && Struck->IsValidBodyInstance();
	if (HurtTrunkPalmSide >= 0)
	{
		// The hand is out: it stays for hurt_trunk_s, while the body is on its feet, no balance asks for the arm and the palm can be laid.
		const int32 Hand = HurtTrunkPalmSide;
		// (Standing only: a new hit's flinch takes it off, so that the hands are free for a struck face or belly; the second reading.)
		if (bCan && States.Now == HoldState && ElapsedS >= DoubledUntilS && ElapsedS < HurtTrunkPalmUntilS && !IsArmHeld(Hand) && PalmRun[Hand].bOn &&
			UpdatePalm(Hand, DeltaTime))
		{
			BehaviourView.HurtTrunkPalmS += DeltaTime;
			return;
		}
		ReleasePalm(Hand);
		HurtTrunkPalmSide = -1;
		return;
	}
	// One try a hit, within hurt_trunk_within_s of it (a hand that comes to a blow long past is no answer to it), on a body that
	// stands: one that catches its balance has its arms for that.
	if (bHurtTrunkTried)
	{
		return;
	}
	// (Decision 517: a lying body that a hand has hold of gives the try up: the hand that came to take hold is no blow to nurse, and
	// a hold has the body's answer of its own.)
	if (!bCan || ElapsedS - HurtTrunkAtS > Life.HurtTrunkWithinS || (bLying && !Sense.Holds.IsEmpty()))
	{
		bHurtTrunkTried = true;
		return;
	}
	if (States.Now != HoldState || ElapsedS - HurtTrunkAtS < Life.HurtTrunkDelayS || FaceHoldSide >= 0 || bBellyHoldOn || HoldHandSide >= 0 ||
		HurtLegPalmSide >= 0 || Swing.bActive || !Sense.Holds.IsEmpty() || ElapsedS < DoubledUntilS)
	{
		return;
	}
	bHurtTrunkTried = true;
	// Which hand: across from a struck shoulder; for the chest the hand across from the side struck, and for its middle either,
	// by the run's chance.
	const int32 StruckSide = BoneTable.SideOf(HurtTrunkBone);
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	FVector PointCm = StruckNow.TransformPositionNoScale(HurtTrunkLocal);
	const FVector Out = StruckNow.TransformVectorNoScale(HurtTrunkOutLocal).GetSafeNormal();
	const FSandboxSensedBody* Left = SenseBody(Shoulders[0]);
	const FSandboxSensedBody* Right = SenseBody(Shoulders[1]);
	if (!Left || !Right || !Left->IsValidBodyInstance() || !Right->IsValidBodyInstance())
	{
		return;
	}
	const FVector LeftCm = Left->GetUnrealWorldTransform().GetLocation();
	const FVector RightCm = Right->GetUnrealWorldTransform().GetLocation();
	// Fixed: within this of the line between the shoulders' middle the chest's "middle" is struck.
	constexpr double MiddleCm = 5.0;
	const double Across = (PointCm - (LeftCm + RightCm) * 0.5) | (LeftCm - RightCm).GetSafeNormal();
	int32 Side = StruckSide == 0 ? 1 : StruckSide == 1 ? 0 : Across > MiddleCm ? 1 : Across < -MiddleCm ? 0 :
		IdleDraw(FSandboxChance::EPurpose::HurtTrunk, HurtTrunkDraws) < 0.5 ? 0 : 1;
	// Decision 517: a lying body does not send the arm it lies on (as the cover's palms and the held face do not); the other, if free of it.
	if (bLying && ArmCarries(Side))
	{
		if (ArmCarries(1 - Side))
		{
			bHurtTrunkTried = true;
			return;
		}
		Side = 1 - Side;
	}
	if (IsArmHeld(Side) || !IsHandFree(Side) || GuardSide == Side || PalmRun[Side].bOn || PalmRun[Side].bLetting)
	{
		return;
	}
	if (ArmLengthCm[Side] <= 0.0)
	{
		ArmLengthCm[Side] = ReferenceArmCm(Mesh->GetSkeletalMeshAsset()->GetRefSkeleton(), Hands[Side]);
	}
	// Fixed: the palm's middle beyond the wrist, as for the hurt thigh.
	// (The palm ends about 5 cm from the chest at its middle, 2 to 3 cm of air, as the thigh's does: two readers of the films saw a
	// hand that hovers. A place moved across the chest and down, 34 cm from the shoulder for 26, left the gap as it was: it is not
	// the elbow's fold. Open.)
	constexpr double PalmMiddleCm = 6.0;
	const double FarCm = FVector::Dist(Side == 0 ? LeftCm : RightCm, PointCm);
	FVector On = PointCm;
	FVector Way = Out;
	// Decision 517: a lying body's belly or chest is one surface with the trunk's other bodies, as for the cover's palms (on the struck
	// body's own shape alone the hand on a lying belly stayed 4 cm over it).
	FName OnBone = HurtTrunkBone;
	const bool bFound = FarCm <= ArmLengthCm[Side] + PalmMiddleCm && !Out.IsNearlyZero() && (bLying && IsTrunkBone(HurtTrunkBone) ? FindTrunkSurface(PointCm, Out, OnBone, On, Way) : FindSurface(*Struck->Engine, PointCm, Out, On, Way));
	const FSandboxSensedBody* OnBody = bFound ? SenseBody(OnBone) : nullptr;
	if (!OnBody || !OnBody->IsValidBodyInstance())
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no hand to the struck %s at %.3f s (%.0f cm from the shoulder)"), *HurtTrunkBone.ToString(), ElapsedS, FarCm);
		return;
	}
	const FTransform OnNow = OnBody->GetUnrealWorldTransform();
	StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	PalmRun[Side].TiltDeg = Tuning.Life.HurtPalmTiltDeg;
	// Decision 372 (life.hurt_trunk_elbow_*): the elbow out before the chest. (Down and back by the side, the palm's own way for
	// a place under the shoulder, the forearm came round the chest's corner and lay against it, 351 contacts in 2.2 s, and the
	// hand stood on past the corner, its palm 3 to 5 cm from the chest: the owner's "held near the place, at a distance".)
	PalmRun[Side].PoleOwn = FVector(Life.HurtTrunkElbowOut, Life.HurtTrunkElbowFore, -Life.HurtTrunkElbowDown);
	UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s hand on the struck %s at %.3f s (%.0f cm from the shoulder%s)"), Side == 0 ? TEXT("left") : TEXT("right"),
		*HurtTrunkBone.ToString(), ElapsedS, FarCm, bLying ? TEXT(", lying") : TEXT(""));
	if (!UpdatePalm(Side, DeltaTime))
	{
		ReleasePalm(Side);
		return;
	}
	HurtTrunkPalmSide = Side;
	HurtTrunkPalmUntilS = ElapsedS + Life.HurtTrunkS;
	++BehaviourView.HurtTrunkPalms;
}

void USandboxBodyController::UpdateHoldHand(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateHoldHand);
	// Audit 10 (life.hold_hand): held by a hand or pressed for a while, a standing body brings a free hand to the place. The palm is
	// laid on the body's own surface there by the palm's machinery (L3); the hand from outside is in the way, and the palm ends on it.
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxLifeTuning& Life = Tuning.Life;
	// What has hold of the trunk: of the hands on it the one that pulls hardest, or the place something presses (the last contact's on
	// the trunk, if it is this frame's). The trunk only: a hand sent across to a held arm stopped 23 to 47 cm short of it, half
	// raised (the films of the first build); and chosen among the trunk's own (the independent reading: with the strongest hold of
	// all, two hands on the chest and a forearm took the place in turns).
	FName Bone = NAME_None;
	FVector PointCm = FVector::ZeroVector;
	const FSandboxBodyHold* Strongest = nullptr;
	for (const FSandboxBodyHold& Hold : Sense.Holds)
	{
		if (GroupOf(Hold.Bone) == ESandboxMuscleGroup::Spine && (!Strongest || Hold.ForceN > Strongest->ForceN))
		{
			Strongest = &Hold;
		}
	}
	if (Strongest)
	{
		Bone = Strongest->Bone;
		PointCm = Strongest->PointCm;
	}
	else if (!Sense.Holds.IsEmpty())
	{
		// Held, and not at the trunk: no place.
	}
	else if (Life.PressLookFromN > 0.0 && SustainedContactN.Size() >= Life.PressLookFromN)
	{
		const FSandboxSensedBody* Felt = !FramePointBone.IsNone() && ElapsedS - FramePointS < PressFreshS &&
			GroupOf(FramePointBone) == ESandboxMuscleGroup::Spine ? SenseBody(FramePointBone) : nullptr;
		if (Felt && Felt->IsValidBodyInstance())
		{
			HoldHandPressBone = FramePointBone;
			HoldHandPressLocal = Felt->GetUnrealWorldTransform().InverseTransformPositionNoScale(FramePointCm);
		}
		const FSandboxSensedBody* Pressed = HoldHandPressBone.IsNone() ? nullptr : SenseBody(HoldHandPressBone);
		if (Pressed && Pressed->IsValidBodyInstance())
		{
			Bone = HoldHandPressBone;
			PointCm = Pressed->GetUnrealWorldTransform().TransformPositionNoScale(HoldHandPressLocal);
		}
	}
	else
	{
		HoldHandPressBone = NAME_None;
	}
	const bool bHeld = !Bone.IsNone();
	// Fixed: a hold or a press that has been gone this long is over. Until then the same one goes on: its hand stays, and it has had
	// its try (cleared at once, a tick with the place on the body's own palm or on an arm let the hand go and sent it again).
	constexpr double OverS = 0.5;
	if (bHeld)
	{
		HoldHandFeltS = ElapsedS;
		if (HoldHandSinceS < 0.0)
		{
			HoldHandSinceS = ElapsedS;
		}
	}
	else if (ElapsedS - HoldHandFeltS >= OverS)
	{
		HoldHandSinceS = -1.0;
		bHoldHandDone = false;
	}
	const bool bStands = Life.HoldHand > 0.5 && Tuning.Behaviour.PalmHold > 0.5 && States.Now == ESandboxBodyState::Standing && IsUpright() && !IsPosedFromOutside();
	const bool bCan = bStands && bHeld;
	if (HoldHandSide >= 0)
	{
		// The hand is out: it stays while the hold does, for hold_hand_s at most, and while the palm can be laid.
		const int32 Side = HoldHandSide;
		if (bStands && ElapsedS - HoldHandFeltS < OverS && ElapsedS < HoldHandUntilS && !IsArmHeld(Side) && PalmRun[Side].bOn && UpdatePalm(Side, DeltaTime))
		{
			BehaviourView.HoldHandS += DeltaTime;
			return;
		}
		ReleasePalm(Side);
		HoldHandSide = -1;
		return;
	}
	if (!bCan || bHoldHandDone || HoldHandSinceS < 0.0 || ElapsedS - HoldHandSinceS < Life.HoldHandDelayS || FaceHoldSide >= 0 || bBellyHoldOn || HurtLegPalmSide >= 0 ||
		HurtTrunkPalmSide >= 0)
	{
		return;
	}
	const FSandboxSensedBody* Held = SenseBody(Bone);
	if (!Held || !Held->IsValidBodyInstance())
	{
		return;
	}
	// The hand whose shoulder is nearer, if it is free; else the other. Never the arm that is held, nor the guard's.
	int32 Chosen = -1;
	double Nearest = TNumericLimits<double>::Max();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Shoulder = SenseBody(Shoulders[Side]);
		if (!Shoulder || !Shoulder->IsValidBodyInstance() || IsArmHeld(Side) || !IsHandFree(Side) || GuardSide == Side || PalmRun[Side].bOn || PalmRun[Side].bLetting)
		{
			continue;
		}
		const double Far = FVector::DistSquared(Shoulder->GetCOMPosition(), PointCm);
		if (Far < Nearest)
		{
			Nearest = Far;
			Chosen = Side;
		}
	}
	// One try a hold, whether a hand could go or not.
	bHoldHandDone = true;
	if (Chosen < 0)
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no free hand for %s, held or pressed since %.2f s, at %.3f s"), *Bone.ToString(), HoldHandSinceS, ElapsedS);
		return;
	}
	// The surface of the held body that faces out of it at the place.
	const FVector Out = (PointCm - Held->GetCOMPosition()).GetSafeNormal();
	FVector On = PointCm;
	FVector Way = Out;
	if (Out.IsNearlyZero() || !FindSurface(*Held->Engine, PointCm, Out, On, Way))
	{
		UE_LOG(LogSandbox, Display, TEXT("Body controller: no surface of %s for a hand at %.3f s"), *Bone.ToString(), ElapsedS);
		return;
	}
	const FTransform HeldNow = Held->GetUnrealWorldTransform();
	StartPalm(Chosen, Bone, HeldNow.InverseTransformPositionNoScale(On), HeldNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
	UE_LOG(LogSandbox, Display, TEXT("Body controller: brings its %s hand to %s, held or pressed since %.2f s, at %.3f s"), Chosen == 0 ? TEXT("left") : TEXT("right"), *Bone.ToString(), HoldHandSinceS, ElapsedS);
	// Counted once it could be laid (the independent reading: counted before, a hand that never came was one that had).
	if (!UpdatePalm(Chosen, DeltaTime))
	{
		ReleasePalm(Chosen);
		return;
	}
	HoldHandSide = Chosen;
	HoldHandUntilS = ElapsedS + Life.HoldHandS;
	++BehaviourView.HoldHands;
}

void USandboxBodyController::UpdateBellyHold(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateBellyHold);
	// R5, C38 (behaviour.belly_hold): while doubled over after a blow into the belly or the groin, both hands on the struck place, either
	// side of it across the trunk, held on the struck body as it moves; let go from where they were as the doubling ends, the body falls
	// or anything poses it from outside.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Shoulders[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FSandboxSensedBody* Struck = SenseBody(BellyHoldBone);
	const bool bCan = Life.BellyHold > 0.5 && IsUpright() && States.Now != ESandboxBodyState::GetUp && !IsPosedFromOutside() && GuardSide < 0 &&
		FaceHoldSide < 0 && ElapsedS < DoubledUntilS && Struck && Struck->IsValidBodyInstance() && Animation;
	if (!bCan)
	{
		for (int32 Side = 0; Side < 2 && bBellyHoldPlaced && Animation; ++Side)
		{
			if (PalmRun[Side].bOn)
			{
				ReleasePalm(Side);
			}
			else
			{
				ReleaseHoldHand(Side, BellyHoldPointCm[Side], Life.BellyHoldBlendS);
			}
		}
		bBellyHoldOn = false;
		bBellyHoldPlaced = false;
		return;
	}
	if (ElapsedS < BellyHoldFromS)
	{
		return;
	}
	// Both hands free first: an arm still being let go by the face hold or the guard waits until its weight has gone (a new point at the
	// weight it has would make its hand's target jump).
	if (!bBellyHoldPlaced && (!IsHandFree(0) || !IsHandFree(1)))
	{
		return;
	}
	// The place on the body's surface, out toward where the blow came from and across the trunk either way, all in the struck body's
	// frame as it is now (level across, square to that way).
	const FTransform StruckNow = Struck->GetUnrealWorldTransform();
	const FVector Away = StruckNow.TransformVectorNoScale(BellyHoldAwayLocal);
	const FVector Place = StruckNow.TransformPositionNoScale(BellyHoldLocal) + Away * Life.BellyHoldOutCm;
	FVector Across = FVector::CrossProduct(FVector::UpVector, Away).GetSafeNormal();
	if (Across.IsNearlyZero())
	{
		Across = FVector::CrossProduct(FVector::UpVector, TrunkForward()).GetSafeNormal();
	}
	if (Across.IsNearlyZero())
	{
		return;
	}
	const FVector Points[2] = { Place + Across * Life.BellyHoldSpreadCm, Place - Across * Life.BellyHoldSpreadCm };
	// Each hand takes the point nearer to its own shoulder, chosen once as the hands are placed: chosen again every tick, a body that
	// turned while it held swapped the hands' points (a jump of twice the spread).
	if (!bBellyHoldPlaced)
	{
		const FSandboxSensedBody* Left = SenseBody(Shoulders[0]);
		bBellyHoldSwap = Left && FVector::DistSquared(Left->GetCOMPosition(), Points[1]) < FVector::DistSquared(Left->GetCOMPosition(), Points[0]);
	}
	if (Life.PalmHold > 0.5 && (IsArmHeld(0) || IsArmHeld(1) || (bBellyHoldPlaced && !(PalmRun[0].bOn && PalmRun[1].bOn))))
	{
		// L3: not while a hand from outside holds either arm, before the hands are placed or after (the independent reading of 29
		// November: asked only as they were placed, a grab in the middle of the hold left the held arm at twice its strength); and a
		// hold placed the older way while the palm's switch came on is let go the older way.
		for (int32 Side = 0; Side < 2 && bBellyHoldPlaced; ++Side)
		{
			if (PalmRun[Side].bOn)
			{
				ReleasePalm(Side);
			}
			else
			{
				ReleaseHoldHand(Side, BellyHoldPointCm[Side], Life.BellyHoldBlendS);
			}
		}
		ReleasePalm(0);
		ReleasePalm(1);
		bBellyHoldOn = false;
		bBellyHoldPlaced = false;
		return;
	}
	if (Life.PalmHold > 0.5)
	{
		// L3, item 5 (behaviour.palm_hold): both palms on the struck place, each on its own side of it, on the struck body's surface
		// (taken once, as the hands are placed), the elbows back by the body.
		bool bBoth = true;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (!PalmRun[Side].bOn)
			{
				// The trunk's outermost surface there, whichever of its bodies has it (FindTrunkSurface): the belly's own shape lies 9 cm
				// behind the chest's and the pelvis's, and a palm laid on it was held off by those two. The place is kept on that body.
				// One palm above the other (the left the upper), each a little to its own side: side by side with the fingers toward
				// the middle the two hands lay across each other and neither reached the belly.
				const FVector OwnSide = (Points[(Side == 0) == !bBellyHoldSwap ? 0 : 1] - Place).GetSafeNormal();
				FVector Near = Place - Away * Life.BellyHoldOutCm + OwnSide * Life.PalmStackSideCm + FVector::UpVector * (Side == 0 ? Life.PalmStackCm : -Life.PalmStackCm);
				// (behaviour.belly_hold_up_cm: up the trunk, from the pelvis toward the chest as the body is now.)
				if (Life.BellyHoldUpCm > 0.0)
				{
					const FSandboxSensedBody* TrunkLow = SenseBody(Tuning.Rig.Pelvis);
					const FSandboxSensedBody* TrunkHigh = SenseBody(Tuning.Rig.Chest);
					if (TrunkLow && TrunkHigh && TrunkLow->IsValidBodyInstance() && TrunkHigh->IsValidBodyInstance())
					{
						Near += (TrunkHigh->GetCOMPosition() - TrunkLow->GetCOMPosition()).GetSafeNormal() * Life.BellyHoldUpCm;
					}
				}
				FVector On = Near;
				FVector Way = Away;
				FName OnBone = BellyHoldBone;
				const FSandboxSensedBody* OnBody = Struck;
				if (FindTrunkSurface(Near, Away, OnBone, On, Way))
				{
					OnBody = SenseBody(OnBone);
				}
				const FTransform OnNow = OnBody->GetUnrealWorldTransform();
				StartPalm(Side, OnBone, OnNow.InverseTransformPositionNoScale(On), OnNow.InverseTransformVectorNoScale(Way), /*bBehind*/ false);
			}
			bBoth = UpdatePalm(Side, DeltaTime) && bBoth;
			BellyHoldPointCm[Side] = PalmRun[Side].WristCm;
		}
		if (!bBellyHoldPlaced && bBoth)
		{
			++BehaviourView.BellyHolds;
		}
		bBellyHoldPlaced = true;
		if (bBoth)
		{
			// (The hold's older measure: the farther of the two palms' gaps at each moment, at least over the hold.)
			const double Farther = FMath::Max(PalmRun[0].GapCm, PalmRun[1].GapCm);
			if (PalmRun[0].GapCm >= 0.0 && PalmRun[1].GapCm >= 0.0)
			{
				BehaviourView.BellyHoldGapMinCm = BehaviourView.BellyHoldGapMinCm < 0.0 ? Farther : FMath::Min(BehaviourView.BellyHoldGapMinCm, Farther);
			}
			return;
		}
		// A palm that cannot be laid: both hands are let go, and the hold is over.
		ReleasePalm(0);
		ReleasePalm(1);
		bBellyHoldOn = false;
		bBellyHoldPlaced = false;
		return;
	}
	if (bBellyHoldPlaced && (PalmRun[0].bOn || PalmRun[1].bOn))
	{
		// (The palm's switch went off in the middle of a hold by the palms: let go.)
		ReleasePalm(0);
		ReleasePalm(1);
		bBellyHoldOn = false;
		bBellyHoldPlaced = false;
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (End == INDEX_NONE)
		{
			continue;
		}
		const FVector Point = Points[(Side == 0) == !bBellyHoldSwap ? 0 : 1];
		if (!bBellyHoldPlaced)
		{
			PlaceArm(Hands[Side], Point, 1.0, Life.BellyHoldBlendS, /*bElbowDown*/ true, /*bAnatomicHinge*/ true);
		}
		else
		{
			Animation->MoveLimbTarget(End, Point, nullptr, nullptr, 0.0, 0.0);
		}
		BellyHoldPointCm[Side] = Point;
	}
	if (!bBellyHoldPlaced)
	{
		++BehaviourView.BellyHolds;
	}
	bBellyHoldPlaced = true;
	// Measuring only: how close both hands have come to their points at once (the farther of the two).
	{
		double FartherCm = 0.0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FSandboxSensedBody* HandBody = SenseBody(Hands[Side]);
			FartherCm = HandBody ? FMath::Max(FartherCm, FVector::Dist(HandBody->GetCOMPosition(), BellyHoldPointCm[Side])) : FartherCm;
		}
		BehaviourView.BellyHoldGapMinCm = BehaviourView.BellyHoldGapMinCm < 0.0 ? FartherCm : FMath::Min(BehaviourView.BellyHoldGapMinCm, FartherCm);
	}
}

bool USandboxBodyController::IsHandFree(int32 Side) const
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const USandboxAnimInstance* Animation = AnimInstance();
	const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	return End != INDEX_NONE && !bHoldReleasing[Side] && Animation->GetLimbWeight(End) <= 0.0 && Animation->GetLimbGoalWeight(End) <= 0.0;
}

void USandboxBodyController::ReleaseHoldHand(int32 Side, const FVector& PointCm, double BlendS)
{
	// Let go from where it was, and from then on carried with the chest while its weight goes (CarryHoldReleases): left at a point of the
	// world, a hand let go as the body fell was held up there for the blend.
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
	if (End == INDEX_NONE)
	{
		return;
	}
	Animation->SetLimbTarget(End, PointCm, 0.0, BlendS);
	const FSandboxSensedBody* Carrier = SenseBody(Tuning.Rig.Chest);
	bHoldReleaseFramed[Side] = false;
	if (Carrier && Carrier->IsValidBodyInstance())
	{
		bHoldReleasing[Side] = true;
		HoldReleaseLocal[Side] = Carrier->GetUnrealWorldTransform().InverseTransformPositionNoScale(PointCm);
		HoldReleaseWeight[Side] = Animation->GetLimbWeight(End);
		// A palm solved in the chest's frame is let go in it (from another frame its target would jump as the weight began to go).
		if (bPalmFramed[Side])
		{
			bHoldReleaseFramed[Side] = true;
			Animation->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), HoldReleaseLocal[Side]);
		}
	}
	bPalmFramed[Side] = false;
}

void USandboxBodyController::FramePalm(int32 Side, int32 End, const FVector& WristCm)
{
	// behaviour.palm_in_chest: the wrist in the chest's own space, solved from the chest the pose has (after the call that set the target,
	// which takes the frame away).
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Chest = SenseBody(Tuning.Rig.Chest);
	bPalmFramed[Side] = Tuning.Behaviour.PalmInChest > 0.5 && Animation && Chest && Chest->IsValidBodyInstance();
	if (bPalmFramed[Side])
	{
		Animation->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), Chest->GetUnrealWorldTransform().InverseTransformPositionNoScale(WristCm));
	}
}

void USandboxBodyController::CarryHoldReleases()
{
	// As R3's released catch: carried with the chest until its weight has gone, unless another placement has taken the hand (its goal is a
	// weight again, or its weight rose).
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FSandboxSensedBody* Carrier = SenseBody(Tuning.Rig.Chest);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!bHoldReleasing[Side])
		{
			continue;
		}
		const int32 End = Animation ? Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]) : INDEX_NONE;
		const double WeightNow = End != INDEX_NONE ? Animation->GetLimbWeight(End) : 0.0;
		if (End == INDEX_NONE || WeightNow <= 0.0 || WeightNow > HoldReleaseWeight[Side] + 1.0e-6 || Animation->GetLimbGoalWeight(End) > 0.0 ||
			!Carrier || !Carrier->IsValidBodyInstance())
		{
			bHoldReleasing[Side] = false;
			bHoldReleaseFramed[Side] = false;
			bPalmAimCarried[Side] = false;
			continue;
		}
		HoldReleaseWeight[Side] = WeightNow;
		Animation->MoveLimbTarget(End, Carrier->GetUnrealWorldTransform().TransformPositionNoScale(HoldReleaseLocal[Side]), nullptr, nullptr, 0.0, 0.0);
		if (bHoldReleaseFramed[Side])
		{
			Animation->SetLimbBoneFrame(End, Mesh->GetBoneIndex(Tuning.Rig.Chest), HoldReleaseLocal[Side]);
		}
	}
}

void USandboxBodyController::StepGazeToward(double DeltaTime, const FVector& PointCm)
{
	// Decision 435 (life.cover_peek): a covered body's peek is its look let past the gaze's bounds, toward where the player is: a turn
	// of the neck when he stands beside a body on its back, a lift of the head when he stands before one sitting bowed. Here and not in
	// behaviour.watch_lying's look alone, so that a perceiving gaze (a session with -Perception) is let past them as well. (A written
	// pose for the player at the side, the neck turned 40 degrees, turned a sitting body's bowed head sideways.)
	const double Peek = FMath::SmoothStep(0.0, 1.0, CoverPeekShare);
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	StepGazeToward(DeltaTime, PointCm, FMath::Lerp(Look.GazeMaxYawDeg, FMath::Max(Tuning.Life.CoverPeekYawDeg, Look.GazeMaxYawDeg), Peek),
		FMath::Lerp(Look.GazeMaxPitchDeg, FMath::Max(Tuning.Life.CoverPeekPitchDeg, Look.GazeMaxPitchDeg), Peek));
}

void USandboxBodyController::StepGazeToward(double DeltaTime, const FVector& PointCm, double MaxYawDeg, double MaxPitchDeg)
{
	double GoalYawDeg = 0.0;
	double GoalPitchDeg = 0.0;
	GazeGoalToward(PointCm, GoalYawDeg, GoalPitchDeg);
	GazePointCm = PointCm;
	GazePointAtS = ElapsedS;
	StepGaze(DeltaTime, FMath::Clamp(GoalYawDeg, -MaxYawDeg, MaxYawDeg), FMath::Clamp(GoalPitchDeg, -MaxPitchDeg, MaxPitchDeg));
}

bool USandboxBodyController::GetLookPoint(double MaxViewerCm, FVector& OutCm, FName& OutWhat) const
{
	// Fixed: the face may be posed before the controller's tick of a frame or after it, so a turn of the neck two frames of
	// 1/90 s old and a little is still this moment's.
	constexpr double LookFreshS = 0.03;
	static const FName GazeName(TEXT("gaze"));
	static const FName ViewerName(TEXT("viewer"));
	if (GazePointAtS >= 0.0 && ElapsedS - GazePointAtS <= LookFreshS)
	{
		OutCm = GazePointCm;
		OutWhat = GazeName;
		return true;
	}
	const FSandboxSensedBody* Head = Mesh ? SenseBody(Tuning.Rig.Head) : nullptr;
	if (!Head)
	{
		return false;
	}
	const FVector Eye = Head->GetCOMPosition();
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		const double DistanceCm = FVector::Dist(Thing.LocationCm, Eye);
		if (Thing.Kind == ESandboxSeenKind::Viewer && DistanceCm <= MaxViewerCm && (BestCm < 0.0 || DistanceCm < BestCm))
		{
			BestCm = DistanceCm;
			OutCm = Thing.LocationCm;
		}
	}
	OutWhat = ViewerName;
	if (BestCm < 0.0)
	{
		return false;
	}
	// The player's head, not the capsule under it, which is a viewer too in a headset and nearer to a head that is low: of the
	// viewers that stand where the nearest one does, the highest, as NearestViewer has it (the review of 4 December 2026).
	const FVector Nearest = OutCm;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer && FVector::Dist2D(Thing.LocationCm, Nearest) <= Tuning.Behaviour.LookViewerTogetherCm && Thing.LocationCm.Z > OutCm.Z)
		{
			OutCm = Thing.LocationCm;
		}
	}
	return true;
}

void USandboxBodyController::GazeGoalToward(const FVector& PointCm, double& OutYawDeg, double& OutPitchDeg) const
{
	// Not bounded here: the caller counts a goal beyond the bounds and then clamps it.
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	OutYawDeg = GazeYawDeg;
	OutPitchDeg = GazePitchDeg;
	const FSandboxSensedBody* Head = Mesh ? SenseBody(Tuning.Rig.Head) : nullptr;
	const FSandboxSensedBody* Chest = Mesh ? SenseBody(Tuning.Rig.Chest) : nullptr;
	if (!Head || !Chest)
	{
		return;
	}
	const FVector Eye = Head->GetCOMPosition();
	// The way to it, seen from the chest as the reference pose has it: yaw about up, pitch about the side.
	const FVector Way = ChestRefRotation.RotateVector(Chest->GetUnrealWorldTransform().GetRotation().UnrotateVector(PointCm - Eye)).GetSafeNormal();
	// Straight above or below the yaw means nothing: the head keeps the yaw it has. Behind the shoulders the angle meets its seam
	// at 180 degrees: a target there is taken whichever way round the head is nearer to, or one straight behind would swing the
	// head from one limit to the other as it crossed the seam (found in the review of 27 November 2026).
	const double YawDeg = FSandboxBodyProbe::GazeYawDeg(FMath::RadiansToDegrees(FMath::Atan2(-Way.X, Way.Y)), GazeYawDeg, Look.GazeHeadShare);
	OutYawDeg = FVector2D(Way.X, Way.Y).Size() > 0.2 ? YawDeg * Look.GazeHeadShare : GazeYawDeg;
	OutPitchDeg = FMath::RadiansToDegrees(FMath::Atan2(Way.Z, FVector2D(Way.X, Way.Y).Size())) * Look.GazeHeadShare;
}

bool USandboxBodyController::NearestViewer(double MaxCm, FVector& OutCm) const
{
	// Over the floor, to the nearest of the body's bodies, as NearestViewerCm measures it.
	double BestCm = -1.0;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		if (Thing.Kind != ESandboxSeenKind::Viewer || !Mesh)
		{
			continue;
		}
		for (const FSandboxSensedBody& Each : SensedBodies())
		{
			if (const FSandboxSensedBody* Body = &Each; Body->IsValidBodyInstance())
			{
				const double DistanceCm = FVector::Dist2D(Thing.LocationCm, Body->GetCOMPosition());
				if (DistanceCm <= MaxCm && (BestCm < 0.0 || DistanceCm < BestCm))
				{
					BestCm = DistanceCm;
					OutCm = Thing.LocationCm;
				}
			}
		}
	}
	if (BestCm < 0.0)
	{
		return false;
	}
	// The point looked at is the player's head: in a headset the player's capsule is a viewer too, standing under the head and told first,
	// and on a near tie its middle, 80 cm below the head, was taken (the fifth window's reading of its claims). Of the viewers that stand
	// where the nearest one does (within behaviour.look_viewer_together_cm over the floor), the highest.
	const FVector Nearest = OutCm;
	for (const FSandboxSeen& Thing : Sense.Seen)
	{
		if (Thing.Kind == ESandboxSeenKind::Viewer && FVector::Dist2D(Thing.LocationCm, Nearest) <= Tuning.Behaviour.LookViewerTogetherCm && Thing.LocationCm.Z > OutCm.Z)
		{
			OutCm = Thing.LocationCm;
		}
	}
	return true;
}

void USandboxBodyController::StepGaze(double DeltaTime, double GoalYawDeg, double GoalPitchDeg)
{
	// No faster than gaze_speed_dps, and up to that speed and down from it over gaze_rise_s: the neck's target never jumps, and
	// never starts or stops turning in one frame. It slows so as to arrive, not to overshoot.
	const FSandboxPerceptionTuning& Look = Tuning.Perception;
	const double MaxDps = Look.GazeSpeedDps;
	const double Accel = Look.GazeRiseS > 0.0 ? MaxDps / Look.GazeRiseS : TNumericLimits<double>::Max();
	const auto Axis = [&](double& Now, double& Rate, double Goal)
	{
		const double Left = Goal - Now;
		// The speed that stops on the goal with the acceleration there is.
		const double Arrive = FMath::Sign(Left) * FMath::Min(MaxDps, FMath::Sqrt(2.0 * Accel * FMath::Abs(Left)));
		const double Change = Accel * DeltaTime;
		Rate = FMath::Clamp(Arrive, Rate - Change, Rate + Change);
		double Step = Rate * DeltaTime;
		if ((Left >= 0.0 && Step > Left) || (Left <= 0.0 && Step < Left))
		{
			Step = Left;
			Rate = 0.0;
		}
		Now += Step;
	};
	Axis(GazeYawDeg, GazeYawRateDps, GoalYawDeg);
	Axis(GazePitchDeg, GazePitchRateDps, GoalPitchDeg);
}

void USandboxBodyController::StopFallAim()
{
	bFallAiming = false;
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	USandboxAnimInstance* Animation = AnimInstance();
	const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		if (const FVector* Placed = End != INDEX_NONE ? PlacedFeet.Find(End) : nullptr)
		{
			if (Animation)
			{
				Animation->SetLimbTarget(End, *Placed, 0.0, Tuning.Poses.FallBlendS);
			}
			PlacedFeet.Remove(End);
		}
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the reach for the floor ends at %.3f s (a hand touched at %.3f s)"), ElapsedS, FallHandTouchS);
}

void USandboxBodyController::GiveWeightTorque(const FMuscle& Muscle)
{
	// Through the muscle's own drive, as a turn of its target: the drive's torque is stiffness times the error, so a target
	// turned by torque / stiffness about the torque's axis is meant to be that torque on top of the spring, within the
	// joint's cap. It is not exact: on an arm held out it reached the shoulder by 100% held forward and by 65 to 75% held
	// out to the side, the same as a turning speed asked of the drive; the cause was not found. Put on the two bodies as a
	// torque pair instead it counted 1.6 to 1.7 times, which is the solver's inertia conditioning (shown by switching it
	// off: 0.5 N*m left of 8.3); switched off for the body's own bodies while it runs, the solver did not take the change.
	const FSandboxSensedBody* Parent = SenseBody(Muscle.ParentBone);
	FPhysicsControlTarget Target;
	if (Parent && Parent->IsValidBodyInstance() && Muscle.StiffnessNmPerRad > 0.0 && !Muscle.WeightNm.IsZero())
	{
		const FQuat CachedParent = Control->GetCachedBoneTransform(Mesh, Muscle.ParentBone).GetRotation();
		const FQuat CachedChild = Control->GetCachedBoneTransform(Mesh, Muscle.ChildBone).GetRotation();
		const FQuat TargetWorld = (Parent->GetUnrealWorldTransform().GetRotation() * CachedParent.Inverse() * CachedChild).GetNormalized();
		// The record's orientation is taken in the space of the target from the pose.
		const FVector TurnRad = TargetWorld.UnrotateVector(Muscle.WeightNm / Muscle.StiffnessNmPerRad);
		Target.TargetOrientation = FQuat::MakeFromRotationVector(TurnRad.GetClampedToMaxSize(UE_DOUBLE_PI * 0.75)).Rotator();
	}
	Control->SetControlTarget(Muscle.Control, Target);
}

double USandboxBodyController::LandShare(FName ChildBone) const
{
	if (Tuning.Balance.LandEaseS <= 0.0 || !IsUpright())
	{
		return 0.0;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ChildBone != ThighBoneName[Side] && ChildBone != CalfBoneName[Side] && ChildBone != FootBoneName[Side])
		{
			continue;
		}
		for (int32 Index = StepLog.Num() - 1; Index >= 0; --Index)
		{
			if (StepLog[Index].Side == Side && StepLog[Index].LandS >= 0.0)
			{
				return 1.0 - FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ElapsedS - StepLog[Index].LandS) / Tuning.Balance.LandEaseS, 0.0, 1.0));
			}
		}
	}
	return 0.0;
}

double USandboxBodyController::FallEaseShare() const
{
	if (States.Now != ESandboxBodyState::Falling || Tuning.Balance.FallEaseS <= 0.0)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, 1.0, FMath::Clamp((ElapsedS - States.EnteredS) / Tuning.Balance.FallEaseS, 0.0, 1.0));
}

void USandboxBodyController::UpdateStrengthEases()
{
	SANDBOX_SCOPE(UpdateStrengthEases);
	// The strengths that go over in time are handed to the controls while they do, and once more at the end.
	const auto Running = [this](double SinceS, double EaseS) { return EaseS > 0.0 && ElapsedS - SinceS <= EaseS + 0.02; };
	bool bPush = States.Now == ESandboxBodyState::Falling && Running(States.EnteredS, Tuning.Balance.FallEaseS);
	for (int32 Index = FMath::Max(StepLog.Num() - 2, 0); Index < StepLog.Num() && !bPush; ++Index)
	{
		bPush = IsUpright() && StepLog[Index].LandS >= 0.0 && Running(StepLog[Index].LandS, Tuning.Balance.LandEaseS);
	}
	if (bPush)
	{
		PushTuningToControls();
	}
}

void USandboxBodyController::UpdateStaggerHold(bool bAtOnce)
{
	SANDBOX_SCOPE(UpdateStaggerHold);
	const FSandboxWeightTuning& Limits = Tuning.Weight;
	double Share = 1.0;
	if (Limits.StaggerHoldAfterHitS > 0.0 && !IsPushedOrHeld())
	{
		const double SinceS = LastHitS >= 0.0 ? ElapsedS - LastHitS : TNumericLimits<double>::Max();
		const double OverS = SinceS - Limits.StaggerHoldAfterHitS;
		Share = OverS <= 0.0 ? 1.0 : (Limits.StaggerHoldFadeS > 0.0 ? FMath::Clamp(1.0 - OverS / Limits.StaggerHoldFadeS, 0.0, 1.0) : 0.0);
	}
	// Back inside a stagger, over assist.stagger_hold_fade_s as it went (at once it would set the whole hold against whatever tilt
	// the pelvis has come to without it).
	if (Limits.StaggerHoldAfterHitS > 0.0 && !bAtOnce && States.Now == ESandboxBodyState::Stagger && Share > StaggerHoldShare && Limits.StaggerHoldFadeS > 0.0)
	{
		Share = FMath::Min(Share, StaggerHoldShare + FMath::Max(ElapsedS - StaggerHoldAtS, 0.0) / Limits.StaggerHoldFadeS);
	}
	StaggerHoldAtS = ElapsedS;
	if (Share != StaggerHoldShare)
	{
		StaggerHoldShare = Share;
		if (States.Now == ESandboxBodyState::Stagger)
		{
			PushTuningToControls();
		}
	}
}

/** AQ-4: what PushTuningToControls last handed each control, by the muscle's and the assist's index. */
struct FSandboxPushedControls
{
	TArray<TOptional<FPhysicsControlData>> Muscles;
	TArray<TOptional<FPhysicsControlData>> Assists;
	TArray<TOptional<FPhysicsControlMultiplier>> AssistMultipliers;
};

void USandboxBodyController::PushTuningToControls()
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
	PushedData->Muscles.SetNum(Muscles.Num());
	PushedData->Assists.SetNum(Assists.Num());
	PushedData->AssistMultipliers.SetNum(Assists.Num());
	const int32 Iterations[3] = { static_cast<int32>(Tuning.Solver.PositionIterations), static_cast<int32>(Tuning.Solver.VelocityIterations),
		static_cast<int32>(Tuning.Solver.ProjectionIterations) };
	if (Iterations[0] != PushedIterations[0] || Iterations[1] != PushedIterations[1] || Iterations[2] != PushedIterations[2])
	{
		for (FBodyInstance* Body : Mesh->Bodies)
		{
			if (Body && Body->IsValidBodyInstance())
			{
				Body->SetPositionSolverIterationCount(static_cast<uint8>(Tuning.Solver.PositionIterations));
				Body->SetVelocitySolverIterationCount(static_cast<uint8>(Tuning.Solver.VelocityIterations));
				Body->SetProjectionSolverIterationCount(static_cast<uint8>(Tuning.Solver.ProjectionIterations));
				Body->SetOverrideIterationCounts(true);
			}
		}
		FMemory::Memcpy(PushedIterations, Iterations, sizeof(Iterations));
	}

	const double FallShare = FallEaseShare();
	static const FName HeldArmBones[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 MuscleIndex = 0; MuscleIndex < Muscles.Num(); ++MuscleIndex)
	{
		FMuscle& Muscle = Muscles[MuscleIndex];
		FSandboxMuscleTuning Group = Tuning.Muscle(Muscle.Group);
		// R10, step 5: a body that covers itself lying holds the pose with the protect_* muscles, in by its share (none at 0: exact).
		if (ProtectShare > 0.0)
		{
			const FSandboxBehaviourTuning& Behaviour = Tuning.Behaviour;
			const double Wanted = Muscle.Group == ESandboxMuscleGroup::Spine ? Behaviour.ProtectSpineNmPerRad : Muscle.Group == ESandboxMuscleGroup::Neck ? Behaviour.ProtectNeckNmPerRad :
				Muscle.Group == ESandboxMuscleGroup::Arms ? Behaviour.ProtectArmsNmPerRad : Muscle.Group == ESandboxMuscleGroup::Legs ? Behaviour.ProtectLegsNmPerRad : -1.0;
			if (Wanted >= 0.0)
			{
				// Audit 10 (life.cover_tire): a tired cover's legs, trunk and neck have less of it (all of it at 0: exact).
				// Decision 435 (life.cover_peek): a peek's neck and trunk are not tired while it peeks.
				const double Peeking = Muscle.Group == ESandboxMuscleGroup::Neck || Muscle.Group == ESandboxMuscleGroup::Spine ? CoverPeekShare : 0.0;
				const double Tired = Muscle.Group == ESandboxMuscleGroup::Arms ? 0.0 : CoverTireNow * Tuning.Life.CoverTireShare * (1.0 - Peeking);
				const double Share = Tired > 0.0 ? ProtectShare * (1.0 - Tired) : ProtectShare;
				Group.StiffnessNmPerRad = FMath::Lerp(Group.StiffnessNmPerRad, Wanted, Share);
				Group.DampingS = FMath::Lerp(Group.DampingS, Behaviour.ProtectDampingS, Share);
			}
		}
		// Audit 10 (life.lie_rest): a lying body that settles brings its legs and arms to the rest pose with muscles of its own, in by its share.
		if (LieRestShare > 0.0 && States.Now == ESandboxBodyState::Lying && (Muscle.Group == ESandboxMuscleGroup::Legs || Muscle.Group == ESandboxMuscleGroup::Arms))
		{
			// (Less by a cover's share: a cover begun while the settle's share goes has its own muscles.)
			const double Settle = LieRestShare * (1.0 - FMath::Clamp(ProtectShare, 0.0, 1.0));
			const double Wanted = Muscle.Group == ESandboxMuscleGroup::Legs ? Tuning.Life.LieRestLegsNmPerRad : Tuning.Life.LieRestArmsNmPerRad;
			Group.StiffnessNmPerRad = FMath::Lerp(Group.StiffnessNmPerRad, Wanted, Settle);
			Group.DampingS = FMath::Lerp(Group.DampingS, Tuning.Life.LieRestDampingS, Settle);
		}
		// Decision 486 (life.supine_arms_*): the arms of a body on its back let down by muscles of their own, in by their share.
		if (SupineArmsShare > 0.0 && States.Now == ESandboxBodyState::Lying && Muscle.Group == ESandboxMuscleGroup::Arms)
		{
			const double Settle = SupineArmsShare * (1.0 - FMath::Clamp(ProtectShare, 0.0, 1.0));
			Group.StiffnessNmPerRad = FMath::Lerp(Group.StiffnessNmPerRad, Tuning.Life.SupineArmsNmPerRad, Settle);
			Group.DampingS = FMath::Lerp(Group.DampingS, Tuning.Life.SupineArmsDampingS, Settle);
		}
		// R10, step 8's rest: the arm of a hand offered (its shoulder, elbow and wrist) is lifted by muscles of its own, in by its share.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (OfferShare[Side] > 0.0 && (Muscle.ChildBone == HeldArmBones[Side][0] || Muscle.ChildBone == HeldArmBones[Side][1] || Muscle.ChildBone == HeldArmBones[Side][2]))
			{
				Group.StiffnessNmPerRad = FMath::Lerp(Group.StiffnessNmPerRad, Tuning.Behaviour.OfferArmsNmPerRad, OfferShare[Side]);
				Group.DampingS = FMath::Lerp(Group.DampingS, Tuning.Behaviour.OfferDampingS, OfferShare[Side]);
			}
		}
		// R10, step 7: a limb pulled in by a struggle, by muscles of the struggle's, in by its share (the attempt's vigour).
		static const FName StruggleBones[4][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
			{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) },
			{ FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) }, { FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
		for (int32 Limb = 0; Limb < 4; ++Limb)
		{
			if (StruggleShare[Limb] > 0.0 && (Muscle.ChildBone == StruggleBones[Limb][0] || Muscle.ChildBone == StruggleBones[Limb][1] || Muscle.ChildBone == StruggleBones[Limb][2]))
			{
				const double Wanted = Limb < 2 ? Tuning.Behaviour.StruggleArmsNmPerRad : Tuning.Behaviour.StruggleLegsNmPerRad;
				const double Share = FMath::Min(StruggleShare[Limb], 1.0);
				Group.StiffnessNmPerRad = FMath::Lerp(Group.StiffnessNmPerRad, FMath::Max(Group.StiffnessNmPerRad, Wanted), Share);
				// A yank: the cap on torque comes up with the vigour (0 is no cap: left as it is).
				if (Group.MaxTorqueNm > 0.0)
				{
					Group.MaxTorqueNm = FMath::Lerp(Group.MaxTorqueNm, FMath::Max(Group.MaxTorqueNm, Tuning.Behaviour.StruggleMaxTorqueNm), Share);
				}
			}
		}
		// The leg of a step under way is stiffer, so that the foot keeps up with its point.
		const bool bSwingLeg = Swing.bActive &&
			(Muscle.ChildBone == ThighBoneName[Swing.Side] || Muscle.ChildBone == CalfBoneName[Swing.Side] || Muscle.ChildBone == FootBoneName[Swing.Side]);
		// Eased in from the lift over balance.step_ease_s: doubled at once, the error the leg had while it carried weight
		// was pushed twice as hard into the floor.
		const double SwingEase = Swing.EaseS > 0.0 ? FMath::SmoothStep(0.0, 1.0, FMath::Min(Swing.ElapsedS / Swing.EaseS, 1.0)) : 1.0;
		// And out again once it has landed, over balance.land_ease_s.
		const double SwingShare = bSwingLeg ? FMath::Max(SwingEase, LandShare(Muscle.ChildBone)) : LandShare(Muscle.ChildBone);
		const double SwingScale = FMath::Lerp(1.0, FMath::Max(Tuning.Balance.SwingStiffnessScale, 1.0), SwingShare);
		const double SwingDampingScale = FMath::Lerp(1.0, Tuning.Balance.SwingDampingScale, SwingShare);
		// The joint's own muscle and the body's tone (N3); 1 and ready are the group's muscle as it was.
		const FSandboxJointScale* Joint = Tuning.JointScaleOfKind(Muscle.JointKind);
		const int32 GroupIndex = static_cast<int32>(Muscle.Group);
		// R4, the arms and the neck (tone.relaxed_joints.*): a person's relaxed joint, by the group's share (1 at 0: exact).
		double RelaxStiffness = 1.0;
		double RelaxDamping = 1.0;
		double RelaxCap = 1.0;
		if (Joint && RelaxShare[GroupIndex] > 0.0)
		{
			const int32 Kind = static_cast<int32>(Joint - Tuning.Joints);
			const double Share = RelaxShare[GroupIndex];
			RelaxStiffness = FMath::Lerp(1.0, Tuning.Tone.RelaxedJointStiffness[Kind], Share);
			RelaxDamping = FMath::Lerp(1.0, Tuning.Tone.RelaxedJointDamping[Kind], Share);
			RelaxCap = FMath::Lerp(1.0, Tuning.Tone.RelaxedJointMaxTorque[Kind], Share);
		}
		const double JointStiffness = (Joint ? Joint->StiffnessScale : 1.0) * ToneStiffness[GroupIndex] * RelaxStiffness;
		const double JointDamping = (Joint ? Joint->DampingScale : 1.0) * ToneDamping[GroupIndex] * RelaxDamping;
		Group.MaxTorqueNm *= (Joint ? Joint->MaxTorqueScale : 1.0) * RelaxCap;
		// R3, item b (fall.catch_max_torque_scale): the catching arms' caps (1 otherwise, and then left alone: exact).
		if (FallArmCapScale != 1.0 && Muscle.Group == ESandboxMuscleGroup::Arms)
		{
			Group.MaxTorqueNm *= FallArmCapScale;
		}
		// R2, step 12 (getup.arm_answer): a held arm that yields is softer, one pulled in stronger (1 for every other muscle: exact).
		double HeldArm = 1.0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (HeldArmScale[Side] != 1.0 && (Muscle.ChildBone == HeldArmBones[Side][0] || Muscle.ChildBone == HeldArmBones[Side][1] || Muscle.ChildBone == HeldArmBones[Side][2]))
			{
				HeldArm = HeldArmScale[Side];
			}
		}
		// L2 (reactions.knee_give): the hip and the knee of a leg whose knee gives (1 for every other muscle: exact).
		HeldArm *= KneeGiveScale(Muscle.ChildBone);
		// L3 (behaviour.palm_arm_strength): the arm that lays its palm on a struck place (1 for every other muscle: exact).
		HeldArm *= PalmArmScale(Muscle.ChildBone);
		// Decision 202 (getup.table_palm_strength): the arm whose palm lies on the tabletop (1 for every other muscle: exact).
		HeldArm *= TableArmScale(Muscle.ChildBone);
		double Spring = Group.StiffnessNmPerRad * JointStiffness * MuscleScale(Muscle.Group) * HeldArm * SwingScale * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
		// The damping from the spring the muscle would have without the joint's and the tone's factor on stiffness, times theirs on
		// damping: worked out from the spring itself, a stiffness factor of 0 took the damping with it. (With both factors 1 the two
		// are the same number.)
		const double SpringBase = JointStiffness == 1.0 ? Spring : Group.StiffnessNmPerRad * MuscleScale(Muscle.Group) * HeldArm * SwingScale * TorqueToUnreal / ChaosAngularDriveStiffnessScale();
		double ExtraDamping = JointStiffness == 1.0 && JointDamping == 1.0 ? Spring * Group.DampingS * SwingDampingScale
			: SpringBase * Group.DampingS * SwingDampingScale * JointDamping;
		// The rest of L3 (behaviour.palm_arm_damping_s): the arm that lays its palm moves with this time of its own, by the hold's share.
		// Its strength scales the spring and the damping together: a lying body's arm (0.8 s) took 2 s to come to its face at any strength.
		if (Tuning.Behaviour.PalmArmDampingS > 0.0 && Muscle.Group == ESandboxMuscleGroup::Arms)
		{
			const double PalmShare = PalmArmShare(Muscle.ChildBone);
			if (PalmShare > 0.0)
			{
				// (From the spring without the joint's and the tone's factor on stiffness, as above: the reading of 30 November, evening.)
				ExtraDamping = FMath::Lerp(ExtraDamping, SpringBase * Tuning.Behaviour.PalmArmDampingS * JointDamping, PalmShare);
			}
		}
		// L8 (getup.ease_damping_floor; decision 193): a clip's start without a roll keeps that share of the get-up's full damping while
		// the muscles come up from nothing, a damper with no spring: from nothing the body went limp in its first fifth of a second and
		// sank 0.6 cm. (A spring there would pull toward what is laid over the clip's layer as it fades, the breath and a palm.) 0: as
		// before, bit for bit.
		// (Not the arms: damped there, the first motion of the get-up, a hand's, was 0.1 cm in its first 0.3 s for 4, an empty pause.)
		if (Tuning.GetUp.EaseDampingFloor > 0.0 && States.Now == ESandboxBodyState::GetUp && !GetUpRun.bRolling && !GetUpRun.bRolled &&
			Muscle.Group != ESandboxMuscleGroup::Arms)
		{
			const double FloorDamping = Group.StiffnessNmPerRad * Tuning.GetUp.EaseDampingFloor * HeldArm * TorqueToUnreal / ChaosAngularDriveDampingScale() *
				Group.DampingS * JointDamping;
			ExtraDamping = FMath::Max(ExtraDamping, FloorDamping);
		}
		// (A lead the body began by itself: its legs follow the clip's velocity by the own lead's share.)
		const double GroupVelocityShare = bOwnLead && Muscle.Group == ESandboxMuscleGroup::Legs ? Tuning.Balance.OwnLeadLegsVelocityShare : Group.PoseVelocityShare;
		double VelocityShare = FMath::Lerp(GroupVelocityShare, Tuning.Balance.SwingPoseVelocityShare, SwingShare);
		if (FallShare < 1.0 && bFallEaseFromSet)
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
			Control->SetControlData(Muscle.Control, Data, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
			MusclePushed = Data;
			++LastPushedControls;
		}
		// The same in physical units, for whoever looks at the controls (GetControlView), for EnterState and for GiveWeightTorque.
		Muscle.StiffnessNmPerRad = Spring * ChaosAngularDriveStiffnessScale() / TorqueToUnreal;
		const bool bAsBefore = JointStiffness == 1.0 && JointDamping == 1.0 && !(FallShare < 1.0 && bFallEaseFromSet);
		Muscle.DampingNmsPerRad = bAsBefore ? Muscle.StiffnessNmPerRad * Group.DampingS * SwingDampingScale : ExtraDamping * ChaosAngularDriveDampingScale() / TorqueToUnreal;
		Muscle.MaxTorqueNm = Group.MaxTorqueNm;
		Muscle.PoseVelocityShare = Data.AngularTargetVelocityMultiplier;
	}

	for (int32 AssistIndex = 0; AssistIndex < Assists.Num(); ++AssistIndex)
	{
		const FAssist& Assist = Assists[AssistIndex];
		FSandboxAssistTuning Slot = AssistTuning(Assist.Slot);
		if (IsSwingFoot(Assist))
		{
			// The foot of a step under way is the leg's alone: the world does not pull it along its swing (no force from the world on an
			// upright body beyond the assist's recorded exception; docs/active-ragdoll.md, section 5). Its turn keeps the feet's angular spring.
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
		}
		// Decision 244's trial (balance.clip_lead_feet_held): while a clip leads, only a foot it has set down is held.
		if (IsClipLedFeetHeld() && (Assist.Slot != EAssistSlot::Feet || Assist.Side < 0 || !ClipLead.bPlanted[Assist.Side]))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		// R4 after decision 248 (balance.clip_lead_assist_off): while a clip leads, the lead is the world's help and the assist none.
		if (IsClipLedAssistOff())
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		if (States.Now == ESandboxBodyState::GetUp)
		{
			const double Ease = AssistStateEase();
			Slot.HorizontalNPerM *= Ease;
			Slot.VerticalNPerM *= Ease;
			Slot.AngularNmPerRad *= Ease;
		}
		{
			// What the legs and the trunk give of it the world does not.
			const double WorldShare = WorldShareOf(Assist.Slot);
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
			Control->SetControlData(Assist.Control, Data, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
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
			Control->SetControlMultiplier(Assist.Control, Multiplier, /*bEnableControl*/ true, /*bApplyToControlsWithName*/ true, /*bApplyToSetsWithName*/ false);
			MultiplierPushed = Multiplier;
			++LastPushedControls;
		}
	}
	++PushPasses;
	PushPassesEmpty += LastPushedControls == 0 ? 1 : 0;
	PushedControls += LastPushedControls;
}

void USandboxBodyController::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	SANDBOX_TIMED_SCOPE(BodyTick, BodyTick);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bStarted || !Control || !Mesh || TickType != LEVELTICK_All)
	{
		return;
	}
	// A body spawned in the middle of a frame (the session's reset) is ticked in that same frame, before
	// its mesh has a pose: there are no bone transforms yet for the muscles' targets to be taken from, and
	// Physics Control would warn about every one of them. The controller starts with the mesh's first pose,
	// which is also when it starts for a body spawned before the world's first tick.
	if (Mesh->GetEditableComponentSpaceTransforms().Num() == 0)
	{
		return;
	}

	ReleaseIslandRefresh();

	// One integer compared per tick: nothing else happens here while the tuning stays as it is.
	if (Params && Params->GetRevision() != ParamsRevision)
	{
		FollowParams();
	}

	// What the body senses of its balance at the start of this step: the bodies as the last step left them,
	// and the floor's push on the feet during it. The impulses collected since are then cleared, and the
	// events of the coming step fill them again.
	// AQ-9: every body of the character read once, here; what the tick asks of a body from now on is this.
	Sense.Sample(*Mesh);
	bSensing = true;
	ON_SCOPE_EXIT
	{
		bSensing = false;
	};
	MeasureBalance(Sense.Balance);
	if (Sense.Balance.IsSupported())
	{
		LastSupportHeightCm = Sense.Balance.SupportHeightCm;
		LastSupportPolygon = Sense.Balance.SupportPolygon;
	}
	FollowSupport(DeltaTime);
	UpdateStaggerHold(false);
	UpdateFingers(DeltaTime);
	if (bPerceptionAllowed && Tuning.Perception.Enabled > 0.5)
	{
		UpdatePerception(DeltaTime);
		// Decision 203: nothing at all while the graded guard is off and no arm is raised by it.
		if (Tuning.Perception.GuardGraded > 0.5 || bGradedPlaced[0] || bGradedPlaced[1] || bGradedReleasing[0] || bGradedReleasing[1])
		{
			UpdateGradedGuard(DeltaTime);
		}
	}
	// R10, step 1: the player as a viewer, measured (read only; nothing reads it with every behaviour's switch at 0).
	MeasureViewer();
	const bool bGazeSteered = bPerceptionAllowed && Tuning.Perception.Enabled > 0.5 && Tuning.Perception.Gaze > 0.5;
	// R5 (behaviour.look_at_blow): the look at who struck, while the body stays upright and its pose is its own; not over the perceiving
	// gaze, which looks at threats itself.
	bool bLookingAtBlow = false;
	// Audit 10 (life.stir): while the body is stirred it looks again, now and then, toward where the last blow came from: the look's
	// own machinery, begun again for a glance (not counted as a look at a blow).
	if (bStirLook && LookBlowDueS < 0.0)
	{
		const FSandboxLifeTuning& Life = Tuning.Life;
		if (Life.Stir <= 0.5 || StirNow() < Life.StirGlanceFrom || !IsUpright())
		{
			bStirLook = false;
			StirGlanceDueS = -1.0;
		}
		else if (StirGlanceDueS < 0.0)
		{
			StirGlanceDueS = ElapsedS + Life.StirGlanceEveryS;
		}
		else if (ElapsedS >= StirGlanceDueS && !bGazeSteered && !IsPosedFromOutside() && Tuning.Behaviour.LookAtBlow > 0.5)
		{
			LookBlowPointCm = StirLookCm;
			bLookBlowAtViewer = bStirLookAtViewer;
			bLookBlowLying = false;
			LookBlowDueS = ElapsedS;
			LookBlowUntilS = ElapsedS + Life.StirGlanceS;
			LookBlowNextDueS = -1.0;
			bLookBlowMade = true;
			StirGlanceDueS = -1.0;
			++BehaviourView.StirGlances;
		}
	}
	if (LookBlowDueS >= 0.0)
	{
		// (Decision 533: a lying body's look at its leg ends as it leaves the floor; the get-up's own looks are the upright rules'.)
		constexpr double LookLyingFrontZ = 0.3;
		const bool bMayLook = bLookBlowLying ? States.Now == ESandboxBodyState::Lying && TrunkForward().Z >= LookLyingFrontZ : CanLookAtBlow();
		if (!bMayLook || IsPosedFromOutside() || ElapsedS >= LookBlowUntilS || Tuning.Behaviour.LookAtBlow <= 0.5)
		{
			bLookBlowLying = false;
			LookBlowDueS = -1.0;
			LookBlowUntilS = -1.0;
			LookBlowNextDueS = -1.0;
		}
		else if (!bGazeSteered && ElapsedS >= LookBlowDueS)
		{
			// A later hit's look, due now: the head turns to it from where it looks.
			if (LookBlowNextDueS >= 0.0 && ElapsedS >= LookBlowNextDueS)
			{
				LookBlowPointCm = LookBlowNextCm;
				bLookBlowAtViewer = bLookBlowNextAtViewer;
				bLookBlowDown = bLookBlowNextDown;
				LookBlowNextDueS = -1.0;
				++BehaviourView.LookBlows;
				BehaviourView.LookDowns += bLookBlowDown ? 1 : 0;
			}
			// Counted once the head turns: a look the body falls before, or that the perceiving gaze has, is none.
			if (!bLookBlowMade)
			{
				bLookBlowMade = true;
				++BehaviourView.LookBlows;
				BehaviourView.LookDowns += bLookBlowDown ? 1 : 0;
				BehaviourView.LookDownsLying += bLookBlowLying ? 1 : 0;
			}
			FVector TargetCm = LookBlowPointCm;
			FVector ViewerCm;
			if (bLookBlowAtViewer && NearestViewer(Tuning.Behaviour.LookViewerCm, ViewerCm))
			{
				TargetCm = ViewerCm;
			}
			StepGazeToward(DeltaTime, TargetCm);
			bLookingAtBlow = true;
			// Measuring only: how far the head turned.
			BehaviourView.LookTurnMaxDeg = FMath::Max(BehaviourView.LookTurnMaxDeg, FMath::Sqrt(FMath::Square(GazeYawDeg) + FMath::Square(GazePitchDeg)));
		}
	}
	// R6 and R10 (behaviour.watch_lying; FR-48): a body that lies watches the player standing over it, after it has lain a moment.
	bool bWatching = false;
	if (!bLookingAtBlow && !bGazeSteered && Tuning.Behaviour.WatchLying > 0.5 && States.Now == ESandboxBodyState::Lying &&
		ElapsedS - States.EnteredS >= Tuning.Behaviour.WatchLyingAfterS && !IsPosedFromOutside())
	{
		FVector ViewerCm;
		if (NearestViewer(Tuning.Behaviour.WatchLyingCm, ViewerCm))
		{
			StepGazeToward(DeltaTime, ViewerCm);
			bWatching = true;
			BehaviourView.WatchTurnMaxDeg = FMath::Max(BehaviourView.WatchTurnMaxDeg, FMath::Sqrt(FMath::Square(GazeYawDeg) + FMath::Square(GazePitchDeg)));
		}
	}
	if (bWatching != bWatchingLying)
	{
		bWatchingLying = bWatching;
		BehaviourView.WatchLyingStarts += bWatching ? 1 : 0;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: %s the player while it lies at %.3f s"), bWatching ? TEXT("watches") : TEXT("stops watching"), ElapsedS);
	}
	// Audit 10 (life.idle_look): a calm body looks about while nothing else asks for its gaze.
	// Audit 10 (life.press_look): what presses the body without holding it (asked here, ahead of the look about: the two never
	// step the gaze in one tick, whatever the values).
	const bool bPressed = Tuning.Life.PressLook > 0.5 && Sense.Holds.IsEmpty() && SustainedContactN.Size() >= Tuning.Life.PressLookFromN;
	bool bIdleLooking = false;
	if (!bLookingAtBlow && !bWatching && !bGazeSteered && IdleLookUntilS >= 0.0 && Sense.Holds.IsEmpty() && !bPressed)
	{
		StepGazeToward(DeltaTime, IdleLookPointCm());
		bIdleLooking = true;
	}
	// Audit 10 (life.hold_look): held by a hand, a standing body looks at the hand and at whose it is, in turns. Not one that
	// staggers: pulled off its feet it has its steps to find, and the head's turn there cost the pulled body its balance
	// (grab_pull_standing fell in four runs of five with it, in one without).
	// Audit 10 (life.press_look): and at what presses it without holding it, the same way.
	if (bPressed && ElapsedS - FramePointS < PressFreshS)
	{
		PressLookCm = FramePointCm;
	}
	if (((Tuning.Life.HoldLook > 0.5 && !Sense.Holds.IsEmpty()) || bPressed) && States.Now == ESandboxBodyState::Standing && !IsPosedFromOutside())
	{
		if (HoldLookSinceS < 0.0)
		{
			HoldLookSinceS = ElapsedS;
			bHoldLookAtHand = false;
		}
		const double HeldS = ElapsedS - HoldLookSinceS - Tuning.Life.HoldLookDelayS;
		if (HeldS >= 0.0 && !bLookingAtBlow && !bGazeSteered)
		{
			const bool bAtHand = FMath::Fmod(HeldS, Tuning.Life.HoldLookS + Tuning.Life.HoldLookAwayS) < Tuning.Life.HoldLookS;
			if (bAtHand && !bHoldLookAtHand)
			{
				++BehaviourView.HoldLooks;
				BehaviourView.PressLooks += bPressed ? 1 : 0;
			}
			bHoldLookAtHand = bAtHand;
			// The hand that pulls hardest, or the place that is pressed.
			FVector AtCm = PressLookCm;
			if (!Sense.Holds.IsEmpty())
			{
				const FSandboxBodyHold* Strongest = &Sense.Holds[0];
				for (const FSandboxBodyHold& Hold : Sense.Holds)
				{
					Strongest = Hold.ForceN > Strongest->ForceN ? &Hold : Strongest;
				}
				AtCm = Strongest->PointCm;
			}
			FVector ViewerCm;
			if (bAtHand)
			{
				StepGazeToward(DeltaTime, AtCm);
				bIdleLooking = true;
			}
			else if (NearestViewer(Tuning.Behaviour.LookViewerCm, ViewerCm))
			{
				StepGazeToward(DeltaTime, ViewerCm);
				bIdleLooking = true;
			}
		}
	}
	else
	{
		HoldLookSinceS = -1.0;
		bHoldLookAtHand = false;
	}
	// Decision 448 (life.prone_turn): a body that has lain on its front a while turns its face to a side, at a pace of its own.
	bool bProneTurning = false;
	if (Tuning.Life.ProneTurn > 0.5 && !bIdleLooking && !bLookingAtBlow && !bWatching && !bGazeSteered && States.Now == ESandboxBodyState::Lying &&
		ElapsedS - States.EnteredS >= Tuning.Life.ProneTurnAfterS && !IsPosedFromOutside() && !bProtectPose && Sense.Holds.IsEmpty())
	{
		// Fixed: on its front, the trunk's front within about 37 degrees of straight down (as life.lie_rest's back, upside down), and,
		// once turned, kept to about 27 degrees further so that a body on the edge does not turn and return by turns (the review).
		constexpr double ProneZ = -0.6;
		constexpr double ProneKeepZ = -0.45;
		if (TrunkForward().Z <= (ProneTurnSide != 0 ? ProneKeepZ : ProneZ))
		{
			if (ProneTurnSide == 0)
			{
				// Fixed: a head already turned this far keeps its side.
				constexpr double TurnedDeg = 2.0;
				ProneTurnSide = GazeYawDeg > TurnedDeg ? 1 : GazeYawDeg < -TurnedDeg ? -1 : IdleDraw(FSandboxChance::EPurpose::ProneTurn, ProneTurnDraws) >= 0.5 ? 1 : -1;
				++BehaviourView.ProneTurns;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: at %.2f s the body on its front turns its face to the %s"), ElapsedS, ProneTurnSide > 0 ? TEXT("left") : TEXT("right"));
			}
			const double Goal = ProneTurnSide * Tuning.Life.ProneTurnYawDeg;
			const double Step = Tuning.Life.ProneTurnDps * DeltaTime;
			const double Next = GazeYawDeg + FMath::Clamp(Goal - GazeYawDeg, -Step, Step);
			StepGaze(DeltaTime, Next, 0.0);
			bProneTurning = true;
		}
	}
	if (States.Now != ESandboxBodyState::Lying)
	{
		ProneTurnSide = 0;
	}
	// A gaze switched off while the head is turned brings it back at the gaze's own pace, not at once and not never.
	if (!bProneTurning && !bIdleLooking && !bLookingAtBlow && !bWatching && (GazeYawDeg != 0.0 || GazePitchDeg != 0.0 || GazeYawRateDps != 0.0 || GazePitchRateDps != 0.0) && !bGazeSteered)
	{
		StepGaze(DeltaTime, 0.0, 0.0);
	}
	// What the body felt since the last tick: a hit may make it flinch, a held push makes it lean.
	FeelFrame(DeltaTime);
	// Decision 199 (reactions.hit_by_speed): the things near the body and how they move as the coming step begins (nothing at 0).
	if (Tuning.Reactions.HitBySpeed > 0.5)
	{
		SeeComingThings();
	}
	else if (ComingThings.Num() > 0 || ComingContacts.Num() > 0)
	{
		ComingThings.Reset();
		ComingContacts.Reset();
	}
	// R10's gate (behaviour.protect_held_leg): a leg struck waits in case a hand takes hold of it (nothing at all with the switch at 0).
	if (bLegCoverPending || (Tuning.Behaviour.Protect > 0.5 && Tuning.Behaviour.ProtectHeldLeg > 0.5))
	{
		UpdateHeldLegCover();
	}
	if (AnticipateDueS >= 0.0 || AnticipateFromS >= 0.0 || AnticipateWeight > 0.0 || !bAnticipationJudged || GuardSide >= 0)
	{
		UpdateAnticipation(DeltaTime);
	}
	// R5, C37 (behaviour.face_hold): nothing at all while no moderate blow to the face is due or held.
	if (FaceHoldDueS >= 0.0 || FaceHoldSide >= 0)
	{
		UpdateFaceHold(DeltaTime);
	}
	// Decision 501 (behaviour.face_hold_stoop): the trunk bent while the face hold's hand is on the face; nothing while none was.
	if (Tuning.Behaviour.FaceHoldStoop > 0.0 && (FaceHoldSide >= 0 || FaceHoldStoopShare > 0.0) && DeltaTime > 0.0)
	{
		const FSandboxBehaviourTuning& Life = Tuning.Behaviour;
		// (Only a body that stands or flinches and holds no belly: bent on a stagger's steps or on a doubling over it walked twice as
		// many steps, palm_face_then_belly 8 for 4.)
		const bool bStoop = FaceHoldSide >= 0 && bFaceHoldPlaced && !bBellyHoldOn &&
			(States.Now == ESandboxBodyState::Standing || States.Now == ESandboxBodyState::Flinch);
		FaceHoldStoopShare = bStoop ? (Life.FaceHoldStoopInS > 0.0 ? FMath::Min(FaceHoldStoopShare + DeltaTime / Life.FaceHoldStoopInS, 1.0) : 1.0)
			: (Life.FaceHoldStoopOutS > 0.0 ? FMath::Max(FaceHoldStoopShare - DeltaTime / Life.FaceHoldStoopOutS, 0.0) : 0.0);
	}
	// R5, C38 (behaviour.belly_hold): nothing at all while no doubling over has the hands at the belly.
	if (bBellyHoldOn)
	{
		UpdateBellyHold(DeltaTime);
	}
	// Audit 10 (life.hold_hand): nothing at all while the switch is 0 and no hand of it is out.
	if (Tuning.Life.HoldHand > 0.5 || HoldHandSide >= 0)
	{
		UpdateHoldHand(DeltaTime);
	}
	// Audit 10 (life.arm_pull): nothing at all while the switch is 0 and no arm is being let hang again.
	if (Tuning.Life.ArmPull > 0.5 || ArmPullShare[0] > 0.0 || ArmPullShare[1] > 0.0)
	{
		UpdateArmPull(DeltaTime);
	}
	// Audit 10 (life.hurt_leg): nothing at all while the switch is 0 and no hand of it is out.
	if (Tuning.Life.HurtLeg > 0.5 || HurtLegPalmSide >= 0)
	{
		UpdateHurtLeg(DeltaTime);
	}
	// Audit 10 (life.hurt_trunk): the same (and decision 517's lying hand).
	if (Tuning.Life.HurtTrunk > 0.5 || Tuning.Life.HurtTrunkLying > 0.5 || HurtTrunkPalmSide >= 0)
	{
		UpdateHurtTrunk(DeltaTime);
	}
	// The holds' hands being let go go with the chest until they are gone (nothing at all while none is).
	if (bHoldReleasing[0] || bHoldReleasing[1])
	{
		CarryHoldReleases();
	}
	// C38's strong half (behaviour.belly_curl): felled by a strong blow into the belly or the groin, the body curls up covering the struck
	// place as it comes to lie; a body that did not go down within belly_curl_wait_s forgets it.
	if (bBellyCurlPending)
	{
		if (States.Now == ESandboxBodyState::Lying && Tuning.Behaviour.Protect > 0.5)
		{
			bBellyCurlPending = false;
			++BehaviourView.BellyCurls;
			StartCover(BellyCurlPlace, BellyCurlNs, BellyCurlBone, 0.0);
		}
		else if (ElapsedS - BellyCurlS > Tuning.Behaviour.BellyCurlWaitS || States.Now == ESandboxBodyState::GetUp || Tuning.Behaviour.BellyCurl <= 0.5)
		{
			bBellyCurlPending = false;
		}
	}
	// L3, C44 (behaviour.knockdown_face): nothing at all while no knockdown waits for its face to be held or has it held.
	// L3, FR-62 (behaviour.fall_hurt): a head that meets the world fast in a fall is held once the body lies, as after a knockdown
	// (both palms on the face if it is free; otherwise, with behaviour.fall_hurt_side, one palm on a side or the back of the head
	// that a free hand can reach; the place that struck is often the one the head now lies on). Needs knockdown_face and palm_hold
	// too. Read only until then; nothing at all with fall_hurt at 0.
	// (Which arm carries the body, for the holds on the floor: read only, and only while one of them may ask.)
	if ((Tuning.Behaviour.KnockdownFace > 0.5 || Tuning.Behaviour.CoverPalms > 0.5) && Sense.SupportStepS > 0.0)
	{
		static const FName ArmParts[2][2] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")) }, { FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")) } };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			for (const FName& Each : ArmParts[Side])
			{
				const FSandboxSensedBody* Part = SenseBody(Each);
				if (Part && Sense.SupportImpulseNs.IsValidIndex(Part->InstanceBodyIndex) &&
					Sense.SupportImpulseNs[Part->InstanceBodyIndex].Size() / Sense.SupportStepS >= Tuning.Behaviour.PalmCarryN)
				{
					ArmCarriedS[Side] = ElapsedS;
				}
			}
		}
	}
	if (Tuning.Behaviour.FallHurt > 0.5 && Tuning.Behaviour.KnockdownFace > 0.5 && Tuning.Behaviour.PalmHold > 0.5)
	{
		const FSandboxSensedBody* HeadBody = SenseBody(Tuning.Rig.Head);
		if (HeadBody && HeadBody->IsValidBodyInstance())
		{
			const bool bOnWorld = Sense.SupportImpulseNs.IsValidIndex(HeadBody->InstanceBodyIndex) && !Sense.SupportImpulseNs[HeadBody->InstanceBodyIndex].IsZero();
			// How fast the head came at what it met: its velocity of the tick before, against the way the world pushes on it (the
			// whole speed counted a body that slid along a wall at 6 m/s as a head struck at 6).
			const double IntoMps = bOnWorld ? -FVector::DotProduct(HeadVelocityWasCmS, Sense.SupportImpulseNs[HeadBody->InstanceBodyIndex].GetSafeNormal()) * 0.01 : 0.0;
			// (Not while a hold already waits: each bounce would be counted as a fall and would move the time its wait is told from.)
			if (IsUpright())
			{
				bFallHurtSpent = false;
			}
			if (bOnWorld && !bHeadOnWorld && IntoMps >= Tuning.Behaviour.FallHurtFromMps && !bKnockFaceOn && !bKnockFacePending &&
				(States.Now == ESandboxBodyState::Falling || States.Now == ESandboxBodyState::Lying) && (Tuning.Behaviour.FallHurtSide <= 0.5 || !bFallHurtSpent))
			{
				bKnockFacePending = true;
				KnockFaceS = ElapsedS;
				bKnockByFall = true;
				KnockPushLocal = HeadBody->GetUnrealWorldTransform().InverseTransformVectorNoScale(Sense.SupportImpulseNs[HeadBody->InstanceBodyIndex].GetSafeNormal());
				++BehaviourView.FallHurts;
				BehaviourView.FallHurtMaxMps = FMath::Max(BehaviourView.FallHurtMaxMps, IntoMps);
				UE_LOG(LogSandbox, Display, TEXT("Body controller: its head met the world at %.2f m/s at %.3f s: it will hold it once it lies"), IntoMps, ElapsedS);
			}
			bHeadOnWorld = bOnWorld;
			HeadVelocityWasCmS = HeadBody->GetUnrealWorldVelocity();
		}
	}
	if (bKnockFacePending || bKnockFaceOn)
	{
		UpdateKnockdownFace(DeltaTime);
	}
	// L3: a palm being let go has its turn taken out before its arm is let go (nothing at all while none is).
	if (PalmRun[0].bLetting || PalmRun[1].bLetting)
	{
		UpdatePalmLetting(DeltaTime);
	}
	// L3, C43 (behaviour.cover_palms): nothing at all while no cover wants its palms or has them.
	if (bCoverPalmsWanted || bCoverPalmsOn)
	{
		UpdateCoverPalms(DeltaTime);
	}
	// R2, step 10 (getup.fit_free_z): which bodies touched the world in the last step, kept for the carry before the impulses are cleared.
	if (Tuning.GetUp.FitFreeZ > 0.5)
	{
		TouchedWorld.SetNum(Sense.SupportImpulseNs.Num());
		for (int32 Index = 0; Index < Sense.SupportImpulseNs.Num(); ++Index)
		{
			TouchedWorld[Index] = !Sense.SupportImpulseNs[Index].IsZero();
		}
	}
	for (FVector& Impulse : Sense.SupportImpulseNs)
	{
		Impulse = FVector::ZeroVector;
	}
	Sense.SupportStepS = DeltaTime;

	{
		SANDBOX_TIMED_SCOPE(ControlTargetCaches, BodyControls);
		Control->UpdateTargetCaches(DeltaTime);
	}
	// Decision 18 (getup.drag): a drag ends a get-up and keeps the next from beginning (read only of the holds; gives up at most).
	if (Tuning.GetUp.Drag > 0.5)
	{
		UpdateDrag(DeltaTime);
	}
	// R10, steps 4 and 5: fear, and a body that stays down or lowers itself while the player is near (nothing at all with fear, stay_down and protect at 0 and no fear or cover left over).
	if (Tuning.Behaviour.Fear > 0.5 || Tuning.Behaviour.StayDown > 0.5 || Tuning.Behaviour.Protect > 0.5 || FearLastS >= 0.0 || bProtectPose || ProtectShare > 0.0)
	{
		UpdateFear();
		UpdateStayDown(DeltaTime);
	}
	// R4, the legs (balance.led_from_n): nothing at all at 0.
	if (Tuning.Balance.LedFromN > 0.0 || LedSinceS >= 0.0)
	{
		UpdateLed();
	}
	// R4, the legs that follow a pull (balance.pull_walk): nothing at all at 0.
	if (Tuning.Balance.PullWalk > 0.5 || PullWalk.bActive || bOwnLead)
	{
		UpdatePullWalk(DeltaTime);
	}
	UpdateState(DeltaTime);
	UpdateHeld(DeltaTime);
	SenseFall();
	if (Tuning.FallAim.Blend > 0.5 || bFallBlending)
	{
		UpdateFallBlend(DeltaTime);
	}
	UpdateFallRun(DeltaTime);
	UpdateGetUp(DeltaTime);
	// Decision 202 (getup.table_palms): nothing at all while no palm lies on a tabletop or is being let go from one.
	if (TableRun.Any())
	{
		UpdateTablePalms(DeltaTime);
	}
	UpdateCarry(DeltaTime);
	// R10, step 3: who asks for which limb now, and who holds it.
	UpdateLimbClaims(DeltaTime);
	// R10, step 8's rest (behaviour.give_hand): a hand offered, reaching, taken, let go (nothing at all without one).
	if (Offer.bActive || OfferShare[0] > 0.0 || OfferShare[1] > 0.0 || bOfferReleasing[0] || bOfferReleasing[1])
	{
		UpdateOffer(DeltaTime);
	}
	// R10, step 7 (behaviour.struggle): dragged, it struggles by chance (nothing at all with the switch at 0 and no struggle left to end).
	if (Tuning.Behaviour.Struggle > 0.5 || StruggleRun.bActive || StruggleShare[0] > 0.0 || StruggleShare[1] > 0.0 || StruggleShare[2] > 0.0 ||
		StruggleShare[3] > 0.0 || bStruggleReleasing[0] || bStruggleReleasing[1] || bStruggleReleasing[2] || bStruggleReleasing[3])
	{
		UpdateStruggle(DeltaTime);
	}
	// R2, step 12 (getup.arm_answer): an arm held while getting up yields or is pulled in; and is let go once it is not.
	if (Tuning.GetUp.ArmAnswer > 0.5 || HeldArmAnswer[0] != 0 || HeldArmAnswer[1] != 0 || bHeldArmReleasing[0] || bHeldArmReleasing[1])
	{
		UpdateHeldArms(DeltaTime);
	}
	// The plank after a get-up, measured (read only): the same rule as while getting up, for 3 s after it ended standing.
	if (States.Now != ESandboxBodyState::GetUp && GetUpView.DurationS >= 0.0 && ElapsedS - (GetUpView.StartedS + GetUpView.DurationS) <= 3.0 &&
		IsPlank(Sense.Balance, WeightN))
	{
		GetUpView.PlankAfterS += DeltaTime;
	}
	{
		// L2 (balance.regroup_always, balance.follow_step): how hard the world holds the body besides the floor under its
		// feet, smoothed over a tenth of a second (OnBodyHit sums the frame).
		const double Follow = DeltaTime > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / 0.1) : 1.0;
		HeldByWorldN += ((DeltaTime > 0.0 ? HeldFrameNs / DeltaTime : 0.0) - HeldByWorldN) * Follow;
		HeldFrameNs = 0.0;
	}
	UpdateFollow(DeltaTime);
	if (PullFootSide >= 0)
	{
		UpdatePullFoot();
	}
	UpdateRegroup(DeltaTime);
	UpdateStep(DeltaTime);
	if (IsKneeGiving())
	{
		// L2 (reactions.knee_give): the leg that gives regains its strength every tick.
		PushTuningToControls();
	}
	else if (IsLyingFlinching())
	{
		// L4, on the floor (reactions.lying_flinch): the struck group regains its strength every tick, and once more after.
		PushTuningToControls();
	}
	else if (IsPalmArmStrong())
	{
		// L3 (behaviour.palm_arm_strength): the arm that lays its palm gains and loses its strength with the hold's weight, every
		// tick, and once more after it has gone, so that the muscles are handed their own strength again.
		bPalmArmWasStrong = PalmRun[0].bPlaced || PalmRun[1].bPlaced || bPalmAimCarried[0] || bPalmAimCarried[1];
		PushTuningToControls();
	}
	else if (TableRun.bPlaced[0] || TableRun.bPlaced[1] || TableRun.bReleasing[0] || TableRun.bReleasing[1] || bTableArmWasStrong)
	{
		// Decision 202: the arms whose palms lie on the tabletop gain and lose their strength with the palm's weight, and once more after.
		bTableArmWasStrong = TableRun.bPlaced[0] || TableRun.bPlaced[1] || TableRun.bReleasing[0] || TableRun.bReleasing[1];
		PushTuningToControls();
	}
	UpdateStrengthEases();
	if (Tuning.FallAim.Aim > 0.5 || bFallAiming)
	{
		UpdateFallAim(DeltaTime);
	}
	UpdateTone(DeltaTime);
	UpdateWeight(DeltaTime);
	UpdateShift(DeltaTime);
	UpdateLowering(DeltaTime);
	UpdateIdle(DeltaTime);
	UpdateStir(DeltaTime);
	UpdateHeadLevel(DeltaTime);
	UpdateIdleLife(DeltaTime);
	UpdateVariation(DeltaTime);
	UpdateLieRest(DeltaTime);
	// life.supine_arms: a body that lies on its back lets its arms down at once; kept through a get-up begun from it.
	if (Tuning.Life.SupineArms > 0.5 || bSupineArms)
	{
		// Fixed, as life.lie_rest reads it: on its back within about 37 degrees of straight up; off it under about 17 degrees.
		constexpr double FlatZ = 0.6;
		constexpr double TurnedZ = 0.3;
		const double FrontZ = TrunkForward().Z;
		// Decision 486: and while no other use has the arms, as life.lie_rest waits (a cover, a palm on the body or being let go, the
		// knockdown's on the face among them and one still to come, a hand offered): each has its own pose, and the fall's is under it as before.
		const bool bArmsFree = !bProtectPose && ProtectShare <= 0.0 && !Offer.bActive && !PalmRun[0].bOn && !PalmRun[1].bOn &&
			!PalmRun[0].bLetting && !PalmRun[1].bLetting && FaceHoldSide < 0 && !bKnockFacePending;
		bSupineArmsTaken = !bArmsFree;
		const bool bOn = Tuning.Life.SupineArms > 0.5 &&
			((States.Now == ESandboxBodyState::Lying && bArmsFree && FrontZ >= (bSupineArms ? TurnedZ : FlatZ)) ||
				(States.Now == ESandboxBodyState::GetUp && bSupineArms));
		if (bOn != bSupineArms)
		{
			bSupineArms = bOn;
			SupineArmsSinceS = bOn && States.Now == ESandboxBodyState::Lying ? ElapsedS : SupineArmsSinceS;
			// Eased in, and out for a body that turned off its back; a body that fell again takes its fall's pose as a fall does; one
			// that stands has its stance already (the arms are only for a body that is down).
			if ((States.Now == ESandboxBodyState::Lying || States.Now == ESandboxBodyState::GetUp) && !bProtectPose)
			{
				PoseBlendOverrideS = Tuning.Life.LieRestBlendS;
				ApplyPose();
				PoseBlendOverrideS = -1.0;
			}
			else if (States.Now == ESandboxBodyState::Falling)
			{
				ApplyPose();
			}
		}
	}
	// Decision 486: the arms let down by muscles of their own while the body lies, in by their share, then the lying body's own again.
	if (bSupineArms || SupineArmsShare > 0.0)
	{
		const double Goal = bSupineArms && States.Now == ESandboxBodyState::Lying && SupineArmsSinceS >= 0.0 &&
			ElapsedS - SupineArmsSinceS < Tuning.Life.LieRestBlendS + Tuning.Life.SupineArmsHoldS ? 1.0 : 0.0;
		const double Step = Tuning.Life.LieRestBlendS > 0.0 ? DeltaTime / Tuning.Life.LieRestBlendS : 1.0;
		// (Decision 493, life.supine_arms_yield: taken by a cover, a palm or an offered hand, at once.)
		const bool bYield = Tuning.Life.SupineArmsYield > 0.5 && bSupineArmsTaken;
		const double Share = States.Now != ESandboxBodyState::Lying || bYield ? 0.0
			: Goal > SupineArmsShare ? FMath::Min(SupineArmsShare + Step, 1.0) : FMath::Max(SupineArmsShare - Step, 0.0);
		if (Share != SupineArmsShare)
		{
			SupineArmsShare = Share;
			PushTuningToControls();
		}
	}
	BehaviourView.bArmsSettlingNow = SupineArmsShare > 0.0;
	// Decision 449 (life.prone_legs): a body come down on its front, falling or lying, lets its fall's hips and knees down at once.
	if (Tuning.Life.ProneLegs > 0.5 || bProneLegsDown)
	{
		// Fixed: on its front, the trunk's front within about 37 degrees of straight down (as life.prone_turn): in a fall, landed;
		// once let down, kept to about 27 degrees further, so that a body on the edge does not change its legs by turns (the review).
		constexpr double ProneZ = -0.6;
		constexpr double ProneKeepZ = -0.45;
		// 2: only once the body lies, not in its fall's last moments. Switched off live: the fall's legs again.
		const bool bDown = Tuning.Life.ProneLegs > 0.5 &&
			((States.Now == ESandboxBodyState::Falling && Tuning.Life.ProneLegs < 1.5) || States.Now == ESandboxBodyState::Lying) &&
			TrunkForward().Z <= (bProneLegsDown ? ProneKeepZ : ProneZ);
		if (bDown != bProneLegsDown)
		{
			bProneLegsDown = bDown;
			// Decision 482 (behaviour.cover_prone_legs): a body that covers itself changes its cover's legs with this too, and they come
			// over the cover's own blend, as the cover does (a fresh reader of 8 December: over the fall's 0.15 s the thighs' targets went
			// 40 degrees and the knees' 55 in that time).
			const bool bCoverLegs = bProtectPose && Tuning.Behaviour.CoverProneLegs > 0.0;
			if (bCoverLegs)
			{
				PoseBlendOverrideS = Tuning.Behaviour.ProtectBlendS;
			}
			ApplyPose();
			if (bCoverLegs)
			{
				PoseBlendOverrideS = -1.0;
			}
		}
	}
	UpdateStrategies(DeltaTime);
	UpdatePlacements(DeltaTime);
	UpdateStumble();
	UpdateClipPose(DeltaTime);
	UpdatePoseTurns();
	UpdateAssistLoad();
	{
		SANDBOX_TIMED_SCOPE(ControlUpdate, BodyControls);
		Control->UpdateControls(DeltaTime);
	}

	// Advanced last: during a tick this is the time at which the coming physics step begins.
	ElapsedS += DeltaTime;
}

double USandboxBodyController::DecisionMarginCm() const
{
	if (!Sense.Balance.bValid)
	{
		return 0.0;
	}
	// The support a decision is made on: every foot the floor touches, whatever its load, and those it touched
	// until a moment ago. A foot that carries less than the standing threshold (balance.foot_contact_min_n)
	// is still under the body and takes weight the moment the body sways onto it; a foot knocked off the floor
	// comes back down by itself, where it is, within balance.lift_grace_s. Only a foot that has been off the
	// floor longer no longer counts. (AirS is kept by FollowSupport, which runs first.)
	TArray<FName, TInlineAllocator<2>> Planted;
	for (const FAssist& Assist : Assists)
	{
		// A foot the pose holds where it was set down after a step is support too: if the body leans off it and
		// it loses the floor for a moment, the leg still puts it there.
		const bool bHeld = Assist.Side >= 0 && Placement[Assist.Side].Mode == EPlacement::Planted;
		if (Assist.Slot == EAssistSlot::Feet && (Assist.AirS < Tuning.Balance.LiftGraceS - KINDA_SMALL_NUMBER || bHeld))
		{
			Planted.Add(Assist.Bone);
		}
	}
	// Under a held push the centre of pressure has to be F h / (m g) further along the force than the capture
	// point alone says: that is the point that must stay inside the support.
	const FVector2D Shift = WeightN > 0.0 ? SustainedMomentNCm / WeightN : FVector2D::ZeroVector;
	const FVector2D Point = Sense.Balance.CapturePoint + Shift;
	// While a foot swings, the support is the one the step will give: the stance sole and the swinging sole at
	// its target.
	if (Swing.bActive)
	{
		TArray<FVector2D> Planned;
		PlannedSupport(Planned);
		if (Planned.Num() > 0)
		{
			return FSandboxBodyProbe::MarginInsidePolygon(Planned, Point);
		}
	}
	// A foot just set down is support with its whole sole, flat where it landed, while it settles (balance.step_settle_s):
	// it comes down on its heel or edge, and the few centimetres of sole that touch at first put a capture point that the
	// step had caught with 10 cm to spare 4 cm outside, and a second step followed.
	if (LandedSoleUntilS > ElapsedS && LandedSole.Num() > 0 && LandedSoleSide >= 0)
	{
		TArray<FVector2D> Points = LandedSole;
		TArray<FName, TInlineAllocator<2>> Others = Planted;
		Others.Remove(FootBoneName[LandedSoleSide]);
		if (Others.Num() > 0)
		{
			TArray<FVector2D> OtherSoles;
			FSandboxBodyProbe::SupportPolygon(Mesh, Others, Tuning.Balance.SoleToleranceCm, OtherSoles);
			Points.Append(OtherSoles);
		}
		TArray<FVector2D> Hull;
		FSandboxBodyProbe::ConvexHull2D(Points, Hull);
		if (Hull.Num() > 0)
		{
			return FSandboxBodyProbe::MarginInsidePolygon(Hull, Point);
		}
	}
	// The whole sole of every such foot, also the part that is off the floor: a body that rises on its toes or rocks
	// back on its heels still has its feet under it, and the rest of the sole comes down the moment the body goes
	// that way. (Judged against the part that touched, a body thrown onto its toes by a blow on the back of the head
	// had its capture point "4.7 cm outside the support", under its own raised heels, and stepped back twice.)
	if (Planted.Num() > 0)
	{
		TArray<FVector2D> Polygon;
		FSandboxBodyProbe::SupportPolygon(Mesh, Planted, WholeSoleToleranceCm, Polygon);
		if (Polygon.Num() > 0)
		{
			return FSandboxBodyProbe::MarginInsidePolygon(Polygon, Point);
		}
	}
	// No foot stands this instant (both lifted by a blow, or one frame without load): judged against where
	// the body stood last.
	return LastSupportPolygon.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(LastSupportPolygon, Point) : 0.0;
}

void USandboxBodyController::SupportFrame(FVector& OutLocation, FQuat& OutRotation) const
{
	FVector Sum = FVector::ZeroVector;
	double YawSum = 0.0;
	double FirstYaw = 0.0;
	int32 Feet = 0;
	for (const FAssist& Assist : Assists)
	{
		if (Assist.Slot != EAssistSlot::Feet)
		{
			continue;
		}
		Sum += Assist.Target.GetLocation();
		// The foot's turn about the vertical since Start, from -180 to 180 degrees. A body turned about half round has one foot
		// on each side of that seam (175 and -175): each later foot is taken on the first one's side of it, or the mean would
		// be 0 and the support frame turned half round from the feet (found on 27 November 2026: a body that got up facing
		// away from where it started had its feet 65 cm from their stance, stepped to close them and fell).
		FQuat Tilt, Twist;
		(Assist.Target.GetRotation() * Assist.StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Twist);
		const double Yaw = Twist.GetTwistAngle(FVector::UpVector);
		if (Feet == 0)
		{
			FirstYaw = Yaw;
		}
		YawSum += FSandboxBodyProbe::OnSideOf(Yaw, FirstYaw);
		++Feet;
	}
	OutLocation = Feet > 0 ? Sum / Feet : FVector::ZeroVector;
	OutRotation = Feet > 0 ? FQuat(FVector::UpVector, YawSum / Feet) : FQuat::Identity;
}

FTransform USandboxBodyController::AssistGoal(const FAssist& Assist) const
{
	if (Assist.AppliedLeanCm.IsZero())
	{
		return Assist.Target;
	}
	FTransform Goal = Assist.Target;
	Goal.AddToTranslation(FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0));
	return Goal;
}

void USandboxBodyController::SetAssistTarget(const FAssist& Assist)
{
	const FTransform Goal = AssistGoal(Assist);
	FPhysicsControlTarget Target;
	Target.TargetPosition = Goal.GetLocation();
	Target.TargetOrientation = Goal.Rotator();
	Target.bApplyControlPointToTarget = true;
	Control->SetControlTarget(Assist.Control, Target);
}

void USandboxBodyController::CarrySupport(double DeltaTime)
{
	// What carried the feet in the step that has just ended, its velocity weighted by how hard each foot was pushed up.
	const FVector2D Now = SupportVelocityWeight > 0.0 ? SupportVelocitySum / SupportVelocityWeight : FVector2D::ZeroVector;
	SupportVelocitySum = FVector2D::ZeroVector;
	SupportVelocityWeight = 0.0;
	constexpr double StillCmS = 2.0;
	const FVector2D Wanted = Now.Size() > StillCmS ? Now : FVector2D::ZeroVector;
	if (Wanted.IsZero() && SupportVelocityCmS.Size() < 0.5)
	{
		SupportVelocityCmS = FVector2D::ZeroVector;
		return;
	}
	SupportVelocityCmS += (Wanted - SupportVelocityCmS) * FMath::Min(DeltaTime / 0.05, 1.0);
	if (!IsUpright())
	{
		return;
	}
	const FVector Shift(SupportVelocityCmS * DeltaTime, 0.0);
	for (FAssist& Assist : Assists)
	{
		Assist.Target.AddToTranslation(Shift);
		Assist.FollowFrom.AddToTranslation(Shift);
		Assist.FollowTo.AddToTranslation(Shift);
		SetAssistTarget(Assist);
	}
	for (FFootPlacement& Foot : Placement)
	{
		Foot.Point += Shift;
		Foot.GlideFrom += Shift;
		Foot.LastFrame.AddToTranslation(Shift);
		Foot.FromTransform.AddToTranslation(Shift);
	}
	if (Swing.bActive)
	{
		Swing.From += Shift;
		Swing.Target += Shift;
		Swing.Point += Shift;
		Swing.PassPoint += FVector2D(Shift);
		for (TArray<FVector2D>* Sole : { &Swing.TargetSole, &Swing.LiftSole })
		{
			for (FVector2D& Each : *Sole)
			{
				Each += FVector2D(Shift);
			}
		}
	}
	// The sole a foot landed on stands for that foot's support until LandedSoleUntilS, read when no swing is under way: it rides on
	// the support then too, not only during a swing (decision 258; a sole left behind put the support where the foot no longer was).
	if (Swing.bActive || LandedSoleUntilS > ElapsedS)
	{
		for (FVector2D& Each : LandedSole)
		{
			Each += FVector2D(Shift);
		}
	}
	for (FVector2D& Each : LastSupportPolygon)
	{
		Each += FVector2D(Shift);
	}
	RegroupPoint += FVector2D(Shift);
}

void USandboxBodyController::FollowSupport(double DeltaTime)
{
	SANDBOX_SCOPE(FollowSupport);
	CarrySupport(DeltaTime);
	// Only an upright body plants its feet; a falling or lying one has no assist to move.
	const bool bUpright = IsUpright();
	bool bSupportMoved = false;
	for (FAssist& Assist : Assists)
	{
		if (Assist.Slot != EAssistSlot::Feet || !Sense.Balance.bValid)
		{
			continue;
		}
		// In the air is untouched by the floor: a foot that carries less than the standing threshold but still
		// rests on the floor is not in the air, and takes weight again the moment the body sways onto it.
		const bool bStanding = Assist.Side >= 0 && Sense.Balance.FootForceN[Assist.Side] > 0.0;
		if (!bStanding)
		{
			Assist.AirS += DeltaTime;
		}
		else
		{
			// Landed after a real lift, not a frame without load: the foot is planted where it is now.
			if (!Assist.bStanding && Assist.AirS >= Tuning.Balance.ReplantAirS - KINDA_SMALL_NUMBER && bUpright)
			{
				const FSandboxSensedBody* Foot = SenseBody(Assist.Bone);
				if (Foot && Foot->IsValidBodyInstance())
				{
					// Flat on the floor: a foot that came down on its toe was planted 4 cm up and tilted, and the
					// next step of it was aimed that high and never reached the floor.
					Assist.Target = FlatFootTransform(Assist);
					SetAssistTarget(Assist);
					bSupportMoved = true;
					++ReplantCount;
				}
			}
			Assist.AirS = 0.0;
		}
		Assist.bStanding = bStanding;
	}

	if (bSupportMoved)
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		SupportFrame(SupportLocation, SupportRotation);
		for (FAssist& Assist : Assists)
		{
			if (Assist.Slot == EAssistSlot::Feet)
			{
				continue;
			}
			Assist.FollowFrom = Assist.Target;
			Assist.FollowTo = FTransform((SupportRotation * Assist.SupportRotation).GetNormalized(), SupportLocation + SupportRotation.RotateVector(Assist.SupportLocation));
			// In a stagger the anchors set the legs' frames only, and a step has just carried the body: the glide starts
			// over the body, not at the old support. (From the old support, the planted legs pulled the body back
			// toward it, 40% of the way, and a 30 N*s push caught by a step with 10 cm to spare rebounded out of the
			// other side of the new support and took a second step.) The legs' frames go over smoothly (UpdateStep).
			const FSandboxSensedBody* Body = States.Now == ESandboxBodyState::Stagger ? SenseBody(Assist.Bone) : nullptr;
			if (Body && Body->IsValidBodyInstance())
			{
				const FVector At = Body->GetUnrealWorldTransform().GetLocation() - FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0);
				Assist.FollowFrom.SetLocation(FVector(At.X, At.Y, Assist.FollowTo.GetLocation().Z));
			}
			Assist.FollowElapsedS = 0.0;
			Assist.FollowS = GlideSeconds(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation());
		}
	}

	// The anchors on their way to a new support, eased in and out like a pose.
	for (FAssist& Assist : Assists)
	{
		if (Assist.FollowElapsedS < 0.0)
		{
			continue;
		}
		Assist.FollowElapsedS += DeltaTime;
		const double FollowS = Assist.FollowS;
		if (FollowS <= 0.0 || Assist.FollowElapsedS >= FollowS)
		{
			Assist.Target = Assist.FollowTo;
			Assist.FollowElapsedS = -1.0;
		}
		else
		{
			const double Weight = FMath::SmoothStep(0.0, 1.0, Assist.FollowElapsedS / FollowS);
			Assist.Target = FTransform(
				FQuat::Slerp(Assist.FollowFrom.GetRotation(), Assist.FollowTo.GetRotation(), Weight).GetNormalized(),
				FMath::Lerp(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation(), Weight));
		}
		SetAssistTarget(Assist);
	}
}

const TArray<FSandboxSensedBody>& USandboxBodyController::SensedBodies() const
{
	// Outside the tick: every body as it is now.
	if (!bSensing && Mesh)
	{
		Sense.Bodies.SetNum(Mesh->Bodies.Num());
		for (int32 Index = 0; Index < Mesh->Bodies.Num(); ++Index)
		{
			if (const FBodyInstance* Body = Mesh->Bodies[Index])
			{
				Sense.Bodies[Index].Sample(*Body);
			}
			else
			{
				Sense.Bodies[Index] = FSandboxSensedBody();
			}
		}
	}
	return Sense.Bodies;
}

const FSandboxSensedBody* USandboxBodyController::SenseBody(FName Bone) const
{
	const FBodyInstance* Body = Mesh ? Mesh->GetBodyInstance(Bone) : nullptr;
	if (!Body)
	{
		return nullptr;
	}
	const int32 Index = Body->InstanceBodyIndex;
	if (bSensing && Sense.Bodies.IsValidIndex(Index))
	{
		return &Sense.Bodies[Index];
	}
	// Outside the tick: the body as it is now (an array made at Start, so that a slot handed out stays where it is).
	if (!Sense.Bodies.IsValidIndex(Index))
	{
		Sense.Bodies.SetNum(FMath::Max(Index + 1, Mesh->Bodies.Num()));
	}
	Sense.Bodies[Index].Sample(*Body);
	return &Sense.Bodies[Index];
}

void USandboxBodyController::MeasureBalance(FSandboxBalanceView& OutView) const
{
	SANDBOX_SCOPE(MeasureBalance);
	OutView = FSandboxBalanceView();
	// Before the first step under the controller no contact has been reported: nothing is known yet.
	if (!bStarted || !Mesh || Sense.SupportStepS <= 0.0)
	{
		return;
	}

	TArray<FSandboxBodySample> Bodies;
	FSandboxBodyProbe::SampleBodies(Mesh, Bodies);
	OutView.CenterOfMass = FSandboxBodyProbe::CenterOfMass(Bodies);
	OutView.Velocity = FSandboxBodyProbe::CenterOfMassVelocity(Bodies);

	// A foot stands when the floor pushed up on it hard enough over the last step.
	const FName Feet[2] = { Tuning.Rig.FootLeft, Tuning.Rig.FootRight };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Foot = SenseBody(Feet[Side]);
		if (Foot && Sense.SupportImpulseNs.IsValidIndex(Foot->InstanceBodyIndex))
		{
			double PushNs = Sense.SupportImpulseNs[Foot->InstanceBodyIndex].Z;
			if (!ToeBoneName[Side].IsNone())
			{
				const FSandboxSensedBody* Toes = SenseBody(ToeBoneName[Side]);
				PushNs += Toes && Sense.SupportImpulseNs.IsValidIndex(Toes->InstanceBodyIndex) ? Sense.SupportImpulseNs[Toes->InstanceBodyIndex].Z : 0.0;
			}
			OutView.FootForceN[Side] = PushNs / Sense.SupportStepS;
			if (OutView.FootForceN[Side] >= Tuning.Balance.FootContactMinN)
			{
				OutView.StandingFeet.Add(Feet[Side]);
			}
		}
	}

	const double SoleHeightCm = FSandboxBodyProbe::SupportPolygon(Mesh, OutView.StandingFeet, Tuning.Balance.SoleToleranceCm, OutView.SupportPolygon);
	OutView.SupportHeightCm = OutView.IsSupported() ? SoleHeightCm : LastSupportHeightCm;
	// The velocity that counts is the one over what carries the body (0 over a floor that is still).
	OutView.Velocity -= FVector(SupportVelocityCmS, 0.0);
	OutView.CapturePoint = FSandboxBodyProbe::CapturePoint(OutView.CenterOfMass, OutView.Velocity, OutView.CenterOfMass.Z - OutView.SupportHeightCm, GravityCmS2);
	// R4 (balance.capture_spin_per_s): the capture point of a turning body, moved by where the floor's push would take its spin away.
	if (Tuning.Balance.CaptureSpinPerS > 0.0)
	{
		double MassKg = 0.0;
		for (const FSandboxBodySample& Sample : Bodies)
		{
			MassKg += Sample.MassKg;
		}
		if (MassKg > 0.0 && GravityCmS2 > 0.0)
		{
			const FVector Spin = FSandboxBodyProbe::CentroidalAngularMomentum(Bodies, OutView.CenterOfMass, OutView.Velocity + FVector(SupportVelocityCmS, 0.0));
			const double Sign = Tuning.Balance.CaptureSpinFlip > 0.5 ? -1.0 : 1.0;
			OutView.CapturePoint += FVector2D(Spin.Y, -Spin.X) * (Sign * Tuning.Balance.CaptureSpinPerS / (MassKg * GravityCmS2));
		}
	}
	if (OutView.IsSupported())
	{
		OutView.CenterOfMassMarginCm = FSandboxBodyProbe::MarginInsidePolygon(OutView.SupportPolygon, FVector2D(OutView.CenterOfMass.X, OutView.CenterOfMass.Y));
		OutView.CaptureMarginCm = FSandboxBodyProbe::MarginInsidePolygon(OutView.SupportPolygon, OutView.CapturePoint);
	}
	OutView.bValid = true;
}

void USandboxBodyController::GetControlView(FSandboxBodyControlView& OutView) const
{
	OutView.Muscles.Reset();
	OutView.Assists.Reset();
	// Physics Control has cached a target pose only once it has been updated.
	if (!bStarted || !Control || !Mesh || ElapsedS <= 0.0)
	{
		return;
	}

	for (const FMuscle& Muscle : Muscles)
	{
		const FSandboxSensedBody* Parent = SenseBody(Muscle.ParentBone);
		const FSandboxSensedBody* Child = SenseBody(Muscle.ChildBone);
		if (!Parent || !Child || !Parent->IsValidBodyInstance() || !Child->IsValidBodyInstance())
		{
			continue;
		}
		// The muscle holds the child's orientation relative to the parent as it is in the cached target
		// pose. Carried over to where the parent body really is, that is where the child should point.
		const FQuat CachedParent = Control->GetCachedBoneTransform(Mesh, Muscle.ParentBone).GetRotation();
		const FQuat CachedChild = Control->GetCachedBoneTransform(Mesh, Muscle.ChildBone).GetRotation();
		const FQuat Relative = CachedParent.Inverse() * CachedChild;

		FSandboxMuscleView& View = OutView.Muscles.AddDefaulted_GetRef();
		View.ParentBone = Muscle.ParentBone;
		View.ChildBone = Muscle.ChildBone;
		View.Group = Muscle.Group;
		View.Strength = MuscleScale(Muscle.Group);
		View.bDriven = Tuning.Muscle(Muscle.Group).StiffnessNmPerRad > 0.0;
		View.TargetRotation = (Parent->GetUnrealWorldTransform().GetRotation() * Relative).GetNormalized();
		View.ErrorRad = View.TargetRotation.AngularDistance(Child->GetUnrealWorldTransform().GetRotation());
		View.TargetOffsetRad = Relative.AngularDistance(Muscle.ReferenceRelative);
		View.TargetRelative = Relative;
		View.StiffnessNmPerRad = Muscle.StiffnessNmPerRad;
		View.DampingNmsPerRad = Muscle.DampingNmsPerRad;
		View.MaxTorqueNm = Muscle.MaxTorqueNm;
		View.PoseVelocityShare = Muscle.PoseVelocityShare;
	}

	for (const FAssist& Assist : Assists)
	{
		// Active as the springs are handed to the solver in this state (PushTuningToControls): getting up, the old assist is 0 and
		// the carry pulls instead.
		FSandboxAssistTuning Slot = AssistTuning(Assist.Slot);
		if (IsSwingFoot(Assist))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
		}
		if (IsClipLedAssistOff())
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		const double Share = AssistStateEase() * WorldShareOf(Assist.Slot);
		FSandboxAssistView& View = OutView.Assists.AddDefaulted_GetRef();
		View.Bone = Assist.Bone;
		View.Target = AssistGoal(Assist);
		View.bActive = Share > 0.0 && (Slot.HorizontalNPerM > 0.0 || Slot.VerticalNPerM > 0.0 || Slot.AngularNmPerRad > 0.0);
	}

	OutView.Carry.Reset();
	if (Carry.GetShare() > 0.0)
	{
		const FSandboxCarrySettings Settings = CarrySettings();
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			FSandboxCarryView View;
			View.Bone = Carry.BoneAt(Index);
			if (Carry.ComOf(Index, View.TargetComCm, View.ComCm))
			{
				View.ForceN = Carry.ForceOn(Index, Settings, Carry.GetShare());
				OutView.Carry.Add(View);
			}
		}
	}
}

void USandboxBodyController::UpdateAssistLoad()
{
	SANDBOX_SCOPE(UpdateAssistLoad);
	// The solver does not report drive forces, so the load is rebuilt from the spring law: stiffness times
	// error minus damping times velocity, for the state at the start of this step. The solver integrates
	// the springs implicitly, so this is a close estimate rather than a reading.
	double ForceN = 0.0;
	double TorqueNm = 0.0;
	double HorizontalN[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	double VerticalN[FSandboxAssistLoad::SlotCount] = { 0.0, 0.0, 0.0, 0.0 };
	// The same forces body by body, for control.authority (decision 15): read only.
	Authority.Entries.Reset();
	for (const FAssist& Assist : Assists)
	{
		const FSandboxSensedBody* Body = SenseBody(Assist.Bone);
		if (!Body || !Body->IsValidBodyInstance())
		{
			continue;
		}
		FSandboxAssistTuning Slot = AssistTuning(Assist.Slot);
		FTransform Goal = AssistGoal(Assist);
		FVector GoalVelocityMps = FVector::ZeroVector;
		if (IsSwingFoot(Assist))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Goal.SetLocation(Swing.Point);
			GoalVelocityMps = Swing.VelocityCmS * 0.01;
		}

		// Centimetres to metres.
		const FVector TargetCom = Goal.TransformPositionNoScale(Body->GetMassSpaceLocal().GetLocation());
		const FVector ErrorM = (TargetCom - Body->GetCOMPosition()) * 0.01;
		const FVector VelocityMps = Body->GetUnrealWorldVelocity() * 0.01 - GoalVelocityMps;
		if (States.Now == ESandboxBodyState::GetUp)
		{
			const double Ease = AssistStateEase();
			Slot.HorizontalNPerM *= Ease;
			Slot.VerticalNPerM *= Ease;
			Slot.AngularNmPerRad *= Ease;
		}
		{
			const double WorldShare = WorldShareOf(Assist.Slot);
			Slot.HorizontalNPerM *= WorldShare;
			Slot.VerticalNPerM *= WorldShare;
			Slot.AngularNmPerRad *= WorldShare;
		}
		const FVector Stiffness(Slot.HorizontalNPerM, Slot.HorizontalNPerM, Slot.VerticalNPerM);
		FVector CommandN = Stiffness * (ErrorM - VelocityMps * Slot.DampingS);
		if (Slot.MaxForceN > 0.0)
		{
			// The engine caps a drive's force axis by axis.
			CommandN = CommandN.BoundToCube(Slot.MaxForceN);
		}
		ForceN += CommandN.Size();
		const int32 SlotIndex = static_cast<int32>(Assist.Slot);
		HorizontalN[SlotIndex] += CommandN.Size2D();
		VerticalN[SlotIndex] += FMath::Abs(CommandN.Z);

		const FQuat Delta = (Assist.Target.GetRotation() * Body->GetUnrealWorldTransform().GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity);
		const FVector ErrorRad = Delta.ToRotationVector();
		const double SlotTorqueNm = Slot.AngularNmPerRad * (ErrorRad - Body->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS).Size();
		TorqueNm += Slot.MaxTorqueNm > 0.0 ? FMath::Min(SlotTorqueNm, Slot.MaxTorqueNm) : SlotTorqueNm;

		FVector EntryTorqueNm = Slot.AngularNmPerRad * (ErrorRad - Body->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS);
		if (Slot.MaxTorqueNm > 0.0)
		{
			EntryTorqueNm = EntryTorqueNm.GetClampedToMaxSize(Slot.MaxTorqueNm);
		}
		if (!CommandN.IsNearlyZero(1.0e-9) || !EntryTorqueNm.IsNearlyZero(1.0e-9))
		{
			FSandboxAuthorityEntry& Entry = Authority.Entries.AddDefaulted_GetRef();
			Entry.Bone = Assist.Bone;
			Entry.Source = FSandboxAuthorityEntry::ESource::Assist;
			Entry.ForceN = CommandN;
			Entry.TorqueNm = EntryTorqueNm;
		}
	}

	// What the carry asks of the world is assist like any other.
	if (Carry.GetShare() > 0.0)
	{
		const FSandboxCarrySettings Settings = CarrySettings();
		ForceN += Carry.LoadN(Settings, Carry.GetShare());
		for (int32 Index = 0; Index < Carry.Num(); ++Index)
		{
			const FVector CarryN = Carry.ForceOn(Index, Settings, Carry.GetShare());
			const FVector CarryNm = Carry.TorqueOn(Index, Settings, Carry.GetShare());
			if (!CarryN.IsNearlyZero(1.0e-9) || !CarryNm.IsNearlyZero(1.0e-9))
			{
				FSandboxAuthorityEntry& Entry = Authority.Entries.AddDefaulted_GetRef();
				Entry.Bone = Carry.BoneAt(Index);
				Entry.Source = FSandboxAuthorityEntry::ESource::Carry;
				Entry.ForceN = CarryN;
				Entry.TorqueNm = CarryNm;
			}
		}
	}
	AssistLoad.ForceShare = WeightN > 0.0 ? ForceN / WeightN : 0.0;
	AssistLoad.TorqueShare = WeightN > 0.0 ? TorqueNm / (WeightN * StandingComHeightM) : 0.0;
	for (int32 SlotIndex = 0; SlotIndex < FSandboxAssistLoad::SlotCount; ++SlotIndex)
	{
		AssistLoad.HorizontalShare[SlotIndex] = WeightN > 0.0 ? HorizontalN[SlotIndex] / WeightN : 0.0;
		AssistLoad.VerticalShare[SlotIndex] = WeightN > 0.0 ? VerticalN[SlotIndex] / WeightN : 0.0;
	}
}

const TCHAR* FSandboxAssistLoad::SlotName(int32 Slot)
{
	switch (Slot)
	{
	case 1: return TEXT("chest");
	case 2: return TEXT("head");
	case 3: return TEXT("feet");
	default: return TEXT("pelvis");
	}
}
