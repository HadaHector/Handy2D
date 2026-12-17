#pragma once
#include <string>
#include <cstddef>
#include <cstdint>
#include "json11.hpp"

struct CIODataDef;

enum class EIOKind : uint8_t { Value, Array, Map, Object };

//Describes how one kind of C++ type is read from / written to json.
//Handlers are stateless, one shared instance per C++ type (see IOTypeOf in JsonIO.h).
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

//One registered member of a class: its json key, where it is in the object, and its handler.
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
