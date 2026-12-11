#include "SandboxStrategies.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyPose.h"
#include "SandboxBodyMuscles.h"

#include "SandboxBodyController.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"
#include "SandboxCover.h"
#include "SandboxGetUp.h"
#include "SandboxFall.h"
#include "SandboxPullWalk.h"
#include "SandboxStepper.h"
#include "SandboxRegroup.h"
#include "SandboxIdleLife.h"
#include "SandboxBodyShared.h"
#include "SandboxBodyShared.h"

using SandboxBodyShared::MergeTurn;


void FSandboxStrategies::Update(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateStrategies);
	// Mechanics first (N4): the goals of the strategies, the arms' and the lean's stay what they were at the hit.
	if (Body.InMechanics())
	{
		return;
	}
	const FSandboxBalanceTuning& Limits = Body.Tuning.Balance;
	const bool bUpright = Body.IsUpright();
	FVector2D LeanGoal = FVector2D::ZeroVector;
	FVector2D HipGoal = FVector2D::ZeroVector;
	double ArmGoal[ArmWayCount] = { 0.0, 0.0, 0.0, 0.0 };
	FVector2D ShiftGoal = FVector2D::ZeroVector;
	StrategyErrorCm = FVector2D::ZeroVector;
	const int32 Feet = Body.Sense.Balance.bValid ? Body.Sense.Balance.StandingFeet.Num() : 0;

	// Leaning into a held push: the centre of mass goes F h / (m g) toward the force, so that the centre of
	// pressure can stay in the middle of the feet. It follows the sustained force with the strategies' lag,
	// and lets go of the lean the same way.
	FVector2D LeanGoal2 = FVector2D::ZeroVector;
	if (bUpright && Body.WeightN > 0.0)
	{
		// R4, the legs (balance.led_lean_share): a body led by a pull leans against it less (1: as much as ever).
		LeanGoal2 = LeanInto(Body.SustainedMomentNCm, Body.WeightN, Body.Regroup->IsLedByPull(), Body.Tuning.Balance.LedLeanShare, Limits.LeanMaxCm);
	}
	{
		const double LeanFollow = Limits.ResponseS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Limits.ResponseS) : 1.0;
		Body.LeanCm += (LeanGoal2 - Body.LeanCm) * LeanFollow;
		if (LeanGoal2.IsZero() && Body.LeanCm.Size() < 1.0e-6)
		{
			Body.LeanCm = FVector2D::ZeroVector;
		}
	}
	// The idle's sway is a lean like the one into a push, and goes the same way: anchors, reference and ankles.
	const FVector2D IdleShiftWorldCm = Body.IdleLife ? Body.IdleLife->ShiftWorldCm() : FVector2D::ZeroVector;
	const FVector2D IdleLeanCm = IdleShiftWorldCm.IsZero() ? Body.IdleSwayCm : Body.IdleSwayCm + IdleShiftWorldCm;
	const FVector2D LeaningCm = IdleLeanCm.IsZero() ? Body.LeanCm : Body.LeanCm + IdleLeanCm;
	// The assist leans with the body rather than holding it upright against the push.
	for (USandboxBodyController::FAssist& Assist : Body.Assists)
	{
		if (Assist.Slot != USandboxBodyController::EAssistSlot::Feet && Assist.AppliedLeanCm != LeaningCm)
		{
			Assist.AppliedLeanCm = LeaningCm;
			Body.PartBodySupport->SetAssistTarget(Assist);
		}
	}

	if (bUpright && Feet > 0)
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
		SupportForward = SupportRotation.RotateVector(FVector(0.0, 1.0, 0.0));
		SupportSide = SupportRotation.RotateVector(FVector(1.0, 0.0, 0.0));
		// A level way in the support's own axes: forward, sideways.
		const auto InSupportAxes = [this](double X, double Y)
		{
			return FVector2D(X * SupportForward.X + Y * SupportForward.Y, X * SupportSide.X + Y * SupportSide.Y);
		};
		const FVector Reference = SupportLocation + SupportRotation.RotateVector(Body.ComSupportLocation);
		// A weight shift moves the place the body is to stand over, like a lean. (Left out, the ankles brought the
		// body back toward the middle of its feet while the legs' frames took it to the stance foot: of a shift of
		// 19 cm forward out of a lunge the pelvis went 5.)
		StrategyErrorCm = Body.Sense.Balance.CapturePoint - (FVector2D(Reference.X, Reference.Y) + LeaningCm + Body.Stepper->Shift());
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
			if (Body.States.Now == ESandboxBodyState::Standing)
			{
				// The slow part keeps the pelvis over the place it stands on, which is where the assist's anchor
				// holds it: whatever steady offset the posture settles into under its weight is taken up by the
				// ankles instead of by the assist.
				FVector2D PelvisErrorCm = FVector2D::ZeroVector;
				if (const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist())
				{
					const FSandboxSensedBody* Sensed = Body.SenseBody(Pelvis->Bone);
					if (Sensed && Sensed->IsValidBodyInstance())
					{
						const FVector Offset = Sensed->GetCOMPosition() - Body.PartBodySupport->AssistGoal(*Pelvis).TransformPositionNoScale(Sensed->GetMassSpaceLocal().GetLocation());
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
		const double StiffnessNmPerRad = Body.Tuning.Legs.StiffnessNmPerRad * Body.PartBodyMuscles->MuscleScale(ESandboxMuscleGroup::Legs) * Feet;
		if (StiffnessNmPerRad > 0.0)
		{
			const FVector2D ShiftM = (FVector2D(Error.X * Limits.AnkleGain, 0.0) + AnkleIntegralCm) * 0.01;
			// Leaning into a held push the body tilts about its ankles as a whole: their targets turn by the
			// lean's angle, so that the muscles hold the lean instead of pulling the body back upright (the
			// push's torque and the lean's weight cancel at the ankles). A lean forward turns the body away from
			// a centre of pressure behind it, hence the sign.
			const FVector2D Lean = InSupportAxes(LeaningCm.X, LeaningCm.Y);
			const FVector2D TiltRad = -Lean / Body.ComHeightCm;
			const double MaxRad = FMath::DegreesToRadians(Limits.AnkleMaxDeg);
			if (Body.Tuning.Weight.AnkleAsTorque > 0.5 && Body.IsPushByPlace())
			{
				// The shift as a place the floor pushes at (UpdateWeight); the targets turn by the lean alone.
				LeanGoal.X = FMath::Clamp(TiltRad.X, -MaxRad, MaxRad);
				LeanGoal.Y = FMath::Clamp(TiltRad.Y, -MaxRad, MaxRad);
				ShiftGoal = (FVector2D(SupportForward.X, SupportForward.Y) * ShiftM.X + FVector2D(SupportSide.X, SupportSide.Y) * ShiftM.Y) * 100.0;
			}
			else
			{
				LeanGoal.X = FMath::Clamp(ShiftM.X * Body.WeightN / StiffnessNmPerRad + TiltRad.X, -MaxRad, MaxRad);
				LeanGoal.Y = FMath::Clamp(ShiftM.Y * Body.WeightN / StiffnessNmPerRad + TiltRad.Y, -MaxRad, MaxRad);
			}
		}

		// Arms: thrown the way the body tips, in proportion to how far the capture point has got from where the body
		// stands (poses.balance_*). Nothing inside the dead zone, where quiet standing and the idle's sway stay.
		// (Not within balance.clip_lead_drop_calm_s of a lead's drop: the led step's speed is no tipping to throw the arms for.)
		if (Limits.ArmFullCm > Limits.ArmDeadCm && !Body.IsCalmAfterLeadDrop())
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
		const double OutsideCm = FMath::Max(-Body.LastDecisionMarginCm, 0.0);
		if (OutsideCm > 0.0 && Limits.HipDegPerCm > 0.0 && Error.X != 0.0)
		{
			const double BendRad = FMath::DegreesToRadians(FMath::Min(OutsideCm * Limits.HipDegPerCm, Limits.HipMaxDeg));
			HipGoal = FVector2D(FMath::Sign(Error.X) * BendRad, 0.0);
		}

		// R4 (balance.swing_counter_deg_per_cm): the trunk as a counterweight while a foot swings far, bent away from that foot.
		if (Limits.SwingCounterDegPerCm > 0.0 && Body.Swing.bActive)
		{
			const FSandboxSensedBody* StanceFoot = Body.SenseBody(Body.FootBoneName[1 - Body.Swing.Side]);
			if (StanceFoot && StanceFoot->IsValidBodyInstance())
			{
				const FVector StanceAt = StanceFoot->GetUnrealWorldTransform().GetLocation();
				// How far the foot has swung from where it lifted (from the stance foot it would bend every step sideways at once).
				const FVector2D Reach(Body.Swing.Point.X - Body.Swing.From.X, Body.Swing.Point.Y - Body.Swing.From.Y);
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
		&& (Body.States.Now == ESandboxBodyState::Flinch || Body.States.Now == ESandboxBodyState::Stagger))
	{
		const USandboxBodyController::FAssist* Pelvis = Body.FindPelvisAssist();
		const FSandboxSensedBody* Sensed = Pelvis ? Body.SenseBody(Pelvis->Bone) : nullptr;
		if (Sensed && Sensed->IsValidBodyInstance())
		{
			const FVector Up = Sensed->GetUnrealWorldTransform().GetRotation().RotateVector(Pelvis->Target.GetRotation().UnrotateVector(FVector::UpVector));
			const FVector Axis = FVector::CrossProduct(Up, FVector::UpVector);
			const double Sine = Axis.Size();
			if (Sine > 1.0e-6 && Limits.UprightShare > 0.0)
			{
				UprightGoal = Axis / Sine * (FMath::Atan2(Sine, Up.Z) * Limits.UprightShare);
			}
			// The damping part (balance.upright_damping_s): against the pelvis's pitch and roll, not its turn about the vertical.
			if (Limits.UprightDampingS > 0.0)
			{
				const FVector Spin = Sensed->GetUnrealWorldAngularVelocityInRadians();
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
		const double LegGoal = !UprightRad.IsZero() && Body.Sense.Balance.bValid && Body.Sense.Balance.StandingFeet.Contains(Body.FootBoneName[Side]) ? 1.0 : 0.0;
		UprightLeg[Side] = UprightRad.IsZero() ? 0.0 : UprightLeg[Side] + (LegGoal - UprightLeg[Side]) * Follow;
	}
	Body.StrategyShiftCm += (ShiftGoal - Body.StrategyShiftCm) * Follow;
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

void FSandboxStrategies::AddTurns(TArray<FSandboxPoseTurn>& Turns) const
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
		const FSandboxSensedBody* Foot = Body.SenseBody(Body.FootBoneName[Side]);
		const FSandboxSensedBody* Thigh = Body.SenseBody(Body.ThighBoneName[Side]);
		if (!Foot || !Thigh || !Foot->IsValidBodyInstance() || !Thigh->IsValidBodyInstance())
		{
			continue;
		}
		// The foot stays on the floor while everything above it turns by Legs: relative to its calf it turns back.
		const FQuat FootWorld = Foot->GetUnrealWorldTransform().GetRotation();
		AddTurn(Body.FootBoneIndex[Side], FootWorld.Inverse() * Legs.Inverse() * FootWorld);
		// The thigh stays while the trunk bends: relative to the pelvis it turns back.
		const FQuat ThighWorld = Thigh->GetUnrealWorldTransform().GetRotation();
		AddTurn(Body.ThighBoneIndex[Side], ThighWorld.Inverse() * Trunk.Inverse() * ThighWorld);
		// R4 (balance.lean_hips_level): the parallelogram by the muscles. The thigh leans with the legs while the pelvis stays level:
		// relative to the pelvis it turns by the sideways lean.
		if (Body.Tuning.Balance.LeanHipsLevel > 0.5 && !Sideways.Equals(FQuat::Identity, 0.0))
		{
			AddTurn(Body.ThighBoneIndex[Side], ThighWorld.Inverse() * Sideways * ThighWorld);
		}
		// The righting of the pelvis (balance.upright_share): only the legs that stand turn it, a stepping leg is left to its step
		// (each leg's share follows its foot with the lag, UprightLeg).
		if (!UprightRad.IsZero() && UprightLeg[Side] > 0.0)
		{
			const FQuat Upright(UprightRad.GetSafeNormal(), UprightRad.Size() * UprightLeg[Side]);
			AddTurn(Body.ThighBoneIndex[Side], ThighWorld.Inverse() * Upright.Inverse() * ThighWorld);
		}
	}
}

void FSandboxStrategies::AddArmTurns(TArray<FSandboxPoseTurn>& Turns) const
{
	if (ArmShare[ArmBack] == 0.0 && ArmShare[ArmForward] == 0.0 && ArmShare[ArmLeft] == 0.0 && ArmShare[ArmRight] == 0.0)
	{
		return;
	}
	const FSandboxPose ToRight = ArmShare[ArmRight] > 0.0 ? FSandboxPoseTuning::Mirrored(Body.Tuning.Poses.BalanceSide) : FSandboxPose();
	const FSandboxPose* const Poses[ArmWayCount] = { &Body.Tuning.Poses.BalanceBack, &Body.Tuning.Poses.BalanceForward, &Body.Tuning.Poses.BalanceSide, &ToRight };
	TArray<FSandboxPoseTurn> Added;
	for (int32 Way = 0; Way < ArmWayCount; ++Way)
	{
		if (ArmShare[Way] <= 0.0)
		{
			continue;
		}
		Body.PoseRig.BuildTurns(*Poses[Way], ArmShare[Way], Added);
		// (The swing against the stepping leg only for the arms thrown forward or back: the arm out to a side is the one that meets a wall.)
		Body.PartBodyPose->ScaleSideTurns(Added, /*bWithSwing*/ Way == ArmBack || Way == ArmForward);
		for (const FSandboxPoseTurn& Turn : Added)
		{
			const int32 Bone = Turn.MeshBoneIndex;
			MergeTurn(Turns, Bone, Turn.Turn);
		}
	}
}
