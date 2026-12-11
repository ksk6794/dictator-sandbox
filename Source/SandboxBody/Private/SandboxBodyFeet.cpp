#include "SandboxBodyFeet.h"
#include "SandboxBodyLimbs.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyController.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxRegroup.h"
#include "Behaviours/SandboxStepper.h"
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


bool FSandboxBodyFeet::SetFootTarget(FName Foot, const FVector& WorldLocation, double Weight, FString& OutError, double BlendS)
{
	USandboxAnimInstance* Animation = Body.bStarted ? Body.AnimInstance() : nullptr;
	if (!Animation)
	{
		OutError = TEXT("The body is not started, or its mesh has no sandbox animation instance");
		return false;
	}
	const FReferenceSkeleton& Skeleton = Body.Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 End = Skeleton.FindBoneIndex(Foot);
	const int32 Middle = End != INDEX_NONE ? Skeleton.GetParentIndex(End) : INDEX_NONE;
	const int32 Root = Middle != INDEX_NONE ? Skeleton.GetParentIndex(Middle) : INDEX_NONE;
	if (Root == INDEX_NONE || !Body.Mesh->GetBodyInstance(Foot) || !Body.Mesh->GetBodyInstance(Skeleton.GetBoneName(Middle)) ||
		!Body.Mesh->GetBodyInstance(Skeleton.GetBoneName(Root)))
	{
		OutError = FString::Printf(TEXT("'%s' is not the end of two segments with bodies"), *Foot.ToString());
		return false;
	}
	// An arm bends its elbow back and out, a leg its knee forward. (A knee's numbers are the ones the placement always had.)
	if (Body.GroupOf(Foot) == ESandboxMuscleGroup::Arms)
	{
		const bool bLeft = Body.BoneTable.SideOf(Foot) == 0;
		Animation->SetLimbBend(End, FVector(bLeft ? 0.4 : -0.4, -1.0, -0.3).GetSafeNormal(), FVector::XAxisVector);
		FSandboxJointLimits Shoulder;
		FSandboxJointLimits Elbow;
		if (FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Root), Shoulder) && FSandboxPoseRig::ReadJointLimits(Body.Mesh, Skeleton.GetBoneName(Middle), Elbow))
		{
			Animation->SetLimbRanges(End, Shoulder, Elbow);
		}
	}
	Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Script, TEXT("SetFootTarget"), *Animation, End, WorldLocation, Weight, BlendS >= 0.0 ? BlendS : Body.Tuning.Poses.BlendS);
	Body.PlacedFeet.Remove(End);
	if (Weight > 0.0)
	{
		Body.PlacedFeet.Add(End, WorldLocation);
	}
	return true;
}


void FSandboxBodyFeet::ReleaseFootTargets()
{
	USandboxAnimInstance* Animation = Body.Mesh ? Body.AnimInstance() : nullptr;
	if (Animation)
	{
		// Eased out like any placement: a leg let go in one step would snap back. As fast as the fall's pose comes in:
		// let go more slowly, the legs of a body that fell after a step were still straight when it met the floor.
		for (const TPair<int32, FVector>& Placed : Body.PlacedFeet)
		{
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Script, TEXT("ReleaseFootTargets"), *Animation, Placed.Key, Placed.Value, 0.0, Body.Tuning.Poses.FallBlendS);
		}
	}
	Body.PlacedFeet.Reset();
	// The controller's own placements too, and a step under way ends where it is.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		ReleaseFoot(Side, Body.Tuning.Poses.FallBlendS);
	}
	Body.Swing.bActive = false;
	Body.Stepper->Pending.bActive = false;
	Body.Stepper->bShiftHeld = false;
}


FTransform FSandboxBodyFeet::FrameTransform(USandboxBodyController::EFrame Frame, int32 Side, bool bLowered) const
{
	const FTransform Component = Body.Mesh->GetComponentTransform();
	const USandboxBodyController::FAssist* PelvisAssist = Body.FindPelvisAssist();
	const FSandboxSensedBody* SensedBody = PelvisAssist ? Body.SenseBody(PelvisAssist->Bone) : nullptr;
	if (Frame == USandboxBodyController::EFrame::Actual || !SensedBody || !SensedBody->IsValidBodyInstance())
	{
		return Component;
	}
	// The component sits on the simulated pelvis: carry that relation over to a pelvis where it should be.
	FTransform PelvisNow = SensedBody->GetUnrealWorldTransform();
	PelvisNow.SetScale3D(FVector::OneVector);
	const FTransform Relative = Component.GetRelativeTransform(PelvisNow);
	FTransform Pelvis = Body.PartBodySupport->AssistGoal(*PelvisAssist);
	// A weight shift before a step moves the goal toward the stance foot.
	Pelvis.AddToTranslation(FVector(Body.Stepper->ShiftCm, 0.0));
	if (Frame == USandboxBodyController::EFrame::Here || Frame == USandboxBodyController::EFrame::Stance)
	{
		const FVector Goal = Pelvis.GetLocation();
		const FVector Now = PelvisNow.GetLocation();
		// L2, decision 123: from a chosen step's blow until its foot lands the planted legs may yield, so that the body goes
		// with the push and the step catches it (balance.chosen_step_brake, chosen_step_hold; 1 and 1 are every stagger's).
		// (Braked and pulled back as in every stagger, the body pushed with 40 N*s into the back went 0.56 m/s at the blow
		// and 0.07 m/s as the foot came down: the step landed ahead of a body that had stopped, "a push and then a step".)
		const bool bChosenUnderWay = Body.StepChosen.bPending || (Body.Swing.bActive && Body.StepLog.Num() > 0 && Body.StepLog.Last().bChosen);
		// While the quick follow swings, the leg ahead brakes the body (a brake goes by the speed and cannot turn it round)
		// and does not pull it back toward the stance it left: the anchors have not yet glided to the new support, and
		// that pull threw the body back 0.1 s into the follow's swing (it stopped and went back at 0.18 m/s, two more steps).
		// The slow follow after a chosen step too: a body stopped over its front foot by legs that yielded took its weight
		// shift in 0.011 s, and the pull back toward the stance it had left took it 60 cm back while the follow swung.
		const bool bQuickFollowSwing = Body.Swing.bActive && Body.StepLog.Num() > 0 && (Body.StepLog.Last().bQuickFollow || (Body.StepLog.Last().bFollow && Body.bFollowAfterChosen));
		double Hold = (bChosenUnderWay || bQuickFollowSwing) ? Body.Tuning.Balance.ChosenStepHold : 1.0;
		// And after such a step lands the pull comes back over balance.chosen_step_hold_back_s, as the anchors glide to the
		// new support. (Back at once as the quick follow came down, the anchor 20 cm behind pulled the body back out of
		// its new stance: a step of 45 cm back.)
		if (!Body.Swing.bActive && !Body.StepChosen.bPending && Body.StepLog.Num() > 0 && (Body.StepLog.Last().bChosen || Body.StepLog.Last().bQuickFollow) &&
			Body.Tuning.Balance.ChosenStepHoldBackS > 0.0 && Body.States.Now == ESandboxBodyState::Stagger)
		{
			const double Since = Body.ElapsedS - Body.StepLog.Last().LandS;
			if (Since >= 0.0 && Since < Body.Tuning.Balance.ChosenStepHoldBackS)
			{
				Hold = FMath::Lerp(Body.Tuning.Balance.ChosenStepHold, 1.0, Since / Body.Tuning.Balance.ChosenStepHoldBackS);
			}
		}
		// R4 (balance.asked_step_stance_follow): an asked step that carries the body solves the standing leg nearer to the carried goal.
		const bool bAskedCarry = Body.Tuning.Balance.AskedStepCarry > 0.0 && Body.Swing.bActive && Body.StepLog.Num() > 0 && Body.StepLog.Last().bAsked &&
			!Body.StepLog.Last().bChosen && !Body.StepLog.Last().bRegroup;
		const double StanceFollow = bAskedCarry ? Body.Tuning.Balance.AskedStepStanceFollow : Body.Tuning.Balance.StanceFollow;
		const double Follow = Frame == USandboxBodyController::EFrame::Here ? 1.0 : (Hold >= 1.0 ? StanceFollow : 1.0 - (1.0 - StanceFollow) * Hold);
		// In a stagger the planted legs also brake the body: the pelvis is solved for behind where it would be by the
		// body's speed times balance.stagger_damping_s, so that the leg ahead pushes back while the body moves, and
		// only the pull toward the anchor is left once it stops. (Without it, a step that caught the capture point
		// 11 cm inside the new support did not stop the body: the weight stayed on the trailing leg, which pushed the
		// body on past the leading foot; a pull toward the anchor strong enough to stop it turned the body round and
		// sent it out the other side.)
		FVector2D Behind = FVector2D::ZeroVector;
		if (Frame == USandboxBodyController::EFrame::Stance && Body.States.Now == ESandboxBodyState::Stagger)
		{
			Behind = FVector2D(Body.Sense.Balance.Velocity.X, Body.Sense.Balance.Velocity.Y) * (Body.Tuning.Balance.StaggerDampingS * (bChosenUnderWay ? Body.Tuning.Balance.ChosenStepBrake : 1.0));
		}
		Pelvis.SetLocation(FVector(FMath::Lerp(Goal.X, Now.X, Follow) - Behind.X, FMath::Lerp(Goal.Y, Now.Y, Follow) - Behind.Y, Goal.Z));
	}
	FTransform Solved = Relative * Pelvis;

	// No higher than standing, but low enough for the planted legs to reach their feet (UpdateLowering).
	if (bLowered && Body.LowerCm > 0.0)
	{
		Solved.AddToTranslation(FVector(0.0, 0.0, -Body.LowerCm));
	}
	return Solved;
}


double FSandboxBodyFeet::GlideSeconds(const FVector& From, const FVector& To, bool bLoadedSoles) const
{
	const double FollowS = Body.Tuning.Balance.AnchorFollowS;
	const FVector2D Way(To.X - From.X, To.Y - From.Y);
	const double DistanceCm = Way.Size();
	const double HeightCm = Body.StandingComHeightM * 100.0;
	if (DistanceCm < KINDA_SMALL_NUMBER || Body.Tuning.Balance.AnchorRoomShare <= 0.0 || HeightCm <= 0.0)
	{
		return FollowS;
	}
	// The support: both soles, each where it lies (a foot just set down may not be quite on the floor yet). Asked so (the glide that
	// ends a get-up, with balance.glide_loaded_soles; decision 201), only the soles that carry weight when one does: a foot in the
	// air is no room.
	const bool bLoadedOnly = bLoadedSoles && Body.Sense.Balance.bValid && (Body.Sense.Balance.FootForceN[0] > 0.0 || Body.Sense.Balance.FootForceN[1] > 0.0);
	TArray<FVector2D> Points;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (bLoadedOnly && Body.Sense.Balance.FootForceN[Side] <= 0.0)
		{
			continue;
		}
		TArray<FVector2D> Sole;
		FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Body.FootBoneName[Side] }, Body.Tuning.Balance.SoleToleranceCm, Sole);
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
	if (Body.States.Now == ESandboxBodyState::Standing)
	{
		RoomCm = FMath::Max(RoomCm, Body.Tuning.Balance.RecoverableCm);
	}
	// A smooth step peaks at 1.5 times its mean speed; the capture point runs that speed / omega ahead.
	const double MaxSpeedCmS = Body.Tuning.Balance.AnchorRoomShare * RoomCm * FMath::Sqrt(Body.GravityCmS2 / HeightCm);
	return MaxSpeedCmS > 0.0 ? FMath::Max(FollowS, 1.5 * DistanceCm / MaxSpeedCmS) : FollowS;
}


double FSandboxBodyFeet::LoweringFor(const FTransform& Frame, int32 Leg, const FVector& Foot) const
{
	if (Body.LegLengthCm[Leg] <= 0.0)
	{
		return 0.0;
	}
	const FVector Hip = Frame.TransformPosition(Body.HipReferenceCs[Leg]);
	const double ReachCm = Body.Tuning.Balance.LegExtensionMax * Body.LegLengthCm[Leg];
	const double AcrossSquared = FMath::Square(Hip.X - Foot.X) + FMath::Square(Hip.Y - Foot.Y);
	const double DownCm = FMath::Sqrt(FMath::Max(ReachCm * ReachCm - AcrossSquared, 0.0));
	return FMath::Max((Hip.Z - Foot.Z) - DownCm, 0.0);
}


void FSandboxBodyFeet::UpdateLowering(double DeltaTime)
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
		if (Body.Placement[Leg].Mode == USandboxBodyController::EPlacement::Planted)
		{
			double NeedCm = LoweringFor(FrameTransform(Body.Placement[Leg].Frame, Leg, false), Leg, Body.Placement[Leg].Point);
			// The foot a regrouping step is about to lift holds the pelvis down only by the share of the weight it still
			// carries: as the weight goes over to the stance foot the body rises on that leg, as a person comes up out
			// of a lunge. (Held down for a leg that carried nothing, the body sat 15 cm low on the bent stance leg with
			// its centre of mass over that foot's heel, and could not come further forward.)
			if (Body.Stepper->Pending.bActive && Body.Stepper->Pending.Plan.bRegroup && Leg == Body.Stepper->Pending.Plan.Side && Body.WeightN > 0.0)
			{
				NeedCm *= FMath::Clamp(Body.Sense.Balance.FootForceN[Leg] / (0.5 * Body.WeightN), 0.0, 1.0);
			}
			GoalCm = FMath::Max(GoalCm, NeedCm);
		}
	}
	if (Body.Swing.bActive)
	{
		GoalCm = FMath::Max(GoalCm, LoweringFor(FrameTransform(USandboxBodyController::EFrame::Stance, Body.Swing.Side, false), Body.Swing.Side, Body.Swing.Target) * Body.Swing.Across);
	}
	if (Body.Placement[0].Mode == USandboxBodyController::EPlacement::None && Body.Placement[1].Mode == USandboxBodyController::EPlacement::None)
	{
		Body.LowerCm = 0.0;
		return;
	}
	GoalCm = FMath::Min(GoalCm, Body.Tuning.Balance.LowerMaxCm);
	const double Follow = Body.Tuning.Balance.LowerS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Body.Tuning.Balance.LowerS) : 1.0;
	Body.LowerCm += (GoalCm - Body.LowerCm) * Follow;
}


void FSandboxBodyFeet::PlaceFoot(int32 Side, USandboxBodyController::EPlacement Mode, const FVector& Point, USandboxBodyController::EFrame Frame, double BlendS, const USandboxBodyController::EFrame* From, bool bFromLast)
{
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation || Side < 0 || Side > 1)
	{
		return;
	}
	USandboxBodyController::FFootPlacement& Foot = Body.Placement[Side];
	if (Foot.Mode == USandboxBodyController::EPlacement::None)
	{
		// (AQ-12, the night's review: a foot the claims refuse is not bent from the pose either; its placement is kept all the same, as the
		// steps' landing and the legs' lowering read it. Returned at once, a refused first placement left the foot as never placed.)
		if (Body.PartBodyLimbs->MayWriteLimb(ESandboxLimbUser::Balance, Body.FootBoneIndex[Side], FSandboxLimbClaims::EWrite::Place))
		{
			// Audit 10 (balance.clip_lead_end_bend): under a clip's pose, as a lead ends, the knee starts where that pose has it.
			Animation->SetLimbBendFromPose(Body.FootBoneIndex[Side], Body.bPlacingAfterLead && Body.Tuning.Balance.ClipLeadEndBend > 0.5);
			// From the pose: the placement's weight eases in, in its frame from the start.
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Balance, TEXT("PlaceFoot"), *Animation, Body.FootBoneIndex[Side], Point, 1.0, BlendS);
		}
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
	if (!(Foot.Mode == USandboxBodyController::EPlacement::Planted && Mode == USandboxBodyController::EPlacement::Planted))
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


FVector FSandboxBodyFeet::FlatFootPoint(int32 Side) const
{
	const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Side]);
	const FVector At = Foot && Foot->IsValidBodyInstance() ? Foot->GetUnrealWorldTransform().GetLocation() : Body.Placement[Side].Point;
	return FVector(At.X, At.Y, Body.Sense.Balance.SupportHeightCm + Body.FootStandHeightCm[Side]);
}


void FSandboxBodyFeet::AnchorFeet(int32 Side)
{
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && (Side == INDEX_NONE || Assist.Side == Side))
		{
			Assist.Target = FlatFootTransform(Assist);
			Body.PartBodySupport->SetAssistTarget(Assist);
		}
	}
}


FTransform FSandboxBodyFeet::FlatFootTransform(const USandboxBodyController::FAssist& Assist) const
{
	const FSandboxSensedBody* Foot = Body.SenseBody(Assist.Bone);
	if (!Foot || !Foot->IsValidBodyInstance() || Assist.Side < 0)
	{
		return Assist.Target;
	}
	const FTransform At = Foot->GetUnrealWorldTransform();
	FQuat Tilt, Yaw;
	(At.GetRotation() * Assist.StartRotation.Inverse()).ToSwingTwist(FVector::UpVector, Tilt, Yaw);
	// The floor is where the sole's lowest point is, whichever way the foot is tilted.
	TArray<FVector2D> Sole;
	const double SoleZ = FSandboxBodyProbe::SupportPolygon(Body.Mesh, TArray<FName>{ Assist.Bone }, Body.Tuning.Balance.SoleToleranceCm, Sole);
	const FVector Location = At.GetLocation();
	const double Z = Sole.Num() > 0 ? SoleZ + Body.FootStandHeightCm[Assist.Side] : Location.Z;
	return FTransform((Yaw * Assist.StartRotation).GetNormalized(), FVector(Location.X, Location.Y, Z));
}


void FSandboxBodyFeet::ReleaseFoot(int32 Side, double BlendS)
{
	USandboxBodyController::FFootPlacement& Foot = Body.Placement[Side];
	if (Foot.Mode == USandboxBodyController::EPlacement::None)
	{
		return;
	}
	if (USandboxAnimInstance* Animation = Body.Mesh ? Body.AnimInstance() : nullptr)
	{
		// Let go from the leg as it is now, held in the frame of the body as it is now: a point fixed in the
		// world would have the leg reach for it while the body goes down, and feed the fall.
		const FSandboxSensedBody* SensedBody = Body.SenseBody(Body.FootBoneName[Side]);
		FVector Point = SensedBody && SensedBody->IsValidBodyInstance() ? SensedBody->GetUnrealWorldTransform().GetLocation() : Foot.Point;
		const FTransform Frame = Body.Mesh->GetComponentTransform();
		if (Body.Tuning.Balance.ReleaseSmooth > 0.5 && Foot.bHasLastFrame)
		{
			// From the target the leg was solved for, held in the body: the target itself does not jump, and goes with the
			// body as it goes down.
			Point = Frame.TransformPosition(Foot.LastFrame.InverseTransformPosition(Foot.LastPoint));
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Balance, TEXT("ReleaseFoot"), *Animation, Body.FootBoneIndex[Side], Point, 0.0, BlendS);
			Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Balance, *Animation, Body.FootBoneIndex[Side], Point, &Frame, Foot.bHasLastEndFrame ? &Foot.LastEndFrame : nullptr, Foot.LastEndLimitWeight, Body.Tuning.Balance.LegExtensionMax);
		}
		else
		{
			Body.PartBodyLimbs->WriteLimbTarget(ESandboxLimbUser::Balance, TEXT("ReleaseFoot"), *Animation, Body.FootBoneIndex[Side], Point, 0.0, BlendS);
			Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Balance, *Animation, Body.FootBoneIndex[Side], Point, &Frame);
		}
		// balance.clip_lead_end_bend: the knee that starts from the pose is the placement's after a lead, not the leg's from then on
		// (the second reading of the night's diff: it stayed set for the leg let go in a later fall and for a foot placed by a scenario
		// or the get-up's step, which do not go through PlaceFoot).
		Animation->SetLimbBendFromPose(Body.FootBoneIndex[Side], false);
	}
	Foot = USandboxBodyController::FFootPlacement();
}


void FSandboxBodyFeet::UpdatePlacements(double DeltaTime)
{
	SANDBOX_SCOPE(UpdatePlacements);
	USandboxAnimInstance* Animation = Body.AnimInstance();
	if (!Animation)
	{
		return;
	}
	// R4, the legs (balance.leg_anatomic_hinge): every leg's knee placed about its anatomical axis (0: as before, bit for bit).
	Animation->SetLegAnatomicHinge(Body.Tuning.Balance.LegAnatomicHinge > 0.5);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		USandboxBodyController::FFootPlacement& Foot = Body.Placement[Side];
		if (Foot.Mode == USandboxBodyController::EPlacement::None)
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
		const FQuat Level = FrameTransform(USandboxBodyController::EFrame::Here, -1).GetRotation();
		const FQuat* EndFrame = Foot.Mode == USandboxBodyController::EPlacement::Swing ? &Level : nullptr;
		// Held to the ankle's range in the air, let go of it as the foot settles on the floor.
		double EndLimitWeight = Foot.Mode == USandboxBodyController::EPlacement::Swing ? 1.0 : Foot.SettleLeft();
		FQuat EasedLevel = Level;
		if (Body.Tuning.Balance.LiftSmooth > 0.5)
		{
			// Both come in over the lift, and the level goes out with the settling: whole from the first frame of a swing
			// they turned the ankle's target at once.
			const double Ease = Foot.Mode != USandboxBodyController::EPlacement::Swing ? Foot.SettleLeft()
				: Body.Swing.EaseS > 0.0 ? FMath::SmoothStep(0.0, 1.0, FMath::Min(Body.Swing.ElapsedS / Body.Swing.EaseS, 1.0)) : 1.0;
			EasedLevel = FQuat::Slerp(Body.Mesh->GetComponentQuat(), Level, Ease).GetNormalized();
			EndFrame = Ease > 0.0 ? &EasedLevel : nullptr;
			EndLimitWeight = Ease;
		}
		Foot.LastPoint = Point;
		Foot.LastEndLimitWeight = EndLimitWeight;
		Foot.bHasLastEndFrame = EndFrame != nullptr;
		Foot.LastEndFrame = EndFrame ? *EndFrame : FQuat::Identity;
		if (Weight >= 1.0 && Foot.Frame == USandboxBodyController::EFrame::Actual)
		{
			// The component as the animation sees it when it evaluates: the most recent there is.
			Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Balance, *Animation, Body.FootBoneIndex[Side], Point, nullptr, EndFrame, EndLimitWeight, Body.Tuning.Balance.LegExtensionMax);
			Foot.LastFrame = Body.Mesh->GetComponentTransform();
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
		Body.PartBodyLimbs->MoveLimb(ESandboxLimbUser::Balance, *Animation, Body.FootBoneIndex[Side], Point, &Frame, EndFrame, EndLimitWeight, Body.Tuning.Balance.LegExtensionMax);
		Foot.LastFrame = Frame;
		Foot.bHasLastFrame = true;
	}
}


bool FSandboxBodyFeet::RequestStep(FName Foot, const FVector& WorldTarget, FString& OutError)
{
	const int32 Side = Foot == Body.FootBoneName[0] ? 0 : Foot == Body.FootBoneName[1] ? 1 : -1;
	if (!Body.bStarted || !Body.IsUpright() || Body.IsStepUnderWay() || Side < 0 || !Body.AnimInstance())
	{
		OutError = Side < 0 ? FString::Printf(TEXT("'%s' is not a foot of the rig"), *Foot.ToString())
			: TEXT("the body is not upright under control, or a step is under way");
		return false;
	}
	FSandboxStepRecord Plan;
	TArray<FVector2D> Sole;
	if (!Body.Stepper->PlanStep(Side, Body.Tuning.Balance.StepTimeS, Plan, Sole))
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
	if (Body.States.Now != ESandboxBodyState::Stagger)
	{
		Body.RecoveredS = 0.0;
		Body.StaggerSteps = 0;
		Body.PartBodyStateFlow->EnterState(ESandboxBodyState::Stagger, FString::Printf(TEXT("a step with %s was asked for"), *Foot.ToString()));
	}
	// First the weight goes over onto the other foot (FSandboxStepper::Update lifts this one when the step would hold): both
	// legs are solved over the pelvis's goal, which moves toward the stance foot.
	Body.Stepper->Pending.bActive = true;
	Body.Stepper->Pending.Plan = Plan;
	Body.Stepper->Pending.TargetSole = Sole;
	Body.Stepper->Pending.ElapsedS = 0.0;
	Body.Stepper->Pending.LiftedS = 0.0;
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	for (int32 Each = 0; Each < 2; ++Each)
	{
		const FVector Point = Body.Placement[Each].Mode != USandboxBodyController::EPlacement::None ? Body.Placement[Each].Point : FlatFootPoint(Each);
		PlaceFoot(Each, USandboxBodyController::EPlacement::Planted, Point, USandboxBodyController::EFrame::Stance, Limits.StepEaseS);
	}
	return true;
}


FVector FSandboxBodyFeet::StanceError(FVector OutFootAt[2], FVector& OutStance) const
{
	FVector SupportLocation;
	FQuat SupportRotation;
	Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
	OutFootAt[0] = SupportLocation;
	OutFootAt[1] = SupportLocation;
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && Assist.Side >= 0)
		{
			OutFootAt[Assist.Side] = Assist.Target.GetLocation();
		}
	}
	OutStance = SupportRotation.RotateVector(FVector(Body.StanceRightFromLeft, 0.0));
	return (OutFootAt[1] - OutFootAt[0]) - OutStance;
}


void FSandboxBodyFeet::UpdatePullFoot()
{
	SANDBOX_SCOPE(UpdatePullFoot);
	// Decision 532 (life.pull_foot_out_cm): the struck foot steps away from where the thing struck it, once the flinch has let the body
	// be; then the regrouping step closes the stance. Given up half a second after it was due (a body that steps for its balance, falls
	// or is led has other things to do with its feet).
	constexpr double GiveUpS = 0.5;
	if (Body.ElapsedS < Body.PullFootDueS)
	{
		return;
	}
	// Not while a hand holds the body, the world or a push holds it, or its pose is set from outside: on one leg against what holds it
	// (the regrouping step's own gate, which a body pushed into a wall fell through).
	const bool bCan = (Body.States.Now == ESandboxBodyState::Standing || Body.States.Now == ESandboxBodyState::Flinch) && Body.IsUpright() && !Body.IsStepUnderWay() &&
		!Body.Swing.bActive && !Body.Stepper->Pending.bActive && !Body.StepChosen.bPending && !Body.bStepNeeded && Body.PlacedFeet.Num() == 0 && !Body.ClipLead.bActive && !Body.InMechanics() &&
		Body.Sense.Holds.IsEmpty() && !Body.IsPushedOrHeld() && !Body.IsPosedFromOutside();
	const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Body.PullFootSide]);
	const FSandboxSensedBody* OtherFoot = Body.SenseBody(Body.FootBoneName[1 - Body.PullFootSide]);
	if (bCan && Foot && Foot->IsValidBodyInstance() && OtherFoot && OtherFoot->IsValidBodyInstance())
	{
		const FVector At = Foot->GetUnrealWorldTransform().GetLocation();
		FVector Way = At - Body.PullFootFromCm;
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
			Way = At - Body.Sense.Balance.CenterOfMass;
			Way.Z = 0.0;
		}
		const FVector Target = At + Way.GetSafeNormal() * Body.Tuning.Life.PullFootOutCm;
		if (Body.Regroup->RequestRegroupStep(Body.PullFootSide, Target, false))
		{
			Body.RegroupLeft = FMath::RoundToInt32(Body.Tuning.Balance.RegroupMaxSteps);
			Body.PullFootPulledSide = Body.PullFootSide;
			Body.PullFootPulledS = Body.ElapsedS;
			++Body.BehaviourView.FootPulls;
			UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: pulls %s out from under what struck it, %.0f cm, at %.3f s"),
				*Body.FootBoneName[Body.PullFootSide].ToString(), Body.Tuning.Life.PullFootOutCm, Body.ElapsedS);
			Body.PullFootSide = -1;
			return;
		}
	}
	if (Body.ElapsedS - Body.PullFootDueS > GiveUpS)
	{
		++Body.BehaviourView.FootPullsDropped;
		UE_LOG(LogSandbox, Display, TEXT("SensedBody controller: the pull of %s from under what struck it given up at %.3f s"), *Body.FootBoneName[Body.PullFootSide].ToString(), Body.ElapsedS);
		Body.PullFootSide = -1;
	}
}

