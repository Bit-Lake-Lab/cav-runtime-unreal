// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeActions.h"

#include "CavRuntimeSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

// Not the base class's ShouldBroadcastDelegates: it stays true after Cancel in some versions of
// the engine (UE-218820).

void UCavAsyncAction::Cancel()
{
	bEnded = true;
	if (UCavRuntimeSubsystem* const Subsystem = Runtime.Get())
	{
		Subsystem->Cancel(Handle);
	}
	Super::Cancel();
}

void UCavAsyncAction::Bind(UObject* WorldContextObject)
{
	RegisterWithGameInstance(WorldContextObject);
	const UWorld* const World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	const UGameInstance* const GameInstance = World ? World->GetGameInstance() : nullptr;
	Runtime = GameInstance ? GameInstance->GetSubsystem<UCavRuntimeSubsystem>() : nullptr;
}

UCavRuntimeSubsystem* UCavAsyncAction::GetRuntime(FCavError& OutError) const
{
	UCavRuntimeSubsystem* const Subsystem = Runtime.Get();
	if (!Subsystem)
	{
		OutError.Code = TEXT("CAV-E-NO-GAME");
		OutError.Message = TEXT("CAV Runtime works while a game runs: there is no game instance here.");
	}
	return Subsystem;
}

void UCavAsyncAction::End()
{
	bEnded = true;
	SetReadyToDestroy();
}

UCavEnsureModelAction* UCavEnsureModelAction::EnsureModel(UObject* WorldContextObject, const FString& Model, const FCavEnsureOptions& Options)
{
	UCavEnsureModelAction* const Action = NewObject<UCavEnsureModelAction>();
	Action->ModelName = Model;
	Action->EnsureOptions = Options;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavEnsureModelAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->EnsureModel(ModelName, EnsureOptions, FCavOnReady::CreateUObject(this, &UCavEnsureModelAction::HandleReady),
			FCavOnProgress::CreateUObject(this, &UCavEnsureModelAction::HandleProgress));
	}
	else
	{
		HandleReady(FCavReadyModel(), Error);
	}
}

void UCavEnsureModelAction::HandleProgress(const FCavProgress& Progress)
{
	if (IsListening())
	{
		LastProgress = Progress;
		OnProgress.Broadcast(Progress, FCavReadyModel(), FCavError());
	}
}

void UCavEnsureModelAction::HandleReady(const FCavReadyModel& Ready, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnReady).Broadcast(LastProgress, Ready, Error);
	}
}

UCavChatAction* UCavChatAction::StreamChat(UObject* WorldContextObject, const FString& Model, const FCavChatRequest& Request)
{
	UCavChatAction* const Action = NewObject<UCavChatAction>();
	Action->ModelName = Model;
	Action->ChatRequest = Request;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavChatAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->Chat(ModelName, ChatRequest, FCavOnChat::CreateUObject(this, &UCavChatAction::HandleDone),
			FCavOnText::CreateUObject(this, &UCavChatAction::HandleText));
	}
	else
	{
		HandleDone(FCavChatResponse(), Error);
	}
}

void UCavChatAction::HandleText(const FString& Piece)
{
	if (IsListening())
	{
		TextSoFar += Piece;
		OnText.Broadcast(Piece, TextSoFar, FCavChatResponse(), FCavError());
	}
}

void UCavChatAction::HandleDone(const FCavChatResponse& Response, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		if (Error.IsError())
		{
			OnFailed.Broadcast(FString(), TextSoFar, Response, Error);
		}
		else
		{
			OnCompleted.Broadcast(FString(), Response.Text, Response, Error);
		}
	}
}

UCavDecideAction* UCavDecideAction::Decide(UObject* WorldContextObject, const FString& Model, const FCavDecideRequest& Request)
{
	UCavDecideAction* const Action = NewObject<UCavDecideAction>();
	Action->ModelName = Model;
	Action->DecideRequest = Request;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavDecideAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->Decide(ModelName, DecideRequest, FCavOnDecided::CreateUObject(this, &UCavDecideAction::HandleDone));
	}
	else
	{
		HandleDone(FCavDecideResponse(), Error);
	}
}

void UCavDecideAction::HandleDone(const FCavDecideResponse& Response, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnDecided).Broadcast(Response, Error);
	}
}

UCavEmbedAction* UCavEmbedAction::EmbedTexts(UObject* WorldContextObject, const FString& Model, const TArray<FString>& Texts)
{
	UCavEmbedAction* const Action = NewObject<UCavEmbedAction>();
	Action->ModelName = Model;
	Action->Inputs = Texts;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavEmbedAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->Embed(ModelName, Inputs, FCavOnEmbedded::CreateUObject(this, &UCavEmbedAction::HandleDone));
	}
	else
	{
		HandleDone(TArray<FCavEmbedding>(), Error);
	}
}

void UCavEmbedAction::HandleDone(const TArray<FCavEmbedding>& Embeddings, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnEmbedded).Broadcast(Embeddings, Error);
	}
}

UCavTranscribeAction* UCavTranscribeAction::TranscribeSpeech(UObject* WorldContextObject, const FString& Model, const TArray<uint8>& Wav, const FString& Language, bool bTimestamps)
{
	UCavTranscribeAction* const Action = NewObject<UCavTranscribeAction>();
	Action->ModelName = Model;
	Action->WavBytes = Wav;
	Action->SpokenLanguage = Language;
	Action->bWantsTimestamps = bTimestamps;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavTranscribeAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->Transcribe(ModelName, WavBytes, SpokenLanguage, bWantsTimestamps,
			FCavOnTranscribed::CreateUObject(this, &UCavTranscribeAction::HandleDone));
	}
	else
	{
		HandleDone(FCavTranscript(), Error);
	}
}

void UCavTranscribeAction::HandleDone(const FCavTranscript& Transcript, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnTranscribed).Broadcast(Transcript, Error);
	}
}

UCavSpeakAction* UCavSpeakAction::SpeakText(UObject* WorldContextObject, const FString& Model, const FString& Text, const FString& Voice, float Speed)
{
	UCavSpeakAction* const Action = NewObject<UCavSpeakAction>();
	Action->ModelName = Model;
	Action->TextToSay = Text;
	Action->VoiceName = Voice;
	Action->SpeakingSpeed = Speed;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavSpeakAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->Speak(ModelName, TextToSay, VoiceName, SpeakingSpeed, FCavOnSpoken::CreateUObject(this, &UCavSpeakAction::HandleDone));
	}
	else
	{
		HandleDone(FCavSpeech(), Error);
	}
}

void UCavSpeakAction::HandleDone(const FCavSpeech& Speech, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnSpoken).Broadcast(Speech, Error);
	}
}

UCavListModelsAction* UCavListModelsAction::ListInstalledModels(UObject* WorldContextObject)
{
	UCavListModelsAction* const Action = NewObject<UCavListModelsAction>();
	Action->Bind(WorldContextObject);
	return Action;
}

UCavListModelsAction* UCavListModelsAction::ListCatalogModels(UObject* WorldContextObject)
{
	UCavListModelsAction* const Action = ListInstalledModels(WorldContextObject);
	Action->bCatalog = true;
	return Action;
}

void UCavListModelsAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		const FCavOnModels Done = FCavOnModels::CreateUObject(this, &UCavListModelsAction::HandleDone);
		Handle = bCatalog ? Subsystem->ListCatalog(Done) : Subsystem->ListInstalled(Done);
	}
	else
	{
		HandleDone(TArray<FCavModelInfo>(), Error);
	}
}

void UCavListModelsAction::HandleDone(const TArray<FCavModelInfo>& Models, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnListed).Broadcast(Models, Error);
	}
}

UCavManageAction* UCavManageAction::Make(UObject* WorldContextObject, EWhat InWhat, const FString& InTarget)
{
	UCavManageAction* const Action = NewObject<UCavManageAction>();
	Action->What = InWhat;
	Action->Target = InTarget;
	Action->Bind(WorldContextObject);
	return Action;
}

UCavManageAction* UCavManageAction::UnloadModel(UObject* WorldContextObject, const FString& Model)
{
	return Make(WorldContextObject, EWhat::Unload, Model);
}

UCavManageAction* UCavManageAction::RemoveModel(UObject* WorldContextObject, const FString& Model)
{
	return Make(WorldContextObject, EWhat::Remove, Model);
}

UCavManageAction* UCavManageAction::ResetChatSession(UObject* WorldContextObject, const FString& Session)
{
	return Make(WorldContextObject, EWhat::Reset, Session);
}

void UCavManageAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		const FCavOnDone Done = FCavOnDone::CreateUObject(this, &UCavManageAction::HandleDone);
		Handle = What == EWhat::Unload ? Subsystem->UnloadModel(Target, Done)
			: What == EWhat::Remove ? Subsystem->RemoveModel(Target, Done)
			: Subsystem->ResetSession(Target, Done);
	}
	else
	{
		HandleDone(Error);
	}
}

void UCavManageAction::HandleDone(const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnDone).Broadcast(Error);
	}
}

UCavCallJsonAction* UCavCallJsonAction::CallRuntimeJson(UObject* WorldContextObject, ECavOperation Operation, const FString& Target, const FString& Json)
{
	UCavCallJsonAction* const Action = NewObject<UCavCallJsonAction>();
	Action->RequestedOperation = Operation;
	Action->RequestTarget = Target;
	Action->RequestJson = Json;
	Action->Bind(WorldContextObject);
	return Action;
}

void UCavCallJsonAction::Activate()
{
	FCavError Error;
	if (UCavRuntimeSubsystem* const Subsystem = GetRuntime(Error))
	{
		Handle = Subsystem->CallJson(RequestedOperation, RequestTarget, RequestJson, FCavOnJson::CreateUObject(this, &UCavCallJsonAction::HandleDone));
	}
	else
	{
		HandleDone(FString(), Error);
	}
}

void UCavCallJsonAction::HandleDone(const FString& ResultJson, const FCavError& Error)
{
	if (IsListening())
	{
		End();
		(Error.IsError() ? OnFailed : OnCompleted).Broadcast(ResultJson, Error);
	}
}
