#include "SandboxCommandBus.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "SandboxCore.h"

namespace
{
	FSandboxCommandBus::FTeller& Teller()
	{
		static FSandboxCommandBus::FTeller Instance;
		return Instance;
	}
}

const TCHAR* SandboxCommand::GetName(ESandboxCommand Command)
{
	return Command == ESandboxCommand::GetUp ? TEXT("get_up") : Command == ESandboxCommand::GiveHand ? TEXT("give_hand") : TEXT("stop");
}

bool SandboxCommand::Parse(const FString& Text, ESandboxCommand& OutCommand)
{
	const FString Name = Text.ToLower();
	if (Name == TEXT("get_up"))
	{
		OutCommand = ESandboxCommand::GetUp;
		return true;
	}
	if (Name == TEXT("stop"))
	{
		OutCommand = ESandboxCommand::Stop;
		return true;
	}
	if (Name == TEXT("give_hand"))
	{
		OutCommand = ESandboxCommand::GiveHand;
		return true;
	}
	return false;
}

int32 FSandboxCommandBus::Send(UWorld& World, ESandboxCommand Command)
{
	FString Answer;
	const int32 Told = Teller().IsBound() ? Teller().Execute(World, Command, Answer) : 0;
	OnTold().Broadcast(World, Command, Answer);
	UE_LOG(LogSandbox, Display, TEXT("Sandbox.Command: %s told to %d body(ies)"), SandboxCommand::GetName(Command), Told);
	return Told;
}

void FSandboxCommandBus::SetTeller(FTeller InTeller)
{
	Teller() = MoveTemp(InTeller);
}

FSandboxCommandBus::FOnTold& FSandboxCommandBus::OnTold()
{
	static FOnTold Instance;
	return Instance;
}

namespace
{
	// R10, step 8 in part (decision 42: the console in any session; a scenario's console event in a run): the bus, typed.
	FAutoConsoleCommandWithWorldAndArgs SandboxCommandCommand(
		TEXT("Sandbox.Command"),
		TEXT("Tells the body a command (R10): Sandbox.Command get_up | stop | give_hand. Answered only with behaviour.commands on (give_hand with behaviour.give_hand too)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				UE_LOG(LogSandbox, Error, TEXT("Sandbox.Command: there is no world to tell"));
				return;
			}
			ESandboxCommand Command;
			if (Args.Num() != 1 || !SandboxCommand::Parse(Args[0], Command))
			{
				UE_LOG(LogSandbox, Error, TEXT("Sandbox.Command: give one of get_up, stop, give_hand"));
				return;
			}
			FSandboxCommandBus::Send(*World, Command);
		}));
}
