using UnrealBuildTool;

// Editor-only: turns text specs into binary assets (physics assets, room maps) from the command line, and dumps a mesh's bones.
public class SandboxEditor : ModuleRules
{
	public SandboxEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "SandboxCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "PhysicsCore", "PhysicsUtilities", "AssetRegistry" });
	}
}
