#pragma once
#include <string>
#include <cassert>
#include <type_traits>
#include "json11.hpp"
#include "EnumStrings.h"
#include "IOType.h"

//The json handlers: how each supported C++ member type is converted to / from json.
//The schema that uses them is in IOSchema.h, its json Read/Write in JsonIO.cpp.

//Value kind: a single json value <-> a single member
namespace IOValue
{
	inline bool FromJson(const json11::Json& j, bool& v)        { if (!j.is_bool())   return false; v = j.bool_value(); return true; }
	inline bool FromJson(const json11::Json& j, int& v)         { if (!j.is_number()) return false; v = j.int_value(); return true; }
	inline bool FromJson(const json11::Json& j, float& v)       { if (!j.is_number()) return false; v = (float)j.number_value(); return true; }
	inline bool FromJson(const json11::Json& j, double& v)      { if (!j.is_number()) return false; v = j.number_value(); return true; }
	inline bool FromJson(const json11::Json& j, std::string& v) { if (!j.is_string()) return false; v = j.string_value(); return true; }

	inline json11::Json ToJson(bool v)               { return json11::Json(v); }
	inline json11::Json ToJson(int v)                { return json11::Json(v); }
	inline json11::Json ToJson(float v)              { return json11::Json((double)v); }
	inline json11::Json ToJson(double v)             { return json11::Json(v); }
	inline json11::Json ToJson(const std::string& v) { return json11::Json(v); }

	//enums are stored as their string (see EnumStrings.h), the enum needs an ENUM_STRINGS definition
	//an unknown string is an error, and leaves the member unchanged
	template <class E, class = std::enable_if_t<std::is_enum<E>::value>>
	bool FromJson(const json11::Json& j, E& v)
	{
		if (!j.is_string()) return false;
		return EnumFromString(j.string_value(), v);
	}

	//a value without a string asserts, and is written as null (which reads back as "missing")
	template <class E, class = std::enable_if_t<std::is_enum<E>::value>>
	json11::Json ToJson(E v)
	{
		const char* sName = EnumToString(v);
		assert(sName && "IOValue::ToJson: enum value has no string in its ENUM_STRINGS");
		return sName ? json11::Json(sName) : json11::Json();
	}
}

template <class T>
struct TIOValueType : public SIOType
{
	virtual EIOKind GetKind() const override { return EIOKind::Value; }

	//a missing key keeps the member's current (default) value, only a wrong json type is an error
	virtual bool Read(void* pObject, const json11::Json& jJson, const CIODataDef& Def) const override
	{
		const json11::Json& jValue = jJson[Def.m_sName];
		if (jValue.is_null())
			return true;
		return IOValue::FromJson(jValue, Def.GetMember<T>(pObject));
	}

	virtual void Write(const void* pObject, json11::Json::object& jJson, const CIODataDef& Def) const override
	{
		jJson[Def.m_sName] = IOValue::ToJson(Def.GetMember<T>(pObject));
	}

	virtual bool Equals(const void* pObjectA, const void* pObjectB, const CIODataDef& Def) const override
	{
		return Def.GetMember<T>(pObjectA) == Def.GetMember<T>(pObjectB);
	}
};

//Maps a C++ member type to its handler class. Only supported types have a specialization,
//so registering a member of an unsupported type is a compile error.
template <class M, class = void>
struct TIOTypeFor;

template <> struct TIOTypeFor<bool>        { using Type = TIOValueType<bool>; };
template <> struct TIOTypeFor<int>         { using Type = TIOValueType<int>; };
template <> struct TIOTypeFor<float>       { using Type = TIOValueType<float>; };
template <> struct TIOTypeFor<double>      { using Type = TIOValueType<double>; };
template <> struct TIOTypeFor<std::string> { using Type = TIOValueType<std::string>; };

//any enum (plain or enum class); one without ENUM_STRINGS fails to compile with EnumStrings' message
template <class E>
struct TIOTypeFor<E, std::enable_if_t<std::is_enum<E>::value>> { using Type = TIOValueType<E>; };

template <class M>
const SIOType* IOTypeOf()
{
	static const typename TIOTypeFor<M>::Type Instance{};
	return &Instance;
}
