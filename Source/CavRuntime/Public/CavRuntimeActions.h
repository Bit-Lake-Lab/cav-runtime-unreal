// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Engine/CancellableAsyncAction.h"
#include "CavRuntimeTypes.h"
#include "CavRuntimeActions.generated.h"

class UCavRuntimeSubsystem;

// The Blueprint nodes. All the outputs of one node share a delegate type: Unreal makes the node's
// data pins from the first one's parameters alone.

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCavEnsurePin, const FCavProgress&, Progress, const FCavReadyModel&, Model, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FCavChatPin, const FString&, Piece, const FString&, Text, const FCavChatResponse&, Response, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavDecidePin, const FCavDecideResponse&, Response, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavEmbedPin, const TArray<FCavEmbedding>&, Embeddings, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavTranscribePin, const FCavTranscript&, Transcript, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavSpeakPin, const FCavSpeech&, Speech, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavModelsPin, const TArray<FCavModelInfo>&, Models, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCavDonePin, const FCavError&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FCavJsonPin, const FString&, Json, const FCavError&, Error);

/** What the nodes have in common. Cancel, on a node's Async Action pin, ends its call: no other
 *  output runs after it. */
UCLASS(Abstract)
class CAVRUNTIME_API UCavAsyncAction : public UCancellableAsyncAction
{
	GENERATED_BODY()

public:
	virtual void Cancel() override;

protected:
	/** Ties the action to the game instance of WorldContextObject. */
	void Bind(UObject* WorldContextObject);
	/** The runtime, or null with the error to report. */
	UCavRuntimeSubsystem* GetRuntime(FCavError& OutError) const;
	/** Whether an output may run: not after Cancel, nor after the last one. */
	bool IsListening() const { return !bEnded; }
	/** Marks the last output, before it runs. */
	void End();

	FCavCallHandle Handle;

private:
	TWeakObjectPtr<UCavRuntimeSubsystem> Runtime;
	bool bEnded = false;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavEnsureModelAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Downloads the model the first time, converts it for this machine and loads it. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", AutoCreateRefTerm = "Options", DisplayName = "Ensure Model"))
	static UCavEnsureModelAction* EnsureModel(UObject* WorldContextObject, const FString& Model, const FCavEnsureOptions& Options);

	/** The model can be used. */
	UPROPERTY(BlueprintAssignable)
	FCavEnsurePin OnReady;

	/** Runs as it advances, at most once a frame. */
	UPROPERTY(BlueprintAssignable)
	FCavEnsurePin OnProgress;

	UPROPERTY(BlueprintAssignable)
	FCavEnsurePin OnFailed;

	virtual void Activate() override;

private:
	void HandleProgress(const FCavProgress& Progress);
	void HandleReady(const FCavReadyModel& Ready, const FCavError& Error);

	FString ModelName;
	FCavEnsureOptions EnsureOptions;
	FCavProgress LastProgress;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavChatAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Answers a chat, piece by piece, with a model made ready by Ensure Model. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Chat (Streaming)"))
	static UCavChatAction* StreamChat(UObject* WorldContextObject, const FString& Model, const FCavChatRequest& Request);

	/** The model wrote more: Piece is what is new, Text all of it so far. */
	UPROPERTY(BlueprintAssignable)
	FCavChatPin OnText;

	/** The answer is complete. */
	UPROPERTY(BlueprintAssignable)
	FCavChatPin OnCompleted;

	UPROPERTY(BlueprintAssignable)
	FCavChatPin OnFailed;

	virtual void Activate() override;

private:
	void HandleText(const FString& Piece);
	void HandleDone(const FCavChatResponse& Response, const FCavError& Error);

	FString ModelName;
	FCavChatRequest ChatRequest;
	FString TextSoFar;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavDecideAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Answers typed questions about what is going on, with a probability for every option. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Decide"))
	static UCavDecideAction* Decide(UObject* WorldContextObject, const FString& Model, const FCavDecideRequest& Request);

	UPROPERTY(BlueprintAssignable)
	FCavDecidePin OnDecided;

	UPROPERTY(BlueprintAssignable)
	FCavDecidePin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const FCavDecideResponse& Response, const FCavError& Error);

	FString ModelName;
	FCavDecideRequest DecideRequest;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavEmbedAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Turns each text into a vector of what it means. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Embed Texts"))
	static UCavEmbedAction* EmbedTexts(UObject* WorldContextObject, const FString& Model, const TArray<FString>& Texts);

	UPROPERTY(BlueprintAssignable)
	FCavEmbedPin OnEmbedded;

	UPROPERTY(BlueprintAssignable)
	FCavEmbedPin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const TArray<FCavEmbedding>& Embeddings, const FCavError& Error);

	FString ModelName;
	TArray<FString> Inputs;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavTranscribeAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Speech to text, from the bytes of a WAV file (see Make Wav). An empty Language lets the model tell. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Transcribe Speech"))
	static UCavTranscribeAction* TranscribeSpeech(UObject* WorldContextObject, const FString& Model, const TArray<uint8>& Wav, const FString& Language, bool bTimestamps);

	UPROPERTY(BlueprintAssignable)
	FCavTranscribePin OnTranscribed;

	UPROPERTY(BlueprintAssignable)
	FCavTranscribePin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const FCavTranscript& Transcript, const FCavError& Error);

	FString ModelName;
	TArray<uint8> WavBytes;
	FString SpokenLanguage;
	bool bWantsTimestamps = false;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavSpeakAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Text to speech. An empty Voice is the model's own. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Speak Text"))
	static UCavSpeakAction* SpeakText(UObject* WorldContextObject, const FString& Model, const FString& Text, const FString& Voice, float Speed = 1.0f);

	UPROPERTY(BlueprintAssignable)
	FCavSpeakPin OnSpoken;

	UPROPERTY(BlueprintAssignable)
	FCavSpeakPin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const FCavSpeech& Speech, const FCavError& Error);

	FString ModelName;
	FString TextToSay;
	FString VoiceName;
	float SpeakingSpeed = 1.0f;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavListModelsAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** The models on this machine. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "List Installed Models"))
	static UCavListModelsAction* ListInstalledModels(UObject* WorldContextObject);

	/** The models of the catalog, with their sizes and licences. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "List Catalog Models"))
	static UCavListModelsAction* ListCatalogModels(UObject* WorldContextObject);

	UPROPERTY(BlueprintAssignable)
	FCavModelsPin OnListed;

	UPROPERTY(BlueprintAssignable)
	FCavModelsPin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const TArray<FCavModelInfo>& Models, const FCavError& Error);

	bool bCatalog = false;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavManageAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Frees a model's memory; its files stay. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Unload Model"))
	static UCavManageAction* UnloadModel(UObject* WorldContextObject, const FString& Model);

	/** Unloads a model and deletes its files. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Remove Model"))
	static UCavManageAction* RemoveModel(UObject* WorldContextObject, const FString& Model);

	/** Forgets what a chat session keeps. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Reset Chat Session"))
	static UCavManageAction* ResetChatSession(UObject* WorldContextObject, const FString& Session);

	UPROPERTY(BlueprintAssignable)
	FCavDonePin OnDone;

	UPROPERTY(BlueprintAssignable)
	FCavDonePin OnFailed;

	virtual void Activate() override;

private:
	enum class EWhat : uint8
	{
		Unload,
		Remove,
		Reset
	};

	static UCavManageAction* Make(UObject* WorldContextObject, EWhat InWhat, const FString& InTarget);
	void HandleDone(const FCavError& Error);

	EWhat What = EWhat::Unload;
	FString Target;
};

UCLASS(meta = (ExposedAsyncProxy = "AsyncAction"))
class CAVRUNTIME_API UCavCallJsonAction : public UCavAsyncAction
{
	GENERATED_BODY()

public:
	/** Any call of the runtime, in and out as JSON. Target is the model (or the file) it is about. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime|Advanced", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "Call CAV Runtime (JSON)"))
	static UCavCallJsonAction* CallRuntimeJson(UObject* WorldContextObject, ECavOperation Operation, const FString& Target, const FString& Json);

	UPROPERTY(BlueprintAssignable)
	FCavJsonPin OnCompleted;

	UPROPERTY(BlueprintAssignable)
	FCavJsonPin OnFailed;

	virtual void Activate() override;

private:
	void HandleDone(const FString& ResultJson, const FCavError& Error);

	ECavOperation RequestedOperation = ECavOperation::DeviceInfo;
	FString RequestTarget;
	FString RequestJson;
};
