using UnrealBuildTool;

// Kapitel GS (2026-11-19): Vertrag zwischen Weltkarte und Gefecht - Anfrage und Ergebnis eines Gefechts als
// versioniertes JSON. Absichtlich klein und ohne Abhaengigkeit von MilSimGame oder MilSimWorldMap: beide nutzen es,
// keines kennt das andere (docs/CONCEPT_BATTLE_INTERFACE.md).
public class MilSimContract : ModuleRules
{
	public MilSimContract(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Json", "JsonUtilities" });
	}
}
