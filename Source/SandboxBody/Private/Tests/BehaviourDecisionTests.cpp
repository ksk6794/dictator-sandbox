#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Behaviours/SandboxArmPull.h"
#include "Behaviours/SandboxBellyHold.h"
#include "Behaviours/SandboxCarryAim.h"
#include "Behaviours/SandboxCover.h"
#include "Behaviours/SandboxCoverPalms.h"
#include "Behaviours/SandboxDownLimbs.h"
#include "Behaviours/SandboxFaceHold.h"
#include "Behaviours/SandboxFall.h"
#include "Behaviours/SandboxFallAim.h"
#include "Behaviours/SandboxFallBlend.h"
#include "Behaviours/SandboxFear.h"
#include "Behaviours/SandboxGetUp.h"
#include "Behaviours/SandboxHeadLevel.h"
#include "Behaviours/SandboxHeldArms.h"
#include "Behaviours/SandboxHoldHand.h"
#include "Behaviours/SandboxHurtTrunk.h"
#include "Behaviours/SandboxIdleLife.h"
#include "Behaviours/SandboxKnockdownFace.h"
#include "Behaviours/SandboxLieRest.h"
#include "Behaviours/SandboxOffer.h"
#include "Behaviours/SandboxPerception.h"
#include "Behaviours/SandboxPullWalk.h"
#include "Behaviours/SandboxRegroup.h"
#include "Behaviours/SandboxStepper.h"
#include "Behaviours/SandboxStayDown.h"
#include "Behaviours/SandboxStir.h"
#include "Behaviours/SandboxStrategies.h"
#include "Behaviours/SandboxStruggle.h"
#include "Behaviours/SandboxTablePalms.h"
#include "Behaviours/SandboxVary.h"
#include "SandboxBodyShared.h"
#include "SandboxGazeClaims.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGetUpGateDecisionTest, "DictatorSandbox.Body.Decisions.GetUpGate", DecisionTestFlags)
bool FSandboxGetUpGateDecisionTest::RunTest(const FString& Parameters)
{
	// What holds a get-up back, each reason alone, and the first of them when several hold.
	FString Why;
	FSandboxGetUp::FGate Free;
	Free.bDragOn = true;
	Free.DragFreeS = 1.0;
	Free.bProtectOn = true;
	Free.bStayDownOn = true;
	Free.RestS = 2.0;
	TestTrue(TEXT("nothing holds it back"), FSandboxGetUp::CanBegin(Free, Why));
	FSandboxGetUp::FGate Gate = Free;
	Gate.SinceDraggedS = 0.5;
	TestFalse(TEXT("dragged half a second ago"), FSandboxGetUp::CanBegin(Gate, Why));
	TestTrue(TEXT("and says so"), Why.StartsWith(TEXT("it is dragged")));
	Gate.SinceDraggedS = 1.5;
	TestTrue(TEXT("still of it long enough"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.SinceDraggedS = 0.5;
	Gate.bDragOn = false;
	TestTrue(TEXT("the drag's switch off"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.CoverForS = 0.4;
	TestFalse(TEXT("a hit's cover lasts yet"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate.bProtectOn = false;
	TestTrue(TEXT("not with protect off"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.CoverForS = -0.1;
	TestTrue(TEXT("the cover over"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.CoverShare = 0.2;
	TestFalse(TEXT("the cover's muscles still let go"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.bStayDownWants = true;
	TestFalse(TEXT("afraid with the player near"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.SinceStayDownS = 1.0;
	TestFalse(TEXT("the fear went down a second ago: it rests"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate.bCommanded = true;
	TestTrue(TEXT("told to get up, it does not rest"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.SinceStayDownS = 3.0;
	TestTrue(TEXT("rested enough"), FSandboxGetUp::CanBegin(Gate, Why));
	Gate = Free;
	Gate.bOffering = true;
	Gate.bFaceHeld = true;
	Gate.FaceHeldForS = 1.0;
	TestFalse(TEXT("two reasons"), FSandboxGetUp::CanBegin(Gate, Why));
	TestTrue(TEXT("the first is given: the face held"), Why.StartsWith(TEXT("it holds its face")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStayDownDecisionTest, "DictatorSandbox.Body.Decisions.StayDown", DecisionTestFlags)
bool FSandboxStayDownDecisionTest::RunTest(const FString& Parameters)
{
	// R10, step 5: near with a margin once near; it wants to stay down afraid with the player near, not when told or offering.
	TestTrue(TEXT("inside the line"), FSandboxStayDown::IsNear(150.0, 200.0, 30.0, false));
	TestFalse(TEXT("just outside it, not near before"), FSandboxStayDown::IsNear(210.0, 200.0, 30.0, false));
	TestTrue(TEXT("just outside it, near before: the margin"), FSandboxStayDown::IsNear(210.0, 200.0, 30.0, true));
	TestFalse(TEXT("past the margin"), FSandboxStayDown::IsNear(240.0, 200.0, 30.0, true));
	TestFalse(TEXT("nobody seen"), FSandboxStayDown::IsNear(-1.0, 200.0, 30.0, true));
	const FSandboxStayDown::FWishes Afraid = FSandboxStayDown::Wishes(true, true, true, false, false, false, false);
	TestTrue(TEXT("afraid with the player near: it stays down, covered"), Afraid.bAfraidNear && Afraid.bWanted && Afraid.bPoseWanted);
	const FSandboxStayDown::FWishes Told = FSandboxStayDown::Wishes(true, true, true, true, false, false, false);
	TestTrue(TEXT("told to get up: no wish, the pose kept until the word is heard"), !Told.bWanted && Told.bPoseWanted);
	const FSandboxStayDown::FWishes Heard = FSandboxStayDown::Wishes(true, true, true, true, false, true, false);
	TestTrue(TEXT("heard: the pose let go too"), !Heard.bWanted && !Heard.bPoseWanted);
	const FSandboxStayDown::FWishes Offering = FSandboxStayDown::Wishes(true, true, true, false, true, false, true);
	TestTrue(TEXT("offering a hand, heard"), Offering.bAfraidNear && !Offering.bWanted && !Offering.bPoseWanted);
	const FSandboxStayDown::FWishes Off = FSandboxStayDown::Wishes(false, true, true, false, false, false, false);
	TestTrue(TEXT("the switch off: nothing"), !Off.bAfraidNear && !Off.bWanted && !Off.bPoseWanted);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFaceHoldDecisionTest, "DictatorSandbox.Body.Decisions.FaceHoldHand", DecisionTestFlags)
bool FSandboxFaceHoldDecisionTest::RunTest(const FString& Parameters)
{
	// The hand of the side the blow came from; from ahead or behind, the one whose shoulder is nearer the struck place.
	TestEqual(TEXT("from the right"), FSandboxFaceHold::PalmSideOf(0.8, 0.5, true, 100.0, 400.0), 1);
	TestEqual(TEXT("from the left"), FSandboxFaceHold::PalmSideOf(-0.8, 0.5, true, 400.0, 100.0), 0);
	TestEqual(TEXT("from ahead, the left shoulder nearer"), FSandboxFaceHold::PalmSideOf(0.1, 0.5, true, 100.0, 400.0), 0);
	TestEqual(TEXT("from ahead, the right shoulder nearer"), FSandboxFaceHold::PalmSideOf(-0.1, 0.5, true, 400.0, 100.0), 1);
	TestEqual(TEXT("as near as each other: the right"), FSandboxFaceHold::PalmSideOf(0.0, 0.5, true, 200.0, 200.5), 1);
	TestEqual(TEXT("no shoulders: the right"), FSandboxFaceHold::PalmSideOf(0.0, 0.5, false, 0.0, 0.0), 1);
	TestEqual(TEXT("just at the share"), FSandboxFaceHold::PalmSideOf(-0.5, 0.5, true, 400.0, 100.0), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCoverDecisionTest, "DictatorSandbox.Body.Decisions.Cover", DecisionTestFlags)
bool FSandboxCoverDecisionTest::RunTest(const FString& Parameters)
{
	// The protective pose while down and not held up, wanted or covering; it tires held long with no hit.
	TestTrue(TEXT("down and afraid"), FSandboxCover::HoldsPose(true, false, true, false));
	TestTrue(TEXT("down and covering a hit"), FSandboxCover::HoldsPose(false, true, true, false));
	TestFalse(TEXT("standing"), FSandboxCover::HoldsPose(true, true, false, false));
	TestFalse(TEXT("held up"), FSandboxCover::HoldsPose(true, true, true, true));
	TestFalse(TEXT("neither wanted nor covering"), FSandboxCover::HoldsPose(false, false, true, false));
	TestTrue(TEXT("held long with no hit: tired"), FSandboxCover::IsTired(true, true, false, 6.0, 5.0));
	TestFalse(TEXT("not yet long"), FSandboxCover::IsTired(true, true, false, 4.0, 5.0));
	TestFalse(TEXT("covering a hit does not tire"), FSandboxCover::IsTired(true, true, true, 6.0, 5.0));
	TestFalse(TEXT("not held"), FSandboxCover::IsTired(true, false, false, 6.0, 5.0));
	TestFalse(TEXT("the switch off"), FSandboxCover::IsTired(false, true, false, 6.0, 5.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStepNeedDecisionTest, "DictatorSandbox.Body.Decisions.StepNeed", DecisionTestFlags)
bool FSandboxStepNeedDecisionTest::RunTest(const FString& Parameters)
{
	// The capture point decides: inside the support or within recoverable_cm the body stands; further out a step is needed once it has
	// lasted decision_s; beyond a step's reach at once, if a foot is free.
	FSandboxStepper::FStepNeed Base;
	Base.HeightCm = 98.0;
	Base.StepTimeS = 0.3;
	Base.RecoverableCm = 3.0;
	Base.StepReachCm = 60.0;
	Base.DecisionS = 0.05;
	Base.DeltaTime = 1.0 / 90.0;
	FSandboxStepper::FStepNeed Need = Base;
	Need.MarginCm = 2.0;
	FSandboxStepper::JudgeStepNeed(Need);
	TestFalse(TEXT("inside the support: no step"), Need.bStepNeeded);
	TestEqual(TEXT("nor counted"), Need.StepNeededS, 0.0);
	TestTrue(TEXT("inside, it runs back by landing"), Need.AtLandingCm < 0.0);
	Need = Base;
	Need.MarginCm = -5.0;
	FSandboxStepper::JudgeStepNeed(Need);
	TestFalse(TEXT("outside, the first tick: not yet"), Need.bStepNeeded);
	for (int32 Tick = 0; Tick < 4; ++Tick)
	{
		FSandboxStepper::JudgeStepNeed(Need);
	}
	TestTrue(TEXT("outside for decision_s: a step"), Need.bStepNeeded);
	// e^(sqrt(980 / 98) * 0.3) = e^0.949 = 2.582 times the margin.
	TestEqual(TEXT("where it lands"), Need.AtLandingCm, 5.0 * FMath::Exp(FMath::Sqrt(10.0) * 0.3), 1e-9);
	Need = Base;
	Need.MarginCm = -30.0;
	FSandboxStepper::JudgeStepNeed(Need);
	TestTrue(TEXT("beyond a step's reach: lost"), Need.LostS > 0.0);
	TestTrue(TEXT("and a step at once"), Need.bStepNeeded);
	Need = Base;
	Need.MarginCm = -30.0;
	Need.bCanStep = false;
	FSandboxStepper::JudgeStepNeed(Need);
	TestFalse(TEXT("its feet placed from outside: not at once"), Need.bStepNeeded);
	Need = Base;
	Need.MarginCm = -30.0;
	Need.bSwinging = true;
	Need.SwingLeftS = 0.05;
	FSandboxStepper::JudgeStepNeed(Need);
	TestEqual(TEXT("a step under way: it runs only for the rest of the swing, within reach"), Need.LostS, 0.0);
	Need = Base;
	Need.MarginCm = -1.0;
	Need.StepNeededS = 0.2;
	FSandboxStepper::JudgeStepNeed(Need);
	TestEqual(TEXT("back within recoverable_cm: the count starts over"), Need.StepNeededS, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGiveUpDecisionTest, "DictatorSandbox.Body.Decisions.GetUpGivenUp", DecisionTestFlags)
bool FSandboxGiveUpDecisionTest::RunTest(const FString& Parameters)
{
	// Decision 18: dragged by a hard pull, or by two hands the pelvis follows; one hand the body follows is no drag.
	TestTrue(TEXT("a hard pull"), FSandboxGetUp::IsDragged(1, 450.0, 0.0, 400.0, 0.3));
	TestFalse(TEXT("a soft pull, one hand, the pelvis following"), FSandboxGetUp::IsDragged(1, 200.0, 0.6, 400.0, 0.3));
	TestTrue(TEXT("two hands the pelvis follows"), FSandboxGetUp::IsDragged(2, 200.0, 0.6, 400.0, 0.3));
	TestFalse(TEXT("two hands, the pelvis still"), FSandboxGetUp::IsDragged(2, 200.0, 0.1, 400.0, 0.3));
	TestFalse(TEXT("two hands, the speed's rule off"), FSandboxGetUp::IsDragged(2, 200.0, 0.6, 400.0, 0.0));
	TestFalse(TEXT("no hold"), FSandboxGetUp::IsDragged(0, 900.0, 2.0, 400.0, 0.3));
	// A led get-up whose clip stood longer than stall_s ends, held down or for waiting; all its free waiting is bounded by wait_s.
	using EStallEnd = FSandboxGetUp::EStallEnd;
	TestTrue(TEXT("still within stall_s"), FSandboxGetUp::JudgeStall(1.0, 2.0, true, 1.0, 6.0) == EStallEnd::GoesOn);
	TestTrue(TEXT("stood long, held down"), FSandboxGetUp::JudgeStall(2.5, 2.0, true, 1.0, 6.0) == EStallEnd::HeldDown);
	TestTrue(TEXT("stood long, waiting"), FSandboxGetUp::JudgeStall(2.5, 2.0, false, 1.0, 6.0) == EStallEnd::Waited);
	TestTrue(TEXT("waited long in all"), FSandboxGetUp::JudgeStall(0.5, 2.0, false, 6.5, 6.0) == EStallEnd::Waited);
	TestTrue(TEXT("waited long in all, held down now: waited"), FSandboxGetUp::JudgeStall(0.5, 2.0, true, 6.5, 6.0) == EStallEnd::Waited);
	TestTrue(TEXT("no bound on the waiting"), FSandboxGetUp::JudgeStall(0.5, 2.0, false, 60.0, 0.0) == EStallEnd::GoesOn);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxLooksDecisionTest, "DictatorSandbox.Body.Decisions.Looks", DecisionTestFlags)
bool FSandboxLooksDecisionTest::RunTest(const FString& Parameters)
{
	// The watch of a lying body, after it has lain a moment.
	TestTrue(TEXT("lain long enough: it watches"), FSandboxLooks::WatchesLying(true, true, 2.0, 1.5, false));
	TestFalse(TEXT("not yet"), FSandboxLooks::WatchesLying(true, true, 1.0, 1.5, false));
	TestFalse(TEXT("posed from outside"), FSandboxLooks::WatchesLying(true, true, 2.0, 1.5, true));
	TestFalse(TEXT("standing"), FSandboxLooks::WatchesLying(true, false, 2.0, 1.5, false));
	TestFalse(TEXT("the switch off"), FSandboxLooks::WatchesLying(false, true, 2.0, 1.5, false));
	// Held: at the hand, then at whose it is, by turns.
	TestTrue(TEXT("first at the hand"), FSandboxLooks::HoldLookAtHand(0.0, 1.5, 1.0));
	TestFalse(TEXT("then away"), FSandboxLooks::HoldLookAtHand(1.8, 1.5, 1.0));
	TestTrue(TEXT("then at the hand again"), FSandboxLooks::HoldLookAtHand(2.6, 1.5, 1.0));
	// On its front: the face turned to a side, kept once turned.
	TestTrue(TEXT("face down"), FSandboxLooks::IsProne(-0.9, false));
	TestFalse(TEXT("on its side, not turned"), FSandboxLooks::IsProne(-0.5, false));
	TestTrue(TEXT("on its side, turned: kept"), FSandboxLooks::IsProne(-0.5, true));
	TestFalse(TEXT("past the keep"), FSandboxLooks::IsProne(-0.4, true));
	TestEqual(TEXT("a head turned left keeps the left"), FSandboxLooks::ProneSideKept(5.0), 1);
	TestEqual(TEXT("one turned right the right"), FSandboxLooks::ProneSideKept(-5.0), -1);
	TestEqual(TEXT("one ahead draws"), FSandboxLooks::ProneSideKept(1.0), 0);
	TestEqual(TEXT("a step toward the goal"), FSandboxLooks::ProneTurnStep(0.0, 40.0, 0.5), 0.5);
	TestEqual(TEXT("the last of it"), FSandboxLooks::ProneTurnStep(39.8, 40.0, 0.5), 40.0);
	TestEqual(TEXT("back toward a goal on the other side"), FSandboxLooks::ProneTurnStep(10.0, -40.0, 0.5), 9.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxShareEaseTest, "DictatorSandbox.Body.Decisions.ShareEase", DecisionTestFlags)
bool FSandboxShareEaseTest::RunTest(const FString& Parameters)
{
	// The shares the behaviours bring their muscles and poses in and out by: over their time, at once with none, within 0 to 1.
	using namespace SandboxBodyShared;
	TestEqual(TEXT("a tenth of half a second"), ShareStep(0.5, 0.05), 0.1, 1e-12);
	TestEqual(TEXT("no time: all at once"), ShareStep(0.0, 0.05), 1.0);
	TestEqual(TEXT("up toward a goal of 1"), EaseShare(0.5, 1.0, 0.5, 0.05), 0.6, 1e-12);
	TestEqual(TEXT("not past 1"), EaseShare(0.95, 1.0, 0.5, 0.05), 1.0);
	TestEqual(TEXT("down toward a goal of 0"), EaseShare(0.5, 0.0, 0.5, 0.05), 0.4, 1e-12);
	TestEqual(TEXT("not past 0"), EaseShare(0.05, 0.0, 0.0, 0.05), 0.0);
	TestEqual(TEXT("in"), EaseShareIn(0.5, true, 0.5, 0.05), 0.6, 1e-12);
	TestEqual(TEXT("out"), EaseShareIn(0.5, false, 0.5, 0.05), 0.4, 1e-12);
	TestEqual(TEXT("in, within 1"), EaseShareIn(1.0, true, 0.5, 0.05), 1.0);
	TestEqual(TEXT("out, within 0"), EaseShareIn(0.0, false, 0.5, 0.05), 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxKnockdownFaceDecisionTest, "DictatorSandbox.Body.Decisions.KnockdownFace", DecisionTestFlags)
bool FSandboxKnockdownFaceDecisionTest::RunTest(const FString& Parameters)
{
	// L3, C44: a knockdown's hold of the face waits a while for the body to lie; given up when no palm can come to the face.
	TestFalse(TEXT("waiting"), FSandboxKnockdownFace::PendingLapses(true, 0.5, 2.0, false, false));
	TestTrue(TEXT("waited too long"), FSandboxKnockdownFace::PendingLapses(true, 2.5, 2.0, false, false));
	TestTrue(TEXT("getting up"), FSandboxKnockdownFace::PendingLapses(true, 0.5, 2.0, true, false));
	TestTrue(TEXT("upright"), FSandboxKnockdownFace::PendingLapses(true, 0.5, 2.0, false, true));
	TestTrue(TEXT("the switch off"), FSandboxKnockdownFace::PendingLapses(false, 0.5, 2.0, false, false));
	TestFalse(TEXT("a palm came near"), FSandboxKnockdownFace::PalmsNeverCame(3.0, 8.0, 5.0, 1.0, 5.0, 2.0));
	TestTrue(TEXT("none nearer for give_up_s"), FSandboxKnockdownFace::PalmsNeverCame(20.0, 8.0, 1.2, 1.0, 1.2, 2.0));
	TestTrue(TEXT("the time to arrive over"), FSandboxKnockdownFace::PalmsNeverCame(20.0, 8.0, 0.1, 1.0, 2.1, 2.0));
	TestFalse(TEXT("still coming"), FSandboxKnockdownFace::PalmsNeverCame(20.0, 8.0, 0.1, 1.0, 0.5, 2.0));
	TestFalse(TEXT("both bounds off"), FSandboxKnockdownFace::PalmsNeverCame(20.0, 8.0, 9.0, 0.0, 9.0, 0.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxHurtTrunkDecisionTest, "DictatorSandbox.Body.Decisions.HurtTrunk", DecisionTestFlags)
bool FSandboxHurtTrunkDecisionTest::RunTest(const FString& Parameters)
{
	// Audit 10 and decision 517: one try a hit, a hand to the struck trunk after a delay, within a while of the blow.
	TestFalse(TEXT("a fresh blow"), FSandboxHurtTrunk::TryLapses(true, 0.2, 1.5, false, false));
	TestTrue(TEXT("no hand may go"), FSandboxHurtTrunk::TryLapses(false, 0.2, 1.5, false, false));
	TestTrue(TEXT("the blow too old"), FSandboxHurtTrunk::TryLapses(true, 1.6, 1.5, false, false));
	TestTrue(TEXT("lying and held"), FSandboxHurtTrunk::TryLapses(true, 0.2, 1.5, true, true));
	TestFalse(TEXT("standing and held: it waits"), FSandboxHurtTrunk::TryLapses(true, 0.2, 1.5, false, true));
	TestTrue(TEXT("past the delay, free"), FSandboxHurtTrunk::TryNow(true, 0.5, 0.3, false));
	TestFalse(TEXT("before the delay"), FSandboxHurtTrunk::TryNow(true, 0.2, 0.3, false));
	TestFalse(TEXT("the arms busy"), FSandboxHurtTrunk::TryNow(true, 0.5, 0.3, true));
	TestFalse(TEXT("not in its state"), FSandboxHurtTrunk::TryNow(false, 0.5, 0.3, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxPalmHandDecisionTest, "DictatorSandbox.Body.Decisions.PalmHand", DecisionTestFlags)
bool FSandboxPalmHandDecisionTest::RunTest(const FString& Parameters)
{
	// An arm free for a palm, and the held place's hand: the nearer shoulder's of the free arms.
	using SandboxBodyShared::IsArmFreeForPalm;
	TestTrue(TEXT("free"), IsArmFreeForPalm(true, false, true, false, false, false));
	TestFalse(TEXT("no shoulder"), IsArmFreeForPalm(false, false, true, false, false, false));
	TestFalse(TEXT("the arm held"), IsArmFreeForPalm(true, true, true, false, false, false));
	TestFalse(TEXT("the hand busy"), IsArmFreeForPalm(true, false, false, false, false, false));
	TestFalse(TEXT("the guard's arm"), IsArmFreeForPalm(true, false, true, true, false, false));
	TestFalse(TEXT("a palm on"), IsArmFreeForPalm(true, false, true, false, true, false));
	TestFalse(TEXT("a palm let go"), IsArmFreeForPalm(true, false, true, false, false, true));
	const bool Both[2] = { true, true };
	const bool LeftOnly[2] = { true, false };
	const bool Neither[2] = { false, false };
	const double RightNearer[2] = { 900.0, 400.0 };
	const double Tie[2] = { 400.0, 400.0 };
	TestEqual(TEXT("the nearer shoulder's"), FSandboxHoldHand::ChooseHand(Both, RightNearer), 1);
	TestEqual(TEXT("the free one, though farther"), FSandboxHoldHand::ChooseHand(LeftOnly, RightNearer), 0);
	TestEqual(TEXT("as near: the left"), FSandboxHoldHand::ChooseHand(Both, Tie), 0);
	TestEqual(TEXT("neither free"), FSandboxHoldHand::ChooseHand(Neither, RightNearer), -1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxOfferDecisionTest, "DictatorSandbox.Body.Decisions.Offer", DecisionTestFlags)
bool FSandboxOfferDecisionTest::RunTest(const FString& Parameters)
{
	// R10, step 8: a hand offered goes on while the body lies, until its time is up; a hit or a switch ends it first.
	using EEnd = FSandboxOffer::EEnd;
	TestTrue(TEXT("lying, in time"), FSandboxOffer::JudgeEnd(true, false, true, false, false, false) == EEnd::GoesOn);
	TestTrue(TEXT("its time up"), FSandboxOffer::JudgeEnd(true, false, true, false, false, true) == EEnd::NotTaken);
	TestTrue(TEXT("its time not counted before it lies"), FSandboxOffer::JudgeEnd(true, false, false, true, true, true) == EEnd::GoesOn);
	TestTrue(TEXT("up and not on its way down"), FSandboxOffer::JudgeEnd(true, false, false, false, false, false) == EEnd::NotLying);
	TestTrue(TEXT("a hit's new cover"), FSandboxOffer::JudgeEnd(true, true, true, false, false, true) == EEnd::Hit);
	TestTrue(TEXT("switched off, first"), FSandboxOffer::JudgeEnd(false, true, false, false, false, true) == EEnd::SwitchedOff);
	TestTrue(TEXT("reacted"), FSandboxOffer::HasReacted(0.6, 0.5, false, false, false));
	TestFalse(TEXT("too soon"), FSandboxOffer::HasReacted(0.3, 0.5, false, false, false));
	TestFalse(TEXT("not lying yet"), FSandboxOffer::HasReacted(0.6, 0.5, true, false, false));
	TestFalse(TEXT("a cover holds it"), FSandboxOffer::HasReacted(0.6, 0.5, false, true, false));
	TestFalse(TEXT("a leg waits to be covered"), FSandboxOffer::HasReacted(0.6, 0.5, false, false, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStruggleDecisionTest, "DictatorSandbox.Body.Decisions.Struggle", DecisionTestFlags)
bool FSandboxStruggleDecisionTest::RunTest(const FString& Parameters)
{
	// Decisions 18 and 44: two hands that pull a lying body hard enough, for a reaction's time, drag it.
	TestTrue(TEXT("two hands, hard enough"), FSandboxStruggle::PullsLying(true, 2, 250.0, 200.0));
	TestFalse(TEXT("one hand"), FSandboxStruggle::PullsLying(true, 1, 500.0, 200.0));
	TestFalse(TEXT("too soft"), FSandboxStruggle::PullsLying(true, 2, 150.0, 200.0));
	TestFalse(TEXT("standing"), FSandboxStruggle::PullsLying(false, 2, 250.0, 200.0));
	TestTrue(TEXT("pulled for a reaction"), FSandboxStruggle::IsDraggedLying(true, true, 0.25, 0.25));
	TestFalse(TEXT("not yet"), FSandboxStruggle::IsDraggedLying(true, true, 0.1, 0.25));
	TestFalse(TEXT("the switch off"), FSandboxStruggle::IsDraggedLying(false, true, 1.0, 0.25));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxArmsDownDecisionTest, "DictatorSandbox.Body.Decisions.ArmsDownAndPull", DecisionTestFlags)
bool FSandboxArmsDownDecisionTest::RunTest(const FString& Parameters)
{
	// On its back, with a keep once on it.
	TestTrue(TEXT("face up"), SandboxBodyShared::IsOnBack(0.9, false));
	TestFalse(TEXT("tilted, not yet on it"), SandboxBodyShared::IsOnBack(0.45, false));
	TestTrue(TEXT("tilted, on it already: kept"), SandboxBodyShared::IsOnBack(0.45, true));
	TestFalse(TEXT("turned off it"), SandboxBodyShared::IsOnBack(0.2, true));
	// Decision 486: the arms let down on its back, the arms free; kept into a get-up.
	TestTrue(TEXT("lying on its back, the arms free"), FSandboxSupineArms::ArmsDown(true, true, false, true, 0.9, false));
	TestFalse(TEXT("the arms another's"), FSandboxSupineArms::ArmsDown(true, true, false, false, 0.9, false));
	TestFalse(TEXT("on its side"), FSandboxSupineArms::ArmsDown(true, true, false, true, 0.2, false));
	TestTrue(TEXT("getting up from it"), FSandboxSupineArms::ArmsDown(true, false, true, true, 0.0, true));
	TestFalse(TEXT("getting up, not from it"), FSandboxSupineArms::ArmsDown(true, false, true, true, 0.9, false));
	TestFalse(TEXT("the switch off"), FSandboxSupineArms::ArmsDown(false, true, false, true, 0.9, true));
	// Audit 10 (life.arm_pull): a pull of the held arm begins when due on a body that stands, against a hand that holds.
	TestTrue(TEXT("due, standing, held softly"), FSandboxArmPull::PullBegins(false, true, true, 40.0, 60.0));
	TestFalse(TEXT("pulling already"), FSandboxArmPull::PullBegins(true, true, true, 40.0, 60.0));
	TestFalse(TEXT("not due"), FSandboxArmPull::PullBegins(false, false, true, 40.0, 60.0));
	TestFalse(TEXT("staggering"), FSandboxArmPull::PullBegins(false, true, false, 40.0, 60.0));
	TestFalse(TEXT("the hand pulls"), FSandboxArmPull::PullBegins(false, true, true, 90.0, 60.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStirVaryDecisionTest, "DictatorSandbox.Body.Decisions.StirAndVary", DecisionTestFlags)
bool FSandboxStirVaryDecisionTest::RunTest(const FString& Parameters)
{
	// Audit 10 (life.stir): the stir fades in a straight line; a rise adds to it, or brings it to at least the amount.
	TestEqual(TEXT("all of it at the rise"), FSandboxStir::Left(0.6, 0.0, 6.0), 0.6);
	TestEqual(TEXT("half way"), FSandboxStir::Left(0.6, 3.0, 6.0), 0.3, 1e-12);
	TestEqual(TEXT("gone"), FSandboxStir::Left(0.6, 7.0, 6.0), 0.0);
	TestEqual(TEXT("added"), FSandboxStir::Raised(0.3, 0.4, false), 0.7, 1e-12);
	TestEqual(TEXT("added, to at most 1"), FSandboxStir::Raised(0.8, 0.4, false), 1.0);
	TestEqual(TEXT("at least the amount"), FSandboxStir::Raised(0.3, 0.5, true), 0.5);
	TestEqual(TEXT("at least: more left stays"), FSandboxStir::Raised(0.7, 0.5, true), 0.7);
	TestEqual(TEXT("the breath at rest"), FSandboxStir::BreathPerMin(14.0, 30.0, 0.0), 14.0);
	TestEqual(TEXT("the breath stirred"), FSandboxStir::BreathPerMin(14.0, 30.0, 0.5), 22.0);
	// Audit 10 (life.vary): factors around 1 by their spread; the arms' come in over a moment.
	TestEqual(TEXT("the middle draw: 1"), FSandboxVary::Around(0.2, 0.5), 1.0);
	TestEqual(TEXT("the lowest"), FSandboxVary::Around(0.2, 0.0), 0.8, 1e-12);
	TestEqual(TEXT("the highest"), FSandboxVary::Around(0.2, 1.0), 1.2, 1e-12);
	TestEqual(TEXT("at once without a time"), FSandboxVary::FollowShare(0.0, 0.01), 1.0);
	TestEqual(TEXT("a share over its time"), FSandboxVary::FollowShare(0.5, 0.5), 1.0 - FMath::Exp(-1.0), 1e-12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxIdleLookDecisionTest, "DictatorSandbox.Body.Decisions.IdleLookAndArmSwing", DecisionTestFlags)
bool FSandboxIdleLookDecisionTest::RunTest(const FString& Parameters)
{
	// Audit 10 (life.idle_look): a look about ends by anything that happens; its angles and time from three draws.
	TestFalse(TEXT("calm, in time"), FSandboxIdleLife::LookEnds(true, true, false, false, false));
	TestTrue(TEXT("no longer calm"), FSandboxIdleLife::LookEnds(true, false, false, false, false));
	TestTrue(TEXT("a blow's look due"), FSandboxIdleLife::LookEnds(true, true, false, true, false));
	TestTrue(TEXT("its time up"), FSandboxIdleLife::LookEnds(true, true, false, false, true));
	double Yaw = 0.0;
	double Pitch = 0.0;
	double ForS = 0.0;
	FSandboxIdleLife::LookFromDraws(1.0, 0.0, 0.0, 30.0, 12.0, 2.0, Yaw, Pitch, ForS);
	TestEqual(TEXT("all the way to the left"), Yaw, 30.0, 1e-9);
	TestEqual(TEXT("all the way down"), Pitch, -12.0, 1e-9);
	TestEqual(TEXT("the shortest look"), ForS, 1.2, 1e-9);
	FSandboxIdleLife::LookFromDraws(0.5, 1.0, 1.0, 30.0, 12.0, 2.0, Yaw, Pitch, ForS);
	TestEqual(TEXT("the middle draw: a third of the range, to the left"), Yaw, 10.0, 1e-9);
	TestEqual(TEXT("a third up"), Pitch, 4.0, 1e-9);
	TestEqual(TEXT("the longest look"), ForS, 2.8, 1e-9);
	FSandboxIdleLife::LookFromDraws(0.25, 0.5, 0.5, 30.0, 12.0, 2.0, Yaw, Pitch, ForS);
	TestTrue(TEXT("to the right, never under a third"), Yaw < -10.0 + 1e-9);
	// Audit 10 (life.arm_swing): the stepping side's arm less, the other more.
	TestEqual(TEXT("the stepping side"), FSandboxArmSwing::SwingGoal(0.3, true), 0.7, 1e-12);
	TestEqual(TEXT("the other"), FSandboxArmSwing::SwingGoal(0.3, false), 1.3, 1e-12);
	TestEqual(TEXT("no swing"), FSandboxArmSwing::SwingGoal(0.0, true), 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxProneLegsHeldArmTest, "DictatorSandbox.Body.Decisions.ProneLegsAndHeldArm", DecisionTestFlags)
bool FSandboxProneLegsHeldArmTest::RunTest(const FString& Parameters)
{
	// life.prone_legs: on its front, lying, or falling with the switch at 1; kept further once down.
	TestTrue(TEXT("lying face down"), FSandboxProneLegs::LegsDown(1.0, false, true, -0.9, false));
	TestTrue(TEXT("falling face down, at 1"), FSandboxProneLegs::LegsDown(1.0, true, false, -0.9, false));
	TestFalse(TEXT("falling face down, at 2"), FSandboxProneLegs::LegsDown(2.0, true, false, -0.9, false));
	TestTrue(TEXT("lying, at 2"), FSandboxProneLegs::LegsDown(2.0, false, true, -0.9, false));
	TestFalse(TEXT("on its side"), FSandboxProneLegs::LegsDown(1.0, false, true, -0.5, false));
	TestTrue(TEXT("on its side, down already: kept"), FSandboxProneLegs::LegsDown(1.0, false, true, -0.5, true));
	TestFalse(TEXT("the switch off"), FSandboxProneLegs::LegsDown(0.0, false, true, -0.9, true));
	// getup.arm_answer: a held arm yields or is pulled in, by the mode.
	TestEqual(TEXT("not held"), FSandboxHeldArms::JudgeAnswer(false, 1, false, true), 0);
	TestEqual(TEXT("the switch at 0"), FSandboxHeldArms::JudgeAnswer(true, 0, false, true), 0);
	TestEqual(TEXT("led by a pull walk: yields"), FSandboxHeldArms::JudgeAnswer(true, 3, true, true), 1);
	TestEqual(TEXT("mode 2 yields"), FSandboxHeldArms::JudgeAnswer(true, 2, false, true), 1);
	TestEqual(TEXT("mode 3 pulls in"), FSandboxHeldArms::JudgeAnswer(true, 3, false, false), 2);
	TestEqual(TEXT("mode 1, braced: pulls in"), FSandboxHeldArms::JudgeAnswer(true, 1, false, true), 2);
	TestEqual(TEXT("mode 1, not braced: yields"), FSandboxHeldArms::JudgeAnswer(true, 1, false, false), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCarryHitDecisionTest, "DictatorSandbox.Body.Decisions.CarryTakenByHit", DecisionTestFlags)
bool FSandboxCarryHitDecisionTest::RunTest(const FString& Parameters)
{
	// Decisions 20 and 34: a hit takes the world's pull in proportion to its impulse, all of it at carry_yield_ns, the rest owed.
	TestEqual(TEXT("a small hit takes a share"), FSandboxCarryAim::HitFreeAfter(1.0, 20.0, 80.0), 0.75);
	TestEqual(TEXT("a hit of yield_ns takes all of it"), FSandboxCarryAim::HitFreeAfter(1.0, 80.0, 80.0), 0.0);
	TestEqual(TEXT("a blow of 200 owes 1.5 shares"), FSandboxCarryAim::HitFreeAfter(1.0, 200.0, 80.0), -1.5);
	TestEqual(TEXT("at most ten owed"), FSandboxCarryAim::HitFreeAfter(1.0, 5000.0, 80.0), -10.0);
	// L4: the struck part let go whole from hit_frees_full_ns.
	TestEqual(TEXT("a light touch keeps most"), FSandboxCarryAim::KeptOfStruck(5.0, 20.0), 0.75);
	TestEqual(TEXT("a full hit keeps none"), FSandboxCarryAim::KeptOfStruck(30.0, 20.0), 0.0);
	TestEqual(TEXT("no full figure: none kept"), FSandboxCarryAim::KeptOfStruck(1.0, 0.0), 0.0);
	// The struck body and its neighbours in the carry's tree: pelvis 0, spine 1 and 2, neck 3, head 4, an upper arm 5 on spine 2.
	const TArray<int32> Parents = { INDEX_NONE, 0, 1, 2, 3, 2 };
	TArray<bool, TInlineAllocator<32>> Freed;
	FSandboxCarryAim::SpreadFreed(Parents, 6, 4, 0, Freed);
	TestTrue(TEXT("no links: the head alone"), Freed[4] && !Freed[3] && !Freed[5]);
	FSandboxCarryAim::SpreadFreed(Parents, 6, 4, 1, Freed);
	TestTrue(TEXT("one link: and the neck"), Freed[4] && Freed[3] && !Freed[2]);
	FSandboxCarryAim::SpreadFreed(Parents, 6, 4, 2, Freed);
	TestTrue(TEXT("two: and the upper spine, not yet the arm"), Freed[2] && !Freed[5] && !Freed[1]);
	FSandboxCarryAim::SpreadFreed(Parents, 6, 4, 3, Freed);
	TestTrue(TEXT("three: the arm and the lower spine, not the pelvis"), Freed[5] && Freed[1] && !Freed[0]);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxPullWalkFallWaysTest, "DictatorSandbox.Body.Decisions.PullWalkPaceAndFallWays", DecisionTestFlags)
bool FSandboxPullWalkFallWaysTest::RunTest(const FString& Parameters)
{
	// R4 (balance.pull_walk): how taut the pull is, and the walk's pace by the hand's speed and that.
	TestEqual(TEXT("slack"), FSandboxPullWalk::TautShare(20.0, 40.0, 120.0), 0.0);
	TestEqual(TEXT("half taut"), FSandboxPullWalk::TautShare(80.0, 40.0, 120.0), 0.5);
	TestEqual(TEXT("taut"), FSandboxPullWalk::TautShare(200.0, 40.0, 120.0), 1.0);
	TestEqual(TEXT("no span: all at taut_n"), FSandboxPullWalk::TautShare(40.0, 40.0, 40.0), 1.0);
	TestEqual(TEXT("no span: none under it"), FSandboxPullWalk::TautShare(39.0, 40.0, 40.0), 0.0);
	TestEqual(TEXT("the hand at the clip's speed"), FSandboxPullWalk::WalkRate(120.0, 1.2, 0.3, 0.0, 0.4, 1.6), 1.0, 1e-12);
	TestEqual(TEXT("and a taut pull hurries it"), FSandboxPullWalk::WalkRate(120.0, 1.2, 0.3, 1.0, 0.4, 1.6), 1.3, 1e-12);
	TestEqual(TEXT("a still hand: the least pace"), FSandboxPullWalk::WalkRate(0.0, 1.2, 0.3, 0.0, 0.4, 1.6), 0.4);
	TestEqual(TEXT("a fast hand: the most"), FSandboxPullWalk::WalkRate(500.0, 1.2, 0.3, 1.0, 0.4, 1.6), 1.6);
	// The fall's way as weights of the body's four ways.
	const FVector Forward(0.0, 1.0, 0.0);
	double Weights[4];
	TestTrue(TEXT("a way"), FSandboxFallBlend::WaysOf(FVector2D(0.0, 1.0), Forward, Weights));
	TestEqual(TEXT("straight ahead: all forward"), Weights[0], 1.0);
	FSandboxFallBlend::WaysOf(FVector2D(1.0, -1.0), Forward, Weights);
	TestEqual(TEXT("back and to a side: half back"), Weights[1], 0.5, 1e-12);
	TestEqual(TEXT("and half to its left, (y, -x) of its forward"), Weights[2], 0.5, 1e-12);
	TestEqual(TEXT("summing to 1"), Weights[0] + Weights[1] + Weights[2] + Weights[3], 1.0, 1e-12);
	TestFalse(TEXT("no way"), FSandboxFallBlend::WaysOf(FVector2D::ZeroVector, Forward, Weights));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBraceLeanTest, "DictatorSandbox.Body.Decisions.BraceAndLean", DecisionTestFlags)
bool FSandboxBraceLeanTest::RunTest(const FString& Parameters)
{
	// N5: the brace when a seen blow's reaction is due, and what followed it.
	TestTrue(TEXT("no hit since the threat: it braces"), FSandboxPerception::Braces(1.0, 2.0, true, false, true));
	TestFalse(TEXT("hit since: too late"), FSandboxPerception::Braces(2.1, 2.0, true, false, true));
	TestFalse(TEXT("not upright"), FSandboxPerception::Braces(1.0, 2.0, false, false, true));
	TestFalse(TEXT("getting up"), FSandboxPerception::Braces(1.0, 2.0, true, true, true));
	TestFalse(TEXT("the last one not judged"), FSandboxPerception::Braces(1.0, 2.0, true, false, false));
	using EFollowed = FSandboxPerception::EFollowed;
	TestTrue(TEXT("a contact after the brace"), FSandboxPerception::Followed(3.2, 3.0, 3.3) == EFollowed::Contact);
	TestTrue(TEXT("nothing yet"), FSandboxPerception::Followed(1.0, 3.0, 3.5) == EFollowed::NotYet);
	TestTrue(TEXT("nothing within a second"), FSandboxPerception::Followed(1.0, 3.0, 4.1) == EFollowed::FalseAlarm);
	// The lean into a held push: toward the force, less when led, within its most.
	const FVector2D Lean = FSandboxStrategies::LeanInto(FVector2D(-3000.0, 0.0), 600.0, false, 0.5, 8.0);
	TestEqual(TEXT("F h over m g"), Lean.X, 5.0, 1e-12);
	TestEqual(TEXT("led: half of it"), FSandboxStrategies::LeanInto(FVector2D(-3000.0, 0.0), 600.0, true, 0.5, 8.0).X, 2.5, 1e-12);
	TestEqual(TEXT("at most lean_max_cm"), FSandboxStrategies::LeanInto(FVector2D(0.0, -9000.0), 600.0, false, 0.5, 8.0).Y, 8.0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFollowHeadLevelTest, "DictatorSandbox.Body.Decisions.FollowAndHeadLevel", DecisionTestFlags)
bool FSandboxFollowHeadLevelTest::RunTest(const FString& Parameters)
{
	// L2 (balance.follow_step): a follow due lapses after a second or when the body is not its own to step; it is taken once ready.
	TestFalse(TEXT("due, upright, free"), FSandboxRegroup::FollowLapses(true, true, false, 5.5, 5.0, false));
	TestTrue(TEXT("due over a second ago"), FSandboxRegroup::FollowLapses(true, true, false, 6.1, 5.0, false));
	TestTrue(TEXT("a foot placed from outside"), FSandboxRegroup::FollowLapses(true, true, true, 5.5, 5.0, false));
	TestTrue(TEXT("only needed steps now"), FSandboxRegroup::FollowLapses(true, true, false, 5.5, 5.0, true));
	TestTrue(TEXT("down"), FSandboxRegroup::FollowLapses(true, false, false, 5.5, 5.0, false));
	TestTrue(TEXT("ready: staggering on both feet, nothing under way"), FSandboxRegroup::FollowReady(5.1, 5.0, true, false, false, false, true, 300.0, 250.0));
	TestFalse(TEXT("not yet due"), FSandboxRegroup::FollowReady(4.9, 5.0, true, false, false, false, true, 300.0, 250.0));
	TestFalse(TEXT("a step under way"), FSandboxRegroup::FollowReady(5.1, 5.0, true, true, false, false, true, 300.0, 250.0));
	TestFalse(TEXT("one foot off the floor"), FSandboxRegroup::FollowReady(5.1, 5.0, true, false, false, false, true, 550.0, 0.0));
	TestFalse(TEXT("standing again"), FSandboxRegroup::FollowReady(5.1, 5.0, false, false, false, false, true, 300.0, 250.0));
	// Audit 10 (life.head_level): the head kept level on its feet, let go slowly on them and at once off them.
	TestTrue(TEXT("on its feet, free"), FSandboxHeadLevel::Levels(1.0, true, false, true, true, false, false));
	TestFalse(TEXT("a guard up"), FSandboxHeadLevel::Levels(1.0, true, false, true, true, true, false));
	TestFalse(TEXT("pushed"), FSandboxHeadLevel::Levels(1.0, true, false, true, true, false, true));
	TestFalse(TEXT("off its feet"), FSandboxHeadLevel::Levels(1.0, false, false, true, true, false, false));
	TestEqual(TEXT("in"), FSandboxHeadLevel::EaseS(true, true, 0.4, 0.1), 0.4);
	TestEqual(TEXT("out on its feet: as slowly"), FSandboxHeadLevel::EaseS(false, true, 0.4, 0.1), 0.4);
	TestEqual(TEXT("out off them: at its own pace"), FSandboxHeadLevel::EaseS(false, false, 0.4, 0.1), 0.1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFallStepAimTest, "DictatorSandbox.Body.Decisions.FallStepAndAim", DecisionTestFlags)
bool FSandboxFallStepAimTest::RunTest(const FString& Parameters)
{
	// Audit 10 (life.fall_step): the step that fails, for a fall from the feet only; let go as the body lies or is taken.
	TestTrue(TEXT("a fall from its feet"), FSandboxFall::FallStepBegins(true, 2.0, true, false, false, false));
	TestFalse(TEXT("laid down by the run"), FSandboxFall::FallStepBegins(true, 0.0, true, false, false, false));
	TestFalse(TEXT("not from its feet"), FSandboxFall::FallStepBegins(true, 2.0, false, false, false, false));
	TestFalse(TEXT("held up"), FSandboxFall::FallStepBegins(true, 2.0, true, true, false, false));
	TestFalse(TEXT("the switch off"), FSandboxFall::FallStepBegins(false, 2.0, true, false, false, false));
	TestFalse(TEXT("still falling"), FSandboxFall::FallStepEnds(true, false, false, false));
	TestTrue(TEXT("lying"), FSandboxFall::FallStepEnds(false, false, false, false));
	TestTrue(TEXT("covered"), FSandboxFall::FallStepEnds(true, true, false, false));
	TestEqual(TEXT("in"), SandboxBodyShared::EaseShareInOut(0.5, true, 0.5, 0.25, 0.05), 0.6, 1e-12);
	TestEqual(TEXT("out at its own pace"), SandboxBodyShared::EaseShareInOut(0.5, false, 0.5, 0.25, 0.05), 0.3, 1e-12);
	// fall.aim: the reach for the floor, the way the body goes down.
	TestTrue(TEXT("falling forward"), FSandboxFallAim::Wants(true, true, false, -1.0, true, false, false));
	TestFalse(TEXT("falling back, no reach back"), FSandboxFallAim::Wants(true, true, false, -1.0, true, false, true));
	TestTrue(TEXT("falling back with it"), FSandboxFallAim::Wants(true, true, false, -1.0, true, true, true));
	TestFalse(TEXT("the trunk down"), FSandboxFallAim::Wants(true, true, false, 3.0, true, false, false));
	FVector2D Way;
	TestTrue(TEXT("tilted forward"), FSandboxFallAim::WayOf(FVector(0.0, 0.2, 0.98), FVector::ZeroVector, Way));
	TestEqual(TEXT("its way: forward"), Way.Y, 1.0, 1e-12);
	FSandboxFallAim::WayOf(FVector(0.0, 0.0, 1.0), FVector(100.0, 0.0, -50.0), Way);
	TestEqual(TEXT("upright and moving: the way it moves"), Way.X, 1.0, 1e-12);
	TestFalse(TEXT("upright and still: no way"), FSandboxFallAim::WayOf(FVector(0.0, 0.0, 1.0), FVector::ZeroVector, Way));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxPalmsDecisionTest, "DictatorSandbox.Body.Decisions.BellyCoverAndTablePalms", DecisionTestFlags)
bool FSandboxPalmsDecisionTest::RunTest(const FString& Parameters)
{
	// behaviour.belly_hold: while doubled over, upright, the arms free of a guard and the face.
	TestTrue(TEXT("doubled over"), FSandboxBellyHold::Holds(true, true, false, false, false, false, true));
	TestFalse(TEXT("no longer doubled"), FSandboxBellyHold::Holds(true, true, false, false, false, false, false));
	TestFalse(TEXT("a guard up"), FSandboxBellyHold::Holds(true, true, false, false, true, false, true));
	TestFalse(TEXT("a hand on the face"), FSandboxBellyHold::Holds(true, true, false, false, false, true, true));
	TestFalse(TEXT("down"), FSandboxBellyHold::Holds(true, false, false, false, false, false, true));
	// L3, C43: palms over a lying body's cover of the struck place.
	TestTrue(TEXT("the trunk covered, lying"), FSandboxCoverPalms::Covering(true, true, true, true, false, false, true));
	TestFalse(TEXT("the head, without its palms"), FSandboxCoverPalms::Covering(true, true, true, true, true, false, true));
	TestTrue(TEXT("the head, with them"), FSandboxCoverPalms::Covering(true, true, true, true, true, true, true));
	TestFalse(TEXT("the cover over"), FSandboxCoverPalms::Covering(true, true, false, true, false, false, true));
	TestFalse(TEXT("standing"), FSandboxCoverPalms::Covering(true, true, true, true, false, false, false));
	TestFalse(TEXT("wanted still"), FSandboxCoverPalms::WantLapses(false, false, false, false, false, true));
	TestTrue(TEXT("the cover over: wanted no longer"), FSandboxCoverPalms::WantLapses(true, false, false, false, false, true));
	TestTrue(TEXT("getting up"), FSandboxCoverPalms::WantLapses(false, true, false, false, false, true));
	TestTrue(TEXT("no struck body"), FSandboxCoverPalms::WantLapses(false, false, false, false, false, false));
	// getup.table_palm_*: the palming arm weak on its way, strong once on the table, by its placement's weight.
	TestEqual(TEXT("on its way"), FSandboxTablePalms::PalmArmStrength(5.0, -1.0, 0.3, 0.4, 2.0, 1.0), 0.4);
	TestEqual(TEXT("just on"), FSandboxTablePalms::PalmArmStrength(5.0, 5.0, 0.3, 0.4, 2.0, 1.0), 0.4, 1e-12);
	TestEqual(TEXT("on for its time"), FSandboxTablePalms::PalmArmStrength(5.3, 5.0, 0.3, 0.4, 2.0, 1.0), 2.0, 1e-9);
	TestEqual(TEXT("on, no time: at once"), FSandboxTablePalms::PalmArmStrength(5.0, 5.0, 0.0, 0.4, 2.0, 1.0), 2.0);
	TestEqual(TEXT("half its weight"), FSandboxTablePalms::PalmArmStrength(5.3, 5.0, 0.3, 0.4, 2.0, 0.5), 1.5, 1e-9);
	TestEqual(TEXT("no weight: its own"), FSandboxTablePalms::PalmArmStrength(5.3, 5.0, 0.3, 0.4, 2.0, 0.0), 1.0);
	return true;
}

#endif
