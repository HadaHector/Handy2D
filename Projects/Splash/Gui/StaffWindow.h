#pragma once
#include "GuiWindow.h"

class CTiledMap;

//The staff of the park in a list, new ones are hired here
class CStaffWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	static const int s_nRows = 8; //visible at the same time

	PGuiText AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText = "");
	PGuiButton AddButton(IntVec vPos, int nWidth, const std::string& sText, std::function<void()> OnClick);

	CTiledMap* m_pMap = nullptr;
	int m_nFirst = 0; //the first one that is visible
	int m_aRowIDs[s_nRows] = {}; //who is in the row, 0: nobody
	PGuiText m_aNames[s_nRows], m_aStatus[s_nRows];
	PGuiButton m_aLocate[s_nRows], m_aFire[s_nRows];
	PGuiButton m_pUp, m_pDown;
	PGuiText m_pCount, m_pBroken;
};
