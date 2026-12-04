#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxFaceLayers.h"
#include "SandboxFaceReact.h"

namespace
{
	const EAutomationTestFlags FaceReactTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FSandboxFaceReactTuning ReactTuning(double Share)
	{
		FSandboxFaceReactTuning Tuning;
		Tuning.React = Share;
		Tuning.PainFromNs = 10.0;
		Tuning.PainFullNs = 90.0;
		Tuning.PainLeast = 0.4;
		Tuning.PainHoldS = 1.0;
		Tuning.PainFadeS = 0.8;
		Tuning.BlowShutS = 0.25;
		Tuning.WinceS = 0.6;
		Tuning.Effort = 0.7;
		return Tuning;
	}

	/** The asks of one Advance as "layer:name:share", joined by spaces. */
	FString Asked(FSandboxFaceReact& React, double TimeS, TArray<FSandboxFaceReact::FAsk>* OutAsks = nullptr)
	{
		TArray<FSandboxFaceReact::FAsk> Asks;
		React.Advance(TimeS, Asks);
		TArray<FString> Said;
		for (const FSandboxFaceReact::FAsk& Ask : Asks)
		{
			Said.Add(FString::Printf(TEXT("%s:%s:%.2f"), *Ask.Layer, *Ask.Name, Ask.Share));
		}
		if (OutAsks)
		{
			*OutAsks = Asks;
		}
		return FString::Join(Said, TEXT(" "));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFaceReactTest, "DictatorSandbox.Scenario.Face.ReactsToBody", FaceReactTestFlags)

bool FSandboxFaceReactTest::RunTest(const FString& Parameters)
{
	FSandboxFaceReact Off;
	Off.Reset(ReactTuning(0.0));
	Off.TellHit(1.0, 200.0);
	Off.TellState(1.0, ESandboxFaceBodyState::Falling);
	Off.TellThreat(1.0);
	TestEqual(TEXT("without its share the face asks nothing"), Asked(Off, 1.1), FString());

	FSandboxFaceReact React;
	React.Reset(ReactTuning(1.0));
	TestEqual(TEXT("nothing happened, nothing asked"), Asked(React, 0.5), FString());
	React.TellHit(1.0, 5.0);
	TestEqual(TEXT("a touch under the least is nothing to the face"), Asked(React, 1.0), FString());
	React.TellHit(2.0, 10.0);
	TArray<FSandboxFaceReact::FAsk> Asks;
	TestEqual(TEXT("the least hit: the least pain and shut eyes"), Asked(React, 2.0, &Asks), FString(TEXT("emotion:pain:0.40 blink:shut:1.00")));
	TestEqual(TEXT("pain comes fast"), Asks[0].BlendS, 0.08, 1.0e-9);
	TestEqual(TEXT("the eyes open again after the blow"), Asked(React, 2.26), FString(TEXT("blink:none:0.00")));
	TestEqual(TEXT("the least pain lasts half the hold"), Asked(React, 2.49), FString());
	TestEqual(TEXT("then the face goes calm"), Asked(React, 2.51, &Asks), FString(TEXT("emotion:none:0.00")));
	TestEqual(TEXT("slowly, as pain lets go"), Asks[0].BlendS, 0.8, 1.0e-9);

	React.TellHit(5.0, 50.0);
	TestEqual(TEXT("a hit half way: pain half way between the least and all"), Asked(React, 5.0), FString(TEXT("emotion:pain:0.70 blink:shut:1.00")));
	React.TellHit(5.2, 200.0);
	TestEqual(TEXT("a harder one while it hurts: all of it"), Asked(React, 5.2), FString(TEXT("emotion:pain:1.00")));
	React.TellHit(5.3, 12.0);
	TestEqual(TEXT("a lighter one after it changes nothing"), Asked(React, 5.3), FString());
	TestEqual(TEXT("and the hard one lasts its whole hold"), Asked(React, 6.19), FString(TEXT("blink:none:0.00")));
	TestEqual(TEXT("then calm"), Asked(React, 6.21), FString(TEXT("emotion:none:0.00")));

	// A fall: fright, pain over it at the landing's blow, fright again while it still falls, then calm lying, effort getting up.
	React.TellState(8.0, ESandboxFaceBodyState::Falling);
	TestEqual(TEXT("falling frightens"), Asked(React, 8.0), FString(TEXT("emotion:fright:1.00")));
	React.TellHit(8.4, 90.0);
	TestEqual(TEXT("a blow in the fall hurts more than the fall frightens"), Asked(React, 8.4), FString(TEXT("emotion:pain:1.00 blink:shut:1.00")));
	React.TellState(8.6, ESandboxFaceBodyState::Lying);
	TestEqual(TEXT("lying, the pain still lasts"), Asked(React, 8.7), FString(TEXT("blink:none:0.00")));
	TestEqual(TEXT("and lets go"), Asked(React, 9.5), FString(TEXT("emotion:none:0.00")));
	React.TellState(12.0, ESandboxFaceBodyState::GettingUp);
	TestEqual(TEXT("getting up is an effort"), Asked(React, 12.0, &Asks), FString(TEXT("emotion:effort:0.70")));
	TestEqual(TEXT("that comes with the first move"), Asks[0].BlendS, 0.4, 1.0e-9);
	React.TellState(16.0, ESandboxFaceBodyState::Upright);
	TestEqual(TEXT("standing again, calm"), Asked(React, 16.0), FString(TEXT("emotion:none:0.00")));

	// A blow seen coming: a wince with shut eyes, until it lands or does not.
	React.TellThreat(20.0);
	TestEqual(TEXT("a blow seen coming: half of pain, the eyes shut"), Asked(React, 20.0), FString(TEXT("emotion:pain:0.50 blink:shut:1.00")));
	TestEqual(TEXT("none lands: the wince is over after its time"), Asked(React, 20.61), FString(TEXT("emotion:none:0.00 blink:none:0.00")));
	React.TellThreat(22.0);
	Asked(React, 22.0);
	React.TellHit(22.2, 90.0);
	TestEqual(TEXT("it lands: pain takes the wince's place, the eyes stay shut"), Asked(React, 22.2), FString(TEXT("emotion:pain:1.00")));
	TestEqual(TEXT("for a blow's moment from the landing, not for the wince's time"), Asked(React, 22.46), FString(TEXT("blink:none:0.00")));
	React.TellThreat(30.0);
	Asked(React, 30.0);
	React.TellHit(30.2, 5.0);
	TestEqual(TEXT("a light blow lands: the wince is over at once"), Asked(React, 30.2), FString(TEXT("emotion:none:0.00")));
	TestEqual(TEXT("and the eyes open a blow's moment later"), Asked(React, 30.46), FString(TEXT("blink:none:0.00")));

	FSandboxFaceReact Half;
	Half.Reset(ReactTuning(0.5));
	Half.TellHit(1.0, 90.0);
	TestEqual(TEXT("half the share is half of everything"), Asked(Half, 1.0), FString(TEXT("emotion:pain:0.50 blink:shut:0.50")));

	// The layers take an expression by a share.
	FSandboxFaceLayers Layers;
	Layers.Reset({TEXT("emotion")}, 2);
	FString Error;
	Layers.Add(TEXT("pain"), TEXT("emotion"), {1.0f, 0.5f}, Error);
	TestTrue(TEXT("an ask with a share is taken"), Layers.Ask(TEXT("pain"), FString(), 0.0, 0.0, Error, 0.4));
	TArray<float> Values = {0.0f, 0.0f};
	Layers.AddTo(0.0, Values);
	TestEqual(TEXT("and shows that share of the expression"), Values[0], 0.4f, 1.0e-6f);
	TestEqual(TEXT("of each control"), Values[1], 0.2f, 1.0e-6f);
	return true;
}

#endif
