#include "SandboxIdleLife.h"
#include "SandboxBodySupport.h"
#include "SandboxBodyPose.h"

#include "SandboxBodyController.h"
#include "SandboxHurtLeg.h"
#include "SandboxCore.h"
#include "SandboxTiming.h"

bool FSandboxIdleLife::IsActive() const
{
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	return Life.IdleLook > 0.5 || Life.IdleShift > 0.5 || IsLegHurt(Body) || LookUntilS >= 0.0 || ShiftNowCm != 0.0 || ShiftMidCm != 0.0;
}

bool FSandboxIdleLife::IsCalm() const
{
	return Body.States.Now == ESandboxBodyState::Standing && !Body.IsPosedFromOutside() && !Body.IsPushedOrHeld() && Body.Sense.Holds.IsEmpty() &&
		(Body.LastHitS < 0.0 || Body.ElapsedS - Body.LastHitS >= Body.Tuning.Life.IdleAfterS);
}

FVector FSandboxIdleLife::LookPointCm() const
{
	// Fixed: how far away the point looked at is; only its direction matters to the gaze.
	constexpr double LookAwayCm = 300.0;
	FVector SupportLocation;
	FQuat SupportRotation;
	Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
	const FSandboxSensedBody* Head = Body.Mesh ? Body.SenseBody(Body.Tuning.Rig.Head) : nullptr;
	// Fixed: where the eyes are taken to be over the support when the head's body cannot be read.
	constexpr double EyeCm = 150.0;
	const FVector Eye = Head && Head->IsValidBodyInstance() ? Head->GetCOMPosition() : SupportLocation + FVector(0.0, 0.0, EyeCm);
	const double Yaw = FMath::DegreesToRadians(LookYawDeg);
	const double Pitch = FMath::DegreesToRadians(LookPitchDeg);
	const FVector Way(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch));
	return Eye + SupportRotation.RotateVector(Way) * LookAwayCm;
}

void FSandboxIdleLife::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateIdleLife);
	if (!IsActive())
	{
		return;
	}
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const double ElapsedS = Body.ElapsedS;
	const bool bLook = Life.IdleLook > 0.5;
	const bool bShift = Life.IdleShift > 0.5;
	const bool bHurt = IsLegHurt(Body);
	const bool bCalm = IsCalm();
	CalmS = bCalm ? CalmS + DeltaTime : 0.0;
	const bool bSettled = bCalm && CalmS >= Life.IdleAfterS;

	// The look about: begun only by a settled body whose gaze nothing else asks for; ended by its time or by anything that happens.
	// (A gaze steered by what the body sees, a session with -Perception, is asked for all the time.)
	const bool bGazeSteered = Body.bPerceptionAllowed && Body.Tuning.Perception.Enabled > 0.5 && Body.Tuning.Perception.Gaze > 0.5;
	if (LookUntilS >= 0.0 && LookEnds(bLook, bCalm, bGazeSteered, Body.LookBlowDueS >= 0.0, ElapsedS >= LookUntilS))
	{
		LookUntilS = -1.0;
		LookDueS = -1.0;
	}
	if (!bLook || !bSettled)
	{
		LookDueS = -1.0;
	}
	else if (LookUntilS < 0.0)
	{
		if (LookDueS < 0.0)
		{
			LookDueS = ElapsedS + Life.IdleLookEveryS + Life.IdleLookEveryMoreS * Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleLook, LookDraws);
		}
		else if (ElapsedS >= LookDueS && !bGazeSteered && Body.LookBlowDueS < 0.0 && !Body.IsStirLooking())
		{
			// Its three draws, in their order (LookFromDraws).
			const double SideDraw = Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleLook, LookDraws);
			const double PitchDraw = Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleLook, LookDraws);
			const double TimeDraw = Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleLook, LookDraws);
			double ForS = 0.0;
			LookFromDraws(SideDraw, PitchDraw, TimeDraw, Life.IdleLookYawDeg, Life.IdleLookPitchDeg, Life.IdleLookS, LookYawDeg, LookPitchDeg, ForS);
			LookUntilS = ElapsedS + ForS;
			++Body.BehaviourView.IdleLooks;
			UE_LOG(LogSandbox, Display, TEXT("Body controller: looks about at %.3f s, %.0f degrees to the side and %.0f up, for %.2f s"), ElapsedS, LookYawDeg,
				LookPitchDeg, LookUntilS - ElapsedS);
		}
	}

	// The shift of the weight: a settled body leans toward one foot and, a pause later, toward the other; anything that happens
	// brings it back to the middle.
	const int32 HurtSide = Body.HurtLeg->Leg();
	const FSandboxSensedBody* HurtFoot = bHurt ? Body.SenseBody(Body.FootBoneName[HurtSide]) : nullptr;
	const FSandboxSensedBody* GoodFoot = bHurt ? Body.SenseBody(Body.FootBoneName[1 - HurtSide]) : nullptr;
	const bool bSpared = bHurt && Body.States.Now == ESandboxBodyState::Standing && !Body.IsPosedFromOutside() && !Body.IsPushedOrHeld() &&
		Body.Sense.Holds.IsEmpty() && HurtFoot && GoodFoot && HurtFoot->IsValidBodyInstance() && GoodFoot->IsValidBodyInstance();
	if (bSpared)
	{
		// The hurt leg is spared: the weight goes toward the other foot, by the idle shift's own lean (the idle's shifts wait). (A knee
		// bent by a pose besides was tried: the feet's assist held the foot the pose lifted, with a fifth of the body's weight.)
		FVector ShiftLocation;
		FQuat ShiftRotation;
		Body.PartBodySupport->SupportFrame(ShiftLocation, ShiftRotation);
		const double Across = FVector::DotProduct(GoodFoot->GetUnrealWorldTransform().GetLocation() - HurtFoot->GetUnrealWorldTransform().GetLocation(),
			ShiftRotation.RotateVector(FVector(1.0, 0.0, 0.0)));
		ShiftGoalCm = (Across >= 0.0 ? 1.0 : -1.0) * Life.HurtLegCm;
		ShiftDueS = -1.0;
		Body.BehaviourView.HurtLegShiftS += DeltaTime;
	}
	else if (!bShift || !bSettled)
	{
		ShiftGoalCm = 0.0;
		ShiftDueS = -1.0;
	}
	else if (ShiftDueS < 0.0)
	{
		ShiftDueS = ElapsedS + Life.IdleShiftEveryS + Life.IdleShiftEveryMoreS * Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleShift, ShiftDraws);
	}
	else if (ElapsedS >= ShiftDueS)
	{
		ShiftSide = -ShiftSide;
		// Fixed, the shape of the spread: a shift is from this share of idle_shift_cm to all of it.
		constexpr double LeastShift = 0.6;
		ShiftGoalCm = ShiftSide * Life.IdleShiftCm * FMath::Lerp(LeastShift, 1.0, Body.PartBodyPose->IdleDraw(FSandboxChance::EPurpose::IdleShift, ShiftDraws));
		ShiftDueS = -1.0;
		++Body.BehaviourView.IdleShifts;
		UE_LOG(LogSandbox, Display, TEXT("Body controller: shifts its weight %.1f cm to the side at %.3f s"), ShiftGoalCm, ElapsedS);
	}
	// Eased twice (a follow of a follow), so that the lean neither starts nor stops in one frame. Fixed: each follow's time is this
	// part of idle_shift_in_s, with which the two in a row are there, to a tenth, after that time.
	constexpr double FollowsIn = 4.0;
	const double Follow = Life.IdleShiftInS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime * FollowsIn / Life.IdleShiftInS) : 1.0;
	ShiftMidCm += (ShiftGoalCm - ShiftMidCm) * Follow;
	ShiftNowCm += (ShiftMidCm - ShiftNowCm) * Follow;
	if (ShiftGoalCm == 0.0 && FMath::Abs(ShiftNowCm) < 1.0e-4 && FMath::Abs(ShiftMidCm) < 1.0e-4)
	{
		ShiftNowCm = 0.0;
		ShiftMidCm = 0.0;
	}
	if (ShiftNowCm == 0.0)
	{
		ShiftWorld = FVector2D::ZeroVector;
	}
	else
	{
		FVector SupportLocation;
		FQuat SupportRotation;
		Body.PartBodySupport->SupportFrame(SupportLocation, SupportRotation);
		const FVector World = SupportRotation.RotateVector(FVector(ShiftNowCm, 0.0, 0.0));
		ShiftWorld = FVector2D(World.X, World.Y);
		Body.BehaviourView.IdleShiftMaxCm = FMath::Max(Body.BehaviourView.IdleShiftMaxCm, FMath::Abs(ShiftNowCm));
	}
}

bool FSandboxIdleLife::IsLegHurt(const USandboxBodyController& Body)
{
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	return Life.HurtLeg > 0.5 && Life.HurtLegCm > 0.0 && Body.HurtLeg->Leg() >= 0 && Body.ElapsedS - Body.HurtLeg->StruckAtS() < Life.HurtLegS;
}

void FSandboxIdleLife::LookFromDraws(double SideDraw, double PitchDraw, double TimeDraw, double YawRangeDeg, double PitchRangeDeg, double LookS, double& OutYawDeg,
	double& OutPitchDeg, double& OutForS)
{
	// To either side, never under a third of the range (a look of two degrees is no look); mostly level or a little down. Fixed, the
	// shape of the spread and no sizes (those are idle_look_yaw_deg, idle_look_pitch_deg and idle_look_s): the least share of the range
	// to a side; the pitch from all of it down to a third of it up; the look's time from 0.6 to 1.4 of its length.
	constexpr double LeastSide = 1.0 / 3.0;
	constexpr double MostDown = -1.0;
	constexpr double MostUp = 1.0 / 3.0;
	constexpr double Shortest = 0.6;
	constexpr double Longest = 1.4;
	const double Side = 2.0 * SideDraw - 1.0;
	OutYawDeg = FMath::Sign(Side == 0.0 ? 1.0 : Side) * YawRangeDeg * FMath::Lerp(LeastSide, 1.0, FMath::Abs(Side));
	OutPitchDeg = PitchRangeDeg * FMath::Lerp(MostDown, MostUp, PitchDraw);
	OutForS = LookS * FMath::Lerp(Shortest, Longest, TimeDraw);
}
