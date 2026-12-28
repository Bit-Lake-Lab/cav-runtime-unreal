// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CavCoreJson.h"
#include "CavCoreRuntime.h"
#include "CavCoreText.h"

#include <string>
#include <utility>
#include <vector>

// The requests and answers of the runtime, typed. Extra takes any other field of a request, as
// the JSON object it is given in, and wins over the typed fields.
namespace cavcore
{

struct EnsureOptions
{
	bool bUpdate = false;
	std::string Device; // "cpu", "gpu", "auto"; empty: the runtime's choice
	int Threads = 0;    // 0: the runtime's choice
	int Context = 0;    // 0: the model's
	std::string Extra;

	bool ToJson(std::string& Out, Error& OutError) const;
};

struct ReadyModel
{
	std::string Model;
	std::string Device;
	std::string Engine;
	std::int64_t BytesFetched = 0;
	std::int64_t LoadMs = 0;
	bool bOffline = false;

	static ReadyModel FromJson(const Json& In);
};

struct Progress
{
	std::string Model;
	std::string Phase;
	std::int64_t Done = 0;
	std::int64_t Total = 0; // 0: not known

	static Progress FromJson(const Json& In);
};

struct ToolCall
{
	std::string Id;
	std::string Name;
	std::string Arguments; // a JSON object
};

struct ChatMessage
{
	std::string Role;
	std::string Content;
	std::vector<std::string> Images; // data URLs
	std::vector<ToolCall> ToolCalls; // of an assistant's turn
	std::string ToolCallId;          // of a tool's answer
};

struct Tool
{
	std::string Name;
	std::string Description;
	std::string Parameters; // a JSON Schema; empty: none
};

struct ChatRequest
{
	std::vector<ChatMessage> Messages;
	int MaxTokens = 0;         // 0: the runtime's
	double Temperature = -1.0; // below 0: the runtime's
	double TopP = 0.0;         // 0: the runtime's
	int TopK = 0;              // 0: the runtime's
	std::int64_t Seed = -1;    // below 0: none
	std::vector<std::string> Stop;
	std::string Session;
	bool bReasoning = false;
	std::vector<Tool> Tools;
	std::string Extra;

	bool ToJson(std::string& Out, Error& OutError) const;
};

struct ChatResponse
{
	std::string Text;
	std::string Reasoning;
	std::string FinishReason;
	std::vector<ToolCall> ToolCalls;
	int PromptTokens = 0;
	int CompletionTokens = 0;
	double TokensPerSecond = 0.0;
	double FirstTokenMs = 0.0;
	std::string Device;

	static ChatResponse FromJson(const Json& In);
};

enum class QuestionType
{
	Noul,
	Choice,
	Score,
	Entities
};

struct Question
{
	std::string Id;
	QuestionType Type = QuestionType::Choice;
	std::string Instructions;
	/** The options of a choice (or the labels of entities) and what each means, or empty; the
	 *  levels of a score, lowest first; for a noul nothing, or "true" and "false". */
	std::vector<std::pair<std::string, std::string>> Options;
	bool bMultiple = false; // a choice of any number of options
};

struct DecideRequest
{
	std::string State; // text, or a JSON object
	std::vector<std::string> Images; // data URLs
	std::vector<Question> Questions;
	std::string Extra;

	bool ToJson(std::string& Out, Error& OutError) const;
};

struct Entity
{
	std::string Label;
	std::string Text;
	int Start = 0;
	int End = 0;
	double Score = 0.0;
};

struct Answer
{
	std::string Id;
	QuestionType Type = QuestionType::Choice;
	double Noul = 0.0;
	std::string Choice;
	std::vector<std::string> Choices;
	double Score = 0.0;
	double Confidence = 0.0;
	std::vector<std::pair<std::string, double>> Probabilities;
	std::vector<Entity> Entities;
};

struct DecideResponse
{
	std::vector<Answer> Answers;
	static DecideResponse FromJson(const Json& In);
};

std::string EmbedRequest(const std::vector<std::string>& Inputs);
/** One vector for each input, in the inputs' order. */
std::vector<std::vector<float>> EmbeddingsFromJson(const Json& In);

struct TimedText
{
	std::string Text;
	std::int64_t StartMs = 0;
	std::int64_t EndMs = 0;
};

struct Transcript
{
	std::string Text;
	std::vector<TimedText> Segments;
	std::vector<TimedText> Words;

	static Transcript FromJson(const Json& In);
};

std::string TranscribeRequest(const std::vector<std::uint8_t>& Wav, const std::string& Language, bool bTimestamps);
std::string SpeakRequest(const std::string& Text, const std::string& Voice, double Speed);
bool SpeechFromJson(const Json& In, Pcm& Out, std::vector<std::string>& OutVoices, Error& OutError);

struct InstalledModel
{
	std::string Model;
	std::string Ref;
	std::int64_t BytesOnDisk = 0;
	bool bLoaded = false;
};
std::vector<InstalledModel> InstalledFromJson(const Json& In);

struct CatalogModel
{
	std::string Id;
	std::string Name;
	std::string Description;
	std::string Kind;
	std::string License;
	std::int64_t DownloadBytes = 0;
	int ContextLength = 0;
	double MinRamGb = 0.0;
	bool bInstalled = false;
	bool bUpdateAvailable = false;
	bool bSupported = true; // this runtime has every feature it needs
	std::vector<std::string> Capabilities;
};
std::vector<CatalogModel> CatalogFromJson(const Json& In);

} // namespace cavcore
