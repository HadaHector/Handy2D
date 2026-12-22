#pragma once
#include "GuiWindow.h"
#include "GuiTabs.h"
#include "GuiMapPreview.h"

class CTiledMap;

//Shows a facility (an entrance, a snack bar...) and sets its price
class CFacilityWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap, int nFacilityID);
	virtual void Render() override;
private:
	enum { Stat_Inside, Stat_Visitors, Stat_Income, Stat_Cost, Stat_Count };

	void InitOverview(const PGuiElement& pPage);
	static PGuiText AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText = "");
	void AddPriceButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, int nChange); //in cents

	CTiledMap* m_pMap = nullptr;
	int m_nFacilityID = 0;

	PGuiMapPreview m_pPreview;
	PGuiText m_pPrice;
	PGuiText m_aStats[Stat_Count];
};
