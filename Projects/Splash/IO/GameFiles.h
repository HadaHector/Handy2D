#pragma once
#include <string>
#include <vector>

//The folders of the saved parks and the levels, and what is in them. Every path and name is UTF-8.
namespace GameFiles
{
	struct SFile
	{
		std::string m_sName; //without the folder and the .json
		std::string m_sDate; //when it was changed, like 2026-05-31 14:05
		unsigned long long m_nTime = 0; //the same, to sort them
	};

	std::wstring ToWide(const std::string& sText); //Windows needs the paths as UTF-16 to find folders with any name
	std::string ToUtf8(const std::wstring& sText);

	std::string GetSavePath(const std::string& sName); //in the user's own folder: %APPDATA%\SplashTycoon\saves
	std::string GetLevelPath(const std::string& sName); //in the folder of the game: levels
	std::vector<SFile> FindSaves(); //the newest is the first
	std::vector<SFile> FindLevels(); //by name
	bool Exists(const std::string& sPath);
	std::string CleanName(const std::string& sName); //without the characters that can't be in the name of a file. It can be empty
}
