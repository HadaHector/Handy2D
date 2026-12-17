#include "IOSchema.h"

bool CIOSchema::Read(void* pObject, const json11::Json& Object) const
{
	if (!Object.is_object())
		return false;

	bool bSuccess = true;
	for (const CIODataDef& Member : m_aMembers)
	{
		if (!Member.m_pType->Read(pObject, Object, Member))
			bSuccess = false;
	}
	return bSuccess;
}

void CIOSchema::Write(const void* pObject, json11::Json& Object, bool bSkipDefaults) const
{
	json11::Json::object mObject;
	for (const CIODataDef& Member : m_aMembers)
	{
		if (bSkipDefaults && IsDefault(pObject, Member))
			continue;
		Member.m_pType->Write(pObject, mObject, Member);
	}
	Object = json11::Json(mObject);
}
