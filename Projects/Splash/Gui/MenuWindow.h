#pragma once
#include "GuiWindow.h"

//A window with some text and a column of buttons: the menu in the game, questions and messages.
//Every button closes it, then does its thing.
class CMenuWindow : public CGuiWindow
{
public:
	struct SOption
	{
		std::string m_sText;
		std::function<void()> m_OnClick; //can be empty
	};
	static PGuiWindow Create(const std::string& sTitle, const std::vector<std::string>& aLines, const std::vector<SOption>& aOptions, int nWidth = 220);
};

//A window with values that can be changed by their - and + buttons: the settings of a level
class CSettingsWindow : public CGuiWindow
{
public:
	struct SRow
	{
		std::string m_sName;
		std::function<std::string()> m_GetText;
		std::function<void(int)> m_Change; //-1 or 1
	};
	//with a button at the bottom, if it has a text. It closes the window
	static PGuiWindow Create(const std::string& sTitle, const std::vector<SRow>& aRows, const std::string& sButton = "", std::function<void()> OnClick = nullptr);
	virtual void Render() override;
private:
	std::vector<SRow> m_aRows;
	std::vector<PGuiText> m_aValues;
};
