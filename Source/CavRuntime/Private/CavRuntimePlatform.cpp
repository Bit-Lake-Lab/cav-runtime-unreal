// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimePlatform.h"

#include "CavRuntimeConvert.h"
#include "CavRuntimeModule.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace CavPlatform
{

#if PLATFORM_WINDOWS
static void* OpenLibrary(const std::string& Path, std::string& OutError)
{
	void* const Library = FPlatformProcess::GetDllHandle(*CavConvert::ToFString(Path));
	if (!Library)
	{
		OutError = "Windows could not load it";
	}
	return Library;
}

static void* FindSymbol(void* Library, const char* Name)
{
	return FPlatformProcess::GetDllExport(Library, ANSI_TO_TCHAR(Name));
}
#endif

static cavcore::LibraryLoader GetLoader()
{
#if PLATFORM_WINDOWS
	return cavcore::LibraryLoader{&OpenLibrary, &FindSymbol};
#else
	return cavcore::PlatformLoader();
#endif
}

static FString GetLibraryPath()
{
#if !UE_BUILD_SHIPPING
	const FString Override = FPlatformMisc::GetEnvironmentVariable(TEXT("CAV_RUNTIME_LIBRARY"));
	if (!Override.IsEmpty())
	{
		return Override;
	}
#endif
#if PLATFORM_ANDROID
	return TEXT("libmesh_ffi.so"); // in the APK's folder of libraries, where the system looks
#elif PLATFORM_IOS
	return FString(); // part of the executable
#else
#if PLATFORM_WINDOWS
	const TCHAR* const Name = TEXT("Win64/mesh_ffi.dll");
#elif PLATFORM_MAC
	const TCHAR* const Name = TEXT("Mac/libmesh_ffi.dylib");
#elif PLATFORM_CPU_ARM_FAMILY
	const TCHAR* const Name = TEXT("LinuxArm64/libmesh_ffi.so");
#else
	const TCHAR* const Name = TEXT("Linux/libmesh_ffi.so");
#endif
	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("CavRuntime"));
	if (!Plugin.IsValid())
	{
		return Name;
	}
	return FPaths::ConvertRelativePathToFull(
		FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source/ThirdParty/CavRuntimeLibrary/lib"), Name));
#endif
}

/** The same folder, as the engine's file functions know it. */
static FString GetEngineDataDirectory(const FCavRuntimeConfig& Config)
{
#if PLATFORM_ANDROID || PLATFORM_IOS
	// The folder for what a game downloads; Saved goes in the player's backups.
	const FString Base = FPaths::ProjectPersistentDownloadDir();
#else
	const FString Base = FPaths::ProjectSavedDir();
#endif
	FString Directory = Config.DataDirectory.IsEmpty() ? FString(TEXT("CavRuntime")) : Config.DataDirectory;
	if (FPaths::IsRelative(Directory))
	{
		Directory = FPaths::Combine(Base, Directory);
	}
	return Directory;
}

FString GetDataDirectory(const FCavRuntimeConfig& Config)
{
	// The runtime opens files itself, so it needs the system's own path.
	return FPaths::ConvertRelativePathToFull(
		IFileManager::Get().ConvertToAbsolutePathForExternalAppForWrite(*GetEngineDataDirectory(Config)));
}

/** The bundle's files through the engine (a folder, a .pak, an OBB), and so the player's: the
 *  core names them inside SystemRoot, which the engine knows as EngineRoot. */
static cavcore::BundleFiles MakeBundleFiles(const FString& Bundle, const std::string& SystemRoot, const FString& EngineRoot)
{
	const auto InEngine = [SystemRoot, EngineRoot](const std::string& Path)
	{
		return EngineRoot + CavConvert::ToFString(Path.substr(SystemRoot.size()));
	};
	cavcore::BundleFiles Files;
	Files.ReadSource = [Bundle](const std::string& Relative, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *(Bundle / CavConvert::ToFString(Relative)), FILEREAD_Silent))
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<std::size_t>(Bytes.Num()));
		return true;
	};
	Files.Copy = [Bundle, InEngine](const std::string& Relative, const std::string& Target)
	{
		IPlatformFile& Disk = FPlatformFileManager::Get().GetPlatformFile();
		const FString To = InEngine(Target);
		Disk.CreateDirectoryTree(*FPaths::GetPath(To));
		Disk.DeleteFile(*To);
		return Disk.CopyFile(*To, *(Bundle / CavConvert::ToFString(Relative)));
	};
	Files.ReadTarget = [InEngine](const std::string& Path, std::string& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *InEngine(Path), FILEREAD_Silent))
		{
			return false;
		}
		Out.assign(reinterpret_cast<const char*>(Bytes.GetData()), static_cast<std::size_t>(Bytes.Num()));
		return true;
	};
	Files.WriteTarget = [InEngine](const std::string& Path, const std::string& Text)
	{
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Text.data()), static_cast<int32>(Text.size()));
		return FFileHelper::SaveArrayToFile(Bytes, *InEngine(Path));
	};
	Files.TargetSize = [InEngine](const std::string& Path)
	{
		return static_cast<std::int64_t>(FPlatformFileManager::Get().GetPlatformFile().FileSize(*InEngine(Path)));
	};
	Files.DeleteFolder = [InEngine](const std::string& Path)
	{
		return FPlatformFileManager::Get().GetPlatformFile().DeleteDirectoryRecursively(*InEngine(Path));
	};
	return Files;
}

cavcore::RuntimeConfig MakeCoreConfig(const FCavRuntimeConfig& Config)
{
	using CavConvert::FromFString;

	cavcore::RuntimeConfig Out;
	Out.LibraryPath = FromFString(GetLibraryPath());
	Out.Loader = GetLoader();
	Out.DataDir = FromFString(GetDataDirectory(Config));
	Out.Source = FromFString(Config.Source);
	Out.Catalog = FromFString(Config.Catalog);
	Out.Token = FromFString(Config.SourceToken);
	for (const FString& Rule : Config.Requires)
	{
		Out.Requires.push_back(FromFString(Rule));
	}
	Out.MaxThreads = FMath::Clamp(Config.MaxConcurrentCalls, 1, 16);

	if (!Config.BundledModelsDirectory.IsEmpty())
	{
		if (!Config.Source.IsEmpty())
		{
			UE_LOG(LogCavRuntime, Warning, TEXT("Source is set, so the bundled models are not used: the runtime reads one or the other."));
		}
		else
		{
			const FString Bundle = FPaths::Combine(FPaths::ProjectContentDir(), Config.BundledModelsDirectory);
			const std::string Root = Out.DataDir + "/bundled";
			const FString EngineRoot = GetEngineDataDirectory(Config) + TEXT("/bundled");
			Out.Prepare = [Bundle, Root, EngineRoot](cavcore::RuntimeConfig& Opening, cavcore::Error& OutError)
			{
				return cavcore::InstallBundle(MakeBundleFiles(Bundle, Root, EngineRoot), Root, Opening.Source, Opening.Aliases, OutError);
			};
		}
	}
	return Out;
}

} // namespace CavPlatform
