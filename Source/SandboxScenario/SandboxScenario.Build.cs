using UnrealBuildTool;

// Headless scenario runner, metrics and tests. Depends on the other Sandbox modules; nothing depends on it.
public class SandboxScenario : ModuleRules
{
	public SandboxScenario(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "PhysicsCore", "SandboxCore", "SandboxBody", "SandboxInteraction" });
		PrivateDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore", "HeadMountedDisplay", "Chaos" });
		// The look of a turned thing, a bat (decision 495): a dynamic mesh made from its profile.
		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryFramework", "GeometryCore" });
		// RigLogic: a MetaHuman face posed by its own rig in scenarios that ask for it (USandboxFaceRigComponent, "body.face_controls").
		PublicDependencyModuleNames.AddRange(new string[] { "RigLogicModule", "RigLogicLib" });
		// Hair: a MetaHuman's brows and hair drawn as grooms on the face ("body.attached_grooms").
		PrivateDependencyModuleNames.AddRange(new string[] { "HairStrandsCore" });
	}
}
