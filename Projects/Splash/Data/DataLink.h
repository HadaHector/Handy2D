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
	using Link = TDataLink<T>;

	virtual EIOKind GetKind() const override { return EIOKind::Value; }

	//a wrong json type gives the reference link
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		Link& Value = *static_cast<Link*>(pValue);
		if (!jValue.is_string())
		{
			Value = *static_cast<const Link*>(pReference);
			return false;
		}
		Value.SetName(jValue.string_value());
		return true;
	}

	virtual json11::Json WriteValue(const void* pValue, const void* /*pReference*/, bool /*bSkipDefaults*/) const override
	{
		return json11::Json(static_cast<const Link*>(pValue)->GetName());
	}

	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		return *static_cast<const Link*>(pValueA) == *static_cast<const Link*>(pValueB);
	}

	virtual void CopyValue(void* pTo, const void* pFrom) const override
	{
		*static_cast<Link*>(pTo) = *static_cast<const Link*>(pFrom);
	}

	virtual const void* GetDefaultValue() const override
	{
		static const Link Default;
		return &Default;
	}
};

template <class T>
struct TIOTypeFor<TDataLink<T>> { using Type = TIODataLinkType<T>; };
