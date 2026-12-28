// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CavRuntimeTypes.h"
#include "CavRuntimeSubsystem.generated.h"

DECLARE_DELEGATE_OneParam(FCavOnProgress, const FCavProgress& /*Progress*/);
DECLARE_DELEGATE_OneParam(FCavOnText, const FString& /*Piece*/);

DECLARE_DELEGATE_OneParam(FCavOnDone, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnReady, const FCavReadyModel& /*Model*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnChat, const FCavChatResponse& /*Response*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnDecided, const FCavDecideResponse& /*Response*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnEmbedded, const TArray<FCavEmbedding>& /*Embeddings*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnTranscribed, const FCavTranscript& /*Transcript*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnSpoken, const FCavSpeech& /*Speech*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnModels, const TArray<FCavModelInfo>& /*Models*/, const FCavError& /*Error*/);
DECLARE_DELEGATE_TwoParams(FCavOnJson, const FString& /*Json*/, const FCavError& /*Error*/);

/**
 * AI models on the player's machine.
 *
 *     UCavRuntimeSubsystem* Cav = GetGameInstance()->GetSubsystem<UCavRuntimeSubsystem>();
 *     Cav->EnsureModel(TEXT("smollm-135m"), {}, FCavOnReady::CreateUObject(this, &AMyNpc::OnReady));
 *
 * Every method returns at once: the work happens on threads of the plugin's, and the delegates
 * are called on the game thread, once a frame at most. A call's last delegate is called exactly
 * once, with an error or without. When the game instance ends, its calls are cancelled and no
 * delegate is called any more. A call that cannot start calls its delegate before it returns, and
 * returns a handle that is not valid.
 *
 * The runtime opens with the first call. Use it from the game thread only.
 */
UCLASS()
class CAVRUNTIME_API UCavRuntimeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Replaces the project's settings, for instance to add a token. Before the first call. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime")
	bool Configure(const FCavRuntimeConfig& Config);

	/** The settings the runtime is opened with, to change some and Configure. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	FCavRuntimeConfig GetConfig() const { return CurrentConfig; }

	/** Where the player's models are, as an absolute path. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	FString GetDataDirectory() const;

	/** Makes a model ready: downloads what is missing, checks it, converts it for this machine and
	 *  loads it. Quick, and with no network, once it has been. */
	FCavCallHandle EnsureModel(const FString& Model, const FCavEnsureOptions& Options, FCavOnReady OnReady,
		FCavOnProgress OnProgress = FCavOnProgress());

	/** Answers a chat with a model made ready. OnText receives the answer as the model writes it. */
	FCavCallHandle Chat(const FString& Model, const FCavChatRequest& Request, FCavOnChat OnDone,
		FCavOnText OnText = FCavOnText());

	/** Answers typed questions about a state, with a probability for every option and no text made. */
	FCavCallHandle Decide(const FString& Model, const FCavDecideRequest& Request, FCavOnDecided OnDone);

	/** One vector for each text. */
	FCavCallHandle Embed(const FString& Model, const TArray<FString>& Texts, FCavOnEmbedded OnDone);

	/** Speech to text. Wav is a WAV file's bytes (see UCavRuntimeLibrary::MakeWav). */
	FCavCallHandle Transcribe(const FString& Model, const TArray<uint8>& Wav, const FString& Language, bool bTimestamps,
		FCavOnTranscribed OnDone);

	/** Text to speech. An empty Voice is the model's own. */
	FCavCallHandle Speak(const FString& Model, const FString& Text, const FString& Voice, float Speed, FCavOnSpoken OnDone);

	/** The models on this machine. */
	FCavCallHandle ListInstalled(FCavOnModels OnDone);

	/** The models of the catalog. */
	FCavCallHandle ListCatalog(FCavOnModels OnDone);

	/** Frees a model's memory; its files stay. */
	FCavCallHandle UnloadModel(const FString& Model, FCavOnDone OnDone = FCavOnDone());

	/** Unloads a model and deletes its files. */
	FCavCallHandle RemoveModel(const FString& Model, FCavOnDone OnDone = FCavOnDone());

	/** Forgets what a chat session keeps. */
	FCavCallHandle ResetSession(const FString& Session, FCavOnDone OnDone = FCavOnDone());

	/** Any call of the runtime, in and out as JSON. */
	FCavCallHandle CallJson(ECavOperation Operation, const FString& Target, const FString& Json, FCavOnJson OnDone);

	/** Ends a call: its last delegate is called in the next frame, with MESH-E-CANCELLED. What a
	 *  download brought stays for the next time. False when it had already ended. */
	bool Cancel(const FCavCallHandle& Handle);

	/** Cancels every call of this game instance. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime")
	void CancelAll();

	/** How many calls have not ended. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	int32 GetPendingCalls() const;

private:
	struct FImpl;

	bool Tick(float DeltaTime);

	FCavRuntimeConfig CurrentConfig;
	TSharedPtr<FImpl> Impl;
	FTSTicker::FDelegateHandle TickHandle;
};
