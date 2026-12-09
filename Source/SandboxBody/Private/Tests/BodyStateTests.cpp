#include "Misc/AutomationTest.h"
#include "SandboxBodyStates.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	const EAutomationTestFlags StateTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	using S = ESandboxBodyState;
	using M = FSandboxBodyStateMachine;

	/** A staggering body that has its balance back, on made-up values: each test spoils one of them. */
	M::FStaggerRecovery Recovered()
	{
		M::FStaggerRecovery In;
		In.bBalanceValid = true;
		In.bSupported = true;
		In.CenterOfMassMarginCm = 2.0;
		In.DecisionMarginCm = -1.0;
		In.RecoverableCm = 3.0;
		In.FootForceN[0] = 400.0;
		In.FootForceN[1] = 380.0;
		In.SpeedCmS = 5.0;
		In.RecoverSpeedCmS = 10.0;
		return In;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBodyStateTableTest, "DictatorSandbox.Body.States.Table", StateTestFlags)
bool FSandboxBodyStateTableTest::RunTest(const FString& Parameters)
{
	// AQ-10: the table read off the controller's 24 changes of state and the suite's 444 runs; every pair of the six states.
	const S All[] = { S::Standing, S::Flinch, S::Stagger, S::Falling, S::Lying, S::GetUp };
	const TSet<TPair<S, S>> Allowed = {
		{ S::Standing, S::Standing }, { S::Standing, S::Flinch }, { S::Standing, S::Stagger }, { S::Standing, S::Falling },
		{ S::Flinch, S::Standing }, { S::Flinch, S::Stagger }, { S::Flinch, S::Falling },
		{ S::Stagger, S::Standing }, { S::Stagger, S::Falling },
		{ S::Falling, S::Lying },
		{ S::Lying, S::GetUp },
		{ S::GetUp, S::Standing }, { S::GetUp, S::Lying }, { S::GetUp, S::Falling },
	};
	for (S From : All)
	{
		for (S To : All)
		{
			TestEqual(FString::Printf(TEXT("%s to %s"), FSandboxBodyTuning::StateName(From), FSandboxBodyTuning::StateName(To)),
				M::IsAllowed(From, To), Allowed.Contains(TPair<S, S>(From, To)));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBodyStateEnterTest, "DictatorSandbox.Body.States.EnterAndLog", StateTestFlags)
bool FSandboxBodyStateEnterTest::RunTest(const FString& Parameters)
{
	M Machine;
	Machine.Start(0.0);
	TestTrue(TEXT("begins standing, logged"), Machine.Now == S::Standing && Machine.GetLog().Num() == 1 && Machine.GetLog()[0].Reason == TEXT("started"));

	// A hit's way down: standing, flinch, stagger, falling, lying, get-up, standing.
	const S Way[] = { S::Flinch, S::Stagger, S::Falling, S::Lying, S::GetUp, S::Standing };
	double TimeS = 3.0;
	S Was = S::Standing;
	for (S To : Way)
	{
		const FSandboxStateTransition Transition = Machine.Enter(To, TimeS, TEXT("made up"));
		TestTrue(FString::Printf(TEXT("into %s from %s, allowed"), FSandboxBodyTuning::StateName(To), FSandboxBodyTuning::StateName(Was)),
			Transition.From == Was && Transition.To == To && Transition.bAllowed && Transition.TimeS == TimeS);
		TestTrue(TEXT("the transition enters the new state and leaves the old"), Transition.Enters(To) && (Was == To || Transition.Leaves(Was)));
		TestTrue(TEXT("the state and its time are the machine's"), Machine.Now == To && Machine.EnteredS == TimeS);
		Was = To;
		TimeS += 0.5;
	}
	TestEqual(TEXT("every change logged"), Machine.GetLog().Num(), 7);
	TestTrue(TEXT("the log in order"), Machine.GetLog().Last().State == S::Standing && Machine.GetLog()[3].State == S::Falling && Machine.GetLog()[3].TimeS == 4.0);

	// One the table lacks is made all the same and told.
	const FSandboxStateTransition Odd = Machine.Enter(S::Lying, 9.0, TEXT("not in the table"));
	TestTrue(TEXT("standing to lying is made, not allowed"), !Odd.bAllowed && Machine.Now == S::Lying);

	// A clip's lead that ends: standing to standing, a change of its own (logged, its time new).
	Machine.Start(0.0);
	const FSandboxStateTransition Again = Machine.Enter(S::Standing, 2.0, TEXT("the clip's lead ends"));
	TestTrue(TEXT("standing again is allowed, enters and leaves nothing"), Again.bAllowed && Again.Enters(S::Standing) && !Again.Leaves(S::Standing) && Machine.EnteredS == 2.0);

	// The log's limit: at twice it, cut to the latest.
	Machine.Start(0.0);
	for (int32 Index = 0; Index < 9; ++Index)
	{
		Machine.Enter(Index % 2 == 0 ? S::Flinch : S::Standing, 1.0 + Index, TEXT("made up"), 4);
	}
	TestTrue(TEXT("a log at its limit keeps the latest"), Machine.GetLog().Num() <= 8 && Machine.GetLog().Last().TimeS == 9.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBodyStateConditionsTest, "DictatorSandbox.Body.States.Conditions", StateTestFlags)
bool FSandboxBodyStateConditionsTest::RunTest(const FString& Parameters)
{
	// Flinch to standing: the recovery runs from the later of the state's entry and the flinch's own start.
	TestFalse(TEXT("a flinch not yet over"), M::FlinchRecovered(3.2, 3.0, 3.0, 0.3));
	TestTrue(TEXT("a flinch over"), M::FlinchRecovered(3.35, 3.0, 3.0, 0.3));
	TestFalse(TEXT("a flinch begun again by a later hit"), M::FlinchRecovered(3.3, 3.0, 3.1, 0.3));

	// Standing, flinch or stagger to falling or stagger, by the capture point.
	TestTrue(TEXT("beyond a step with the feet held: falls"), M::JudgeCapture(true, false, true, false, false) == M::ECapture::Falls);
	TestTrue(TEXT("beyond a step, free to step: staggers"), M::JudgeCapture(true, true, true, false, false) == M::ECapture::Staggers);
	TestTrue(TEXT("a step needed: staggers"), M::JudgeCapture(false, true, true, false, false) == M::ECapture::Staggers);
	TestTrue(TEXT("a step needed while staggering: no change"), M::JudgeCapture(false, true, true, true, false) == M::ECapture::Stands);
	TestTrue(TEXT("a step needed with a foot held: no change"), M::JudgeCapture(false, false, true, false, false) == M::ECapture::Stands);
	TestTrue(TEXT("a step needed in a reflex's delay: no change"), M::JudgeCapture(false, true, true, false, true) == M::ECapture::Stands);
	TestTrue(TEXT("no step needed: no change"), M::JudgeCapture(false, true, false, false, false) == M::ECapture::Stands);

	// Upright to falling, by the posture.
	TestTrue(TEXT("the posture holds"), M::JudgePosture(10.0, 20.0, 30.0, 35.0) == M::EPosture::Holds);
	TestTrue(TEXT("the pelvis sinks"), M::JudgePosture(21.0, 20.0, 30.0, 35.0) == M::EPosture::Sinks);
	TestTrue(TEXT("the pelvis tilts"), M::JudgePosture(10.0, 20.0, 36.0, 35.0) == M::EPosture::Tilts);
	TestTrue(TEXT("sinking is judged first"), M::JudgePosture(21.0, 20.0, 36.0, 35.0) == M::EPosture::Sinks);
	TestTrue(TEXT("at the limits the posture holds"), M::JudgePosture(20.0, 20.0, 35.0, 35.0) == M::EPosture::Holds);

	// Stagger to standing.
	TestTrue(TEXT("balance back"), M::StaggerRecoveredNow(Recovered()));
	{
		M::FStaggerRecovery In = Recovered();
		In.bBalanceValid = false;
		TestFalse(TEXT("no balance measured"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.bSupported = false;
		TestFalse(TEXT("unsupported"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.CenterOfMassMarginCm = 0.0;
		TestFalse(TEXT("the centre of mass not over the support"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.DecisionMarginCm = -3.5;
		TestFalse(TEXT("the capture point beyond what the ankles bring back"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.bStepNeeded = true;
		TestFalse(TEXT("a step needed"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.bStepUnderWay = true;
		TestFalse(TEXT("a step under way"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.FootForceN[1] = 0.0;
		TestFalse(TEXT("a foot off the floor"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.SpeedCmS = 10.5;
		TestFalse(TEXT("still on its way"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.bFollowDue = true;
		TestFalse(TEXT("a follow due"), M::StaggerRecoveredNow(In));
	}
	{
		M::FStaggerRecovery In = Recovered();
		In.bChosenStepPending = true;
		TestFalse(TEXT("a chosen step pending"), M::StaggerRecoveredNow(In));
	}

	// Falling to lying.
	TestTrue(TEXT("not yet"), M::JudgeLying(true, 0.4, 0.5, false, false) == M::ELies::NotYet);
	TestTrue(TEXT("at rest long enough"), M::JudgeLying(true, 0.5, 0.5, false, false) == M::ELies::AtRest);
	TestTrue(TEXT("rest time without rest"), M::JudgeLying(false, 0.5, 0.5, false, false) == M::ELies::NotYet);
	TestTrue(TEXT("let go after the trunk met the floor"), M::JudgeLying(false, 0.0, 0.5, true, false) == M::ELies::LetGo);
	TestTrue(TEXT("dragged"), M::JudgeLying(false, 0.0, 0.5, false, true) == M::ELies::Dragged);
	TestTrue(TEXT("at rest is told first"), M::JudgeLying(true, 0.6, 0.5, true, true) == M::ELies::AtRest);
	TestTrue(TEXT("let go before dragged"), M::JudgeLying(false, 0.0, 0.5, true, true) == M::ELies::LetGo);
	return true;
}

#endif
