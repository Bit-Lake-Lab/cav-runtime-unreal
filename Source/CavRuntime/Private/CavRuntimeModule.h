// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCavRuntime, Log, All);

class FCavRuntimeModule : public IModuleInterface
{
public:
	virtual void ShutdownModule() override;

	/** The library's own threads may still run, so the module is never unloaded under them. */
	virtual bool SupportsDynamicReloading() override { return false; }
};
