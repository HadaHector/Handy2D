#include "Data/DataStore.h"
#include <fstream>
#include <iterator>

CDataStore& CDataStore::GetInstance()
{
	static CDataStore Instance;
	return Instance;
}

bool CDataStore::LoadFile(const std::string& sPath)
{
	std::ifstream File(sPath.c_str());
	if (!File)
		return false;

	std::string sContent((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
	std::string sError;
	json11::Json jData = json11::Json::parse(sContent, sError);
	if (!sError.empty())
		return false;

	return Load(jData);
}

bool CDataStore::Load(const json11::Json& jData)
{
	if (!jData.is_object())
		return false;

	bool bSuccess = true;
	for (const auto& Type : jData.object_items())
	{
		auto itTable = m_mTablesByName.find(Type.first);
		if (itTable == m_mTablesByName.end() || !Type.second.is_object())
		{
			bSuccess = false;
			continue;
		}

		for (const auto& Object : Type.second.object_items())
		{
			if (!itTable->second->ReadObject(Object.first, Object.second))
				bSuccess = false;
		}
	}

	//new objects may have appeared: links that found nothing before have to look again
	++m_nGeneration;
	return bSuccess;
}

void CDataStore::Clear()
{
	for (auto& Table : m_mTablesByType)
		Table.second->Clear();
	++m_nGeneration;
}
