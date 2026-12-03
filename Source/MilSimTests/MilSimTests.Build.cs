using UnrealBuildTool;

// Automation-Tests (Editor-Modul). Testpfad-Praefix: "MilSim." (Lasttests "MilSimPerf."). MassEntity nur fuer den Prototyp P3-M2.
public class MilSimTests : ModuleRules
{
	public MilSimTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "NavigationSystem", "UnrealEd", "AssetRegistry", "MilSimCore", "MilSimGame", "MassEntity", "JsonUtilities", "MilSimWorldMap", "MilSimContract", "ProceduralMeshComponent" });
	}
}
