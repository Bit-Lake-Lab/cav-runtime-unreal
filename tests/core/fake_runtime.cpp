// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// A stand-in for the runtime library, with the C API's behaviour and none of its models: it
// answers at once or as slowly as a test asks. The model's name chooses what happens.

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#if defined(_WIN32)
#define FAKE_API extern "C" __declspec(dllexport)
#else
#define FAKE_API extern "C" __attribute__((visibility("default")))
#endif

struct CavsMesh
{
	std::string Config;
	std::atomic<int> InCall{0};
};

static std::atomic<int> GOpen{0};
static std::atomic<int> GBadClose{0};
static std::atomic<int> GStrings{0};

static char* Text(const std::string& S)
{
	++GStrings;
	char* Out = static_cast<char*>(std::malloc(S.size() + 1));
	std::memcpy(Out, S.c_str(), S.size() + 1);
	return Out;
}

static char* Fail(char** Err, const char* Code, const char* Message)
{
	*Err = Text(std::string("{\"error\":{\"message\":\"") + Message + "\",\"type\":\"" + Code + "\",\"code\":\"" + Code + "\"}}");
	return nullptr;
}

static void Sleep(int Ms)
{
	std::this_thread::sleep_for(std::chrono::milliseconds(Ms));
}

struct InCall
{
	explicit InCall(CavsMesh* InMesh) : Mesh(InMesh) { ++Mesh->InCall; }
	~InCall() { --Mesh->InCall; }
	CavsMesh* Mesh;
};

using OnPiece = int (*)(const char*, void*);

FAKE_API int fake_open_count() { return GOpen; }
FAKE_API int fake_bad_closes() { return GBadClose; }
FAKE_API int fake_live_strings() { return GStrings; }

FAKE_API const char* cavs_mesh_version() { return "0.0.0-fake"; }
FAKE_API void cavs_mesh_free_string(char* S)
{
	if (S)
	{
		--GStrings;
		std::free(S);
	}
}

FAKE_API CavsMesh* cavs_mesh_open(const char* Config, char** Err)
{
	if (std::strstr(Config, "refuse-to-open"))
	{
		Fail(Err, "MESH-E-INVALID", "refused");
		return nullptr;
	}
	if (GOpen > 0 && std::strstr(Config, "one-at-a-time"))
	{
		Fail(Err, "MESH-E-CAVS", "in use by another process");
		return nullptr;
	}
	++GOpen;
	CavsMesh* Mesh = new CavsMesh();
	Mesh->Config = Config;
	return Mesh;
}

FAKE_API void cavs_mesh_close(CavsMesh* Mesh)
{
	if (Mesh->InCall != 0)
	{
		++GBadClose;
	}
	--GOpen;
	delete Mesh;
}

FAKE_API char* cavs_mesh_ensure_progress(CavsMesh* Mesh, const char* Model, const char*, OnPiece OnEvent, void* User, char** Err)
{
	const InCall Guard(Mesh);
	const int Steps = std::strcmp(Model, "slow") == 0 ? 2000 : 5;
	for (int I = 1; I <= Steps; ++I)
	{
		const std::string Event = std::string("{\"model\":\"") + Model + "\",\"phase\":\"download\",\"done\":" + std::to_string(I)
			+ ",\"total\":" + std::to_string(Steps) + "}";
		if (OnEvent && !OnEvent(Event.c_str(), User))
		{
			return Fail(Err, "MESH-E-CANCELLED", "stopped");
		}
		Sleep(Steps > 5 ? 5 : 0);
	}
	return Text(std::string("{\"model\":\"") + Model + "\",\"engine\":\"mock\",\"offline\":false,\"bytes_fetched\":5}");
}

FAKE_API char* cavs_mesh_chat_stream(CavsMesh* Mesh, const char* Model, const char* Request, OnPiece OnText, void* User, char**)
{
	const InCall Guard(Mesh);
	const bool bSlow = std::strcmp(Model, "slow") == 0;
	// "Señal 🎮 lista", cut inside the characters of two and four bytes.
	const char* const Pieces[] = {"Se\xC3", "\xB1" "al \xF0\x9F", "\x8E\xAE lis", "ta"};
	const char* Finish = "stop";
	for (int Round = 0; Round < (bSlow ? 1000 : 1) && std::strcmp(Finish, "stop") == 0; ++Round)
	{
		for (const char* Piece : Pieces)
		{
			if (!OnText(Piece, User))
			{
				Finish = "cancelled";
				break;
			}
			Sleep(bSlow ? 3 : 0);
		}
	}
	(void)Request;
	return Text(std::string("{\"choices\":[{\"index\":0,\"finish_reason\":\"") + Finish
		+ "\",\"message\":{\"role\":\"assistant\",\"content\":\"Se\\u00f1al \\ud83c\\udfae lista\"}}],\"usage\":{\"completion_tokens\":4}}");
}

// Deaf to cancellation, as the calls without a callback are.
FAKE_API char* cavs_mesh_embed(CavsMesh* Mesh, const char* Model, const char*, char**)
{
	const InCall Guard(Mesh);
	Sleep(std::strcmp(Model, "slow") == 0 ? 700 : 0);
	return Text("{\"data\":[{\"index\":1,\"embedding\":[0.5,-1]},{\"index\":0,\"embedding\":[1e-3,2]}]}");
}

FAKE_API char* cavs_mesh_installed(CavsMesh* Mesh, char**)
{
	const InCall Guard(Mesh);
	return Text(Mesh->Config);
}

FAKE_API char* cavs_mesh_unload(CavsMesh* Mesh, const char* Model, char**)
{
	const InCall Guard(Mesh);
	return Text(std::string("{\"unloaded\":true,\"asked\":\"") + Model + "\"}");
}

#if defined(FAKE_DECIDES)
FAKE_API char* cavs_mesh_decide(CavsMesh* Mesh, const char*, const char*, char**)
{
	const InCall Guard(Mesh);
	return Text(R"({"answers":{"mood":{"type":"choice","choice":"angry","probabilities":{"calm":0.1,"angry":0.9},"confidence":0.8},
		"trusts":{"type":"noul","noul":0.25},
		"danger":{"type":"score","score":1.7,"legend":{"0":"none","1":"some","2":"high"},"probabilities":{"0":0.1,"1":0.1,"2":0.8},"confidence":0.6},
		"wants":{"type":"choice","choices":["gold","food"],"probabilities":{"gold":0.9,"food":0.7,"war":0.1}},
		"who":{"type":"entities","entities":[{"label":"person","text":"Ana","start":0,"end":3,"score":0.99}]}},
		"usage":{"input_tokens":12,"output_tokens":0}})");
}
#endif
