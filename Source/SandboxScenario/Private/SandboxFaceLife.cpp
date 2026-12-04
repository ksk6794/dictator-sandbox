#include "SandboxFaceLife.h"

namespace
{
	double Ease(double Share)
	{
		const double X = FMath::Clamp(Share, 0.0, 1.0);
		return X * X * (3.0 - 2.0 * X);
	}
}

void FSandboxFaceLife::Reset(int32 InSeed, const FSandboxFaceLifeTuning& InTuning)
{
	Tuning = InTuning;
	Chance.Reset(InSeed);
	BlinkStarts.Reset();
	LastTimeS = 0.0;
	LastValue = 0.0;
	StartS = NextStart(0.0);
}

double FSandboxFaceLife::NextStart(double EndS)
{
	const double Share = Chance.Draw(FSandboxChance::EPurpose::Blink, 0.5);
	return EndS + FMath::Lerp(Tuning.BlinkMinS, FMath::Max(Tuning.BlinkMinS, Tuning.BlinkMaxS), Share);
}

double FSandboxFaceLife::BlinkAt(double TimeS)
{
	if (Tuning.Blink <= 0.0)
	{
		return 0.0;
	}
	if (TimeS <= LastTimeS)
	{
		return LastValue;
	}
	// A frame may be longer than a pause and a blink together: every blink that has ended by now is counted and passed.
	while (TimeS >= StartS + BlinkLength())
	{
		if (BlinkStarts.IsEmpty() || BlinkStarts.Last() != StartS)
		{
			BlinkStarts.Add(StartS);
		}
		StartS = NextStart(StartS + BlinkLength());
	}
	double Down = 0.0;
	if (TimeS >= StartS)
	{
		if (BlinkStarts.IsEmpty() || BlinkStarts.Last() != StartS)
		{
			BlinkStarts.Add(StartS);
		}
		const double Into = TimeS - StartS;
		if (Into < Tuning.BlinkCloseS)
		{
			Down = Ease(Into / Tuning.BlinkCloseS);
		}
		else if (Into < Tuning.BlinkCloseS + Tuning.BlinkHoldS)
		{
			Down = 1.0;
		}
		else
		{
			Down = 1.0 - Ease((Into - Tuning.BlinkCloseS - Tuning.BlinkHoldS) / FMath::Max(Tuning.BlinkOpenS, UE_SMALL_NUMBER));
		}
	}
	LastTimeS = TimeS;
	LastValue = Down * FMath::Min(Tuning.Blink, 1.0);
	return LastValue;
}
