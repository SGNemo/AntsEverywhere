using UnrealBuildTool;

public class AntsEverywhereTarget : TargetRules
{
	public AntsEverywhereTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "AntSimCore", "AntsEverywhere" });
	}
}
