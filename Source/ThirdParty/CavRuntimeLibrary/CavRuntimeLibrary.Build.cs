// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

using System.IO;
using UnrealBuildTool;

/// <summary>
/// The prebuilt CAV Runtime library of each platform. On every platform but iOS nothing links
/// against it: the CavRuntime module loads it by path when the game first uses it. A game that
/// never does pays nothing, there is no import library or rpath to get right, and a missing
/// library is an error the game can show, not a process that does not start.
/// </summary>
public class CavRuntimeLibrary : ModuleRules
{
	public CavRuntimeLibrary(ReadOnlyTargetRules Target) : base(Target)
	{
		Type = ModuleType.External;

		string IncludeDir = Path.Combine(ModuleDirectory, "include");
		PublicSystemIncludePaths.Add(IncludeDir);

		bool bStatic = Target.Platform == UnrealTargetPlatform.IOS;
		PublicDefinitions.Add("CAV_STATIC_RUNTIME=" + (bStatic ? "1" : "0"));

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			RuntimeDependencies.Add(Library("Win64", "mesh_ffi.dll"));
		}
		else if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			RuntimeDependencies.Add(Library("Mac", "libmesh_ffi.dylib"));
		}
		else if (Target.Platform == UnrealTargetPlatform.Linux)
		{
			RuntimeDependencies.Add(Library("Linux", "libmesh_ffi.so"));
		}
		else if (Target.Platform == UnrealTargetPlatform.LinuxArm64)
		{
			RuntimeDependencies.Add(Library("LinuxArm64", "libmesh_ffi.so"));
		}
		else if (Target.Platform == UnrealTargetPlatform.Android)
		{
			Library("Android", "arm64-v8a", "libmesh_ffi.so");
			// Copies the library into the APK.
			string PluginPath = Utils.MakePathRelativeTo(ModuleDirectory, Target.RelativeEnginePath);
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(PluginPath, "CavRuntime_APL.xml"));
		}
		else if (Target.Platform == UnrealTargetPlatform.IOS)
		{
			PublicAdditionalLibraries.Add(Library("IOS", "libmesh_ffi.a"));
			PublicFrameworks.AddRange(new string[] { "Foundation", "CoreFoundation", "CoreGraphics", "Metal", "QuartzCore", "Security" });
			PublicSystemLibraries.AddRange(new string[] { "objc", "iconv" });

			// Linked statically, a function the library lacks would not link: the header that
			// comes with the library says whether it has the one added in runtime 0.10.0.
			string Header = File.ReadAllText(Path.Combine(IncludeDir, "cavs_mesh.h"));
			PublicDefinitions.Add("CAV_HAS_DECIDE=" + (Header.Contains("cavs_mesh_decide(") ? "1" : "0"));
		}
	}

	string Library(params string[] Parts)
	{
		string Relative = Path.Combine(Parts);
		string Full = Path.Combine(ModuleDirectory, "lib", Relative);
		if (!File.Exists(Full))
		{
			throw new FileNotFoundException("CavRuntime: " + Full + " is missing. In a copy of the repository, run "
				+ "'python3 scripts/fetch-natives.py' in the plugin's folder; a release has it already.");
		}
		return Full;
	}
}
