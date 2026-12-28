// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "CavRuntimeTypes.h"
#include "Core/CavCoreBundle.h"
#include "Core/CavCoreRuntime.h"

/** What the engine-free core needs of the engine: where things are, and how to read them. */
namespace CavPlatform
{

/** The player's folder for the runtime, as an absolute path of the system. */
FString GetDataDirectory(const FCavRuntimeConfig& Config);

cavcore::RuntimeConfig MakeCoreConfig(const FCavRuntimeConfig& Config);

} // namespace CavPlatform
