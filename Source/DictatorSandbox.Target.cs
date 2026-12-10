using UnrealBuildTool;

public class DictatorSandboxTarget : TargetRules
{
	public DictatorSandboxTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.AddRange(new string[] { "SandboxCore", "SandboxBody", "SandboxInteraction", "SandboxCharacter", "SandboxSession", "SandboxXR" });
		// The developer's modules, the measures and the harness (AQ-15), are named only where a build may have them: a Shipping game
		// is the session alone, and nothing it has depends on them.
		if (Target.Configuration != UnrealTargetConfiguration.Shipping)
		{
			ExtraModuleNames.AddRange(new string[] { "SandboxMeasure", "SandboxHarness" });
		}
	}
}
