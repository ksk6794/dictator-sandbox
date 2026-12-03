using UnrealBuildTool;

// Editor-only: turns text specs into binary assets (physics assets, room maps) from the command line, dumps a mesh's bones,
// and takes a groom's strands out to a file and back (USandboxGroomStrands, for the editor's Python).
public class SandboxEditor : ModuleRules
{
	public SandboxEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "SandboxCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "PhysicsCore", "PhysicsUtilities", "AssetRegistry", "HairStrandsCore", "MeshDescription" });
	}
}
