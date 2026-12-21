#pragma once
#include "ToolWindow.h"

class CToolbar;
POINTER_TYPEDEFS(Toolbar)

//The main toolbar at the top of the screen. Most of its buttons open a tool window, only one of those is open at a time.
class CToolbar : public CGuiFrame
{
public:
	static PToolbar Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	struct STool
	{
		PGuiButton m_pButton;
		PToolWindow m_pWindow;
	};

	PGuiButton AddButton(const std::string& sIcon, std::function<void()> OnClick);
	void AddSeparator();
	void AddTool(const std::string& sIcon, const PToolWindow& pWindow);
	void ToggleTool(int nTool);
	void Extend(int nWidth); //makes place for the next thing

	int m_nNextX = 0;
	std::vector<STool> m_aTools;
	CTiledMap* m_pMap = nullptr;
	PGuiText m_pSpeed; //the game speed, between its buttons
	double m_fShownSpeed = -1;
};
