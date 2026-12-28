// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include <string>

struct CavsMesh;

namespace cavcore
{

/** An error of the runtime or of this plugin. An empty code means there is none. */
struct Error
{
	std::string Code;
	std::string Message;

	bool IsSet() const { return !Code.empty(); }
	bool IsCancelled() const { return Code == "MESH-E-CANCELLED"; }

	/** Reads the {"error": {"message", "code"}} the runtime returns. */
	static Error FromJson(const std::string& Text);
	static Error Cancelled();
};

/** How a dynamic library is opened: the platform's own calls, or the engine's. */
struct LibraryLoader
{
	void* (*Open)(const std::string& Path, std::string& OutError) = nullptr;
	void* (*Symbol)(void* Library, const char* Name) = nullptr;
};

/** The C functions of the runtime library (cavs_mesh.h), found by name. The ones an older
 *  binary lacks stay null, and only the calls that need them fail. */
struct NativeApi
{
	using OnPiece = int (*)(const char* Text, void* User);

	CavsMesh* (*Open)(const char* Config, char** Err) = nullptr;
	void (*Close)(CavsMesh*) = nullptr;
	void (*FreeString)(char*) = nullptr;
	const char* (*Version)() = nullptr;

	char* (*EnsureProgress)(CavsMesh*, const char* Model, const char* Options, OnPiece, void* User, char** Err) = nullptr;
	char* (*ChatStream)(CavsMesh*, const char* Model, const char* Request, OnPiece, void* User, char** Err) = nullptr;
	char* (*ChatOrEscalate)(CavsMesh*, const char* Local, const char* Remote, const char* Request, float Threshold, char** Err) = nullptr;

	char* (*SourcesCatalog)(CavsMesh*, char** Err) = nullptr;
	char* (*Catalog)(CavsMesh*, char** Err) = nullptr;
	char* (*Installed)(CavsMesh*, char** Err) = nullptr;
	char* (*DeviceInfo)(CavsMesh*, char** Err) = nullptr;

	char* (*License)(CavsMesh*, const char* Id, char** Err) = nullptr;
	char* (*ReadFile)(CavsMesh*, const char* Key, char** Err) = nullptr;
	char* (*Remove)(CavsMesh*, const char* Model, char** Err) = nullptr;
	char* (*Unload)(CavsMesh*, const char* Model, char** Err) = nullptr;
	char* (*SessionReset)(CavsMesh*, const char* Session, char** Err) = nullptr;

	char* (*Embed)(CavsMesh*, const char* Model, const char* Request, char** Err) = nullptr;
	char* (*Transcribe)(CavsMesh*, const char* Model, const char* Request, char** Err) = nullptr;
	char* (*Speak)(CavsMesh*, const char* Model, const char* Request, char** Err) = nullptr;
	char* (*Segment)(CavsMesh*, const char* Model, const char* Request, char** Err) = nullptr;
	char* (*Infer)(CavsMesh*, const char* Model, const char* Inputs, char** Err) = nullptr;
	char* (*Decide)(CavsMesh*, const char* Model, const char* Request, char** Err) = nullptr;

	/** Loads the library at Path once for the whole process and never unloads it: its threads
	 *  may still run. Later calls return the first one's result. Safe from any thread. A failed
	 *  load is tried again. */
	static const NativeApi* Load(const std::string& Path, const LibraryLoader& Loader, Error& OutError);
};

/** dlopen on macOS, Linux and Android; LoadLibrary on Windows outside the engine. */
LibraryLoader PlatformLoader();

} // namespace cavcore
