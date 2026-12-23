#include "GameFiles.h"
#include <algorithm>
#include <cstdio>
#include <stdlib.h>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
	const std::string g_sExtension = ".json";

	std::string GetSaveFolder()
	{
		wchar_t* sAppData = nullptr;
		size_t nSize = 0;
		if (_wdupenv_s(&sAppData, &nSize, L"APPDATA") != 0 || !sAppData)
		{
			free(sAppData);
			return "saves/"; //next to the game, if there is no such folder
		}
		const std::string sResult = GameFiles::ToUtf8(sAppData) + "\\SplashTycoon\\saves\\";
		free(sAppData);
		return sResult;
	}

	std::string GetLevelFolder() { return "levels/"; }

	std::vector<GameFiles::SFile> FindFiles(const std::string& sFolder)
	{
		std::vector<GameFiles::SFile> aFiles;
		WIN32_FIND_DATAW Data;
		const HANDLE hFind = FindFirstFileW(GameFiles::ToWide(sFolder + "*" + g_sExtension).c_str(), &Data);
		if (hFind == INVALID_HANDLE_VALUE) return aFiles;
		do
		{
			const std::string sName = GameFiles::ToUtf8(Data.cFileName);
			if ((Data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || sName.size() <= g_sExtension.size()) continue;

			GameFiles::SFile File;
			File.m_sName = sName.substr(0, sName.size() - g_sExtension.size());
			File.m_nTime = ((unsigned long long)Data.ftLastWriteTime.dwHighDateTime << 32) | Data.ftLastWriteTime.dwLowDateTime;
			SYSTEMTIME Utc, Local;
			if (FileTimeToSystemTime(&Data.ftLastWriteTime, &Utc) && SystemTimeToTzSpecificLocalTime(nullptr, &Utc, &Local))
			{
				char sDate[40];
				snprintf(sDate, sizeof(sDate), "%04d-%02d-%02d %02d:%02d", Local.wYear, Local.wMonth, Local.wDay, Local.wHour, Local.wMinute);
				File.m_sDate = sDate;
			}
			aFiles.push_back(File);
		} while (FindNextFileW(hFind, &Data));
		FindClose(hFind);
		return aFiles;
	}
}

std::wstring GameFiles::ToWide(const std::string& sText)
{
	const int nLength = MultiByteToWideChar(CP_UTF8, 0, sText.c_str(), -1, nullptr, 0);
	if (nLength <= 0) return std::wstring();
	std::wstring sResult(nLength, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, sText.c_str(), -1, &sResult[0], nLength);
	sResult.resize(nLength - 1);
	return sResult;
}

std::string GameFiles::ToUtf8(const std::wstring& sText)
{
	const int nLength = WideCharToMultiByte(CP_UTF8, 0, sText.c_str(), -1, nullptr, 0, nullptr, nullptr);
	if (nLength <= 0) return std::string();
	std::string sResult(nLength, '\0');
	WideCharToMultiByte(CP_UTF8, 0, sText.c_str(), -1, &sResult[0], nLength, nullptr, nullptr);
	sResult.resize(nLength - 1);
	return sResult;
}

std::string GameFiles::GetSavePath(const std::string& sName) { return GetSaveFolder() + sName + g_sExtension; }
std::string GameFiles::GetLevelPath(const std::string& sName) { return GetLevelFolder() + sName + g_sExtension; }

std::vector<GameFiles::SFile> GameFiles::FindSaves()
{
	std::vector<SFile> aFiles = FindFiles(GetSaveFolder());
	std::sort(aFiles.begin(), aFiles.end(), [](const SFile& A, const SFile& B) { return A.m_nTime > B.m_nTime; });
	return aFiles;
}

std::vector<GameFiles::SFile> GameFiles::FindLevels()
{
	//the numbers in the names are in their order too: Level 2, Level 10
	std::vector<SFile> aFiles = FindFiles(GetLevelFolder());
	std::sort(aFiles.begin(), aFiles.end(), [](const SFile& A, const SFile& B)
	{
		return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS, ToWide(A.m_sName).c_str(), -1, ToWide(B.m_sName).c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
	});
	return aFiles;
}

bool GameFiles::Exists(const std::string& sPath)
{
	return GetFileAttributesW(ToWide(sPath).c_str()) != INVALID_FILE_ATTRIBUTES;
}

std::string GameFiles::CleanName(const std::string& sName)
{
	std::string sResult;
	for (char c : sName)
	{
		if ((unsigned char)c < 32 || std::string("<>:\"/\\|?*").find(c) != std::string::npos) c = '_';
		sResult += c;
	}
	//Windows doesn't keep these at the end
	const size_t nFirst = sResult.find_first_not_of(' ');
	const size_t nLast = sResult.find_last_not_of(" .");
	if (nFirst == std::string::npos || nLast == std::string::npos || nLast < nFirst) return std::string();
	sResult = sResult.substr(nFirst, nLast - nFirst + 1);

	//the names of devices, also with a dot after them
	std::string sStem = sResult.substr(0, sResult.find('.'));
	std::transform(sStem.begin(), sStem.end(), sStem.begin(), [](char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; });
	const bool bNumbered = sStem.size() == 4 && (sStem.substr(0, 3) == "COM" || sStem.substr(0, 3) == "LPT") && sStem[3] >= '0' && sStem[3] <= '9';
	if (bNumbered || sStem == "CON" || sStem == "PRN" || sStem == "AUX" || sStem == "NUL") sResult = "_" + sResult;
	return sResult;
}
