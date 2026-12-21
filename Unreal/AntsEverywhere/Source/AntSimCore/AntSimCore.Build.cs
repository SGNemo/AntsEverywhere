using System.IO;
using UnrealBuildTool;

// Bindet den engine-freien Simulationskern aus <Repo>/SimCore ein (derselbe Code, den die Cloud mit CMake testet).
// Die .cpp-Dateien von SimCore werden über Private/SimCoreAll.cpp mitkompiliert.
public class AntSimCore : ModuleRules
{
	public AntSimCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppStandard = CppStandardVersion.Cpp20;
		bEnableExceptions = false;

		string simCore = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "..", "..", "SimCore"));
		PublicIncludePaths.Add(Path.Combine(simCore, "include"));
		PrivateDefinitions.Add("ANTSIM_SIMCORE_DIR=\"" + simCore.Replace("\\", "/") + "\"");

		PublicDependencyModuleNames.AddRange(new string[] { "Core" });

		// Der Kern ist aus C# übersetzt und benutzt gleiche Namen für Parameter und Felder: diese Warnung aus.
		// (Eigenschaft heißt je nach Unreal-Version anders, daher per Reflection.)
		SetWarning(this, "ShadowVariableWarningLevel");
		var settings = GetType().GetProperty("CppCompileWarningSettings")?.GetValue(this);
		if (settings != null) SetWarning(settings, "ShadowVariableWarningLevel");
	}

	static void SetWarning(object target, string name)
	{
		var p = target.GetType().GetProperty(name) ?? null;
		if (p != null && p.CanWrite) { try { p.SetValue(target, WarningLevel.Off); } catch { } return; }
		var f = target.GetType().GetField(name);
		if (f != null) { try { f.SetValue(target, WarningLevel.Off); } catch { } }
	}
}
