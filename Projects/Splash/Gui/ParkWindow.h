#pragma once
#include "GuiWindow.h"

class CTiledMap;

//How the park is doing: its rating, its guests, and what they say
class CParkWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	static const int s_nThoughts = 6; //the most common ones

	PGuiText AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText = "");

	CTiledMap* m_pMap = nullptr;
	PGuiText m_pRating, m_pGuests, m_pNew, m_pNewBefore;
	PGuiText m_aCounts[s_nThoughts], m_aThoughts[s_nThoughts];
};
