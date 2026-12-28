// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "NpcDemoGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TalkingNpc.h"

ANpcDemoGameMode::ANpcDemoGameMode()
{
	HUDClass = ANpcDemoHud::StaticClass();
}

void ANpcDemoGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ANpcDemoHud* const Hud = Cast<ANpcDemoHud>(NewPlayer->GetHUD()))
	{
		Hud->Npc = GetWorld()->SpawnActor<ATalkingNpc>();
	}
}

void ANpcDemoHud::DrawHUD()
{
	Super::DrawHUD();
	const APlayerController* const Player = GetOwningPlayerController();
	if (!Npc || !Player || !Canvas)
	{
		return;
	}
	const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three};
	const TCHAR* const Lines[] = {
		TEXT("Can you repair my sword?"),
		TEXT("Show me what you have for sale."),
		TEXT("Give me your gold or I will burn this place down!"),
	};
	float Y = 80.0f;
	const auto Write = [this, &Y](const FString& Text, const FLinearColor& Color)
	{
		// A longer line would leave the screen.
		constexpr int32 Width = 80;
		for (int32 At = 0; At < FMath::Max(Text.Len(), 1); At += Width)
		{
			DrawText(Text.Mid(At, Width), Color, 60.0f, Y, nullptr, 1.5f);
			Y += 28.0f;
		}
	};
	Write(TEXT("Brann: ") + Npc->GetSpeech(), FLinearColor::White);
	Write(TEXT("He does: ") + Npc->GetActionText(), FLinearColor::Yellow);
	Y += 30.0f;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Write(FString::Printf(TEXT("[%d] %s"), Index + 1, Lines[Index]), Npc->IsReady() ? FLinearColor::Green : FLinearColor::Gray);
		if (Player->WasInputKeyJustPressed(Keys[Index]))
		{
			Npc->Hear(Lines[Index]);
		}
	}
}
