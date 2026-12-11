#include "SandboxTablePalms.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxCarryAim.h"
#include "SandboxShapes.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxBodyProbe.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxBodyShared.h"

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

using SandboxBodyShared::ReferenceArmCm;

bool FSandboxTablePalms::Find(double FloorZ, FVector OutPalm[2], FVector OutAlong[2], bool bOutSide[2], double& OutTopZ) const
{
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	const FSandboxSensedBody* Hips = Body.SenseBody(Body.Tuning.Rig.Pelvis);
	UWorld* World = Body.GetWorld();
	if (!World || !Hips || !Hips->IsValidBodyInstance() || Body.Mesh->GetBoneIndex(Uppers[0]) == INDEX_NONE || Body.Mesh->GetBoneIndex(Uppers[1]) == INDEX_NONE)
	{
		return false;
	}
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	const FVector Shoulders[2] = { Body.Mesh->GetBoneLocation(Uppers[0]), Body.Mesh->GetBoneLocation(Uppers[1]) };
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
	FCollisionQueryParams Query(SCENE_QUERY_STAT(SandboxTablePalms), false, Body.GetOwner());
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
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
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
		for (int32 Step = 0; Step < TableOutSteps && FVector::Dist(First - Along * Body.Tuning.Behaviour.PalmAlongCm, Shoulder) < LeastCm; ++Step)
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
				const double FromShoulder = FVector::Dist(Try - Along * Body.Tuning.Behaviour.PalmAlongCm, Shoulder);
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

bool FSandboxTablePalms::Begin(const FVector Palms[2], const FVector Alongs[2], const bool bSides[2], double TopZ, FString& OutError)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	static const FName Lowers[2] = { FName(TEXT("lowerarm_l")), FName(TEXT("lowerarm_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation)
	{
		OutError = TEXT("the mesh has no sandbox animation instance");
		return false;
	}
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	Run = FSandboxTablePalmsRun();
	// The pose it lay in (as the staged roll's: each posed bone's local rotation now, read only of the body): the muscles that come up
	// hold the body where it lies while the palms come (the pose under it is its fall's, which it does not lie in).
	FString PoseError;
	if (!Body.PoseRig.Build(Body.Tuning.Poses.Stance, Run.Lay, PoseError))
	{
		OutError = FString::Printf(TEXT("the pose it lay in cannot be read: %s"), *PoseError);
		Run = FSandboxTablePalmsRun();
		return false;
	}
	const TArray<FTransform>& Space = Body.Mesh->GetComponentSpaceTransforms();
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	for (FSandboxPoseBone& Bone : Run.Lay)
	{
		const int32 Parent = Skeleton.GetParentIndex(Bone.MeshBoneIndex);
		if (!Space.IsValidIndex(Bone.MeshBoneIndex) || !Space.IsValidIndex(Parent))
		{
			OutError = TEXT("the pose it lay in cannot be read: a bone without its parent");
			Run = FSandboxTablePalmsRun();
			return false;
		}
		Bone.Rotation = (Space[Parent].GetRotation().Inverse() * Space[Bone.MeshBoneIndex].GetRotation()).GetNormalized();
	}
	// The attempt begins as a roll's does (StartRoll).
	Body.GetUpRunner->BeginRun();
	Body.PartBodyStateFlow->BeginAttemptHolds();
	Body.PartBodyStateFlow->BeginAttemptView();
	Body.GetUpView.Clip.Reset();
	++Body.GetUpView.TableAttempts;
	Run.bPalming = true;
	Run.bTabled = true;
	Run.StartedS = Body.ElapsedS;
	Run.TopZ = TopZ;
	Run.bLayHeld = true;
	Animation->SetLayer(Run.Lay, 1.0);
	for (const FSandboxSensedBody& Each : Body.SensedBodies())
	{
		if (const FSandboxSensedBody* Instance = &Each; Instance->IsValidBodyInstance())
		{
			FTransform Lay = Instance->GetUnrealWorldTransform();
			Lay.SetScale3D(FVector::OneVector);
			Run.LayBodies.Add(Body.Mesh->GetBoneName(Instance->InstanceBoneIndex), Lay);
		}
	}
	Body.PartBodyStateFlow->EnterState(ESandboxBodyState::GetUp, FString::Printf(TEXT("lay still for %.2f s; over a tabletop %.0f cm up, lays its %s on it"), Body.PartBodyStateFlow->GetUpRestS(), TopZ,
		bSides[0] && bSides[1] ? TEXT("palms") : bSides[0] ? TEXT("left palm") : TEXT("right palm")));
	// Each palm: its elbow out and back (and down by table_palm_elbow_down, 0 in the files), about the elbow's own axis; the wrist first table_palm_approach_cm above the
	// surface (UpdateTablePalms lowers it).
	Body.PartBodyPose->SetPalmAxes();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		const FSandboxSensedBody* Hand = Body.SenseBody(Hands[Side]);
		if (!bSides[Side] || End == INDEX_NONE || !Hand || !Hand->IsValidBodyInstance() || Body.PalmLocal[Side].IsNearlyZero())
		{
			continue;
		}
		if (Body.HandThickCm[Side] < 0.0)
		{
			// The hand's own thickness at the palm's middle, from its shape, once (as UpdatePalm measures it).
			const FTransform HandNow = Hand->GetUnrealWorldTransform();
			const FVector PalmWay = HandNow.GetRotation().RotateVector(Body.PalmLocal[Side]);
			const FVector PalmLine = HandNow.TransformPositionNoScale(Body.HandAlongLocal[Side] * Body.Tuning.Behaviour.PalmAlongCm);
			FVector OnHand;
			const float Far = SandboxShapes::DistanceToBody(*Hand->Engine, PalmLine + PalmWay * 20.0, OnHand);
			Body.HandThickCm[Side] = Far > 0.0f ? FMath::Clamp(20.0 - static_cast<double>(Far), 0.0, 5.0) : 1.5;
			FSandboxPoseRig::ReadJointLimits(Body.Mesh, Hands[Side], Body.PalmWristLimits[Side]);
		}
		// (AQ-12, the night's review: an arm another user holds is not bent, ranged or aimed for the tabletop, and is not laid in this attempt.)
		if (!Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Palm, End, FSandboxLimbClaims::EWrite::Place))
		{
			continue;
		}
		Run.PalmCm[Side] = Palms[Side];
		Run.AlongWorld[Side] = Alongs[Side];
		// Decision 209: the hand first rises clear of the tabletop where it is (a hand by the edge went to its place straight and stayed against
		// the edge, its wrist on the corner), table_palm_lift_back_cm back from the table along the trunk, then goes over to
		// table_palm_approach_cm above its place, and comes down onto it.
		Run.ApproachCm[Side] = Limits.TablePalmApproachCm;
		{
			const FVector WristNow = Hand->GetUnrealWorldTransform().GetLocation();
			// (A hand that hangs below the tabletop goes out to its own side as it rises, table_palm_lift_out_cm: straight up, its arm met
			// the edge under the shoulder that lies on it and the hand stayed curled on the edge.)
			FVector OutWay = Palms[Side] - Body.Mesh->GetBoneLocation(Uppers[Side]);
			OutWay.Z = 0.0;
			OutWay -= Alongs[Side] * (OutWay | Alongs[Side]);
			OutWay = OutWay.GetSafeNormal();
			const bool bBelow = WristNow.Z < TopZ + Limits.TablePalmApproachCm;
			Run.LiftCm[Side] = FVector(WristNow.X, WristNow.Y, FMath::Max(WristNow.Z, TopZ + Body.HandThickCm[Side] + Limits.TablePalmApproachCm)) -
				Alongs[Side] * Limits.TablePalmLiftBackCm + (bBelow ? OutWay * Limits.TablePalmLiftOutCm : FVector::ZeroVector);
		}
		Run.WristCm[Side] = Run.LiftCm[Side];
		const bool bLeft = Side == 0;
		const FVector Pole(bLeft ? Limits.TablePalmElbowOut : -Limits.TablePalmElbowOut, Limits.TablePalmElbowFore - Limits.TablePalmElbowBack, -Limits.TablePalmElbowDown);
		Animation->SetLimbBend(End, Pole.GetSafeNormal(), FVector::XAxisVector, /*bEaseTwice*/ true, /*bAnatomicHinge*/ true);
		FSandboxJointLimits ShoulderRange;
		FSandboxJointLimits ElbowRange;
		if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Uppers[Side], ShoulderRange) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Lowers[Side], ElbowRange))
		{
			Animation->SetLimbRanges(End, ShoulderRange, ElbowRange);
		}
		Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TablePalm"), *Animation, End, Run.WristCm[Side], 1.0, Limits.TablePalmLiftS);
		Animation->SetLimbEndAim(End, Alongs[Side], FVector(0.0, 0.0, -1.0), Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], 1.0,
			Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
		Run.bPlaced[Side] = true;
		++Body.GetUpView.TablePalms;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: lays its %s palm on the tabletop at %.3f s, %.0f cm from its shoulder"), bLeft ? TEXT("left") : TEXT("right"),
			Body.ElapsedS, FVector::Dist(Palms[Side], Body.Mesh->GetBoneLocation(Uppers[Side])));
	}
	return true;
}

void FSandboxTablePalms::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTablePalms);
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	static const FName Uppers[2] = { FName(TEXT("upperarm_l")), FName(TEXT("upperarm_r")) };
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation)
	{
		return;
	}
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	// The pose it lay in, under the palms until a clip lies over it (the clip's layer is then handed over every tick, UpdateClipPose).
	if (Run.bLayHeld)
	{
		if (Body.ClipHold.Path.IsEmpty())
		{
			Animation->SetLayer(Run.Lay, 1.0);
		}
		else
		{
			Run.bLayHeld = false;
		}
	}
	if (Run.bPalming && Body.States.Now == ESandboxBodyState::GetUp)
	{
		if (Body.bHeldUp)
		{
			Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::HeldUp, TEXT("the body is held up"));
			return;
		}
		// The muscles come up from nothing, as in a roll (UpdateRoll); the world holds the body where it lay (UpdateCarry), and a hit
		// takes that hold in proportion to its impulse, as while led (decision 20).
		if (!Body.GetUpRunner->State().bEased)
		{
			Body.PartBodyMuscles->PushTuningToControls();
			const bool bHitOver = Body.PartBodyStateFlow->IsHitOverInState();
			Body.GetUpRunner->SetEased(Body.PartBodyStateFlow->GetUpEase() >= 1.0 && bHitOver);
		}
		if (Body.IsLed() && Limits.CarryYieldNs > 0.0 && Body.FlinchStartedS >= Body.States.EnteredS && Body.FlinchStartedS > Body.CarryYieldSeenS)
		{
			Body.CarryYieldSeenS = Body.FlinchStartedS;
			Body.CarryAim->TakeByHit(Body.FlinchImpulseNs.Size(), TEXT("while its palms come onto the tabletop"), Body.FlinchBone);
		}
		Body.PartBodyStateFlow->MeasureGetUpHolds(DeltaTime);
		Body.GetUpView.PressedMaxN = FMath::Max(Body.GetUpView.PressedMaxN, Body.SustainedN.Size());
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (!Run.bPlaced[Side] && !Run.bReleasing[Side])
		{
			continue;
		}
		const int32 End = Skeleton.FindBoneIndex(Hands[Side]);
		const FSandboxSensedBody* Hand = Body.SenseBody(Hands[Side]);
		if (End == INDEX_NONE || !Hand || !Hand->IsValidBodyInstance())
		{
			Run.bPlaced[Side] = false;
			Run.bReleasing[Side] = false;
			continue;
		}
		const double Weight = Animation->GetLimbWeight(End);
		if (Run.bReleasing[Side])
		{
			// Let go from where it lay, its turn going with its weight; the limb's settings forgotten once it has gone.
			if (Weight <= 0.0)
			{
				Animation->ClearLimbSettings(End);
				Run.bReleasing[Side] = false;
				continue;
			}
			Animation->SetLimbEndAim(End, Run.AlongWorld[Side], FVector(0.0, 0.0, -1.0), Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side],
				FMath::Clamp(Weight, 0.0, 1.0), Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
			continue;
		}
		// A hand taken hold of is the hold's to answer: the palm leaves the tabletop.
		if (Body.PartBodyPalms->IsArmHeld(Side))
		{
			ReleasePalm(Side);
			continue;
		}
		// Placed: up clear of the tabletop over table_palm_lift_s, over to table_palm_approach_cm above its place over table_palm_blend_s,
		// down onto it over table_palm_in_s, pressed table_palm_press_cm into it.
		const double SinceS = Body.ElapsedS - Run.StartedS;
		const double Over = Limits.TablePalmBlendS > 0.0 ? FMath::Clamp((SinceS - Limits.TablePalmLiftS) / Limits.TablePalmBlendS, 0.0, 1.0) : (SinceS >= Limits.TablePalmLiftS ? 1.0 : 0.0);
		const double DownFromS = Limits.TablePalmLiftS + Limits.TablePalmBlendS;
		const double In = Limits.TablePalmInS > 0.0 ? FMath::Clamp((SinceS - DownFromS) / Limits.TablePalmInS, 0.0, 1.0) : (SinceS >= DownFromS ? 1.0 : 0.0);
		const double Down = FMath::SmoothStep(0.0, 1.0, In);
		const double AboveCm = Run.ApproachCm[Side] * (1.0 - Down) - Limits.TablePalmPressCm * Down;
		const FVector OnPlace = Run.PalmCm[Side] - Run.AlongWorld[Side] * Body.Tuning.Behaviour.PalmAlongCm +
			FVector(0.0, 0.0, FMath::Max(Body.HandThickCm[Side], 0.0) + AboveCm);
		Run.WristCm[Side] = FMath::Lerp(Run.LiftCm[Side], OnPlace, FMath::SmoothStep(0.0, 1.0, Over));
		if (Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Palm, *Animation, End, Run.WristCm[Side]))
		{
			Animation->SetLimbEndAim(End, Run.AlongWorld[Side], FVector(0.0, 0.0, -1.0), Body.HandAlongLocal[Side], Body.PalmLocal[Side], Body.PalmWristLimits[Side], 1.0,
				Limits.TablePalmAimFadeFromDeg, Limits.TablePalmAimFadeToDeg);
		}
		// Measuring only: how near the palm's middle is to the tabletop, and how far the wrist is from the shoulder.
		const FTransform HandNow = Hand->GetUnrealWorldTransform();
		const FVector PalmNow = HandNow.TransformPositionNoScale(Body.HandAlongLocal[Side] * Body.Tuning.Behaviour.PalmAlongCm) +
			HandNow.GetRotation().RotateVector(Body.PalmLocal[Side]) * FMath::Max(Body.HandThickCm[Side], 0.0);
		const double GapCm = PalmNow.Z - Run.TopZ;
		Body.GetUpView.TablePalmGapMinCm[Side] = Body.GetUpView.TablePalmGapMinCm[Side] < 0.0 ? FMath::Max(GapCm, 0.0) : FMath::Min(Body.GetUpView.TablePalmGapMinCm[Side], FMath::Max(GapCm, 0.0));
		Body.GetUpView.TablePalmOnS[Side] += GapCm <= Body.Tuning.GetUp.TablePalmOnCm ? DeltaTime : 0.0;
		// The palm lies on the surface once it has come down to it (its arm's strength comes up from then, TableArmScale).
		if (Run.OnS[Side] < 0.0 && Down >= 1.0 && FMath::Abs(GapCm) <= Body.Tuning.GetUp.TablePalmOnCm)
		{
			Run.OnS[Side] = Body.ElapsedS;
		}
		const double ArmCm = ReferenceArmCm(Skeleton, Hands[Side]);
		const double Reach = ArmCm > 0.0 ? FVector::Dist(HandNow.GetLocation(), Body.Mesh->GetBoneLocation(Uppers[Side])) / ArmCm : 0.0;
		Body.GetUpView.TableArmReachMax = FMath::Max(Body.GetUpView.TableArmReachMax, Reach);
		// Measuring only (decision 210): how long the palm lies flat on the tabletop, facing it within 37 degrees and within its gap.
		if (HandNow.GetRotation().RotateVector(Body.PalmLocal[Side]).Z <= -TableFlatPalm && FMath::Abs(GapCm) <= Limits.TablePalmOnCm)
		{
			Body.GetUpView.TablePalmFlatS[Side] += DeltaTime;
		}
		// The push from a tabletop (decision 202): once the trunk has risen so far that the arm is near straight, or the push is over, the palm leaves the tabletop.
		if (!Run.bPalming && Body.GetUpRunner->State().bTablePush && (Reach >= Limits.TableReleaseShare || (!Body.ClipHold.Path.IsEmpty() && Body.ClipHold.CrossShare >= 1.0)))
		{
			ReleasePalm(Side);
		}
	}
	// Decision 212: the step under the body in the push (nothing at all with getup.table_step 0 and no step under way).
	if (Limits.TableStep > 0.5 || Run.bStepPlaced || Run.bStepReleasing)
	{
		TickStep(DeltaTime);
	}
	// The palms' time is over: the clip begins (after the roll's way: the attempt goes on), the push from the tabletop.
	if (Run.bPalming && Body.States.Now == ESandboxBodyState::GetUp && Body.ElapsedS - Run.StartedS >= Limits.TablePalmS)
	{
		Run.bPalming = false;
		// A palm that has not come to lie on the tabletop by now is let go (it would push with nothing under it).
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Run.bPlaced[Side] && Run.OnS[Side] < 0.0)
			{
				ReleasePalm(Side);
			}
		}
		FString Error;
		if (!Body.GetUpRunner->StartClip(false, Error, true))
		{
			Body.bGetUpBroken = true;
			UE_LOG(LogSandbox, Error, TEXT("Body controller: the body cannot get up and stays down: %s"), *Error);
			Body.PartBodyStateFlow->GiveUpGetUp(ESandboxGiveUp::NoClip, FString::Printf(TEXT("no clip after the palms: %s"), *Error));
			return;
		}
		// Not a push after all (the over-surface test no longer holds): the palms leave the tabletop as the clip begins.
		if (!Body.GetUpRunner->State().bTablePush)
		{
			ReleasePalm(0);
			ReleasePalm(1);
		}
	}
}

void FSandboxTablePalms::ReleasePalm(int32 Side)
{
	static const FName Hands[2] = { FName(TEXT("hand_l")), FName(TEXT("hand_r")) };
	if (Side < 0 || Side > 1 || !Run.bPlaced[Side])
	{
		return;
	}
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 End = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Hands[Side]);
	Run.bPlaced[Side] = false;
	if (!Animation || End == INDEX_NONE)
	{
		return;
	}
	// From its last target, the bend kept (as R3's catch is let go): a target let go where the hand is, or worked out anew, jumps.
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TablePalmRelease"), *Animation, End, Run.WristCm[Side], 0.0, Body.Tuning.GetUp.TableReleaseS);
	Run.bReleasing[Side] = true;
	if (!Run.bPlaced[0] && !Run.bPlaced[1])
	{
		Body.GetUpView.TableReleasedS = Body.ElapsedS;
	}
	UE_LOG(LogSandbox, Display, TEXT("Body controller: the %s palm leaves the tabletop at %.3f s"), Side == 0 ? TEXT("left") : TEXT("right"), Body.ElapsedS);
}

void FSandboxTablePalms::End()
{
	ReleasePalm(0);
	ReleasePalm(1);
	ReleaseFootStep();
	Run.bPalming = false;
	Run.bTabled = false;
	if (Run.bLayHeld)
	{
		// The pose it lay in goes with the attempt; a clip's layer, if one came, is let go by its own way (ReleaseClipPose).
		Run.bLayHeld = false;
		if (Body.ClipHold.Path.IsEmpty())
		{
			if (USandboxAnimInstance* Animation = Body.AnimInstance())
			{
				Animation->SetLayer(TArray<FSandboxPoseBone>(), 0.0);
			}
		}
	}
}

void FSandboxTablePalms::TickStep(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateTableStep);
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const FSandboxGetUpTuning& Limits = Body.Tuning.GetUp;
	if (!Animation)
	{
		return;
	}
	// Let go: forgotten once its weight has gone, unless balance has placed that foot since (its settings are then balance's).
	if (Run.bStepReleasing)
	{
		const int32 Side = Run.StepSide;
		if ((Side != 0 && Side != 1) || Animation->GetLimbWeight(Body.FootBoneIndex[Side]) <= 0.0 || Body.Placement[Side].Mode != USandboxBodyController::EPlacement::None)
		{
			if ((Side == 0 || Side == 1) && Body.Placement[Side].Mode == USandboxBodyController::EPlacement::None && Animation->GetLimbGoalWeight(Body.FootBoneIndex[Side]) <= 0.0)
			{
				Animation->ClearLimbSettings(Body.FootBoneIndex[Side]);
			}
			Run.bStepReleasing = false;
			Run.StepSide = INDEX_NONE;
		}
		return;
	}
	// Decision 212 (getup.table_step): once the push is this far on, the foot farther behind the pelvis steps forward under the body,
	// lifted over an arc and set down flat, while the palms still bear the weight. (Without it both legs stayed straight and on their toes
	// behind the body, parallel, and were pulled under it by the world: "the legs still look wooden".)
	if (Run.StepSide == INDEX_NONE && Limits.TableStep > 0.5 && Body.States.Now == ESandboxBodyState::GetUp && Body.GetUpRunner->State().bTablePush &&
		!Body.ClipHold.Path.IsEmpty() && Body.ClipHold.CrossShare >= Limits.TableStepAt && Body.FootBoneIndex[0] != INDEX_NONE && Body.FootBoneIndex[1] != INDEX_NONE)
	{
		const FSandboxSensedBody* Hips = Body.SenseBody(Body.Tuning.Rig.Pelvis);
		if (Hips && Hips->IsValidBodyInstance())
		{
			// The trunk's way over the floor: from the feet's middle toward the pelvis (the body leans over the table that way).
			const FVector FootAt[2] = { Body.Mesh->GetBoneLocation(Body.Mesh->GetBoneName(Body.FootBoneIndex[0])), Body.Mesh->GetBoneLocation(Body.Mesh->GetBoneName(Body.FootBoneIndex[1])) };
			FVector Along = Hips->GetCOMPosition() - (FootAt[0] + FootAt[1]) * 0.5;
			Along.Z = 0.0;
			Along = Along.GetSafeNormal();
			// (AQ-12, the night's review: a foot another user holds is not cleared and set for the step.)
			if (!Along.IsNearlyZero() &&
				Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Palm, Body.FootBoneIndex[(FootAt[0] | Along) <= (FootAt[1] | Along) ? 0 : 1], FSandboxLimbClaims::EWrite::Place))
			{
				const int32 Side = (FootAt[0] | Along) <= (FootAt[1] | Along) ? 0 : 1;
				// The ankle's height over the floor as the reference pose stands (its root on the floor).
				const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
				const double AnkleCm = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Body.FootBoneIndex[Side]).GetLocation().Z;
				Run.StepSide = Side;
				Run.bStepPlaced = true;
				Run.StepStartS = Body.ElapsedS;
				Run.StepAlong = Along;
				Run.StepFrom = FootAt[Side];
				Run.StepTo = FVector(FootAt[Side].X, FootAt[Side].Y, Body.GetUpFloorZ() + AnkleCm) + Along * Limits.TableStepCm;
				Run.StepTarget = Run.StepFrom;
				Animation->ClearLimbSettings(Body.FootBoneIndex[Side]);
				Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TableStep"), *Animation, Body.FootBoneIndex[Side], Run.StepTarget, 1.0, Limits.TableStepBlendS);
				++Body.GetUpView.TableSteps;
				UE_LOG(LogSandbox, Display, TEXT("Body controller: steps its %s foot %.0f cm under the body at %.3f s, the push %.2f on"), Side == 0 ? TEXT("left") : TEXT("right"),
					FVector::Dist2D(Run.StepFrom, Run.StepTo), Body.ElapsedS, Body.ClipHold.CrossShare);
			}
		}
	}
	if (!Run.bStepPlaced || (Run.StepSide != 0 && Run.StepSide != 1))
	{
		return;
	}
	// Over table_step_s from where the foot stood to where it is set down, lifted table_step_lift_cm at the middle; its sole turned flat
	// along the trunk's way (the end's aim, as a palm's).
	const int32 Side = Run.StepSide;
	const double Share = Limits.TableStepS > 0.0 ? FMath::Clamp((Body.ElapsedS - Run.StepStartS) / Limits.TableStepS, 0.0, 1.0) : 1.0;
	const double Eased = FMath::SmoothStep(0.0, 1.0, Share);
	Run.StepTarget = FMath::Lerp(Run.StepFrom, Run.StepTo, Eased) + FVector(0.0, 0.0, Limits.TableStepLiftCm * FMath::Sin(PI * Share));
	if (!Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Palm, *Animation, Body.FootBoneIndex[Side], Run.StepTarget))
	{
		// (AQ-12, the night's review: a move the claims refuse does not aim another user's foot.)
		return;
	}
	if (!FootAxesSet[Side])
	{
		// The foot's own ways in the reference pose, where it stands flat: along it toward the ball of the foot, and its sole down.
		FootAxesSet[Side] = true;
		const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Ball = Skeleton.FindBoneIndex(FName(Side == 0 ? TEXT("ball_l") : TEXT("ball_r")));
		const FTransform FootRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Body.FootBoneIndex[Side]);
		FVector Toward = Ball != INDEX_NONE ? FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Ball).GetLocation() - FootRef.GetLocation() : FVector::YAxisVector;
		Toward.Z = 0.0;
		FootAlongLocal[Side] = FootRef.GetRotation().UnrotateVector(Toward.GetSafeNormal());
		FootDownLocal[Side] = FootRef.GetRotation().UnrotateVector(FVector(0.0, 0.0, -1.0));
		FSandboxPoseRig::ReadJointLimits(Body.Mesh, Body.Mesh->GetBoneName(Body.FootBoneIndex[Side]), FootLimits[Side]);
	}
	if (!FootAlongLocal[Side].IsNearlyZero())
	{
		Animation->SetLimbEndAim(Body.FootBoneIndex[Side], Run.StepAlong, FVector(0.0, 0.0, -1.0), FootAlongLocal[Side], FootDownLocal[Side], FootLimits[Side], 1.0, 0.0, 0.0);
	}
}

void FSandboxTablePalms::ReleaseFootStep()
{
	USandboxAnimInstance* Animation = Body.AnimInstance();
	const int32 Side = Run.StepSide;
	if (!Run.bStepPlaced || (Side != 0 && Side != 1) || !Animation)
	{
		return;
	}
	Run.bStepPlaced = false;
	// From its last target, over the release's time; balance places that foot itself once the body stands (a later placement takes over).
	if (Body.Placement[Side].Mode == USandboxBodyController::EPlacement::None)
	{
		Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Palm, TEXT("TableStepRelease"), *Animation, Body.FootBoneIndex[Side], Run.StepTarget, 0.0, Body.Tuning.GetUp.TableReleaseS);
		Run.bStepReleasing = true;
	}
	else
	{
		Run.StepSide = INDEX_NONE;
	}
}

double FSandboxTablePalms::StrengthScale(FName ChildBone) const
{
	if (!Run.bPlaced[0] && !Run.bPlaced[1] && !Run.bReleasing[0] && !Run.bReleasing[1])
	{
		return 1.0;
	}
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((Run.bPlaced[Side] || Run.bReleasing[Side]) && (ChildBone == Chain[Side][0] || ChildBone == Chain[Side][1] || ChildBone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = Body.AnimInstance();
			const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			const double Weight = End != INDEX_NONE ? FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 0.0;
			// On its way the arm is weak (table_palm_travel_strength): a hand that the edge or the tabletop's friction holds back would
			// push the body over the tabletop instead; once its palm lies on it, it comes to table_palm_strength over table_palm_on_s.
			return PalmArmStrength(Body.ElapsedS, Run.OnS[Side], Body.Tuning.GetUp.TablePalmOnS, Body.Tuning.GetUp.TablePalmTravelStrength, Body.Tuning.GetUp.TablePalmStrength,
				Weight);
		}
	}
	return 1.0;
}

double FSandboxTablePalms::CarryShare(FName Bone) const
{
	static const FName Chain[2][3] = { { FName(TEXT("hand_l")), FName(TEXT("lowerarm_l")), FName(TEXT("upperarm_l")) },
		{ FName(TEXT("hand_r")), FName(TEXT("lowerarm_r")), FName(TEXT("upperarm_r")) } };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((Run.bPlaced[Side] || Run.bReleasing[Side]) && (Bone == Chain[Side][0] || Bone == Chain[Side][1] || Bone == Chain[Side][2]))
		{
			const USandboxAnimInstance* Animation = Body.AnimInstance();
			const int32 End = Animation ? Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Chain[Side][0]) : INDEX_NONE;
			return End != INDEX_NONE ? 1.0 - FMath::Clamp(Animation->GetLimbWeight(End), 0.0, 1.0) : 1.0;
		}
	}
	// Decision 212: the leg that steps under the body is its step's, not the clip's: the world does not pull it back to where the clip has it.
	static const FName Legs[2][3] = { { FName(TEXT("foot_l")), FName(TEXT("calf_l")), FName(TEXT("thigh_l")) },
		{ FName(TEXT("foot_r")), FName(TEXT("calf_r")), FName(TEXT("thigh_r")) } };
	const int32 Step = Run.StepSide;
	if ((Run.bStepPlaced || Run.bStepReleasing) && (Step == 0 || Step == 1) && (Bone == Legs[Step][0] || Bone == Legs[Step][1] || Bone == Legs[Step][2]))
	{
		const USandboxAnimInstance* Animation = Body.AnimInstance();
		return Animation && Body.FootBoneIndex[Step] != INDEX_NONE ? 1.0 - FMath::Clamp(Animation->GetLimbWeight(Body.FootBoneIndex[Step]), 0.0, 1.0) : 1.0;
	}
	return 1.0;
}
