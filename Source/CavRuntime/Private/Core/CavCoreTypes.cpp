// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreTypes.h"

namespace cavcore
{

namespace types_detail
{

/** Adds the members of Extra, a JSON object, to Out. */
bool Merge(const std::string& Extra, Json& Out, Error& OutError)
{
	if (Extra.empty())
	{
		return true;
	}
	Json Parsed;
	std::string Why;
	if (!Json::Parse(Extra, Parsed, Why) || !Parsed.IsObject())
	{
		OutError = Error{"CAV-E-REQUEST", "the extra JSON is not an object" + (Why.empty() ? Why : ": " + Why)};
		return false;
	}
	for (const Json::Member& M : Parsed.GetMembers())
	{
		Out.Set(M.first, M.second);
	}
	return true;
}

Json WriteToolCall(const ToolCall& Call)
{
	Json Function = Json::MakeObject();
	Function.Set("name", Call.Name).Set("arguments", Call.Arguments.empty() ? std::string("{}") : Call.Arguments);
	Json Out = Json::MakeObject();
	Out.Set("id", Call.Id).Set("type", "function").Set("function", std::move(Function));
	return Out;
}

Json WriteMessage(const ChatMessage& M)
{
	Json Out = Json::MakeObject();
	Out.Set("role", M.Role);
	if (M.Images.empty())
	{
		Out.Set("content", M.Content);
	}
	else
	{
		Json Parts = Json::MakeArray();
		for (const std::string& Image : M.Images)
		{
			Json Url = Json::MakeObject();
			Url.Set("url", Image);
			Json Part = Json::MakeObject();
			Part.Set("type", "image_url").Set("image_url", std::move(Url));
			Parts.Add(std::move(Part));
		}
		if (!M.Content.empty())
		{
			Json Part = Json::MakeObject();
			Part.Set("type", "text").Set("text", M.Content);
			Parts.Add(std::move(Part));
		}
		Out.Set("content", std::move(Parts));
	}
	if (!M.ToolCalls.empty())
	{
		Json Calls = Json::MakeArray();
		for (const ToolCall& Call : M.ToolCalls)
		{
			Calls.Add(WriteToolCall(Call));
		}
		Out.Set("tool_calls", std::move(Calls));
	}
	if (!M.ToolCallId.empty())
	{
		Out.Set("tool_call_id", M.ToolCallId);
	}
	return Out;
}

std::vector<std::string> Texts(const Json& In)
{
	std::vector<std::string> Out;
	for (const Json& Item : In.GetItems())
	{
		Out.push_back(Item.AsString());
	}
	return Out;
}

std::vector<TimedText> Timed(const Json& In)
{
	std::vector<TimedText> Out;
	for (const Json& Item : In.GetItems())
	{
		Out.push_back(TimedText{Item["text"].AsString(), Item["start_ms"].AsInt(), Item["end_ms"].AsInt()});
	}
	return Out;
}

} // namespace types_detail

bool EnsureOptions::ToJson(std::string& Out, Error& OutError) const
{
	Json O = Json::MakeObject();
	if (bUpdate)
	{
		O.Set("update", true);
	}
	if (!Device.empty())
	{
		O.Set("device", Device);
	}
	if (Threads > 0)
	{
		O.Set("threads", Threads);
	}
	if (Context > 0)
	{
		O.Set("context", Context);
	}
	if (!types_detail::Merge(Extra, O, OutError))
	{
		return false;
	}
	Out = O.Write();
	return true;
}

ReadyModel ReadyModel::FromJson(const Json& In)
{
	ReadyModel Out;
	Out.Model = In["model"].AsString();
	Out.Device = In["device"].AsString();
	Out.Engine = In["engine"].AsString();
	Out.BytesFetched = In["bytes_fetched"].AsInt();
	Out.LoadMs = In["load_ms"].AsInt();
	Out.bOffline = In["offline"].AsBool();
	return Out;
}

Progress Progress::FromJson(const Json& In)
{
	return Progress{In["model"].AsString(), In["phase"].AsString(), In["done"].AsInt(), In["total"].AsInt()};
}

bool ChatRequest::ToJson(std::string& Out, Error& OutError) const
{
	Json O = Json::MakeObject();
	Json List = Json::MakeArray();
	for (const ChatMessage& M : Messages)
	{
		List.Add(types_detail::WriteMessage(M));
	}
	O.Set("messages", std::move(List));
	if (MaxTokens > 0)
	{
		O.Set("max_tokens", MaxTokens);
	}
	if (Temperature >= 0.0)
	{
		O.Set("temperature", Temperature);
	}
	if (TopP > 0.0)
	{
		O.Set("top_p", TopP);
	}
	if (TopK > 0)
	{
		O.Set("top_k", TopK);
	}
	if (Seed >= 0)
	{
		O.Set("seed", Seed);
	}
	if (!Stop.empty())
	{
		Json Words = Json::MakeArray();
		for (const std::string& Word : Stop)
		{
			Words.Add(Word);
		}
		O.Set("stop", std::move(Words));
	}
	if (!Session.empty())
	{
		O.Set("session", Session);
	}
	if (bReasoning)
	{
		O.Set("reasoning", true);
	}
	if (!Tools.empty())
	{
		Json List2 = Json::MakeArray();
		for (const Tool& T : Tools)
		{
			Json Function = Json::MakeObject();
			Function.Set("name", T.Name).Set("description", T.Description);
			Json Schema;
			std::string Why;
			if (T.Parameters.empty())
			{
				Schema.Set("type", "object").Set("properties", Json::MakeObject());
			}
			else if (!Json::Parse(T.Parameters, Schema, Why) || !Schema.IsObject())
			{
				OutError = Error{"CAV-E-REQUEST", "the parameters of the tool '" + T.Name + "' are not a JSON object"};
				return false;
			}
			Function.Set("parameters", std::move(Schema));
			Json Entry = Json::MakeObject();
			Entry.Set("type", "function").Set("function", std::move(Function));
			List2.Add(std::move(Entry));
		}
		O.Set("tools", std::move(List2));
	}
	if (!types_detail::Merge(Extra, O, OutError))
	{
		return false;
	}
	if (O["messages"].Size() == 0)
	{
		OutError = Error{"CAV-E-REQUEST", "the chat has no messages"};
		return false;
	}
	Out = O.Write();
	return true;
}

ChatResponse ChatResponse::FromJson(const Json& In)
{
	ChatResponse Out;
	const Json& First = In["choices"].At(0);
	const Json& Message = First["message"];
	Out.Text = Message["content"].AsString();
	Out.Reasoning = Message["reasoning_content"].AsString();
	Out.FinishReason = First["finish_reason"].AsString();
	for (const Json& Call : Message["tool_calls"].GetItems())
	{
		const Json& Arguments = Call["function"]["arguments"];
		Out.ToolCalls.push_back(ToolCall{Call["id"].AsString(), Call["function"]["name"].AsString(),
			Arguments.IsString() ? Arguments.AsString() : Arguments.Write()});
	}
	Out.PromptTokens = static_cast<int>(In["usage"]["prompt_tokens"].AsInt());
	Out.CompletionTokens = static_cast<int>(In["usage"]["completion_tokens"].AsInt());
	Out.TokensPerSecond = In["mesh"]["timings"]["decode_tps"].AsDouble();
	Out.FirstTokenMs = In["mesh"]["timings"]["ttft_ms"].AsDouble();
	Out.Device = In["mesh"]["device"].AsString();
	return Out;
}

bool DecideRequest::ToJson(std::string& Out, Error& OutError) const
{
	Json O = Json::MakeObject();
	Json Parsed;
	std::string Why;
	// Text that happens to be a JSON object is a state with fields.
	if (!State.empty() && State[0] == '{' && Json::Parse(State, Parsed, Why) && Parsed.IsObject())
	{
		O.Set("state", std::move(Parsed));
	}
	else
	{
		O.Set("state", State);
	}
	if (!Images.empty())
	{
		Json List = Json::MakeArray();
		for (const std::string& Image : Images)
		{
			List.Add(Image);
		}
		O.Set("images", std::move(List));
	}
	Json All = Json::MakeObject();
	for (const Question& Q : Questions)
	{
		if (Q.Id.empty() || All.Has(Q.Id.c_str()))
		{
			OutError = Error{"CAV-E-REQUEST", "every question needs an id of its own"};
			return false;
		}
		Json Entry = Json::MakeObject();
		Entry.Set("type", Q.Type == QuestionType::Noul ? "noul" : Q.Type == QuestionType::Score ? "score"
				: Q.Type == QuestionType::Entities ? "entities" : "choice");
		if (!Q.Instructions.empty())
		{
			Entry.Set("instructions", Q.Instructions);
		}
		if (Q.Type == QuestionType::Score)
		{
			Json Levels = Json::MakeArray();
			for (const auto& Option : Q.Options)
			{
				Levels.Add(Option.first);
			}
			Entry.Set("criteria", std::move(Levels));
		}
		else if (!Q.Options.empty())
		{
			Json Criteria = Json::MakeObject();
			for (const auto& Option : Q.Options)
			{
				Criteria.Set(Option.first, Option.second.empty() ? Json() : Json(Option.second));
			}
			Entry.Set("criteria", std::move(Criteria));
		}
		if (Q.bMultiple)
		{
			Entry.Set("multiple", true);
		}
		All.Set(Q.Id, std::move(Entry));
	}
	O.Set("questions", std::move(All));
	if (!types_detail::Merge(Extra, O, OutError))
	{
		return false;
	}
	if (O["questions"].Size() == 0)
	{
		OutError = Error{"CAV-E-REQUEST", "there are no questions to decide"};
		return false;
	}
	Out = O.Write();
	return true;
}

DecideResponse DecideResponse::FromJson(const Json& In)
{
	DecideResponse Out;
	for (const Json::Member& M : In["answers"].GetMembers())
	{
		const Json& A = M.second;
		const std::string& Type = A["type"].AsString();
		Answer One;
		One.Id = M.first;
		One.Type = Type == "noul" ? QuestionType::Noul : Type == "score" ? QuestionType::Score
			: Type == "entities" ? QuestionType::Entities : QuestionType::Choice;
		One.Noul = A["noul"].AsDouble();
		One.Choice = A["choice"].AsString();
		One.Choices = types_detail::Texts(A["choices"]);
		One.Score = A["score"].AsDouble();
		One.Confidence = A["confidence"].AsDouble();
		for (const Json::Member& P : A["probabilities"].GetMembers())
		{
			// A score's are by the number of the level, and the legend has the levels' names.
			const Json& Level = A["legend"][P.first.c_str()];
			One.Probabilities.emplace_back(Level.IsString() ? Level.AsString() : P.first, P.second.AsDouble());
		}
		for (const Json& E : A["entities"].GetItems())
		{
			One.Entities.push_back(Entity{E["label"].AsString(), E["text"].AsString(), static_cast<int>(E["start"].AsInt()),
				static_cast<int>(E["end"].AsInt()), E["score"].AsDouble()});
		}
		Out.Answers.push_back(std::move(One));
	}
	return Out;
}

std::string EmbedRequest(const std::vector<std::string>& Inputs)
{
	Json List = Json::MakeArray();
	for (const std::string& Input : Inputs)
	{
		List.Add(Input);
	}
	Json O = Json::MakeObject();
	O.Set("input", std::move(List));
	return O.Write();
}

std::vector<std::vector<float>> EmbeddingsFromJson(const Json& In)
{
	const std::vector<Json>& Data = In["data"].GetItems();
	std::vector<std::vector<float>> Out(Data.size());
	for (std::size_t I = 0; I < Data.size(); ++I)
	{
		const std::size_t Index = static_cast<std::size_t>(Data[I]["index"].AsInt(static_cast<std::int64_t>(I)));
		if (Index >= Out.size())
		{
			continue;
		}
		for (const Json& Value : Data[I]["embedding"].GetItems())
		{
			Out[Index].push_back(static_cast<float>(Value.AsDouble()));
		}
	}
	return Out;
}

Transcript Transcript::FromJson(const Json& In)
{
	Transcript Out;
	Out.Text = In["text"].AsString();
	Out.Segments = types_detail::Timed(In["segments"]);
	Out.Words = types_detail::Timed(In["words"]);
	return Out;
}

std::string TranscribeRequest(const std::vector<std::uint8_t>& Wav, const std::string& Language, bool bTimestamps)
{
	Json Audio = Json::MakeObject();
	Audio.Set("data", EncodeBase64(Wav.data(), Wav.size()));
	Json O = Json::MakeObject();
	O.Set("audio", std::move(Audio));
	if (!Language.empty())
	{
		O.Set("language", Language);
	}
	if (bTimestamps)
	{
		O.Set("timestamps", true);
	}
	return O.Write();
}

std::string SpeakRequest(const std::string& Text, const std::string& Voice, double Speed)
{
	Json O = Json::MakeObject();
	O.Set("input", Text);
	if (!Voice.empty())
	{
		O.Set("voice", Voice);
	}
	if (Speed > 0.0)
	{
		O.Set("speed", Speed);
	}
	return O.Write();
}

bool SpeechFromJson(const Json& In, Pcm& Out, std::vector<std::string>& OutVoices, Error& OutError)
{
	OutVoices.clear();
	for (const Json& Voice : In["voices"].GetItems())
	{
		// A name, or an object that has one.
		const std::string& Id = Voice["id"].AsString();
		OutVoices.push_back(Voice.IsString() ? Voice.AsString() : Id.empty() ? Voice["name"].AsString() : Id);
	}
	std::vector<std::uint8_t> Wav;
	std::string Why = "the sound is not base64";
	if (!DecodeBase64(In["audio"]["data"].AsString(), Wav) || !ReadWav(Wav.data(), Wav.size(), Out, Why))
	{
		OutError = Error{"CAV-E-AUDIO", Why};
		return false;
	}
	return true;
}

std::vector<InstalledModel> InstalledFromJson(const Json& In)
{
	std::vector<InstalledModel> Out;
	for (const Json& M : In["models"].GetItems())
	{
		InstalledModel One;
		One.Model = M["model"].AsString();
		One.Ref = M.Has("ref") ? M["ref"].AsString() : One.Model;
		One.BytesOnDisk = M["bytes_on_disk"].AsInt();
		One.bLoaded = M["loaded"].AsBool();
		Out.push_back(std::move(One));
	}
	return Out;
}

std::vector<CatalogModel> CatalogFromJson(const Json& In)
{
	std::vector<CatalogModel> Out;
	for (const Json& M : In["models"].GetItems())
	{
		CatalogModel One;
		One.Id = M["id"].AsString();
		One.Name = M["name"].AsString();
		One.Description = M["description"].AsString();
		One.Kind = M["kind"].AsString();
		One.License = M["license"].AsString();
		One.DownloadBytes = M["download_bytes"].AsInt();
		One.ContextLength = static_cast<int>(M["context_length"].AsInt());
		One.MinRamGb = M["min_ram_gb"].AsDouble();
		One.bInstalled = M["installed"].AsBool();
		One.bUpdateAvailable = M["update_available"].AsBool();
		One.bSupported = M["missing_features"].Size() == 0;
		for (const Json::Member& C : M["capabilities"].GetMembers())
		{
			if (C.second.AsBool())
			{
				One.Capabilities.push_back(C.first);
			}
		}
		Out.push_back(std::move(One));
	}
	return Out;
}

} // namespace cavcore
