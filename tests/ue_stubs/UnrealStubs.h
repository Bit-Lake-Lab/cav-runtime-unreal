// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// The few declarations of Unreal Engine that this plugin and its demo use, written from the
// public API documentation, so that a C++ compiler can read the engine layer without the engine.
// It finds typing errors, wrong arguments and delegates that do not match. It is NOT a build with
// UnrealBuildTool: nothing here runs, UnrealHeaderTool does not see the UCLASS and UFUNCTION
// macros, and a signature written wrong here hides a mistake made with it there.
//
// Everything the .cpp files include resolves to this one file (tests/check_unreal.py).

#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using int16 = std::int16_t;
using int32 = std::int32_t;
using int64 = std::int64_t;
using uint8 = std::uint8_t;
using uint32 = std::uint32_t;
using TCHAR = char16_t;
using ANSICHAR = char;

// Macros of the engine's own names: what the core and this layer must not call their things.
#define check(Expression) static_assert(sizeof(Expression) != 0, "")
#define verify(Expression) check(Expression)
#define ensure(Expression) (!!(Expression))
#define PI (3.1415926535897932f)
#define TEXT(Literal) u##Literal
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define GENERATED_BODY() \
public: \
	static class UClass* StaticClass(); \
	using ThisClassMarker = void;
#define CAVRUNTIME_API
#define WITH_DEV_AUTOMATION_TESTS 1
#ifndef UE_BUILD_SHIPPING
#define UE_BUILD_SHIPPING 0
#endif
#define ANSI_TO_TCHAR(Text) (StubAnsiToTchar(Text))
const TCHAR* StubAnsiToTchar(const ANSICHAR* Text);

template <class T>
std::remove_reference_t<T>&& MoveTemp(T&& Value)
{
	return static_cast<std::remove_reference_t<T>&&>(Value);
}

// Containers and text

template <class T>
class TArray
{
public:
	TArray() = default;
	TArray(std::initializer_list<T> In) : Data(In) {}
	int32 Num() const { return static_cast<int32>(Data.size()); }
	T* GetData() { return Data.data(); }
	const T* GetData() const { return Data.data(); }
	void Reserve(int32 Count) { Data.reserve(static_cast<std::size_t>(Count)); }
	int32 Add(const T& Value)
	{
		Data.push_back(Value);
		return Num() - 1;
	}
	template <class... Args>
	int32 Emplace(Args&&... Values)
	{
		Data.push_back(T(std::forward<Args>(Values)...));
		return Num() - 1;
	}
	T& AddDefaulted_GetRef()
	{
		Data.emplace_back();
		return Data.back();
	}
	void Append(const T* Values, int32 Count) { Data.insert(Data.end(), Values, Values + Count); }
	void SetNumZeroed(int32 Count) { Data.resize(static_cast<std::size_t>(Count)); }
	void RemoveAt(int32 Index) { Data.erase(Data.begin() + Index); }
	template <class Predicate>
	const T* FindByPredicate(Predicate P) const
	{
		for (const T& One : Data)
		{
			if (P(One))
			{
				return &One;
			}
		}
		return nullptr;
	}
	T& operator[](int32 Index) { return Data[static_cast<std::size_t>(Index)]; }
	const T& operator[](int32 Index) const { return Data[static_cast<std::size_t>(Index)]; }
	auto begin() const { return Data.begin(); }
	auto end() const { return Data.end(); }

private:
	std::vector<T> Data;
};

template <class K, class V>
class TMap
{
public:
	V& Add(const K& Key, const V& Value);
};

class FString
{
public:
	FString() = default;
	FString(const TCHAR* In);
	bool IsEmpty() const;
	int32 Len() const;
	void Reset();
	void AppendChars(const TCHAR* Text, int32 Count);
	bool Contains(const FString& Other) const;
	FString Mid(int32 Start, int32 Count) const;
	const TCHAR* operator*() const;
	FString& operator+=(const FString& Other);
	template <class... Args>
	static FString Printf(const TCHAR* Format, Args... Values)
	{
		static_assert((std::is_trivially_copyable_v<Args> && ...), "Printf takes plain values: write *Text");
		return FString();
	}
};
FString operator+(const FString& A, const FString& B);
FString operator+(const TCHAR* A, const FString& B);
FString operator+(const FString& A, const TCHAR* B);
FString operator/(const FString& A, const FString& B);
bool operator==(const FString& A, const FString& B);
bool operator==(const FString& A, const TCHAR* B);

class FName
{
public:
	FName(const TCHAR* In);
};

struct FUTF8ToTCHAR
{
	FUTF8ToTCHAR(const ANSICHAR* Text, int32 Length);
	const TCHAR* Get() const;
	int32 Length() const;
};
struct FTCHARToUTF8
{
	FTCHARToUTF8(const TCHAR* Text, int32 Length);
	const ANSICHAR* Get() const;
	int32 Length() const;
};

// Functions, pointers, delegates

template <class T>
using TFunction = std::function<T>;

template <class T>
class TSharedRef;
template <class T>
class TSharedPtr
{
public:
	TSharedPtr() = default;
	TSharedPtr(std::nullptr_t) {}
	TSharedPtr(const TSharedRef<T>& In);
	bool IsValid() const { return static_cast<bool>(P); }
	void Reset() { P.reset(); }
	T* operator->() const { return P.get(); }
	T& operator*() const { return *P; }
	std::shared_ptr<T> P;
};
template <class T>
class TSharedRef
{
public:
	T* operator->() const { return P.get(); }
	std::shared_ptr<T> P;
};
template <class T>
TSharedPtr<T>::TSharedPtr(const TSharedRef<T>& In) : P(In.P)
{
}
template <class T, class... Args>
TSharedRef<T> MakeShared(Args&&... Values)
{
	return TSharedRef<T>{std::make_shared<T>(std::forward<Args>(Values)...)};
}
template <class T>
class TWeakPtr
{
public:
	TWeakPtr(const TSharedRef<T>& In) : P(In.P) {}
	TSharedPtr<T> Pin() const
	{
		TSharedPtr<T> Out;
		Out.P = P.lock();
		return Out;
	}
	std::weak_ptr<T> P;
};

template <class T>
class TWeakObjectPtr
{
public:
	TWeakObjectPtr() = default;
	TWeakObjectPtr& operator=(T* In)
	{
		Object = In;
		return *this;
	}
	T* Get() const { return Object; }

private:
	T* Object = nullptr;
};
template <class T>
class TObjectPtr
{
public:
	TObjectPtr() = default;
	TObjectPtr(T* In) : Object(In) {}
	T* operator->() const { return Object; }
	operator T*() const { return Object; }

private:
	T* Object = nullptr;
};

template <class R, class... Params>
class TStubDelegate
{
public:
	template <class U>
	static TStubDelegate CreateUObject(U* Object, R (U::*Method)(Params...))
	{
		TStubDelegate Out;
		Out.Call = [Object, Method](Params... Values) { return (Object->*Method)(Values...); };
		return Out;
	}
	template <class F>
	static TStubDelegate CreateLambda(F&& Lambda)
	{
		TStubDelegate Out;
		Out.Call = std::forward<F>(Lambda);
		return Out;
	}
	bool ExecuteIfBound(Params... Values) const
	{
		static_assert(std::is_void_v<R>, "");
		return Call ? (Call(Values...), true) : false;
	}

private:
	std::function<R(Params...)> Call;
};
template <class... Params>
class TStubMulticast
{
public:
	void Broadcast(Params... Values) const;
};
#define DECLARE_DELEGATE_OneParam(Name, P1) typedef TStubDelegate<void, P1> Name
#define DECLARE_DELEGATE_TwoParams(Name, P1, P2) typedef TStubDelegate<void, P1, P2> Name
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(Name, P1, N1) typedef TStubMulticast<P1> Name
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(Name, P1, N1, P2, N2) typedef TStubMulticast<P1, P2> Name
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(Name, P1, N1, P2, N2, P3, N3) typedef TStubMulticast<P1, P2, P3> Name
#define DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(Name, P1, N1, P2, N2, P3, N3, P4, N4) typedef TStubMulticast<P1, P2, P3, P4> Name

// Logging, modules, files

namespace ELogVerbosity
{
enum Type
{
	Error,
	Warning,
	Display,
	Log,
	All
};
}
#define DECLARE_LOG_CATEGORY_EXTERN(Name, Default, Compiled) \
	extern struct FStub##Name \
	{ \
		static constexpr ELogVerbosity::Type Levels[] = {ELogVerbosity::Default, ELogVerbosity::Compiled}; \
	} Name
#define DEFINE_LOG_CATEGORY(Name) FStub##Name Name
#define UE_LOG(Category, Verbosity, Format, ...) \
	do \
	{ \
		(void)Category; \
		(void)ELogVerbosity::Verbosity; \
		(void)FString::Printf(Format, ##__VA_ARGS__); \
	} while (false)

class IModuleInterface
{
public:
	virtual ~IModuleInterface() = default;
	virtual void StartupModule() {}
	virtual void ShutdownModule() {}
	virtual bool SupportsDynamicReloading() { return true; }
};
class FDefaultGameModuleImpl : public IModuleInterface
{
};
#define IMPLEMENT_MODULE(Class, Name) IModuleInterface* StubModule##Name() { return new Class(); }
#define IMPLEMENT_PRIMARY_GAME_MODULE(Class, Name, Text) IMPLEMENT_MODULE(Class, Name)

class IPlugin
{
public:
	virtual ~IPlugin() = default;
	virtual const FString& GetBaseDir() const = 0;
};
class IPluginManager
{
public:
	virtual ~IPluginManager() = default;
	static IPluginManager& Get();
	virtual TSharedPtr<IPlugin> FindPlugin(const FString& Name) = 0;
};

class IPlatformFile
{
public:
	virtual ~IPlatformFile() = default;
	virtual bool DeleteFile(const TCHAR* Filename) = 0;
	virtual int64 FileSize(const TCHAR* Filename) = 0;
	virtual bool CreateDirectoryTree(const TCHAR* Directory) = 0;
	virtual bool DeleteDirectoryRecursively(const TCHAR* Directory) = 0;
	virtual bool CopyFile(const TCHAR* To, const TCHAR* From) = 0;
};
class FPlatformFileManager
{
public:
	static FPlatformFileManager& Get();
	IPlatformFile& GetPlatformFile();
};
class IFileManager
{
public:
	virtual ~IFileManager() = default;
	static IFileManager& Get();
	virtual FString ConvertToAbsolutePathForExternalAppForWrite(const TCHAR* Filename) = 0;
};
enum EFileRead
{
	FILEREAD_Silent = 2
};
struct FFileHelper
{
	static bool LoadFileToArray(TArray<uint8>& Result, const TCHAR* Filename, uint32 Flags = 0);
	static bool SaveArrayToFile(const TArray<uint8>& Array, const TCHAR* Filename);
};
struct FPaths
{
	static FString ProjectContentDir();
	static FString ProjectSavedDir();
	static FString ProjectPersistentDownloadDir();
	static FString ConvertRelativePathToFull(const FString& Path);
	static FString GetPath(const FString& Path);
	static bool IsRelative(const FString& Path);
	template <class... Args>
	static FString Combine(Args&&... Parts)
	{
		return (FString(Parts) / ... / FString());
	}
};
struct FPlatformMisc
{
	static FString GetEnvironmentVariable(const TCHAR* Name);
};
struct FPlatformProcess
{
	static void* GetDllHandle(const TCHAR* Filename);
	static void* GetDllExport(void* Handle, const TCHAR* Name);
};
struct FPlatformTime
{
	static double Seconds();
};
struct FCommandLine
{
	static const TCHAR* Get();
};
struct FParse
{
	static bool Value(const TCHAR* Stream, const TCHAR* Match, FString& Out);
};
struct FBase64
{
	static FString Encode(const TArray<uint8>& Source);
};
struct FMath
{
	template <class T>
	static T Clamp(T Value, T Low, T High);
	template <class T>
	static T Max(T A, T B);
	static double Sqrt(double Value);
	static int32 RoundToInt(float Value);
	static bool IsNearlyEqual(float A, float B, float Tolerance = 1.0e-8f);
};
bool IsInGameThread();

// Objects

class UWorld;
class UGameInstance;

class UClass
{
};
class UObject
{
public:
	virtual ~UObject() = default;
	void AddToRoot();
	void RemoveFromRoot();
	FString GetName() const;
	virtual UWorld* GetWorld() const { return nullptr; }
};
template <class T>
T* NewObject(UObject* Outer = nullptr);
template <class T>
const T* GetDefault();
template <class T>
T* Cast(UObject* Object);
template <class T>
class TSubclassOf
{
public:
	TSubclassOf& operator=(UClass* In);
};

class FSubsystemCollectionBase
{
};
class USubsystem : public UObject
{
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) { (void)Collection; }
	virtual void Deinitialize() {}
};
class UGameInstanceSubsystem : public USubsystem
{
public:
	using Super = USubsystem;
};
class UDeveloperSettings : public UObject
{
public:
	virtual FName GetCategoryName() const;
};
class UBlueprintFunctionLibrary : public UObject
{
};
class UBlueprintAsyncActionBase : public UObject
{
public:
	virtual void Activate();
	virtual void RegisterWithGameInstance(const UObject* WorldContextObject);
	virtual void RegisterWithGameInstance(UGameInstance* GameInstance);
	virtual void SetReadyToDestroy();
};
class UCancellableAsyncAction : public UBlueprintAsyncActionBase
{
public:
	virtual void Cancel();
	virtual bool IsActive() const;
	virtual bool ShouldBroadcastDelegates() const;
};

class UGameInstance : public UObject
{
public:
	template <class T>
	T* GetSubsystem() const;
	void InitializeStandalone();
	virtual void Shutdown();
};
class UWorld : public UObject
{
public:
	UGameInstance* GetGameInstance() const;
	void DestroyWorld(bool bInformEngineOfWorld);
	template <class T>
	T* SpawnActor();
};
enum class EGetWorldErrorMode
{
	ReturnNull,
	LogAndReturnNull,
	Assert
};
class UEngine : public UObject
{
public:
	UWorld* GetWorldFromContextObject(const UObject* Object, EGetWorldErrorMode ErrorMode) const;
	void DestroyWorldContext(UWorld* World);
};
extern UEngine* GEngine;

struct FTickerDelegateResult;
using FTickerDelegate = TStubDelegate<bool, float>;
class FTSTicker
{
public:
	struct FDelegateHandle
	{
	};
	static FTSTicker& GetCoreTicker();
	FDelegateHandle AddTicker(const FTickerDelegate& Delegate, float Delay = 0.0f);
	static void RemoveTicker(FDelegateHandle Handle);
};

class USoundWave : public UObject
{
public:
	float Duration = 0.0f;
	int32 NumChannels = 0;
	uint8 bLooping : 1;
	void SetSampleRate(uint32 Rate, bool bFromEditor = false);
};
class USoundWaveProcedural : public USoundWave
{
public:
	void QueueAudio(const uint8* Data, const int32 Bytes);
};

// Automation

enum class EAutomationTestFlags : uint32
{
	EditorContext = 1,
	ClientContext = 2,
	ProductFilter = 4
};
constexpr EAutomationTestFlags operator|(EAutomationTestFlags A, EAutomationTestFlags B)
{
	return static_cast<EAutomationTestFlags>(static_cast<uint32>(A) | static_cast<uint32>(B));
}
class FAutomationTestBase
{
public:
	virtual ~FAutomationTestBase() = default;
	void AddError(const FString& Text);
	void AddInfo(const FString& Text);
	bool TestTrue(const FString& What, bool bValue);
	bool TestFalse(const FString& What, bool bValue);
	bool TestEqual(const TCHAR* What, const FString& Actual, const FString& Expected);
	bool TestEqual(const TCHAR* What, float Actual, float Expected);
	bool TestEqual(const TCHAR* What, int32 Actual, int32 Expected);
	bool TestNull(const TCHAR* What, const void* Pointer);
	bool TestNotNull(const TCHAR* What, const void* Pointer);
	virtual bool RunTest(const FString& Parameters) = 0;
};
class FFunctionLatentCommand
{
public:
	FFunctionLatentCommand(TFunction<bool()> Function);
};
#define ADD_LATENT_AUTOMATION_COMMAND(Command) (void)(Command)
#define IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, Flags) \
	class Class : public FAutomationTestBase \
	{ \
	public: \
		static constexpr EAutomationTestFlags TestFlags = Flags; \
		virtual bool RunTest(const FString& Parameters) override; \
	};

// What the demo uses

struct FLinearColor
{
	static const FLinearColor White;
	static const FLinearColor Yellow;
	static const FLinearColor Green;
	static const FLinearColor Gray;
};
struct FKey
{
};
struct EKeys
{
	static const FKey One;
	static const FKey Two;
	static const FKey Three;
};
class AActor : public UObject
{
public:
	UGameInstance* GetGameInstance() const;

protected:
	virtual void BeginPlay();
};
class UCanvas : public UObject
{
};
class UFont;
class APlayerController;
class AHUD : public AActor
{
public:
	virtual void DrawHUD();
	APlayerController* GetOwningPlayerController() const;
	void DrawText(const FString& Text, FLinearColor Color, float X, float Y, UFont* Font = nullptr, float Scale = 1.0f, bool bScalePosition = false);

protected:
	TObjectPtr<UCanvas> Canvas;
};
class APlayerController : public AActor
{
public:
	AHUD* GetHUD() const;
	bool WasInputKeyJustPressed(FKey Key) const;
};
class AGameModeBase : public AActor
{
public:
	TSubclassOf<AHUD> HUDClass;
	virtual void PostLogin(APlayerController* NewPlayer);
};
