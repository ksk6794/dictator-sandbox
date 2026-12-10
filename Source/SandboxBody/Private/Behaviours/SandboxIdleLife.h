#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.idle_look, life.idle_shift, and life.hurt_leg's shift): a body that has stood calm for a while looks about now and
 * then and shifts its weight from one foot to the other; a leg a hit hurt is spared, the weight toward the other foot. Made while any
 * of the three switches is on; with none on and nothing of it left it does nothing.
 */
class FSandboxIdleLife final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.idle"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;

	/** A look about under way (the gaze steps toward LookPointCm). */
	bool IsLookingAbout() const { return LookUntilS >= 0.0; }
	/** Where the look about goes: from the eyes, about the support's frame, 3 m away. */
	FVector LookPointCm() const;
	/** The shift of the weight now, over the floor in the world (zero when none). */
	const FVector2D& ShiftWorldCm() const { return ShiftWorld; }
	/** AQ-14: a look about ends: the switch off, no longer calm, a gaze steered by what it sees, a blow's look due, or its time up. */
	static bool LookEnds(bool bOn, bool bCalm, bool bGazeSteered, bool bBlowLookDue, bool bTimeUp) { return !bOn || !bCalm || bGazeSteered || bBlowLookDue || bTimeUp; }
	/**
	 * A look about from its three draws (each 0 to 1, in the order drawn): to either side, never under a third of idle_look_yaw_deg; from
	 * all of idle_look_pitch_deg down to a third of it up; for 0.6 to 1.4 of idle_look_s.
	 */
	static void LookFromDraws(double SideDraw, double PitchDraw, double TimeDraw, double YawRangeDeg, double PitchRangeDeg, double LookS, double& OutYawDeg,
		double& OutPitchDeg, double& OutForS);

private:
	/** Standing, its pose its own, nothing pushing or holding it and no hit for life.idle_after_s. */
	bool IsCalm() const;
	/** Audit 10 (life.hurt_leg): a leg that a hit hurt, for that long. */
	static bool IsLegHurt(const USandboxBodyController& Body);

	/** How long the body has been calm. */
	double CalmS = 0.0;
	/** The look about: when the next is due, until when this one lasts (-1 none), and where it goes in the support's frame. */
	double LookDueS = -1.0;
	double LookUntilS = -1.0;
	double LookYawDeg = 0.0;
	double LookPitchDeg = 0.0;
	/** The shift of the weight: when the next is due, its goal and what is laid on now toward the support's side, the eased middle
	 * value, and the same in the world. */
	double ShiftDueS = -1.0;
	double ShiftGoalCm = 0.0;
	double ShiftMidCm = 0.0;
	double ShiftNowCm = 0.0;
	double ShiftSide = 1.0;
	FVector2D ShiftWorld = FVector2D::ZeroVector;
	/** The draws made. */
	int32 LookDraws = 0;
	int32 ShiftDraws = 0;
};
