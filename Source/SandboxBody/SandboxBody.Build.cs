using UnrealBuildTool;

// The simulated body: ragdoll actor, the controller that makes it an active ragdoll (muscles, balance assist through
// Physics Control, the states and their reactions, the get-up led by recorded clips) and probes that measure it.
// Must not depend on SandboxInteraction, nor on the modules above it (SandboxCharacter, SandboxSession, SandboxMeasure, SandboxHarness).
public class SandboxBody : ModuleRules
{
	public SandboxBody(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivatePCHHeaderFile = "Private/SandboxBodyPCH.h";
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "PhysicsCore", "SandboxCore" });
		// Json: the motion library's list (Specs/motion_library.json, R2's step 8).
		PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsControl", "Chaos", "AnimationCore", "Json" });
	}
}
