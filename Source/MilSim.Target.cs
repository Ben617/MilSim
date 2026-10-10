using UnrealBuildTool;
using System.Collections.Generic;

public class MilSimTarget : TargetRules
{
	public MilSimTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V6;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_7;
		ExtraModuleNames.AddRange(new string[] { "MilSimCore", "MilSimGame" });
	}
}
