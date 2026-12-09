#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxRing.h"

namespace
{
	const EAutomationTestFlags RingTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxRingAsArrayTest, "DictatorSandbox.Core.Ring.HoldsWhatAnArrayThatDropsItsFirstHolds", RingTestFlags)
bool FSandboxRingAsArrayTest::RunTest(const FString& Parameters)
{
	// AQ-7: the ring stands in for an array that adds and then drops its first item past a length; both hold the same, in the same order.
	TSandboxRing<double> Ring;
	Ring.SetCapacity(5);
	TArray<double> Array;
	bool bSame = true;
	for (int32 Index = 0; Index < 23; ++Index)
	{
		const double Value = 0.1 * Index * Index - Index;
		Ring.Add(Value);
		Array.Add(Value);
		if (Array.Num() > 5)
		{
			Array.RemoveAt(0);
		}
		bSame &= Ring.Num() == Array.Num();
		double RingSum = 0.0;
		double ArraySum = 0.0;
		for (int32 Each = 0; bSame && Each < Array.Num(); ++Each)
		{
			bSame &= Ring[Each] == Array[Each];
			RingSum += Ring[Each];
			ArraySum += Array[Each];
		}
		bSame &= RingSum == ArraySum;
		TestEqual(TEXT("full once it holds its length"), Ring.IsFull(), Index >= 4);
	}
	TestTrue(TEXT("the same items in the same order at every step"), bSame);

	// The slot taken over is the oldest's, with what it held: an array in it keeps its allocation.
	TSandboxRing<TArray<int32>> Places;
	Places.SetCapacity(2);
	Places.Add().Add(1);
	Places.Add().Add(2);
	TArray<int32>& Reused = Places.Add();
	TestEqual(TEXT("the reused slot holds the oldest's items until it is set"), Reused.Num(), 1);
	TestEqual(TEXT("the reused slot is the oldest"), Reused[0], 1);
	Reused.Reset();
	Reused.Add(3);
	TestEqual(TEXT("oldest after the third"), Places[0][0], 2);
	TestEqual(TEXT("newest after the third"), Places[1][0], 3);

	// A new length starts it empty; the same length keeps it.
	Places.SetCapacity(2);
	TestEqual(TEXT("the same length keeps the items"), Places.Num(), 2);
	Places.SetCapacity(3);
	TestEqual(TEXT("a new length empties it"), Places.Num(), 0);
	return true;
}

#endif
