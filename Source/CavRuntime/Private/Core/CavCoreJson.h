// Copyright (c) 2026 Bit Lake Lab LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The part of the plugin that knows nothing of Unreal: C++17, no exceptions, no RTTI. It is
// built and tested outside the engine (tests/core) and compiled into the CavRuntime module.
namespace cavcore
{

/** A JSON value. Objects keep the order their members were added in. */
class Json
{
public:
	enum class Kind
	{
		Null,
		Bool,
		Int,
		Double,
		String,
		Array,
		Object
	};

	using Member = std::pair<std::string, Json>;

	Json() = default;
	Json(bool Value) : Type(Kind::Bool), Boolean(Value) {}
	Json(int Value) : Type(Kind::Int), Integer(Value) {}
	Json(std::int64_t Value) : Type(Kind::Int), Integer(Value) {}
	Json(double Value) : Type(Kind::Double), Number(Value) {}
	Json(const char* Value) : Type(Kind::String), Text(Value) {}
	Json(std::string Value) : Type(Kind::String), Text(std::move(Value)) {}

	static Json MakeArray()
	{
		Json Out;
		Out.Type = Kind::Array;
		return Out;
	}
	static Json MakeObject()
	{
		Json Out;
		Out.Type = Kind::Object;
		return Out;
	}

	/** Parses the whole of Source. False, with a message in Error, when it is not JSON. */
	static bool Parse(const std::string& Source, Json& Out, std::string& Error);

	std::string Write() const;

	Kind GetKind() const { return Type; }
	bool IsNull() const { return Type == Kind::Null; }
	bool IsString() const { return Type == Kind::String; }
	bool IsNumber() const { return Type == Kind::Int || Type == Kind::Double; }
	bool IsArray() const { return Type == Kind::Array; }
	bool IsObject() const { return Type == Kind::Object; }

	bool AsBool(bool Default = false) const { return Type == Kind::Bool ? Boolean : Default; }
	std::int64_t AsInt(std::int64_t Default = 0) const;
	double AsDouble(double Default = 0.0) const;
	const std::string& AsString() const;

	/** An object's member; a null value when it is not there. */
	const Json& operator[](const char* Key) const;
	bool Has(const char* Key) const { return !(*this)[Key].IsNull(); }
	/** An array's element; a null value when it is not there. */
	const Json& At(std::size_t Index) const;
	std::size_t Size() const { return Type == Kind::Object ? Members.size() : Items.size(); }

	const std::vector<Json>& GetItems() const { return Items; }
	const std::vector<Member>& GetMembers() const { return Members; }

	/** Sets a member, replacing one of the same name. Makes a null value an object. */
	Json& Set(const std::string& Key, Json Value);
	/** Adds an element. Makes a null value an array. */
	Json& Add(Json Value);

private:
	void WriteTo(std::string& Out) const;

	Kind Type = Kind::Null;
	bool Boolean = false;
	std::int64_t Integer = 0;
	double Number = 0.0;
	std::string Text;
	std::vector<Json> Items;
	std::vector<Member> Members;
};

} // namespace cavcore
