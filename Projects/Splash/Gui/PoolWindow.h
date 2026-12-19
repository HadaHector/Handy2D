#pragma once
#include "GuiWindow.h"
#include "GuiProgressBar.h"
#include "GuiTabs.h"
#include "GuiMapPreview.h"

class CTiledMap;
class CPool;

//Shows a pool and controls it
class CPoolWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap, int nPoolID);
	virtual void Render() override;
private:
	enum { Row_Water, Row_Dirt, Row_Count };

	void InitContent();
	void InitOverview(const PGuiElement& pPage);
	void InitWater(const PGuiElement& pPage);
	static PGuiText AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText = "");
	static bool NeedsFilling(const CPool& Pool); //the button fills it, otherwise it drains it

	CTiledMap* m_pMap = nullptr;
	int m_nPoolID = 0;

	PGuiMapPreview m_pPreview;
	PGuiText m_pState;
	PGuiText m_pTiles;
	PGuiProgressBar m_aBars[Row_Count];
	PGuiText m_aPercents[Row_Count];
	PGuiButton m_pFillButton;
	std::string m_sFillText; //what is on the button now
};
