// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CavRuntimeSubsystem.h"
#include "TalkingNpc.generated.h"

UENUM(BlueprintType)
enum class ENpcAction : uint8
{
	Talk,
	Trade,
	Attack,
	Flee
};

/**
 * A character who answers the player with words, as the model writes them, and then chooses what
 * to do. The words come from a chat; the action from Decide, which can only
 * answer one of the actions there are, with how sure it is.
 */
UCLASS()
class ATalkingNpc : public AActor
{
	GENERATED_BODY()

public:
	/** The catalog model that talks. The default is tiny, to try the demo; a game wants a larger one. */
	UPROPERTY(EditAnywhere, Category = "Npc")
	FString ChatModel = TEXT("smollm-135m");

	/** The catalog model that decides. A small chat model is no judge: this one is made to decide.
	 *  Empty: the character only talks. */
	UPROPERTY(EditAnywhere, Category = "Npc")
	FString DecideModel = TEXT("tev1-0.8b");

	UPROPERTY(EditAnywhere, Category = "Npc", meta = (MultiLine = "true"))
	FString Persona = TEXT("You are Brann, a gruff village blacksmith. Answer in one or two short sentences.");

	/** The player says something. */
	UFUNCTION(BlueprintCallable, Category = "Npc")
	void Hear(const FString& Words);

	/** What the character is saying, or what is going on. */
	const FString& GetSpeech() const { return Speech; }
	FString GetActionText() const;
	bool IsReady() const { return bChatReady; }

protected:
	virtual void BeginPlay() override;

private:
	void OnChatModelReady(const FCavReadyModel& Model, const FCavError& Error);
	void OnDecideModelReady(const FCavReadyModel& Model, const FCavError& Error);
	void OnProgress(const FCavProgress& Progress);
	void OnPiece(const FString& Piece);
	void OnAnswered(const FCavChatResponse& Response, const FCavError& Error);
	void OnDecided(const FCavDecideResponse& Response, const FCavError& Error);

	UCavRuntimeSubsystem* GetCav() const;

	TArray<FCavChatMessage> Conversation;
	FCavCallHandle Answering;
	FString Speech;
	ENpcAction Action = ENpcAction::Talk;
	float Confidence = 0.0f;
	bool bChatReady = false;
	bool bDecideReady = false;
};
