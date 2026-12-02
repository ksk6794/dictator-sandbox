using UnrealBuildTool;

// Shared services: logging, JSON helpers, the parameter store behind Config/Tuning, chance with a seed (FSandboxChance) and the
// shapes of a body that collide (SandboxShapes), physical units into the engine's (SandboxUnits.h).
// Every other Sandbox module may depend on this one; it depends on none of them.
public class SandboxCore : ModuleRules
{
	public SandboxCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json" });
		// PhysicsCore, Chaos, ChaosCore: the shapes of a body that collide (SandboxShapes; the overlap query is the solver's own).
		PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsCore", "Chaos", "ChaosCore" });
	}
}
