#pragma once
#include <vector>
#include <string>
#include <cstddef>
#include <cstdint>
#include <cassert>
#include <memory>
#include <type_traits>
#include "IOType.h"
#include "JsonIO.h"

//a unique address per type, to check that a typed access matches the schema's class
template <class T>
const void* IOTypeTag()
{
	static char Tag = 0; //not const: the linker merges equal constants in Release, then the types would have the same address
	return &Tag;
}

//The schema of a class: its members, and a default constructed instance of the class.
//The default instance is where the members' default values are read from,
//and DefineSchema runs on it, so member offsets come from its addresses (no offsetof needed).
//Read/Write (json) are implemented in JsonIO.cpp.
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

	//json keys starting with '$' are reserved for the system (like "$type" in data files)
	template <class M>
	void AddMember(const std::string& sName, size_t nOffset)
	{
		assert(!sName.empty() && sName[0] != '$' && "IO_MEMBER: json names can't be empty or start with '$'");
		m_aMembers.push_back({ sName, nOffset, IOTypeOf<typename std::remove_cv<M>::type>() });
	}

	//Reads every member: a missing key means "same as the reference", so the result doesn't depend on what pObject held before.
	//pReference: the object to compare to, nullptr for the default instance. (Nested objects use the matching part of the parent's reference.)
	//returns false if the json is not an object, or any member had the wrong json type (that member gets the reference's value, the others are still read)
	bool Read(void* pObject, const json11::Json& Object, const void* pReference = nullptr) const;
	//bSkipDefaults: members equal to the reference's value are not written
	void Write(const void* pObject, json11::Json& Object, bool bSkipDefaults = true, const void* pReference = nullptr) const;
	//compares / copies the members of the schema only
	bool Equals(const void* pObjectA, const void* pObjectB) const;
	void Copy(void* pTo, const void* pFrom) const;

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

//use inside the non-static DefineSchema(CIOSchema& Schema) member function: IO_MEMBER(m_nBuildPrice, "buildprice");
//name is the json key, so renaming the C++ member doesn't break saved files.
//the parameter has to be named Schema. Members of base classes can be added the same way.
#define IO_MEMBER( member, name ) \
	Schema.AddMember<decltype(member)>(name, Schema.GetDefaultOffset(std::addressof(member), sizeof(member)))
