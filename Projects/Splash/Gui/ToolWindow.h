#pragma once
#include "GuiWindow.h"

class CTiledMap;
class CToolWindow;
POINTER_TYPEDEFS(ToolWindow)

//one button of a tool window
struct SToolOption
{
	std::string m_sName;
	std::string m_sIcon; //26x26
	std::function<void()> m_Select; //makes this the current tool of the map
	bool m_bEditorOnly = false; //hidden when a level is played, these are the last ones in their window
};

//A window with the options of a tool. Closing it puts the tool away.
class CToolWindow : public CGuiWindow
{
public:
	static PToolWindow Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions);
	void SelectOption(int nOption);
	void AddTurnButton(); //for the buildings with a door, at the end of the last row. It is only there while one of them is selected
	virtual void Close() override;
	virtual void Render() override;
protected:
	//creates the parts, derived windows call it after they are created. Returns where the free place starts in the content,
	//vExtra: the width that it needs, and its height
	int InitOptions(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions, IntVec vExtra = { 0,0 });

	//for the settings below the options
	static const int s_nRowHeight = 22;
	PGuiButton AddSmallButton(IntVec vPos, int nWidth, const std::string& sText, std::function<void()> OnClick);
	PGuiText AddSmallText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText);
	CTiledMap* m_pMap = nullptr;
private:
	std::vector<SToolOption> m_aOptions;
	std::vector<PGuiButton> m_aButtons;
	PGuiText m_pName; //of the selected option
	PGuiButton m_pTurn; //optional
	int m_nSelected = -1;
};
