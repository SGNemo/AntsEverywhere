using UnrealBuildTool;

public class AntsEverywhereEditorTarget : TargetRules
{
	public AntsEverywhereEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "AntSimCore", "AntsEverywhere" });
	}
}
