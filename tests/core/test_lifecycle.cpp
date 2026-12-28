// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// Threads, cancellation and shutdown, against a library that is as slow as the test needs.
//   test_lifecycle <fake library> <decides: 0|1>

#include "CavCoreTypes.h"
#include "test_kit.h"

#include <cstdlib>

using namespace cavcore;

static RuntimeConfig Config(const char* Library, const std::string& Dir)
{
	RuntimeConfig C;
	C.LibraryPath = Library;
	C.Loader = PlatformLoader();
	C.DataDir = Dir;
	return C;
}

static std::unique_ptr<Client> Make(RuntimeConfig C)
{
	Error E;
	std::unique_ptr<Client> Out = Client::Create(std::move(C), E);
	EXPECT(Out && !E.IsSet());
	return Out;
}

static Request Ask(Op Operation, const char* Model)
{
	Request Q;
	Q.Operation = Operation;
	Q.A = Model;
	Q.B = "{}";
	return Q;
}

int main(int ArgC, char** ArgV)
{
	if (ArgC < 3)
	{
		return 2;
	}
	const char* const Lib = ArgV[1];
	const bool bDecides = std::atoi(ArgV[2]) != 0;
	const LibraryLoader Loader = PlatformLoader();
	std::string Why;

	{ // A library that is not there is an error for each call, not a crash; it is tried again.
		auto C = Make(Config("/no/such/library", "missing"));
		EXPECT(CallAndWait(*C, Op::Installed).Failure.Code == "CAV-E-LIBRARY");
		EXPECT(CallAndWait(*C, Op::Installed).Failure.Code == "CAV-E-LIBRARY");
	}
	void* const Handle = Loader.Open(Lib, Why);
	EXPECT(Handle != nullptr);
	const auto OpenCount = reinterpret_cast<int (*)()>(Loader.Symbol(Handle, "fake_open_count"));
	const auto BadCloses = reinterpret_cast<int (*)()>(Loader.Symbol(Handle, "fake_bad_closes"));
	const auto LiveStrings = reinterpret_cast<int (*)()>(Loader.Symbol(Handle, "fake_live_strings"));

	{ // Opens with the first call, streams whole characters, closes with the last client.
		auto C = Make(Config(Lib, "a"));
		EXPECT(OpenCount() == 0);
		std::string Text;
		int Pieces = 0;
		Reply Ended;
		bool bDone = false;
		Handlers H;
		H.OnText = [&](const std::string& Piece)
		{
			EXPECT(!bDone);
			Text += Piece;
			++Pieces;
		};
		H.OnDone = [&](const Reply& R)
		{
			Ended = R;
			bDone = true;
		};
		C->Start(Ask(Op::Chat, "m"), H);
		EXPECT(C->Pending() == 1);
		EXPECT(PumpUntil(*C, [&]() { return bDone; }, 5000));
		EXPECT(Ended.IsOk() && Pieces >= 1);
		EXPECT(Text == "Se\xC3\xB1" "al \xF0\x9F\x8E\xAE lista");
		EXPECT(ChatResponse::FromJson(*Ended.Value).Text == Text);
		EXPECT(OpenCount() == 1 && C->Pending() == 0);

		// Two clients (two play sessions in one editor) share the runtime.
		auto Other = Make(Config(Lib, "a"));
		EXPECT(CallAndWait(*Other, Op::Installed).IsOk());
		EXPECT(OpenCount() == 1);
		RuntimeConfig Different = Config(Lib, "a");
		Different.Catalog = "x";
		Error E;
		EXPECT(!Client::Create(Different, E) && E.Code == "CAV-E-CONFIG");
		C.reset();
		EXPECT(CallAndWait(*Other, Op::Installed).IsOk());
	}
	EXPECT(Client::WaitForAllClosed(5000));
	EXPECT(OpenCount() == 0);

	{ // The typed answers, and what an older library lacks.
		auto C = Make(Config(Lib, "a"));
		const Reply R = CallAndWait(*C, Op::Decide, "m");
		if (bDecides)
		{
			EXPECT(R.IsOk());
			const DecideResponse D = DecideResponse::FromJson(*R.Value);
			EXPECT(D.Answers.size() == 5);
			EXPECT(D.Answers[0].Choice == "angry" && D.Answers[0].Probabilities.size() == 2 && D.Answers[0].Confidence == 0.8);
			EXPECT(D.Answers[1].Type == QuestionType::Noul && D.Answers[1].Noul == 0.25);
			EXPECT(D.Answers[2].Type == QuestionType::Score && D.Answers[2].Score == 1.7);
			EXPECT(D.Answers[2].Probabilities.size() == 3 && D.Answers[2].Probabilities[2].first == "high");
			EXPECT(D.Answers[3].Choices.size() == 2);
			EXPECT(D.Answers[4].Entities.size() == 1 && D.Answers[4].Entities[0].Text == "Ana");
		}
		else
		{
			EXPECT(R.Failure.Code == "MESH-E-UNSUPPORTED");
			EXPECT(R.Failure.Message.find("0.0.0-fake") != std::string::npos);
		}
		const Reply Embedded = CallAndWait(*C, Op::Embed, "m");
		EXPECT(EmbeddingsFromJson(*Embedded.Value)[0][0] == 0.001f);
		EXPECT(CallAndWait(*C, Op::Speak, "m").Failure.Code == "MESH-E-UNSUPPORTED");
	}

	{ // Progress, and cancelling: a download, a chat, a call that is deaf, one still queued.
		RuntimeConfig Two = Config(Lib, "b");
		Two.MaxThreads = 2;
		auto C = Make(Two);
		int Steps = 0;
		std::string Finish;
		int Ends = 0;
		Handlers H;
		H.OnProgress = [&](const Json& Step)
		{
			EXPECT(Progress::FromJson(Step).Total == 2000);
			++Steps;
		};
		H.OnDone = [&](const Reply& R)
		{
			Finish = R.Failure.Code;
			++Ends;
		};
		const CallId Slow = C->Start(Ask(Op::EnsureModel, "slow"), H);
		EXPECT(PumpUntil(*C, [&]() { return Steps >= 3; }, 5000));
		EXPECT(C->Cancel(Slow) && !C->Cancel(Slow));
		EXPECT(Ends == 0); // never from inside Cancel
		const int Before = Steps;
		C->Pump();
		EXPECT(Ends == 1 && Finish == "MESH-E-CANCELLED" && Steps == Before);
		EXPECT(!C->Cancel(Slow) && !C->Cancel(12345));

		int Texts = 0;
		Handlers T = H;
		T.OnText = [&](const std::string&) { ++Texts; };
		const CallId Chat = C->Start(Ask(Op::Chat, "slow"), T);
		EXPECT(PumpUntil(*C, [&]() { return Texts >= 2; }, 5000));
		C->Cancel(Chat);
		C->Pump();
		EXPECT(Ends == 2);

		const double Start = NowMs();
		C->Start(Ask(Op::Embed, "slow"), H);
		C->Start(Ask(Op::Embed, "slow"), H);
		const CallId Queued = C->Start(Ask(Op::Embed, "slow"), H);
		C->Cancel(Queued);
		C->Pump();
		EXPECT(Ends == 3 && NowMs() - Start < 300);
		EXPECT(PumpUntil(*C, [&]() { return Ends == 5; }, 5000));
		SleepMs(50);
		EXPECT(C->Pump() == 0 && Ends == 5); // nothing is told twice

		// Cancelled after its end but before the pump that would have told it.
		const CallId Quick = C->Start(Ask(Op::Embed, "m"), H);
		SleepMs(100);
		EXPECT(C->Cancel(Quick));
		C->Pump();
		C->Pump();
		EXPECT(Ends == 6 && Finish == "MESH-E-CANCELLED");

		C->Start(Ask(Op::Chat, "slow"), H);
		C->Start(Ask(Op::EnsureModel, "slow"), H);
		C->CancelAll();
		C->Pump();
		EXPECT(Ends == 8 && C->Pending() == 0);
	}

	{ // Closing in the middle of calls returns at once; no callback comes after.
		auto C = Make(Config(Lib, "c"));
		int Heard = 0;
		Handlers H;
		H.OnText = [&](const std::string&) { ++Heard; };
		H.OnDone = [&](const Reply&) { ++Heard; };
		C->Start(Ask(Op::Chat, "slow"), H);
		C->Start(Ask(Op::Embed, "slow"), H);
		C->Start(Ask(Op::EnsureModel, "slow"), H);
		EXPECT(PumpUntil(*C, [&]() { return Heard > 0; }, 5000));
		const int Before = Heard;
		const double Start = NowMs();
		C->Close();
		EXPECT(NowMs() - Start < 100);
		EXPECT(C->IsClosed() && C->Pump() == 0 && C->Start(Ask(Op::Installed, ""), H) == 0);
		EXPECT(!Client::WaitForAllClosed(20)); // the deaf call still runs

		// Playing again at once: the new session waits for the old runtime, off this thread.
		RuntimeConfig Again = Config(Lib, "c");
		Again.Source = "one-at-a-time";
		auto Next = Make(Again);
		EXPECT(CallAndWait(*Next, Op::Installed).IsOk());
		EXPECT(Heard == Before);
	}
	EXPECT(Client::WaitForAllClosed(5000));

	{ // A callback may start calls, close or destroy the client that called it.
		auto C = Make(Config(Lib, "d"));
		int Ends = 0;
		Handlers H;
		H.OnDone = [&](const Reply&)
		{
			++Ends;
			C->Start(Ask(Op::Installed, ""), Handlers());
			C.reset();
		};
		C->Start(Ask(Op::Installed, ""), H);
		C->Start(Ask(Op::Installed, ""), H);
		SleepMs(100);
		C->Pump();
		EXPECT(Ends == 1 && !C);
	}

	{ // A client that never called, and one closed before its first call ran.
		Make(Config(Lib, "e"));
		auto C = Make(Config(Lib, "e"));
		C->Start(Ask(Op::Embed, "slow"), Handlers());
	}
	EXPECT(Client::WaitForAllClosed(5000));

	{ // Preparing: its error keeps the runtime closed, and the next call tries again.
		RuntimeConfig P = Config(Lib, "f");
		int Tries = 0;
		P.Prepare = [&Tries](RuntimeConfig& In, Error& Out)
		{
			if (++Tries == 1)
			{
				Out = Error{"CAV-E-BUNDLE", "not yet"};
				return false;
			}
			In.Source = "prepared";
			In.Aliases["npc"] = "npc@v2";
			return true;
		};
		auto C = Make(P);
		EXPECT(CallAndWait(*C, Op::Installed).Failure.Code == "CAV-E-BUNDLE");
		const Reply R = CallAndWait(*C, Op::Installed);
		EXPECT(R.IsOk() && (*R.Value)["source"].AsString() == "prepared" && (*R.Value)["data_dir"].AsString() == "f");
		EXPECT((*CallAndWait(*C, Op::Unload, "npc").Value)["asked"].AsString() == "npc@v2");
		EXPECT((*CallAndWait(*C, Op::Unload, "other").Value)["asked"].AsString() == "other");
		RuntimeConfig Refused = Config(Lib, "g");
		Refused.Source = "refuse-to-open";
		auto Bad = Make(Refused);
		EXPECT(CallAndWait(*Bad, Op::Open).Failure.Message == "refused");
	}

	// Many short sessions, closed at any point.
	for (int Round = 0; Round < 200; ++Round)
	{
		auto C = Make(Config(Lib, "h"));
		Handlers H;
		H.OnDone = [](const Reply&) {};
		for (int I = 0; I < Round % 7; ++I)
		{
			C->Start(Ask(I % 2 ? Op::Chat : Op::EnsureModel, I % 3 ? "m" : "slow"), H);
		}
		if (Round % 3 == 0)
		{
			SleepMs(Round % 5);
			C->Pump();
		}
	}
	EXPECT(Client::WaitForAllClosed(20000));
	EXPECT(OpenCount() == 0);
	EXPECT(BadCloses() == 0);
	EXPECT(LiveStrings() == 0);
	return Report(bDecides ? "lifecycle, a library that decides" : "lifecycle");
}
