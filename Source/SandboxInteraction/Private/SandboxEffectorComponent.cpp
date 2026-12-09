#include "SandboxEffectorComponent.h"

#include "CollisionShape.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Physics/Experimental/PhysInterface_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#if WITH_EDITORONLY_DATA
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#endif
#include "SandboxCore.h"
#include "SandboxShapes.h"
#include "SandboxTiming.h"

namespace
{
	// The engine's basic sphere, 100 cm across. Only looked at: the body's shape is the sphere component's own.
	const TCHAR* const SphereMeshPath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	// The engine's cube is 100 cm along each edge.
	const TCHAR* const CubeMeshPath = TEXT("/Engine/BasicShapes/Cube.Cube");
	constexpr double CubeMeshEdgeCm = 100.0;
	constexpr double SphereMeshRadiusCm = 50.0;
	// The visible hands (effectors.hand.mesh): the engine's XR mannequin's, copied by Tools\fetch-stock-content.ps1.
	const TCHAR* const EffectorHandMeshLeftPath = TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_left.SKM_MannyXR_left");
	const TCHAR* const EffectorHandMeshRightPath = TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_right.SKM_MannyXR_right");
	// effectors.hand.mesh 2: a person's bare hands, cut from the first MetaHuman's body by Tools\player-hands.ps1 (decision 494).
	const TCHAR* const EffectorHumanHandLeftPath = TEXT("/Game/PlayerHands/SKM_HumanHand_l.SKM_HumanHand_l");
	const TCHAR* const EffectorHumanHandRightPath = TEXT("/Game/PlayerHands/SKM_HumanHand_r.SKM_HumanHand_r");
	// Above it the switch asks for the human hands.
	constexpr double HumanHandMeshFrom = 1.5;
	// How far from a handle's line its thickness is measured from (effectors.hand.grab_grip_fit): outside any handle a hand closes on.
	constexpr double HandleProbeCm = 30.0;

	// How much of a blow a hand that came at this speed lands: none at FromMps, all of it at FullMps, linear between (all of it
	// at FromMps and above when FullMps is not above it).
	double StrikeShareBySpeed(double SpeedMps, double FromMps, double FullMps)
	{
		return FullMps > FromMps
			? FMath::Clamp((SpeedMps - FromMps) / (FullMps - FromMps), 0.0, 1.0)
			: (SpeedMps >= FromMps ? 1.0 : 0.0);
	}
}

FName SandboxEffectors::KindOf(FName Effector)
{
	FString Kind, Side;
	return Effector.ToString().Split(TEXT("_"), &Kind, &Side) ? FName(*Kind) : Effector;
}

bool SandboxEffectors::IsKnown(FName Effector)
{
	return Effector == HandLeft || Effector == HandRight || Effector == FootLeft || Effector == FootRight || Effector == Body;
}

USandboxPalmComponent::USandboxPalmComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
	SetCollisionProfileName(TEXT("PhysicsActor"));
	SetGenerateOverlapEvents(false);
	SetEnableGravity(false);
	BodyInstance.bUseCCD = true;
	BodyInstance.bNotifyRigidBodyCollision = true;
	BodyInstance.LinearDamping = 0.0f;
	BodyInstance.AngularDamping = 0.0f;
}

void USandboxPalmComponent::PostInitProperties()
{
	// The profile named in the constructor is applied here; a response set in the constructor would have dropped it.
	Super::PostInitProperties();
	// A hand passes through the player's own body.
	BodyInstance.SetResponseToChannel(USandboxEffectorComponent::PlayerBodyChannel, ECR_Ignore);
}

void USandboxPalmComponent::OnDestroyPhysicsState()
{
	if (USandboxEffectorComponent* Owner = Hand.Get())
	{
		Owner->ReleasePalmSpring();
	}
	Super::OnDestroyPhysicsState();
}

USandboxEffectorComponent::USandboxEffectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Movable);
	SetCollisionProfileName(TEXT("PhysicsActor"));
	SetGenerateOverlapEvents(false);
	SetEnableGravity(false);
	BodyInstance.bUseCCD = true;
	BodyInstance.bNotifyRigidBodyCollision = true;
	// Nothing but the spring and contacts may slow the body: the engine's default damping is a force too.
	BodyInstance.LinearDamping = 0.0f;
	BodyInstance.AngularDamping = 0.0f;
}

void USandboxEffectorComponent::PostInitProperties()
{
	// The engine applies a collision profile named in a constructor only here, after the constructors; a response set
	// in the constructor drops it (FBodyInstance::SetResponseToChannel clears the pending profile), and the hands were
	// then bodies of no profile: two scenarios with two holding hands changed.
	Super::PostInitProperties();
	// Hands and feet pass through the player's own body; the body itself takes that object type in Start. Set before
	// any physics body exists, so nothing is updated in the solver.
	BodyInstance.SetResponseToChannel(PlayerBodyChannel, ECR_Ignore);
}

void USandboxEffectorComponent::OnDestroyPhysicsState()
{
	// Before the body goes: the spring is a constraint on it. (Unregistering destroys the physics state
	// first and calls OnUnregister afterwards, which would be too late.) The plate's spring goes with it:
	// whichever of the two components is taken out of the world first, no spring is left on a body that is
	// gone. (The plate lets its own go too, USandboxPalmComponent::OnDestroyPhysicsState.)
	// And a grab: a joint on a body that is gone holds nothing.
	Grab.Detach();
	GrabForceN = 0.0;
	Spring.Detach();
	PalmSpring.Detach();
	Super::OnDestroyPhysicsState();
}

void USandboxEffectorComponent::ReleasePalmSpring()
{
	if (PalmBody && Grab.GetHand() == PalmBody->GetBodyInstance())
	{
		Grab.Detach();
		GrabForceN = 0.0;
	}
	PalmSpring.Detach();
}

void USandboxEffectorComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	// What rides on the hand belongs to the actor, not to this component, and would stay in the world where
	// the hand last was: a ball and a plate hanging in the air after the hands were made anew for a take.
	Grab.Detach();
	if (PalmBody)
	{
		PalmSpring.Detach();
		PalmBody->DestroyComponent();
		PalmBody = nullptr;
	}
	if (Visual)
	{
		Visual->DestroyComponent();
		Visual = nullptr;
	}
	if (PalmVisual)
	{
		PalmVisual->DestroyComponent();
		PalmVisual = nullptr;
	}
	if (HandMesh)
	{
		HandMesh->DestroyComponent();
		HandMesh = nullptr;
	}
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

bool USandboxEffectorComponent::Start(FName InId, const FSandboxEffectorTuning& InTuning, const FTransform& Pose, FString& OutError)
{
	if (bStarted)
	{
		OutError = FString::Printf(TEXT("Effector '%s' is already started"), *Id.ToString());
		return false;
	}
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, SphereMeshPath);
	if (!Sphere)
	{
		OutError = FString::Printf(TEXT("Cannot load the effector mesh '%s'"), SphereMeshPath);
		return false;
	}

	Id = InId;
	Tuning = InTuning;
	// The visible hand's bones are read before the bodies are made: with effectors.hand.mesh_fit the ball and the plate take their sizes
	// from them. Asked for and not there, the hand is not made: a run must not pass on hands it did not ask for.
	USkeletalMesh* HandAsset = nullptr;
	const bool bHandMesh = Tuning.Mesh > 0.5 && Tuning.PalmLengthCm > 0.0 && (Id == SandboxEffectors::HandLeft || Id == SandboxEffectors::HandRight);
	if (bHandMesh && !LoadHandRig(HandAsset, OutError))
	{
		return false;
	}
	if (bHandMesh && Tuning.MeshFit > 0.5)
	{
		FitShapesToHand();
	}
	const bool bCapsule = IsCapsule();
	if (bCapsule)
	{
		// The player's own body. Its physics body was made a ball when the component was registered, before it had
		// its tuning: it is made again from the capsule (UpdateBodySetup), with an object type of its own that the
		// player's hands and feet ignore.
		DestroyPhysicsState();
		SetCollisionObjectType(PlayerBodyChannel);
	}
	SetSphereRadius(static_cast<float>(Tuning.RadiusCm), /*bUpdateOverlaps*/ false);
	SetWorldTransform(FTransform(Pose.GetRotation(), Pose.GetLocation()));
	if (bCapsule)
	{
		CreatePhysicsState();
	}
	SetSimulatePhysics(true);

	Visual = NewObject<UStaticMeshComponent>(GetOwner());
	Visual->SetupAttachment(this);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetGenerateOverlapEvents(false);
	Visual->SetStaticMesh(Sphere);
	Visual->SetRelativeScale3D(FVector(Tuning.RadiusCm / SphereMeshRadiusCm));
	if (bCapsule)
	{
		// The engine's cylinder is 100 cm across and 100 cm high. Looked at only in pictures of a scenario: a player is
		// inside it, and does not see it (the pawn owns the rig in a headset).
		if (UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
		{
			Visual->SetStaticMesh(Cylinder);
			Visual->SetRelativeScale3D(FVector(Tuning.RadiusCm / SphereMeshRadiusCm, Tuning.RadiusCm / SphereMeshRadiusCm, Tuning.HalfHeightCm / SphereMeshRadiusCm));
		}
		Visual->SetOwnerNoSee(true);
	}
	Visual->RegisterComponent();

	// The open hand, for the eye. Without the engine's cube there is none, and nothing else changes.
	// (An effector whose tuning has no open hand, a foot, has no plate.)
	UStaticMesh* Cube = Tuning.PalmLengthCm > 0.0 ? LoadObject<UStaticMesh>(nullptr, CubeMeshPath) : nullptr;
	if (Cube)
	{
		PalmVisual = NewObject<UStaticMeshComponent>(GetOwner());
		PalmVisual->SetupAttachment(this);
		PalmVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PalmVisual->SetGenerateOverlapEvents(false);
		PalmVisual->SetStaticMesh(Cube);
		PalmVisual->SetRelativeLocation(PalmOffset());
		PalmVisual->SetRelativeScale3D(FVector(Tuning.PalmLengthCm, Tuning.PalmThicknessCm, Tuning.PalmWidthCm) / CubeMeshEdgeCm);
		PalmVisual->SetVisibility(false);
		PalmVisual->RegisterComponent();
	}

	// The visible hand (effectors.hand.mesh): a hand of a side is seen as a hand, the ball and the plate hidden; nothing of the physics
	// changes (but the sizes mesh_fit gave the bodies above).
	if (HandAsset)
	{
		MakeHandMesh(HandAsset);
	}

	FBodyInstance* Body = GetBodyInstance();
	if (!Body || !Body->IsValidBodyInstance() || !Body->IsInstanceSimulatingPhysics())
	{
		OutError = FString::Printf(TEXT("Effector '%s' got no simulating physics body (registered %d, physics state %d, body valid %d, collision %d)"),
			*Id.ToString(), IsRegistered(), IsPhysicsStateCreated(), Body && Body->IsValidBodyInstance(), static_cast<int32>(GetCollisionEnabled()));
		return false;
	}

	if (bCapsule)
	{
		// The player's body never sleeps: pressed at rest against a table it slept one substep in six, with no contact
		// in it (its contact force read 300, 300 and 150 N in turn). The hands are left as they were.
		FPhysicsCommand::ExecuteWrite(Body->GetPhysicsActor(), [](const FPhysicsActorHandle& Actor)
		{
			Actor->GetGameThreadAPI().SetSleepType(Chaos::ESleepType::NeverSleep);
		});
	}

	OnComponentHit.AddUniqueDynamic(this, &USandboxEffectorComponent::OnEffectorHit);
	Target.Location = Pose.GetLocation();
	Target.Rotation = Pose.GetRotation();
	Spring.Attach(Body, FTransform::Identity, this, /*bAngular*/ true);
	bStarted = true;
	ApplyTuning(Tuning);
	Spring.SetTarget(Target.Location, Target.Rotation, FVector::ZeroVector);
	return true;
}

bool USandboxEffectorComponent::LoadHandRig(USkeletalMesh*& OutMesh, FString& OutError)
{
	const bool bLeft = Id == SandboxEffectors::HandLeft;
	const bool bHuman = Tuning.Mesh > HumanHandMeshFrom;
	const TCHAR* const Path = bHuman ? (bLeft ? EffectorHumanHandLeftPath : EffectorHumanHandRightPath)
		: (bLeft ? EffectorHandMeshLeftPath : EffectorHandMeshRightPath);
	OutMesh = LoadObject<USkeletalMesh>(nullptr, Path);
	if (!OutMesh)
	{
		OutError = FString::Printf(TEXT("Cannot load the hand mesh '%s' (%s makes it)"), Path,
			bHuman ? TEXT("Tools\\player-hands.ps1") : TEXT("Tools\\fetch-stock-content.ps1"));
		return false;
	}
	const FReferenceSkeleton& Skeleton = OutMesh->GetRefSkeleton();
	TArray<FName> Names;
	TArray<int32> Parents;
	for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
	{
		Names.Add(Skeleton.GetBoneName(Index));
		Parents.Add(Skeleton.GetParentIndex(Index));
	}
	FString Error;
	if (!HandRig.Build(Names, Parents, Skeleton.GetRefBonePose(), bLeft, Error))
	{
		OutError = FString::Printf(TEXT("The hand mesh '%s': %s"), Path, *Error);
		OutMesh = nullptr;
		return false;
	}
	// The mesh's own hand frame, found from its bones, turned onto the effector's; its wrist mesh_wrist_back_cm behind the body's centre
	// along the fingers (4.5: the fingertips where the plate's front edge is) and moved mesh_palm_cm toward where the palm faces.
	const FVector Wrist(-Tuning.MeshWristBackCm, bLeft ? Tuning.MeshPalmCm : -Tuning.MeshPalmCm, 0.0);
	PlaceHandMesh(Wrist);
	ReadSkinPoints(*OutMesh);
	bHandRigBuilt = true;
	return true;
}

namespace
{
	// Every second vertex of the hand's mesh as a point of its skin: about 1.5 mm apart, enough to find where it lies against a thing.
	constexpr int32 SkinPointStep = 2;
	// Half the palm's breadth along the handle (cm): the skin beyond it is not where the fist closes.
	constexpr double PalmBreadthHalfCm = 5.0;
	// How far along a handle's line grab_grip_fit 3 looks for skin in front of it (a line inside the hand): the four fingers' span, short
	// of the palm's cupped edges, which rise in front of a line that lies in the palm's hollow.
	constexpr double InsideBreadthHalfCm = 3.0;
	// How far the handle may be turned in the palm's plane to pass the ball of the thumb (degrees) and the step it is turned by.
	constexpr double PalmSlantMaxDeg = 40.0;
	constexpr double PalmSlantStepDeg = 5.0;
	// The loosest share of the grip's angles tried for a handle that clears the palm, and the step down to it.
	constexpr double GripLeastShare = 0.3;
	constexpr double GripShareStep = 0.025;
	// The step the index and little fingers' bend comes down by, under the middle two's, to clear the palm's edges.
	constexpr double GripEdgeShareStep = 0.05;
	// How far from its joint a point of a finger's segment has to be to tell that segment's touch (cm): the skin over the joint belongs to both.
	constexpr double SkinPastJointCm = 0.8;
	// The steps a finger closes by on a held thing with its skin (1/32 of the way from open to a fist each).
	constexpr int32 WrapSteps = 32;
	// The lines grab_grip_fit 3 tries in the hand, from the middle finger's knuckle: back toward the wrist and forward along the fingers,
	// out of the palm, turned in its plane; on a grid of these steps, then one of half steps round the best (a reach that holds any
	// handle a hand closes on; the steps a millimetre's worth of difference in the look at a finger's end).
	constexpr double GripSearchBackCm = 3.0;
	// What a finger that touches the line nowhere takes off its tightness (a finger's whole share is 1): a hand holds by all four.
	constexpr double UntouchedFingerCost = 0.5;
	constexpr double GripSearchForwardCm = 5.0;
	constexpr double GripSearchOutCm = 4.5;
	constexpr double GripSearchStepCm = 0.5;
	constexpr double GripSearchSlantDeg = 30.0;
	constexpr double GripSearchSlantStepDeg = 10.0;
	// How far the fingers are closed while a held thing is drawn into the hand, before they close round it (a share of a fist).
	constexpr double DrawCurlShare = 0.4;
}

void USandboxEffectorComponent::ReadSkinPoints(const USkeletalMesh& Mesh)
{
	SkinLocal.Reset();
	GripSearchKept.Reset();
	SkinBone.Reset();
	SkinJoint.Reset();
	for (TArray<int32>& Tellers : SkinTellers)
	{
		Tellers.Reset();
	}
#if WITH_EDITORONLY_DATA
	const FSkeletalMeshModel* Model = const_cast<USkeletalMesh&>(Mesh).GetImportedModel();
	if (!Model || Model->LODModels.Num() == 0)
	{
		return;
	}
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(FSandboxHandCurls(), Local);
	HandRig.ToMeshSpace(Local, Space);
	int32 Count = 0;
	for (const FSkelMeshSection& Section : Model->LODModels[0].Sections)
	{
		for (const FSoftSkinVertex& Vertex : Section.SoftVertices)
		{
			if (Count++ % SkinPointStep != 0)
			{
				continue;
			}
			int32 Most = 0;
			for (int32 Influence = 1; Influence < MAX_TOTAL_INFLUENCES; ++Influence)
			{
				Most = Vertex.InfluenceWeights[Influence] > Vertex.InfluenceWeights[Most] ? Influence : Most;
			}
			const int32 Bone = Section.BoneMap.IsValidIndex(Vertex.InfluenceBones[Most]) ? Section.BoneMap[Vertex.InfluenceBones[Most]] : INDEX_NONE;
			if (!Space.IsValidIndex(Bone))
			{
				continue;
			}
			SkinLocal.Add(Space[Bone].InverseTransformPosition(FVector(Vertex.Position)));
			SkinBone.Add(Bone);
			SkinJoint.Add(HandRig.FingerJointOf(Bone));
			// The skin round the joint a segment turns about lies on the segment before it as well: only what is past it tells.
			if (SkinJoint.Last() != INDEX_NONE && SkinLocal.Last().SizeSquared() > FMath::Square(SkinPastJointCm))
			{
				SkinTellers[SkinJoint.Last()].Add(SkinLocal.Num() - 1);
			}
		}
	}
#endif
}

bool USandboxEffectorComponent::IsFingerBone(int32 Bone) const
{
	// One of the four fingers' joints or a bone that hangs from one (FSandboxHandRig::FingerJointOf).
	return HandRig.FingerJointOf(Bone) >= 3;
}

bool USandboxEffectorComponent::GripOnHand(FVector& OutPoint, FVector& OutAxis, FVector* OutPalm) const
{
	if (!bHandRigBuilt)
	{
		return false;
	}
	// The knuckles of the four fingers in the mesh's space (a finger's curl turns its bones, not where its knuckle is). A handle in a
	// fist lies along their row on the palm's side, a little toward the wrist, the curled fingers round it.
	const double Shares[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(CurlsAt(Shares), Local);
	HandRig.ToMeshSpace(Local, Space);
	const FVector Index = Space[HandRig.JointBone(1, 0)].GetLocation();
	const FVector Little = Space[HandRig.JointBone(4, 0)].GetLocation();
	FVector Middle = FVector::ZeroVector;
	for (int32 Finger = 1; Finger < 5; ++Finger)
	{
		Middle += Space[HandRig.JointBone(Finger, 0)].GetLocation() * 0.25;
	}
	const FVector Along = HandRig.GetHandFrame().GetRotation().GetAxisX();
	const FVector Palm = HandRig.GetPalmNormal().GetSafeNormal();
	// With grab_grip_fit the caller lays the line out of the palm by the skin and the handle's own thickness.
	const FVector InMesh = Middle - Along * Tuning.GrabGripBackCm + Palm * (Tuning.GrabGripFit > 0.5 ? 0.0 : Tuning.GrabGripPalmCm);
	// From the little finger's knuckle to the index's, kept in the palm's plane, turned toward the fingertips.
	FVector Row = Index - Little;
	Row = (Row - Palm * FVector::DotProduct(Row, Palm)).GetSafeNormal();
	const FVector Forward = (Along - Palm * FVector::DotProduct(Along, Palm) - Row * FVector::DotProduct(Along, Row)).GetSafeNormal();
	const double Tilt = FMath::DegreesToRadians(Tuning.GrabGripTiltDeg);
	const FVector AxisInMesh = (Row * FMath::Cos(Tilt) + Forward * FMath::Sin(Tilt)).GetSafeNormal();
	OutPoint = HandMeshOnHand.TransformPosition(InMesh);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(AxisInMesh).GetSafeNormal();
	if (OutPalm)
	{
		*OutPalm = HandMeshOnHand.TransformVectorNoScale(Palm).GetSafeNormal();
	}
	return !OutAxis.IsNearlyZero();
}

void USandboxEffectorComponent::PlaceHandMesh(const FVector& WristOnHand)
{
	const FTransform& MeshFrame = HandRig.GetHandFrame();
	const FQuat Turn = MeshFrame.GetRotation().Inverse();
	HandMeshOnHand = FTransform(Turn, WristOnHand - Turn.RotateVector(MeshFrame.GetLocation()));
}

void USandboxEffectorComponent::HandBox(double Share, bool bWithThumb, FBox& OutBox) const
{
	// The hand at Share of the way from open to a fist, as UpdateHandMesh poses it; the box of its wrist, joints and tips in the hand's
	// own frame with the wrist at its origin.
	const double Shares[5] = { Share, Share, Share, Share, Share };
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	HandRig.Pose(CurlsAt(Shares), Local);
	HandRig.ToMeshSpace(Local, Space);
	const FTransform& Frame0 = HandRig.GetHandFrame();
	OutBox = FBox(ForceInit);
	OutBox += FVector::ZeroVector;
	for (int32 Finger = bWithThumb ? 0 : 1; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			OutBox += Frame0.InverseTransformPosition(Space[HandRig.JointBone(Finger, Joint)].GetLocation());
		}
		OutBox += Frame0.InverseTransformPosition(HandRig.TipInMeshSpace(Space, Finger));
	}
	OutBox = OutBox.ExpandBy(Tuning.MeshFitSkinCm);
}

FSandboxHandCurls USandboxEffectorComponent::CurlsAt(const double Shares[5]) const
{
	double Joints[5][3];
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		Joints[Finger][0] = Joints[Finger][1] = Joints[Finger][2] = Shares[Finger];
	}
	return CurlsAtJoints(Joints);
}

bool USandboxEffectorComponent::GripInFingers(double HalfCm, FVector& OutPoint, FVector& OutAxis, double& OutBaseDeg, double& OutMiddleDeg) const
{
	if (!bHandRigBuilt)
	{
		return false;
	}
	// The handle's axis lies a finger's half thickness and the handle's off each finger's first two segments, inside their bend.
	const double Off = HalfCm + Tuning.MeshWrapFingerCm;
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	// The line for the middle and ring fingers bent to Share of grab_grip_base_deg and grab_grip_middle_deg and the index and little
	// fingers to EdgeShare, in the mesh's space; Space their pose.
	const auto LineAt = [&](double Share, double EdgeShare, FVector& OutMiddle, FVector& OutWay)
	{
		FSandboxHandCurls Curls;
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			const double Bend = Finger == 1 || Finger == 4 ? EdgeShare : Share;
			Curls.Deg[Finger][0] = Tuning.GrabGripBaseDeg * Bend;
			Curls.Deg[Finger][1] = Tuning.GrabGripMiddleDeg * Bend;
			Curls.SpreadDeg[Finger] = Tuning.MeshTogether * HandRig.TogetherDeg(Finger);
		}
		HandRig.Pose(Curls, Local);
		HandRig.ToMeshSpace(Local, Space);
		FVector Places[5];
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			const FVector P0 = Space[HandRig.JointBone(Finger, 0)].GetLocation();
			const FVector P1 = Space[HandRig.JointBone(Finger, 1)].GetLocation();
			const FVector P2 = Space[HandRig.JointBone(Finger, 2)].GetLocation();
			const FVector D0 = (P1 - P0).GetSafeNormal();
			const FVector D1 = (P2 - P1).GetSafeNormal();
			const FVector Normal = FVector::CrossProduct(D0, D1).GetSafeNormal();
			const double Dot = FVector::DotProduct(D0, D1);
			if (Normal.IsNearlyZero() || 1.0 - Dot * Dot < 1.0e-6)
			{
				return false;
			}
			FVector In0 = FVector::CrossProduct(Normal, D0);
			In0 *= FVector::DotProduct(In0, D1) >= 0.0 ? 1.0 : -1.0;
			FVector In1 = FVector::CrossProduct(Normal, D1);
			In1 *= FVector::DotProduct(In1, -D0) >= 0.0 ? 1.0 : -1.0;
			// Where the two segments' lines, each moved inward by Off, cross (in the finger's plane): A + s D0 = B + t D1.
			const FVector A = P0 + In0 * Off;
			const FVector W = A - (P1 + In1 * Off);
			Places[Finger] = A + D0 * ((Dot * FVector::DotProduct(D1, W) - FVector::DotProduct(D0, W)) / (1.0 - Dot * Dot));
		}
		OutMiddle = FVector::ZeroVector;
		for (int32 Finger = 1; Finger < 5; ++Finger)
		{
			OutMiddle += Places[Finger] * 0.25;
		}
		// Toward the thumb's side: from the little finger's place to the index's, by a least-squares line through the four.
		OutWay = Places[1] - Places[4];
		for (int32 Round = 0; Round < 8; ++Round)
		{
			FVector Next = FVector::ZeroVector;
			for (int32 Finger = 1; Finger < 5; ++Finger)
			{
				const FVector Away = Places[Finger] - OutMiddle;
				Next += Away * FVector::DotProduct(Away, OutWay);
			}
			OutWay = Next.GetSafeNormal();
		}
		if (FVector::DotProduct(OutWay, Places[1] - Places[4]) < 0.0)
		{
			OutWay = -OutWay;
		}
		return !OutWay.IsNearlyZero();
	};
	// Whether no point of the palm's skin lies nearer the line than the handle's half thickness and the gap. The four fingers and the
	// thumb (its base, the ball of the thumb, turns across the palm in a grip) close round it by themselves; what lies beyond the hand's breadth along the line
	// (the forearm) is not in the fist's way.
	const double Least = HalfCm + Tuning.GrabGripPalmClearCm;
	const auto Clear = [&](const FVector& On, const FVector& Way)
	{
		for (int32 Point = 0; Point < SkinLocal.Num(); ++Point)
		{
			const int32 Joint = SkinJoint[Point];
			if (Joint != INDEX_NONE)
			{
				continue;
			}
			const FVector Away = Space[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
			const double Along = FVector::DotProduct(Away, Way);
			if (FMath::Abs(Along) <= PalmBreadthHalfCm && (Away - Way * Along).SizeSquared() < Least * Least)
			{
				return false;
			}
		}
		return true;
	};
	FVector Middle;
	FVector Axis;
	double Share = 1.0;
	double SlantDeg = 0.0;
	if (SkinLocal.Num() > 0)
	{
		// The tightest bend whose handle clears the palm, turned in the palm's plane (a handle lies across a hand on a slant, from the
		// index finger's base to the palm's far edge, past the ball of the thumb) by the least turn that clears it; the index and little
		// fingers bent less first, where a straight handle leaves the cupped palm by its edges.
		const FVector Out = HandRig.GetPalmNormal().GetSafeNormal();
		bool bFound = false;
		double EdgeShare = 1.0;
		for (Share = 1.0; Share >= GripLeastShare - 1.0e-6 && !bFound; Share -= GripShareStep)
		for (EdgeShare = Share; EdgeShare >= GripLeastShare - 1.0e-6 && !bFound; EdgeShare -= GripEdgeShareStep)
		{
			FVector AtMiddle;
			FVector AtWay;
			if (!LineAt(Share, EdgeShare, AtMiddle, AtWay))
			{
				continue;
			}
			for (int32 Step = 0; Step <= FMath::RoundToInt(PalmSlantMaxDeg / PalmSlantStepDeg) && !bFound; ++Step)
			{
				for (const double Sign : { 1.0, -1.0 })
				{
					const double Deg = Sign * Step * PalmSlantStepDeg;
					const FVector Way = FQuat(Out, FMath::DegreesToRadians(Deg)).RotateVector(AtWay);
					if (Clear(AtMiddle, Way))
					{
						Middle = AtMiddle;
						Axis = Way;
						SlantDeg = Deg;
						bFound = true;
						break;
					}
				}
			}
		}
		Share += bFound ? GripShareStep : 0.0;
		EdgeShare += bFound ? GripEdgeShareStep : 0.0;
		if (!bFound && !LineAt(GripLeastShare, GripLeastShare, Middle, Axis))
		{
			return false;
		}
		UE_LOG(LogSandbox, Display, TEXT("Effector %s: the fingers bent to %.2f of the grip's angles (the index and little fingers %.2f) and the handle turned %.0f degrees in the palm's plane to keep %.2f cm off its skin%s"),
			*Id.ToString(), Share, EdgeShare, SlantDeg, Tuning.GrabGripPalmClearCm, bFound ? TEXT("") : TEXT(" (not found: the loosest taken)"));
	}
	else if (!LineAt(1.0, 1.0, Middle, Axis))
	{
		return false;
	}
	OutPoint = HandMeshOnHand.TransformPosition(Middle);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(Axis).GetSafeNormal();
	OutBaseDeg = Tuning.GrabGripBaseDeg * Share;
	OutMiddleDeg = Tuning.GrabGripMiddleDeg * Share;
	return !OutAxis.IsNearlyZero();
}

namespace
{
	/** As a finger closes on a thing: all its joints together, a step at a time to Wanted; a segment that touches (Touches(Segment, Joints))
	 * stops its joint and the ones before it (they hold it against the thing), the joints after it go on. Joints come in as where it
	 * starts, with Stopped those that do not move. */
	template <typename FTouches>
	void CloseFinger(double Wanted, int32 Steps, double (&Joints)[3], bool (&Stopped)[3], FTouches&& Touches)
	{
		for (int32 Step = 1; Step <= Steps && !(Stopped[0] && Stopped[1] && Stopped[2]); ++Step)
		{
			const double Goal = Wanted * Step / Steps;
			while (!(Stopped[0] && Stopped[1] && Stopped[2]))
			{
				double Trial[3];
				for (int32 Joint = 0; Joint < 3; ++Joint)
				{
					Trial[Joint] = Stopped[Joint] ? Joints[Joint] : FMath::Max(Joints[Joint], Goal);
				}
				int32 Hit = INDEX_NONE;
				for (int32 Segment = 0; Segment < 3 && Hit == INDEX_NONE; ++Segment)
				{
					// A segment whose joints are all stopped does not move: a touch of it is one it already had.
					if (!Stopped[Segment] && Touches(Segment, Trial))
					{
						Hit = Segment;
					}
				}
				if (Hit == INDEX_NONE)
				{
					FMemory::Memcpy(Joints, Trial, sizeof(Joints));
					break;
				}
				for (int32 Joint = 0; Joint <= Hit; ++Joint)
				{
					Stopped[Joint] = true;
				}
			}
		}
	}
}

namespace
{
	/** As a hand's finger closes round a handle that lies against it: its base joint first until a segment touches, then the next, then
	 * the tip (each joint moved alone, every segment past it tested, a step at a time to Wanted). */
	template <typename FTouches>
	void CloseFingerInTurn(double Wanted, int32 Steps, double (&Joints)[3], bool (&Touched)[3], FTouches&& Touches)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			for (int32 Step = 1; Step <= Steps; ++Step)
			{
				double Trial[3] = { Joints[0], Joints[1], Joints[2] };
				Trial[Joint] = Wanted * Step / Steps;
				if (Trial[Joint] <= Joints[Joint])
				{
					continue;
				}
				bool bHit = false;
				for (int32 Segment = Joint; Segment < 3 && !bHit; ++Segment)
				{
					if (Touches(Segment, Trial))
					{
						Touched[Segment] = bHit = true;
					}
				}
				if (bHit)
				{
					break;
				}
				Joints[Joint] = Trial[Joint];
			}
		}
	}
}

bool USandboxEffectorComponent::GripBySearch(double HalfCm, FVector& OutPoint, FVector& OutAxis, double (&OutShares)[5][3]) const
{
	SANDBOX_SCOPE(HandGripBySearch);
	if (!bHandRigBuilt || SkinLocal.Num() == 0)
	{
		return false;
	}
	const int32 Key = FMath::RoundToInt(HalfCm * 10.0);
	if (const FGripLine* Kept = GripSearchKept.Find(Key))
	{
		OutPoint = HandMeshOnHand.TransformPosition(Kept->On);
		OutAxis = HandMeshOnHand.TransformVectorNoScale(Kept->Way).GetSafeNormal();
		FMemory::Memcpy(OutShares, Kept->Shares, sizeof(OutShares));
		return true;
	}
	// The hand open with its fingers together, in the mesh's space; the frame at the middle finger's knuckle: along the finger, out of
	// the palm (the side a held thing is on), across.
	TArray<FTransform> Local;
	TArray<FTransform> Rest;
	double Open[5][3] = {};
	HandRig.Pose(CurlsAtJoints(Open, Tuning.GrabGripThumbOutDeg), Local);
	HandRig.ToMeshSpace(Local, Rest);
	const FVector Knuckle = Rest[HandRig.JointBone(2, 0)].GetLocation();
	const FVector Along = (Rest[HandRig.JointBone(2, 1)].GetLocation() - Knuckle).GetSafeNormal();
	const FVector Out = (HandRig.GetPalmNormal() - Along * FVector::DotProduct(HandRig.GetPalmNormal(), Along)).GetSafeNormal();
	const FVector Across = FVector::CrossProduct(Out, Along).GetSafeNormal();
	if (Along.IsNearlyZero() || Out.IsNearlyZero())
	{
		return false;
	}
	const double PalmLeast = HalfCm + Tuning.GrabGripPalmClearCm;
	const double SkinLeast = FMath::Max(HalfCm + Tuning.MeshWrapSkinCm - Tuning.GrabGripPressCm, 0.0);
	const auto Clear = [&](const FVector& On, const FVector& Way)
	{
		for (int32 Point = 0; Point < SkinLocal.Num(); ++Point)
		{
			// The palm's skin and the ball of the thumb (the thumb's base joint's) kept off the handle; the open fingers' and the thumb's
			// skin out of it (a segment that starts in the handle stays in it as the finger closes). The palm's and the four fingers' open
			// skin is also tested for a line that runs inside the hand.
			const int32 Joint = SkinJoint[Point];
			const FVector Away = Rest[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
			const double AlongWay = FVector::DotProduct(Away, Way);
			const double Squared = (Away - Way * AlongWay).SizeSquared();
			if (Joint == INDEX_NONE || Joint == 0
				? FMath::Abs(AlongWay) <= PalmBreadthHalfCm && Squared < PalmLeast * PalmLeast
				: Squared < SkinLeast * SkinLeast)
			{
				return false;
			}
			// In front of it, out of the palm, across the four fingers' width: the line would run inside the hand.
			if ((Joint == INDEX_NONE || Joint >= 3) && FMath::Abs(AlongWay) <= InsideBreadthHalfCm && FVector::DotProduct(Away, Out) > 0.0
				&& FMath::Abs(FVector::DotProduct(Away, Along)) <= HalfCm)
			{
				return false;
			}
		}
		return true;
	};
	// How tightly the fingers close on the line: the mean share of their joints, the thumb's counted half; a finger that closes past it
	// and touches it nowhere holds nothing, and counts against it (the thumb, which may close over the fingers, counts nothing then).
	TArray<FTransform> Space;
	const auto Score = [&](const FVector& On, const FVector& Way, double (*OutShares)[3])
	{
		double Total = 0.0;
		Space = Rest;
		double Shares[5][3] = {};
		for (int32 Finger = 0; Finger < 5; ++Finger)
		{
			double Joints[3] = { 0.0, 0.0, 0.0 };
			bool Stopped[3] = { false, false, false };
			CloseFingerInTurn(1.0, WrapSteps, Joints, Stopped, [&](int32 Segment, const double (&Trial)[3])
			{
				Shares[Finger][0] = Trial[0];
				Shares[Finger][1] = Trial[1];
				Shares[Finger][2] = Trial[2];
				HandRig.PoseFingerInMesh(CurlsAtJoints(Shares, Tuning.GrabGripThumbOutDeg), Finger, Space);
				for (const int32 Point : SkinTellers[Finger * 3 + Segment])
				{
					const FVector Away = Space[SkinBone[Point]].TransformPosition(SkinLocal[Point]) - On;
					if ((Away - Way * FVector::DotProduct(Away, Way)).SizeSquared() <= SkinLeast * SkinLeast)
					{
						return true;
					}
				}
				return false;
			});
			Shares[Finger][0] = Joints[0];
			Shares[Finger][1] = Joints[1];
			Shares[Finger][2] = Joints[2];
			HandRig.PoseFingerInMesh(CurlsAtJoints(Shares, Tuning.GrabGripThumbOutDeg), Finger, Space);
			const bool bTouched = Stopped[0] || Stopped[1] || Stopped[2];
			Total += !bTouched ? (Finger == 0 ? 0.0 : -UntouchedFingerCost) : (Finger == 0 ? 0.5 : 1.0) * (Joints[0] + Joints[1] + Joints[2]) / 3.0;
			if (OutShares)
			{
				FMemory::Memcpy(OutShares[Finger], Joints, sizeof(Joints));
			}
		}
		return Total / 4.5;
	};
	const auto LineOf = [&](double ForwardCm, double OutCm, double SlantDeg, FVector& On, FVector& Way)
	{
		On = Knuckle + Along * ForwardCm + Out * OutCm;
		Way = FQuat(Out, FMath::DegreesToRadians(SlantDeg)).RotateVector(Across);
	};
	// A coarse grid of lines first, then a finer one round the best.
	double Best = -1.0;
	double BestForward = 0.0;
	double BestOut = 0.0;
	double BestSlant = 0.0;
	const auto Search = [&](double ForwardFrom, double ForwardTo, double ForwardStep, double OutFrom, double OutTo, double OutStep, double SlantFrom,
		double SlantTo, double SlantStep)
	{
		for (double Forward = ForwardFrom; Forward <= ForwardTo + 1.0e-6; Forward += ForwardStep)
		for (double OutCm = OutFrom; OutCm <= OutTo + 1.0e-6; OutCm += OutStep)
		for (double Slant = SlantFrom; Slant <= SlantTo + 1.0e-6; Slant += SlantStep)
		{
			FVector On;
			FVector Way;
			LineOf(Forward, OutCm, Slant, On, Way);
			if (!Clear(On, Way))
			{
				continue;
			}
			const double Tight = Score(On, Way, nullptr);
			if (Tight > Best + 1.0e-9)
			{
				Best = Tight;
				BestForward = Forward;
				BestOut = OutCm;
				BestSlant = Slant;
			}
		}
	};
	Search(-GripSearchBackCm, GripSearchForwardCm, GripSearchStepCm, 0.0, GripSearchOutCm, GripSearchStepCm, -GripSearchSlantDeg, GripSearchSlantDeg,
		GripSearchSlantStepDeg);
	if (Best < 0.0)
	{
		return false;
	}
	const double Half = 0.5 * GripSearchStepCm;
	const double HalfSlant = 0.5 * GripSearchSlantStepDeg;
	const double F0 = BestForward;
	const double O0 = BestOut;
	const double S0 = BestSlant;
	Search(F0 - Half, F0 + Half, Half, O0 - Half, O0 + Half, Half, S0 - HalfSlant, S0 + HalfSlant, HalfSlant);
	FVector On;
	FVector Way;
	LineOf(BestForward, BestOut, BestSlant, On, Way);
	double Shares[5][3] = {};
	Score(On, Way, Shares);
	UE_LOG(LogSandbox, Display, TEXT("Effector %s: the handle %.2f cm thick laid %.2f cm along the fingers from the middle knuckle and %.2f cm out of the palm, turned %.1f degrees in the palm's plane: its fingers close to %.2f of a fist (%.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f %.2f/%.2f/%.2f, the thumb first)"),
		*Id.ToString(), HalfCm, BestForward, BestOut, BestSlant, Best, Shares[0][0], Shares[0][1], Shares[0][2], Shares[1][0], Shares[1][1], Shares[1][2],
		Shares[2][0], Shares[2][1], Shares[2][2], Shares[3][0], Shares[3][1], Shares[3][2], Shares[4][0], Shares[4][1], Shares[4][2]);
	FGripLine& Found = GripSearchKept.Add(Key);
	Found.On = On;
	Found.Way = Way;
	FMemory::Memcpy(Found.Shares, Shares, sizeof(Shares));
	FMemory::Memcpy(OutShares, Shares, sizeof(Shares));
	OutPoint = HandMeshOnHand.TransformPosition(On);
	OutAxis = HandMeshOnHand.TransformVectorNoScale(Way).GetSafeNormal();
	return true;
}

double USandboxEffectorComponent::ShareOfDeg(double Deg, double OpenDeg, double FistDeg)
{
	// CurlsAtJoints' angle is Lerp(open, fist, SmoothStep(share)): the share back from the angle by the smooth step's inverse.
	const double Eased = FMath::Clamp((Deg - OpenDeg) / FMath::Max(FistDeg - OpenDeg, 1.0e-3), 0.0, 1.0);
	return 0.5 - FMath::Sin(FMath::Asin(1.0 - 2.0 * Eased) / 3.0);
}

FSandboxHandCurls USandboxEffectorComponent::CurlsAtJoints(const double Shares[5][3], double ThumbOutDeg) const
{
	// Each finger at its share of the way from open to a fist (eased), the angles from the tuning: four fingers by MeshOpen*Deg and
	// MeshFist*Deg, the thumb's two outer joints by MeshThumbOpenDeg and MeshThumbFistDeg, its base across the palm by MeshThumbAcrossDeg.
	const double OpenDeg[3] = { Tuning.MeshOpenBaseDeg, Tuning.MeshOpenMiddleDeg, Tuning.MeshOpenTipDeg };
	const double FistDeg[3] = { Tuning.MeshFistBaseDeg, Tuning.MeshFistMiddleDeg, Tuning.MeshFistTipDeg };
	const double ThumbOpenDeg[3] = { -ThumbOutDeg, Tuning.MeshThumbOpenDeg, Tuning.MeshThumbOpenDeg };
	const double ThumbFistDeg[3] = { Tuning.MeshThumbAcrossDeg, Tuning.MeshThumbFistDeg, Tuning.MeshThumbFistDeg };
	FSandboxHandCurls Curls;
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			const double S = FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Shares[Finger][Joint], 0.0, 1.0));
			Curls.Deg[Finger][Joint] = Finger == 0 ? FMath::Lerp(ThumbOpenDeg[Joint], ThumbFistDeg[Joint], S) : FMath::Lerp(OpenDeg[Joint], FistDeg[Joint], S);
		}
		if (Finger > 0 && Tuning.MeshTogether > 0.0)
		{
			// Brought together as the knuckle closes (decision 495).
			Curls.SpreadDeg[Finger] = Tuning.MeshTogether * HandRig.TogetherDeg(Finger) * FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Shares[Finger][0], 0.0, 1.0));
		}
	}
	return Curls;
}

void USandboxEffectorComponent::FitShapesToHand()
{
	// effectors.hand.mesh_fit: the fist's box (the thumb in it) laid with its middle on the ball's centre, the ball of the volume of the
	// ellipsoid in that box (the radius the geometric mean of its half sizes); the open hand's box (four fingers) the plate, ahead of the
	// ball by its middle along the fingers only (its middle's offset through the palm and across is logged, not applied: a plate lies on
	// the hand's axis).
	FBox Fist;
	FBox Open;
	HandBox(1.0, /*bWithThumb*/ true, Fist);
	HandBox(0.0, /*bWithThumb*/ false, Open);
	const FVector FistMiddle = Fist.GetCenter();
	const FVector FistHalf = Fist.GetExtent();
	PlaceHandMesh(-FistMiddle);
	// Held to the ranges the files' own sizes are checked against (FSandboxInteractionTuning::Validate): another mesh or much flesh
	// would not make a hand the files could not.
	Tuning.RadiusCm = FMath::Clamp(FMath::Pow(FistHalf.X * FistHalf.Y * FistHalf.Z, 1.0 / 3.0), 0.5, 30.0);
	const FVector OpenSize = Open.GetSize();
	Tuning.PalmLengthCm = FMath::Clamp(OpenSize.X, 1.0, 40.0);
	Tuning.PalmThicknessCm = FMath::Clamp(OpenSize.Y, 0.5, 20.0);
	Tuning.PalmWidthCm = FMath::Clamp(OpenSize.Z, 1.0, 30.0);
	Tuning.PalmForwardCm = FMath::Clamp(Open.GetCenter().X - FistMiddle.X, -20.0, 20.0);
	UE_LOG(LogSandbox, Display, TEXT("Effector %s: fitted to its hand: the fist %.1f x %.1f x %.1f cm, a ball of %.2f cm; the plate %.1f long, %.1f wide, %.1f thick, %.1f cm ahead (its middle %.1f cm off the hand's axis through the palm, %.1f across)"),
		*Id.ToString(), Fist.GetSize().X, Fist.GetSize().Y, Fist.GetSize().Z, Tuning.RadiusCm, Tuning.PalmLengthCm, Tuning.PalmWidthCm, Tuning.PalmThicknessCm,
		Tuning.PalmForwardCm, Open.GetCenter().Y - FistMiddle.Y, Open.GetCenter().Z - FistMiddle.Z);
}

void USandboxEffectorComponent::MakeHandMesh(USkeletalMesh* Mesh)
{
	const FTransform& MeshFrame = HandRig.GetHandFrame();
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	HandMesh = NewObject<UPoseableMeshComponent>(GetOwner());
	HandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HandMesh->SetGenerateOverlapEvents(false);
	HandMesh->SetSkinnedAssetAndUpdate(Mesh);
	HandMesh->SetupAttachment(this);
	HandMesh->SetRelativeTransform(HandMeshOnHand);
	HandMesh->RegisterComponent();
	if (Visual)
	{
		Visual->SetVisibility(false);
	}
	if (PalmVisual)
	{
		PalmVisual->SetVisibility(false);
	}
	for (double (&Joints)[3] : FingerCurls)
	{
		Joints[0] = Joints[1] = Joints[2] = -1.0;
	}
	UpdateHandMesh(0.0f);
	UE_LOG(LogSandbox, Display, TEXT("Effector %s: seen as %s (%d bones), its fingers along %s and its thumb toward %s in the mesh's space, the wrist at %s"),
		*Id.ToString(), *Mesh->GetName(), Skeleton.GetNum(), *MeshFrame.GetRotation().GetAxisX().ToCompactString(), *MeshFrame.GetRotation().GetAxisZ().ToCompactString(),
		*MeshFrame.GetLocation().ToCompactString());
}

void USandboxEffectorComponent::AttachHandMesh()
{
	if (!HandMesh)
	{
		return;
	}
	// The plate's frame is the hand's moved by PalmOffset along the fingers.
	const bool bOnPalm = bPalmActive && PalmBody;
	FTransform OnBody = HandMeshOnHand;
	if (bOnPalm)
	{
		OnBody.AddToTranslation(-PalmOffset());
	}
	HandMesh->AttachToComponent(bOnPalm ? static_cast<USceneComponent*>(PalmBody) : this, FAttachmentTransformRules::KeepRelativeTransform);
	HandMesh->SetRelativeTransform(OnBody);
}

void USandboxEffectorComponent::UpdateHandMesh(float DeltaTime)
{
	SANDBOX_TIMED_SCOPE(HandWrap, HandWrap);
	if (!HandMesh || !HandRig.IsBuilt())
	{
		return;
	}
	// The fingers follow the grip, at most from open to a fist in mesh_close_s (a controller's grip reads 0 or 1); with mesh_wrap, while
	// the hand holds a body, each closes only as far as that body leaves it.
	const double Wanted = FMath::Clamp(static_cast<double>(Target.Grip), 0.0, 1.0);
	double Goals[5][3];
	for (double (&Joints)[3] : Goals)
	{
		Joints[0] = Joints[1] = Joints[2] = Wanted;
	}
	const bool bWrap = Tuning.MeshWrap > 0.5 && Grab.IsHolding();
	if (bWrap)
	{
		if (Tuning.MeshWrapJoints > 0.5)
		{
			if (bGripLineHeld)
			{
				// On the line the search laid the handle on: its fingers as it closed them, no further than the grip asks.
				for (int32 Finger = 0; Finger < 5; ++Finger)
				{
					for (int32 Joint = 0; Joint < 3; ++Joint)
					{
						Goals[Finger][Joint] = FMath::Min(Wanted, GripLineShares[Finger][Joint]);
					}
				}
			}
			else if (!bWrapKept && GrabDrawLeftS > 0.0 && Tuning.MeshWrapSkinCm > 0.0)
			{
				// The thing still coming into the hand: the fingers half way, the search once it is there.
				for (double (&Joints)[3] : Goals)
				{
					Joints[0] = Joints[1] = Joints[2] = FMath::Min(Wanted, DrawCurlShare);
				}
			}
			else if (!bWrapKept)
			{
				WrapJoints(Wanted, Goals);
				if (GrabDrawLeftS <= 0.0 && Wanted >= 1.0)
				{
					FMemory::Memcpy(WrapKept, Goals, sizeof(WrapKept));
					bWrapKept = true;
				}
			}
			else
			{
				FMemory::Memcpy(Goals, WrapKept, sizeof(WrapKept));
			}
		}
		else
		{
			double Shares[5];
			WrapShares(Wanted, Shares);
			for (int32 Finger = 0; Finger < 5; ++Finger)
			{
				Goals[Finger][0] = Goals[Finger][1] = Goals[Finger][2] = Shares[Finger];
			}
		}
		if (!bWrapTold && GrabDrawLeftS <= 0.0)
		{
			bWrapTold = true;
			FString Joints;
			for (const double (&Each)[3] : Goals)
			{
				Joints += FString::Printf(TEXT(" %.2f/%.2f/%.2f"), Each[0], Each[1], Each[2]);
			}
			// Where the fist's handle line lies in the world, for a camera along it (a log line; it reads only).
			FString Line;
			UPrimitiveComponent* InHand = Grab.GetComponent();
			const FBodyInstance* HeldBody = InHand ? InHand->GetBodyInstance(Grab.GetBone()) : nullptr;
			if (HeldBody && HeldBody->IsValidBodyInstance())
			{
				const FTransform Thing = HeldBody->GetUnrealWorldTransform();
				Line = FString::Printf(TEXT("; the thing at %s, its x along %s, the hand's palm toward %s"), *Thing.GetLocation().ToCompactString(),
					*Thing.GetRotation().GetAxisX().ToCompactString(), *GetHandTransform().TransformVectorNoScale(HandMeshOnHand.TransformVectorNoScale(HandRig.GetPalmNormal())).ToCompactString());
			}
			UE_LOG(LogSandbox, Display, TEXT("Effector %s: holds %s, its fingers close to%s of a fist (the thumb first, each from its base joint)%s"), *Id.ToString(),
				*Grab.GetBone().ToString(), *Joints, *Line);
		}
	}
	else
	{
		bWrapTold = false;
		bWrapKept = false;
		bGripLineHeld = false;
	}
	// Posed every frame, still or not: angles tuned at run time show at once (a few dozen transforms a hand).
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			double& Curl = FingerCurls[Finger][Joint];
			if (Curl < 0.0 || Tuning.MeshCloseS <= 0.0)
			{
				Curl = Goals[Finger][Joint];
			}
			else
			{
				const double Step = DeltaTime / Tuning.MeshCloseS;
				Curl += FMath::Clamp(Goals[Finger][Joint] - Curl, -Step, Step);
			}
		}
	}
	{
		const double OutGoal = bGripLineHeld ? Tuning.GrabGripThumbOutDeg : 0.0;
		const double OutStep = Tuning.MeshCloseS > 0.0 ? FMath::Abs(Tuning.GrabGripThumbOutDeg) * DeltaTime / Tuning.MeshCloseS : 1.0e9;
		ThumbOutNowDeg += FMath::Clamp(OutGoal - ThumbOutNowDeg, -OutStep, OutStep);
	}
	TArray<FTransform> Local;
	HandRig.Pose(CurlsAtJoints(FingerCurls, ThumbOutNowDeg), Local);
	if (HandMesh->BoneSpaceTransforms.Num() == Local.Num())
	{
		HandMesh->BoneSpaceTransforms = MoveTemp(Local);
		HandMesh->MarkRefreshTransformDirty();
	}
}

void USandboxEffectorComponent::WrapShares(double Wanted, double OutShares[5]) const
{
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		OutShares[Finger] = Wanted;
	}
	UPrimitiveComponent* Held = Grab.GetComponent();
	const FBodyInstance* Body = Held ? Held->GetBodyInstance(Grab.GetBone()) : nullptr;
	if (!HandMesh || !Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	// The angles as UpdateHandMesh poses them; a finger is tried alone, the others open (each finger's joints move only its own bones).
	const FTransform MeshToWorld = HandMesh->GetComponentTransform();
	const FCollisionShape Ball = FCollisionShape::MakeSphere(static_cast<float>(Tuning.MeshWrapFingerCm));
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	const auto Touches = [&](int32 Finger, double Share)
	{
		double Shares[5] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
		Shares[Finger] = Share;
		HandRig.Pose(CurlsAt(Shares), Local);
		HandRig.ToMeshSpace(Local, Space);
		// The middle and last joints, the tip, and the middle of each of those two segments.
		const FVector Middle = Space[HandRig.JointBone(Finger, 1)].GetLocation();
		const FVector Last = Space[HandRig.JointBone(Finger, 2)].GetLocation();
		const FVector Tip = HandRig.TipInMeshSpace(Space, Finger);
		const FVector Points[5] = { Middle, (Middle + Last) * 0.5, Last, (Last + Tip) * 0.5, Tip };
		for (const FVector& Point : Points)
		{
			if (SandboxShapes::OverlapTest(*Body, MeshToWorld.TransformPosition(Point), FQuat::Identity, Ball))
			{
				return true;
			}
		}
		return false;
	};
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		if (Wanted <= 0.0 || !Touches(Finger, Wanted))
		{
			continue;
		}
		// The furthest it closes and touches nothing, by halving (a finger already on the body stays open); six halvings, 1/64 of the way.
		double Free = 0.0;
		double Blocked = Wanted;
		if (Touches(Finger, 0.0))
		{
			OutShares[Finger] = 0.0;
			continue;
		}
		for (int32 Halving = 0; Halving < 6; ++Halving)
		{
			const double Mid = 0.5 * (Free + Blocked);
			(Touches(Finger, Mid) ? Blocked : Free) = Mid;
		}
		OutShares[Finger] = Free;
	}
}

void USandboxEffectorComponent::WrapJoints(double Wanted, double OutShares[5][3]) const
{
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		OutShares[Finger][0] = OutShares[Finger][1] = OutShares[Finger][2] = Wanted;
	}
	UPrimitiveComponent* Held = Grab.GetComponent();
	const FBodyInstance* Body = Held ? Held->GetBodyInstance(Grab.GetBone()) : nullptr;
	if (!HandMesh || !Body || !Body->IsValidBodyInstance() || Wanted <= 0.0)
	{
		return;
	}
	const FTransform MeshToWorld = HandMesh->GetComponentTransform();
	const FCollisionShape Ball = FCollisionShape::MakeSphere(static_cast<float>(Tuning.MeshWrapFingerCm));
	TArray<FTransform> Local;
	TArray<FTransform> Space;
	const bool bSkin = Tuning.MeshWrapSkinCm > 0.0 && SkinLocal.Num() > 0;
	if (bSkin)
	{
		// The reference pose once; each finger's search poses its own bones over it.
		HandRig.Pose(FSandboxHandCurls(), Local);
		HandRig.ToMeshSpace(Local, Space);
	}
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		// The finger alone (the others open: each finger's joints move only its own bones), its joints at Shares.
		double Shares[5][3] = {};
		// Whether its segment Segment (0 from the base joint to the middle, 1 to the last, 2 to the tip) lies in the held body: its middle
		// and its end, each a ball of mesh_wrap_finger_cm.
		const auto Touches = [&](int32 Segment, const double (&Joints)[3])
		{
			Shares[Finger][0] = Joints[0];
			Shares[Finger][1] = Joints[1];
			Shares[Finger][2] = Joints[2];
			if (bSkin)
			{
				// Its own skin within mesh_wrap_skin_cm of the body; only this finger's bones posed again.
				HandRig.PoseFingerInMesh(CurlsAtJoints(Shares), Finger, Space);
				const float Least = static_cast<float>(FMath::Square(Tuning.MeshWrapSkinCm));
				for (const int32 Point : SkinTellers[Finger * 3 + Segment])
				{
					float Squared = 0.0f;
					FVector OnBody;
					if (SandboxShapes::SquaredDistanceToBody(*Body, MeshToWorld.TransformPosition(Space[SkinBone[Point]].TransformPosition(SkinLocal[Point])), Squared, OnBody) && Squared <= Least)
					{
						return true;
					}
				}
				return false;
			}
			HandRig.Pose(CurlsAtJoints(Shares), Local);
			HandRig.ToMeshSpace(Local, Space);
			const FVector From = Space[HandRig.JointBone(Finger, Segment)].GetLocation();
			const FVector To = Segment < 2 ? Space[HandRig.JointBone(Finger, Segment + 1)].GetLocation() : HandRig.TipInMeshSpace(Space, Finger);
			for (const FVector& Point : { (From + To) * 0.5, To })
			{
				if (SandboxShapes::OverlapTest(*Body, MeshToWorld.TransformPosition(Point), FQuat::Identity, Ball))
				{
					return true;
				}
			}
			return false;
		};
		double Joints[3] = { 0.0, 0.0, 0.0 };
		if (bSkin)
		{
			// As a finger closes on a thing: all its joints together, a step at a time; a segment that touches stops its joint and the
			// ones before it (they hold it against the thing), the joints after it go on.
			bool bStopped[3] = { false, false, false };
			if (Finger > 0 && FitBaseDeg >= 0.0)
			{
				// Closed in the shape the handle was laid for (its base and middle joints in that proportion, the tip open) until a segment
				// touches (the open tip too: bent further it would go into the thing); then the middle joint and the tip go on by themselves.
				const double Base = ShareOfDeg(FitBaseDeg, Tuning.MeshOpenBaseDeg, Tuning.MeshFistBaseDeg);
				const double Middle = ShareOfDeg(FitMiddleDeg, Tuning.MeshOpenMiddleDeg, Tuning.MeshFistMiddleDeg);
				const double Most = Wanted / FMath::Max3(Base, Middle, 1.0e-3);
				for (int32 Step = 1; Step <= WrapSteps; ++Step)
				{
					const double Scale = Most * Step / WrapSteps;
					const double Trial[3] = { Base * Scale, Middle * Scale, 0.0 };
					if (Touches(0, Trial) || Touches(1, Trial) || Touches(2, Trial))
					{
						break;
					}
					FMemory::Memcpy(Joints, Trial, sizeof(Joints));
				}
				bStopped[0] = true;
			}
			for (int32 Step = 1; Step <= WrapSteps && !(bStopped[0] && bStopped[1] && bStopped[2]); ++Step)
			{
				const double Goal = Wanted * Step / WrapSteps;
				while (!(bStopped[0] && bStopped[1] && bStopped[2]))
				{
					double Trial[3];
					for (int32 Joint = 0; Joint < 3; ++Joint)
					{
						Trial[Joint] = bStopped[Joint] ? Joints[Joint] : FMath::Max(Joints[Joint], Goal);
					}
					int32 Hit = INDEX_NONE;
					for (int32 Segment = 0; Segment < 3 && Hit == INDEX_NONE; ++Segment)
					{
						// A segment whose joints are all stopped does not move: a touch of it is one it already had.
						if (!bStopped[Segment])
						{
							Hit = Touches(Segment, Trial) ? Segment : INDEX_NONE;
						}
					}
					if (Hit == INDEX_NONE)
					{
						FMemory::Memcpy(Joints, Trial, sizeof(Joints));
						break;
					}
					for (int32 Joint = 0; Joint <= Hit; ++Joint)
					{
						bStopped[Joint] = true;
					}
				}
			}
			OutShares[Finger][0] = Joints[0];
			OutShares[Finger][1] = Joints[1];
			OutShares[Finger][2] = Joints[2];
			continue;
		}
		// Each phase moves the joints from Segment on together, the ones before it kept where their own phase left them.
		double From = 0.0;
		for (int32 Segment = 0; Segment < 3; ++Segment)
		{
			const auto At = [&](double Share)
			{
				double Trial[3] = { Joints[0], Joints[1], Joints[2] };
				for (int32 Joint = Segment; Joint < 3; ++Joint)
				{
					Trial[Joint] = Share;
				}
				return Touches(Segment, Trial);
			};
			double Free = From;
			double Blocked = Wanted;
			if (!At(Wanted))
			{
				Free = Wanted;
			}
			else
			{
				if (At(From))
				{
					// It starts in the body: opened toward the joint's open angle until it is not (or all the way).
					Blocked = From;
					Free = 0.0;
				}
				// The furthest it closes and touches nothing, by halving: six halvings, 1/64 of the way.
				for (int32 Halving = 0; Halving < 6; ++Halving)
				{
					const double Mid = 0.5 * (Free + Blocked);
					(At(Mid) ? Blocked : Free) = Mid;
				}
			}
			for (int32 Joint = Segment; Joint < 3; ++Joint)
			{
				Joints[Joint] = Free;
			}
			From = Free;
		}
		OutShares[Finger][0] = Joints[0];
		OutShares[Finger][1] = Joints[1];
		OutShares[Finger][2] = Joints[2];
	}
}

void USandboxEffectorComponent::UpdateBodySetup()
{
	if (!IsCapsule())
	{
		Super::UpdateBodySetup();
		return;
	}
	// The player's body is an upright capsule and not a ball: a shape of its own, made once (the engine asks for the
	// body setup again and again, and a body keeps only a weak pointer to the one it was made from). The ball's shape
	// may be one that all balls share, and is not touched.
	const double LengthCm = 2.0 * (Tuning.HalfHeightCm - Tuning.RadiusCm);
	const bool bMade = ShapeBodySetup && !bUseArchetypeBodySetup && ShapeBodySetup->AggGeom.SphylElems.Num() == 1 &&
		ShapeBodySetup->AggGeom.SphereElems.Num() == 0 && FMath::IsNearlyEqual(ShapeBodySetup->AggGeom.SphylElems[0].Length, static_cast<float>(LengthCm));
	if (!bMade)
	{
		bUseArchetypeBodySetup = false;
		ShapeBodySetup = NewObject<UBodySetup>(this, NAME_None, RF_Transient);
		ShapeBodySetup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		ShapeBodySetup->bNeverNeedsCookedCollisionData = true;
		ShapeBodySetup->AggGeom.SphylElems.Add(FKSphylElem(static_cast<float>(Tuning.RadiusCm), static_cast<float>(LengthCm)));
	}
}

FBoxSphereBounds USandboxEffectorComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	return IsCapsule()
		? FBoxSphereBounds(FBox(FVector(-Tuning.RadiusCm, -Tuning.RadiusCm, -Tuning.HalfHeightCm), FVector(Tuning.RadiusCm, Tuning.RadiusCm, Tuning.HalfHeightCm))).TransformBy(LocalToWorld)
		: Super::CalcBounds(LocalToWorld);
}

void USandboxEffectorComponent::ApplyTuning(const FSandboxEffectorTuning& InTuning)
{
	// The radius and the plate are the sizes of bodies that already exist.
	const FSandboxEffectorTuning Made = Tuning;
	Tuning = InTuning;
	Tuning.RadiusCm = Made.RadiusCm;
	Tuning.HalfHeightCm = Made.HalfHeightCm;
	Tuning.PalmLengthCm = Made.PalmLengthCm;
	Tuning.PalmWidthCm = Made.PalmWidthCm;
	Tuning.PalmThicknessCm = Made.PalmThicknessCm;
	Tuning.PalmForwardCm = Made.PalmForwardCm;
	if (!bStarted)
	{
		return;
	}
	SetMassOverrideInKg(NAME_None, static_cast<float>(Tuning.MassKg), /*bOverrideMass*/ true);
	// (The share is 1 for every effector but a foot at rest, and a product with 1 is the number itself.)
	Spring.SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
	Spring.SetAngular(Tuning.AngularStiffnessNmPerRad, Tuning.AngularDampingS, Tuning.MaxTorqueNm);
	if (PalmBody)
	{
		PalmBody->SetMassOverrideInKg(NAME_None, static_cast<float>(Tuning.PalmMassKg), /*bOverrideMass*/ true);
		PalmSpring.SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
		PalmSpring.SetAngular(Tuning.AngularStiffnessNmPerRad, Tuning.AngularDampingS, Tuning.MaxTorqueNm);
	}
	// A thing held keeps the wrist decision 536 gives it (the strike's scale as well) across a reload of the values.
	if (Tuning.HeldTurnRadS > 0.0 && HeldThing.IsValid())
	{
		SetHeldStrength(bStrikeOn && bHeldBlow);
	}
}

void USandboxEffectorComponent::SetForceShare(double Share)
{
	// Never nothing: a cap of zero is "no cap" to the solver, which would be the strongest hand there is.
	const double Wanted = FMath::Clamp(Share, 0.01, 1.0);
	if (Wanted == ForceShare)
	{
		return;
	}
	ForceShare = Wanted;
	if (bStarted)
	{
		// The cap of the spring that holds the hand now; the other one gets it when it takes over (SwitchBody
		// and ApplyTuning set the whole cap, and an effector that changes its body is never one that rests weak).
		ActiveSpring().SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
	}
}

double USandboxEffectorComponent::StiffnessNow() const
{
	// A cap alone does little for a blow: the spring asks for its stiffness times the gap, and a target 15 cm
	// inside a body is 450 N at the hand's 3000 N/m. A blow has a stiffness of its own.
	return bStrikeOn && Tuning.StrikeForceN > Tuning.MaxForceN && Tuning.StrikeStiffnessNPerM > Tuning.StiffnessNPerM
		? Tuning.StiffnessNPerM + StrikeShare * (Tuning.StrikeStiffnessNPerM - Tuning.StiffnessNPerM)
		: Tuning.StiffnessNPerM;
}

double USandboxEffectorComponent::CapNow() const
{
	// The spring's cap as things are: the hand's own, or a blow's while one lasts, and of that the share a
	// source gives the effector (1 for all but a resting foot).
	return (bStrikeOn && Tuning.StrikeForceN > Tuning.MaxForceN ? Tuning.MaxForceN + StrikeShare * (Tuning.StrikeForceN - Tuning.MaxForceN) : Tuning.MaxForceN) * ForceShare;
}

FBodyInstance* USandboxEffectorComponent::ActiveBody() const
{
	return bPalmActive && PalmBody ? PalmBody->GetBodyInstance() : GetBodyInstance();
}

FTransform USandboxEffectorComponent::GetHandTransform() const
{
	const FBodyInstance* Body = ActiveBody();
	if (!Body || !Body->IsValidBodyInstance())
	{
		return FTransform::Identity;
	}
	const FTransform BodyPose = Body->GetUnrealWorldTransform();
	// The ball's pose is the hand's. The plate is held at a point behind its middle.
	return bPalmActive ? FTransform(BodyPose.GetRotation(), BodyPose.TransformPositionNoScale(-PalmOffset())) : BodyPose;
}

FVector USandboxEffectorComponent::GetHandVelocity() const
{
	const FBodyInstance* Body = ActiveBody();
	if (!Body || !Body->IsValidBodyInstance())
	{
		return FVector::ZeroVector;
	}
	if (!bPalmActive)
	{
		return Body->GetUnrealWorldVelocity();
	}
	const FVector Arm = Body->GetUnrealWorldTransform().GetRotation().RotateVector(-PalmOffset());
	return Body->GetUnrealWorldVelocity() + FVector::CrossProduct(Body->GetUnrealWorldAngularVelocityInRadians(), Arm);
}

double USandboxEffectorComponent::GetHandMassKg() const
{
	const FBodyInstance* Body = ActiveBody();
	return Body && Body->IsValidBodyInstance() ? Body->GetBodyMass() : 0.0;
}

void USandboxEffectorComponent::GetProbe(FCollisionShape& OutShape, FVector& OutCenter, FQuat& OutRotation, double& OutThinHalfCm) const
{
	const FBodyInstance* Body = ActiveBody();
	const FTransform BodyPose = Body && Body->IsValidBodyInstance() ? Body->GetUnrealWorldTransform() : FTransform::Identity;
	OutCenter = BodyPose.GetLocation();
	if (bPalmActive)
	{
		const FVector HalfExtent(Tuning.PalmLengthCm * 0.5, Tuning.PalmThicknessCm * 0.5, Tuning.PalmWidthCm * 0.5);
		OutShape = FCollisionShape::MakeBox(HalfExtent);
		OutRotation = BodyPose.GetRotation();
		OutThinHalfCm = HalfExtent.GetMin();
	}
	else
	{
		// A ball looks the same however it is turned; the player's body is a capsule along its own z, as turned as it is.
		const bool bCapsule = IsCapsule();
		OutShape = bCapsule ? FCollisionShape::MakeCapsule(static_cast<float>(Tuning.RadiusCm), static_cast<float>(Tuning.HalfHeightCm)) : FCollisionShape::MakeSphere(GetScaledSphereRadius());
		OutRotation = bCapsule ? BodyPose.GetRotation() : FQuat::Identity;
		OutThinHalfCm = GetScaledSphereRadius();
	}
}

void USandboxEffectorComponent::SetPassesBodies(bool bPass)
{
	bPassesBodies = bPass;
	const ECollisionResponse Response = bPass ? ECR_Ignore : ECR_Block;
	SetCollisionResponseToChannel(ECC_PhysicsBody, Response);
	if (PalmBody)
	{
		PalmBody->SetCollisionResponseToChannel(ECC_PhysicsBody, Response);
	}
}

double USandboxEffectorComponent::DepthInBodiesCm() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	FCollisionShape Shape;
	FVector Center;
	FQuat Rotation;
	double ThinHalfCm = 0.0;
	GetProbe(Shape, Center, Rotation, ThinHalfCm);
	// The kind of body a holding hand passes, the other hand among them; only this hand's own two are left out.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams NotThisHand(SCENE_QUERY_STAT(SandboxHandDepth), /*bTraceComplex*/ false);
	NotThisHand.AddIgnoredComponent(static_cast<const UPrimitiveComponent*>(this));
	if (PalmBody)
	{
		NotThisHand.AddIgnoredComponent(static_cast<const UPrimitiveComponent*>(PalmBody.Get()));
	}
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, Rotation, Objects, Shape, NotThisHand);
	return SandboxShapes::DeepestOverlapCm(Overlaps, Center, Rotation, Shape);
}

bool USandboxEffectorComponent::WouldOverlap(bool bAsPalm) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	const FTransform HandPose = GetHandTransform();
	const FVector HalfExtent(Tuning.PalmLengthCm * 0.5, Tuning.PalmThicknessCm * 0.5, Tuning.PalmWidthCm * 0.5);
	const FCollisionShape Shape = bAsPalm ? FCollisionShape::MakeBox(HalfExtent) : FCollisionShape::MakeSphere(GetUnscaledSphereRadius());
	const FVector Center = bAsPalm ? HandPose.TransformPositionNoScale(PalmOffset()) : HandPose.GetLocation();
	// By object type: a character's bodies do not answer the visibility channel. The hands themselves are left out.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams NotTheHands(SCENE_QUERY_STAT(SandboxHandRoom), /*bTraceComplex*/ false);
	NotTheHands.AddIgnoredActor(GetOwner());
	return World->OverlapAnyTestByObjectType(Center, bAsPalm ? HandPose.GetRotation() : FQuat::Identity, Objects, Shape, NotTheHands);
}

bool USandboxEffectorComponent::MakePalmBody()
{
	if (PalmBody)
	{
		return true;
	}
	PalmBody = NewObject<USandboxPalmComponent>(GetOwner());
	PalmBody->Hand = this;
	PalmBody->SetBoxExtent(FVector(Tuning.PalmLengthCm * 0.5, Tuning.PalmThicknessCm * 0.5, Tuning.PalmWidthCm * 0.5), /*bUpdateOverlaps*/ false);
	PalmBody->SetWorldTransform(GetHandTransform());
	PalmBody->RegisterComponent();
	PalmBody->OnComponentHit.AddUniqueDynamic(this, &USandboxEffectorComponent::OnEffectorHit);
	if (bPassesBodies)
	{
		PalmBody->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	}
	return PalmBody->IsRegistered();
}

void USandboxEffectorComponent::SwitchBody(bool bToPalm)
{
	if (bToPalm == bPalmActive || (bToPalm && !MakePalmBody()))
	{
		return;
	}
	// The hand as it is now: where, how turned, and how it moves.
	const FBodyInstance* From = ActiveBody();
	const FTransform HandPose = GetHandTransform();
	const FVector Linear = GetHandVelocity();
	const FVector Angular = From && From->IsValidBodyInstance() ? From->GetUnrealWorldAngularVelocityInRadians() : FVector::ZeroVector;
	const FVector Arm = HandPose.GetRotation().RotateVector(PalmOffset());

	if (bToPalm)
	{
		// The ball steps aside: no spring, no collision, not simulated. The plate takes its pose and motion.
		Spring.Detach();
		SetSimulatePhysics(false);
		SetCollisionEnabled(ECollisionEnabled::NoCollision);

		PalmBody->SetWorldLocationAndRotation(HandPose.GetLocation() + Arm, HandPose.GetRotation(), /*bSweep*/ false, nullptr, ETeleportType::ResetPhysics);
		PalmBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		PalmBody->SetSimulatePhysics(true);
		PalmBody->SetMassOverrideInKg(NAME_None, static_cast<float>(Tuning.PalmMassKg), /*bOverrideMass*/ true);
		if (FBodyInstance* Plate = PalmBody->GetBodyInstance())
		{
			Plate->SetLinearVelocity(Linear + FVector::CrossProduct(Angular, Arm), /*bAddToCurrent*/ false);
			Plate->SetAngularVelocityInRadians(Angular, /*bAddToCurrent*/ false);
			PalmSpring.Attach(Plate, FTransform(-PalmOffset()), this, /*bAngular*/ true);
			PalmSpring.SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
			PalmSpring.SetAngular(Tuning.AngularStiffnessNmPerRad, Tuning.AngularDampingS, Tuning.MaxTorqueNm);
		}
	}
	else
	{
		PalmSpring.Detach();
		PalmBody->SetSimulatePhysics(false);
		PalmBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);

		SetWorldLocationAndRotation(HandPose.GetLocation(), HandPose.GetRotation(), /*bSweep*/ false, nullptr, ETeleportType::ResetPhysics);
		SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		SetSimulatePhysics(true);
		SetMassOverrideInKg(NAME_None, static_cast<float>(Tuning.MassKg), /*bOverrideMass*/ true);
		if (FBodyInstance* Ball = GetBodyInstance())
		{
			Ball->SetLinearVelocity(Linear, /*bAddToCurrent*/ false);
			Ball->SetAngularVelocityInRadians(Angular, /*bAddToCurrent*/ false);
			Spring.Attach(Ball, FTransform::Identity, this, /*bAngular*/ true);
			Spring.SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
			Spring.SetAngular(Tuning.AngularStiffnessNmPerRad, Tuning.AngularDampingS, Tuning.MaxTorqueNm);
		}
	}
	bPalmActive = bToPalm;
	++Stats.ShapeChanges;

	// What is seen rides on the body that is the hand (which of the two is shown is settled in Update).
	if (PalmVisual)
	{
		PalmVisual->AttachToComponent(bPalmActive ? static_cast<USceneComponent*>(PalmBody) : this, FAttachmentTransformRules::KeepRelativeTransform);
		PalmVisual->SetRelativeLocation(bPalmActive ? FVector::ZeroVector : PalmOffset());
	}
	AttachHandMesh();
}

void USandboxEffectorComponent::Update(float DeltaTime)
{
	SANDBOX_SCOPE(HandUpdate);
	FBodyInstance* Body = bStarted ? ActiveBody() : nullptr;
	if (!Body || !Body->IsValidBodyInstance())
	{
		return;
	}
	// How strongly the target is to be followed from this step on (1 for all but a resting foot).
	SetForceShare(Target.Strength);
	// A blow. A hand that came fast and has met something has, for a moment, the arm's push behind it: a
	// higher force cap (effectors.hand.strike_force_n for strike_s). A hand that pushes, holds or drags has
	// the cap it always had. Without it a punch was as hard as the time it stayed in the body, at 300 N.
	UpdateHeldThing();
	if (Grab.IsAttached() && !bHeldBlow)
	{
		// A hand that holds something strikes with nothing, and a blow that was landing as it took hold does
		// not come back when it lets go. (What a thing in the hand strikes is a blow of its own, OnHeldHit.)
		StrikeLeftS = 0.0;
	}
	if (StrikeLeftS > 0.0)
	{
		if (!bStrikeOn)
		{
			bStrikeOn = true;
			++Stats.Strikes;
			ActiveSpring().SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
			SetHeldStrength(bHeldBlow);
		}
		StrikeLeftS -= DeltaTime;
	}
	else if (bStrikeOn)
	{
		bStrikeOn = false;
		StrikeLeftS = 0.0;
		bStrikeReturning = Tuning.StrikeReturnCm > 0.0;
		ActiveSpring().SetLinear(StiffnessNow(), Tuning.DampingS, CapNow());
		SetHeldStrength(false);
		bHeldBlow = false;
	}
	// The contacts reported since the last Update belong to the step that has just ended.
	LastFrameImpulseNs = ImpulseFrame == Frame ? FrameImpulseNs : FVector::ZeroVector;
	Stats.LastFrameImpulseNs = LastFrameImpulseNs.Size();
	++Frame;
	FrameDt = DeltaTime;

	// A hand left far behind (the camera went through a wall) could only come back through the wall. It is
	// put on its target instead, at rest. That is not physics, so it is counted.
	if (FVector::Dist(GetHandTransform().GetLocation(), Target.Location) > Tuning.SnapDistanceCm)
	{
		if (Grab.IsAttached())
		{
			// What the hand holds is not carried along.
			Grab.Detach();
			GrabForceN = 0.0;
			bGripCounted = true;
			++Stats.GrabSlips;
		}
		if (bPalmActive)
		{
			PalmBody->SetWorldLocationAndRotation(Target.Location + Target.Rotation.RotateVector(PalmOffset()), Target.Rotation, /*bSweep*/ false, nullptr, ETeleportType::ResetPhysics);
		}
		else
		{
			SetWorldLocationAndRotation(Target.Location, Target.Rotation, /*bSweep*/ false, nullptr, ETeleportType::ResetPhysics);
		}
		Body->SetLinearVelocity(FVector::ZeroVector, /*bAddToCurrent*/ false);
		Body->SetAngularVelocityInRadians(FVector::ZeroVector, /*bAddToCurrent*/ false);
		++Stats.Snaps;
		// (Decision 521: the target's turn is not measured across the snap.)
		bSpinPrev = false;
	}

	// Fist or open hand, by the grip.
	const bool bWasFist = bFist;
	if (Target.Grip > Tuning.FistGrip + Tuning.FistGripSlack)
	{
		bFist = true;
	}
	else if (Target.Grip < Tuning.FistGrip - Tuning.FistGripSlack)
	{
		bFist = false;
	}
	if (Grab.IsAttached() || (Tuning.Grab > 0.5 && bFist && !bWasFist))
	{
		UpdateGrab(DeltaTime, bFist && !bWasFist);
	}
	// A hand that held something collides with bodies again once it has let go and lies in none, or no deeper
	// in one than it rests on what it presses (effectors.hand.grab_clear_cm): put back while it is deep in
	// one, it would be thrown out of it; left passing while it only touches, it would sink into what it has
	// just let go of, toward a target that is a little way inside.
	// Decision 536: a thing thrown from a wrist that turns it with the hand leaves round the hand, its handle swinging back past the fist:
	// a hand that has opened its grip on a thing still passes bodies for up to LetGoPassFrames, while the thing is within ThrowClearCm of
	// the hand's middle, or it strikes what it has just thrown. Not after a slip, an overload or a snap (the fist still closed), and never
	// longer than the thing is at the hand: a hand that lets go on a body passes it no further than the thing's own reach. (In the frame
	// the grip opens the thing is still HeldThing: UpdateHeldThing, which notes the letting go, runs at the start of the next update.)
	constexpr int64 LetGoPassFrames = 9;
	constexpr double ThrowClearCm = 12.0;
	if (Tuning.HeldTurnRadS > 0.0 && HeldThing.IsValid() && !Grab.IsAttached() && !bFist)
	{
		LetGoThing = HeldThing;
		LetGoFrame = Frame;
	}
	bool bThrowing = false;
	if (Tuning.HeldTurnRadS > 0.0 && !Grab.IsAttached() && Frame - LetGoFrame <= LetGoPassFrames)
	{
		if (const UPrimitiveComponent* Thrown = LetGoThing.Get())
		{
			FVector Closest;
			const float Gap = Thrown->GetDistanceToCollision(GetHandTransform().GetLocation(), Closest);
			bThrowing = Gap >= 0.0f && Gap < ThrowClearCm;
		}
	}
	if (bPassesBodies && !Grab.IsAttached() && !bThrowing && DepthInBodiesCm() <= Tuning.GrabClearCm)
	{
		SetPassesBodies(false);
	}
	// And, where the open hand is a body, the body that goes with it. The two have other shapes: a ball put
	// where a plate lies flat on a chest would be 3 cm inside the chest and be thrown out of it. So the hand
	// changes its body only where the other one has room, and waits until then. A grip that closes on something
	// is counted: that hand is not making a fist.
	// A hand that holds something stays the body it took hold with.
	const bool bWantPalm = Grab.IsAttached() ? bPalmActive : !bFist && Tuning.PalmCollides > 0.5;
	if (bWantPalm == bPalmActive)
	{
		bGripCounted = false;
	}
	else if (!WouldOverlap(bWantPalm))
	{
		SwitchBody(bWantPalm);
		bGripCounted = false;
		Body = ActiveBody();
		if (!Body || !Body->IsValidBodyInstance())
		{
			return;
		}
	}
	else if (!bWantPalm && !bGripCounted)
	{
		bGripCounted = true;
		++Stats.GripsOnBody;
		// What the closing hand touched in its last three frames is what it closed on (a fixed design constant, decision 261).
		constexpr int64 GripTouchFrames = 3;
		Stats.LastGripped = LastTouchedFrame >= Frame - GripTouchFrames ? LastTouched : NAME_None;
	}
	if (bPalmActive)
	{
		// The ball is not the hand now; it is kept where the hand is for whoever looks at the component.
		const FTransform HandPose = GetHandTransform();
		SetWorldLocationAndRotation(HandPose.GetLocation(), HandPose.GetRotation(), /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
	}

	// What is seen: the plate while the hand is open, and also while the plate is the body though the grip has
	// closed (a grip closed on something: the hand is still lying there as a plate); the ball otherwise.
	// With the visible hand (effectors.hand.mesh) both stay hidden and the fingers follow the grip.
	const bool bShowPlate = !bFist || bPalmActive;
	if (HandMesh)
	{
		UpdateHandMesh(DeltaTime);
	}
	else
	{
		if (PalmVisual && PalmVisual->IsVisible() != bShowPlate)
		{
			PalmVisual->SetVisibility(bShowPlate);
		}
		if (Visual && Visual->IsVisible() == bPalmActive)
		{
			Visual->SetVisibility(!bPalmActive);
		}
	}

	// A blow is carried through. A player's own hand stops where it sees the body's surface and is on its way
	// back a frame later, and a fist that follows it delivers its own 1.5 kg and little else (8 to 34 N*s in the
	// owner's session in the headset, where a scripted punch that goes 15 cm into the body brings 77 to 113).
	// While a blow lasts the fist is asked to be at least so far beyond where it landed, the way it came: as
	// much of effectors.hand.strike_through_cm as the blow has of its strength. A target that is further on
	// than that (a hand that pushes on) is followed as it is; one that is short of it, or on its way back, is
	// moved up to it along the blow's way and loses its speed backward (which would brake the fist through
	// the spring's damping). The body is in the way: what is seen is a fist that presses on for a moment and
	// then goes back to the hand.
	// Decision 521 (effectors.hand.spin_target): the spin the angular drive is damped toward, the target's turn from the frame before over
	// the frame's time. A turn of more than MaxSpinStepRad in one frame is a jump of the target (a snap turn, a new take), not a hand's.
	FVector SpinRadS = FVector::ZeroVector;
	const bool bSpin = Tuning.SpinTarget > 0.5;
	if (bSpin)
	{
		// A person's hand turns at most about 30 rad/s, 19 degrees a frame at 90 Hz; a snap turn is 30 degrees in one.
		constexpr double MaxSpinStepRad = 0.436;
		if (bSpinPrev && FrameDt > 0.0)
		{
			FQuat Delta = (Target.Rotation * SpinPrevRotation.Inverse()).GetNormalized();
			if (Delta.W < 0.0)
			{
				Delta = FQuat(-Delta.X, -Delta.Y, -Delta.Z, -Delta.W);
			}
			FVector Axis;
			double Angle = 0.0;
			Delta.ToAxisAndAngle(Axis, Angle);
			if (Angle > 0.0 && Angle <= MaxSpinStepRad)
			{
				SpinRadS = Axis * (Angle / FrameDt);
			}
		}
		SpinPrevRotation = Target.Rotation;
		bSpinPrev = true;
	}
	else
	{
		// (Switched on again later, the turn is measured from then on, not from the frame it was last on.)
		bSpinPrev = false;
	}
	if (bStrikeOn)
	{
		const double AlongCm = FVector::DotProduct(Target.Location - StrikePoint, StrikeDirection);
		const double ShortCm = FMath::Max(Tuning.StrikeThroughCm * StrikeShare - AlongCm, 0.0);
		const double BackCmS = ShortCm > 0.0 ? FMath::Min(FVector::DotProduct(Target.Velocity, StrikeDirection), 0.0) : 0.0;
		if (bSpin)
		{
			ActiveSpring().SetTarget(Target.Location + StrikeDirection * ShortCm, Target.Rotation, Target.Velocity - StrikeDirection * BackCmS, SpinRadS);
		}
		else
		{
			ActiveSpring().SetTarget(Target.Location + StrikeDirection * ShortCm, Target.Rotation, Target.Velocity - StrikeDirection * BackCmS);
		}
	}
	else if (bSpin)
	{
		ActiveSpring().SetTarget(Target.Location, Target.Rotation, Target.Velocity, SpinRadS);
	}
	else
	{
		ActiveSpring().SetTarget(Target.Location, Target.Rotation, Target.Velocity);
	}
	if (bStrikeReturning && ActiveSpring().GetGapCm() < Tuning.StrikeReturnCm)
	{
		bStrikeReturning = false;
	}
	Stats.MaxGapCm = FMath::Max(Stats.MaxGapCm, ActiveSpring().GetGapCm());
	Stats.MaxDemandN = FMath::Max(Stats.MaxDemandN, ActiveSpring().GetDemandN());
	StepStartVelocityCmS = bPalmActive ? GetHandVelocity() : Body->GetUnrealWorldVelocity();
	StepStartSpeedCmS = StepStartVelocityCmS.Size();
	Stats.MaxSpeedCmS = FMath::Max(Stats.MaxSpeedCmS, StepStartSpeedCmS);
}

void USandboxEffectorComponent::UpdateGrab(float DeltaTime, bool bGripClosed)
{
	SANDBOX_SCOPE(HandUpdateGrab);
	GrabForceN = 0.0;
	if (Grab.IsAttached())
	{
		// Let go: the grip opened, what was held is gone, or the hand has been too far behind its target for
		// too long. The last is a grip that slips: the hand's spring is at its cap from about 10 cm on (300 N at 3000 N/m in the files), sooner while it moves, so
		// a hand left further behind pulls no harder, it only is no longer where the player's hand is.
		const double GapCm = FVector::Dist(GetHandTransform().GetLocation(), Target.Location);
		GrabSlipS = Tuning.GrabSlipCm > 0.0 && GapCm > Tuning.GrabSlipCm ? GrabSlipS + DeltaTime : 0.0;
		// And the joint's own load. The hand's spring is capped, so the joint carries more than that cap only
		// when something else holds the hand back: a body that rolls onto the hand, a hand caught at a table's
		// edge. Such a load, kept up, tears the grip open; a jolt of a frame or two does not.
		const UPhysicsSettings* Physics = UPhysicsSettings::Get();
		const int32 Substeps = Physics && Physics->bSubstepping && Physics->MaxSubstepDeltaTime > 0.0f
			? FMath::Clamp(FMath::CeilToInt32(DeltaTime / Physics->MaxSubstepDeltaTime - 1.0e-3f), 1, FMath::Max(Physics->MaxSubsteps, 1)) : 1;
		const double ForceN = Grab.GetForceN(DeltaTime / Substeps);
		GrabOverloadS = Tuning.GrabMaxForceN > 0.0 && ForceN > Tuning.GrabMaxForceN ? GrabOverloadS + DeltaTime : 0.0;
		if (bHeldBlow)
		{
			// A blow with the thing pulls harder than a hand may for its 0.15 s, and carries the hand past its target: neither is a grip that slips.
			GrabSlipS = 0.0;
			GrabOverloadS = 0.0;
		}
		if (!Grab.IsHolding())
		{
			++Stats.GrabsLost;
			Grab.Detach();
			bGripCounted = true;
		}
		else if (!bFist)
		{
			Grab.Detach();
		}
		else if (GrabSlipS > 0.0 && GrabSlipS >= Tuning.GrabSlipS)
		{
			// The grip is still closed, and where the open hand is a body it now waits for room to be a fist:
			// that wait is not a grip that closed on something, and is not counted as one.
			++Stats.GrabSlips;
			Grab.Detach();
			bGripCounted = true;
		}
		else if (GrabOverloadS > 0.0 && GrabOverloadS >= Tuning.GrabOverloadS)
		{
			++Stats.GrabOverloads;
			Grab.Detach();
			bGripCounted = true;
		}
		else
		{
			++Stats.GrabFrames;
			GrabDrawLeftS = FMath::Max(GrabDrawLeftS - DeltaTime, 0.0);
			if (GrabDrawLeftS <= 0.0)
			{
				Stats.MaxGrabStretchCm = FMath::Max(Stats.MaxGrabStretchCm, Grab.GetStretchCm());
			}
			Stats.MaxGrabForceN = FMath::Max(Stats.MaxGrabForceN, ForceN);
			Stats.GrabForceSumN += ForceN;
			GrabForceN = ForceN;
		}
		return;
	}
	// Take hold: the grip has just closed, and a simulated body is within reach of the hand.
	UPrimitiveComponent* Near = nullptr;
	FName NearBone;
	if (!bGripClosed || !FindGrabbable(Near, NearBone))
	{
		return;
	}
	// Held at the hand's own point, which the held body turns about. And from here on the hand holds a point
	// and is no shape among simulated bodies: jointed to one segment of a trunk and pulled along it, a hand
	// that still collided was caught against the next segment, and its joint carried 556 N of a 300 N hand
	// (measured; the grip was torn open within a second). What it holds does not move against it anyway.
	// A limb of a character is held at that point and turns freely about it. A thing is also held in the
	// direction it was taken in, so that it follows the hand's turning: a stick that only hung from the hand
	// could not be struck with.
	const bool bThing = !Near->IsA<USkeletalMeshComponent>();
	// A thing may name a handle (a component of its actor with the tag "SandboxHandle"): taken within reach of
	// it, the thing is held by the handle, and the joint draws the handle into the hand. The hand does not know
	// what the thing is; it knows that it has a place to be held by.
	FVector HandPoint = GetHandTransform().GetLocation();
	FVector HandlePoint = FVector::ZeroVector;
	bool bByHandle = false;
	// A handle also gives the thing a line to be held along: its x through it (a stick's length).
	FVector LinePoint = FVector::ZeroVector;
	FVector LineAxis = FVector::ZeroVector;
	bool bLine = false;
	// Another hand of this rig that already holds the same body: the thing is taken in two hands, and this hand takes it where it closes,
	// not by the handle, which is in the other's fist (decision 484).
	bool bHeldByOther = false;
	if (bThing && GetOwner())
	{
		for (const UActorComponent* Component : GetOwner()->GetComponents())
		{
			const USandboxEffectorComponent* Other = Cast<USandboxEffectorComponent>(Component);
			if (Other && Other != this && Other->Grab.IsAttached() && Other->Grab.GetComponent() == Near && Other->Grab.GetBone() == NearBone)
			{
				bHeldByOther = true;
			}
		}
	}
	if (bThing && Tuning.GrabHandleCm > 0.0 && Near->GetOwner())
	{
		double BestCm = Tuning.GrabHandleCm;
		for (const UActorComponent* Component : Near->GetOwner()->GetComponents())
		{
			const USceneComponent* Handle = Cast<USceneComponent>(Component);
			// A handle of the body that is being taken, not of another body of the same actor.
			if (Handle && Handle->GetAttachParent() == Near && Handle->ComponentHasTag(TEXT("SandboxHandle")))
			{
				const double AwayCm = FVector::Dist(Handle->GetComponentLocation(), HandPoint);
				if (!bLine || AwayCm <= BestCm)
				{
					LinePoint = Handle->GetComponentLocation();
					LineAxis = Handle->GetComponentQuat().GetAxisX();
					bLine = true;
				}
				if (!bHeldByOther && AwayCm <= BestCm)
				{
					BestCm = AwayCm;
					HandlePoint = Handle->GetComponentLocation();
					bByHandle = true;
				}
			}
		}
	}
	// effectors.hand.grab_handle_grip (decisions 483 and 484): a thing with a handle is taken in the fist, its line across the palm, and
	// not as it lay: by the handle, the thing's longer part (the way from the handle to its centre of mass) out of the thumb's side; anywhere
	// else on its line (a second hand on a stick the first holds), at the point of the line nearest the fist, turned the least way, so
	// that the hand's own turn says which way its thumb points along the stick. The joint draws that point into the fist.
	FQuat ThingInHand = FQuat::Identity;
	FVector ThingPoint = HandlePoint;
	bool bInFist = false;
	FVector GripPoint;
	FVector GripAxis;
	FVector GripPalm;
	const FBodyInstance* NearBody = Near->GetBodyInstance(NearBone);
	if (bLine && Tuning.GrabHandleGrip > 0.5 && NearBody && GripOnHand(GripPoint, GripAxis, &GripPalm))
	{
		const FTransform Hand = GetHandTransform();
		const FVector AxisWorld = Hand.TransformVectorNoScale(GripAxis);
		FVector GripWorld = Hand.TransformPositionNoScale(GripPoint);
		ThingPoint = bByHandle ? HandlePoint : LinePoint + LineAxis * FVector::DotProduct(GripWorld - LinePoint, LineAxis);
		const double Least = FVector::DotProduct(LineAxis, AxisWorld) >= 0.0 ? 1.0 : -1.0;
		const double ToMiddle = FVector::DotProduct(NearBody->GetCOMPosition() - ThingPoint, LineAxis);
		const double Sign = bHeldByOther || FMath::Abs(ToMiddle) <= 1.0 ? Least : FMath::Sign(ToMiddle);
		const FQuat Turn = FQuat::FindBetweenNormals(LineAxis * Sign, AxisWorld);
		ThingInHand = Hand.GetRotation().Inverse() * (Turn * NearBody->GetUnrealWorldTransform().GetRotation());
		double HalfCm = 0.0;
		if (Tuning.GrabGripFit > 0.5)
		{
			// The handle's half thickness on the side that will face the palm, in the pose it lies in now (the turn taken back): from a point
			// HandleProbeCm off the line that way, the distance to its shapes (a query that reads only). Its surface then lies on the skin.
			const FVector PalmWorld = Hand.TransformVectorNoScale(GripPalm);
			const FVector Toward = Turn.Inverse().RotateVector(-PalmWorld).GetSafeNormal();
			float Squared = 0.0f;
			FVector OnBody;
			if (SandboxShapes::SquaredDistanceToBody(*NearBody, ThingPoint + Toward * HandleProbeCm, Squared, OnBody))
			{
				HalfCm = FMath::Clamp(HandleProbeCm - FMath::Sqrt(static_cast<double>(Squared)), 0.0, HandleProbeCm);
			}
			FVector InFingers = FVector::ZeroVector;
			FVector AlongFingers = FVector::ZeroVector;
			FitBaseDeg = FitMiddleDeg = -1.0;
			bGripLineHeld = Tuning.GrabGripFit > 2.5 && GripBySearch(HalfCm, InFingers, AlongFingers, GripLineShares);
			if (Tuning.GrabGripFit > 2.5 ? bGripLineHeld
				: Tuning.GrabGripFit > 1.5 && GripInFingers(HalfCm, InFingers, AlongFingers, FitBaseDeg, FitMiddleDeg))
			{
				// Laid where a tight grip's fingers hold it (decision 495), and turned onto that line.
				GripPoint = InFingers;
				FVector NewAxis = Hand.TransformVectorNoScale(AlongFingers);
				// effectors.hand.grab_line_sense: the line the way of the grip axis Sign was chosen against (the left hand's search points
				// it the other way, and the thing would be turned end for end onto it).
				if (Tuning.GrabLineSense > 0.5 && FVector::DotProduct(NewAxis, AxisWorld) < 0.0)
				{
					NewAxis = -NewAxis;
					AlongFingers = -AlongFingers;
				}
				const FQuat NewTurn = FQuat::FindBetweenNormals(LineAxis * Sign, NewAxis);
				ThingInHand = Hand.GetRotation().Inverse() * (NewTurn * NearBody->GetUnrealWorldTransform().GetRotation());
				GripAxis = AlongFingers;
			}
			else
			{
				GripPoint += GripPalm * (Tuning.GrabGripSkinCm + HalfCm);
			}
			GripWorld = Hand.TransformPositionNoScale(GripPoint);
		}
		HandPoint = GripWorld;
		bInFist = true;
		const FQuat AsLay = Hand.GetRotation().Inverse() * NearBody->GetUnrealWorldTransform().GetRotation();
		UE_LOG(LogSandbox, Display, TEXT("Effector %s: a thing taken in the fist %s at %s on the hand (its handle %.2f cm thick to the palm), along %s, %.1f cm from where the fist closed; the thing turned in the hand from %s to %s (x, y, z, w)"),
			*Id.ToString(), bByHandle ? TEXT("by its handle") : bHeldByOther ? TEXT("beside the other hand") : TEXT("on its line"), *GripPoint.ToCompactString(), HalfCm,
			*GripAxis.ToCompactString(), FVector::Dist(GripWorld, ThingPoint), *FVector4(AsLay.X, AsLay.Y, AsLay.Z, AsLay.W).ToString(),
			*FVector4(ThingInHand.X, ThingInHand.Y, ThingInHand.Z, ThingInHand.W).ToString());
	}
	if (Grab.Attach(ActiveBody(), HandPoint, Near, NearBone, this,
		bThing ? Tuning.GrabHoldNmPerRad : 0.0, Tuning.GrabHoldDampingS, Tuning.GrabHoldMaxTorqueNm, bByHandle || bInFist ? &ThingPoint : nullptr,
		bInFist ? &ThingInHand : nullptr))
	{
		Stats.HandleGrabs += bByHandle ? 1 : 0;
		// While the handle is drawn in, the two held points are apart by design: that is not the joint giving way.
		GrabDrawLeftS = bByHandle || bInFist ? Tuning.GrabDrawS : 0.0;
		SetPassesBodies(true);
		++Stats.Grabs;
		Stats.LastGrabbed = !NearBone.IsNone() ? NearBone : Near->GetOwner() ? Near->GetOwner()->GetFName() : NAME_None;
		GrabSlipS = 0.0;
		GrabOverloadS = 0.0;
	}
}

bool USandboxEffectorComponent::FindGrabbable(UPrimitiveComponent*& OutComponent, FName& OutBone) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// Everything the hand's shape, made larger by the reach, lies in. A hand that presses on a body is in
	// reach of it, and so is one that hovers a little off it: a soft part gives way to a touch (a head on its
	// neck leans back from a hand), and a player in a headset closes the grip where the hand looks to be.
	FCollisionShape Shape;
	FVector Center;
	FQuat Rotation;
	double ThinHalfCm = 0.0;
	GetProbe(Shape, Center, Rotation, ThinHalfCm);
	const float ReachCm = static_cast<float>(Tuning.GrabReachCm);
	const FCollisionShape Wider = Shape.IsBox() ? FCollisionShape::MakeBox(Shape.GetExtent() + FVector(ReachCm)) : FCollisionShape::MakeSphere(Shape.GetSphereRadius() + ReachCm);
	// By object type: a character's bodies do not answer the visibility channel. Only the kind of body a
	// holding hand passes (SetPassesBodies): one of another kind would be jointed to a hand that still collides
	// with it. Not the hands' own bodies: two hands that meet do not hold on to each other.
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams NotTheHands(SCENE_QUERY_STAT(SandboxGrabReach), /*bTraceComplex*/ false);
	NotTheHands.AddIgnoredActor(GetOwner());
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, Rotation, Objects, Wider, NotTheHands);

	// Of those, the simulated body nearest to the hand's own point. A skeletal mesh answers the query as one
	// thing, without saying which of its bodies it was (the item index is not filled in), so each of its
	// bodies is asked.
	const FVector HandPoint = GetHandTransform().GetLocation();
	double BestSquared = TNumericLimits<double>::Max();
	OutComponent = nullptr;
	const auto Consider = [&](UPrimitiveComponent* Component, const FBodyInstance* Body, FName Bone)
	{
		if (!Body || !Body->IsValidBodyInstance() || !Body->IsInstanceSimulatingPhysics())
		{
			return;
		}
		FVector OnBody;
		float Squared = 0.0f;
		// A shape the engine cannot measure to counts as far, and is still taken when it is the only one.
		// (To the shapes that collide: a shape may be there for the body's mass alone, SandboxShapes.)
		const double DistanceSquared = SandboxShapes::SquaredDistanceToBody(*Body, HandPoint, Squared, OnBody) ? Squared : TNumericLimits<float>::Max();
		if (DistanceSquared < BestSquared)
		{
			BestSquared = DistanceSquared;
			OutComponent = Component;
			OutBone = Bone;
		}
	};
	TArray<const UPrimitiveComponent*, TInlineAllocator<4>> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		if (!Component || Seen.Contains(Component))
		{
			continue;
		}
		Seen.Add(Component);
		if (const USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Component))
		{
			for (const FBodyInstance* Part : Skeletal->Bodies)
			{
				const UBodySetup* Setup = Part ? Part->GetBodySetup() : nullptr;
				if (Setup && Part->IsValidBodyInstance() && SandboxShapes::OverlapTest(*Part, Center, Rotation, Wider))
				{
					Consider(Component, Part, Setup->BoneName);
				}
			}
		}
		else
		{
			Consider(Component, Component->GetBodyInstance(), NAME_None);
		}
	}
	return OutComponent != nullptr;
}

FVector USandboxEffectorComponent::GetGrabPullN() const
{
	return Grab.IsAttached() ? (ActiveSpring().GetTargetLocation() - GetHandTransform().GetLocation()).GetSafeNormal() * GrabForceN : FVector::ZeroVector;
}

void USandboxEffectorComponent::UpdateHeldThing()
{
	UPrimitiveComponent* Wanted = Tuning.StrikeHeld > 0.5 && Grab.IsAttached() ? Grab.GetComponent() : nullptr;
	if (Wanted && Wanted->IsA<USkeletalMeshComponent>())
	{
		Wanted = nullptr;
	}
	// (A held thing destroyed, a reset's new props, leaves HeldThing null as Wanted is: the firm wrist is let go all the same.)
	if (HeldThing.Get() != Wanted || (!Wanted && HeldTurnInertiaKgM2 > 0.0))
	{
		if (UPrimitiveComponent* Old = HeldThing.Get())
		{
			Old->OnComponentHit.RemoveDynamic(this, &USandboxEffectorComponent::OnHeldHit);
		}
		HeldThing = Wanted;
		HeldImpulseFrame = -10;
		HeldTurnInertiaKgM2 = 0.0;
		if (Wanted)
		{
			Wanted->OnComponentHit.AddUniqueDynamic(this, &USandboxEffectorComponent::OnHeldHit);
			// Decision 536: the thing's inertia about the hand, its largest principal one about its centre of mass and its mass that far
			// from the hand (kg*cm^2 in the engine). The largest, since a swing may turn it about any axis but its own length. A thing
			// heavier than effectors.hand.held_turn_max_kg (a chair, a crate) is not swung by the wrist and keeps the wrist's own values.
			if (const FBodyInstance* Taken = Wanted->GetBodyInstance(Grab.GetBone()); Taken && Taken->IsValidBodyInstance() &&
				Taken->GetBodyMass() <= Tuning.HeldTurnMaxKg)
			{
				const FVector Own = Taken->GetBodyInertiaTensor();
				const double ArmCm = FVector::Dist(Taken->GetCOMPosition(), GetHandTransform().GetLocation());
				HeldTurnInertiaKgM2 = (Own.GetMax() + Taken->GetBodyMass() * ArmCm * ArmCm) * 1.0e-4;
			}
		}
		if (Tuning.HeldTurnRadS > 0.0)
		{
			if (Wanted)
			{
				SetHeldStrength(bStrikeOn && bHeldBlow);
			}
			else
			{
				ActiveSpring().SetAngular(Tuning.AngularStiffnessNmPerRad, Tuning.AngularDampingS, Tuning.MaxTorqueNm);
			}
		}
	}
	if (const FBodyInstance* Held = Wanted ? Wanted->GetBodyInstance(Grab.GetBone()) : nullptr)
	{
		HeldVelocityCmS = Held->GetUnrealWorldVelocity();
		HeldAngularRadS = Held->GetUnrealWorldAngularVelocityInRadians();
		HeldComCm = Held->GetCOMPosition();
	}
}

void USandboxEffectorComponent::SetHeldStrength(bool bBlow)
{
	const double Scale = bBlow ? 1.0 + StrikeShare * (Tuning.StrikeHoldScale - 1.0) : 1.0;
	// Decision 536: a held thing's inertia turned at effectors.hand.held_turn_rad_s wants this stiffness of the wrist and of the hold;
	// each is raised to it when its own is less (and by the blow's scale when that is more), its torque as far as the cap. With
	// held_turn_rad_s 0 (or nothing held) this is the blow's scale alone, as it always was.
	const double WantedNmPerRad = Tuning.HeldTurnRadS * Tuning.HeldTurnRadS * (HeldThing.IsValid() ? HeldTurnInertiaKgM2 : 0.0);
	const auto Firm = [&](double OwnNmPerRad, double OwnTorqueNm, double& OutNmPerRad, double& OutTorqueNm)
	{
		const double Held = OwnNmPerRad > 0.0 ? FMath::Max(1.0, WantedNmPerRad / OwnNmPerRad) : 1.0;
		OutNmPerRad = OwnNmPerRad * FMath::Max(Held, Scale);
		OutTorqueNm = FMath::Max(OwnTorqueNm * Scale, FMath::Min(OwnTorqueNm * Held, FMath::Max(Tuning.HeldTurnMaxTorqueNm, OwnTorqueNm)));
	};
	double HoldNmPerRad = 0.0, HoldTorqueNm = 0.0, WristNmPerRad = 0.0, WristTorqueNm = 0.0;
	// The hold on the thing keeps its own values (and the blow's scale): a firm hold whipped a thrown bat out of the hand at twice the
	// hand's speed, and the thing turned in the fist by only about 10 degrees of a swing's lag; the wrist was the rest.
	HoldNmPerRad = Tuning.GrabHoldNmPerRad * Scale;
	HoldTorqueNm = Tuning.GrabHoldMaxTorqueNm * Scale;
	Firm(Tuning.AngularStiffnessNmPerRad, Tuning.MaxTorqueNm, WristNmPerRad, WristTorqueNm);
	Grab.SetHold(HoldNmPerRad, Tuning.GrabHoldDampingS, HoldTorqueNm);
	ActiveSpring().SetAngular(WristNmPerRad, Tuning.AngularDampingS, WristTorqueNm);
}

void USandboxEffectorComponent::OnHeldHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	// A thing in the hand that comes fast and meets a body that moves strikes as a fist does (OnEffectorHit).
	if (Tuning.StrikeHeld <= 0.5 || !Grab.IsAttached() || Grab.GetComponent() != HitComponent || !OtherComponent || OtherActor == GetOwner() ||
		!OtherComponent->IsSimulatingPhysics(Hit.BoneName))
	{
		return;
	}
	const bool bFirst = HeldImpulseFrame < Frame - 1;
	HeldImpulseFrame = Frame;
	if (!bFirst || StrikeLeftS > 0.0 || bStrikeOn || bStrikeReturning || Tuning.StrikeForceN <= Tuning.MaxForceN)
	{
		return;
	}
	const FVector PointVelocity = HeldVelocityCmS + FVector::CrossProduct(HeldAngularRadS, Hit.ImpactPoint - HeldComCm);
	const double SpeedMps = PointVelocity.Size() * 0.01;
	const double Share = StrikeShareBySpeed(SpeedMps, Tuning.StrikeSpeedMps, Tuning.StrikeHeldFullSpeedMps);
	if (Share > 0.0)
	{
		StrikeLeftS = Tuning.StrikeS;
		StrikeShare = Share;
		// The step's start velocity is the blow's way when it is a velocity at all, over half a metre a second (a fixed design constant,
		// decision 261); below it the way is noise, and the point's own velocity is taken.
		constexpr double WayFromStepCmS = 50.0;
		StrikeDirection = StepStartSpeedCmS > WayFromStepCmS ? StepStartVelocityCmS.GetSafeNormal() : PointVelocity.GetSafeNormal();
		StrikePoint = GetHandTransform().GetLocation();
		bHeldBlow = true;
	}
}

void USandboxEffectorComponent::OnEffectorHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	// One report per touched body and substep, in kg*cm/s. The normal is given from this body's side, so
	// impulses from several touched bodies add up to the net contact impulse of the frame.
	const double SizeNs = NormalImpulse.Size() * 0.01;
	if (ImpulseFrame != Frame)
	{
		// The first touch after a frame without one, by a hand that was fast as the step began: a blow lands.
		// How much of one grows with the speed it came at, from none at strike_speed_mps to all of it at
		// strike_full_speed_mps, so that no speed is an edge between a push and a punch.
		// One at a time: a hand that leaves what it struck for a frame and meets it again is the same blow.
		// Only a fist strikes: an open hand that lands is a slap, with the hand's own mass and strength.
		if (ImpulseFrame < Frame - 1 && StrikeLeftS <= 0.0 && !bStrikeOn && !bStrikeReturning && bFist && !bPalmActive && Tuning.StrikeForceN > Tuning.MaxForceN && !Grab.IsAttached())
		{
			const double SpeedMps = StepStartSpeedCmS * 0.01;
			const double Share = StrikeShareBySpeed(SpeedMps, Tuning.StrikeSpeedMps, Tuning.StrikeFullSpeedMps);
			if (Share > 0.0)
			{
				StrikeLeftS = Tuning.StrikeS;
				StrikeShare = Share;
				StrikeDirection = StepStartVelocityCmS.GetSafeNormal();
				StrikePoint = GetHandTransform().GetLocation();
			}
		}
		ImpulseFrame = Frame;
		FrameImpulseNs = FVector::ZeroVector;
		++Stats.ContactFrames;
	}
	FrameImpulseNs += Hit.ImpactNormal * SizeNs;
	Stats.MaxFrameImpulseNs = FMath::Max(Stats.MaxFrameImpulseNs, FrameImpulseNs.Size());
	Stats.ContactImpulseNs += SizeNs;

	const FName Touched = !Hit.BoneName.IsNone() ? Hit.BoneName : OtherActor ? OtherActor->GetFName() : NAME_None;
	LastTouched = Touched;
	LastTouchedFrame = Frame;
	if (Stats.ImpulseByBody.Num() == 0)
	{
		Stats.FirstTouched = Touched;
		Stats.FirstContactSpeedCmS = StepStartSpeedCmS;
	}
	Stats.ImpulseByBody.FindOrAdd(Touched) += SizeNs;
}
