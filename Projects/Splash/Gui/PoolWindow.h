#pragma once
#include <functional>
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
	void AddPoolButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, std::function<void(CPool&)> OnClick);
	static PGuiText AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText = "");
	static bool NeedsFilling(const CPool& Pool); //the button fills it, otherwise it drains it

	CTiledMap* m_pMap = nullptr;
	int m_nPoolID = 0;

	PGuiMapPreview m_pPreview;
	PGuiText m_pState;
	PGuiText m_pTiles;
	PGuiText m_pRating;
	PGuiText m_pScenery;
	PGuiText m_pProblem;
	PGuiText m_pTemperature;
	PGuiText m_pTarget;
	PGuiText m_pHeaters;
	PGuiText m_pFilters;
	PGuiText m_pReplacement;
	PGuiText m_pWeather;
	PGuiProgressBar m_aBars[Row_Count];
	PGuiText m_aPercents[Row_Count];
	PGuiButton m_pFillButton;
	PGuiButton m_pBuildButton;
	std::string m_sFillText; //what is on the button now
};
