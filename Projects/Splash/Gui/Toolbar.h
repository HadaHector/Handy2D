#pragma once
#include "ToolWindow.h"

class CToolbar;
POINTER_TYPEDEFS(Toolbar)

//The main toolbar at the top of the screen. Most of its buttons open a tool window, only one of those is open at a time.
class CToolbar : public CGuiFrame
{
public:
	//in the scenario editor it has the settings of the level instead of the things of a running park
	static PToolbar Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	struct STool
	{
		PGuiButton m_pButton;
		PToolWindow m_pWindow;
	};

	PGuiButton AddButton(const std::string& sIcon, std::function<void()> OnClick, int nWidth = 0); //0: square. No icon if its path is empty
	void AddSeparator();
	void AddTool(const std::string& sIcon, const PToolWindow& pWindow);
	void ToggleTool(int nTool);
	void Extend(int nWidth); //makes place for the next thing

	int m_nNextX = 0;
	std::vector<STool> m_aTools;
	CTiledMap* m_pMap = nullptr;
	PGuiText m_pSpeed; //the game speed, between its buttons
	double m_fShownSpeed = -1;
	PGuiButton m_pUnderground; //switches the underground view
	PGuiButton m_pEditor; //switches the editor mode
	PGuiText m_pDate;
	std::string m_sShownDate;
	PGuiButton m_pRating; //of the park, in percent. Opens the park window
	PGuiWindow m_pParkWindow;
	int m_nShownRating = -1;
	PGuiButton m_pMoney; //of the park, opens the ledger
	long long m_nShownMoney = -1;
	PGuiWindow m_pMoneyWindow;
	PGuiButton m_pStaff; //opens the list of the staff
	PGuiWindow m_pStaffWindow;
	void ToggleWindow(const PGuiWindow& pWindow);
	PGuiText AddLabel(int nWidth);
};
