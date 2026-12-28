// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// What needs no library: JSON, text, sound, and the typed requests and answers.

#include "CavCoreTypes.h"
#include "test_kit.h"

#include <clocale>
#include <cstring>
#include <limits>

using namespace cavcore;

static Json Read(const std::string& Text)
{
	Json Out;
	std::string Why;
	EXPECT(Json::Parse(Text, Out, Why));
	return Out;
}

static bool Refuses(const std::string& Text)
{
	Json Out;
	std::string Why;
	return !Json::Parse(Text, Out, Why) && !Why.empty() && Out.IsNull();
}

static void TestJson()
{
	const std::string Text = R"({"a":[1,-2,0.5,true,false,null,"x\"\\\n\u00e9\ud83c\udfae"],"b":{},"c":[]})";
	const Json V = Read(Text);
	EXPECT(V["a"].Size() == 7);
	EXPECT(V["a"].At(1).AsInt() == -2);
	EXPECT(V["a"].At(2).AsDouble() == 0.5);
	EXPECT(V["a"].At(6).AsString() == "x\"\\\n\xC3\xA9\xF0\x9F\x8E\xAE");
	EXPECT(V["nope"]["deeper"].At(3).IsNull());
	EXPECT(Read(V.Write()).Write() == V.Write());

	EXPECT(Read("9223372036854775807").AsInt() == std::numeric_limits<std::int64_t>::max());
	EXPECT(Read("18446744073709551616").AsDouble() == 18446744073709551616.0);
	EXPECT(Read("0.8569197058677673").AsDouble() == 0.8569197058677673);
	EXPECT(Read("1806.6722706355645").AsDouble() > 1806.67227 && Read("1806.6722706355645").AsDouble() < 1806.67228);
	EXPECT(Read("1e-3").AsDouble() == 0.001);
	EXPECT(Read("-1.5E+2").AsDouble() == -150.0);
	EXPECT(Read("1e-400").AsDouble() == 0.0);
	EXPECT(Read("0e999999999").AsDouble() == 0.0);
	EXPECT(Json(std::numeric_limits<double>::infinity()).Write() == "null");
	EXPECT(Json(0.1).Write() == "0.10000000000000001");
	EXPECT(Json(std::string("\x01\t")).Write() == "\"\\u0001\\t\"");
	EXPECT(Read("\"\\ud83c\"").AsString() == "\xEF\xBF\xBD");

	for (const char* Bad : {"", "{", "[1,]", "{\"a\"}", "{\"a\":1,}", "tru", "01x", "1.", "1e", "-", "\"a", "\"\\x\"", "[1] 2", "\"\\u12g4\"", "'a'"})
	{
		EXPECT(Refuses(Bad));
	}
	EXPECT(Refuses(std::string(100000, '[')));

	// A game may set the player's locale, where a decimal is written with a comma.
	if (std::setlocale(LC_ALL, "de_DE.UTF-8"))
	{
		EXPECT(Json(0.5).Write() == "0.5");
		EXPECT(Read("0.25").AsDouble() == 0.25);
		std::setlocale(LC_ALL, "C");
	}
}

static void TestText()
{
	const std::string Whole = "a\xC3\xB1\xE2\x82\xAC\xF0\x9F\x8E\xAEz";
	for (std::size_t Cut = 0; Cut <= Whole.size(); ++Cut)
	{
		Utf8Pieces P;
		const std::string First = P.Push(Whole.substr(0, Cut));
		const std::string Second = P.Push(Whole.substr(Cut));
		EXPECT(First + Second == Whole);
		EXPECT(First.empty() || (static_cast<unsigned char>(Second.empty() ? 'a' : Second[0]) & 0xC0) != 0x80);
		EXPECT(P.Finish().empty());
	}
	Utf8Pieces Cut;
	EXPECT(Cut.Push("\xF0\x9F").empty());
	EXPECT(Cut.Finish() == "\xF0\x9F");

	std::vector<std::uint8_t> Bytes;
	for (const char* Plain : {"", "f", "fo", "foo", "foob", "fooba", "foobar"})
	{
		EXPECT(DecodeBase64(EncodeBase64(Plain, std::strlen(Plain)), Bytes));
		EXPECT(std::string(Bytes.begin(), Bytes.end()) == Plain);
	}
	EXPECT(EncodeBase64("fooba", 5) == "Zm9vYmE=");
	EXPECT(DecodeBase64("data:audio/wav;base64,Zm9v", Bytes) && Bytes.size() == 3);
	EXPECT(!DecodeBase64("Zm9*", Bytes));
	EXPECT(!DecodeBase64("Zm9vY", Bytes));

	Pcm Sound;
	Sound.SampleRate = 22050;
	Sound.Channels = 2;
	Sound.Samples = {0, 1, -1, 32767, -32768, 1234};
	const std::vector<std::uint8_t> Wav = WriteWav(Sound);
	Pcm Back;
	std::string Why;
	EXPECT(Wav.size() == 44 + 12);
	EXPECT(ReadWav(Wav.data(), Wav.size(), Back, Why));
	EXPECT(Back.Samples == Sound.Samples && Back.SampleRate == 22050 && Back.Channels == 2);
	for (std::size_t Size = 0; Size < 44; ++Size)
	{
		EXPECT(!ReadWav(Wav.data(), Size, Back, Why)); // cut short: refused, nothing read past the end
	}
}

static void TestTypes()
{
	std::string Out;
	Error E;

	ChatRequest Chat;
	EXPECT(!Chat.ToJson(Out, E) && E.Code == "CAV-E-REQUEST");
	Chat.Messages.push_back(ChatMessage{"user", "hi", {}, {}, ""});
	Chat.MaxTokens = 8;
	Chat.Session = "npc";
	EXPECT(Chat.ToJson(Out, E));
	EXPECT(Out == R"({"messages":[{"role":"user","content":"hi"}],"max_tokens":8,"session":"npc"})");
	Chat.Extra = R"({"max_tokens":9,"min_p":0.5})";
	EXPECT(Chat.ToJson(Out, E));
	EXPECT(Read(Out)["max_tokens"].AsInt() == 9 && Read(Out)["min_p"].AsDouble() == 0.5);
	Chat.Extra = "[]";
	EXPECT(!Chat.ToJson(Out, E));
	Chat.Extra.clear();
	Chat.Tools.push_back(Tool{"open_door", "Opens it", ""});
	Chat.Messages.push_back(ChatMessage{"assistant", "", {}, {ToolCall{"c1", "open_door", ""}}, ""});
	Chat.Messages.push_back(ChatMessage{"tool", "done", {}, {}, "c1"});
	Chat.Messages.push_back(ChatMessage{"user", "look", {"data:image/png;base64,AA=="}, {}, ""});
	EXPECT(Chat.ToJson(Out, E));
	const Json Asked = Read(Out);
	EXPECT(Asked["tools"].At(0)["function"]["parameters"]["type"].AsString() == "object");
	EXPECT(Asked["messages"].At(1)["tool_calls"].At(0)["function"]["arguments"].AsString() == "{}");
	EXPECT(Asked["messages"].At(2)["tool_call_id"].AsString() == "c1");
	EXPECT(Asked["messages"].At(3)["content"].At(0)["image_url"]["url"].AsString() == "data:image/png;base64,AA==");
	Chat.Tools[0].Parameters = "{";
	EXPECT(!Chat.ToJson(Out, E));

	const ChatResponse Called = ChatResponse::FromJson(Read(R"({"choices":[{"finish_reason":"tool_calls","message":{"content":null,
		"tool_calls":[{"id":"c9","type":"function","function":{"name":"attack","arguments":"{\"target\":\"wolf\"}"}}]}}]})"));
	EXPECT(Called.Text.empty() && Called.FinishReason == "tool_calls");
	EXPECT(Called.ToolCalls.size() == 1 && Called.ToolCalls[0].Arguments == "{\"target\":\"wolf\"}");

	EnsureOptions Options;
	EXPECT(Options.ToJson(Out, E) && Out == "{}");
	Options.Device = "cpu";
	Options.Threads = 2;
	Options.bUpdate = true;
	EXPECT(Options.ToJson(Out, E) && Out == R"({"update":true,"device":"cpu","threads":2})");

	DecideRequest Decide;
	EXPECT(!Decide.ToJson(Out, E));
	Decide.State = "The player steals an apple.";
	Decide.Questions.push_back(Question{"act", QuestionType::Choice, "What does the guard do?", {{"arrest", "Take him"}, {"ignore", ""}}, false});
	Decide.Questions.push_back(Question{"anger", QuestionType::Score, "", {{"calm", ""}, {"furious", ""}}, false});
	Decide.Questions.push_back(Question{"saw", QuestionType::Noul, "Did the guard see it?", {}, false});
	EXPECT(Decide.ToJson(Out, E));
	EXPECT(Out == R"({"state":"The player steals an apple.","questions":{"act":{"type":"choice","instructions":"What does the guard do?",)"
				  R"("criteria":{"arrest":"Take him","ignore":null}},"anger":{"type":"score","criteria":["calm","furious"]},)"
				  R"("saw":{"type":"noul","instructions":"Did the guard see it?"}}})");
	Decide.State = R"({"health":3})";
	EXPECT(Decide.ToJson(Out, E) && Read(Out)["state"]["health"].AsInt() == 3);
	Decide.Questions.push_back(Decide.Questions[0]);
	EXPECT(!Decide.ToJson(Out, E));

	const auto Vectors = EmbeddingsFromJson(Read(R"({"data":[{"index":1,"embedding":[0.5]},{"index":0,"embedding":[1,2]},{"index":77,"embedding":[1]}]})"));
	EXPECT(Vectors.size() == 3 && Vectors[0].size() == 2 && Vectors[1][0] == 0.5f);

	EXPECT(Read(SpeakRequest("hola", "", 0.0)).Write() == R"({"input":"hola"})");
	EXPECT(Read(TranscribeRequest({1, 2, 3}, "es", true))["audio"]["data"].AsString() == "AQID");

	const auto Models = CatalogFromJson(Read(R"({"models":[{"id":"m","min_ram_gb":4,"installed":true,"missing_features":["x"],"capabilities":{"text":true,"vision":false}}]})"));
	EXPECT(Models.size() == 1 && Models[0].bInstalled && !Models[0].bSupported && Models[0].Capabilities.size() == 1);

	EXPECT(Error::FromJson("nonsense").Code == "MESH-E-UNKNOWN" && Error::FromJson("nonsense").Message == "nonsense");
	EXPECT(!Error::FromJson("").Message.empty());
}

int main()
{
	TestJson();
	TestText();
	TestTypes();
	return Report("core");
}
