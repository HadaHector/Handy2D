#include "IOSchema.h"

bool CIOSchema::Read(void* pObject, const json11::Json& Object, const void* pReference) const
{
	if (!Object.is_object())
		return false;

	if (!pReference)
		pReference = m_pDefault.get();

	bool bSuccess = true;
	for (const CIODataDef& Member : m_aMembers)
	{
		if (!Member.m_pType->Read(pObject, Object, pReference, Member))
			bSuccess = false;
	}
	return bSuccess;
}

void CIOSchema::Write(const void* pObject, json11::Json& Object, bool bSkipDefaults, const void* pReference) const
{
	if (!pReference)
		pReference = m_pDefault.get();

	json11::Json::object mObject;
	for (const CIODataDef& Member : m_aMembers)
		Member.m_pType->Write(pObject, mObject, pReference, Member, bSkipDefaults);
	Object = json11::Json(mObject);
}

bool CIOSchema::Equals(const void* pObjectA, const void* pObjectB) const
{
	for (const CIODataDef& Member : m_aMembers)
	{
		if (!Member.m_pType->Equals(pObjectA, pObjectB, Member))
			return false;
	}
	return true;
}

void CIOSchema::Copy(void* pTo, const void* pFrom) const
{
	if (pTo == pFrom)
		return;
	for (const CIODataDef& Member : m_aMembers)
		Member.m_pType->CopyValue(Member.GetMemberPtr(pTo), Member.GetMemberPtr(pFrom));
}
