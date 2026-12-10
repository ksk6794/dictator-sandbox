#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

/**
 * The balance strategies (balance.*: the ankle and the hip, the pelvis righted, the arms' balance poses): worked out every tick from
 * the capture point's error and handed to the pose as turns of the leg targets, following through a first-order lag and fading the
 * same way once the body is no longer upright; a held push is leant into. Made always: the pose and the views read its turns.
 */
class FSandboxStrategies final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("balance.strategies"); }
	virtual bool IsActive() const override { return bStrategyActive; }
	virtual void Tick(double DeltaTime) override {}

	FVector2D AnkleLeanDeg() const { return FVector2D(FMath::RadiansToDegrees(AnkleLeanRad.X), FMath::RadiansToDegrees(AnkleLeanRad.Y)); }
	FVector2D HipBendDeg() const { return FVector2D(FMath::RadiansToDegrees(HipBendRad.X), FMath::RadiansToDegrees(HipBendRad.Y)); }
	FVector2D AnkleIntegral() const { return AnkleIntegralCm; }

	/**
	 * AQ-14: the lean into a held push: the centre of mass F h / (m g) toward the force, so that the centre of pressure can stay in the
	 * middle of the feet (the sustained moment over the weight), less for a body led by a pull (balance.led_lean_share), at most
	 * lean_max_cm.
	 */
	static FVector2D LeanInto(const FVector2D& MomentNCm, double WeightN, bool bLedByPull, double LedShare, double MaxCm)
	{
		FVector2D Lean = -MomentNCm / WeightN;
		if (bLedByPull)
		{
			Lean *= LedShare;
		}
		if (Lean.Size() > MaxCm)
		{
			Lean = Lean.GetSafeNormal() * MaxCm;
		}
		return Lean;
	}

private:
	/**
	 * The balance strategies (ankle and hip), worked out every tick from the capture point's error and handed
	 * to the pose as turns (UpdatePoseTurns). The turns follow what is asked through a first-order lag
	 * (balance.response_s) and fade the same way once the body is no longer upright.
	 */
	void Update(double DeltaTime);
	/** Adds the strategies' turns to a set of pose turns, merged per bone. */
	void AddTurns(TArray<FSandboxPoseTurn>& Turns) const;
	/** Adds the arms' balance poses to a set of pose turns, merged per bone. */
	void AddArmTurns(TArray<FSandboxPoseTurn>& Turns) const;

	/** The strategies' current lean of the legs about the ankles (forward, sideways) and bend of the trunk at the hips, radians, after the lag. */
	FVector2D AnkleLeanRad = FVector2D::ZeroVector;
	FVector2D HipBendRad = FVector2D::ZeroVector;
	/** The righting of the pelvis (balance.upright_share): the turn the standing feet's hips give the pelvis, as a rotation vector in the world, radians, after the lag. */
	FVector UprightRad = FVector::ZeroVector;
	/** How much of UprightRad each leg gives (left, right), following whether its foot stands with the strategies' lag: no jump as a foot lands or lifts. */
	double UprightLeg[2] = { 0.0, 0.0 };
	/** The ankle strategy's slow part: the shift of the centre of pressure it has built up, cm (forward, sideways). */
	FVector2D AnkleIntegralCm = FVector2D::ZeroVector;
	/** The support's forward and sideways directions this tick (the character faces +y at Start). */
	FVector SupportForward = FVector(0.0, 1.0, 0.0);
	FVector SupportSide = FVector(1.0, 0.0, 0.0);
	/** Capture-point error the strategies worked on this tick, cm, world x and y. */
	FVector2D StrategyErrorCm = FVector2D::ZeroVector;
	/** Whether the strategies hold turns that the pose must carry. */
	bool bStrategyActive = false;
	/**
	 * How much of each balance pose of the arms the body carries (poses.balance_*): going over backward, forward, to
	 * its left and to its right, 0 to 1 each, after the lag (balance.arm_response_s). Worked out from the same capture-point error as the ankles.
	 */
	enum { ArmBack, ArmForward, ArmLeft, ArmRight, ArmWayCount };
	double ArmShare[ArmWayCount] = { 0.0, 0.0, 0.0, 0.0 };
};
