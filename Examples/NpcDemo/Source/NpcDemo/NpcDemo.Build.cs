// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

using UnrealBuildTool;

public class NpcDemo : ModuleRules
{
	public NpcDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "CavRuntime", "Core", "CoreUObject", "Engine", "InputCore" });
	}
}
