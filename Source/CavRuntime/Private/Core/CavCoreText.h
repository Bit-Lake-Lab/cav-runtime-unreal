// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cavcore
{

/** Joins the pieces of a UTF-8 stream so that each one handed on ends at a whole character. */
class Utf8Pieces
{
public:
	/** Adds a piece; returns what is whole so far, and keeps a character cut in two. */
	std::string Push(const std::string& Piece);
	/** What was left, at the end of the stream. */
	std::string Finish();

private:
	std::string Held;
};

std::string EncodeBase64(const void* Data, std::size_t Size);
/** False when Text is not base64. A data URL's prefix is skipped. */
bool DecodeBase64(const std::string& Text, std::vector<std::uint8_t>& Out);

/** Sound as the engine plays it: 16-bit samples, channels interleaved. */
struct Pcm
{
	std::vector<std::int16_t> Samples;
	int SampleRate = 0;
	int Channels = 0;
};

std::vector<std::uint8_t> WriteWav(const Pcm& Sound);
/** Reads 16-, 24- and 32-bit integer and 32-bit float WAV files. */
bool ReadWav(const std::uint8_t* Data, std::size_t Size, Pcm& Out, std::string& Error);

} // namespace cavcore
