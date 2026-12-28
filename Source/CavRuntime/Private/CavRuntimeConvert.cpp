// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeConvert.h"

namespace CavConvert
{

FString ToFString(const std::string& Text)
{
	const FUTF8ToTCHAR Converted(Text.data(), static_cast<int32>(Text.size()));
	FString Out;
	Out.AppendChars(Converted.Get(), Converted.Length());
	return Out;
}

std::string FromFString(const FString& Text)
{
	const FTCHARToUTF8 Converted(*Text, Text.Len());
	return std::string(reinterpret_cast<const char*>(Converted.Get()), static_cast<std::size_t>(Converted.Length()));
}

static TArray<FString> ToStrings(const std::vector<std::string>& In)
{
	TArray<FString> Out;
	Out.Reserve(static_cast<int32>(In.size()));
	for (const std::string& Text : In)
	{
		Out.Add(ToFString(Text));
	}
	return Out;
}

static std::vector<std::string> FromStrings(const TArray<FString>& In)
{
	std::vector<std::string> Out;
	Out.reserve(static_cast<std::size_t>(In.Num()));
	for (const FString& Text : In)
	{
		Out.push_back(FromFString(Text));
	}
	return Out;
}

static TArray<FCavTimedText> ToTimed(const std::vector<cavcore::TimedText>& In)
{
	TArray<FCavTimedText> Out;
	for (const cavcore::TimedText& T : In)
	{
		FCavTimedText& One = Out.AddDefaulted_GetRef();
		One.Text = ToFString(T.Text);
		One.StartSeconds = static_cast<float>(T.StartMs) / 1000.0f;
		One.EndSeconds = static_cast<float>(T.EndMs) / 1000.0f;
	}
	return Out;
}

FCavError ToUnreal(const cavcore::Error& In)
{
	FCavError Out;
	Out.Code = ToFString(In.Code);
	Out.Message = ToFString(In.Message);
	return Out;
}

FCavProgress ToUnreal(const cavcore::Progress& In)
{
	FCavProgress Out;
	Out.Model = ToFString(In.Model);
	Out.Phase = ToFString(In.Phase);
	Out.Done = In.Done;
	Out.Total = In.Total;
	Out.Fraction = In.Total > 0 ? static_cast<float>(static_cast<double>(In.Done) / static_cast<double>(In.Total)) : 0.0f;
	return Out;
}

FCavReadyModel ToUnreal(const cavcore::ReadyModel& In)
{
	FCavReadyModel Out;
	Out.Model = ToFString(In.Model);
	Out.Device = ToFString(In.Device);
	Out.BytesFetched = In.BytesFetched;
	Out.LoadMs = In.LoadMs;
	return Out;
}

FCavChatResponse ToUnreal(const cavcore::ChatResponse& In)
{
	FCavChatResponse Out;
	Out.Text = ToFString(In.Text);
	Out.Reasoning = ToFString(In.Reasoning);
	Out.FinishReason = ToFString(In.FinishReason);
	for (const cavcore::ToolCall& Call : In.ToolCalls)
	{
		FCavToolCall& One = Out.ToolCalls.AddDefaulted_GetRef();
		One.Id = ToFString(Call.Id);
		One.Name = ToFString(Call.Name);
		One.ArgumentsJson = ToFString(Call.Arguments);
	}
	Out.PromptTokens = In.PromptTokens;
	Out.CompletionTokens = In.CompletionTokens;
	Out.TokensPerSecond = static_cast<float>(In.TokensPerSecond);
	Out.FirstTokenMs = static_cast<float>(In.FirstTokenMs);
	return Out;
}

static ECavQuestionType ToUnreal(cavcore::QuestionType In)
{
	switch (In)
	{
	case cavcore::QuestionType::Noul: return ECavQuestionType::Noul;
	case cavcore::QuestionType::Score: return ECavQuestionType::Score;
	case cavcore::QuestionType::Entities: return ECavQuestionType::Entities;
	case cavcore::QuestionType::Choice: break;
	}
	return ECavQuestionType::Choice;
}

FCavDecideResponse ToUnreal(const cavcore::DecideResponse& In)
{
	FCavDecideResponse Out;
	for (const cavcore::Answer& A : In.Answers)
	{
		FCavAnswer& One = Out.Answers.AddDefaulted_GetRef();
		One.Id = ToFString(A.Id);
		One.Type = ToUnreal(A.Type);
		One.Noul = static_cast<float>(A.Noul);
		One.Choice = ToFString(A.Choice);
		One.Choices = ToStrings(A.Choices);
		One.Score = static_cast<float>(A.Score);
		One.Confidence = static_cast<float>(A.Confidence);
		for (const auto& Probability : A.Probabilities)
		{
			One.Probabilities.Add(ToFString(Probability.first), static_cast<float>(Probability.second));
		}
		for (const cavcore::Entity& E : A.Entities)
		{
			FCavEntity& Found = One.Entities.AddDefaulted_GetRef();
			Found.Label = ToFString(E.Label);
			Found.Text = ToFString(E.Text);
			Found.Score = static_cast<float>(E.Score);
		}
	}
	return Out;
}

FCavTranscript ToUnreal(const cavcore::Transcript& In)
{
	FCavTranscript Out;
	Out.Text = ToFString(In.Text);
	Out.Segments = ToTimed(In.Segments);
	Out.Words = ToTimed(In.Words);
	return Out;
}

FCavSpeech ToUnreal(const cavcore::Pcm& In, const std::vector<std::string>& Voices)
{
	FCavSpeech Out;
	// Every platform of the engine is little-endian.
	Out.Pcm.Append(reinterpret_cast<const uint8*>(In.Samples.data()), static_cast<int32>(In.Samples.size() * sizeof(int16)));
	Out.SampleRate = In.SampleRate;
	Out.NumChannels = In.Channels;
	Out.Voices = ToStrings(Voices);
	return Out;
}

TArray<FCavEmbedding> ToUnreal(const std::vector<std::vector<float>>& In)
{
	TArray<FCavEmbedding> Out;
	for (const std::vector<float>& Vector : In)
	{
		Out.AddDefaulted_GetRef().Values.Append(Vector.data(), static_cast<int32>(Vector.size()));
	}
	return Out;
}

TArray<FCavModelInfo> ToUnreal(const std::vector<cavcore::InstalledModel>& In)
{
	TArray<FCavModelInfo> Out;
	for (const cavcore::InstalledModel& M : In)
	{
		FCavModelInfo& One = Out.AddDefaulted_GetRef();
		One.Id = ToFString(M.Model);
		One.Name = One.Id;
		One.BytesOnDisk = M.BytesOnDisk;
		One.bLoaded = M.bLoaded;
		One.bInstalled = true;
	}
	return Out;
}

TArray<FCavModelInfo> ToUnreal(const std::vector<cavcore::CatalogModel>& In)
{
	TArray<FCavModelInfo> Out;
	for (const cavcore::CatalogModel& M : In)
	{
		FCavModelInfo& One = Out.AddDefaulted_GetRef();
		One.Id = ToFString(M.Id);
		One.Name = ToFString(M.Name);
		One.Description = ToFString(M.Description);
		One.Kind = ToFString(M.Kind);
		One.License = ToFString(M.License);
		One.Capabilities = ToStrings(M.Capabilities);
		One.DownloadBytes = M.DownloadBytes;
		One.ContextLength = M.ContextLength;
		One.MinRamGb = static_cast<float>(M.MinRamGb);
		One.bInstalled = M.bInstalled;
		One.bUpdateAvailable = M.bUpdateAvailable;
		One.bSupported = M.bSupported;
	}
	return Out;
}

cavcore::EnsureOptions FromUnreal(const FCavEnsureOptions& In)
{
	cavcore::EnsureOptions Out;
	Out.bUpdate = In.bUpdate;
	Out.Device = In.Device == ECavDevice::Cpu ? "cpu" : In.Device == ECavDevice::Gpu ? "gpu" : "";
	Out.Threads = In.Threads;
	Out.Context = In.ContextLength;
	Out.Extra = FromFString(In.ExtraJson);
	return Out;
}

cavcore::ChatRequest FromUnreal(const FCavChatRequest& In)
{
	cavcore::ChatRequest Out;
	for (const FCavChatMessage& M : In.Messages)
	{
		cavcore::ChatMessage One;
		One.Role = FromFString(M.Role);
		One.Content = FromFString(M.Content);
		One.Images = FromStrings(M.Images);
		for (const FCavToolCall& Call : M.ToolCalls)
		{
			One.ToolCalls.push_back(cavcore::ToolCall{FromFString(Call.Id), FromFString(Call.Name), FromFString(Call.ArgumentsJson)});
		}
		One.ToolCallId = FromFString(M.ToolCallId);
		Out.Messages.push_back(std::move(One));
	}
	Out.MaxTokens = In.MaxTokens;
	Out.Temperature = In.Temperature;
	Out.TopP = In.TopP;
	Out.TopK = In.TopK;
	Out.Seed = In.Seed;
	Out.Stop = FromStrings(In.Stop);
	Out.Session = FromFString(In.Session);
	Out.bReasoning = In.bReasoning;
	for (const FCavTool& T : In.Tools)
	{
		Out.Tools.push_back(cavcore::Tool{FromFString(T.Name), FromFString(T.Description), FromFString(T.ParametersJson)});
	}
	Out.Extra = FromFString(In.ExtraJson);
	return Out;
}

cavcore::DecideRequest FromUnreal(const FCavDecideRequest& In)
{
	cavcore::DecideRequest Out;
	Out.State = FromFString(In.State);
	Out.Images = FromStrings(In.Images);
	for (const FCavQuestion& Q : In.Questions)
	{
		cavcore::Question One;
		One.Id = FromFString(Q.Id);
		One.Type = Q.Type == ECavQuestionType::Noul ? cavcore::QuestionType::Noul
			: Q.Type == ECavQuestionType::Score ? cavcore::QuestionType::Score
			: Q.Type == ECavQuestionType::Entities ? cavcore::QuestionType::Entities
			: cavcore::QuestionType::Choice;
		One.Instructions = FromFString(Q.Instructions);
		for (const FCavOption& Option : Q.Options)
		{
			One.Options.emplace_back(FromFString(Option.Name), FromFString(Option.Meaning));
		}
		One.bMultiple = Q.bAllowMultiple;
		Out.Questions.push_back(std::move(One));
	}
	Out.Extra = FromFString(In.ExtraJson);
	return Out;
}

} // namespace CavConvert
