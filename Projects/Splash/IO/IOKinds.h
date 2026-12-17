#pragma once
#include <map>
#include <vector>
#include <string>
#include <cassert>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <type_traits>
#include <utility>
#include "JsonIO.h"
#include "IOSchema.h"

//The Object, Array and Map kinds (the Value kind is in JsonIO.h).
//Containers are compared as a whole: one equal to its reference is skipped, any other is written completely,
//and reading replaces the whole container. Elements are written against their type's default (GetDefaultValue),
//so object elements are still sparse.

//--- Object kind: a member that is itself a class with a DefineSchema, held by value

//true if T has a member function DefineSchema(CIOSchema&)
template <class... >
using TIOVoid = void;

template <class T, class = void>
struct THasIOSchema : std::false_type {};
template <class T>
struct THasIOSchema<T, TIOVoid<decltype(std::declval<T&>().DefineSchema(std::declval<CIOSchema&>()))>> : std::true_type {};

//The schema comes from the class's DefineSchema, the class doesn't need REGISTER_IOSCHEMA
//(that is only needed to find a schema by name, or for data tables).
template <class T>
struct TIOObjectType : public SIOType
{
	static const CIOSchema& GetSchema()
	{
		static const CIOSchema Schema = CIOSchema::Create<T>();
		return Schema;
	}

	virtual EIOKind GetKind() const override { return EIOKind::Object; }

	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		if (!jValue.is_object())
		{
			GetSchema().Copy(pValue, pReference);
			return false;
		}
		return GetSchema().Read(pValue, jValue, pReference);
	}

	virtual json11::Json WriteValue(const void* pValue, const void* pReference, bool bSkipDefaults) const override
	{
		json11::Json jValue;
		GetSchema().Write(pValue, jValue, bSkipDefaults, pReference);
		return jValue;
	}

	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		return GetSchema().Equals(pValueA, pValueB);
	}

	virtual void CopyValue(void* pTo, const void* pFrom) const override
	{
		GetSchema().Copy(pTo, pFrom);
	}

	virtual const void* GetDefaultValue() const override
	{
		return GetSchema().GetDefault();
	}
};

template <class T>
struct TIOTypeFor<T, std::enable_if_t<THasIOSchema<T>::value>> { using Type = TIOObjectType<T>; };

//--- Array kind: std::vector of any supported type, a json array

template <class E>
struct TIOArrayType : public SIOType
{
	static_assert(!std::is_same<E, bool>::value, "std::vector<bool> is not supported (its elements are not addressable)");
	using Vector = std::vector<E>;

	static const SIOType* GetElementType() { return IOTypeOf<E>(); }

	virtual EIOKind GetKind() const override { return EIOKind::Array; }

	//null elements are default values; a wrong json type gives the reference array
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		if (!jValue.is_array())
		{
			CopyValue(pValue, pReference);
			return false;
		}

		const SIOType* pElementType = GetElementType();
		const json11::Json::array& aItems = jValue.array_items();
		Vector aResult(aItems.size());
		bool bSuccess = true;
		for (size_t i = 0; i < aItems.size(); ++i)
		{
			if (aItems[i].is_null())
				pElementType->CopyValue(&aResult[i], pElementType->GetDefaultValue());
			else if (!pElementType->ReadValue(&aResult[i], aItems[i], pElementType->GetDefaultValue()))
				bSuccess = false;
		}
		*static_cast<Vector*>(pValue) = std::move(aResult);
		return bSuccess;
	}

	virtual json11::Json WriteValue(const void* pValue, const void* /*pReference*/, bool bSkipDefaults) const override
	{
		const SIOType* pElementType = GetElementType();
		const Vector& aValue = *static_cast<const Vector*>(pValue);
		json11::Json::array aItems;
		aItems.reserve(aValue.size());
		for (const E& Element : aValue)
			aItems.push_back(pElementType->WriteValue(&Element, pElementType->GetDefaultValue(), bSkipDefaults));
		return json11::Json(std::move(aItems));
	}

	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		const Vector& aA = *static_cast<const Vector*>(pValueA);
		const Vector& aB = *static_cast<const Vector*>(pValueB);
		if (aA.size() != aB.size())
			return false;
		const SIOType* pElementType = GetElementType();
		for (size_t i = 0; i < aA.size(); ++i)
		{
			if (!pElementType->EqualsValue(&aA[i], &aB[i]))
				return false;
		}
		return true;
	}

	virtual void CopyValue(void* pTo, const void* pFrom) const override
	{
		if (pTo == pFrom)
			return;
		Vector& aTo = *static_cast<Vector*>(pTo);
		const Vector& aFrom = *static_cast<const Vector*>(pFrom);
		aTo.resize(aFrom.size());
		const SIOType* pElementType = GetElementType();
		for (size_t i = 0; i < aFrom.size(); ++i)
			pElementType->CopyValue(&aTo[i], &aFrom[i]);
	}

	virtual const void* GetDefaultValue() const override
	{
		static const Vector Default;
		return &Default;
	}
};

template <class E>
struct TIOTypeFor<std::vector<E>> { using Type = TIOArrayType<E>; };

//--- Map kind: std::map with string, int or enum keys, a json object (json keys are always strings)

//Converts a map key to / from its json key. Only these key types have a specialization,
//so a map with any other key type is a compile error.
template <class K, class = void>
struct TIOMapKey;

template <>
struct TIOMapKey<std::string>
{
	static bool FromString(const std::string& sKey, std::string& Key) { Key = sKey; return true; }
	static bool ToString(const std::string& Key, std::string& sKey) { sKey = Key; return true; }
};

//ints are written as decimal strings: "12"
template <>
struct TIOMapKey<int>
{
	static bool FromString(const std::string& sKey, int& Key)
	{
		if (sKey.empty())
			return false;
		char* pEnd = nullptr;
		errno = 0;
		const long nValue = std::strtol(sKey.c_str(), &pEnd, 10);
		if (*pEnd != '\0' || errno == ERANGE || nValue < INT_MIN || nValue > INT_MAX)
			return false;
		Key = (int)nValue;
		return true;
	}
	static bool ToString(const int& Key, std::string& sKey) { sKey = std::to_string(Key); return true; }
};

//enums are written as their string (EnumStrings.h)
template <class E>
struct TIOMapKey<E, std::enable_if_t<std::is_enum<E>::value>>
{
	static bool FromString(const std::string& sKey, E& Key) { return EnumFromString(sKey, Key); }
	static bool ToString(const E& Key, std::string& sKey)
	{
		const char* sName = EnumToString(Key);
		assert(sName && "TIOMapKey: enum key has no string in its ENUM_STRINGS");
		if (!sName)
			return false;
		sKey = sName;
		return true;
	}
};

template <class K, class V>
struct TIOMapType : public SIOType
{
	using Map = std::map<K, V>;

	static const SIOType* GetElementType() { return IOTypeOf<V>(); }

	virtual EIOKind GetKind() const override { return EIOKind::Map; }

	//null values are default values; keys that don't convert are skipped (returns false);
	//a wrong json type gives the reference map
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		if (!jValue.is_object())
		{
			CopyValue(pValue, pReference);
			return false;
		}

		const SIOType* pElementType = GetElementType();
		Map mResult;
		bool bSuccess = true;
		for (const auto& Item : jValue.object_items())
		{
			K Key;
			if (!TIOMapKey<K>::FromString(Item.first, Key))
			{
				bSuccess = false;
				continue;
			}
			V& Element = mResult[Key];
			if (Item.second.is_null())
				pElementType->CopyValue(&Element, pElementType->GetDefaultValue());
			else if (!pElementType->ReadValue(&Element, Item.second, pElementType->GetDefaultValue()))
				bSuccess = false;
		}
		*static_cast<Map*>(pValue) = std::move(mResult);
		return bSuccess;
	}

	//keys that don't convert (an enum value without a string) are left out, and assert
	virtual json11::Json WriteValue(const void* pValue, const void* /*pReference*/, bool bSkipDefaults) const override
	{
		const SIOType* pElementType = GetElementType();
		json11::Json::object mItems;
		for (const auto& Item : *static_cast<const Map*>(pValue))
		{
			std::string sKey;
			if (TIOMapKey<K>::ToString(Item.first, sKey))
				mItems[sKey] = pElementType->WriteValue(&Item.second, pElementType->GetDefaultValue(), bSkipDefaults);
		}
		return json11::Json(std::move(mItems));
	}

	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		const Map& mA = *static_cast<const Map*>(pValueA);
		const Map& mB = *static_cast<const Map*>(pValueB);
		if (mA.size() != mB.size())
			return false;
		const SIOType* pElementType = GetElementType();
		for (auto itA = mA.begin(), itB = mB.begin(); itA != mA.end(); ++itA, ++itB)
		{
			if (itA->first != itB->first || !pElementType->EqualsValue(&itA->second, &itB->second))
				return false;
		}
		return true;
	}

	virtual void CopyValue(void* pTo, const void* pFrom) const override
	{
		if (pTo == pFrom)
			return;
		Map& mTo = *static_cast<Map*>(pTo);
		mTo.clear();
		const SIOType* pElementType = GetElementType();
		for (const auto& Item : *static_cast<const Map*>(pFrom))
			pElementType->CopyValue(&mTo[Item.first], &Item.second);
	}

	virtual const void* GetDefaultValue() const override
	{
		static const Map Default;
		return &Default;
	}
};

template <class K, class V>
struct TIOTypeFor<std::map<K, V>> { using Type = TIOMapType<K, V>; };
