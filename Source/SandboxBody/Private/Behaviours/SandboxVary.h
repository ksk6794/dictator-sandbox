#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.vary): each answer of the body a little other than the last, by factors about 1 drawn with the run's seed: the
 * flinch's size, each arm's share of the flinch's and the balancing poses (eased in), and the delays and holds of the looks and the
 * face's hold. Without a seed every factor is 1 to the bit. Made only while life.vary is on; with it not made every factor is 1.
 */
class FSandboxVary final : public FSandboxBodyBehaviour
{
public:
	/** bAtStart: made as the body starts, so its first factors are drawn in the first tick; made later, the switch having come on,
	 * they wait for the next flinch, as a body whose first draw gave the switch's 1s. */
	FSandboxVary(USandboxBodyController& InBody, bool bAtStart) : FSandboxBodyBehaviour(InBody), bDrawn(!bAtStart) {}

	virtual const TCHAR* Name() const override { return TEXT("life.vary"); }
	virtual bool IsActive() const override { return true; }
	/** The first draw once the seed is known; the arms' factors eased toward what was drawn. */
	virtual void Tick(double DeltaTime) override;

	/** AQ-14: a factor drawn around 1 by its spread, from a draw between 0 and 1 (0.5: exactly 1). */
	static double Around(double Spread, double Draw) { return 1.0 + Spread * (2.0 * Draw - 1.0); }
	/** The share of the way to its goal an arm's factor comes in a tick, over life.vary_in_s (all at once with 0). */
	static double FollowShare(double InS, double DeltaTime) { return InS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / InS) : 1.0; }

	/** The next answer's factors (at a flinch). */
	void Draw();
	/** A new seed: the first factors drawn again in the next tick. */
	void Redraw() { bDrawn = false; }

	double Flinch() const { return FlinchNow; }
	double Arm(int32 Side) const { return ArmNow[Side]; }
	double Delay() const { return DelayNow; }
	double Hold() const { return HoldNow; }

private:
	double FlinchNow = 1.0;
	double ArmGoal[2] = { 1.0, 1.0 };
	double ArmNow[2] = { 1.0, 1.0 };
	double DelayNow = 1.0;
	double HoldNow = 1.0;
	bool bDrawn = false;
};

/**
 * Audit 10 (life.arm_swing): while a foot is in the air in a stagger, the arm on its side has less of the balance pose and the other
 * more, by factors about 1 eased in (left, right). Not while a user holds either arm over the pose, nor while a hand holds the body.
 */
class FSandboxArmSwing final : public FSandboxBodyBehaviour
{
public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.arm_swing"); }
	virtual bool IsActive() const override { return true; }
	virtual void Tick(double DeltaTime) override;

	/** AQ-14: an arm's swing factor's goal in a stagger's step: less on the side that steps, more on the other, by life.arm_swing (0: 1). */
	static double SwingGoal(double Swung, bool bSteppingSide) { return Swung > 0.0 ? (bSteppingSide ? 1.0 - Swung : 1.0 + Swung) : 1.0; }

	double Now(int32 Side) const { return SwingNow[Side]; }

private:
	double SwingNow[2] = { 1.0, 1.0 };
};
