// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeSettings.h"

#include "CavRuntimeConvert.h"

UCavRuntimeSettings::UCavRuntimeSettings()
	: Catalog(CavConvert::ToFString(cavcore::DefaultCatalog))
{
}

FName UCavRuntimeSettings::GetCategoryName() const
{
	return TEXT("Plugins");
}

FCavRuntimeConfig UCavRuntimeSettings::MakeConfig() const
{
	FCavRuntimeConfig Config;
	Config.DataDirectory = DataDirectory;
	Config.Catalog = Catalog;
	Config.Source = Source;
	Config.Requires = Requires;
	Config.BundledModelsDirectory = BundledModelsDirectory;
	Config.MaxConcurrentCalls = MaxConcurrentCalls;
	return Config;
}
