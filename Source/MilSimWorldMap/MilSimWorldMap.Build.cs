using UnrealBuildTool;

// Strategische Weltkarte: Geodaten, Projektion und eigenstaendige Slate-Darstellung.
// Absichtlich ohne Abhaengigkeit von MilSimGame oder den Gefechtssubsystemen.
public class MilSimWorldMap : ModuleRules
{
	public MilSimWorldMap(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "InputCore", "Json", "JsonUtilities", "Slate", "SlateCore", "MilSimContract" });
	}
}
