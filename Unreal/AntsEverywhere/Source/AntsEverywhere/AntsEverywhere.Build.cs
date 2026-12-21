using UnrealBuildTool;

public class AntsEverywhere : ModuleRules
{
	public AntsEverywhere(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "AntSimCore",
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore",
			// Ameisen-Formen werden zur Laufzeit als Static Meshes gebaut (Private/Ants)
			"MeshDescription", "StaticMeshDescription",
			// Messwerte (GPU-Zeit) für die Mess-Strecke ant.bench
			"RHI", "RenderCore" });
	}
}
