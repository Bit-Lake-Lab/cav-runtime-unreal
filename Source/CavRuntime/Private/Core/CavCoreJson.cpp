// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#include "CavCoreJson.h"

#include <cmath>
#include <cstdio>

namespace cavcore
{

namespace json_detail
{

const Json& NullValue()
{
	// Never destroyed: worker threads may still read it while the process exits.
	static const Json* const Value = new Json();
	return *Value;
}

const std::string& EmptyText()
{
	static const std::string* const Value = new std::string();
	return *Value;
}

void WriteText(const std::string& In, std::string& Out)
{
	Out += '"';
	for (const char C : In)
	{
		const unsigned char U = static_cast<unsigned char>(C);
		switch (C)
		{
		case '"': Out += "\\\""; break;
		case '\\': Out += "\\\\"; break;
		case '\n': Out += "\\n"; break;
		case '\r': Out += "\\r"; break;
		case '\t': Out += "\\t"; break;
		default:
			if (U < 0x20)
			{
				char Escaped[8];
				std::snprintf(Escaped, sizeof(Escaped), "\\u%04x", static_cast<unsigned>(U));
				Out += Escaped;
			}
			else
			{
				Out += C;
			}
		}
	}
	Out += '"';
}

void AppendUtf8(std::uint32_t Code, std::string& Out)
{
	if (Code < 0x80)
	{
		Out += static_cast<char>(Code);
	}
	else if (Code < 0x800)
	{
		Out += static_cast<char>(0xC0 | (Code >> 6));
		Out += static_cast<char>(0x80 | (Code & 0x3F));
	}
	else if (Code < 0x10000)
	{
		Out += static_cast<char>(0xE0 | (Code >> 12));
		Out += static_cast<char>(0x80 | ((Code >> 6) & 0x3F));
		Out += static_cast<char>(0x80 | (Code & 0x3F));
	}
	else
	{
		Out += static_cast<char>(0xF0 | (Code >> 18));
		Out += static_cast<char>(0x80 | ((Code >> 12) & 0x3F));
		Out += static_cast<char>(0x80 | ((Code >> 6) & 0x3F));
		Out += static_cast<char>(0x80 | (Code & 0x3F));
	}
}

class Reader
{
public:
	explicit Reader(const std::string& InSource) : Source(InSource) {}

	bool ReadAll(Json& Out)
	{
		if (!ReadValue(Out, 0))
		{
			return false;
		}
		SkipSpace();
		return Pos == Source.size() || Fail("text after the value");
	}

	std::string Error;

private:
	static constexpr int MaxDepth = 256;

	bool Fail(const char* Why)
	{
		if (Error.empty())
		{
			Error = std::string(Why) + " at byte " + std::to_string(Pos);
		}
		return false;
	}

	char Peek() const { return Pos < Source.size() ? Source[Pos] : '\0'; }

	void SkipSpace()
	{
		while (Pos < Source.size() && (Source[Pos] == ' ' || Source[Pos] == '\t' || Source[Pos] == '\n' || Source[Pos] == '\r'))
		{
			++Pos;
		}
	}

	bool Take(const char* Word)
	{
		const std::string W(Word);
		if (Source.compare(Pos, W.size(), W) != 0)
		{
			return Fail("not a value");
		}
		Pos += W.size();
		return true;
	}

	bool ReadValue(Json& Out, int Depth)
	{
		if (Depth > MaxDepth)
		{
			return Fail("nested too deep");
		}
		SkipSpace();
		switch (Peek())
		{
		case '{': return ReadObject(Out, Depth);
		case '[': return ReadArray(Out, Depth);
		case '"':
		{
			std::string Text;
			if (!ReadText(Text))
			{
				return false;
			}
			Out = Json(std::move(Text));
			return true;
		}
		case 't': Out = Json(true); return Take("true");
		case 'f': Out = Json(false); return Take("false");
		case 'n': Out = Json(); return Take("null");
		default: return ReadNumber(Out);
		}
	}

	bool ReadObject(Json& Out, int Depth)
	{
		Out = Json::MakeObject();
		++Pos;
		SkipSpace();
		if (Peek() == '}')
		{
			++Pos;
			return true;
		}
		for (;;)
		{
			SkipSpace();
			std::string Key;
			if (Peek() != '"' || !ReadText(Key))
			{
				return Fail("expected a member's name");
			}
			SkipSpace();
			if (Peek() != ':')
			{
				return Fail("expected ':'");
			}
			++Pos;
			Json Value;
			if (!ReadValue(Value, Depth + 1))
			{
				return false;
			}
			Out.Set(Key, std::move(Value));
			SkipSpace();
			const char Next = Peek();
			if (Next != ',' && Next != '}')
			{
				return Fail("expected ',' or '}'");
			}
			++Pos;
			if (Next == '}')
			{
				return true;
			}
		}
	}

	bool ReadArray(Json& Out, int Depth)
	{
		Out = Json::MakeArray();
		++Pos;
		SkipSpace();
		if (Peek() == ']')
		{
			++Pos;
			return true;
		}
		for (;;)
		{
			Json Value;
			if (!ReadValue(Value, Depth + 1))
			{
				return false;
			}
			Out.Add(std::move(Value));
			SkipSpace();
			const char Next = Peek();
			if (Next != ',' && Next != ']')
			{
				return Fail("expected ',' or ']'");
			}
			++Pos;
			if (Next == ']')
			{
				return true;
			}
		}
	}

	bool ReadHex(std::uint32_t& Out)
	{
		Out = 0;
		for (int I = 0; I < 4; ++I, ++Pos)
		{
			const char C = Peek();
			std::uint32_t Digit = 0;
			if (C >= '0' && C <= '9')
			{
				Digit = static_cast<std::uint32_t>(C - '0');
			}
			else if (C >= 'a' && C <= 'f')
			{
				Digit = static_cast<std::uint32_t>(C - 'a' + 10);
			}
			else if (C >= 'A' && C <= 'F')
			{
				Digit = static_cast<std::uint32_t>(C - 'A' + 10);
			}
			else
			{
				return Fail("bad \\u escape");
			}
			Out = Out * 16 + Digit;
		}
		return true;
	}

	bool ReadText(std::string& Out)
	{
		++Pos;
		while (Pos < Source.size())
		{
			const char C = Source[Pos];
			if (C == '"')
			{
				++Pos;
				return true;
			}
			if (static_cast<unsigned char>(C) < 0x20)
			{
				return Fail("a control character in a string");
			}
			if (C != '\\')
			{
				Out += C;
				++Pos;
				continue;
			}
			++Pos;
			const char Escape = Peek();
			++Pos;
			switch (Escape)
			{
			case '"': Out += '"'; break;
			case '\\': Out += '\\'; break;
			case '/': Out += '/'; break;
			case 'b': Out += '\b'; break;
			case 'f': Out += '\f'; break;
			case 'n': Out += '\n'; break;
			case 'r': Out += '\r'; break;
			case 't': Out += '\t'; break;
			case 'u':
			{
				std::uint32_t Code = 0;
				if (!ReadHex(Code))
				{
					return false;
				}
				if (Code >= 0xD800 && Code < 0xDC00 && Peek() == '\\' && Pos + 1 < Source.size() && Source[Pos + 1] == 'u')
				{
					const std::size_t Back = Pos;
					Pos += 2;
					std::uint32_t Low = 0;
					if (!ReadHex(Low))
					{
						return false;
					}
					if (Low >= 0xDC00 && Low < 0xE000)
					{
						Code = 0x10000 + ((Code - 0xD800) << 10) + (Low - 0xDC00);
					}
					else
					{
						Pos = Back;
					}
				}
				if (Code >= 0xD800 && Code < 0xE000)
				{
					Code = 0xFFFD;
				}
				AppendUtf8(Code, Out);
				break;
			}
			default: return Fail("bad escape");
			}
		}
		return Fail("a string without its end");
	}

	// By hand, not strtod, which reads the decimal separator of the process's locale.
	bool ReadNumber(Json& Out)
	{
		bool bNegative = false;
		if (Peek() == '-')
		{
			bNegative = true;
			++Pos;
		}
		if (Peek() < '0' || Peek() > '9')
		{
			return Fail("not a value");
		}
		std::uint64_t Mantissa = 0;
		int Exponent = 0;
		bool bInteger = true;
		const auto Digits = [&](bool bFraction)
		{
			int Count = 0;
			for (; Peek() >= '0' && Peek() <= '9'; ++Pos, ++Count)
			{
				const std::uint64_t Digit = static_cast<std::uint64_t>(Peek() - '0');
				if (Mantissa <= (UINT64_MAX - Digit) / 10)
				{
					Mantissa = Mantissa * 10 + Digit;
					Exponent -= bFraction ? 1 : 0;
				}
				else
				{
					Exponent += bFraction ? 0 : 1;
				}
			}
			return Count;
		};
		Digits(false);
		if (Peek() == '.')
		{
			bInteger = false;
			++Pos;
			if (Digits(true) == 0)
			{
				return Fail("a number without its decimals");
			}
		}
		if (Peek() == 'e' || Peek() == 'E')
		{
			bInteger = false;
			++Pos;
			bool bMinus = false;
			if (Peek() == '+' || Peek() == '-')
			{
				bMinus = Peek() == '-';
				++Pos;
			}
			if (Peek() < '0' || Peek() > '9')
			{
				return Fail("a number without its exponent");
			}
			int Written = 0;
			for (; Peek() >= '0' && Peek() <= '9'; ++Pos)
			{
				Written = Written < 100000 ? Written * 10 + (Peek() - '0') : Written;
			}
			Exponent += bMinus ? -Written : Written;
		}
		if (bInteger && Exponent == 0 && Mantissa <= static_cast<std::uint64_t>(INT64_MAX))
		{
			const std::int64_t Value = static_cast<std::int64_t>(Mantissa);
			Out = Json(bNegative ? -Value : Value);
			return true;
		}
		// Dividing by a power of ten that a double holds exactly rounds once, so what the
		// runtime writes (a probability, a float) reads back as it was.
		double Value = static_cast<double>(Mantissa);
		if (Mantissa != 0 && Exponent != 0)
		{
			if (Exponent < 0 && Exponent >= -22)
			{
				Value /= std::pow(10.0, -Exponent);
			}
			else if (Exponent < -300)
			{
				Value = Value / 1e300 * std::pow(10.0, Exponent + 300);
			}
			else
			{
				Value *= std::pow(10.0, Exponent);
			}
		}
		Out = Json(bNegative ? -Value : Value);
		return true;
	}

	const std::string& Source;
	std::size_t Pos = 0;
};

} // namespace json_detail

bool Json::Parse(const std::string& Source, Json& Out, std::string& Error)
{
	json_detail::Reader R(Source);
	if (R.ReadAll(Out))
	{
		return true;
	}
	Error = R.Error;
	Out = Json();
	return false;
}

std::string Json::Write() const
{
	std::string Out;
	WriteTo(Out);
	return Out;
}

void Json::WriteTo(std::string& Out) const
{
	switch (Type)
	{
	case Kind::Null: Out += "null"; break;
	case Kind::Bool: Out += Boolean ? "true" : "false"; break;
	case Kind::Int: Out += std::to_string(Integer); break;
	case Kind::Double:
	{
		if (!std::isfinite(Number))
		{
			Out += "null";
			break;
		}
		char Buffer[40];
		std::snprintf(Buffer, sizeof(Buffer), "%.17g", Number);
		for (char* C = Buffer; *C != '\0'; ++C)
		{
			// The decimal separator of the process's locale.
			const bool bPlain = (*C >= '0' && *C <= '9') || *C == '-' || *C == '+' || *C == 'e';
			Out += bPlain ? *C : '.';
		}
		break;
	}
	case Kind::String: json_detail::WriteText(Text, Out); break;
	case Kind::Array:
	{
		Out += '[';
		for (std::size_t I = 0; I < Items.size(); ++I)
		{
			if (I > 0)
			{
				Out += ',';
			}
			Items[I].WriteTo(Out);
		}
		Out += ']';
		break;
	}
	case Kind::Object:
	{
		Out += '{';
		for (std::size_t I = 0; I < Members.size(); ++I)
		{
			if (I > 0)
			{
				Out += ',';
			}
			json_detail::WriteText(Members[I].first, Out);
			Out += ':';
			Members[I].second.WriteTo(Out);
		}
		Out += '}';
		break;
	}
	}
}

std::int64_t Json::AsInt(std::int64_t Default) const
{
	if (Type == Kind::Int)
	{
		return Integer;
	}
	if (Type == Kind::Double && Number > -9.2e18 && Number < 9.2e18)
	{
		return static_cast<std::int64_t>(Number);
	}
	return Default;
}

double Json::AsDouble(double Default) const
{
	return Type == Kind::Double ? Number : Type == Kind::Int ? static_cast<double>(Integer) : Default;
}

const std::string& Json::AsString() const
{
	return Type == Kind::String ? Text : json_detail::EmptyText();
}

const Json& Json::operator[](const char* Key) const
{
	for (const Member& M : Members)
	{
		if (M.first == Key)
		{
			return M.second;
		}
	}
	return json_detail::NullValue();
}

const Json& Json::At(std::size_t Index) const
{
	return Index < Items.size() ? Items[Index] : json_detail::NullValue();
}

Json& Json::Set(const std::string& Key, Json Value)
{
	if (Type == Kind::Null)
	{
		Type = Kind::Object;
	}
	for (Member& M : Members)
	{
		if (M.first == Key)
		{
			M.second = std::move(Value);
			return *this;
		}
	}
	Members.emplace_back(Key, std::move(Value));
	return *this;
}

Json& Json::Add(Json Value)
{
	if (Type == Kind::Null)
	{
		Type = Kind::Array;
	}
	Items.push_back(std::move(Value));
	return *this;
}

} // namespace cavcore
