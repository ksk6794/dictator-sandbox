#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"
#include "SandboxBodyController.h"

/**
 * The regrouping (balance.regroup_*), the other foot's follow (life.follow_*, L2) and the lead by a pull (balance.led_*, R4, C29):
 * after recovery steps a foot steps back to its place beside the other once the body has stood still; a step's other foot follows;
 * a pull that leads the upright body asks for chosen steps its way. The steps themselves are the stepper's; what limits them (the
 * steps a loss of balance still allows, the follows of a stagger, the hold of the world) stays the controller's. Made always.
 */
class FSandboxRegroup final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("balance.regroup"); }
	virtual bool IsActive() const override { return bLedByPull || RegroupQuietS > 0.0; }
	virtual void Tick(double DeltaTime) override {}

	/** A pull leads the upright body now (balance.led_*). */
	bool IsLedByPull() const { return bLedByPull; }
	/** The addition to a regrouping step's weight shift for this tick (advances RegroupIntegralCm). */
	FVector2D Lead(double DeltaTime);

private:
	void TickFollow(double DeltaTime);
	/** Asks for a regrouping step of Side to Target (StanceError's places), as UpdateRegroup and UpdateFollow do. False if it could not be asked for. */
	bool RequestRegroupStep(int32 Side, const FVector& Target, bool bFollow);
	/**
	 * Regrouping: after recovery steps the feet stand wherever those put them (a lunge, crossed legs). Once the body
	 * has stood still for balance.regroup_wait_s, a foot steps back to its place beside the other, as a person does:
	 * the one whose move leaves the stance nearer under the body. The weight goes onto the other foot first
	 * (UpdateShift, RegroupLead), the body rises on that leg as the foot to lift unloads (UpdateLowering), and the
	 * foot lifts when the step will hold (FSandboxStepper::Update). RegroupLeft is how many such steps the last loss of balance
	 * still allows.
	 */
	void Update(double DeltaTime);
	void TickLed();

	double RegroupQuietS = 0.0;
	/**
	 * R4, the legs (balance.led_*; C29): a body led by a pull. Since when the holds have pulled the upright body level with
	 * balance.led_from_n or more (-1: they do not), whether it is led now (after balance.led_wait_s), and how many steps it asked
	 * for (a request a staggering body cannot take is asked again in the next tick, and counted again). UpdateLed asks; UpdateState and FSandboxStepper::Update make the steps as chosen ones.
	 */
	double LedSinceS = -1.0;
	bool bLedByPull = false;
	int32 LedAsks = 0;
};
