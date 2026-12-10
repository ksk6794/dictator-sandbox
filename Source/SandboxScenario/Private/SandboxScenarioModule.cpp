#include "Modules/ModuleManager.h"
#include "SandboxOverlaySubsystem.h"

/** The harness's module: it offers the overlays to the session's self-test while it is loaded (ISandboxOverlayQuery, AQ-15). */
class FSandboxScenarioModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override { SandboxOverlay::RegisterQuery(); }
	virtual void ShutdownModule() override { SandboxOverlay::UnregisterQuery(); }
};

IMPLEMENT_GAME_MODULE(FSandboxScenarioModule, SandboxScenario);
