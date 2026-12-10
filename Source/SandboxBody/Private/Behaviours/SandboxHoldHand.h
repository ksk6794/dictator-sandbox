#pragma once

#include "CoreMinimal.h"
#include "SandboxBodyBehaviour.h"

/**
 * Audit 10 (life.hold_hand): the palm of a free hand laid on the place a hand holds or something presses. Made always: the other holds
 * read which hand it has, and its switch decides inside, as before.
 */
class FSandboxHoldHand final : public FSandboxBodyBehaviour
{
	friend class USandboxBodyController;

public:
	using FSandboxBodyBehaviour::FSandboxBodyBehaviour;

	virtual const TCHAR* Name() const override { return TEXT("life.hold_hand"); }
	virtual bool IsActive() const override;
	virtual void Tick(double DeltaTime) override;

	/** AQ-14: the free hand whose shoulder is nearer the held place (squared distances; the left on a tie), or -1 when neither is free. */
	static int32 ChooseHand(const bool bFree[2], const double FarSq[2])
	{
		int32 Chosen = -1;
		double Nearest = TNumericLimits<double>::Max();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (bFree[Side] && FarSq[Side] < Nearest)
			{
				Nearest = FarSq[Side];
				Chosen = Side;
			}
		}
		return Chosen;
	}

	/** The hand that is there (-1 none). */
	int32 Hand() const { return HandSide; }

private:
	/**
	 * Since when the body has been held or pressed without a break (-1: it is not), whether this hold has had its hand, the hand that
	 * is there (-1 none) and until when.
	 */
	double SinceS = -1.0;
	bool bDone = false;
	int32 HandSide = -1;
	double UntilS = -1.0;
	/** The pressed place as last felt (a frame without a contact report has none of its own): its body and its point in that body. */
	FName PressBone;
	FVector PressLocal = FVector::ZeroVector;
	/** When the trunk was last held or pressed: the same hold goes on until it has been gone a moment. */
	double FeltS = -1.0e9;
};
