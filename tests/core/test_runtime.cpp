// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// The real runtime with a small model, which it downloads the first time.
//   test_runtime <library> <data folder> [bundle folder...]
// The bundles come from scripts/bundle-model.py: of the catalog, converted with CavChat, or both.
// CAV_TEST_DECIDE_MODEL names another model to decide with, besides the chat model.

#include "CavCoreBundle.h"
#include "CavCoreTypes.h"
#include "test_kit.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

using namespace cavcore;
namespace fs = std::filesystem;

static const char* const Model = "smollm-135m";

static RuntimeConfig Config(const char* Library, const std::string& Dir)
{
	RuntimeConfig C;
	C.LibraryPath = Library;
	C.Loader = PlatformLoader();
	C.DataDir = Dir;
	C.Catalog = DefaultCatalog;
	fs::create_directories(Dir + "/source");
	return C;
}

static std::string ChatJson(const char* Said, int MaxTokens, const char* Session = "")
{
	ChatRequest Q;
	Q.Messages.push_back(ChatMessage{"user", Said, {}, {}, ""});
	Q.MaxTokens = MaxTokens;
	Q.Temperature = 0.0;
	Q.Session = Session;
	std::string Out;
	Error E;
	EXPECT(Q.ToJson(Out, E));
	return Out;
}

static bool ReadAll(const fs::path& Path, std::string& Out)
{
	std::ifstream In(Path, std::ios::binary);
	Out.assign(std::istreambuf_iterator<char>(In), std::istreambuf_iterator<char>());
	return In.good() || In.eof();
}

static BundleFiles PlainFiles(const std::string& Bundle, int& Copies)
{
	BundleFiles F;
	F.ReadSource = [Bundle](const std::string& Relative, std::string& Out)
	{ return fs::exists(Bundle + "/" + Relative) && ReadAll(Bundle + "/" + Relative, Out); };
	F.Copy = [Bundle, &Copies](const std::string& Relative, const std::string& Target)
	{
		std::error_code Failed;
		fs::create_directories(fs::path(Target).parent_path(), Failed);
		++Copies;
		return fs::copy_file(Bundle + "/" + Relative, Target, fs::copy_options::overwrite_existing, Failed);
	};
	F.ReadTarget = [](const std::string& Path, std::string& Out) { return fs::exists(Path) && ReadAll(Path, Out); };
	F.WriteTarget = [](const std::string& Path, const std::string& Text)
	{
		std::ofstream Out(Path, std::ios::binary);
		Out << Text;
		return Out.good();
	};
	F.TargetSize = [](const std::string& Path)
	{
		std::error_code Failed;
		const auto Size = fs::file_size(Path, Failed);
		return Failed ? std::int64_t(-1) : static_cast<std::int64_t>(Size);
	};
	F.DeleteFolder = [](const std::string& Path)
	{
		std::error_code Failed;
		fs::remove_all(Path, Failed);
		return !Failed;
	};
	return F;
}

static std::string DecideJson(std::vector<Question> Questions)
{
	DecideRequest Q;
	Q.State = "The player draws a sword in front of the guard.";
	Q.Questions = std::move(Questions);
	std::string Out;
	Error E;
	EXPECT(Q.ToJson(Out, E));
	return Out;
}

/** Whether they are probabilities of exactly these options. */
static bool AreOver(const Answer& A, const std::vector<std::string>& Options)
{
	double Sum = 0.0;
	std::size_t Known = 0;
	for (const auto& P : A.Probabilities)
	{
		Sum += P.second;
		for (const std::string& Option : Options)
		{
			Known += P.first == Option ? 1 : 0;
		}
	}
	return A.Probabilities.size() == Options.size() && Known == Options.size() && Sum > 0.99 && Sum < 1.01;
}

static void TestDecide(Client& C, const char* Name)
{
	const Reply R = CallAndWait(C, Op::Decide, Name, DecideJson({
		Question{"act", QuestionType::Choice, "What does the guard do?", {{"flee", "He runs"}, {"fight", ""}, {"talk", ""}}, false},
		Question{"danger", QuestionType::Noul, "Is the guard in danger?", {}, false},
		Question{"anger", QuestionType::Score, "How angry is he?", {{"calm", ""}, {"annoyed", ""}, {"furious", ""}}, false}}));
	std::printf("decide with %s: %s\n", Name, R.IsOk() ? R.Raw.c_str() : R.Failure.Message.c_str());
	EXPECT(R.IsOk());
	if (!R.IsOk())
	{
		return;
	}
	int Seen = 0;
	for (const Answer& A : DecideResponse::FromJson(*R.Value).Answers)
	{
		if (A.Id == "act")
		{
			++Seen;
			double Best = 0.0;
			std::string Likeliest;
			for (const auto& P : A.Probabilities)
			{
				if (P.second > Best)
				{
					Best = P.second;
					Likeliest = P.first;
				}
			}
			EXPECT(A.Type == QuestionType::Choice && AreOver(A, {"flee", "fight", "talk"}) && A.Choice == Likeliest);
			EXPECT(A.Confidence >= 0.0 && A.Confidence <= 1.0);
		}
		else if (A.Id == "danger")
		{
			++Seen;
			EXPECT(A.Type == QuestionType::Noul && A.Noul > 0.0 && A.Noul < 1.0);
		}
		else if (A.Id == "anger")
		{
			++Seen;
			EXPECT(A.Type == QuestionType::Score && AreOver(A, {"calm", "annoyed", "furious"}) && A.Score >= 0.0 && A.Score <= 2.0);
		}
	}
	EXPECT(Seen == 3);

	// A choice with nothing to choose among.
	const Reply Invalid = CallAndWait(C, Op::Decide, Name, DecideJson({Question{"act", QuestionType::Choice, "", {}, false}}));
	EXPECT(Invalid.Failure.Code == "MESH-E-INVALID" && Invalid.Failure.Message.find("act") != std::string::npos);
}

static void TestBundle(const char* Library, const std::string& Dir, const std::string& Bundle)
{
	std::string Text;
	Json Manifest;
	std::string Why;
	EXPECT(ReadAll(Bundle + "/bundle.json", Text) && Json::Parse(Text, Manifest, Why) && Manifest["models"].Size() > 0);
	const int Files = static_cast<int>(Manifest["files"].Size());
	fs::remove_all(Dir);
	fs::create_directories(Dir + "/bundled/old-version");
	std::ofstream(Dir + "/bundled/current") << "old-version";
	int Copies = 0;
	RuntimeConfig C = Config(Library, Dir);
	C.Catalog = "http://127.0.0.1:9/v1/models/catalog"; // no network: nothing answers there
	C.Prepare = [&](RuntimeConfig& In, Error& Out)
	{ return InstallBundle(PlainFiles(Bundle, Copies), Dir + "/bundled", In.Source, In.Aliases, Out); };
	for (int Launch = 0; Launch < 2; ++Launch)
	{
		Copies = 0;
		Error E;
		auto Player = Client::Create(C, E);
		for (const Json& Shipped : Manifest["models"].GetItems())
		{
			const char* const Name = Shipped["id"].AsString().c_str();
			const Reply Ready = CallAndWait(*Player, Op::EnsureModel, Name);
			std::printf("bundle: %s %s\n", Name, Ready.IsOk() ? "ready" : Ready.Failure.Message.c_str());
			EXPECT(Ready.IsOk() && ReadyModel::FromJson(*Ready.Value).BytesFetched == 0);
			const Reply Said = CallAndWait(*Player, Op::Chat, Name, ChatJson("Say hello.", 8));
			EXPECT(Said.IsOk() && !ChatResponse::FromJson(*Said.Value).Text.empty());
			TestDecide(*Player, Name);
		}
		EXPECT(Copies == (Launch == 0 ? Files : 0));
		Player.reset();
		EXPECT(Client::WaitForAllClosed(20000));
	}
	EXPECT(!fs::exists(Dir + "/bundled/old-version"));

	// A manifest that points outside the bundle is refused.
	int Ignored = 0;
	BundleFiles Evil = PlainFiles(Bundle, Ignored);
	Evil.ReadSource = [](const std::string&, std::string& Out)
	{
		Out = R"({"format":1,"id":"x","source":"repo","models":[],"files":[{"path":"../../evil","bytes":1}]})";
		return true;
	};
	std::string Source;
	std::map<std::string, std::string> Aliases;
	Error E;
	EXPECT(!InstallBundle(Evil, Dir + "/evil", Source, Aliases, E) && E.Code == "CAV-E-BUNDLE" && Ignored == 0);
}

int main(int ArgC, char** ArgV)
{
	if (ArgC < 3)
	{
		return 2;
	}
	const char* const Library = ArgV[1];
	const std::string Data = ArgV[2];
	Error E;
	auto C = Client::Create(Config(Library, Data + "/main"), E);
	EXPECT(C != nullptr);

	const Reply Info = CallAndWait(*C, Op::DeviceInfo);
	EXPECT(Info.IsOk());
	if (!Info.IsOk())
	{
		std::printf("%s: %s\n", Info.Failure.Code.c_str(), Info.Failure.Message.c_str());
		return Report("runtime");
	}
	const std::string Version = (*Info.Value)["version"].AsString();
	std::printf("runtime %s on %s\n", Version.c_str(), (*Info.Value)["cpu"]["arch"].AsString().c_str());

	const Error Unknown = CallAndWait(*C, Op::EnsureModel, "no-such-model-anywhere").Failure;
	EXPECT(Unknown.Code == "MESH-E-NOT-FOUND" && Unknown.Message == "'no-such-model-anywhere' is not in the catalog");

	{ // The model, with its progress.
		std::vector<std::string> Phases;
		Reply Ready;
		bool bDone = false;
		Handlers H;
		H.OnProgress = [&](const Json& Step)
		{
			const Progress P = Progress::FromJson(Step);
			if (Phases.empty() || Phases.back() != P.Phase)
			{
				Phases.push_back(P.Phase);
			}
		};
		H.OnDone = [&](const Reply& R)
		{
			Ready = R;
			bDone = true;
		};
		Request Q;
		Q.Operation = Op::EnsureModel;
		Q.A = Model;
		Q.B = R"({"device":"cpu"})";
		C->Start(Q, H);
		EXPECT(PumpUntil(*C, [&]() { return bDone; }));
		EXPECT(Ready.IsOk() && !Phases.empty() && Phases.back() == "load");
		if (!Ready.IsOk())
		{
			std::printf("%s: %s\n", Ready.Failure.Code.c_str(), Ready.Failure.Message.c_str());
			return Report("runtime");
		}
		std::printf("ready on %s, %lld bytes fetched\n", ReadyModel::FromJson(*Ready.Value).Device.c_str(),
			static_cast<long long>(ReadyModel::FromJson(*Ready.Value).BytesFetched));
	}

	{ // A chat in pieces, the same text as the whole answer, and pumps that never block.
		std::string Text;
		Reply Ended;
		bool bDone = false;
		double Longest = 0.0;
		Handlers H;
		H.OnText = [&](const std::string& Piece) { Text += Piece; };
		H.OnDone = [&](const Reply& R)
		{
			Ended = R;
			bDone = true;
		};
		Request Q;
		Q.Operation = Op::Chat;
		Q.A = Model;
		Q.B = ChatJson("Tell me a story about a blacksmith.", 64, "npc-1");
		C->Start(Q, H);
		while (!bDone)
		{
			const double Start = NowMs();
			C->Pump();
			Longest = NowMs() - Start > Longest ? NowMs() - Start : Longest;
			SleepMs(2);
		}
		EXPECT(Ended.IsOk());
		const ChatResponse R = ChatResponse::FromJson(*Ended.Value);
		EXPECT(!R.Text.empty() && R.Text == Text && R.CompletionTokens > 0);
		std::printf("chat: %d tokens at %.0f/s, longest pump %.2f ms\n%s\n", R.CompletionTokens, R.TokensPerSecond, Longest, Text.c_str());
		EXPECT((*CallAndWait(*C, Op::SessionReset, "npc-1").Value)["reset"].AsBool());
	}

	{ // Cancelled in the middle; the next chat works.
		int Pieces = 0;
		std::string Code;
		Handlers H;
		CallId Id = 0;
		H.OnText = [&](const std::string&)
		{
			if (++Pieces == 2)
			{
				C->Cancel(Id);
			}
		};
		H.OnDone = [&](const Reply& R) { Code = R.IsOk() ? "ok" : R.Failure.Code; };
		Request Q;
		Q.Operation = Op::Chat;
		Q.A = Model;
		Q.B = ChatJson("Write a very long story.", 1500);
		Id = C->Start(Q, H);
		EXPECT(PumpUntil(*C, [&]() { return !Code.empty(); }));
		EXPECT(Code == "MESH-E-CANCELLED" && Pieces == 2);
		EXPECT(CallAndWait(*C, Op::Chat, Model, ChatJson("Say hello.", 8)).IsOk());
	}

	{ // Calls from several NPCs at once.
		int Good = 0;
		int Ends = 0;
		for (int I = 0; I < 6; ++I)
		{
			Handlers H;
			H.OnDone = [&](const Reply& R)
			{
				++Ends;
				Good += R.IsOk() ? 1 : 0;
			};
			Request Q;
			Q.Operation = Op::Chat;
			Q.A = Model;
			Q.B = ChatJson("Say hello.", 12);
			C->Start(Q, H);
		}
		EXPECT(PumpUntil(*C, [&]() { return Ends == 6; }));
		EXPECT(Good == 6);
	}

	const Reply Listed = CallAndWait(*C, Op::Installed);
	bool bFound = false;
	for (const InstalledModel& M : InstalledFromJson(*Listed.Value))
	{
		bFound = bFound || (M.Model == Model && M.bLoaded && M.BytesOnDisk > 0);
	}
	EXPECT(bFound);
	const Reply Offered = CallAndWait(*C, Op::SourcesCatalog);
	EXPECT(Offered.IsOk() && CatalogFromJson(*Offered.Value).size() > 100);
	EXPECT(CallAndWait(*C, Op::License, Model).IsOk());

	TestDecide(*C, Model);
	if (const char* const Decider = std::getenv("CAV_TEST_DECIDE_MODEL"))
	{
		EXPECT(CallAndWait(*C, Op::EnsureModel, Decider).IsOk());
		TestDecide(*C, Decider);
	}

	{ // The NPC talks and decides at once, with one model.
		bool bSaid = false;
		bool bDecided = false;
		Handlers Says;
		Says.OnDone = [&](const Reply& R) { bSaid = R.IsOk(); };
		Handlers Decides;
		Decides.OnDone = [&](const Reply& R) { bDecided = R.IsOk(); };
		Request Q;
		Q.Operation = Op::Chat;
		Q.A = Model;
		Q.B = ChatJson("Say hello.", 24);
		C->Start(Q, Says);
		Q.Operation = Op::Decide;
		Q.B = DecideJson({Question{"act", QuestionType::Choice, "", {{"stay", ""}, {"go", ""}}, false}});
		C->Start(Q, Decides);
		EXPECT(PumpUntil(*C, [&]() { return bSaid && bDecided; }));
	}

	EXPECT((*CallAndWait(*C, Op::Unload, Model).Value)["unloaded"].AsBool());

	// Closing in the middle of an answer, and opening again on the same folder at once.
	EXPECT(CallAndWait(*C, Op::EnsureModel, Model).IsOk());
	bool bStarted = false;
	Handlers H;
	H.OnText = [&](const std::string&) { bStarted = true; };
	Request Q;
	Q.Operation = Op::Chat;
	Q.A = Model;
	Q.B = ChatJson("Write a very long story.", 1500);
	C->Start(Q, H);
	EXPECT(PumpUntil(*C, [&]() { return bStarted; }));
	const double Start = NowMs();
	C.reset();
	EXPECT(NowMs() - Start < 100);
	C = Client::Create(Config(Library, Data + "/main"), E);
	EXPECT(CallAndWait(*C, Op::Installed).IsOk());
	C.reset();
	EXPECT(Client::WaitForAllClosed(20000));

	for (int I = 3; I < ArgC; ++I)
	{
		TestBundle(Library, Data + "/bundle", ArgV[I]);
	}
	if (ArgC == 3)
	{
		std::printf("bundle: not tested, no folder given\n");
	}
	return Report("runtime");
}
