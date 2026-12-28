// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "NpcDemoGameMode.generated.h"

class ATalkingNpc;

/** Draws the conversation; the keys 1, 2 and 3 say a line. */
UCLASS()
class ANpcDemoHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY()
	TObjectPtr<ATalkingNpc> Npc;
};

/** Puts the blacksmith in the world, so that the demo needs no assets. */
UCLASS()
class ANpcDemoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANpcDemoGameMode();
	virtual void PostLogin(APlayerController* NewPlayer) override;
};
