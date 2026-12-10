#include "Modules/ModuleManager.h"
#include "SandboxOverlaySubsystem.h"

/** The measures' module: it offers the overlays to the session's self-test while it is loaded (ISandboxOverlayQuery, AQ-15). */
class FSandboxMeasureModule : public IModuleInterface
{
public:
	virtual void StartupModule() override { SandboxOverlay::RegisterQuery(); }
	virtual void ShutdownModule() override { SandboxOverlay::UnregisterQuery(); }
};

IMPLEMENT_MODULE(FSandboxMeasureModule, SandboxMeasure);
