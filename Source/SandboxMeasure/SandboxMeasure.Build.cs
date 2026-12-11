using UnrealBuildTool;

// What is measured and shown of a run and a session, and changes nothing (AQ-15): how natural the motion is (FNaturalMeasures),
// what the world gave the body (FSandboxAuthorityTally), the posed face's points (FSandboxFaceProbe) and the debug overlays
// (USandboxOverlaySubsystem). A developer's tool: a Shipping build leaves it out. The harness depends on it; the session only
// asks the overlays through ISandboxOverlayQuery.
public class SandboxMeasure : ModuleRules
{
	public SandboxMeasure(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivatePCHHeaderFile = "Private/SandboxMeasurePCH.h";
		// PhysicsCore and Chaos public: NaturalMeasures.h includes their headers.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "PhysicsCore", "Chaos", "SandboxCore", "SandboxBody", "SandboxInteraction", "SandboxCharacter", "SandboxSession" });
		PrivateDependencyModuleNames.AddRange(new string[] { "RHI", "RenderCore" });
	}
}
