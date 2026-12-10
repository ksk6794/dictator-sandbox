#include "SandboxVary.h"

#include "SandboxBodyController.h"
#include "SandboxFall.h"
#include "SandboxTiming.h"

void FSandboxVary::Draw()
{
	// 1 plus or minus the spread; the fixed answer of a run without a seed is the middle, so every factor is 1 to the bit.
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const bool bOn = Life.Vary > 0.5;
	FSandboxChance& Chance = Body.Chance;
	const auto Around = [&Chance, bOn](double Spread)
	{
		return bOn ? 1.0 + Spread * (2.0 * Chance.Draw(FSandboxChance::EPurpose::Vary, 0.5) - 1.0) : 1.0;
	};
	FlinchNow = Around(Life.VaryFlinch);
	ArmGoal[0] = Around(Life.VaryArms);
	ArmGoal[1] = Around(Life.VaryArms);
	DelayNow = Around(Life.VaryTimes);
	HoldNow = Around(Life.VaryTimes);
	FSandboxBehaviourView& View = Body.BehaviourView;
	if (bOn && Chance.GetSeed() != 0)
	{
		++View.Variations;
	}
	View.VaryFlinch = FlinchNow;
	View.VaryArmLeft = ArmGoal[0];
	View.VaryArmRight = ArmGoal[1];
	View.VaryDelay = DelayNow;
	View.VaryHold = HoldNow;
}

void FSandboxVary::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateVariation);
	if (!bDrawn)
	{
		bDrawn = true;
		Draw();
	}
	// The arms' factors come in over a moment: drawn at a hit, a new one at once would be a jump of an arm already raised.
	const double InS = Body.Tuning.Life.VaryInS;
	const double Follow = InS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / InS) : 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ArmNow[Side] != ArmGoal[Side])
		{
			ArmNow[Side] += (ArmGoal[Side] - ArmNow[Side]) * Follow;
		}
	}
}

void FSandboxArmSwing::Tick(double DeltaTime)
{
	SANDBOX_SCOPE(UpdateArmSwing);
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	static const ESandboxLimb SwingArms[2] = { ESandboxLimb::LeftArm, ESandboxLimb::RightArm };
	const bool bArmsFree = Body.LimbClaims.Holder(SwingArms[0]) == ESandboxLimbUser::None && Body.LimbClaims.Holder(SwingArms[1]) == ESandboxLimbUser::None &&
		Body.Sense.Holds.IsEmpty() && !Body.FallRunner->State().bActive;
	const double Swung = Life.ArmSwing > 0.0 && Body.Swing.bActive && Body.States.Now == ESandboxBodyState::Stagger && bArmsFree ? Life.ArmSwing : 0.0;
	const double SwingFollow = Life.ArmSwingInS > 0.0 ? 1.0 - FMath::Exp(-DeltaTime / Life.ArmSwingInS) : 1.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Goal = Swung > 0.0 ? (Side == Body.Swing.Side ? 1.0 - Swung : 1.0 + Swung) : 1.0;
		if (SwingNow[Side] != Goal)
		{
			SwingNow[Side] += (Goal - SwingNow[Side]) * SwingFollow;
			if (FMath::Abs(Goal - SwingNow[Side]) < 1.0e-4)
			{
				SwingNow[Side] = Goal;
			}
		}
	}
	FSandboxBehaviourView& View = Body.BehaviourView;
	const double Apart = FMath::Abs(SwingNow[0] - SwingNow[1]);
	View.ArmSwingMax = FMath::Max(View.ArmSwingMax, Apart);
	// Fixed (measuring only): from this difference of the factors the arms count as swung apart.
	constexpr double ApartFrom = 0.1;
	View.ArmSwingS += Apart >= ApartFrom ? DeltaTime : 0.0;
}
