#pragma once
#include <map>
#include <string>
#include <memory>
#include <cassert>
#include "IOSchema.h"
#include "IOKinds.h" //the Object, Array and Map kinds, so every member type is available where schemas are defined

//All registered schemas, by name and by class.
class CIOSchemaStore
{
public:
	static CIOSchemaStore& GetInstance()
	{
		static CIOSchemaStore Instance;
		return Instance;
	}

	using SchemaCreateFn = CIOSchema(*)();

	//Only stores how to create the schema: the schema (and the class's default instance) is created
	//on the first GetSchema call, not at static init time, so constructors don't run before main().
	//returns false (and asserts) if the name or the class is already registered, or the store is frozen
	template <class T>
	bool AddSchema(const std::string& sName)
	{
		assert(!m_bFrozen && "CIOSchemaStore: schema added after Freeze()");
		if (m_bFrozen)
			return false;

		assert(m_mSchemas.find(sName) == m_mSchemas.end() && "CIOSchemaStore: schema registered twice");
		assert(m_mTypeNames.find(IOTypeTag<T>()) == m_mTypeNames.end() && "CIOSchemaStore: class registered twice");
		SEntry Entry;
		Entry.m_pfnCreate = &CIOSchema::Create<T>;
		if (!m_mSchemas.emplace(sName, std::move(Entry)).second)
			return false;

		m_mTypeNames.emplace(IOTypeTag<T>(), sName);
		return true;
	}

	//the schema registered for class T, nullptr (and asserts) if T was not registered
	template <class T>
	CIOSchema* GetSchema()
	{
		auto it = m_mTypeNames.find(IOTypeTag<T>());
		assert(it != m_mTypeNames.end() && "CIOSchemaStore: no schema registered for this class");
		return it != m_mTypeNames.end() ? GetSchema(it->second) : nullptr;
	}

	//schemas are held by unique_ptr, so the returned pointer stays valid for the whole program
	CIOSchema* GetSchema( const std::string& sName )
	{
		auto it = m_mSchemas.find(sName);
		if (it == m_mSchemas.end())
			return nullptr;

		SEntry& Entry = it->second;
		if (!Entry.m_pSchema)
		{
			Entry.m_pSchema.reset(new CIOSchema(Entry.m_pfnCreate()));
			Entry.m_pSchema->m_sName = sName;
		}
		return Entry.m_pSchema.get();
	}

	void Freeze()
	{
		m_bFrozen = true;
	}

protected:
	struct SEntry
	{
		SchemaCreateFn m_pfnCreate = nullptr;
		std::unique_ptr<CIOSchema> m_pSchema;
	};
	std::map< std::string, SEntry> m_mSchemas;
	std::map< const void*, std::string> m_mTypeNames; //IOTypeTag<T>() -> registered name
	bool m_bFrozen = false;
};

//Registers the class's schema under its class name, before main() runs (the schema itself is created on first use).
//Put it in the class's .cpp, at namespace scope, once. The variable has external linkage on purpose:
//registering the same class twice is a compile error in one file and a linker error (LNK2005) across files.
//classname must be a plain identifier (no namespace qualifier), because it is pasted into the variable name.
#define REGISTER_IOSCHEMA( classname ) \
	extern const bool g_bIOSchemaRegistered_##classname; \
	const bool g_bIOSchemaRegistered_##classname = \
		CIOSchemaStore::GetInstance().AddSchema<classname>(#classname);
