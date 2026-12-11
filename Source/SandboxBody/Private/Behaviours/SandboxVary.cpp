#include "SandboxVary.h"

#include "SandboxBodyController.h"
#include "SandboxTiming.h"

void FSandboxVary::Draw()
{
	// 1 plus or minus the spread; the fixed answer of a run without a seed is the middle, so every factor is 1 to the bit.
	const FSandboxLifeTuning& Life = Body.Tuning.Life;
	const bool bOn = Life.Vary > 0.5;
	FSandboxChance& Chance = Body.Chance;
	const auto Around = [&Chance, bOn](double Spread)
	{
		return bOn ? FSandboxVary::Around(Spread, Chance.Draw(FSandboxChance::EPurpose::Vary, 0.5)) : 1.0;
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
	const double Follow = FollowShare(InS, DeltaTime);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (ArmNow[Side] != ArmGoal[Side])
		{
			ArmNow[Side] += (ArmGoal[Side] - ArmNow[Side]) * Follow;
		}
	}
}
