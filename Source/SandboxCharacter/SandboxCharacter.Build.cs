using UnrealBuildTool;

// The character as it is drawn and what it carries (AQ-15): the MetaHuman face posed by its own rig, with its layers of
// expressions, its own life and its answers to the body (USandboxFaceRigComponent), and a thing with mass of several boxes
// (USandboxPropComponent). Depends on the body and not on the hands; the session and the harness depend on it.
public class SandboxCharacter : ModuleRules
{
	public SandboxCharacter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SandboxCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "SandboxBody", "PhysicsCore", "Json" });
		// RigLogic: a MetaHuman face posed by its own rig. Its header names the rig's types only by declaration, so the rig is private.
		PrivateDependencyModuleNames.AddRange(new string[] { "RigLogicModule", "RigLogicLib" });
	}
}
