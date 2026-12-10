#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxGazeClaims.h"

namespace
{
	const EAutomationTestFlags GazeClaimsTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr int32 GazeUsers = static_cast<int32>(ESandboxGazeUser::Count);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGazeClaimsPairsTest, "DictatorSandbox.Body.GazeClaims.EveryPairByPriority", GazeClaimsTestFlags)
bool FSandboxGazeClaimsPairsTest::RunTest(const FString& Parameters)
{
	// AQ-12: of every two users that ask in one tick, in either order, the one of the higher priority has the gaze and its goal.
	for (int32 High = 0; High < GazeUsers; ++High)
	{
		for (int32 Low = High + 1; Low < GazeUsers; ++Low)
		{
			const ESandboxGazeUser HighUser = static_cast<ESandboxGazeUser>(High);
			const ESandboxGazeUser LowUser = static_cast<ESandboxGazeUser>(Low);
			for (int32 HighFirst = 0; HighFirst < 2; ++HighFirst)
			{
				FSandboxGazeClaims Claims;
				Claims.BeginTick();
				if (HighFirst)
				{
					Claims.Ask(HighUser, High, -High);
					TestFalse(FString::Printf(TEXT("%d asked: %d would not have it"), High, Low), Claims.WouldHold(LowUser));
					Claims.Ask(LowUser, Low, -Low);
				}
				else
				{
					Claims.Ask(LowUser, Low, -Low);
					TestTrue(FString::Printf(TEXT("%d asked: %d would still have it"), Low, High), Claims.WouldHold(HighUser));
					Claims.Ask(HighUser, High, -High);
				}
				TestTrue(FString::Printf(TEXT("%d over %d"), High, Low), Claims.Holder() == HighUser);
				TestTrue(TEXT("with its goal"), Claims.HasGoal() && Claims.YawDeg() == High && Claims.PitchDeg() == -High);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGazeClaimsHoldTest, "DictatorSandbox.Body.GazeClaims.HoldAndRest", GazeClaimsTestFlags)
bool FSandboxGazeClaimsHoldTest::RunTest(const FString& Parameters)
{
	FSandboxGazeClaims Claims;
	Claims.BeginTick();
	TestTrue(TEXT("nobody asks: the gaze goes back to rest"), Claims.Holder() == ESandboxGazeUser::None && !Claims.HasGoal());
	TestTrue(TEXT("and anyone would have it"), Claims.WouldHold(ESandboxGazeUser::ProneTurn));
	// The perceiving gaze that saw nothing this tick holds the gaze without a goal: no other user turns the head, nor the rest.
	Claims.Hold(ESandboxGazeUser::Perception);
	TestTrue(TEXT("held without a goal"), Claims.Holder() == ESandboxGazeUser::Perception && !Claims.HasGoal());
	Claims.Ask(ESandboxGazeUser::Blow, 10.0, 0.0);
	TestTrue(TEXT("the look at a blow gives way to it"), Claims.Holder() == ESandboxGazeUser::Perception && !Claims.HasGoal());
	// Its own goal is kept when it then says it holds.
	Claims.BeginTick();
	Claims.Ask(ESandboxGazeUser::Perception, 20.0, 5.0);
	Claims.Hold(ESandboxGazeUser::Perception);
	TestTrue(TEXT("its goal kept"), Claims.HasGoal() && Claims.YawDeg() == 20.0 && Claims.PitchDeg() == 5.0);
	// Asks last one tick.
	Claims.BeginTick();
	TestTrue(TEXT("forgotten at the next tick"), Claims.Holder() == ESandboxGazeUser::None && !Claims.HasGoal());
	return true;
}

#endif
