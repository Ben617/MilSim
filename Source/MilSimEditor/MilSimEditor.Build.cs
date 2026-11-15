using UnrealBuildTool;

// Editor-Hilfen (nur Editor): Funktionen fuer Python-Skripte, die Engine-APIs benoetigen,
// welche aus Python nicht sauber erreichbar sind (z. B. Volumen mit Brush anlegen).
public class MilSimEditor : ModuleRules
{
	public MilSimEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "MilSimCore", "MilSimGame" });
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "NavigationSystem", "LevelEditor", "EditorScriptingUtilities", "AssetRegistry", "GameplayTags",
			"MeshDescription", "StaticMeshDescription", "UMG", "Slate", "SlateCore", "RenderCore" });
	}
}
