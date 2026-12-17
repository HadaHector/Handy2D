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
	for (const auto& Object : jData.object_items())
	{
		const json11::Json& jType = Object.second[g_sDataTypeKey];
		auto itTable = jType.is_string() ? m_mTablesByName.find(jType.string_value()) : m_mTablesByName.end();
		if (itTable == m_mTablesByName.end())
		{
			bSuccess = false;
			continue;
		}

		if (!itTable->second->ReadObject(Object.first, Object.second))
			bSuccess = false;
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
