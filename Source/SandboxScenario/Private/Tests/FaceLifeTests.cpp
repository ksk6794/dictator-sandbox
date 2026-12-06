#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxFaceLife.h"

namespace
{
	const EAutomationTestFlags FaceLifeTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FSandboxFaceLifeTuning BlinkTuning(double Share)
	{
		FSandboxFaceLifeTuning Tuning;
		Tuning.Blink = Share;
		Tuning.BlinkMinS = 2.0;
		Tuning.BlinkMaxS = 6.0;
		Tuning.BlinkCloseS = 0.1;
		Tuning.BlinkHoldS = 0.05;
		Tuning.BlinkOpenS = 0.2;
		return Tuning;
	}

	/** The blinks' starts over a minute at 90 frames a second. */
	TArray<double> Starts(int32 Seed, double Share, double* OutLargest = nullptr)
	{
		FSandboxFaceLife Life;
		Life.Reset(Seed, BlinkTuning(Share));
		double Largest = 0.0;
		for (int32 Frame = 0; Frame <= 90 * 60; ++Frame)
		{
			Largest = FMath::Max(Largest, Life.BlinkAt(Frame / 90.0));
		}
		if (OutLargest)
		{
			*OutLargest = Largest;
		}
		return Life.GetBlinkStarts();
	}
}

/**
 * Without a share the face never blinks. With seed 0 every pause is the middle of its range and a blink goes up, holds and comes
 * down in its three times. A seed gives pauses within the range, the same again for the same seed, others for another. A frame
 * longer than several blinks loses none of them.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceLifeBlinkTest, "DictatorSandbox.Scenario.Face.LifeBlinksBySeed", FaceLifeTestFlags)
bool FFaceLifeBlinkTest::RunTest(const FString& Parameters)
{
	double Largest = 0.0;
	TestEqual(TEXT("no share: no blink"), Starts(7, 0.0, &Largest).Num(), 0);
	TestEqual(TEXT("no share: the lids stay"), Largest, 0.0, 1.0e-9);

	// Seed 0: a pause of 4 s, a blink of 0.35 s: starts at 4, 8.35, 12.7, ...
	FSandboxFaceLife Fixed;
	Fixed.Reset(0, BlinkTuning(1.0));
	TestEqual(TEXT("before the first blink"), Fixed.BlinkAt(3.99), 0.0, 1.0e-9);
	TestEqual(TEXT("half way down: a half"), Fixed.BlinkAt(4.05), 0.5, 1.0e-6);
	TestEqual(TEXT("shut"), Fixed.BlinkAt(4.12), 1.0, 1.0e-9);
	TestEqual(TEXT("half way up: a half"), Fixed.BlinkAt(4.25), 0.5, 1.0e-6);
	TestEqual(TEXT("open again"), Fixed.BlinkAt(4.36), 0.0, 1.0e-9);
	TestEqual(TEXT("a time gone by gives what the last gave"), Fixed.BlinkAt(4.12), 0.0, 1.0e-9);
	TestEqual(TEXT("the second blink"), Fixed.BlinkAt(8.35 + 0.12), 1.0, 1.0e-9);
	TestEqual(TEXT("two blinks begun"), Fixed.GetBlinkStarts().Num(), 2);
	TestEqual(TEXT("the second's start"), Fixed.GetBlinkStarts()[1], 8.35, 1.0e-9);

	FSandboxFaceLife Half;
	Half.Reset(0, BlinkTuning(0.5));
	TestEqual(TEXT("a share of a half shuts the lids half"), Half.BlinkAt(4.12), 0.5, 1.0e-9);

	const TArray<double> First = Starts(7, 1.0, &Largest);
	const TArray<double> Again = Starts(7, 1.0);
	const TArray<double> Other = Starts(8, 1.0);
	TestTrue(TEXT("a minute has 9 to 26 blinks"), First.Num() >= 9 && First.Num() <= 26);
	TestEqual(TEXT("a blink shuts the lids"), Largest, 1.0, 1.0e-3);
	TestTrue(TEXT("the same seed, the same blinks"), First == Again);
	TestTrue(TEXT("another seed, other blinks"), First != Other);
	bool bWithin = true;
	bool bVaried = false;
	for (int32 Index = 1; Index < First.Num(); ++Index)
	{
		const double Pause = First[Index] - First[Index - 1] - 0.35;
		bWithin &= Pause >= 2.0 - 1.0e-9 && Pause <= 6.0 + 1.0e-9;
		bVaried |= FMath::Abs(Pause - 4.0) > 0.25;
	}
	TestTrue(TEXT("every pause within its range"), bWithin);
	TestTrue(TEXT("the pauses differ"), bVaried);

	// One frame of half a minute: the blinks that went by are counted, none is shown late.
	FSandboxFaceLife Jump;
	Jump.Reset(0, BlinkTuning(1.0));
	TestEqual(TEXT("after a long frame the lids are open"), Jump.BlinkAt(30.0), 0.0, 1.0e-9);
	TestEqual(TEXT("and six blinks went by"), Jump.GetBlinkStarts().Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFacePupilTest, "DictatorSandbox.Scenario.Face.PupilBelowTheJointsLook", FaceLifeTestFlags)

bool FSandboxFacePupilTest::RunTest(const FString& Parameters)
{
	// An eyeball of 1.2 cm whose centre is off its joint, the pupil 4 degrees under the joint's look (z) and 3 to a side.
	const FVector Centre(0.05, -0.03, 0.02);
	const double DownRad = FMath::DegreesToRadians(4.0);
	const double SideRad = FMath::DegreesToRadians(3.0);
	const FVector Axis = FVector(FMath::Sin(SideRad) * FMath::Cos(DownRad), FMath::Sin(DownRad), FMath::Cos(SideRad) * FMath::Cos(DownRad)).GetSafeNormal();
	const FVector Across = (Axis ^ FVector(0.0, 1.0, 0.0)).GetSafeNormal();
	const FVector Along = Axis ^ Across;
	TArray<FVector> Eyeball;
	TArray<FVector> RoundPupil;
	for (int32 Ring = 1; Ring < 12; ++Ring)
	{
		const double FromAxis = PI * Ring / 12.0;
		for (int32 Step = 0; Step < 16; ++Step)
		{
			const double Round = 2.0 * PI * Step / 16.0;
			const FVector Place = Centre + 1.2 * (Axis * FMath::Cos(FromAxis) + (Across * FMath::Cos(Round) + Along * FMath::Sin(Round)) * FMath::Sin(FromAxis));
			Eyeball.Add(Place);
			if (Ring == 2)
			{
				RoundPupil.Add(Place);
			}
		}
	}
	double DownDeg = 0.0;
	TestTrue(TEXT("an eyeball with a ring round its pupil is measured"), FSandboxFaceLife::PupilDownDeg(Eyeball, RoundPupil, DownDeg));
	TestTrue(TEXT("the pupil is found 4 degrees under the joint's look"), FMath::IsNearlyEqual(DownDeg, 4.0, 0.01));
	TestFalse(TEXT("too few points round the pupil are no measure"), FSandboxFaceLife::PupilDownDeg(Eyeball, TConstArrayView<FVector>(RoundPupil.GetData(), 4), DownDeg));
	TArray<FVector> Flat;
	for (int32 Step = 0; Step < 32; ++Step)
	{
		Flat.Add(FVector(Step, 2.0 * Step, 0.0));
	}
	TestFalse(TEXT("points on a line lie on no sphere"), FSandboxFaceLife::PupilDownDeg(Flat, RoundPupil, DownDeg));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFaceLifeLidFollowTest, "DictatorSandbox.Scenario.Face.LifeLidFollow", FaceLifeTestFlags)

bool FSandboxFaceLifeLidFollowTest::RunTest(const FString& Parameters)
{
	FSandboxFaceLifeTuning Tuning;
	Tuning.LidFollow = 1.0;
	Tuning.LidFollowDeg = 5.0;
	Tuning.LidFollowUpper = 0.8;
	Tuning.LidFollowWiden[0] = 1.0;
	Tuning.LidFollowWiden[1] = 0.5;
	Tuning.LidFollowLower[0] = 0.5;
	Tuning.LidFollowLower[1] = 0.4;
	const FSandboxLidFollow Rest = FSandboxFaceLife::LidFollow(Tuning, 0, 0.0, 1.0);
	TestTrue(TEXT("an eye at its rest moves no lid"), Rest.Upper == 0.0 && Rest.Widen == 0.0 && Rest.Lower == 0.0);
	const FSandboxLidFollow Under = FSandboxFaceLife::LidFollow(Tuning, 1, -8.0, 1.0);
	TestTrue(TEXT("an eye turned down moves no lid"), Under.Upper == 0.0 && Under.Widen == 0.0 && Under.Lower == 0.0);
	const FSandboxLidFollow Left = FSandboxFaceLife::LidFollow(Tuning, 0, 5.0, 1.0);
	const FSandboxLidFollow Right = FSandboxFaceLife::LidFollow(Tuning, 1, 5.0, 1.0);
	TestTrue(TEXT("at the tuning's turn the left eye's lids have its values"), FMath::IsNearlyEqual(Left.Upper, 0.8) && FMath::IsNearlyEqual(Left.Widen, 1.0) && FMath::IsNearlyEqual(Left.Lower, 0.5));
	TestTrue(TEXT("and the right eye's its own"), FMath::IsNearlyEqual(Right.Upper, 0.8) && FMath::IsNearlyEqual(Right.Widen, 0.5) && FMath::IsNearlyEqual(Right.Lower, 0.4));
	const FSandboxLidFollow Half = FSandboxFaceLife::LidFollow(Tuning, 1, 2.5, 1.0);
	TestTrue(TEXT("half the turn is half of them"), FMath::IsNearlyEqual(Half.Upper, 0.4) && FMath::IsNearlyEqual(Half.Widen, 0.25) && FMath::IsNearlyEqual(Half.Lower, 0.2));
	const FSandboxLidFollow Far = FSandboxFaceLife::LidFollow(Tuning, 1, 15.0, 1.0);
	TestTrue(TEXT("past the turn there is more, each within the control's range"), Far.Upper == 1.0 && Far.Widen == 1.0 && Far.Lower == 1.0);
	const FSandboxLidFollow Shut = FSandboxFaceLife::LidFollow(Tuning, 0, 5.0, 0.0);
	TestTrue(TEXT("a lid a blink has shut is not held up"), Shut.Upper == 0.0 && Shut.Widen == 0.0 && Shut.Lower == 0.0);
	const FSandboxLidFollow Closing = FSandboxFaceLife::LidFollow(Tuning, 0, 5.0, 0.25);
	TestTrue(TEXT("and one a quarter open follows by a quarter"), FMath::IsNearlyEqual(Closing.Widen, 0.25));
	Tuning.LidFollow = 0.0;
	const FSandboxLidFollow Off = FSandboxFaceLife::LidFollow(Tuning, 0, 5.0, 1.0);
	TestTrue(TEXT("at 0 nothing follows"), Off.Upper == 0.0 && Off.Widen == 0.0 && Off.Lower == 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFaceLifeLooksTest, "DictatorSandbox.Scenario.Face.LifeLooks", FaceLifeTestFlags)

bool FSandboxFaceLifeLooksTest::RunTest(const FString& Parameters)
{
	FSandboxFaceLifeTuning Tuning = BlinkTuning(0.0);
	Tuning.Gaze = 1.0;
	Tuning.GazeSpeedDps = 400.0;
	Tuning.GazeMaxYawDeg = 30.0;
	Tuning.GazeMaxPitchDeg = 20.0;
	Tuning.DartMinS = 0.8;
	Tuning.DartMaxS = 3.0;
	Tuning.DartDeg = 2.0;
	FSandboxEyeLook Base;
	Base.PitchDeg = 4.0;
	FSandboxEyeLook Thing;
	Thing.YawDeg = 20.0;
	Thing.PitchDeg = -8.0;
	Thing.VergeDeg = 2.0;

	FSandboxFaceLife Life;
	Life.Reset(5, Tuning);
	TestTrue(TEXT("the eyes do something"), Life.HasEyes());
	FSandboxEyeLook Look = Life.LookAt(0.0, Base, true, Thing);
	TestEqual(TEXT("the first time asked the eyes are where the pose has them"), Look.PitchDeg, 4.0, 1.0e-9);
	TestEqual(TEXT("and not turned"), Look.YawDeg, 0.0, 1.0e-9);
	Look = Life.LookAt(1.0 / 90.0, Base, true, Thing);
	const double Gone = FVector(Look.YawDeg, Look.PitchDeg - 4.0, Look.VergeDeg).Size();
	TestEqual(TEXT("a frame later they have gone a frame of their speed"), Gone, 400.0 / 90.0, 1.0e-6);
	TestTrue(TEXT("toward the thing"), Look.YawDeg > 0.0 && Look.PitchDeg < 4.0 && Look.VergeDeg > 0.0);
	TestEqual(TEXT("a time before the last gives what that one gave"), Life.LookAt(0.0, Base, true, Thing).YawDeg, Look.YawDeg, 1.0e-12);
	Look = Life.LookAt(0.2, Base, true, Thing);
	TestEqual(TEXT("then they are on it"), Look.YawDeg, 20.0, 1.0e-9);
	TestEqual(TEXT("down to it"), Look.PitchDeg, -8.0, 1.0e-9);
	TestEqual(TEXT("and turned in for it"), Look.VergeDeg, 2.0, 1.0e-9);
	Thing.YawDeg = -70.0;
	Thing.PitchDeg = 50.0;
	Look = Life.LookAt(1.0, Base, true, Thing);
	TestEqual(TEXT("a thing far to the side is looked at from the bound"), Look.YawDeg, -30.0, 1.0e-9);
	TestEqual(TEXT("and one far up"), Look.PitchDeg, 20.0, 1.0e-9);
	Look = Life.LookAt(2.0, Base, false, Thing);
	TestEqual(TEXT("with nothing to look at they are back where the pose has them"), Look.YawDeg, 0.0, 1.0e-9);
	TestEqual(TEXT("up as the pose"), Look.PitchDeg, 4.0, 1.0e-9);
	TestEqual(TEXT("and parallel"), Look.VergeDeg, 0.0, 1.0e-9);
	TestEqual(TEXT("no small move without their share"), Life.GetDarts(), 0);

	Tuning.Gaze = 0.5;
	Thing.YawDeg = 20.0;
	Thing.PitchDeg = 4.0;
	FSandboxFaceLife Half;
	Half.Reset(5, Tuning);
	Half.LookAt(0.0, Base, true, Thing);
	TestEqual(TEXT("half a share goes half the way"), Half.LookAt(1.0, Base, true, Thing).YawDeg, 10.0, 1.0e-9);

	// The small moves: by the seed, within their size, at their pauses; none with seed 0.
	Tuning.Gaze = 0.0;
	Tuning.Darts = 1.0;
	const auto Wander = [&Tuning, &Base](int32 Seed, double& OutFurthestYaw, double& OutFurthestPitch, TArray<double>& OutYaws)
	{
		FSandboxFaceLife Eyes;
		Eyes.Reset(Seed, Tuning);
		OutFurthestYaw = 0.0;
		OutFurthestPitch = 0.0;
		for (int32 Frame = 0; Frame <= 90 * 60; ++Frame)
		{
			const FSandboxEyeLook At = Eyes.LookAt(Frame / 90.0, Base, false, FSandboxEyeLook());
			OutFurthestYaw = FMath::Max(OutFurthestYaw, FMath::Abs(At.YawDeg));
			OutFurthestPitch = FMath::Max(OutFurthestPitch, FMath::Abs(At.PitchDeg - 4.0));
			if (Frame % 90 == 0)
			{
				OutYaws.Add(At.YawDeg);
			}
		}
		return Eyes.GetDarts();
	};
	double Yaw = 0.0;
	double Pitch = 0.0;
	TArray<double> Still;
	TestEqual(TEXT("seed 0 makes no small move"), Wander(0, Yaw, Pitch, Still), 0);
	TestEqual(TEXT("and the eyes stay"), Yaw + Pitch, 0.0, 1.0e-12);
	TArray<double> First;
	const int32 Moves = Wander(7, Yaw, Pitch, First);
	TestTrue(TEXT("a seed makes 20 to 75 small moves a minute"), Moves >= 20 && Moves <= 75);
	TestTrue(TEXT("no further to a side than their size"), Yaw > 0.5 && Yaw <= 2.0 + 1.0e-9);
	TestTrue(TEXT("and half of it up or down"), Pitch > 0.2 && Pitch <= 1.0 + 1.0e-9);
	TArray<double> Again;
	double YawAgain = 0.0;
	TestEqual(TEXT("the same seed moves the same"), Wander(7, YawAgain, Pitch, Again), Moves);
	TestTrue(TEXT("to the same places"), First == Again);
	TArray<double> Other;
	Wander(8, YawAgain, Pitch, Other);
	TestTrue(TEXT("another seed to others"), First != Other);
	FSandboxFaceLife Blinks;
	Tuning.Blink = 1.0;
	Blinks.Reset(7, Tuning);
	for (int32 Frame = 0; Frame <= 90 * 60; ++Frame)
	{
		Blinks.LookAt(Frame / 90.0, Base, false, FSandboxEyeLook());
		Blinks.BlinkAt(Frame / 90.0);
	}
	TestTrue(TEXT("the small moves draw nothing of the blinks': the same starts with them as without"), Blinks.GetBlinkStarts() == Starts(7, 1.0));
	return true;
}

#endif
