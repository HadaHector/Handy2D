#pragma once
#include <vector>
#include <map>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cassert>
#include <memory>
#include <type_traits>
#include "json11.hpp"
#include "EnumStrings.h"

struct CIODataDef;

enum class EIOKind : uint8_t { Value, Array, Map, Object };

//Describes how one kind of C++ type is read from / written to json.
//Handlers are stateless, one shared instance per C++ type (see IOTypeOf).
//pObject is the whole owning object, Def says which member(s) of it to use,
//so a handler is free to use more than one field if it needs to.
struct SIOType
{
	virtual ~SIOType() = default;
	virtual EIOKind GetKind() const = 0;
	virtual bool Read(void* pObject, const json11::Json& jJson, const CIODataDef& Def) const = 0;
	//json11::Json is immutable, so writing goes into the object's key-value map
	virtual void Write(const void* pObject, json11::Json::object& jJson, const CIODataDef& Def) const = 0;
	//compares the member(s) described by Def in two objects of the same class (used to skip default values)
	virtual bool Equals(const void* pObjectA, const void* pObjectB, const CIODataDef& Def) const = 0;
};

struct CIODataDef
{
	std::string m_sName;
	size_t m_Offset;
	const SIOType* m_pType = nullptr;

	template <class M>
	M& GetMember(void* pObject) const { return *reinterpret_cast<M*>(static_cast<char*>(pObject) + m_Offset); }
	template <class M>
	const M& GetMember(const void* pObject) const { return *reinterpret_cast<const M*>(static_cast<const char*>(pObject) + m_Offset); }
};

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

//a unique address per type, to check that a typed access matches the schema's class
template <class T>
const void* IOTypeTag()
{
	static const char Tag = 0;
	return &Tag;
}

//The schema of a class: its members, and a default constructed instance of the class.
//The default instance is where the members' default values are read from,
//and DefineSchema runs on it, so member offsets come from its addresses (no offsetof needed).
class CIOSchema
{
public:
	//Constructs the default instance of T and calls DefineSchema on it.
	//T needs a default constructor and a non-static member function: void DefineSchema(CIOSchema& Schema)
	template <class T>
	static CIOSchema Create()
	{
		CIOSchema Schema;
		std::shared_ptr<T> pDefault = std::make_shared<T>();
		Schema.m_pDefault = pDefault;
		Schema.m_pTypeTag = IOTypeTag<T>();
		Schema.m_nObjectSize = sizeof(T);
		pDefault->DefineSchema(Schema);
		return Schema;
	}

	template <class M>
	void AddMember(const std::string& sName, size_t nOffset)
	{
		m_aMembers.push_back({ sName, nOffset, IOTypeOf<typename std::remove_cv<M>::type>() });
	}

	//returns false if any member had the wrong json type, the other members are still read
	bool Read(void* pObject, const json11::Json& Object) const;
	//bSkipDefaults: members equal to the default instance's value are not written
	void Write(const void* pObject, json11::Json& Object, bool bSkipDefaults = true) const;

	const std::string& GetName() const { return m_sName; }
	const std::vector<CIODataDef>& GetMembers() const { return m_aMembers; }

	const void* GetDefault() const { return m_pDefault.get(); }
	template <class T>
	const T* GetDefault() const
	{
		assert(m_pTypeTag == IOTypeTag<T>() && "CIOSchema::GetDefault: wrong type for this schema");
		return static_cast<const T*>(m_pDefault.get());
	}

	bool IsDefault(const void* pObject, const CIODataDef& Member) const
	{
		return Member.m_pType->Equals(pObject, m_pDefault.get(), Member);
	}

	//Offset of a member of the default instance (used by IO_MEMBER while DefineSchema runs).
	//Measured from the start of the whole default object, so members of base classes get the right offset too.
	size_t GetDefaultOffset(const void* pMember, size_t nMemberSize) const
	{
		const uintptr_t nBase = reinterpret_cast<uintptr_t>(m_pDefault.get());
		const uintptr_t nMember = reinterpret_cast<uintptr_t>(pMember);
		assert(nMember >= nBase && nMember - nBase + nMemberSize <= m_nObjectSize && "IO_MEMBER: not a member of the default instance");
		return (size_t)(nMember - nBase);
	}

protected:
	friend class CIOSchemaStore; //sets the name on registration
	std::string m_sName;
	std::vector<CIODataDef> m_aMembers;
	std::shared_ptr<void> m_pDefault;
	const void* m_pTypeTag = nullptr;
	size_t m_nObjectSize = 0;
};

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

//use inside the non-static DefineSchema(CIOSchema& Schema) member function: IO_MEMBER(m_nBuildPrice, "buildprice");
//name is the json key, so renaming the C++ member doesn't break saved files.
//the parameter has to be named Schema. Members of base classes can be added the same way.
#define IO_MEMBER( member, name ) \
	Schema.AddMember<decltype(member)>(name, Schema.GetDefaultOffset(std::addressof(member), sizeof(member)))

//Registers the class's schema under its class name, before main() runs (the schema itself is created on first use).
//Put it in the class's .cpp, at namespace scope, once. The variable has external linkage on purpose:
//registering the same class twice is a compile error in one file and a linker error (LNK2005) across files.
//classname must be a plain identifier (no namespace qualifier), because it is pasted into the variable name.
#define REGISTER_IOSCHEMA( classname ) \
	extern const bool g_bIOSchemaRegistered_##classname; \
	const bool g_bIOSchemaRegistered_##classname = \
		CIOSchemaStore::GetInstance().AddSchema<classname>(#classname);

