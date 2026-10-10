using UnrealBuildTool;

// Automation-Tests (Editor-Modul). Testpfad-Praefix: "MilSim."
public class MilSimTests : ModuleRules
{
	public MilSimTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "NavigationSystem", "UnrealEd", "MilSimCore", "MilSimGame" });
	}
}
