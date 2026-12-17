#pragma once
#include <string>
#include <cassert>
#include <cstdint>
#include "IO/JsonIO.h"
#include "Data/DataStore.h"

//A link to an object of the data store, by name. Only the name is stored and serialized (as a json string),
//the object is looked up on the first Get() and cached. The cache is checked against the store's generation,
//so after a load, erase or clear the name is looked up again.
//T has to be a registered data type (REGISTER_DATATABLE).
template <class T>
class TDataLink
{
public:
	TDataLink() = default;
	explicit TDataLink(const std::string& sName) : m_sName(sName) {}

	const std::string& GetName() const { return m_sName; }
	void SetName(const std::string& sName)
	{
		m_sName = sName;
		m_pCached = nullptr;
		m_nGeneration = 0;
	}

	//an empty link (no name) is valid, and links to nothing
	bool IsEmpty() const { return m_sName.empty(); }

	//nullptr if the link is empty, or (asserts) if there is no object with this name
	const T* Get() const
	{
		if (m_sName.empty())
			return nullptr;

		const CDataStore& Store = CDataStore::GetInstance();
		if (m_nGeneration != Store.GetGeneration())
		{
			m_pCached = Store.Get<T>(m_sName);
			m_nGeneration = Store.GetGeneration();
			assert(m_pCached && "TDataLink: no object with this name in the data store");
		}
		return m_pCached;
	}

	const T* operator->() const
	{
		const T* pObject = Get();
		assert(pObject && "TDataLink: dereferencing a link to nothing");
		return pObject;
	}

	//links are equal if they have the same name (whether it resolves or not)
	bool operator==(const TDataLink& Other) const { return m_sName == Other.m_sName; }
	bool operator!=(const TDataLink& Other) const { return m_sName != Other.m_sName; }

private:
	std::string m_sName;
	mutable const T* m_pCached = nullptr;
	mutable uint32_t m_nGeneration = 0; //0: not looked up yet (the store's generation starts at 1)
};

//Value kind handler of links: a json string with the name; an empty link is written as an empty string
template <class T>
struct TIODataLinkType : public SIOType
{
	virtual EIOKind GetKind() const override { return EIOKind::Value; }

	//a missing key keeps the member's current (default) link
	virtual bool Read(void* pObject, const json11::Json& jJson, const CIODataDef& Def) const override
	{
		const json11::Json& jValue = jJson[Def.m_sName];
		if (jValue.is_null())
			return true;
		if (!jValue.is_string())
			return false;
		Def.GetMember<TDataLink<T>>(pObject).SetName(jValue.string_value());
		return true;
	}

	virtual void Write(const void* pObject, json11::Json::object& jJson, const CIODataDef& Def) const override
	{
		jJson[Def.m_sName] = json11::Json(Def.GetMember<TDataLink<T>>(pObject).GetName());
	}

	virtual bool Equals(const void* pObjectA, const void* pObjectB, const CIODataDef& Def) const override
	{
		return Def.GetMember<TDataLink<T>>(pObjectA) == Def.GetMember<TDataLink<T>>(pObjectB);
	}
};

template <class T>
struct TIOTypeFor<TDataLink<T>> { using Type = TIODataLinkType<T>; };
