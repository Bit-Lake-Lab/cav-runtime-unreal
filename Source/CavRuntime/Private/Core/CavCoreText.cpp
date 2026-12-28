// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreText.h"

#include <cstring>
#include <utility>

namespace cavcore
{

std::string Utf8Pieces::Push(const std::string& Piece)
{
	Held += Piece;
	// A character is at most four bytes, so only the last three can start one that is cut.
	std::size_t Whole = Held.size();
	for (std::size_t Back = 1; Back <= 3 && Back <= Held.size(); ++Back)
	{
		const unsigned char C = static_cast<unsigned char>(Held[Held.size() - Back]);
		if ((C & 0xC0) == 0x80)
		{
			continue;
		}
		const std::size_t Needs = C >= 0xF0 ? 4 : C >= 0xE0 ? 3 : C >= 0xC0 ? 2 : 1;
		if (Needs > Back)
		{
			Whole = Held.size() - Back;
		}
		break;
	}
	std::string Out = Held.substr(0, Whole);
	Held.erase(0, Whole);
	return Out;
}

std::string Utf8Pieces::Finish()
{
	return std::exchange(Held, std::string());
}

std::string EncodeBase64(const void* Data, std::size_t Size)
{
	static const char Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	const std::uint8_t* const Bytes = static_cast<const std::uint8_t*>(Data);
	std::string Out;
	Out.reserve((Size + 2) / 3 * 4);
	for (std::size_t I = 0; I < Size; I += 3)
	{
		const std::uint32_t Three = (static_cast<std::uint32_t>(Bytes[I]) << 16)
			| (I + 1 < Size ? static_cast<std::uint32_t>(Bytes[I + 1]) << 8 : 0u)
			| (I + 2 < Size ? static_cast<std::uint32_t>(Bytes[I + 2]) : 0u);
		Out += Alphabet[(Three >> 18) & 63];
		Out += Alphabet[(Three >> 12) & 63];
		Out += I + 1 < Size ? Alphabet[(Three >> 6) & 63] : '=';
		Out += I + 2 < Size ? Alphabet[Three & 63] : '=';
	}
	return Out;
}

bool DecodeBase64(const std::string& Text, std::vector<std::uint8_t>& Out)
{
	Out.clear();
	std::size_t Start = 0;
	if (Text.compare(0, 5, "data:") == 0)
	{
		const std::size_t Comma = Text.find(',');
		if (Comma == std::string::npos)
		{
			return false;
		}
		Start = Comma + 1;
	}
	Out.reserve((Text.size() - Start) / 4 * 3);
	std::uint32_t Bits = 0;
	int Count = 0;
	for (std::size_t I = Start; I < Text.size(); ++I)
	{
		const char C = Text[I];
		std::uint32_t Value = 0;
		if (C >= 'A' && C <= 'Z')
		{
			Value = static_cast<std::uint32_t>(C - 'A');
		}
		else if (C >= 'a' && C <= 'z')
		{
			Value = static_cast<std::uint32_t>(C - 'a' + 26);
		}
		else if (C >= '0' && C <= '9')
		{
			Value = static_cast<std::uint32_t>(C - '0' + 52);
		}
		else if (C == '+')
		{
			Value = 62;
		}
		else if (C == '/')
		{
			Value = 63;
		}
		else if (C == '=')
		{
			break;
		}
		else if (C == '\n' || C == '\r')
		{
			continue;
		}
		else
		{
			Out.clear();
			return false;
		}
		Bits = (Bits << 6) | Value;
		if (++Count % 4 != 1)
		{
			const int Shift = Count % 4 == 2 ? 4 : Count % 4 == 3 ? 2 : 0;
			Out.push_back(static_cast<std::uint8_t>((Bits >> Shift) & 0xFF));
		}
	}
	return Count % 4 != 1;
}

namespace wav_detail
{

void Put(std::vector<std::uint8_t>& Out, std::uint32_t Value, int Bytes)
{
	for (int I = 0; I < Bytes; ++I)
	{
		Out.push_back(static_cast<std::uint8_t>((Value >> (8 * I)) & 0xFF));
	}
}

void PutTag(std::vector<std::uint8_t>& Out, const char* Tag)
{
	Out.insert(Out.end(), Tag, Tag + 4);
}

std::uint32_t Get(const std::uint8_t* Data, int Bytes)
{
	std::uint32_t Value = 0;
	for (int I = 0; I < Bytes; ++I)
	{
		Value |= static_cast<std::uint32_t>(Data[I]) << (8 * I);
	}
	return Value;
}

} // namespace wav_detail

std::vector<std::uint8_t> WriteWav(const Pcm& Sound)
{
	using wav_detail::Put;
	using wav_detail::PutTag;
	const std::uint32_t Channels = static_cast<std::uint32_t>(Sound.Channels);
	const std::uint32_t Rate = static_cast<std::uint32_t>(Sound.SampleRate);
	const std::uint32_t Bytes = static_cast<std::uint32_t>(Sound.Samples.size() * 2);
	std::vector<std::uint8_t> Out;
	Out.reserve(44 + Bytes);
	PutTag(Out, "RIFF");
	Put(Out, 36 + Bytes, 4);
	PutTag(Out, "WAVE");
	PutTag(Out, "fmt ");
	Put(Out, 16, 4);
	Put(Out, 1, 2);
	Put(Out, Channels, 2);
	Put(Out, Rate, 4);
	Put(Out, Rate * Channels * 2, 4);
	Put(Out, Channels * 2, 2);
	Put(Out, 16, 2);
	PutTag(Out, "data");
	Put(Out, Bytes, 4);
	for (const std::int16_t S : Sound.Samples)
	{
		Put(Out, static_cast<std::uint16_t>(S), 2);
	}
	return Out;
}

bool ReadWav(const std::uint8_t* Data, std::size_t Size, Pcm& Out, std::string& Error)
{
	using wav_detail::Get;
	Out = Pcm();
	if (Size < 12 || std::memcmp(Data, "RIFF", 4) != 0 || std::memcmp(Data + 8, "WAVE", 4) != 0)
	{
		Error = "not a WAV file";
		return false;
	}
	std::uint32_t Format = 0;
	std::uint32_t Bits = 0;
	for (std::size_t At = 12; At + 8 <= Size;)
	{
		const std::uint8_t* const Chunk = Data + At;
		const std::size_t Room = Size - At - 8;
		std::size_t Length = Get(Chunk + 4, 4);
		const std::uint8_t* const Body = Chunk + 8;
		if (std::memcmp(Chunk, "fmt ", 4) == 0 && Length >= 16 && Length <= Room)
		{
			Format = Get(Body, 2);
			Out.Channels = static_cast<int>(Get(Body + 2, 2));
			Out.SampleRate = static_cast<int>(Get(Body + 4, 4));
			Bits = Get(Body + 14, 2);
			if (Format == 0xFFFE && Length >= 26)
			{
				Format = Get(Body + 24, 2); // WAVE_FORMAT_EXTENSIBLE: the first of the subformat
			}
		}
		else if (std::memcmp(Chunk, "data", 4) == 0)
		{
			Length = Length < Room ? Length : Room; // a streamed file's length may be 0xFFFFFFFF
			const bool bFloat = Format == 3 && Bits == 32;
			const bool bInteger = Format == 1 && (Bits == 16 || Bits == 24 || Bits == 32);
			if (Out.Channels <= 0 || Out.SampleRate <= 0 || (!bFloat && !bInteger))
			{
				Error = "a WAV file of a kind that is not read here";
				return false;
			}
			const std::size_t Step = Bits / 8;
			Out.Samples.reserve(Length / Step);
			for (std::size_t I = 0; I + Step <= Length; I += Step)
			{
				if (bFloat)
				{
					float Value = 0.0f;
					std::memcpy(&Value, Body + I, 4);
					Value = Value > 1.0f ? 1.0f : Value >= -1.0f ? Value : -1.0f;
					Out.Samples.push_back(static_cast<std::int16_t>(Value * 32767.0f));
				}
				else
				{
					// The two highest bytes: the sixteen bits kept.
					Out.Samples.push_back(static_cast<std::int16_t>(static_cast<std::uint16_t>(Get(Body + I + Step - 2, 2))));
				}
			}
			return true;
		}
		if (Length > Room)
		{
			break;
		}
		At += 8 + Length + (Length & 1);
	}
	Error = "a WAV file without sound";
	return false;
}

} // namespace cavcore
