#include "Features/IModularFeatures.h"
#include "Modules/ModuleManager.h"
#include "SandboxOverlayQuery.h"

ISandboxOverlayQuery* ISandboxOverlayQuery::Find()
{
	IModularFeatures& Features = IModularFeatures::Get();
	if (!Features.IsModularFeatureAvailable(GetModularFeatureName()))
	{
		return nullptr;
	}
	return &Features.GetModularFeature<ISandboxOverlayQuery>(GetModularFeatureName());
}

IMPLEMENT_MODULE(FDefaultModuleImpl, SandboxSession);
