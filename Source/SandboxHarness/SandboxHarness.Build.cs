using UnrealBuildTool;

// The harness (AQ-15): the headless scenario runner and its trackers, the batch queue that runs many scenarios in one engine
// process, and the unit tests' home. A developer's tool: a Shipping build leaves it out, and nothing depends on it.
public class SandboxHarness : ModuleRules
{
	public SandboxHarness(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivatePCHHeaderFile = "Private/SandboxHarnessPCH.h";
		// Public: what the module's public headers include (AQ-6); everything else is private.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "SandboxCore", "SandboxBody", "SandboxInteraction", "SandboxCharacter", "SandboxSession", "SandboxMeasure" });
		PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsCore", "RHI", "RenderCore", "HeadMountedDisplay", "Chaos" });
	}
}
