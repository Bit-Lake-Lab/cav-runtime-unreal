// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreRuntime.h"

#include "CavCoreText.h"
#include "CavCoreThread.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>

namespace cavcore
{

const char* const DefaultCatalog = "https://cavchat-api.bitlakelab.com/v1/models/catalog";

std::string RuntimeConfig::ToJson() const
{
	Json Out = Json::MakeObject();
	Out.Set("data_dir", DataDir);
	// The runtime wants a source; an empty folder stands in for none.
	Out.Set("source", Source.empty() ? DataDir + "/source" : Source);
	if (!Catalog.empty())
	{
		Out.Set("catalog", Catalog);
	}
	if (!Token.empty())
	{
		Out.Set("cavs_token", Token);
	}
	if (!Gateway.empty())
	{
		Out.Set("gateway", Gateway);
	}
	if (!GatewayToken.empty())
	{
		Out.Set("gateway_token", GatewayToken);
	}
	if (!Requires.empty())
	{
		Json Rules = Json::MakeArray();
		for (const std::string& Rule : Requires)
		{
			Rules.Add(Rule);
		}
		Out.Set("requires", std::move(Rules));
	}
	return Out.Write();
}

bool RuntimeConfig::SameAs(const RuntimeConfig& Other) const
{
	return DataDir == Other.DataDir && Source == Other.Source && Catalog == Other.Catalog && Token == Other.Token
		&& Gateway == Other.Gateway && GatewayToken == Other.GatewayToken && Requires == Other.Requires;
}

namespace runtime_detail
{

struct Event
{
	enum class Kind
	{
		Text,
		Progress,
		Done
	};
	CallId Id = 0;
	Kind Type = Kind::Done;
	std::string Text;
	Json Step;
	Reply Result;
};

/** What the workers leave for one client. */
struct Mailbox
{
	std::mutex Lock;
	std::deque<Event> Events;
	bool bClosed = false;

	void Post(Event E)
	{
		const std::lock_guard<std::mutex> Guard(Lock);
		if (bClosed)
		{
			return;
		}
		if (!Events.empty())
		{
			Event& Last = Events.back();
			if (Last.Id == E.Id && Last.Type == E.Type)
			{
				if (E.Type == Event::Kind::Text)
				{
					Last.Text += E.Text;
					return;
				}
				if (E.Type == Event::Kind::Progress && Last.Step["phase"].AsString() == E.Step["phase"].AsString())
				{
					Last.Step = std::move(E.Step);
					return;
				}
			}
		}
		Events.push_back(std::move(E));
	}
};

struct Job
{
	CallId Id = 0;
	Request Ask;
	std::atomic<bool> bCancelled{false};
	std::shared_ptr<Mailbox> Box;
};

class Host;

/** Every runtime of the process, by data folder. */
struct Registry
{
	std::mutex Lock;
	std::condition_variable Changed;
	std::map<std::string, std::shared_ptr<Host>> Open;
	/** Hosts let go of whose runtime is still closing, by data folder. */
	std::map<std::string, int> Closing;
};

Registry& GetRegistry()
{
	// Never destroyed: workers may outlive the statics of the process.
	static Registry* const R = new Registry();
	return *R;
}

/** One open runtime, its queue and its workers. */
class Host : public std::enable_shared_from_this<Host>
{
public:
	explicit Host(RuntimeConfig InConfig) : Config(std::move(InConfig)) {}

	const RuntimeConfig Config;
	int Users = 0; // guarded by the registry's lock

	void Submit(std::shared_ptr<Job> J)
	{
		bool bSpawn = false;
		{
			const std::lock_guard<std::mutex> Guard(Lock);
			Queue.push_back(std::move(J));
			if (Idle < static_cast<int>(Queue.size()) && Threads < (Config.MaxThreads > 0 ? Config.MaxThreads : 1))
			{
				++Threads;
				bSpawn = true;
			}
		}
		Wake.notify_one();
		if (bSpawn)
		{
			std::shared_ptr<Host> Self = shared_from_this();
			if (!StartThread([Self]() { Self->Work(); }))
			{
				SpawnFailed();
			}
		}
	}

	/** The last user is gone: drain, close, and tell the registry. */
	void Shut()
	{
		bool bNoWorkers = false;
		{
			const std::lock_guard<std::mutex> Guard(Lock);
			bShutting = true;
			bNoWorkers = Threads == 0;
		}
		Wake.notify_all();
		if (bNoWorkers)
		{
			Finish(); // nothing was ever opened
		}
	}

private:
	void SpawnFailed()
	{
		std::deque<std::shared_ptr<Job>> Orphans;
		{
			const std::lock_guard<std::mutex> Guard(Lock);
			--Threads;
			if (Threads > 0)
			{
				return; // another worker takes the queue
			}
			Orphans.swap(Queue);
		}
		for (const std::shared_ptr<Job>& J : Orphans)
		{
			Finished(*J, Failed(Error{"CAV-E-THREAD", "a thread could not be started"}));
		}
	}

	void Work()
	{
		std::unique_lock<std::mutex> Guard(Lock);
		for (;;)
		{
			++Idle;
			Wake.wait(Guard, [this]() { return bShutting || !Queue.empty(); });
			--Idle;
			if (Queue.empty())
			{
				break; // shutting, and nothing left to answer
			}
			const std::shared_ptr<Job> J = std::move(Queue.front());
			Queue.pop_front();
			Guard.unlock();
			if (J->bCancelled)
			{
				Finished(*J, Failed(Error::Cancelled()));
			}
			else
			{
				Finished(*J, Run(*J));
			}
			Guard.lock();
		}
		const bool bLast = --Threads == 0;
		Guard.unlock();
		if (bLast)
		{
			if (Mesh)
			{
				Api->Close(Mesh);
				Mesh = nullptr;
			}
			Finish();
		}
	}

	void Finish()
	{
		Registry& R = GetRegistry();
		{
			const std::lock_guard<std::mutex> Guard(R.Lock);
			const auto It = R.Closing.find(Config.DataDir);
			if (It != R.Closing.end() && --It->second <= 0)
			{
				R.Closing.erase(It);
			}
		}
		R.Changed.notify_all();
	}

	static Reply Failed(Error E)
	{
		Reply Out;
		Out.Failure = std::move(E);
		return Out;
	}

	static void Finished(Job& J, Reply R)
	{
		Event E;
		E.Id = J.Id;
		E.Result = std::move(R);
		J.Box->Post(std::move(E));
	}

	/** Opens the runtime the first time it is needed; calls wait for whichever opens it. */
	bool OpenOnce(const Job& J, Error& OutError)
	{
		const std::lock_guard<std::mutex> Guard(OpenLock);
		if (Mesh)
		{
			return true;
		}
		{
			// The runtime that used this folder last (the previous play session's) may still be
			// closing.
			Registry& R = GetRegistry();
			std::unique_lock<std::mutex> Waiting(R.Lock);
			while (R.Closing.count(Config.DataDir) != 0)
			{
				if (J.bCancelled)
				{
					OutError = Error::Cancelled();
					return false;
				}
				R.Changed.wait_for(Waiting, std::chrono::milliseconds(50));
			}
		}
		Api = NativeApi::Load(Config.LibraryPath, Config.Loader, OutError);
		if (!Api)
		{
			return false;
		}
		Opened = Config;
		if (Opened.Prepare && !Opened.Prepare(Opened, OutError))
		{
			return false;
		}
		char* Err = nullptr;
		Mesh = Api->Open(Opened.ToJson().c_str(), &Err);
		if (!Mesh)
		{
			OutError = Error::FromJson(Take(Err));
			return false;
		}
		return true;
	}

	std::string Take(char* Text) const
	{
		std::string Out = Text ? Text : "";
		if (Text)
		{
			Api->FreeString(Text);
		}
		return Out;
	}

	const std::string& Named(const std::string& Model) const
	{
		const auto It = Opened.Aliases.find(Model);
		return It == Opened.Aliases.end() ? Model : It->second;
	}

	struct Stream
	{
		Job* Owner = nullptr;
		Utf8Pieces Pieces;
	};

	static int OnText(const char* Text, void* User)
	{
		Stream* const S = static_cast<Stream*>(User);
		if (S->Owner->bCancelled)
		{
			return 0;
		}
		PostText(*S->Owner, S->Pieces.Push(Text ? Text : ""));
		return 1;
	}

	static void PostText(Job& J, std::string Text)
	{
		if (Text.empty())
		{
			return;
		}
		Event E;
		E.Id = J.Id;
		E.Type = Event::Kind::Text;
		E.Text = std::move(Text);
		J.Box->Post(std::move(E));
	}

	static int OnStep(const char* Text, void* User)
	{
		Job* const J = static_cast<Job*>(User);
		if (J->bCancelled)
		{
			return 0;
		}
		Event E;
		E.Id = J->Id;
		E.Type = Event::Kind::Progress;
		std::string Why;
		if (Text && Json::Parse(Text, E.Step, Why))
		{
			J->Box->Post(std::move(E));
		}
		return 1;
	}

	Reply Run(Job& J)
	{
		Reply Out;
		if (!OpenOnce(J, Out.Failure))
		{
			return Out;
		}
		const Request& Q = J.Ask;
		if (Q.Operation == Op::Open)
		{
			Out.Raw = "{}";
			Out.Value = std::make_shared<const Json>(Json::MakeObject());
			return Out;
		}
		const char* const A = Q.A.c_str();
		const char* const Model = Named(Q.A).c_str();
		const char* const B = Q.B.c_str();
		char* Err = nullptr;
		char* Result = nullptr;
		bool bMissing = false;
		const auto Call = [&](auto Fn, auto... Args)
		{
			if (Fn)
			{
				Result = Fn(Mesh, Args..., &Err);
			}
			else
			{
				bMissing = true;
			}
		};
		switch (Q.Operation)
		{
		case Op::Open: break;
		case Op::EnsureModel: Call(Api->EnsureProgress, Model, B, &OnStep, static_cast<void*>(&J)); break;
		case Op::Chat:
		{
			Stream S;
			S.Owner = &J;
			Call(Api->ChatStream, Model, B, &OnText, static_cast<void*>(&S));
			PostText(J, S.Pieces.Finish());
			break;
		}
		case Op::ChatOrEscalate: Call(Api->ChatOrEscalate, Model, Q.Remote.c_str(), B, Q.Threshold); break;
		case Op::Decide: Call(Api->Decide, Model, B); break;
		case Op::Embed: Call(Api->Embed, Model, B); break;
		case Op::Transcribe: Call(Api->Transcribe, Model, B); break;
		case Op::Speak: Call(Api->Speak, Model, B); break;
		case Op::Segment: Call(Api->Segment, Model, B); break;
		case Op::Infer: Call(Api->Infer, Model, B); break;
		case Op::SourcesCatalog: Call(Api->SourcesCatalog); break;
		case Op::Catalog: Call(Api->Catalog); break;
		case Op::Installed: Call(Api->Installed); break;
		case Op::DeviceInfo: Call(Api->DeviceInfo); break;
		case Op::License: Call(Api->License, A); break;
		case Op::ReadFile: Call(Api->ReadFile, A); break;
		case Op::Remove: Call(Api->Remove, Model); break;
		case Op::Unload: Call(Api->Unload, Model); break;
		case Op::SessionReset: Call(Api->SessionReset, A); break;
		}
		if (bMissing)
		{
			Out.Failure.Code = "MESH-E-UNSUPPORTED";
			Out.Failure.Message = Q.Operation == Op::Decide
				? "typed decisions need CAV Runtime 0.10.0 or later; this library is "
				: "this CAV Runtime library does not have the call; it is ";
			Out.Failure.Message += Api->Version();
			return Out;
		}
		const std::string ErrText = Take(Err);
		if (!Result)
		{
			Out.Failure = J.bCancelled ? Error::Cancelled() : Error::FromJson(ErrText);
			if (Q.Operation == Op::EnsureModel && Opened.Source.empty() && Out.Failure.Code == "MESH-E-NOT-FOUND")
			{
				// Not the runtime's words, which are about the empty source folder.
				Out.Failure.Message = "'" + Q.A + "' is not in the catalog";
			}
			return Out;
		}
		Out.Raw = Take(Result);
		Json Parsed;
		std::string Why;
		if (!Json::Parse(Out.Raw, Parsed, Why))
		{
			Out.Failure = Error{"CAV-E-JSON", "the runtime's answer could not be read: " + Why};
			return Out;
		}
		Out.Value = std::make_shared<const Json>(std::move(Parsed));
		return Out;
	}

	std::mutex Lock;
	std::condition_variable Wake;
	std::deque<std::shared_ptr<Job>> Queue;
	int Threads = 0;
	int Idle = 0;
	bool bShutting = false;

	std::mutex OpenLock;
	const NativeApi* Api = nullptr;
	CavsMesh* Mesh = nullptr;
	RuntimeConfig Opened; // as Prepare left it; written before Mesh is set, then only read
};

} // namespace runtime_detail

struct Client::Shared
{
	std::shared_ptr<runtime_detail::Host> Runtime;
	std::shared_ptr<runtime_detail::Mailbox> Box = std::make_shared<runtime_detail::Mailbox>();
	struct Entry
	{
		std::shared_ptr<runtime_detail::Job> Work;
		std::shared_ptr<Handlers> Hears;
	};
	std::map<CallId, Entry> Calls;
	CallId NextId = 1;
	bool bClosed = false;
};

Client::Client() : State(std::make_shared<Shared>()) {}

Client::~Client()
{
	Close();
}

std::unique_ptr<Client> Client::Create(RuntimeConfig Config, Error& OutError)
{
	if (Config.DataDir.empty())
	{
		OutError = Error{"CAV-E-CONFIG", "the data folder is not set"};
		return nullptr;
	}
	std::unique_ptr<Client> Out(new Client());
	runtime_detail::Registry& R = runtime_detail::GetRegistry();
	const std::lock_guard<std::mutex> Guard(R.Lock);
	const auto It = R.Open.find(Config.DataDir);
	if (It != R.Open.end())
	{
		if (!It->second->Config.SameAs(Config))
		{
			OutError = Error{"CAV-E-CONFIG", "the runtime is already open on " + Config.DataDir + " with other settings"};
			return nullptr;
		}
		Out->State->Runtime = It->second;
	}
	else
	{
		Out->State->Runtime = std::make_shared<runtime_detail::Host>(std::move(Config));
		R.Open[Out->State->Runtime->Config.DataDir] = Out->State->Runtime;
	}
	++Out->State->Runtime->Users;
	return Out;
}

CallId Client::Start(Request InRequest, Handlers InHandlers)
{
	if (State->bClosed)
	{
		return 0;
	}
	const CallId Id = State->NextId++;
	auto J = std::make_shared<runtime_detail::Job>();
	J->Id = Id;
	J->Ask = std::move(InRequest);
	J->Box = State->Box;
	State->Calls[Id] = Shared::Entry{J, std::make_shared<Handlers>(std::move(InHandlers))};
	State->Runtime->Submit(std::move(J));
	return Id;
}

bool Client::Cancel(CallId Id)
{
	const auto It = State->Calls.find(Id);
	if (It == State->Calls.end() || It->second.Work->bCancelled.exchange(true))
	{
		return false;
	}
	// Told now, not when the runtime notices: what the worker posts later finds no call.
	runtime_detail::Event E;
	E.Id = Id;
	E.Result.Failure = Error::Cancelled();
	State->Box->Post(std::move(E));
	return true;
}

void Client::CancelAll()
{
	for (const auto& Call : State->Calls)
	{
		Cancel(Call.first); // it only marks and posts: the map stays as it is
	}
}

int Client::Pump()
{
	using runtime_detail::Event;
	// A callback may close or destroy this client.
	const std::shared_ptr<Shared> S = State;
	std::deque<Event> Arrived;
	{
		const std::lock_guard<std::mutex> Guard(S->Box->Lock);
		Arrived.swap(S->Box->Events);
	}
	int Ran = 0;
	for (Event& E : Arrived)
	{
		if (S->bClosed)
		{
			break;
		}
		const auto It = S->Calls.find(E.Id);
		if (It == S->Calls.end())
		{
			continue;
		}
		const std::shared_ptr<Handlers> H = It->second.Hears;
		if (E.Type == Event::Kind::Done)
		{
			// Cancelled after it had ended, before anybody was told: cancelled all the same.
			const bool bCancelled = It->second.Work->bCancelled;
			S->Calls.erase(It);
			if (bCancelled)
			{
				E.Result = Reply();
				E.Result.Failure = Error::Cancelled();
			}
			if (H->OnDone)
			{
				H->OnDone(E.Result);
				++Ran;
			}
		}
		else if (It->second.Work->bCancelled)
		{
			continue;
		}
		else if (E.Type == Event::Kind::Text && H->OnText)
		{
			H->OnText(E.Text);
			++Ran;
		}
		else if (E.Type == Event::Kind::Progress && H->OnProgress)
		{
			H->OnProgress(E.Step);
			++Ran;
		}
	}
	return Ran;
}

void Client::Close()
{
	const std::shared_ptr<Shared> S = State;
	if (S->bClosed)
	{
		return;
	}
	S->bClosed = true;
	for (auto& Call : S->Calls)
	{
		Call.second.Work->bCancelled = true;
	}
	{
		const std::lock_guard<std::mutex> Guard(S->Box->Lock);
		S->Box->bClosed = true;
		S->Box->Events.clear();
	}
	if (S->Runtime)
	{
		runtime_detail::Registry& R = runtime_detail::GetRegistry();
		std::shared_ptr<runtime_detail::Host> Last;
		{
			const std::lock_guard<std::mutex> Guard(R.Lock);
			if (--S->Runtime->Users == 0)
			{
				Last = S->Runtime;
				R.Open.erase(Last->Config.DataDir);
				++R.Closing[Last->Config.DataDir];
			}
		}
		if (Last)
		{
			Last->Shut();
		}
		S->Runtime.reset();
	}
	// Last: a handler's captures may own this client.
	std::map<CallId, Shared::Entry> Gone;
	Gone.swap(S->Calls);
}

std::size_t Client::Pending() const
{
	return State->Calls.size();
}

bool Client::IsClosed() const
{
	return State->bClosed;
}

bool Client::WaitForAllClosed(int TimeoutMs)
{
	runtime_detail::Registry& R = runtime_detail::GetRegistry();
	std::unique_lock<std::mutex> Guard(R.Lock);
	return R.Changed.wait_for(Guard, std::chrono::milliseconds(TimeoutMs), [&R]() { return R.Closing.empty(); });
}

} // namespace cavcore
