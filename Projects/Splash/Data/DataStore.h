#pragma once
#include <map>
#include <memory>
#include <string>
#include <cassert>
#include <cstdint>
#include "json11.hpp"
#include "IO/IOSchemaStore.h"

//One table of the data store: the objects of one type, by name. Type-erased so the store can hold any type.
class IDataTable
{
public:
	virtual ~IDataTable() = default;
	//Reads the object called sName. A new object starts as a copy of the schema's default instance.
	//An existing object is reset to the default and read in place, so its address (and links to it) stay valid.
	//returns false if the json is not an object, or a member had the wrong json type
	virtual bool ReadObject(const std::string& sName, const json11::Json& jObject) = 0;
	virtual bool Erase(const std::string& sName) = 0;
	virtual void Clear() = 0;
};

//Objects are stored by value in a std::map: its elements never move, adding or erasing other objects doesn't invalidate them.
template <class T>
class TDataTable : public IDataTable
{
public:
	virtual bool ReadObject(const std::string& sName, const json11::Json& jObject) override
	{
		if (!jObject.is_object())
			return false;

		const CIOSchema* pSchema = CIOSchemaStore::GetInstance().GetSchema<T>();
		if (!pSchema)
			return false;

		const T& Default = *pSchema->GetDefault<T>();
		auto it = m_mObjects.find(sName);
		if (it == m_mObjects.end())
			it = m_mObjects.emplace(sName, Default).first;
		else
			it->second = Default;

		return pSchema->Read(&it->second, jObject);
	}

	virtual bool Erase(const std::string& sName) override
	{
		return m_mObjects.erase(sName) > 0;
	}

	virtual void Clear() override
	{
		m_mObjects.clear();
	}

	const T* Get(const std::string& sName) const
	{
		auto it = m_mObjects.find(sName);
		return it != m_mObjects.end() ? &it->second : nullptr;
	}

	const std::map<std::string, T>& GetAll() const { return m_mObjects; }

protected:
	std::map<std::string, T> m_mObjects;
};

//The key of an object's type in data files. Keys starting with '$' are reserved, members can't use them (see CIOSchema::AddMember).
static const char* const g_sDataTypeKey = "$type";

//The game's data: one table per registered type (see REGISTER_DATATABLE), objects by name.
//Loaded from json files, looked up by name at runtime, and the target of links (TDataLink, DataLink.h).
//
//File layout: object name -> object, the object's "$type" is its registered type name, the rest is read with the type's schema.
//One file can hold objects of different types.
//	{
//		"BigSlide":  { "$type": "CAsset", "buildprice": 500 },
//		"SmallPool": { "$type": "CAsset", "buildprice": 200 }
//	}
//
//The generation counter goes up on every load, erase and clear: links cache their lookup together with it,
//and look the name up again when it changed.
class CDataStore
{
public:
	static CDataStore& GetInstance();

	//Registers T as a data type under sName, its "$type" in data files. T needs a schema (REGISTER_IOSCHEMA).
	//returns false (and asserts) if the name or the class is already registered
	template <class T>
	bool AddTable(const std::string& sName)
	{
		assert(m_mTablesByName.find(sName) == m_mTablesByName.end() && "CDataStore: table registered twice");
		assert(m_mTablesByType.find(IOTypeTag<T>()) == m_mTablesByType.end() && "CDataStore: class registered twice");
		if (m_mTablesByName.find(sName) != m_mTablesByName.end() || m_mTablesByType.find(IOTypeTag<T>()) != m_mTablesByType.end())
			return false;

		std::unique_ptr<IDataTable> pTable(new TDataTable<T>());
		m_mTablesByName.emplace(sName, pTable.get());
		m_mTablesByType.emplace(IOTypeTag<T>(), std::move(pTable));
		return true;
	}

	//Loads every object of a data file (or of already parsed json). Objects that exist already are re-read in place.
	//Objects without a known "$type" and objects that fail to read are skipped and make it return false, the rest is still loaded.
	bool LoadFile(const std::string& sPath);
	bool Load(const json11::Json& jData);

	//nullptr if there is no object with this name. T has to be registered (asserts if not).
	template <class T>
	const T* Get(const std::string& sName) const
	{
		const TDataTable<T>* pTable = FindTable<T>();
		return pTable ? pTable->Get(sName) : nullptr;
	}

	//all objects of type T, by name
	template <class T>
	const std::map<std::string, T>& GetAll() const
	{
		static const std::map<std::string, T> mEmpty;
		const TDataTable<T>* pTable = FindTable<T>();
		return pTable ? pTable->GetAll() : mEmpty;
	}

	template <class T>
	bool Erase(const std::string& sName)
	{
		TDataTable<T>* pTable = FindTable<T>();
		if (!pTable || !pTable->Erase(sName))
			return false;
		++m_nGeneration;
		return true;
	}

	template <class T>
	void Clear()
	{
		if (TDataTable<T>* pTable = FindTable<T>())
		{
			pTable->Clear();
			++m_nGeneration;
		}
	}

	//clears every table (the registrations stay)
	void Clear();

	uint32_t GetGeneration() const { return m_nGeneration; }

protected:
	CDataStore() = default;

	//nullptr (and asserts) if T is not registered
	template <class T>
	TDataTable<T>* FindTable() const
	{
		auto it = m_mTablesByType.find(IOTypeTag<T>());
		assert(it != m_mTablesByType.end() && "CDataStore: no table registered for this class (REGISTER_DATATABLE)");
		return it != m_mTablesByType.end() ? static_cast<TDataTable<T>*>(it->second.get()) : nullptr;
	}

	std::map<const void*, std::unique_ptr<IDataTable>> m_mTablesByType; //IOTypeTag<T>() -> table, owns the tables
	std::map<std::string, IDataTable*> m_mTablesByName;                  //name in the data files -> table
	uint32_t m_nGeneration = 1; //starts at 1, so 0 can mean "never looked up" in links
};

//Registers the class as a data type of the store under its class name (its "$type" in data files), before main() runs.
//Put it in the class's .cpp next to REGISTER_IOSCHEMA, at namespace scope, once.
//Works like REGISTER_IOSCHEMA: registering a class twice is a compile or linker error, and classname must be a plain identifier.
#define REGISTER_DATATABLE( classname ) \
	extern const bool g_bDataTableRegistered_##classname; \
	const bool g_bDataTableRegistered_##classname = \
		CDataStore::GetInstance().AddTable<classname>(#classname);
