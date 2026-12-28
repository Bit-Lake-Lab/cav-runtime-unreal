// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

using UnrealBuildTool;

public class CavRuntime : ModuleRules
{
	public CavRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "DeveloperSettings", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "CavRuntimeLibrary", "Projects" });
		PrivateDefinitions.Add("CAV_IN_UNREAL=1");
	}
}
