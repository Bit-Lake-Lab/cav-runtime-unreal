// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeSubsystem.h"

#include "CavRuntimeConvert.h"
#include "CavRuntimeModule.h"
#include "CavRuntimePlatform.h"
#include "CavRuntimeSettings.h"

using CavConvert::FromFString;
using CavConvert::FromUnreal;
using CavConvert::ToFString;
using CavConvert::ToUnreal;

struct UCavRuntimeSubsystem::FImpl
{
	std::unique_ptr<cavcore::Client> Client;
	bool bEnded = false;

	/** The client, made by the first call. */
	cavcore::Client* Get(const FCavRuntimeConfig& Config, cavcore::Error& OutError)
	{
		if (bEnded)
		{
			OutError = cavcore::Error{"CAV-E-NO-GAME", "the game instance has ended"};
		}
		else if (!Client)
		{
			Client = cavcore::Client::Create(CavPlatform::MakeCoreConfig(Config), OutError);
		}
		return Client.get();
	}

	/** Starts a call. OnReply is called once: here, when it cannot start, or by Tick. */
	FCavCallHandle Start(const FCavRuntimeConfig& Config, cavcore::Op Operation, std::string A, std::string B,
		cavcore::Error Refused, TFunction<void(const cavcore::Reply&)> OnReply, cavcore::Handlers Handlers = cavcore::Handlers())
	{
		FCavCallHandle Handle;
		cavcore::Client* const C = Refused.IsSet() ? nullptr : Get(Config, Refused);
		if (!C)
		{
			UE_LOG(LogCavRuntime, Warning, TEXT("%s: %s"), *ToFString(Refused.Code), *ToFString(Refused.Message));
			cavcore::Reply Reply;
			Reply.Failure = Refused;
			OnReply(Reply);
			return Handle;
		}
		cavcore::Request Request;
		Request.Operation = Operation;
		Request.A = std::move(A);
		Request.B = std::move(B);
		Handlers.OnDone = [Callback = MoveTemp(OnReply)](const cavcore::Reply& Reply)
		{
			if (!Reply.IsOk() && !Reply.Failure.IsCancelled())
			{
				UE_LOG(LogCavRuntime, Warning, TEXT("%s: %s"), *ToFString(Reply.Failure.Code), *ToFString(Reply.Failure.Message));
			}
			Callback(Reply);
		};
		Handle.Id = C->Start(std::move(Request), std::move(Handlers));
		return Handle;
	}
};

void UCavRuntimeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CurrentConfig = GetDefault<UCavRuntimeSettings>()->MakeConfig();
	Impl = MakeShared<FImpl>();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCavRuntimeSubsystem::Tick));
}

void UCavRuntimeSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	// Cancels what is running and does not wait for it: the runtime closes on its own threads.
	Impl->bEnded = true;
	Impl->Client.reset();
	Super::Deinitialize();
}

bool UCavRuntimeSubsystem::Tick(float /*DeltaTime*/)
{
	// A delegate may end the game instance: keep what Pump uses until it returns.
	const TSharedPtr<FImpl> Current = Impl;
	if (Current->Client)
	{
		Current->Client->Pump();
	}
	return true;
}

bool UCavRuntimeSubsystem::Configure(const FCavRuntimeConfig& Config)
{
	if (Impl->bEnded || Impl->Client)
	{
		UE_LOG(LogCavRuntime, Warning, TEXT("Configure must come before the first call; it is ignored."));
		return false;
	}
	CurrentConfig = Config;
	return true;
}

FString UCavRuntimeSubsystem::GetDataDirectory() const
{
	return CavPlatform::GetDataDirectory(CurrentConfig);
}

FCavCallHandle UCavRuntimeSubsystem::EnsureModel(const FString& Model, const FCavEnsureOptions& Options, FCavOnReady OnReady,
	FCavOnProgress OnProgress)
{
	std::string Body;
	cavcore::Error Refused;
	FromUnreal(Options).ToJson(Body, Refused);
	cavcore::Handlers Handlers;
	Handlers.OnProgress = [OnProgress](const cavcore::Json& Event)
	{
		OnProgress.ExecuteIfBound(ToUnreal(cavcore::Progress::FromJson(Event)));
	};
	return Impl->Start(CurrentConfig, cavcore::Op::EnsureModel, FromFString(Model), std::move(Body), Refused,
		[OnReady](const cavcore::Reply& Reply)
		{
			OnReady.ExecuteIfBound(Reply.IsOk() ? ToUnreal(cavcore::ReadyModel::FromJson(*Reply.Value)) : FCavReadyModel(),
				ToUnreal(Reply.Failure));
		},
		std::move(Handlers));
}

FCavCallHandle UCavRuntimeSubsystem::Chat(const FString& Model, const FCavChatRequest& Request, FCavOnChat OnDone, FCavOnText OnText)
{
	std::string Body;
	cavcore::Error Refused;
	FromUnreal(Request).ToJson(Body, Refused);
	cavcore::Handlers Handlers;
	Handlers.OnText = [OnText](const std::string& Piece)
	{
		OnText.ExecuteIfBound(ToFString(Piece));
	};
	return Impl->Start(CurrentConfig, cavcore::Op::Chat, FromFString(Model), std::move(Body), Refused,
		[OnDone](const cavcore::Reply& Reply)
		{
			FCavChatResponse Response;
			if (Reply.IsOk())
			{
				Response = ToUnreal(cavcore::ChatResponse::FromJson(*Reply.Value));
				Response.RawJson = ToFString(Reply.Raw);
			}
			OnDone.ExecuteIfBound(Response, ToUnreal(Reply.Failure));
		},
		std::move(Handlers));
}

FCavCallHandle UCavRuntimeSubsystem::Decide(const FString& Model, const FCavDecideRequest& Request, FCavOnDecided OnDone)
{
	std::string Body;
	cavcore::Error Refused;
	FromUnreal(Request).ToJson(Body, Refused);
	return Impl->Start(CurrentConfig, cavcore::Op::Decide, FromFString(Model), std::move(Body), Refused,
		[OnDone](const cavcore::Reply& Reply)
		{
			FCavDecideResponse Response;
			if (Reply.IsOk())
			{
				Response = ToUnreal(cavcore::DecideResponse::FromJson(*Reply.Value));
				Response.RawJson = ToFString(Reply.Raw);
			}
			OnDone.ExecuteIfBound(Response, ToUnreal(Reply.Failure));
		});
}

FCavCallHandle UCavRuntimeSubsystem::Embed(const FString& Model, const TArray<FString>& Texts, FCavOnEmbedded OnDone)
{
	std::vector<std::string> Inputs;
	for (const FString& Text : Texts)
	{
		Inputs.push_back(FromFString(Text));
	}
	return Impl->Start(CurrentConfig, cavcore::Op::Embed, FromFString(Model), cavcore::EmbedRequest(Inputs), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply)
		{
			OnDone.ExecuteIfBound(Reply.IsOk() ? ToUnreal(cavcore::EmbeddingsFromJson(*Reply.Value)) : TArray<FCavEmbedding>(),
				ToUnreal(Reply.Failure));
		});
}

FCavCallHandle UCavRuntimeSubsystem::Transcribe(const FString& Model, const TArray<uint8>& Wav, const FString& Language,
	bool bTimestamps, FCavOnTranscribed OnDone)
{
	const std::vector<std::uint8_t> Bytes(Wav.GetData(), Wav.GetData() + Wav.Num());
	return Impl->Start(CurrentConfig, cavcore::Op::Transcribe, FromFString(Model),
		cavcore::TranscribeRequest(Bytes, FromFString(Language), bTimestamps), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply)
		{
			OnDone.ExecuteIfBound(Reply.IsOk() ? ToUnreal(cavcore::Transcript::FromJson(*Reply.Value)) : FCavTranscript(),
				ToUnreal(Reply.Failure));
		});
}

FCavCallHandle UCavRuntimeSubsystem::Speak(const FString& Model, const FString& Text, const FString& Voice, float Speed,
	FCavOnSpoken OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::Speak, FromFString(Model),
		cavcore::SpeakRequest(FromFString(Text), FromFString(Voice), Speed), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply)
		{
			cavcore::Error Failure = Reply.Failure;
			cavcore::Pcm Sound;
			std::vector<std::string> Voices;
			if (Reply.IsOk())
			{
				cavcore::SpeechFromJson(*Reply.Value, Sound, Voices, Failure);
			}
			OnDone.ExecuteIfBound(ToUnreal(Sound, Voices), ToUnreal(Failure));
		});
}

FCavCallHandle UCavRuntimeSubsystem::ListInstalled(FCavOnModels OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::Installed, std::string(), std::string(), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply)
		{
			OnDone.ExecuteIfBound(Reply.IsOk() ? ToUnreal(cavcore::InstalledFromJson(*Reply.Value)) : TArray<FCavModelInfo>(),
				ToUnreal(Reply.Failure));
		});
}

FCavCallHandle UCavRuntimeSubsystem::ListCatalog(FCavOnModels OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::SourcesCatalog, std::string(), std::string(), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply)
		{
			OnDone.ExecuteIfBound(Reply.IsOk() ? ToUnreal(cavcore::CatalogFromJson(*Reply.Value)) : TArray<FCavModelInfo>(),
				ToUnreal(Reply.Failure));
		});
}

static TFunction<void(const cavcore::Reply&)> CavTellDone(const FCavOnDone& OnDone)
{
	return [OnDone](const cavcore::Reply& Reply) { OnDone.ExecuteIfBound(ToUnreal(Reply.Failure)); };
}

FCavCallHandle UCavRuntimeSubsystem::UnloadModel(const FString& Model, FCavOnDone OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::Unload, FromFString(Model), std::string(), cavcore::Error(), CavTellDone(OnDone));
}

FCavCallHandle UCavRuntimeSubsystem::RemoveModel(const FString& Model, FCavOnDone OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::Remove, FromFString(Model), std::string(), cavcore::Error(), CavTellDone(OnDone));
}

FCavCallHandle UCavRuntimeSubsystem::ResetSession(const FString& Session, FCavOnDone OnDone)
{
	return Impl->Start(CurrentConfig, cavcore::Op::SessionReset, FromFString(Session), std::string(), cavcore::Error(), CavTellDone(OnDone));
}

static cavcore::Op CavOperation(ECavOperation Operation)
{
	switch (Operation)
	{
	case ECavOperation::Chat: return cavcore::Op::Chat;
	case ECavOperation::Decide: return cavcore::Op::Decide;
	case ECavOperation::Embed: return cavcore::Op::Embed;
	case ECavOperation::Transcribe: return cavcore::Op::Transcribe;
	case ECavOperation::Speak: return cavcore::Op::Speak;
	case ECavOperation::Segment: return cavcore::Op::Segment;
	case ECavOperation::Infer: return cavcore::Op::Infer;
	case ECavOperation::Catalog: return cavcore::Op::SourcesCatalog;
	case ECavOperation::SourceCatalog: return cavcore::Op::Catalog;
	case ECavOperation::Installed: return cavcore::Op::Installed;
	case ECavOperation::DeviceInfo: return cavcore::Op::DeviceInfo;
	case ECavOperation::License: return cavcore::Op::License;
	case ECavOperation::ReadFile: return cavcore::Op::ReadFile;
	}
	return cavcore::Op::DeviceInfo;
}

FCavCallHandle UCavRuntimeSubsystem::CallJson(ECavOperation Operation, const FString& Target, const FString& Json, FCavOnJson OnDone)
{
	return Impl->Start(CurrentConfig, CavOperation(Operation), FromFString(Target), FromFString(Json), cavcore::Error(),
		[OnDone](const cavcore::Reply& Reply) { OnDone.ExecuteIfBound(ToFString(Reply.Raw), ToUnreal(Reply.Failure)); });
}

bool UCavRuntimeSubsystem::Cancel(const FCavCallHandle& Handle)
{
	return Handle.IsValid() && Impl->Client && Impl->Client->Cancel(Handle.Id);
}

void UCavRuntimeSubsystem::CancelAll()
{
	if (Impl->Client)
	{
		Impl->Client->CancelAll();
	}
}

int32 UCavRuntimeSubsystem::GetPendingCalls() const
{
	return Impl->Client ? static_cast<int32>(Impl->Client->Pending()) : 0;
}
