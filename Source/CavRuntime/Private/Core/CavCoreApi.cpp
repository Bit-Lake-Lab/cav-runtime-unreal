// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreApi.h"

#include "CavCoreJson.h"

#include <mutex>

#if defined(CAV_STATIC_RUNTIME) && CAV_STATIC_RUNTIME
#include "cavs_mesh.h"
#elif defined(_WIN32)
#if !defined(CAV_IN_UNREAL)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#else
#include <dlfcn.h>
#endif

namespace cavcore
{

Error Error::FromJson(const std::string& Text)
{
	Error Out;
	Json Parsed;
	std::string Why;
	if (Json::Parse(Text, Parsed, Why))
	{
		Out.Code = Parsed["error"]["code"].AsString();
		Out.Message = Parsed["error"]["message"].AsString();
	}
	if (Out.Code.empty())
	{
		Out.Code = "MESH-E-UNKNOWN";
	}
	if (Out.Message.empty())
	{
		Out.Message = Text.empty() ? "the runtime failed without saying why" : Text;
	}
	return Out;
}

Error Error::Cancelled()
{
	return Error{"MESH-E-CANCELLED", "cancelled"};
}

#if defined(CAV_STATIC_RUNTIME) && CAV_STATIC_RUNTIME

LibraryLoader PlatformLoader()
{
	return LibraryLoader();
}

const NativeApi* NativeApi::Load(const std::string&, const LibraryLoader&, Error&)
{
	static const NativeApi* const Api = []()
	{
		NativeApi* A = new NativeApi();
		A->Open = &cavs_mesh_open;
		A->Close = &cavs_mesh_close;
		A->FreeString = &cavs_mesh_free_string;
		A->Version = &cavs_mesh_version;
		A->EnsureProgress = &cavs_mesh_ensure_progress;
		A->ChatStream = &cavs_mesh_chat_stream;
		A->ChatOrEscalate = &cavs_mesh_chat_or_escalate;
		A->SourcesCatalog = &cavs_mesh_sources_catalog;
		A->Catalog = &cavs_mesh_catalog;
		A->Installed = &cavs_mesh_installed;
		A->DeviceInfo = &cavs_mesh_device_info;
		A->License = &cavs_mesh_license;
		A->ReadFile = &cavs_mesh_read_file;
		A->Remove = &cavs_mesh_remove;
		A->Unload = &cavs_mesh_unload;
		A->SessionReset = &cavs_mesh_session_reset;
		A->Embed = &cavs_mesh_embed;
		A->Transcribe = &cavs_mesh_transcribe;
		A->Speak = &cavs_mesh_speak;
		A->Segment = &cavs_mesh_segment;
		A->Infer = &cavs_mesh_infer;
#if defined(CAV_HAS_DECIDE) && CAV_HAS_DECIDE
		A->Decide = &cavs_mesh_decide;
#endif
		return A;
	}();
	return Api;
}

#else

#if defined(_WIN32)

#if defined(CAV_IN_UNREAL)
LibraryLoader PlatformLoader()
{
	return LibraryLoader(); // the engine's loader is passed instead
}
#else
namespace loader_detail
{

void* Open(const std::string& Path, std::string& OutError)
{
	const int Length = MultiByteToWideChar(CP_UTF8, 0, Path.c_str(), -1, nullptr, 0);
	std::wstring Wide(static_cast<std::size_t>(Length > 0 ? Length : 1), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, Path.c_str(), -1, &Wide[0], Length);
	void* Library = reinterpret_cast<void*>(LoadLibraryW(Wide.c_str()));
	if (!Library)
	{
		OutError = "LoadLibrary failed with " + std::to_string(GetLastError());
	}
	return Library;
}

void* Symbol(void* Library, const char* Name)
{
	return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(Library), Name));
}

} // namespace loader_detail

LibraryLoader PlatformLoader()
{
	return LibraryLoader{&loader_detail::Open, &loader_detail::Symbol};
}
#endif

#else

namespace loader_detail
{

void* Open(const std::string& Path, std::string& OutError)
{
	// RTLD_LOCAL: the library's own symbols never mix with the engine's.
	void* Library = dlopen(Path.c_str(), RTLD_NOW | RTLD_LOCAL);
	if (!Library)
	{
		const char* Why = dlerror();
		OutError = Why ? Why : "dlopen failed";
	}
	return Library;
}

void* Symbol(void* Library, const char* Name)
{
	return dlsym(Library, Name);
}

} // namespace loader_detail

LibraryLoader PlatformLoader()
{
	return LibraryLoader{&loader_detail::Open, &loader_detail::Symbol};
}

#endif

namespace api_detail
{

template <class Fn>
void Find(const LibraryLoader& Loader, void* Library, const char* Name, Fn& Out)
{
	Out = reinterpret_cast<Fn>(Loader.Symbol(Library, Name));
}

} // namespace api_detail

const NativeApi* NativeApi::Load(const std::string& Path, const LibraryLoader& Loader, Error& OutError)
{
	// Neither is ever destroyed: a worker may still use them while the process exits.
	static std::mutex* const Lock = new std::mutex();
	static const NativeApi* Loaded = nullptr;

	const std::lock_guard<std::mutex> Guard(*Lock);
	if (Loaded)
	{
		return Loaded;
	}
	if (!Loader.Open || !Loader.Symbol)
	{
		OutError = Error{"CAV-E-LIBRARY", "there is no CAV Runtime library for this platform"};
		return nullptr;
	}
	std::string Why;
	void* const Library = Loader.Open(Path, Why);
	if (!Library)
	{
		OutError = Error{"CAV-E-LIBRARY", "the CAV Runtime library could not be loaded from " + Path + ": " + Why};
		return nullptr;
	}
	NativeApi* const A = new NativeApi();
	using api_detail::Find;
	Find(Loader, Library, "cavs_mesh_open", A->Open);
	Find(Loader, Library, "cavs_mesh_close", A->Close);
	Find(Loader, Library, "cavs_mesh_free_string", A->FreeString);
	Find(Loader, Library, "cavs_mesh_version", A->Version);
	Find(Loader, Library, "cavs_mesh_ensure_progress", A->EnsureProgress);
	Find(Loader, Library, "cavs_mesh_chat_stream", A->ChatStream);
	Find(Loader, Library, "cavs_mesh_chat_or_escalate", A->ChatOrEscalate);
	Find(Loader, Library, "cavs_mesh_sources_catalog", A->SourcesCatalog);
	Find(Loader, Library, "cavs_mesh_catalog", A->Catalog);
	Find(Loader, Library, "cavs_mesh_installed", A->Installed);
	Find(Loader, Library, "cavs_mesh_device_info", A->DeviceInfo);
	Find(Loader, Library, "cavs_mesh_license", A->License);
	Find(Loader, Library, "cavs_mesh_read_file", A->ReadFile);
	Find(Loader, Library, "cavs_mesh_remove", A->Remove);
	Find(Loader, Library, "cavs_mesh_unload", A->Unload);
	Find(Loader, Library, "cavs_mesh_session_reset", A->SessionReset);
	Find(Loader, Library, "cavs_mesh_embed", A->Embed);
	Find(Loader, Library, "cavs_mesh_transcribe", A->Transcribe);
	Find(Loader, Library, "cavs_mesh_speak", A->Speak);
	Find(Loader, Library, "cavs_mesh_segment", A->Segment);
	Find(Loader, Library, "cavs_mesh_infer", A->Infer);
	Find(Loader, Library, "cavs_mesh_decide", A->Decide);
	if (!A->Open || !A->Close || !A->FreeString || !A->Version)
	{
		delete A;
		OutError = Error{"CAV-E-LIBRARY", Path + " is not a CAV Runtime library"};
		return nullptr;
	}
	Loaded = A;
	return Loaded;
}

#endif

} // namespace cavcore
