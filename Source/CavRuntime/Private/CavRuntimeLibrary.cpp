// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavRuntimeLibrary.h"

#include "CavRuntimeConvert.h"
#include "Misc/Base64.h"
#include "Sound/SoundWaveProcedural.h"

bool UCavRuntimeLibrary::FindAnswer(const FCavDecideResponse& Response, const FString& QuestionId, FCavAnswer& Answer)
{
	const FCavAnswer* const Found = Response.Find(QuestionId);
	Answer = Found ? *Found : FCavAnswer();
	return Found != nullptr;
}

float UCavRuntimeLibrary::Similarity(const FCavEmbedding& A, const FCavEmbedding& B)
{
	if (A.Values.Num() != B.Values.Num())
	{
		return 0.0f;
	}
	double Dot = 0.0;
	double LengthA = 0.0;
	double LengthB = 0.0;
	for (int32 Index = 0; Index < A.Values.Num(); ++Index)
	{
		const double ValueA = A.Values[Index];
		const double ValueB = B.Values[Index];
		Dot += ValueA * ValueB;
		LengthA += ValueA * ValueA;
		LengthB += ValueB * ValueB;
	}
	return LengthA > 0.0 && LengthB > 0.0 ? static_cast<float>(Dot / FMath::Sqrt(LengthA * LengthB)) : 0.0f;
}

USoundWaveProcedural* UCavRuntimeLibrary::MakeSoundWave(const FCavSpeech& Speech)
{
	if (Speech.Pcm.Num() == 0 || Speech.SampleRate <= 0 || Speech.NumChannels <= 0)
	{
		return nullptr;
	}
	USoundWaveProcedural* const Wave = NewObject<USoundWaveProcedural>();
	Wave->SetSampleRate(static_cast<uint32>(Speech.SampleRate));
	Wave->NumChannels = Speech.NumChannels;
	Wave->Duration = static_cast<float>(Speech.Pcm.Num()) / static_cast<float>(sizeof(int16) * Speech.NumChannels * Speech.SampleRate);
	Wave->bLooping = false;
	Wave->QueueAudio(Speech.Pcm.GetData(), Speech.Pcm.Num());
	return Wave;
}

TArray<uint8> UCavRuntimeLibrary::MakeWav(const TArray<float>& Samples, int32 SampleRate, int32 NumChannels)
{
	cavcore::Pcm Sound;
	Sound.SampleRate = SampleRate;
	Sound.Channels = NumChannels;
	Sound.Samples.reserve(static_cast<std::size_t>(Samples.Num()));
	for (const float Sample : Samples)
	{
		Sound.Samples.push_back(static_cast<std::int16_t>(FMath::Clamp(Sample, -1.0f, 1.0f) * 32767.0f));
	}
	const std::vector<std::uint8_t> Wav = cavcore::WriteWav(Sound);
	TArray<uint8> Out;
	Out.Append(Wav.data(), static_cast<int32>(Wav.size()));
	return Out;
}

FString UCavRuntimeLibrary::MakeDataUrl(const TArray<uint8>& Bytes, const FString& MimeType)
{
	return TEXT("data:") + MimeType + TEXT(";base64,") + FBase64::Encode(Bytes);
}
