// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeModule.h"

#include "Core/CavCoreRuntime.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogCavRuntime);

void FCavRuntimeModule::ShutdownModule()
{
	// The game instances let go of the runtime when they ended. A chat stops at its next word;
	// what cannot be interrupted gets a moment to end, and never holds the exit for longer.
	constexpr int TimeoutMs = 5000;
	if (!cavcore::Client::WaitForAllClosed(TimeoutMs))
	{
		UE_LOG(LogCavRuntime, Warning, TEXT("A call was still running %d ms after the game ended."), TimeoutMs);
	}
}

IMPLEMENT_MODULE(FCavRuntimeModule, CavRuntime)
