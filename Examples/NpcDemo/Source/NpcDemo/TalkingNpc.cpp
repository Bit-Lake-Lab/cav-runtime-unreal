// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "TalkingNpc.h"

#include "Engine/GameInstance.h"

UCavRuntimeSubsystem* ATalkingNpc::GetCav() const
{
	const UGameInstance* const Game = GetGameInstance();
	return Game ? Game->GetSubsystem<UCavRuntimeSubsystem>() : nullptr;
}

void ATalkingNpc::BeginPlay()
{
	Super::BeginPlay();
	Speech = TEXT("(waking up)");
	Conversation.Emplace(TEXT("system"), Persona);
	UCavRuntimeSubsystem* const Cav = GetCav();
	if (!Cav)
	{
		return;
	}
	// The first time, this downloads the model. A real game does it behind a loading screen, or
	// ships the model with the game.
	Cav->EnsureModel(ChatModel, FCavEnsureOptions(), FCavOnReady::CreateUObject(this, &ATalkingNpc::OnChatModelReady),
		FCavOnProgress::CreateUObject(this, &ATalkingNpc::OnProgress));
	if (!DecideModel.IsEmpty())
	{
		Cav->EnsureModel(DecideModel, FCavEnsureOptions(), FCavOnReady::CreateUObject(this, &ATalkingNpc::OnDecideModelReady));
	}
}

void ATalkingNpc::OnProgress(const FCavProgress& Progress)
{
	Speech = FString::Printf(TEXT("(%s %d%%)"), *Progress.Phase, FMath::RoundToInt(Progress.Fraction * 100.0f));
}

void ATalkingNpc::OnChatModelReady(const FCavReadyModel& Model, const FCavError& Error)
{
	bChatReady = !Error.IsError();
	Speech = Error.IsError() ? Error.Message : FString(TEXT("What do you want?"));
}

void ATalkingNpc::OnDecideModelReady(const FCavReadyModel& Model, const FCavError& Error)
{
	bDecideReady = !Error.IsError();
}

void ATalkingNpc::Hear(const FString& Words)
{
	UCavRuntimeSubsystem* const Cav = GetCav();
	if (!Cav || !bChatReady)
	{
		return;
	}
	Cav->Cancel(Answering); // the player interrupts
	Speech.Reset();
	Conversation.Emplace(TEXT("user"), Words);

	FCavChatRequest Request;
	Request.Messages = Conversation;
	Request.MaxTokens = 60;
	Request.Session = GetName();
	Answering = Cav->Chat(ChatModel, Request, FCavOnChat::CreateUObject(this, &ATalkingNpc::OnAnswered),
		FCavOnText::CreateUObject(this, &ATalkingNpc::OnPiece));

	if (bDecideReady)
	{
		FCavDecideRequest Decision;
		Decision.State = FString::Printf(TEXT("%s A traveller tells him: \"%s\""), *Persona, *Words);
		FCavQuestion& Question = Decision.Questions.AddDefaulted_GetRef();
		Question.Id = TEXT("action");
		Question.Instructions = TEXT("What does the blacksmith do?");
		Question.Options = {
			FCavOption(TEXT("talk"), TEXT("He goes on talking")),
			FCavOption(TEXT("trade"), TEXT("He shows what he sells")),
			FCavOption(TEXT("attack"), TEXT("He defends himself with his hammer")),
			FCavOption(TEXT("flee"), TEXT("He runs away")),
		};
		Cav->Decide(DecideModel, Decision, FCavOnDecided::CreateUObject(this, &ATalkingNpc::OnDecided));
	}
}

void ATalkingNpc::OnPiece(const FString& Piece)
{
	Speech += Piece;
}

void ATalkingNpc::OnAnswered(const FCavChatResponse& Response, const FCavError& Error)
{
	if (Error.IsCancelled())
	{
		return;
	}
	if (Error.IsError())
	{
		Speech = Error.Message;
		return;
	}
	Conversation.Emplace(TEXT("assistant"), Response.Text);
	constexpr int32 MaxRemembered = 13; // the persona, and the last six turns
	while (Conversation.Num() > MaxRemembered)
	{
		Conversation.RemoveAt(1);
	}
}

void ATalkingNpc::OnDecided(const FCavDecideResponse& Response, const FCavError& Error)
{
	const FCavAnswer* const Answer = Response.Find(TEXT("action"));
	if (Error.IsError() || !Answer)
	{
		return;
	}
	Confidence = Answer->Confidence;
	Action = Answer->Choice == TEXT("trade") ? ENpcAction::Trade
		: Answer->Choice == TEXT("attack") ? ENpcAction::Attack
		: Answer->Choice == TEXT("flee") ? ENpcAction::Flee
		: ENpcAction::Talk;
	// Here a game starts the behaviour: opens the shop, draws the hammer...
}

FString ATalkingNpc::GetActionText() const
{
	if (!bDecideReady)
	{
		return TEXT("(nothing: no model that decides is ready)");
	}
	const TCHAR* const Name = Action == ENpcAction::Trade ? TEXT("trade")
		: Action == ENpcAction::Attack ? TEXT("attack")
		: Action == ENpcAction::Flee ? TEXT("flee")
		: TEXT("talk");
	return FString::Printf(TEXT("%s (%d%% sure)"), Name, FMath::RoundToInt(Confidence * 100.0f));
}
