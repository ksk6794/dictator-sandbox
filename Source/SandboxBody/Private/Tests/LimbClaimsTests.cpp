#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxLimbClaims.h"

namespace
{
	const EAutomationTestFlags LimbClaimsTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxLimbClaimsPriorityTest, "DictatorSandbox.Body.LimbClaims.PriorityDecides", LimbClaimsTestFlags)
bool FSandboxLimbClaimsPriorityTest::RunTest(const FString& Parameters)
{
	// R10, step 3: the asker of the highest priority holds a limb; nobody asking leaves it to the pose; asks last one tick.
	FSandboxLimbClaims Claims;
	Claims.BeginTick();
	TestTrue(TEXT("nobody asks: the pose has it"), Claims.Holder(ESandboxLimb::LeftArm) == ESandboxLimbUser::None);
	TestTrue(TEXT("and anyone would hold it"), Claims.WouldHold(ESandboxLimb::LeftArm, ESandboxLimbUser::Disposition));
	Claims.Ask(ESandboxLimb::LeftArm, ESandboxLimbUser::HoldAnswer);
	Claims.AskAll(ESandboxLimbUser::Protect);
	TestTrue(TEXT("protection comes before the held arm's answer"), Claims.Holder(ESandboxLimb::LeftArm) == ESandboxLimbUser::Protect);
	TestFalse(TEXT("the held arm's answer does not hold it"), Claims.WouldHold(ESandboxLimb::LeftArm, ESandboxLimbUser::HoldAnswer));
	TestTrue(TEXT("the fall would"), Claims.WouldHold(ESandboxLimb::LeftArm, ESandboxLimbUser::Fall));
	TestTrue(TEXT("the other arm is protection's too"), Claims.Holder(ESandboxLimb::RightArm) == ESandboxLimbUser::Protect);
	Claims.Ask(ESandboxLimb::RightArm, ESandboxLimbUser::Palm);
	Claims.Ask(ESandboxLimb::RightArm, ESandboxLimbUser::Guard);
	TestTrue(TEXT("a palm holds over the cover and the guard (decision 140)"), Claims.Holder(ESandboxLimb::RightArm) == ESandboxLimbUser::Palm);
	TestTrue(TEXT("the steps' feet would hold over a palm"), Claims.WouldHold(ESandboxLimb::RightArm, ESandboxLimbUser::Balance));
	Claims.Ask(ESandboxLimb::LeftArm, ESandboxLimbUser::Script);
	TestTrue(TEXT("a scenario's own target comes first"), Claims.Holder(ESandboxLimb::LeftArm) == ESandboxLimbUser::Script);
	TestTrue(TEXT("an ask is kept within the tick"), Claims.Asks(ESandboxLimb::LeftArm, ESandboxLimbUser::HoldAnswer));
	Claims.EndTick(0.0, 0.01);
	Claims.BeginTick();
	TestFalse(TEXT("and forgotten at the next"), Claims.Asks(ESandboxLimb::LeftArm, ESandboxLimbUser::HoldAnswer));
	TestTrue(TEXT("so the pose has it again"), Claims.Holder(ESandboxLimb::LeftArm) == ESandboxLimbUser::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxLimbClaimsRecordTest, "DictatorSandbox.Body.LimbClaims.RecordsChangesAndContests", LimbClaimsTestFlags)
bool FSandboxLimbClaimsRecordTest::RunTest(const FString& Parameters)
{
	// The record: a change of holder at the tick it happens, the seconds each held, the seconds two asked at once.
	FSandboxLimbClaims Claims;
	for (int32 Tick = 0; Tick < 10; ++Tick)
	{
		Claims.BeginTick();
		if (Tick >= 2)
		{
			Claims.Ask(ESandboxLimb::RightArm, ESandboxLimbUser::HoldAnswer);
		}
		if (Tick >= 5 && Tick < 8)
		{
			Claims.Ask(ESandboxLimb::RightArm, ESandboxLimbUser::Protect);
		}
		Claims.EndTick(Tick * 0.1, 0.1);
	}
	const TArray<FSandboxLimbClaims::FChange>& Changes = Claims.GetChanges();
	TestEqual(TEXT("three changes: to the hold's answer, to protection, back"), Changes.Num(), 3);
	if (Changes.Num() == 3)
	{
		TestTrue(TEXT("the first at 0.2 s"), FMath::IsNearlyEqual(Changes[0].TimeS, 0.2));
		TestTrue(TEXT("from the pose"), Changes[0].From == ESandboxLimbUser::None);
		TestTrue(TEXT("to the hold's answer"), Changes[0].To == ESandboxLimbUser::HoldAnswer);
		TestTrue(TEXT("protection takes it at 0.5 s"), Changes[1].To == ESandboxLimbUser::Protect && FMath::IsNearlyEqual(Changes[1].TimeS, 0.5));
		TestTrue(TEXT("and gives it back at 0.8 s"), FMath::IsNearlyEqual(Changes[2].TimeS, 0.8));
		TestTrue(TEXT("to the hold's answer"), Changes[2].To == ESandboxLimbUser::HoldAnswer);
	}
	TestTrue(TEXT("the hold's answer held it 0.5 s"), FMath::IsNearlyEqual(Claims.GetHeldS(ESandboxLimb::RightArm, ESandboxLimbUser::HoldAnswer), 0.5));
	TestTrue(TEXT("protection 0.3 s"), FMath::IsNearlyEqual(Claims.GetHeldS(ESandboxLimb::RightArm, ESandboxLimbUser::Protect), 0.3));
	TestTrue(TEXT("holding the hold's answer off all that time"),
		FMath::IsNearlyEqual(Claims.GetContestedS(ESandboxLimb::RightArm, ESandboxLimbUser::Protect, ESandboxLimbUser::HoldAnswer), 0.3));
	TestEqual(TEXT("the left arm was nobody's"), Claims.GetHeldS(ESandboxLimb::LeftArm, ESandboxLimbUser::HoldAnswer), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxLimbClaimsWriteTest, "DictatorSandbox.Body.LimbClaims.WritesAgainstTheClaims", LimbClaimsTestFlags)
bool FSandboxLimbClaimsWriteTest::RunTest(const FString& Parameters)
{
	// AQ-12: a write is against the claims when a user of a higher priority asks for the limb (a place or a move), or when it lets go a
	// target such a user placed and still asks for; counted always, refused only when asked to.
	using EWrite = FSandboxLimbClaims::EWrite;
	FSandboxLimbClaims Claims;
	Claims.BeginTick();
	TestTrue(TEXT("nobody asks: a place goes ahead"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, EWrite::Place, true));
	TestTrue(TEXT("and the guard placed it"), Claims.GetPlacer(ESandboxLimb::LeftArm) == ESandboxLimbUser::Guard);
	Claims.Ask(ESandboxLimb::LeftArm, ESandboxLimbUser::Palm);
	Claims.Ask(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard);
	TestTrue(TEXT("a palm comes before the guard: its place goes ahead"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Palm, EWrite::Place, true));
	TestFalse(TEXT("the guard's move is refused"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, EWrite::Move, true));
	TestFalse(TEXT("and its let-go of the palm's target"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, EWrite::LetGo, true));
	TestTrue(TEXT("not refused without the switch, but counted"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, EWrite::Move, false));
	TestEqual(TEXT("three writes against the palm"), Claims.GetWritesAgainst(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, ESandboxLimbUser::Palm), 3);
	TestEqual(TEXT("two refused"), Claims.GetWritesRefused(), 2);
	TestTrue(TEXT("the palm lets its own go"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Palm, EWrite::LetGo, true));
	TestTrue(TEXT("and nobody's placement is left"), Claims.GetPlacer(ESandboxLimb::LeftArm) == ESandboxLimbUser::None);
	Claims.Ask(ESandboxLimb::RightArm, ESandboxLimbUser::Command);
	TestTrue(TEXT("a command places the other arm"), Claims.Write(ESandboxLimb::RightArm, ESandboxLimbUser::Command, EWrite::Place, true));
	TestTrue(TEXT("and lets it go"), Claims.Write(ESandboxLimb::RightArm, ESandboxLimbUser::Command, EWrite::LetGo, true));
	Claims.AskAll(ESandboxLimbUser::Protect);
	TestTrue(TEXT("a cover takes it: the command still carries the target it lets go"), Claims.Write(ESandboxLimb::RightArm, ESandboxLimbUser::Command, EWrite::Move, true));
	TestTrue(TEXT("a palm places it anew"), Claims.Write(ESandboxLimb::RightArm, ESandboxLimbUser::Palm, EWrite::Place, true));
	TestFalse(TEXT("and the command's carry would move the palm's: refused"), Claims.Write(ESandboxLimb::RightArm, ESandboxLimbUser::Command, EWrite::Move, true));
	Claims.EndTick(0.0, 0.01);
	Claims.BeginTick();
	Claims.Ask(ESandboxLimb::RightLeg, ESandboxLimbUser::Balance);
	TestTrue(TEXT("the steps place a foot"), Claims.Write(ESandboxLimb::RightLeg, ESandboxLimbUser::Balance, EWrite::Place, true));
	Claims.EndTick(0.1, 0.01);
	Claims.BeginTick();
	TestTrue(TEXT("a let-go of a target whose placer no longer asks goes ahead"), Claims.Write(ESandboxLimb::RightLeg, ESandboxLimbUser::Disposition, EWrite::LetGo, true));
	Claims.Ask(ESandboxLimb::LeftArm, ESandboxLimbUser::Fall);
	TestTrue(TEXT("a fall's catch asks for the left arm: a guard's place would be against it"), Claims.IsAgainst(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, EWrite::Place));
	const int32 RefusedBefore = Claims.GetWritesRefused();
	TestFalse(TEXT("and the asking changes nothing"), Claims.GetWritesRefused() != RefusedBefore || Claims.GetWritesAgainst(ESandboxLimb::LeftArm, ESandboxLimbUser::Guard, ESandboxLimbUser::Fall) != 0);
	TestFalse(TEXT("a scenario's own place is not against it"), Claims.IsAgainst(ESandboxLimb::LeftArm, ESandboxLimbUser::Script, EWrite::Place));
	TestTrue(TEXT("a scenario's own target is never refused, a fall's catch asking or not"), Claims.Write(ESandboxLimb::LeftArm, ESandboxLimbUser::Script, EWrite::Place, true));
	return true;
}

#endif
