// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CavRuntimeTypes.h"
#include "CavRuntimeSettings.generated.h"

/** Project Settings > Plugins > CAV Runtime. Saved in the project's DefaultGame.ini, which ships
 *  with the game: a token goes in UCavRuntimeSubsystem::Configure, never here. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "CAV Runtime"))
class CAVRUNTIME_API UCavRuntimeSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UCavRuntimeSettings();

	virtual FName GetCategoryName() const override;

	/** The signed model catalog. The default lists hundreds of models by id; the runtime downloads
	 *  each from its publisher. Empty: only bundled models and those of Source. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Models")
	FString Catalog;

	/** Models that ship with the game: a folder of Content made by scripts/bundle-model.py, for
	 *  instance CavModels. Add it to Packaging > Additional Non-Asset Directories To Copy too. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Models")
	FString BundledModelsDirectory;

	/** A CAVS DB repository with models of your own: a URL or a folder. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Models")
	FString Source;

	/** Rules that every model from Source must meet, such as "signed-by <hex key>". */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Models")
	TArray<FString> Requires;

	/** Where the player's models are kept. Empty: Saved/CavRuntime, in the player's folder for this
	 *  game. A path that is not absolute starts there too. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category = "Runtime")
	FString DataDirectory;

	/** Calls that run at the same time; the others wait for their turn. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Runtime", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MaxConcurrentCalls = 4;

	/** These settings, as the runtime is opened with them. */
	FCavRuntimeConfig MakeConfig() const;
};
