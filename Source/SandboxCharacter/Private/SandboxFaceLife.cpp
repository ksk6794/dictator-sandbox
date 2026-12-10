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

FSandboxLidFollow FSandboxFaceLife::LidFollow(const FSandboxFaceLifeTuning& Tuning, int32 Eye, double UpDeg, double Open)
{
	FSandboxLidFollow Follow;
	if (Tuning.LidFollow <= 0.0 || Tuning.LidFollowDeg <= 0.0 || UpDeg <= 0.0 || Eye < 0 || Eye > 1)
	{
		return Follow;
	}
	const double Share = Tuning.LidFollow * FMath::Clamp(Open, 0.0, 1.0) * UpDeg / Tuning.LidFollowDeg;
	Follow.Upper = FMath::Clamp(Share * Tuning.LidFollowUpper, 0.0, 1.0);
	Follow.Widen = FMath::Clamp(Share * Tuning.LidFollowWiden[Eye], 0.0, 1.0);
	Follow.Lower = FMath::Clamp(Share * Tuning.LidFollowLower[Eye], 0.0, 1.0);
	return Follow;
}

bool FSandboxFaceLife::PupilDownDeg(TConstArrayView<FVector> Eyeball, TConstArrayView<FVector> RoundPupil, double& OutDownDeg)
{
	// Fixed: a sphere has four unknowns and a ring needs points all round it; fewer is no eyeball.
	constexpr int32 LeastEyeball = 16;
	constexpr int32 LeastRing = 8;
	OutDownDeg = 0.0;
	if (Eyeball.Num() < LeastEyeball || RoundPupil.Num() < LeastRing)
	{
		return false;
	}
	// The sphere through the points by least squares: |p|^2 = 2 c.p + k, linear in the centre c and k.
	double M[4][4] = {};
	double V[4] = {};
	for (const FVector& P : Eyeball)
	{
		const double Row[4] = {2.0 * P.X, 2.0 * P.Y, 2.0 * P.Z, 1.0};
		const double Right = P.SizeSquared();
		for (int32 I = 0; I < 4; ++I)
		{
			V[I] += Row[I] * Right;
			for (int32 J = 0; J < 4; ++J)
			{
				M[I][J] += Row[I] * Row[J];
			}
		}
	}
	FMatrix Normal;
	for (int32 I = 0; I < 4; ++I)
	{
		for (int32 J = 0; J < 4; ++J)
		{
			Normal.M[I][J] = M[I][J];
		}
	}
	// Fixed: points on a line or a plane leave the sphere open; their determinant is nothing beside its own diagonal.
	constexpr double LeastDeterminantShare = 1.0e-9;
	if (FMath::Abs(Normal.Determinant()) <= LeastDeterminantShare * FMath::Abs(M[0][0] * M[1][1] * M[2][2] * M[3][3]))
	{
		return false;
	}
	const FMatrix Inverse = Normal.Inverse();
	FVector Centre = FVector::ZeroVector;
	for (int32 J = 0; J < 4; ++J)
	{
		Centre.X += Inverse.M[0][J] * V[J];
		Centre.Y += Inverse.M[1][J] * V[J];
		Centre.Z += Inverse.M[2][J] * V[J];
	}
	FVector Middle = FVector::ZeroVector;
	for (const FVector& P : RoundPupil)
	{
		Middle += P;
	}
	const FVector Way = (Middle / RoundPupil.Num() - Centre).GetSafeNormal();
	if (Way.IsNearlyZero() || Way.Z <= 0.0)
	{
		return false;
	}
	OutDownDeg = FMath::RadiansToDegrees(FMath::Atan2(Way.Y, FVector2D(Way.X, Way.Z).Size()));
	return true;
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
