#pragma once
#include "GuiWindow.h"

//A window to choose one of the levels or saved parks, or to give a name to a new one
class CListWindow : public CGuiWindow
{
public:
	struct SItem
	{
		std::string m_sName;
		std::string m_sInfo; //on the right side
		std::string m_sValue; //the action gets this
	};
	struct SSettings
	{
		std::string m_sTitle;
		std::vector<SItem> m_aItems;
		std::string m_sEmpty; //shown if there are no items
		std::string m_sAction; //the text of the button
		std::function<void(const std::string&)> m_OnAction; //with the value of the chosen item, or the name that was written. The window is closed before it
		bool m_bNameInput = false; //a name can be written, choosing an item only copies its name there
		std::string m_sName; //what is written there first
		std::string m_sExtra; //an other button, empty: none
		std::function<void()> m_OnExtra;
	};
	static PGuiWindow Create(const SSettings& Settings);
	virtual void Render() override;
private:
	static const int s_nRows = 10;

	PGuiButton AddTextButton(IntVec vPos, IntVec vSize, const std::string& sText, std::function<void()> OnClick);
	void Choose(int nItem);
	std::string GetValue(bool& bValid) const;
	void DoAction();
	void Scroll(int nRows);

	SSettings m_Settings;
	PGuiButton m_aRows[s_nRows];
	PGuiText m_aNames[s_nRows], m_aInfos[s_nRows];
	PGuiButton m_pUp, m_pDown, m_pAction;
	PGuiTextInput m_pName;
	int m_nFirst = 0; //the item in the first row
	int m_nChosen = -1;
};
