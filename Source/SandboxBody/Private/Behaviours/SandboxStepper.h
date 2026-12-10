#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

/**
 * A step asked for (RequestStep) waits while the weight goes over onto the other foot: the legs move the
 * pelvis toward the stance foot (ShiftCm), and the foot lifts once the step, started then, would catch the
 * capture point, or after balance.step_shift_max_s.
 */
struct FSandboxPendingStep
{
	bool bActive = false;
	FSandboxStepRecord Plan;
	TArray<FVector2D> TargetSole;
	double ElapsedS = 0.0;
	/** For how long the step's foot has carried nothing while the other stands (life.follow_lifted_s). s. */
	double LiftedS = 0.0;
	/** This step begins because its foot had left the floor (life.follow_lifted_s): its swing takes life.follow_lifted_lift_cm. */
	bool bLiftedFollow = false;
};

/**
 * The steps (balance.step_*, L2, R4): a step asked for, planned and set going, the weight shifted onto the other foot first, the
 * swing followed to its landing and logged, and the place a blow into the upper trunk chooses. The swing itself and the log stay
 * the controller's (the balance, the placements and the assist read them); its regrouping, follow and strategies are their own.
 * Made always: the balance and the other behaviours read whether a step waits.
 */
class FSandboxStepper final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("balance.step"); }
	virtual bool IsActive() const override { return Pending.bActive || Body.IsStepping(); }
	virtual void Tick(double DeltaTime) override {}

	/** The step that waits for its weight shift. */
	const FSandboxPendingStep& PendingStep() const { return Pending; }
	/** The step just asked of RequestStep is a regrouping one (bFollow: the other foot's follow), and where its whole sole will stand. */
	void MarkPendingRegroup(bool bFollow) { Pending.Plan.bRegroup = true; Pending.Plan.bFollow = bFollow; }
	void SetPendingSole(const TArray<FVector2D>& Sole) { Pending.TargetSole = Sole; }
	/** How far the pelvis's goal is moved for a weight shift now (world x, y, cm). */
	FVector2D Shift() const { return ShiftCm; }
	/** A quick follow takes the foot at once: the shift is held no longer. */
	void LetShiftGo() { bShiftHeld = false; }
	/** When the last step for balance began (s). */
	double LastBalanceStep() const { return LastBalanceStepS; }

	// The step's plan and its start, which the regrouping and the follow ask as well.
	/**
	 * Where a step of this foot should go now: the capture point as it will be when the foot lands, TimeS from now
	 * (it runs away from the other foot's sole), a margin beyond it, kept on this foot's own side of the other foot
	 * and within reach. The bone's point, at the height a flat foot has on the floor. False if a foot has no sole.
	 * For a foot in the air (a step aimed anew), LiftSole and LiftFrom give its sole and bone as they were when it
	 * lifted, which the reach is counted from. KeepCross (-1, 0, 1) keeps a decision to cross made earlier; any
	 * other value lets the plan decide. The foot is put where the capture point is left at least
	 * balance.step_margin_goal_cm inside the new support, near the aimed point (FSandboxStepRecord::AimOffsetCm);
	 * KeepAim keeps an offset chosen earlier. LeastMove (L2, a chosen step): the foot goes along that vector, by its
	 * length or by what the capture point asks along it if that is more, instead of to the capture point's line.
	 */
	bool PlanStep(int32 Side, double TimeS, FSandboxStepRecord& OutPlan, TArray<FVector2D>& OutTargetSole,
		const TArray<FVector2D>* LiftSole = nullptr, const FVector* LiftFrom = nullptr, int32 KeepCross = 2,
		const FVector2D* KeepAim = nullptr, const FVector2D* LeastMove = nullptr) const;
	/** Sets a planned step going: the log entry, the swing, the legs' placements, the swing leg's muscles. */
	void StartSwing(const FSandboxStepRecord& Plan, const TArray<FVector2D>& TargetSole, double DurationS, bool bReaim);
	/** Where a blow asks for a chosen step: 1 the trunk above balance.chosen_step_above of the line from the pelvis to the neck, 2 the head from the front, 0 elsewhere. */
	int32 ChosenPlace(FName Bone, const FVector& PointCm, const FVector& HitNs) const;
	/** AQ-14, ChosenPlace's arithmetic: a blow at the head from the front (its way back along the trunk's forward by more than half). */
	static bool IsHeadFromFront(const FVector& HitNs, const FVector& TrunkAhead)
	{
		return !TrunkAhead.IsZero() && FVector::DotProduct(HitNs.GetSafeNormal(), TrunkAhead) < -0.5;
	}
	/** A point at least Above of the way up the line from the pelvis to the neck (the chest and the upper back); false without a line. */
	/** AQ-14: whether a step is needed, from the capture point's margin, as the upright body judges it each tick. */
	struct FStepNeed
	{
		/** In: the capture point's margin to the support (below 0 outside), the centre of mass's height over the support, gravity. */
		double MarginCm = 0.0;
		double HeightCm = 0.0;
		double GravityCmS2 = 980.0;
		/** A step under way and the rest of its swing; else balance.step_time_s. */
		bool bSwinging = false;
		double SwingLeftS = 0.0;
		double StepTimeS = 0.0;
		/** balance.recoverable_cm, step_reach_cm, decision_s; a foot free to step (none placed from outside); the tick. */
		double RecoverableCm = 0.0;
		double StepReachCm = 0.0;
		double DecisionS = 0.0;
		bool bCanStep = true;
		double DeltaTime = 0.0;
		/** In and out: how long a step has been needed, how long balance has been beyond a step's reach. */
		double StepNeededS = 0.0;
		double LostS = 0.0;
		/** Out: the margin beyond the support by the time a step started now lands; whether a step is needed. */
		double AtLandingCm = 0.0;
		bool bStepNeeded = false;
	};
	/**
	 * The capture point's run away from the support until a step lands (linear inverted pendulum, e^(omega t)); a step needed once
	 * the margin has been past recoverable_cm for decision_s, or at once beyond a step's reach while a foot is free.
	 */
	static void JudgeStepNeed(FStepNeed& Need);
	static bool IsUpperTrunk(const FVector& PointCm, const FVector& PelvisCm, const FVector& NeckCm, double Above)
	{
		const FVector Line = NeckCm - PelvisCm;
		if (Line.SizeSquared() < 1.0)
		{
			return false;
		}
		return FVector::DotProduct(PointCm - PelvisCm, Line) / Line.SizeSquared() >= Above;
	}
	/** Forward of a foot standing on the floor (its turn about the vertical since Start), seen from above: a crossing step passes it ahead or behind along this. */
	FVector2D CrossForward(int32 StanceSide) const;
	/**
	 * The capture point (moved by a held push) as it will be when a step of the other foot lands, if it starts
	 * now: it runs away from the nearest point of StanceSide's sole by e^(omega TimeS).
	 */
	FVector2D CaptureAtLanding(int32 StanceSide, double TimeS) const;
	/** How far inside the support a step of Side to TargetSole would give that capture point lies, cm (negative: outside). */
	double LandingMarginCm(int32 Side, const TArray<FVector2D>& TargetSole, double TimeS, FVector2D& OutLanding) const;
	/** The support a step under way will give: the hull of the stance sole and of the swinging sole put at its target. Empty without a step. */
	void PlannedSupport(TArray<FVector2D>& OutPolygon) const;

private:
	/** Starts, carries on and ends recovery steps while the body staggers (M3 part 4). */
	void Update(double DeltaTime);
	/** Moves the shift toward its goal, with balance.step_shift_s's lag. */
	void TickShift(double DeltaTime);

	FSandboxPendingStep Pending;
	/** L2: the least move of a chosen step that waits for its weight shift (PlanStep's LeastMove). cm. */
	FVector2D PendingLeastMove = FVector2D::ZeroVector;
	/** How far the pelvis's goal in the legs' upright frames is moved for a weight shift (world x, y, cm), and toward what. */
	FVector2D ShiftCm = FVector2D::ZeroVector;
	FVector2D ShiftGoalCm = FVector2D::ZeroVector;
	/** The swing of a step that began with a weight shift: the shift is held until the foot is down. */
	bool bShiftHeld = false;
	/** The shift as it was when the foot lifted. */
	FVector2D ShiftAtLiftCm = FVector2D::ZeroVector;
	double LastBalanceStepS = -1.0e9;
};
