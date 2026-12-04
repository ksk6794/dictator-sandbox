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

#endif
