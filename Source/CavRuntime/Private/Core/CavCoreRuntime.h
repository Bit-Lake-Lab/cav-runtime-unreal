// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CavCoreApi.h"
#include "CavCoreJson.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace cavcore
{

/** The model catalog Bit Lake Lab's apps use. */
extern const char* const DefaultCatalog;

struct RuntimeConfig
{
	std::string LibraryPath;
	LibraryLoader Loader;

	/** The runtime's folder. One runtime uses it at a time; clients in this process share it. */
	std::string DataDir;
	/** A CAVS DB repository (URL or folder). Empty: an empty folder stands in. */
	std::string Source;
	/** A model catalog (URL, file:// URL or path). Empty: none. */
	std::string Catalog;
	std::string Token;
	std::string Gateway;
	std::string GatewayToken;
	std::vector<std::string> Requires;

	/** Calls that run at the same time. */
	int MaxThreads = 4;

	/** Runs on a worker thread just before the runtime opens, to put files in place; it may set
	 *  Source and Aliases. False, with an error, keeps the runtime closed until the next call. */
	std::function<bool(RuntimeConfig&, Error&)> Prepare;
	/** Names an app uses for models that the runtime knows by another reference. */
	std::map<std::string, std::string> Aliases;

	std::string ToJson() const;
	/** Whether two configurations can share one open runtime. */
	bool SameAs(const RuntimeConfig& Other) const;
};

/** The runtime's calls. A and B are the C function's arguments, in order. */
enum class Op
{
	/** Opens the runtime, and nothing else. */
	Open,
	EnsureModel,    // model, options
	Chat,           // model, request
	ChatOrEscalate, // local model, request; Remote and Threshold
	Decide,         // model, request
	Embed,          // model, request
	Transcribe,     // model, request
	Speak,          // model, request
	Segment,        // model, request
	Infer,          // model, inputs
	SourcesCatalog,
	Catalog,
	Installed,
	DeviceInfo,
	License,      // model
	ReadFile,     // key
	Remove,       // model
	Unload,       // model
	SessionReset, // session
};

struct Request
{
	Op Operation = Op::Open;
	std::string A;
	std::string B;
	std::string Remote;
	float Threshold = 0.5f;
};

/** What a call ended with. */
struct Reply
{
	Error Failure;
	/** The JSON the runtime returned, and the same parsed (on the worker thread). */
	std::string Raw;
	std::shared_ptr<const Json> Value;

	bool IsOk() const { return !Failure.IsSet(); }
};

/** What the caller hears of a call, always from Client::Pump. */
struct Handlers
{
	/** A piece of a chat's answer, in whole characters. */
	std::function<void(const std::string& Text)> OnText;
	/** A step of EnsureModel: {"model", "phase", "done", "total"}. Steps of one phase that
	 *  arrive between two pumps are reported once, the last one. */
	std::function<void(const Json& Event)> OnProgress;
	/** Exactly once, after everything else, unless the client is closed first. */
	std::function<void(const Reply&)> OnDone;
};

using CallId = std::int64_t;

/**
 * A user of the runtime, with callbacks of its own. All of its methods belong to one thread (the
 * game's); the work happens on others. Clients with the same data folder share one open runtime,
 * which opens with the first call and closes when the last client does.
 */
class Client
{
public:
	/** Null, with an error, when the data folder is open here with another configuration. */
	static std::unique_ptr<Client> Create(RuntimeConfig Config, Error& OutError);
	~Client();

	Client(const Client&) = delete;
	Client& operator=(const Client&) = delete;

	/** Starts a call and returns at once. */
	CallId Start(Request InRequest, Handlers InHandlers);

	/** Ends a call: its OnDone comes with MESH-E-CANCELLED in the next Pump. The runtime stops a
	 *  chat at its next piece and a download at its next step; it cannot interrupt the others,
	 *  whose result is thrown away. False when the call has already ended. */
	bool Cancel(CallId Id);
	void CancelAll();

	/** Delivers what has arrived. Returns how many callbacks ran. */
	int Pump();

	/** Cancels every call and lets go of the runtime, without waiting. No callback runs after. */
	void Close();

	std::size_t Pending() const;
	bool IsClosed() const;

	/** Waits until every runtime let go of has closed. False if some call was still running
	 *  after TimeoutMs. For the end of the process, so that nothing is cut half way. */
	static bool WaitForAllClosed(int TimeoutMs);

	struct Shared;

private:
	Client();
	std::shared_ptr<Shared> State;
};

} // namespace cavcore
