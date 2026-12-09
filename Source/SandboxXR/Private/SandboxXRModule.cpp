#include "IOpenXRExtensionPlugin.h"
#include "Modules/ModuleManager.h"
#include "SandboxVisibilityMask.h"

// Puts the lenses' mask layer between the engine's OpenXR plugin and the headset's runtime (SandboxVisibilityMask.h). The plugin
// asks every registered extension for a layer as it makes its instance, which is why this module loads at PostConfigInit.
class FSandboxXRModule : public IModuleInterface, public IOpenXRExtensionPlugin
{
public:
	virtual void StartupModule() override
	{
		RegisterOpenXRExtensionModularFeature();
	}

	virtual void ShutdownModule() override
	{
		UnregisterOpenXRExtensionModularFeature();
	}

	virtual FString GetDisplayName() override
	{
		return FString(TEXT("SandboxXR"));
	}

	virtual bool InsertOpenXRAPILayer(PFN_xrGetInstanceProcAddr& InOutGetProcAddr) override
	{
		if (!InOutGetProcAddr)
		{
			return false;
		}
		FSandboxVisibilityMaskLayer& Layer = FSandboxVisibilityMaskLayer::Get();
		Layer.Reset();
		Layer.SetNext(InOutGetProcAddr);
		InOutGetProcAddr = &FSandboxVisibilityMaskLayer::GetInstanceProcAddr;
		return true;
	}
};

IMPLEMENT_MODULE(FSandboxXRModule, SandboxXR)
