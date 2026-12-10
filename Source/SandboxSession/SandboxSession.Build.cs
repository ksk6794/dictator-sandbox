using UnrealBuildTool;

// The session and the scene it is played in (AQ-15): a scenario file's scene built in a world (FScenarioStage: the room, the
// character, the hands, the things), what the hands hold told to the body each tick (ScenarioFeed.cpp), the interactive session
// (USandboxPlaySubsystem, the only place where pawn and character meet in code) and its dynamic resolution. Runtime: a Shipping
// build has it.
public class SandboxSession : ModuleRules
{
	public SandboxSession(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "SandboxCore", "SandboxBody", "SandboxInteraction", "SandboxCharacter" });
		PrivateDependencyModuleNames.AddRange(new string[] { "PhysicsCore", "RHI", "RenderCore", "HeadMountedDisplay", "Chaos" });
		// The look of a turned thing, a bat (decision 495): a dynamic mesh made from its profile.
		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryFramework", "GeometryCore" });
		// Hair: a MetaHuman's brows and hair drawn as grooms on the face ("body.attached_grooms").
		PrivateDependencyModuleNames.AddRange(new string[] { "HairStrandsCore" });
	}
}
