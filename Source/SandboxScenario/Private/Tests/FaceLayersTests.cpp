#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxFaceLayers.h"

namespace
{
	const EAutomationTestFlags FaceLayersTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

/**
 * Three controls, two layers. An expression eases in slow, fast, slow; an ask in the middle of a change starts from what the
 * face shows; two layers add and are kept within 1; "none" empties a layer; a wrong name changes nothing.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFaceLayersTest, "DictatorSandbox.Scenario.Face.LayersEaseAddAndRefuse", FaceLayersTestFlags)
bool FFaceLayersTest::RunTest(const FString& Parameters)
{
	FSandboxFaceLayers Layers;
	Layers.Reset({TEXT("emotion"), TEXT("blink")}, 3);
	FString Error;
	TestTrue(TEXT("frown"), Layers.Add(TEXT("Frown"), TEXT("emotion"), {1.0f, 0.0f, 0.4f}, Error));
	TestTrue(TEXT("smile"), Layers.Add(TEXT("smile"), TEXT("emotion"), {0.0f, 1.0f, 0.0f}, Error));
	TestTrue(TEXT("shut"), Layers.Add(TEXT("shut"), TEXT("blink"), {0.0f, 0.0f, 0.8f}, Error));
	TestFalse(TEXT("a name taken"), Layers.Add(TEXT("frown"), TEXT("blink"), {0.0f, 0.0f, 0.0f}, Error));
	TestFalse(TEXT("a layer's name"), Layers.Add(TEXT("blink"), TEXT("emotion"), {0.0f, 0.0f, 0.0f}, Error));
	TestFalse(TEXT("a layer not known"), Layers.Add(TEXT("wink"), TEXT("eyes"), {0.0f, 0.0f, 0.0f}, Error));
	TestFalse(TEXT("too few values"), Layers.Add(TEXT("wink"), TEXT("blink"), {0.0f}, Error));

	const auto At = [&Layers](double TimeS)
	{
		TArray<float> Values = {0.0f, 0.0f, 0.1f};
		Layers.AddTo(TimeS, Values);
		return Values;
	};
	TestEqual(TEXT("nothing asked: the rest"), At(5.0)[2], 0.1f, 1.0e-6f);

	TestTrue(TEXT("ask frown"), Layers.Ask(TEXT("FROWN"), FString(), 1.0, 0.4, Error));
	TestEqual(TEXT("at the start"), At(1.0)[0], 0.0f, 1.0e-6f);
	TestEqual(TEXT("a quarter of the time: slow"), At(1.1)[0], 0.15625f, 1.0e-5f);
	TestEqual(TEXT("half the time: half the way"), At(1.2)[0], 0.5f, 1.0e-5f);
	TestEqual(TEXT("at the end"), At(1.4)[0], 1.0f, 1.0e-6f);
	TestEqual(TEXT("added to the rest"), At(2.0)[2], 0.5f, 1.0e-6f);

	// In the middle of the frown a smile is asked: the layer starts from what it shows.
	TestTrue(TEXT("ask frown again"), Layers.Ask(TEXT("none"), TEXT("emotion"), 2.0, 0.0, Error));
	TestEqual(TEXT("none at once"), At(2.0)[0], 0.0f, 1.0e-6f);
	TestTrue(TEXT("frown"), Layers.Ask(TEXT("frown"), TEXT("emotion"), 3.0, 0.4, Error));
	TestTrue(TEXT("smile from the middle"), Layers.Ask(TEXT("smile"), FString(), 3.2, 0.4, Error));
	TestEqual(TEXT("the frown where it was"), At(3.2)[0], 0.5f, 1.0e-5f);
	TestEqual(TEXT("half the way to the smile: the frown"), At(3.4)[0], 0.25f, 1.0e-5f);
	TestEqual(TEXT("half the way to the smile: the smile"), At(3.4)[1], 0.5f, 1.0e-5f);
	TestEqual(TEXT("the smile"), At(4.0)[1], 1.0f, 1.0e-6f);

	// The blink over a frown: the third control would be 0.1 + 0.4 + 0.8.
	TestTrue(TEXT("frown"), Layers.Ask(TEXT("frown"), FString(), 5.0, 0.0, Error));
	TestTrue(TEXT("shut"), Layers.Ask(TEXT("shut"), FString(), 5.0, 0.0, Error));
	TestEqual(TEXT("kept within 1"), At(5.0)[2], 1.0f, 1.0e-6f);

	TestFalse(TEXT("a name not known"), Layers.Ask(TEXT("grin"), FString(), 6.0, 0.0, Error));
	TestTrue(TEXT("the reason names the expressions"), Error.Contains(TEXT("frown, shut, smile")));
	TestFalse(TEXT("another layer's expression"), Layers.Ask(TEXT("shut"), TEXT("emotion"), 6.0, 0.0, Error));
	TArray<TPair<FString, FString>> Asked;
	Layers.GetAsked(Asked);
	TestEqual(TEXT("two layers"), Asked.Num(), 2);
	TestEqual(TEXT("the emotion as it was"), Asked[0].Value, FString(TEXT("frown")));
	TestEqual(TEXT("the blink as it was"), Asked[1].Value, FString(TEXT("shut")));

	TestTrue(TEXT("none for every layer"), Layers.Ask(TEXT("none"), FString(), 7.0, 0.2, Error));
	TestEqual(TEXT("the rest again"), At(7.2)[2], 0.1f, 1.0e-6f);
	TestEqual(TEXT("the rest again, the frown's control"), At(7.2)[0], 0.0f, 1.0e-6f);
	return true;
}

#endif
