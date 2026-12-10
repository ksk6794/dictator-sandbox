#include "EngineUtils.h"
#include "Modules/ModuleManager.h"
#include "SandboxBodyController.h"
#include "SandboxBodyTuning.h"
#include "SandboxCommandBus.h"
#include "SandboxParamStore.h"
#include "SandboxRagdollActor.h"

class FSandboxBodyModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		// The body's part of Config/Tuning: its names, its states and its range checks.
		FSandboxBodyTuning::DeclareParams(FSandboxParamStore::Get());
		// The command bus's teller (AQ-15): every body of the world is told; the first one's answer (a session has one body) is given
		// back in the call, so the player is told it (a refusal buzzes twice in a headset).
		FSandboxCommandBus::SetTeller(FSandboxCommandBus::FTeller::CreateStatic(&TellBodies));
	}

	virtual void ShutdownModule() override
	{
		FSandboxCommandBus::SetTeller(FSandboxCommandBus::FTeller());
	}

private:
	static int32 TellBodies(UWorld& World, ESandboxCommand Command, FString& OutAnswer)
	{
		int32 Told = 0;
		for (TActorIterator<ASandboxRagdollActor> It(&World); It; ++It)
		{
			if (USandboxBodyController* Controller = It->GetController())
			{
				Controller->TellCommand(Command);
				const TArray<FSandboxBehaviourView::FCommand>& Given = Controller->GetBehaviourView().Commands;
				if (Told == 0 && Given.Num() > 0)
				{
					OutAnswer = Given.Last().Answer;
				}
				++Told;
			}
		}
		return Told;
	}
};

IMPLEMENT_GAME_MODULE(FSandboxBodyModule, SandboxBody);
