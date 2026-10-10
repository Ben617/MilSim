using UnrealBuildTool;

// Reine Simulationsdaten und -logik. Bewusst ohne Abhaengigkeit von "Engine",
// damit alles ohne Welt testbar bleibt und spaeter in Mass-Fragmente/-Prozessoren wandern kann.
public class MilSimCore : ModuleRules
{
	public MilSimCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "GameplayTags" });
	}
}
