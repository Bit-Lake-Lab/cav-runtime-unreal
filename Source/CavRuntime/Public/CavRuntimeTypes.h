// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "CavRuntimeTypes.generated.h"

/** Why a call failed. An empty Code means that it did not. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavError
{
	GENERATED_BODY()

	/** The runtime's code: MESH-E-NO-SPACE, MESH-E-SOURCE-UNREACHABLE, MESH-E-NOT-FOUND, MESH-E-CANCELLED...
	 *  Those of this plugin start with CAV-E. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Code;

	/** What happened, in English, for a log. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Message;

	bool IsError() const { return !Code.IsEmpty(); }
	bool IsCancelled() const { return Code == TEXT("MESH-E-CANCELLED"); }
};

/** A call that was started, to cancel it. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavCallHandle
{
	GENERATED_BODY()

	bool IsValid() const { return Id != 0; }

	int64 Id = 0;
};

UENUM(BlueprintType)
enum class ECavDevice : uint8
{
	/** The GPU where the runtime expects it to be faster than the CPU, else the CPU. */
	Auto,
	Cpu,
	/** Fails where there is no GPU the runtime can use. */
	Gpu
};

/** How the runtime is opened. The project's settings fill it in; see UCavRuntimeSubsystem::Configure. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavRuntimeConfig
{
	GENERATED_BODY()

	/** Where models are kept. Empty: Saved/CavRuntime, in the player's folder for this game. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString DataDirectory;

	/** The model catalog: a URL, a file:// URL or a path. Empty: none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Catalog;

	/** A CAVS DB repository with models of your own: a URL or a folder. Empty: none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Source;

	/** Bearer token for Source. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString SourceToken;

	/** Rules that every model from Source must meet, such as "signed-by <hex key>". */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	TArray<FString> Requires;

	/** The folder of the models that ship with the game, inside Content. Empty: none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString BundledModelsDirectory;

	/** Calls that run at the same time; the others wait for their turn. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MaxConcurrentCalls = 4;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavEnsureOptions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	ECavDevice Device = ECavDevice::Auto;

	/** CPU threads. 0: the runtime decides. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (ClampMin = "0"))
	int32 Threads = 0;

	/** Context length, in tokens. 0: the model's. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (ClampMin = "0"))
	int32 ContextLength = 0;

	/** Install the catalog's newer version when there is one. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	bool bUpdate = false;

	/** More options, as a JSON object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	FString ExtraJson;
};

/** A step of making a model ready. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Model;

	/** resolve, download, verify, convert, check, cleanup or load. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Phase;

	/** Bytes while downloading, steps otherwise. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 Done = 0;

	/** 0 when it is not known. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 Total = 0;

	/** Done / Total, from 0 to 1, of this phase. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float Fraction = 0.0f;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavReadyModel
{
	GENERATED_BODY()

	/** The model's exact version. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Model;

	/** What it runs on, for instance "metal" or "cpu (avx2, 8 threads)". */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Device;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 BytesFetched = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 LoadMs = 0;
};

/** A tool the model asks the game to use. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavToolCall
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Id;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Name;

	/** A JSON object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString ArgumentsJson;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavChatMessage
{
	GENERATED_BODY()

	FCavChatMessage() = default;
	FCavChatMessage(const FString& InRole, const FString& InContent) : Role(InRole), Content(InContent) {}

	/** system, user, assistant or tool. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Role = TEXT("user");

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (MultiLine = "true"))
	FString Content;

	/** Pictures for a model that sees, as data URLs (see Make Data Url). */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	TArray<FString> Images;

	/** The tools an assistant's message called. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	TArray<FCavToolCall> ToolCalls;

	/** The call a tool's message answers. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	FString ToolCallId;
};

/** Something the game can do for the model. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavTool
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Name;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Description;

	/** The JSON Schema of its arguments. Empty: it has none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (MultiLine = "true"))
	FString ParametersJson;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavChatRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	TArray<FCavChatMessage> Messages;

	/** 0: until the model ends its answer. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (ClampMin = "0"))
	int32 MaxTokens = 256;

	/** 0 always takes the likeliest word. Below 0: the runtime decides. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	float Temperature = -1.0f;

	/** A name of yours for the conversation. The runtime keeps what it computed for it, so that
	 *  the next turn is quicker. Send the whole conversation in Messages all the same. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Session;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	TArray<FCavTool> Tools;

	/** 0: the runtime decides. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime", meta = (ClampMin = "0", ClampMax = "1"))
	float TopP = 0.0f;

	/** 0: the runtime decides. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime", meta = (ClampMin = "0"))
	int32 TopK = 0;

	/** The same seed gives the same answer. Below 0: none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	int64 Seed = -1;

	/** Texts that end the answer. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	TArray<FString> Stop;

	/** The thinking mode of the models that have one. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	bool bReasoning = false;

	/** More fields of the request, as a JSON object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	FString ExtraJson;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavChatResponse
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Text;

	/** The model's thoughts, with bReasoning. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Reasoning;

	/** stop, length or tool_calls. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString FinishReason;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FCavToolCall> ToolCalls;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int32 PromptTokens = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int32 CompletionTokens = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float TokensPerSecond = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float FirstTokenMs = 0.0f;

	/** The runtime's whole response. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString RawJson;
};

UENUM(BlueprintType)
enum class ECavQuestionType : uint8
{
	/** How likely it is that something is so. */
	Noul,
	/** One of the options, or several of them with Allow Multiple. */
	Choice,
	/** How far along the options, from the first (0) to the last. */
	Score,
	/** The parts of the state that are each option, for the models that find them. */
	Entities
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavOption
{
	GENERATED_BODY()

	FCavOption() = default;
	FCavOption(const FString& InName, const FString& InMeaning = FString()) : Name(InName), Meaning(InMeaning) {}

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Name;

	/** What the option means, for the model. May be empty. A score's levels have none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Meaning;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavQuestion
{
	GENERATED_BODY()

	/** A name of yours, which its answer carries. Each question's is different. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	FString Id;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	ECavQuestionType Type = ECavQuestionType::Choice;

	/** What is being asked. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (MultiLine = "true"))
	FString Instructions;

	/** The options of a choice, the levels of a score from lowest to highest, the kinds of entity. A noul needs none. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	TArray<FCavOption> Options;

	/** For a choice of any number of options. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	bool bAllowMultiple = false;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavDecideRequest
{
	GENERATED_BODY()

	/** What is going on: text, or a JSON object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime", meta = (MultiLine = "true"))
	FString State;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "CAV Runtime")
	TArray<FCavQuestion> Questions;

	/** Pictures for a model that sees, as data URLs. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	TArray<FString> Images;

	/** More fields of the request, as a JSON object. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, AdvancedDisplay, Category = "CAV Runtime")
	FString ExtraJson;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavEntity
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float Score = 0.0f;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavAnswer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	ECavQuestionType Type = ECavQuestionType::Choice;

	/** A noul's probability, from 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float Noul = 0.0f;

	/** The option chosen. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Choice;

	/** The options chosen, with Allow Multiple. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FString> Choices;

	/** From 0, the first level, to the number of levels less one. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float Score = 0.0f;

	/** How sure the model is of a choice or a score, from 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float Confidence = 0.0f;

	/** Of every option of a choice, by its name; of every level of a score, by its number. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TMap<FString, float> Probabilities;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FCavEntity> Entities;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavDecideResponse
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FCavAnswer> Answers;

	/** The runtime's whole response. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString RawJson;

	/** The answer to a question, or null. */
	const FCavAnswer* Find(const FString& Id) const;
};

/** What a text means, as a vector: near texts have near vectors (see Similarity). */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavEmbedding
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<float> Values;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavTimedText
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float StartSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float EndSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavTranscript
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Text;

	/** The sentences. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FCavTimedText> Segments;

	/** The words, when timestamps are asked for. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FCavTimedText> Words;
};

/** Sound a model made. Make Sound Wave turns it into something to play. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavSpeech
{
	GENERATED_BODY()

	/** 16-bit little-endian samples, channels interleaved. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<uint8> Pcm;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int32 SampleRate = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int32 NumChannels = 0;

	/** The voices the model has. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FString> Voices;
};

/** A model of the catalog, or one on this machine. */
USTRUCT(BlueprintType)
struct CAVRUNTIME_API FCavModelInfo
{
	GENERATED_BODY()

	/** What the other calls name it by. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Id;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Description;

	/** chat, speech_to_text, text_to_speech... */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString Kind;

	/** The publisher's licence: read it before you ship a game that uses the model. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	FString License;

	/** What it can do: text, vision, tools, reasoning... */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	TArray<FString> Capabilities;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 DownloadBytes = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int64 BytesOnDisk = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	int32 ContextLength = 0;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	float MinRamGb = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	bool bInstalled = false;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	bool bLoaded = false;

	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	bool bUpdateAvailable = false;

	/** Whether this version of the runtime can run it. */
	UPROPERTY(BlueprintReadOnly, Category = "CAV Runtime")
	bool bSupported = true;
};

/** The runtime's calls, for UCavRuntimeSubsystem::CallJson. */
UENUM(BlueprintType)
enum class ECavOperation : uint8
{
	/** Target: model. Json: an OpenAI chat request. */
	Chat,
	/** Target: model. Json: {"state", "questions"}. */
	Decide,
	/** Target: model. Json: {"input"}. */
	Embed,
	/** Target: model. Json: {"audio": {"data"}}. */
	Transcribe,
	/** Target: model. Json: {"input", "voice", "speed"}. */
	Speak,
	/** Target: model. Json: {"image": {"data"}, "points"}. */
	Segment,
	/** Target: model. Json: tensors by name. */
	Infer,
	/** The model catalog. */
	Catalog,
	/** The models of your own Source. */
	SourceCatalog,
	/** The models on this machine. */
	Installed,
	/** The runtime, the CPU, the GPUs and the memory. */
	DeviceInfo,
	/** Target: a catalog model. */
	License,
	/** Target: a file of your own Source. */
	ReadFile
};
