// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "CavRuntimeTypes.h"
#include "Core/CavCoreTypes.h"

/** Between the core's types and the engine's. */
namespace CavConvert
{

FString ToFString(const std::string& Text);
std::string FromFString(const FString& Text);

FCavError ToUnreal(const cavcore::Error& In);
FCavProgress ToUnreal(const cavcore::Progress& In);
FCavReadyModel ToUnreal(const cavcore::ReadyModel& In);
FCavChatResponse ToUnreal(const cavcore::ChatResponse& In);
FCavDecideResponse ToUnreal(const cavcore::DecideResponse& In);
FCavTranscript ToUnreal(const cavcore::Transcript& In);
FCavSpeech ToUnreal(const cavcore::Pcm& In, const std::vector<std::string>& Voices);
TArray<FCavEmbedding> ToUnreal(const std::vector<std::vector<float>>& In);
TArray<FCavModelInfo> ToUnreal(const std::vector<cavcore::InstalledModel>& In);
TArray<FCavModelInfo> ToUnreal(const std::vector<cavcore::CatalogModel>& In);

cavcore::EnsureOptions FromUnreal(const FCavEnsureOptions& In);
cavcore::ChatRequest FromUnreal(const FCavChatRequest& In);
cavcore::DecideRequest FromUnreal(const FCavDecideRequest& In);

} // namespace CavConvert
