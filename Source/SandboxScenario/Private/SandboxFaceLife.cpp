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
	bLooked = false;
	Look = FSandboxEyeLook();
	LookTimeS = 0.0;
	DartYawDeg = 0.0;
	DartPitchDeg = 0.0;
	NextDartS = 0.0;
	DartCount = 0;
}

double FSandboxFaceLife::DartPause()
{
	// Fixed: a pause of nothing would never end the frame that asks for the eyes; the tuning's check holds the files to it too.
	constexpr double LeastPauseS = 0.05;
	const double Share = Chance.Draw(FSandboxChance::EPurpose::Dart, 0.5);
	return FMath::Max(LeastPauseS, FMath::Lerp(Tuning.DartMinS, FMath::Max(Tuning.DartMinS, Tuning.DartMaxS), Share));
}

FSandboxEyeLook FSandboxFaceLife::LookAt(double TimeS, const FSandboxEyeLook& Base, bool bTarget, const FSandboxEyeLook& Target)
{
	// Seed 0 draws nothing: the eyes make no small move.
	const bool bDarts = Tuning.Darts > 0.0 && Chance.GetSeed() != 0;
	if (!bLooked)
	{
		bLooked = true;
		Look = Base;
		LookTimeS = TimeS;
		NextDartS = bDarts ? TimeS + DartPause() : 0.0;
		return Look;
	}
	if (TimeS <= LookTimeS)
	{
		return Look;
	}
	const double DeltaS = TimeS - LookTimeS;
	LookTimeS = TimeS;
	// A frame may be longer than several pauses: every small move due by now is drawn, and the last one is in force.
	while (bDarts && TimeS >= NextDartS)
	{
		const double Share = FMath::Min(Tuning.Darts, 1.0);
		DartYawDeg = (2.0 * Chance.Draw(FSandboxChance::EPurpose::Dart, 0.5) - 1.0) * Tuning.DartDeg * Share;
		// Half as far up or down as to a side: the eyes of a person at rest wander mostly along the horizon.
		DartPitchDeg = (2.0 * Chance.Draw(FSandboxChance::EPurpose::Dart, 0.5) - 1.0) * Tuning.DartDeg * 0.5 * Share;
		++DartCount;
		NextDartS += DartPause();
	}
	FSandboxEyeLook Goal = Base;
	if (bTarget && Tuning.Gaze > 0.0)
	{
		const double Share = FMath::Min(Tuning.Gaze, 1.0);
		Goal.YawDeg = FMath::Lerp(Base.YawDeg, FMath::Clamp(Target.YawDeg, -Tuning.GazeMaxYawDeg, Tuning.GazeMaxYawDeg), Share);
		Goal.PitchDeg = FMath::Lerp(Base.PitchDeg, FMath::Clamp(Target.PitchDeg, -Tuning.GazeMaxPitchDeg, Tuning.GazeMaxPitchDeg), Share);
		Goal.VergeDeg = FMath::Lerp(Base.VergeDeg, Target.VergeDeg, Share);
	}
	Goal.YawDeg += DartYawDeg;
	Goal.PitchDeg += DartPitchDeg;
	const FVector Way(Goal.YawDeg - Look.YawDeg, Goal.PitchDeg - Look.PitchDeg, Goal.VergeDeg - Look.VergeDeg);
	const double StepDeg = Tuning.GazeSpeedDps * DeltaS;
	const double Share = Tuning.GazeSpeedDps <= 0.0 || Way.Size() <= StepDeg ? 1.0 : StepDeg / Way.Size();
	Look.YawDeg += Way.X * Share;
	Look.PitchDeg += Way.Y * Share;
	Look.VergeDeg += Way.Z * Share;
	return Look;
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
