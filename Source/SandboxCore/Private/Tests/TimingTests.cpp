#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxTiming.h"

namespace
{
	const EAutomationTestFlags TimingTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTimingSlotsTest, "DictatorSandbox.Core.Timing.SlotsAddTakeAndReset", TimingTestFlags)
bool FSandboxTimingSlotsTest::RunTest(const FString& Parameters)
{
	// AQ-1: a slot sums what its scopes add until it is taken; taking it empties it, and a reset empties every slot.
	FSandboxTiming::Reset();
	FSandboxTiming::Add(ESandboxTimed::BodyHit, 100);
	FSandboxTiming::Add(ESandboxTimed::BodyHit, 23);
	FSandboxTiming::Add(ESandboxTimed::Face, 7);
	const FSandboxTiming::FTaken Hit = FSandboxTiming::Take(ESandboxTimed::BodyHit);
	TestEqual(TEXT("a slot sums its cycles"), Hit.Cycles, static_cast<uint64>(123));
	TestEqual(TEXT("and counts its scopes"), Hit.Calls, static_cast<uint32>(2));
	TestEqual(TEXT("taken, it holds nothing"), FSandboxTiming::Take(ESandboxTimed::BodyHit).Calls, static_cast<uint32>(0));
	TestEqual(TEXT("another slot keeps its own"), FSandboxTiming::Take(ESandboxTimed::Face).Cycles, static_cast<uint64>(7));

	FSandboxTiming::Add(ESandboxTimed::Hands, 5);
	FSandboxTiming::Reset();
	TestEqual(TEXT("a reset empties every slot"), FSandboxTiming::Take(ESandboxTimed::Hands).Calls, static_cast<uint32>(0));

	{
		const FSandboxTimedScope Scope(ESandboxTimed::RunnerSample);
	}
	TestEqual(TEXT("a timed scope adds one call to its slot"), FSandboxTiming::Take(ESandboxTimed::RunnerSample).Calls, static_cast<uint32>(1));

	// Every slot has a name of its own, which a run's metrics are keyed by.
	TSet<FString> Names;
	for (int32 Index = 0; Index < FSandboxTiming::NumSlots; ++Index)
	{
		const FString Name = FSandboxTiming::Name(static_cast<ESandboxTimed>(Index));
		TestFalse(FString::Printf(TEXT("slot %d has a name"), Index), Name.IsEmpty());
		Names.Add(Name);
	}
	TestEqual(TEXT("no two slots share a name"), Names.Num(), FSandboxTiming::NumSlots);
	FSandboxTiming::Reset();
	return true;
}

#endif
