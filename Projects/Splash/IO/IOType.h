#pragma once
#include <string>
#include <cstddef>
#include <cstdint>
#include "json11.hpp"

struct CIODataDef;

enum class EIOKind : uint8_t { Value, Array, Map, Object };

//Describes how one kind of C++ type is read from / written to json.
//Handlers are stateless, one shared instance per C++ type (see IOTypeOf in JsonIO.h).
//
//Every value is read and written against a reference value: its default.
//For a member it is the same member of the reference object (the class's default instance at the top),
//for an element of a container it is the element type's default (GetDefaultValue).
//Writing skips what equals the reference, reading treats what is missing as equal to the reference,
//so the result of a read never depends on what the value held before.
struct SIOType
{
	virtual ~SIOType() = default;
	virtual EIOKind GetKind() const = 0;

	//--- value level: pValue points to one value of the handler's C++ type

	//The result is pReference, with what jValue contains on top of it.
	//returns false if jValue (or a part of it) has the wrong json type: that part is taken from the reference
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const = 0;
	//bSkipDefaults: parts of objects equal to the reference are left out
	virtual json11::Json WriteValue(const void* pValue, const void* pReference, bool bSkipDefaults) const = 0;
	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const = 0;
	//copies the serialized state (for objects only the members of the schema)
	virtual void CopyValue(void* pTo, const void* pFrom) const = 0;
	//the reference of container elements: a default constructed value (for objects the schema's default instance)
	virtual const void* GetDefaultValue() const = 0;

	//--- member level: pObject is the whole owning object, Def says which member(s) of it to use
	//The default implementation uses the single member at Def.m_Offset, under the json key Def.m_sName.
	//A handler can override these to serialize a member from more than one field.

	//a missing (or null) key means "same as the reference"
	virtual bool Read(void* pObject, const json11::Json& jObject, const void* pReferenceObject, const CIODataDef& Def) const;
	//json11::Json is immutable, so writing goes into the object's key-value map
	virtual void Write(const void* pObject, json11::Json::object& jObject, const void* pReferenceObject, const CIODataDef& Def, bool bSkipDefaults) const;
	//compares the member(s) described by Def in two objects of the same class
	virtual bool Equals(const void* pObjectA, const void* pObjectB, const CIODataDef& Def) const;
};

//One registered member of a class: its json key, where it is in the object, and its handler.
struct CIODataDef
{
	std::string m_sName;
	size_t m_Offset;
	const SIOType* m_pType = nullptr;

	void* GetMemberPtr(void* pObject) const { return static_cast<char*>(pObject) + m_Offset; }
	const void* GetMemberPtr(const void* pObject) const { return static_cast<const char*>(pObject) + m_Offset; }

	template <class M>
	M& GetMember(void* pObject) const { return *static_cast<M*>(GetMemberPtr(pObject)); }
	template <class M>
	const M& GetMember(const void* pObject) const { return *static_cast<const M*>(GetMemberPtr(pObject)); }
};

inline bool SIOType::Read(void* pObject, const json11::Json& jObject, const void* pReferenceObject, const CIODataDef& Def) const
{
	void* pValue = Def.GetMemberPtr(pObject);
	const void* pReference = Def.GetMemberPtr(pReferenceObject);
	const json11::Json& jValue = jObject[Def.m_sName];
	if (jValue.is_null())
	{
		CopyValue(pValue, pReference);
		return true;
	}
	return ReadValue(pValue, jValue, pReference);
}

inline void SIOType::Write(const void* pObject, json11::Json::object& jObject, const void* pReferenceObject, const CIODataDef& Def, bool bSkipDefaults) const
{
	const void* pValue = Def.GetMemberPtr(pObject);
	const void* pReference = Def.GetMemberPtr(pReferenceObject);
	if (bSkipDefaults && EqualsValue(pValue, pReference))
		return;
	jObject[Def.m_sName] = WriteValue(pValue, pReference, bSkipDefaults);
}

inline bool SIOType::Equals(const void* pObjectA, const void* pObjectB, const CIODataDef& Def) const
{
	return EqualsValue(Def.GetMemberPtr(pObjectA), Def.GetMemberPtr(pObjectB));
}
