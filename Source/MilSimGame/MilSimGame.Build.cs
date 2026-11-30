using UnrealBuildTool;

// Weltgebundene Teile: Subsysteme, Darstellung, Kamera, Eingabe, Auswahl, Debug-UI.
public class MilSimGame : ModuleRules
{
	public MilSimGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "GameplayTags", "DeveloperSettings", "NavigationSystem", "PhysicsCore", "MilSimCore", "MilSimWorldMap", "MilSimContract" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "Json", "JsonUtilities", "Navmesh", "ProceduralMeshComponent", "RHI", "RenderCore", "MoviePlayer" });
	}
}
