#pragma once
#include <vector>
#include <string>
#include <cstring>

//Enum <-> string conversion.
//
//Provide the strings for an enum by specializing TEnumStrings, most easily with the macro
//(at global namespace scope, after the enum is declared):
//
//	ENUM_STRINGS(EInteractionMode,
//		{ EInteraction_Select,      "select" },
//		{ EInteraction_TerrainUp,   "terrain_up" },
//		{ EInteraction_TerrainDown, "terrain_down" },
//		{ EInteraction_ObjectBuild, "build" }
//	)
//
//then:
//	const char* s = EnumToString(EInteraction_Select);             // "select"
//	EInteractionMode e;
//	bool ok = EnumFromString("terrain_up", e);                      // true, e == EInteraction_TerrainUp
//
//The same value can be listed more than once (aliases): EnumFromString accepts all of them,
//EnumToString returns the first one. Matching is exact (case sensitive).

template <class E>
struct SEnumString
{
	E m_eValue;
	const char* m_sName;
};

//Specialize this for each enum (or use ENUM_STRINGS). Using an enum without one is a compile error.
template <class E>
struct TEnumStrings
{
	static_assert(sizeof(E) == 0, "No strings defined for this enum: add ENUM_STRINGS(...) for it");
	static const std::vector<SEnumString<E>>& Values();
};

#define ENUM_STRINGS( enumname, ... ) \
	template <> \
	struct TEnumStrings<enumname> \
	{ \
		static const std::vector<SEnumString<enumname>>& Values() \
		{ \
			static const std::vector<SEnumString<enumname>> aValues = { __VA_ARGS__ }; \
			return aValues; \
		} \
	};

//returns nullptr if the value has no string
template <class E>
const char* EnumToString(E eValue)
{
	for (const SEnumString<E>& Entry : TEnumStrings<E>::Values())
	{
		if (Entry.m_eValue == eValue)
			return Entry.m_sName;
	}
	return nullptr;
}

//returns false and leaves eOut unchanged if the string is not known
template <class E>
bool EnumFromString(const char* sName, E& eOut)
{
	for (const SEnumString<E>& Entry : TEnumStrings<E>::Values())
	{
		if (std::strcmp(Entry.m_sName, sName) == 0)
		{
			eOut = Entry.m_eValue;
			return true;
		}
	}
	return false;
}

template <class E>
bool EnumFromString(const std::string& sName, E& eOut)
{
	return EnumFromString(sName.c_str(), eOut);
}
