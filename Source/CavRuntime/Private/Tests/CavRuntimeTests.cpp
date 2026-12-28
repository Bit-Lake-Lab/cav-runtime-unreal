// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.
//
// Session Frontend > Automation > CavRuntime, or:
//   UnrealEditor-Cmd <project> -ExecCmds="Automation RunTests CavRuntime; Quit" -unattended -nullrhi
// Add -CavTestModel=smollm-135m to run the tests that download a model (90 MB).

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CavRuntimeConvert.h"
#include "CavRuntimeLibrary.h"
#include "CavRuntimeSettings.h"
#include "CavRuntimeSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundWaveProcedural.h"

// A macro: the flags' type is another one from Unreal 5.5 on.
#define CAV_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace CavTests
{

/** A game with the subsystem, ended when the last latent command lets go of it. */
struct FGame
{
	FGame()
	{
		Instance = NewObject<UGameInstance>(GEngine);
		Instance->AddToRoot();
		Instance->InitializeStandalone();
		Cav = Instance->GetSubsystem<UCavRuntimeSubsystem>();
	}

	~FGame()
	{
		UWorld* const World = Instance->GetWorld();
		Instance->Shutdown();
		if (World)
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
		Instance->RemoveFromRoot();
	}

	UGameInstance* Instance = nullptr;
	UCavRuntimeSubsystem* Cav = nullptr;
	bool bDone = false;
	FString Text;
};

/** Waits, frame by frame, until the game says it is done. */
static void WaitFor(FAutomationTestBase* Test, const TSharedRef<FGame>& Game, double TimeoutSeconds)
{
	const double End = FPlatformTime::Seconds() + TimeoutSeconds;
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Test, Game, End]()
	{
		if (!Game->bDone && FPlatformTime::Seconds() > End)
		{
			Test->AddError(TEXT("The runtime did not answer in time."));
			return true;
		}
		return Game->bDone;
	}));
}

} // namespace CavTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCavTypesTest, "CavRuntime.Types", CAV_TEST_FLAGS)

bool FCavTypesTest::RunTest(const FString& Parameters)
{
	const FString Mixed = TEXT("Se\u00f1al \u6f22 end");
	TestEqual(TEXT("text survives UTF-8"), CavConvert::ToFString(CavConvert::FromFString(Mixed)), Mixed);
	TestTrue(TEXT("empty text"), CavConvert::ToFString(std::string()).IsEmpty());

	FCavDecideRequest Request;
	Request.State = TEXT("The player waves.");
	FCavQuestion& Question = Request.Questions.AddDefaulted_GetRef();
	Question.Id = TEXT("act");
	Question.Options = {FCavOption(TEXT("wave"), TEXT("Wave back")), FCavOption(TEXT("ignore"))};
	std::string Json;
	cavcore::Error Error;
	TestTrue(TEXT("a request is written"), CavConvert::FromUnreal(Request).ToJson(Json, Error));
	TestEqual(TEXT("a request's JSON"), CavConvert::ToFString(Json),
		FString(TEXT("{\"state\":\"The player waves.\",\"questions\":{\"act\":{\"type\":\"choice\",\"criteria\":{\"wave\":\"Wave back\",\"ignore\":null}}}}")));

	FCavEmbedding A;
	A.Values = {1.0f, 0.0f};
	FCavEmbedding B;
	B.Values = {0.0f, 2.0f};
	TestEqual(TEXT("the same text"), UCavRuntimeLibrary::Similarity(A, A), 1.0f);
	TestEqual(TEXT("nothing in common"), UCavRuntimeLibrary::Similarity(A, B), 0.0f);

	FCavSpeech Speech;
	TestNull(TEXT("no sound"), UCavRuntimeLibrary::MakeSoundWave(Speech));
	Speech.Pcm.SetNumZeroed(48000);
	Speech.SampleRate = 24000;
	Speech.NumChannels = 1;
	const USoundWaveProcedural* const Wave = UCavRuntimeLibrary::MakeSoundWave(Speech);
	TestTrue(TEXT("a second of sound"), Wave && FMath::IsNearlyEqual(Wave->Duration, 1.0f));
	TestEqual(TEXT("a WAV file's size"), UCavRuntimeLibrary::MakeWav({0.0f, 0.5f}, 16000, 1).Num(), 48);

	TestFalse(TEXT("the default catalog"), GetDefault<UCavRuntimeSettings>()->Catalog.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCavLibraryTest, "CavRuntime.Library", CAV_TEST_FLAGS)

bool FCavLibraryTest::RunTest(const FString& Parameters)
{
	const TSharedRef<CavTests::FGame> Game = MakeShared<CavTests::FGame>();
	if (!TestNotNull(TEXT("the subsystem"), Game->Cav))
	{
		return false;
	}
	FCavRuntimeConfig Config = Game->Cav->GetConfig();
	Config.DataDirectory = TEXT("CavRuntimeTests/Library");
	TestTrue(TEXT("configured"), Game->Cav->Configure(Config));
	Game->Cav->CallJson(ECavOperation::DeviceInfo, FString(), FString(), FCavOnJson::CreateLambda(
		[this, Game = TWeakPtr<CavTests::FGame>(Game)](const FString& Json, const FCavError& Error)
		{
			TestFalse(FString::Printf(TEXT("no error (%s)"), *Error.Message), Error.IsError());
			TestTrue(TEXT("the runtime describes itself"), Json.Contains(TEXT("\"version\"")));
			TestTrue(TEXT("on the game thread"), IsInGameThread());
			Game.Pin()->bDone = true;
		}));
	TestFalse(TEXT("configured too late"), Game->Cav->Configure(Config));
	CavTests::WaitFor(this, Game, 60.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCavChatTest, "CavRuntime.Chat", CAV_TEST_FLAGS)

bool FCavChatTest::RunTest(const FString& Parameters)
{
	FString Model;
	if (!FParse::Value(FCommandLine::Get(), TEXT("CavTestModel="), Model))
	{
		AddInfo(TEXT("Not run: start the editor with -CavTestModel=smollm-135m."));
		return true;
	}
	const TSharedRef<CavTests::FGame> Game = MakeShared<CavTests::FGame>();
	const TWeakPtr<CavTests::FGame> Weak = Game;
	FCavRuntimeConfig Config = Game->Cav->GetConfig();
	Config.DataDirectory = TEXT("CavRuntimeTests/Chat");
	Game->Cav->Configure(Config);
	Game->Cav->EnsureModel(Model, FCavEnsureOptions(), FCavOnReady::CreateLambda(
		[this, Weak, Model](const FCavReadyModel&, const FCavError& Error)
		{
			const TSharedPtr<CavTests::FGame> Playing = Weak.Pin();
			if (!TestFalse(FString::Printf(TEXT("the model is ready (%s)"), *Error.Message), Error.IsError()))
			{
				Playing->bDone = true;
				return;
			}
			FCavChatRequest Request;
			Request.Messages.Emplace(TEXT("user"), TEXT("Say hello."));
			Request.MaxTokens = 16;
			Playing->Cav->Chat(Model, Request, FCavOnChat::CreateLambda(
				[this, Weak, Model](const FCavChatResponse& Response, const FCavError& ChatError)
				{
					TestFalse(TEXT("the chat ends well"), ChatError.IsError());
					TestFalse(TEXT("there is an answer"), Response.Text.IsEmpty());
					TestEqual(TEXT("the pieces make the answer"), Weak.Pin()->Text, Response.Text);
					FCavDecideRequest Decision;
					Decision.State = TEXT("The player draws a sword.");
					FCavQuestion& Question = Decision.Questions.AddDefaulted_GetRef();
					Question.Id = TEXT("act");
					Question.Options = {FCavOption(TEXT("fight")), FCavOption(TEXT("flee"))};
					Weak.Pin()->Cav->Decide(Model, Decision, FCavOnDecided::CreateLambda(
						[this, Weak](const FCavDecideResponse& Decided, const FCavError& DecideError)
						{
							TestFalse(FString::Printf(TEXT("it decides (%s)"), *DecideError.Message), DecideError.IsError());
							const FCavAnswer* const Answer = Decided.Find(TEXT("act"));
							TestTrue(TEXT("one of the options"), Answer && (Answer->Choice == TEXT("fight") || Answer->Choice == TEXT("flee")));
							Weak.Pin()->bDone = true;
						}));
				}),
				FCavOnText::CreateLambda([Weak](const FString& Piece) { Weak.Pin()->Text += Piece; }));
		}));
	CavTests::WaitFor(this, Game, 900.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
