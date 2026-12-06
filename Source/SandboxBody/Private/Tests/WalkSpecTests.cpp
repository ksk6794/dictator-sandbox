#include "Misc/AutomationTest.h"
#include "SandboxWalkSpec.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const EAutomationTestFlags WalkSpecTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWalkSpecTest, "DictatorSandbox.Body.WalkSpec.WaysAndJoins", WalkSpecTestFlags)
bool FWalkSpecTest::RunTest(const FString& Parameters)
{
	const FString Text = TEXT(R"({"folder": "/Game/Walks", "ways": [
		{"name": "forward", "angle_deg": 0, "start": "F", "speed_mps": 1.3, "joins": [{"leave_s": 0.5, "stop": "SF", "from_s": 1.0, "stands_s": 1.5}, {"leave_s": 1.1, "stop": "SG", "from_s": 0.4, "stands_s": 1.2}]},
		{"name": "left", "angle_deg": 90, "start": "L", "speed_mps": 1.5, "joins": [{"leave_s": 0.7, "stop": "SL", "from_s": 0.2, "stands_s": 1.0}]},
		{"name": "back", "angle_deg": 180, "start": "B", "speed_mps": 0.9, "joins": [{"leave_s": 0.6, "stop": "SB", "from_s": 0.3, "stands_s": 1.0}]},
		{"name": "turn_left", "angle_deg": 90, "start": "F", "speed_mps": 1.3, "turn": true, "joins": [{"leave_s": 0.5, "stop": "SF", "from_s": 1.0, "stands_s": 1.5}]}]})");
	FSandboxWalkSpec Spec;
	FString Error;
	if (!TestTrue(TEXT("the list is read"), FSandboxWalkSpec::Parse(Text, Spec, Error)))
	{
		AddError(Error);
		return false;
	}
	TestEqual(TEXT("four ways"), Spec.Ways.Num(), 4);
	TestTrue(TEXT("the fourth is turned"), Spec.Ways[3].bTurn && !Spec.Ways[1].bTurn);
	TestEqual(TEXT("a clip's path is in the folder"), Spec.ClipPath(Spec.Ways[1].Start), FString(TEXT("/Game/Walks/L")));

	double OffDeg = 0.0;
	TestEqual(TEXT("60 degrees to the left is the way to the left"), Spec.NearestWay(60.0, OffDeg), 1);
	TestEqual(TEXT("30 degrees short of it"), OffDeg, -30.0, 1.0e-9);
	TestEqual(TEXT("20 degrees to the right is the way forward"), Spec.NearestWay(-20.0, OffDeg), 0);
	TestEqual(TEXT("20 degrees to its right"), OffDeg, -20.0, 1.0e-9);
	// Across the seam: 170 degrees to the right is 10 degrees from the way back, on its left side's far end.
	TestEqual(TEXT("-170 degrees is the way back"), Spec.NearestWay(-170.0, OffDeg), 2);
	TestEqual(TEXT("10 degrees past it"), OffDeg, 10.0, 1.0e-9);
	// Decision 434: a turned walk is never the nearest way; it stands for the way of its angle.
	TestEqual(TEXT("90 degrees to the left is the way to the left, not its turned walk"), Spec.NearestWay(90.0, OffDeg), 1);
	TestEqual(TEXT("the way to the left has the turned walk"), Spec.TurnedWay(1), 3);
	TestEqual(TEXT("the way forward has none"), Spec.TurnedWay(0), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("a turned walk stands for no other"), Spec.TurnedWay(3), static_cast<int32>(INDEX_NONE));

	TestEqual(TEXT("before the first join, the first"), FSandboxWalkSpec::NextJoin(Spec.Ways[0], 0.2), 0);
	TestEqual(TEXT("after the first, the second"), FSandboxWalkSpec::NextJoin(Spec.Ways[0], 0.6), 1);
	TestEqual(TEXT("after the last, the last"), FSandboxWalkSpec::NextJoin(Spec.Ways[0], 2.0), 1);

	FSandboxWalkSpec Bad;
	TestFalse(TEXT("an unknown field is refused"), FSandboxWalkSpec::Parse(TEXT(R"({"folder": "/Game", "wais": []})"), Bad, Error));
	TestFalse(TEXT("a turn that is not true or false is refused"),
		FSandboxWalkSpec::Parse(TEXT(R"({"folder": "/Game", "ways": [{"name": "a", "angle_deg": 0, "start": "F", "speed_mps": 1, "turn": 1, "joins": [{"leave_s": 1.0, "stop": "S", "from_s": 0, "stands_s": 1}]}]})"), Bad, Error));
	TestFalse(TEXT("a way without joins is refused"),
		FSandboxWalkSpec::Parse(TEXT(R"({"folder": "/Game", "ways": [{"name": "a", "angle_deg": 0, "start": "F", "speed_mps": 1, "joins": []}]})"), Bad, Error));
	TestFalse(TEXT("joins out of order are refused"), FSandboxWalkSpec::Parse(TEXT(R"({"folder": "/Game", "ways": [{"name": "a", "angle_deg": 0, "start": "F", "speed_mps": 1,
		"joins": [{"leave_s": 1.0, "stop": "S", "from_s": 0, "stands_s": 1}, {"leave_s": 0.5, "stop": "S", "from_s": 0, "stands_s": 1}]}]})"), Bad, Error));
	TestFalse(TEXT("a stop that stands before it is joined is refused"), FSandboxWalkSpec::Parse(TEXT(R"({"folder": "/Game", "ways": [{"name": "a", "angle_deg": 0, "start": "F", "speed_mps": 1,
		"joins": [{"leave_s": 1.0, "stop": "S", "from_s": 0.5, "stands_s": 0.2}]}]})"), Bad, Error));
	return true;
}

#endif
