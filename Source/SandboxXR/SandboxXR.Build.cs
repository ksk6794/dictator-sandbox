using UnrealBuildTool;

// The headset's runtime as the engine's OpenXR plugin sees it, through a layer of our own between the two (docs/headset-performance.md,
// D2; decision 538): the lenses' mask that the runtime has, given to the engine whatever part of it the engine asks for first.
// Loaded at PostConfigInit, before the OpenXR plugin makes its instance, and depends on no other Sandbox module (SandboxCore loads
// later, so its log category is not used here). It links nothing of the OpenXR plugin: the tools that run the editor with the
// plugin switched off (-DisablePlugins=OpenXR) load it as well, and then it only registers a feature nobody asks for.
public class SandboxXR : ModuleRules
{
	public SandboxXR(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		// IOpenXRExtensionPlugin.h and <openxr/openxr.h>, headers only; the first includes the AR and spectator headers.
		PrivateIncludePathModuleNames.AddRange(new string[] { "OpenXRHMD", "OpenXR", "AugmentedReality", "HeadMountedDisplay", "XRBase", "InputCore" });
	}
}
