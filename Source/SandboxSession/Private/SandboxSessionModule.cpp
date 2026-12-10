#include "Features/IModularFeatures.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"
#include "SandboxCommandBus.h"
#include "SandboxOverlayQuery.h"
#include "SandboxPlaySubsystem.h"

ISandboxOverlayQuery* ISandboxOverlayQuery::Find()
{
	IModularFeatures& Features = IModularFeatures::Get();
	if (!Features.IsModularFeatureAvailable(GetModularFeatureName()))
	{
		return nullptr;
	}
	return &Features.GetModularFeature<ISandboxOverlayQuery>(GetModularFeatureName());
}

/** The session's module: a session that runs keeps every command told on the bus and tells the player the answer (AQ-15). */
class FSandboxSessionModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		Told = FSandboxCommandBus::OnTold().AddStatic(&NoteCommand);
	}

	virtual void ShutdownModule() override
	{
		FSandboxCommandBus::OnTold().Remove(Told);
	}

private:
	static void NoteCommand(UWorld& World, ESandboxCommand Command, const FString& Answer)
	{
		if (USandboxPlaySubsystem* Play = World.GetSubsystem<USandboxPlaySubsystem>())
		{
			Play->NoteCommand(SandboxCommand::GetName(Command), Answer);
		}
	}

	FDelegateHandle Told;
};

IMPLEMENT_MODULE(FSandboxSessionModule, SandboxSession);
