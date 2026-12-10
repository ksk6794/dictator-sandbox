#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Behaviours/SandboxFear.h"
#include "Behaviours/SandboxLieRest.h"
#include "Behaviours/SandboxStepper.h"

// AQ-14: each behaviour's decision on made-up values, as the behaviour makes it each tick.

namespace
{
	const EAutomationTestFlags DecisionTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFearDecisionTest, "DictatorSandbox.Body.Decisions.Fear", DecisionTestFlags)
bool FSandboxFearDecisionTest::RunTest(const FString& Parameters)
{
	// R10, step 4: a rise adds to what is left, to at most 1; it fades in a straight line over fear_fade_s.
	TestEqual(TEXT("a rise adds"), FSandboxFear::Raised(0.25, 0.5), 0.75);
	TestEqual(TEXT("to at most 1"), FSandboxFear::Raised(0.75, 0.5), 1.0);
	TestEqual(TEXT("all of it at the rise"), FSandboxFear::Left(0.8, 0.0, 4.0, true), 0.8);
	TestEqual(TEXT("half of it half way"), FSandboxFear::Left(0.8, 2.0, 4.0, true), 0.4);
	TestEqual(TEXT("none once faded"), FSandboxFear::Left(0.8, 5.0, 4.0, true), 0.0);
	TestEqual(TEXT("none with the switch off"), FSandboxFear::Left(0.8, 0.0, 4.0, false), 0.0);
	TestEqual(TEXT("no fade: all of it in the tick of the rise"), FSandboxFear::Left(0.8, 0.0, 0.0, true), 0.8);
	TestEqual(TEXT("and none a tick later"), FSandboxFear::Left(0.8, 1.0 / 90.0, 0.0, true), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxChosenStepDecisionTest, "DictatorSandbox.Body.Decisions.ChosenStepPlace", DecisionTestFlags)
bool FSandboxChosenStepDecisionTest::RunTest(const FString& Parameters)
{
	// L2: a blow at the head asks for a chosen step when it comes from the front; one at the trunk when it lands high enough.
	const FVector Ahead(0.0, 1.0, 0.0);
	TestTrue(TEXT("the head struck from the front"), FSandboxStepper::IsHeadFromFront(FVector(0.0, -30.0, 0.0), Ahead));
	TestTrue(TEXT("from the front and a little aside"), FSandboxStepper::IsHeadFromFront(FVector(10.0, -20.0, 0.0), Ahead));
	TestFalse(TEXT("from the side"), FSandboxStepper::IsHeadFromFront(FVector(30.0, 0.0, 0.0), Ahead));
	TestFalse(TEXT("from behind"), FSandboxStepper::IsHeadFromFront(FVector(0.0, 30.0, 0.0), Ahead));
	TestFalse(TEXT("no trunk's forward"), FSandboxStepper::IsHeadFromFront(FVector(0.0, -30.0, 0.0), FVector::ZeroVector));
	const FVector Pelvis(0.0, 0.0, 100.0);
	const FVector Neck(0.0, 0.0, 150.0);
	TestTrue(TEXT("the chest, high on the line"), FSandboxStepper::IsUpperTrunk(FVector(0.0, 10.0, 140.0), Pelvis, Neck, 0.6));
	TestTrue(TEXT("just at the share"), FSandboxStepper::IsUpperTrunk(FVector(0.0, -10.0, 130.0), Pelvis, Neck, 0.6));
	TestFalse(TEXT("the belly, low on it"), FSandboxStepper::IsUpperTrunk(FVector(0.0, 10.0, 110.0), Pelvis, Neck, 0.6));
	TestFalse(TEXT("no line from the pelvis to the neck"), FSandboxStepper::IsUpperTrunk(FVector(0.0, 0.0, 140.0), Pelvis, Pelvis, 0.6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxLieRestDecisionTest, "DictatorSandbox.Body.Decisions.LieRest", DecisionTestFlags)
bool FSandboxLieRestDecisionTest::RunTest(const FString& Parameters)
{
	// Audit 10 (life.lie_rest): on its back and free for lie_rest_after_s it settles; a cover, a hold or a roll lets the pose go.
	using EStep = FSandboxLieRest::EStep;
	const double AfterS = 2.0;
	TestTrue(TEXT("on its back, free long enough: it settles"), FSandboxLieRest::Decide(true, true, true, false, 2.5, AfterS, 0.9, false) == EStep::Settle);
	TestTrue(TEXT("not yet long enough"), FSandboxLieRest::Decide(true, true, true, false, 1.0, AfterS, 0.9, false) == EStep::None);
	TestTrue(TEXT("on its side: nothing"), FSandboxLieRest::Decide(true, true, true, false, 2.5, AfterS, 0.2, false) == EStep::None);
	TestTrue(TEXT("the switch off: nothing"), FSandboxLieRest::Decide(false, true, true, false, 2.5, AfterS, 0.9, false) == EStep::None);
	TestTrue(TEXT("settled, then held: let go"), FSandboxLieRest::Decide(true, true, false, true, -1.0, AfterS, 0.9, false) == EStep::LetGo);
	TestTrue(TEXT("settled, rolled off its back: let go"), FSandboxLieRest::Decide(true, true, true, true, 3.0, AfterS, 0.25, false) == EStep::LetGo);
	TestTrue(TEXT("settled, a little turned: kept"), FSandboxLieRest::Decide(true, true, true, true, 3.0, AfterS, 0.45, false) == EStep::None);
	TestTrue(TEXT("settled and getting up: kept for the get-up"), FSandboxLieRest::Decide(true, false, true, true, -1.0, AfterS, 0.9, true) == EStep::None);
	TestTrue(TEXT("settled and up otherwise: forgotten"), FSandboxLieRest::Decide(true, false, true, true, -1.0, AfterS, 0.9, false) == EStep::LetGoUp);
	TestTrue(TEXT("let go whatever the switch"), FSandboxLieRest::Decide(false, true, false, true, -1.0, AfterS, 0.9, false) == EStep::LetGo);
	return true;
}

#endif
