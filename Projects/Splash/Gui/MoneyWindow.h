#pragma once
#include "GuiWindow.h"
#include "Map/Park.h"

class CTiledMap;

//The ledger of the park: a column for every month, a few of them are visible at the same time
class CMoneyWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	static const int s_nColumns = 4;
	enum { Row_Total = Ledger_Count, Row_Money, Row_Count }; //after the rows of the ledger

	PGuiText AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText, bool bBold);
	void AddLine(int nY);
	PGuiButton AddScrollButton(int nX, const std::string& sText, int nMonths);

	CTiledMap* m_pMap = nullptr;
	int m_nBack = 0; //how many months it is scrolled back from the current one

	PGuiText m_pDate;
	PGuiText m_aHeaders[s_nColumns];
	PGuiText m_aCells[Row_Count][s_nColumns];
	PGuiButton m_pOlder, m_pNewer;
};
