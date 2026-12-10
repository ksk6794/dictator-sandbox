#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SandboxCommandBus.h"

namespace
{
	const EAutomationTestFlags CommandBusTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCommandNamesTest, "DictatorSandbox.Core.CommandBus.NamesGoBothWays", CommandBusTestFlags)
bool FSandboxCommandNamesTest::RunTest(const FString& Parameters)
{
	// AQ-15: every command's name, as a recording and the console know it, reads back as the command, in any case; another word is none.
	for (const ESandboxCommand Command : { ESandboxCommand::GetUp, ESandboxCommand::Stop, ESandboxCommand::GiveHand })
	{
		ESandboxCommand Read = ESandboxCommand::Stop;
		const FString Name = SandboxCommand::GetName(Command);
		TestTrue(FString::Printf(TEXT("'%s' reads back"), *Name), SandboxCommand::Parse(Name, Read) && Read == Command);
		TestTrue(FString::Printf(TEXT("'%s' reads back in capitals"), *Name), SandboxCommand::Parse(Name.ToUpper(), Read) && Read == Command);
	}
	TestEqual(TEXT("get_up's name"), FString(SandboxCommand::GetName(ESandboxCommand::GetUp)), FString(TEXT("get_up")));
	TestEqual(TEXT("give_hand's name"), FString(SandboxCommand::GetName(ESandboxCommand::GiveHand)), FString(TEXT("give_hand")));
	ESandboxCommand Read = ESandboxCommand::GetUp;
	TestFalse(TEXT("a word that is no command"), SandboxCommand::Parse(TEXT("jump"), Read));
	TestFalse(TEXT("nothing"), SandboxCommand::Parse(FString(), Read));
	return true;
}

#endif
