#include "SandboxBodySupport.h"
#include "SandboxBodyController.h"
#include "SandboxBodyFeet.h"
#include "SandboxBodyPalms.h"
#include "SandboxBodyStateFlow.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"
#include "SandboxBodyClips.h"
#include "SandboxBodyFeel.h"
#include "SandboxAnimInstance.h"
#include "SandboxBodyProbe.h"
#include "Behaviours/SandboxStepper.h"
#include "Behaviours/SandboxCarryAim.h"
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

double FSandboxBodySupport::DecisionMarginCm() const
{
	if (!Body.Sense.Balance.bValid)
	{
		return 0.0;
	}
	// The support a decision is made on: every foot the floor touches, whatever its load, and those it touched
	// until a moment ago. A foot that carries less than the standing threshold (balance.foot_contact_min_n)
	// is still under the body and takes weight the moment the body sways onto it; a foot knocked off the floor
	// comes back down by itself, where it is, within balance.lift_grace_s. Only a foot that has been off the
	// floor longer no longer counts. (AirS is kept by FollowSupport, which runs first.)
	TArray<FName, TInlineAllocator<2>> Planted;
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		// A foot the pose holds where it was set down after a step is support too: if the body leans off it and
		// it loses the floor for a moment, the leg still puts it there.
		const bool bHeld = Assist.Side >= 0 && Body.Placement[Assist.Side].Mode == USandboxBodyController::EPlacement::Planted;
		if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet && (Assist.AirS < Body.Tuning.Balance.LiftGraceS - KINDA_SMALL_NUMBER || bHeld))
		{
			Planted.Add(Assist.Bone);
		}
	}
	// Under a held push the centre of pressure has to be F h / (m g) further along the force than the capture
	// point alone says: that is the point that must stay inside the support.
	const FVector2D Shift = Body.WeightN > 0.0 ? Body.SustainedMomentNCm / Body.WeightN : FVector2D::ZeroVector;
	const FVector2D Point = Body.Sense.Balance.CapturePoint + Shift;
	// While a foot swings, the support is the one the step will give: the stance sole and the swinging sole at
	// its target.
	if (Body.Swing.bActive)
	{
		TArray<FVector2D> Planned;
		Body.Stepper->PlannedSupport(Planned);
		if (Planned.Num() > 0)
		{
			return FSandboxBodyProbe::MarginInsidePolygon(Planned, Point);
		}
	}
	// A foot just set down is support with its whole sole, flat where it landed, while it settles (balance.step_settle_s):
	// it comes down on its heel or edge, and the few centimetres of sole that touch at first put a capture point that the
	// step had caught with 10 cm to spare 4 cm outside, and a second step followed.
	if (Body.LandedSoleUntilS > Body.ElapsedS && Body.LandedSole.Num() > 0 && Body.LandedSoleSide >= 0)
	{
		TArray<FVector2D> Points = Body.LandedSole;
		TArray<FName, TInlineAllocator<2>> Others = Planted;
		Others.Remove(Body.FootBoneName[Body.LandedSoleSide]);
		if (Others.Num() > 0)
		{
			TArray<FVector2D> OtherSoles;
			FSandboxBodyProbe::SupportPolygon(Body.Mesh, Others, Body.Tuning.Balance.SoleToleranceCm, OtherSoles);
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
		FSandboxBodyProbe::SupportPolygon(Body.Mesh, Planted, WholeSoleToleranceCm, Polygon);
		if (Polygon.Num() > 0)
		{
			return FSandboxBodyProbe::MarginInsidePolygon(Polygon, Point);
		}
	}
	// No foot stands this instant (both lifted by a blow, or one frame without load): judged against where
	// the body stood last.
	return Body.LastSupportPolygon.Num() > 0 ? FSandboxBodyProbe::MarginInsidePolygon(Body.LastSupportPolygon, Point) : 0.0;
}


void FSandboxBodySupport::SupportFrame(FVector& OutLocation, FQuat& OutRotation) const
{
	FVector Sum = FVector::ZeroVector;
	double YawSum = 0.0;
	double FirstYaw = 0.0;
	int32 Feet = 0;
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Assist.Slot != USandboxBodyController::EAssistSlot::Feet)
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
	OutRotation = FacingAfter(Feet > 0 ? FQuat(FVector::UpVector, YawSum / Feet) : FQuat::Identity);
}

void FSandboxBodySupport::TakeStartFacing()
{
	// A body spawned turned (found on 11 December 2026 by the motions' session: one turned by 90 degrees that fell back was judged to
	// fall to its left, as the support's frame took +y for its forward). Below a millionth of a radian it is unturned and its frame
	// stays the identity it always was.
	constexpr double UnturnedRad = 1e-6;
	FQuat Tilt;
	FQuat Twist;
	(Body.Mesh ? Body.Mesh->GetComponentQuat() : FQuat::Identity).ToSwingTwist(FVector::UpVector, Tilt, Twist);
	const double Yaw = FMath::UnwindRadians(Twist.GetTwistAngle(FVector::UpVector));
	bTurnedAtStart = FMath::Abs(Yaw) > UnturnedRad;
	StartFacing = bTurnedAtStart ? FQuat(FVector::UpVector, Yaw) : FQuat::Identity;
}


FTransform FSandboxBodySupport::AssistGoal(const USandboxBodyController::FAssist& Assist) const
{
	if (Assist.AppliedLeanCm.IsZero())
	{
		return Assist.Target;
	}
	FTransform Goal = Assist.Target;
	Goal.AddToTranslation(FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0));
	return Goal;
}


void FSandboxBodySupport::SetAssistTarget(const USandboxBodyController::FAssist& Assist)
{
	const FTransform Goal = AssistGoal(Assist);
	FPhysicsControlTarget Target;
	Target.TargetPosition = Goal.GetLocation();
	Target.TargetOrientation = Goal.Rotator();
	Target.bApplyControlPointToTarget = true;
	Body.Control->SetControlTarget(Assist.Control, Target);
}


void FSandboxBodySupport::CarrySupport(double DeltaTime)
{
	// What carried the feet in the step that has just ended, its velocity weighted by how hard each foot was pushed up.
	const FVector2D Now = Body.SupportVelocityWeight > 0.0 ? Body.SupportVelocitySum / Body.SupportVelocityWeight : FVector2D::ZeroVector;
	Body.SupportVelocitySum = FVector2D::ZeroVector;
	Body.SupportVelocityWeight = 0.0;
	constexpr double StillCmS = 2.0;
	const FVector2D Wanted = Now.Size() > StillCmS ? Now : FVector2D::ZeroVector;
	if (Wanted.IsZero() && Body.SupportVelocityCmS.Size() < 0.5)
	{
		Body.SupportVelocityCmS = FVector2D::ZeroVector;
		return;
	}
	Body.SupportVelocityCmS += (Wanted - Body.SupportVelocityCmS) * FMath::Min(DeltaTime / 0.05, 1.0);
	if (!Body.IsUpright())
	{
		return;
	}
	const FVector Shift(Body.SupportVelocityCmS * DeltaTime, 0.0);
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		Assist.Target.AddToTranslation(Shift);
		Assist.FollowFrom.AddToTranslation(Shift);
		Assist.FollowTo.AddToTranslation(Shift);
		SetAssistTarget(Assist);
	}
	for (USandboxBodyController::FFootPlacement& Foot : Body.Placement)
	{
		Foot.Point += Shift;
		Foot.GlideFrom += Shift;
		Foot.LastFrame.AddToTranslation(Shift);
		Foot.FromTransform.AddToTranslation(Shift);
	}
	if (Body.Swing.bActive)
	{
		Body.Swing.From += Shift;
		Body.Swing.Target += Shift;
		Body.Swing.Point += Shift;
		Body.Swing.PassPoint += FVector2D(Shift);
		for (TArray<FVector2D>* Sole : { &Body.Swing.TargetSole, &Body.Swing.LiftSole })
		{
			for (FVector2D& Each : *Sole)
			{
				Each += FVector2D(Shift);
			}
		}
	}
	// The sole a foot landed on stands for that foot's support until LandedSoleUntilS, read when no swing is under way: it rides on
	// the support then too, not only during a swing (decision 258; a sole left behind put the support where the foot no longer was).
	if (Body.Swing.bActive || Body.LandedSoleUntilS > Body.ElapsedS)
	{
		for (FVector2D& Each : Body.LandedSole)
		{
			Each += FVector2D(Shift);
		}
	}
	for (FVector2D& Each : Body.LastSupportPolygon)
	{
		Each += FVector2D(Shift);
	}
	Body.RegroupPoint += FVector2D(Shift);
}


void FSandboxBodySupport::FollowSupport(double DeltaTime)
{
	SANDBOX_SCOPE(FollowSupport);
	CarrySupport(DeltaTime);
	// Only an upright body plants its feet; a falling or lying one has no assist to move.
	const bool bUpright = Body.IsUpright();
	bool bSupportMoved = false;
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Assist.Slot != USandboxBodyController::EAssistSlot::Feet || !Body.Sense.Balance.bValid)
		{
			continue;
		}
		// In the air is untouched by the floor: a foot that carries less than the standing threshold but still
		// rests on the floor is not in the air, and takes weight again the moment the body sways onto it.
		const bool bStanding = Assist.Side >= 0 && Body.Sense.Balance.FootForceN[Assist.Side] > 0.0;
		if (!bStanding)
		{
			Assist.AirS += DeltaTime;
		}
		else
		{
			// Landed after a real lift, not a frame without load: the foot is planted where it is now.
			if (!Assist.bStanding && Assist.AirS >= Body.Tuning.Balance.ReplantAirS - KINDA_SMALL_NUMBER && bUpright)
			{
				const FSandboxSensedBody* Foot = Body.SenseBody(Assist.Bone);
				if (Foot && Foot->IsValidBodyInstance())
				{
					// Flat on the floor: a foot that came down on its toe was planted 4 cm up and tilted, and the
					// next step of it was aimed that high and never reached the floor.
					Assist.Target = Body.PartBodyFeet->FlatFootTransform(Assist);
					SetAssistTarget(Assist);
					bSupportMoved = true;
					++Body.Telemetry.ReplantCount;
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
		for (USandboxBodyController::FAssist& Assist : Body.Assists)
		{
			if (Assist.Slot == USandboxBodyController::EAssistSlot::Feet)
			{
				continue;
			}
			Assist.FollowFrom = Assist.Target;
			Assist.FollowTo = FTransform((SupportRotation * Assist.SupportRotation).GetNormalized(), SupportLocation + SupportRotation.RotateVector(Assist.SupportLocation));
			// In a stagger the anchors set the legs' frames only, and a step has just carried the body: the glide starts
			// over the body, not at the old support. (From the old support, the planted legs pulled the body back
			// toward it, 40% of the way, and a 30 N*s push caught by a step with 10 cm to spare rebounded out of the
			// other side of the new support and took a second step.) The legs' frames go over smoothly (FSandboxStepper::Update).
			const FSandboxSensedBody* SensedBody = Body.States.Now == ESandboxBodyState::Stagger ? Body.SenseBody(Assist.Bone) : nullptr;
			if (SensedBody && SensedBody->IsValidBodyInstance())
			{
				const FVector At = SensedBody->GetUnrealWorldTransform().GetLocation() - FVector(Assist.AppliedLeanCm * Assist.LeanFactor, 0.0);
				Assist.FollowFrom.SetLocation(FVector(At.X, At.Y, Assist.FollowTo.GetLocation().Z));
			}
			Assist.FollowElapsedS = 0.0;
			Assist.FollowS = Body.PartBodyFeet->GlideSeconds(Assist.FollowFrom.GetLocation(), Assist.FollowTo.GetLocation());
		}
	}

	// The anchors on their way to a new support, eased in and out like a pose.
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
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


void FSandboxBodySupport::MeasureBalance(FSandboxBalanceView& OutView) const
{
	SANDBOX_SCOPE(MeasureBalance);
	OutView = FSandboxBalanceView();
	// Before the first step under the controller no contact has been reported: nothing is known yet.
	if (!Body.bStarted || !Body.Mesh || Body.Sense.SupportStepS <= 0.0)
	{
		return;
	}

	TArray<FSandboxBodySample> Bodies;
	FSandboxBodyProbe::SampleBodies(Body.Mesh, Bodies);
	OutView.CenterOfMass = FSandboxBodyProbe::CenterOfMass(Bodies);
	OutView.Velocity = FSandboxBodyProbe::CenterOfMassVelocity(Bodies);

	// A foot stands when the floor pushed up on it hard enough over the last step.
	const FName Feet[2] = { Body.Tuning.Rig.FootLeft, Body.Tuning.Rig.FootRight };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSandboxSensedBody* Foot = Body.SenseBody(Feet[Side]);
		if (Foot && Body.Sense.SupportImpulseNs.IsValidIndex(Foot->InstanceBodyIndex))
		{
			double PushNs = Body.Sense.SupportImpulseNs[Foot->InstanceBodyIndex].Z;
			if (!Body.ToeBoneName[Side].IsNone())
			{
				const FSandboxSensedBody* Toes = Body.SenseBody(Body.ToeBoneName[Side]);
				PushNs += Toes && Body.Sense.SupportImpulseNs.IsValidIndex(Toes->InstanceBodyIndex) ? Body.Sense.SupportImpulseNs[Toes->InstanceBodyIndex].Z : 0.0;
			}
			OutView.FootForceN[Side] = PushNs / Body.Sense.SupportStepS;
			if (OutView.FootForceN[Side] >= Body.Tuning.Balance.FootContactMinN)
			{
				OutView.StandingFeet.Add(Feet[Side]);
			}
		}
	}

	const double SoleHeightCm = FSandboxBodyProbe::SupportPolygon(Body.Mesh, OutView.StandingFeet, Body.Tuning.Balance.SoleToleranceCm, OutView.SupportPolygon);
	OutView.SupportHeightCm = OutView.IsSupported() ? SoleHeightCm : Body.LastSupportHeightCm;
	// The velocity that counts is the one over what carries the body (0 over a floor that is still).
	OutView.Velocity -= FVector(Body.SupportVelocityCmS, 0.0);
	OutView.CapturePoint = FSandboxBodyProbe::CapturePoint(OutView.CenterOfMass, OutView.Velocity, OutView.CenterOfMass.Z - OutView.SupportHeightCm, Body.GravityCmS2);
	// R4 (balance.capture_spin_per_s): the capture point of a turning body, moved by where the floor's push would take its spin away.
	if (Body.Tuning.Balance.CaptureSpinPerS > 0.0)
	{
		double MassKg = 0.0;
		for (const FSandboxBodySample& Sample : Bodies)
		{
			MassKg += Sample.MassKg;
		}
		if (MassKg > 0.0 && Body.GravityCmS2 > 0.0)
		{
			const FVector Spin = FSandboxBodyProbe::CentroidalAngularMomentum(Bodies, OutView.CenterOfMass, OutView.Velocity + FVector(Body.SupportVelocityCmS, 0.0));
			OutView.CapturePoint += FVector2D(Spin.Y, -Spin.X) * (Body.Tuning.Balance.CaptureSpinPerS / (MassKg * Body.GravityCmS2));
		}
	}
	if (OutView.IsSupported())
	{
		OutView.CenterOfMassMarginCm = FSandboxBodyProbe::MarginInsidePolygon(OutView.SupportPolygon, FVector2D(OutView.CenterOfMass.X, OutView.CenterOfMass.Y));
		OutView.CaptureMarginCm = FSandboxBodyProbe::MarginInsidePolygon(OutView.SupportPolygon, OutView.CapturePoint);
	}
	OutView.bValid = true;
}


void FSandboxBodySupport::UpdateAssistLoad()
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
	Body.Authority.Entries.Reset();
	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		const FSandboxSensedBody* SensedBody = Body.SenseBody(Assist.Bone);
		if (!SensedBody || !SensedBody->IsValidBodyInstance())
		{
			continue;
		}
		FSandboxAssistTuning Slot = Body.AssistTuning(Assist.Slot);
		FTransform Goal = AssistGoal(Assist);
		FVector GoalVelocityMps = FVector::ZeroVector;
		if (Body.IsSwingFoot(Assist))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Goal.SetLocation(Body.Swing.Point);
			GoalVelocityMps = Body.Swing.VelocityCmS * 0.01;
		}

		// Centimetres to metres.
		const FVector TargetCom = Goal.TransformPositionNoScale(SensedBody->GetMassSpaceLocal().GetLocation());
		const FVector ErrorM = (TargetCom - SensedBody->GetCOMPosition()) * 0.01;
		const FVector VelocityMps = SensedBody->GetUnrealWorldVelocity() * 0.01 - GoalVelocityMps;
		if (Body.States.Now == ESandboxBodyState::GetUp)
		{
			const double Ease = Body.PartBodyStateFlow->AssistStateEase();
			Slot.HorizontalNPerM *= Ease;
			Slot.VerticalNPerM *= Ease;
			Slot.AngularNmPerRad *= Ease;
		}
		{
			const double WorldShare = Body.WorldShareOf(Assist.Slot);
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

		const FQuat Delta = (Assist.Target.GetRotation() * SensedBody->GetUnrealWorldTransform().GetRotation().Inverse()).GetShortestArcWith(FQuat::Identity);
		const FVector ErrorRad = Delta.ToRotationVector();
		const double SlotTorqueNm = Slot.AngularNmPerRad * (ErrorRad - SensedBody->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS).Size();
		TorqueNm += Slot.MaxTorqueNm > 0.0 ? FMath::Min(SlotTorqueNm, Slot.MaxTorqueNm) : SlotTorqueNm;

		FVector EntryTorqueNm = Slot.AngularNmPerRad * (ErrorRad - SensedBody->GetUnrealWorldAngularVelocityInRadians() * Slot.DampingS);
		if (Slot.MaxTorqueNm > 0.0)
		{
			EntryTorqueNm = EntryTorqueNm.GetClampedToMaxSize(Slot.MaxTorqueNm);
		}
		if (!CommandN.IsNearlyZero(1.0e-9) || !EntryTorqueNm.IsNearlyZero(1.0e-9))
		{
			FSandboxAuthorityEntry& Entry = Body.Authority.Entries.AddDefaulted_GetRef();
			Entry.Bone = Assist.Bone;
			Entry.Source = FSandboxAuthorityEntry::ESource::Assist;
			Entry.ForceN = CommandN;
			Entry.TorqueNm = EntryTorqueNm;
		}
	}

	// What the carry asks of the world is assist like any other.
	if (Body.Carry.GetShare() > 0.0)
	{
		const FSandboxCarrySettings Settings = Body.CarryAim->Settings();
		ForceN += Body.Carry.LoadN(Settings, Body.Carry.GetShare());
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			const FVector CarryN = Body.Carry.ForceOn(Index, Settings, Body.Carry.GetShare());
			const FVector CarryNm = Body.Carry.TorqueOn(Index, Settings, Body.Carry.GetShare());
			if (!CarryN.IsNearlyZero(1.0e-9) || !CarryNm.IsNearlyZero(1.0e-9))
			{
				FSandboxAuthorityEntry& Entry = Body.Authority.Entries.AddDefaulted_GetRef();
				Entry.Bone = Body.Carry.BoneAt(Index);
				Entry.Source = FSandboxAuthorityEntry::ESource::Carry;
				Entry.ForceN = CarryN;
				Entry.TorqueNm = CarryNm;
			}
		}
	}
	Body.AssistLoad.ForceShare = Body.WeightN > 0.0 ? ForceN / Body.WeightN : 0.0;
	Body.AssistLoad.TorqueShare = Body.WeightN > 0.0 ? TorqueNm / (Body.WeightN * Body.StandingComHeightM) : 0.0;
	for (int32 SlotIndex = 0; SlotIndex < FSandboxAssistLoad::SlotCount; ++SlotIndex)
	{
		Body.AssistLoad.HorizontalShare[SlotIndex] = Body.WeightN > 0.0 ? HorizontalN[SlotIndex] / Body.WeightN : 0.0;
		Body.AssistLoad.VerticalShare[SlotIndex] = Body.WeightN > 0.0 ? VerticalN[SlotIndex] / Body.WeightN : 0.0;
	}
}


bool FSandboxBodySupport::IsFallReady() const
{
	return Body.Tuning.FallAim.Ready > 0.5 && Body.FallSignS >= 0.0 && (Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger);
}


double FSandboxBodySupport::FallSignMarginCm() const
{
	// Within fall.sign_step_support_s before a step's planned landing (not after it: a swing past its time has not landed, and may never),
	// or after a landing that touched the floor while that foot's sole does not yet bear the support's share (decision 479, after a fresh
	// reader of the code: the sign needs only 0.03 s, and a foot just down counts in the support from 20 N).
	const double WindowS = Body.Tuning.FallAim.SignStepSupportS;
	if (WindowS <= 0.0 || !Body.Sense.Balance.IsSupported())
	{
		return Body.Sense.Balance.CaptureMarginCm;
	}
	const TArray<FVector2D>* Sole = nullptr;
	if (Body.Swing.bActive)
	{
		if (Body.Swing.TargetSole.Num() > 0 && Body.Swing.ElapsedS <= Body.Swing.DurationS && Body.Swing.DurationS - Body.Swing.ElapsedS <= WindowS)
		{
			Sole = &Body.Swing.TargetSole;
		}
	}
	else if (Body.bLandedSoleTouched && Body.LandedSoleAtS >= 0.0 && Body.ElapsedS - Body.LandedSoleAtS <= WindowS && Body.LandedSole.Num() > 0)
	{
		Sole = &Body.LandedSole;
	}
	if (Sole == nullptr)
	{
		return Body.Sense.Balance.CaptureMarginCm;
	}
	TArray<FVector2D> ToCome = Body.Sense.Balance.SupportPolygon;
	ToCome.Append(*Sole);
	TArray<FVector2D> Hull;
	FSandboxBodyProbe::ConvexHull2D(ToCome, Hull);
	return Hull.Num() > 2 ? FMath::Max(Body.Sense.Balance.CaptureMarginCm, FSandboxBodyProbe::MarginInsidePolygon(Hull, Body.Sense.Balance.CapturePoint)) : Body.Sense.Balance.CaptureMarginCm;
}


void FSandboxBodySupport::MeasureFallSign(float DeltaTime)
{
	// L5, step 1: read only. The sign is looked for while the body flinches or staggers; what it was a sign of is told by the state
	// the body is in once it does neither: falling (the sign came before the fall was called, by so long) or standing (it stood).
	const FSandboxFallAimTuning& Limits = Body.Tuning.FallAim;
	if (Limits.SignOutsideCm <= 0.0)
	{
		return;
	}
	const bool bUp = Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger;
	if (bUp)
	{
		// (R4 after decision 267, balance.clip_lead_drop_ready_s: no sign so soon after a lead's drop; the led step's speed puts the capture
		// point outside the one foot it stands on.)
		const bool bJustLetGo = Body.Tuning.Balance.ClipLeadDropReadyS > 0.0 && Body.ClipLeadLastDropS >= 0.0 &&
			Body.ElapsedS - Body.ClipLeadLastDropS < Body.Tuning.Balance.ClipLeadDropReadyS;
		const bool bOut = !bJustLetGo && Body.Sense.Balance.bValid && Body.Sense.Balance.IsSupported() && FallSignMarginCm() <= -Limits.SignOutsideCm;
		FallSignHeldS = bOut ? FallSignHeldS + DeltaTime : 0.0;
		if (Body.FallSignS < 0.0 && bOut && FallSignHeldS >= Limits.SignHoldS - KINDA_SMALL_NUMBER)
		{
			Body.FallSignS = Body.ElapsedS;
			++Body.FallSignView.Signs;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: a sign of a fall at %.3f s: the capture point %.1f cm outside the support for %.2f s"),
				Body.ElapsedS, -FallSignMarginCm(), FallSignHeldS);
		}
	}
	else
	{
		FallSignHeldS = 0.0;
		if (Body.States.Now == ESandboxBodyState::Falling && bFallSignWasUp)
		{
			if (Body.FallSignS >= 0.0)
			{
				// (To when the fall was called, not to this tick: most falls are called in UpdateState, after this measure has run,
				// and were seen a tick late; the seventh reading.)
				Body.FallSignView.LeadS.Add(FMath::Max(Body.States.EnteredS - Body.FallSignS, 0.0));
			}
			else
			{
				++Body.FallSignView.FallsWithout;
			}
			Body.FallSignS = -1.0;
		}
		// (A sign followed by standing is counted by EnterState, in the tick the body stands.)
	}
	bFallSignWasUp = bUp;
}


void FSandboxBodySupport::GetControlView(FSandboxBodyControlView& OutView) const
{
	OutView.Muscles.Reset();
	OutView.Assists.Reset();
	// Physics Control has cached a target pose only once it has been updated.
	if (!Body.bStarted || !Body.Control || !Body.Mesh || Body.ElapsedS <= 0.0 || !Body.bTargetsCached)
	{
		return;
	}

	for (const USandboxBodyController::FMuscle& Muscle : Body.Muscles)
	{
		const FSandboxSensedBody* Parent = Body.SenseBody(Muscle.ParentBone);
		const FSandboxSensedBody* Child = Body.SenseBody(Muscle.ChildBone);
		if (!Parent || !Child || !Parent->IsValidBodyInstance() || !Child->IsValidBodyInstance())
		{
			continue;
		}
		// The muscle holds the child's orientation relative to the parent as it is in the cached target
		// pose. Carried over to where the parent body really is, that is where the child should point.
		const FQuat CachedParent = Body.Control->GetCachedBoneTransform(Body.Mesh, Muscle.ParentBone).GetRotation();
		const FQuat CachedChild = Body.Control->GetCachedBoneTransform(Body.Mesh, Muscle.ChildBone).GetRotation();
		const FQuat Relative = CachedParent.Inverse() * CachedChild;

		FSandboxMuscleView& View = OutView.Muscles.AddDefaulted_GetRef();
		View.ParentBone = Muscle.ParentBone;
		View.ChildBone = Muscle.ChildBone;
		View.Group = Muscle.Group;
		View.Strength = Body.PartBodyMuscles->MuscleScale(Muscle.Group);
		View.bDriven = Body.Tuning.Muscle(Muscle.Group).StiffnessNmPerRad > 0.0;
		View.TargetRotation = (Parent->GetUnrealWorldTransform().GetRotation() * Relative).GetNormalized();
		View.ErrorRad = View.TargetRotation.AngularDistance(Child->GetUnrealWorldTransform().GetRotation());
		View.TargetOffsetRad = Relative.AngularDistance(Muscle.ReferenceRelative);
		View.TargetRelative = Relative;
		View.StiffnessNmPerRad = Muscle.StiffnessNmPerRad;
		View.DampingNmsPerRad = Muscle.DampingNmsPerRad;
		View.MaxTorqueNm = Muscle.MaxTorqueNm;
		View.PoseVelocityShare = Muscle.PoseVelocityShare;
	}

	for (const USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		// Active as the springs are handed to the solver in this state (PushTuningToControls): getting up, the old assist is 0 and
		// the carry pulls instead.
		FSandboxAssistTuning Slot = Body.AssistTuning(Assist.Slot);
		if (Body.IsSwingFoot(Assist))
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
		}
		if (Body.IsClipLedAssistOff())
		{
			Slot.HorizontalNPerM = 0.0;
			Slot.VerticalNPerM = 0.0;
			Slot.AngularNmPerRad = 0.0;
		}
		const double Share = Body.PartBodyStateFlow->AssistStateEase() * Body.WorldShareOf(Assist.Slot);
		FSandboxAssistView& View = OutView.Assists.AddDefaulted_GetRef();
		View.Bone = Assist.Bone;
		View.Target = AssistGoal(Assist);
		View.bActive = Share > 0.0 && (Slot.HorizontalNPerM > 0.0 || Slot.VerticalNPerM > 0.0 || Slot.AngularNmPerRad > 0.0);
	}

	OutView.Carry.Reset();
	if (Body.Carry.GetShare() > 0.0)
	{
		const FSandboxCarrySettings Settings = Body.CarryAim->Settings();
		for (int32 Index = 0; Index < Body.Carry.Num(); ++Index)
		{
			FSandboxCarryView View;
			View.Bone = Body.Carry.BoneAt(Index);
			if (Body.Carry.ComOf(Index, View.TargetComCm, View.ComCm))
			{
				View.ForceN = Body.Carry.ForceOn(Index, Settings, Body.Carry.GetShare());
				OutView.Carry.Add(View);
			}
		}
	}
}

