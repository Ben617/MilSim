using UnrealBuildTool;

// Reine Simulationsdaten und -logik. "Engine" wird nur fuer UPrimaryDataAsset gelinkt
// (GameplayTags haengt ohnehin oeffentlich davon ab). Regel: keine UWorld, keine Actors,
// keine Komponenten in diesem Modul - alles bleibt ohne Welt testbar und Mass-tauglich.
public class MilSimCore : ModuleRules
{
	public MilSimCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags" });
	}
}
