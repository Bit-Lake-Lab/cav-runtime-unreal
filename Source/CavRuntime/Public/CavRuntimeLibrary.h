// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CavRuntimeTypes.h"
#include "CavRuntimeLibrary.generated.h"

class USoundWaveProcedural;

/** Helpers for the types of CAV Runtime. */
UCLASS()
class CAVRUNTIME_API UCavRuntimeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	static bool IsError(const FCavError& Error) { return Error.IsError(); }

	/** The answer to a question. False when there is none. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	static bool FindAnswer(const FCavDecideResponse& Response, const FString& QuestionId, FCavAnswer& Answer);

	/** How near two texts are by what they mean: 1 is the same, 0 has nothing to do. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	static float Similarity(const FCavEmbedding& A, const FCavEmbedding& B);

	/** A sound to play once, for instance with Play Sound 2D or in an audio component. */
	UFUNCTION(BlueprintCallable, Category = "CAV Runtime")
	static USoundWaveProcedural* MakeSoundWave(const FCavSpeech& Speech);

	/** A WAV file of samples from -1 to 1, channels interleaved, as audio capture gives them. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	static TArray<uint8> MakeWav(const TArray<float>& Samples, int32 SampleRate, int32 NumChannels);

	/** The bytes of a file (a PNG, a JPEG) as a data URL. MimeType is, for instance, image/png. */
	UFUNCTION(BlueprintPure, Category = "CAV Runtime")
	static FString MakeDataUrl(const TArray<uint8>& Bytes, const FString& MimeType);
};
