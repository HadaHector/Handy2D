#include "MoneyWindow.h"
#include "Map/TiledMap.h"

namespace
{
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const Color g_NegativeColor = { 170,40,35,255 };
	const int g_nMargin = 10;
	const int g_nNameWidth = 110;
	const int g_nColumnWidth = 84;
	const int g_nRowHeight = 18;
	const int g_nButtonWidth = 60;
}

PGuiWindow CMoneyWindow::Create(CTiledMap* pMap)
{
	std::shared_ptr<CMoneyWindow> pWindow = PNEW(CMoneyWindow);
	pWindow->m_pMap = pMap;

	const char* aNames[Row_Count] = { "Entrance fees", "Changing rooms", "Toilets", "Snack bars", "Drink stands", "Food supplies", "Drink supplies", "Water", "Heating", "Filters", "Wages", "Building", "Total", "Money at the end" };
	const int nWidth = 2 * g_nMargin + g_nNameWidth + s_nColumns * g_nColumnWidth;
	const int nHeadersTop = 8;
	const int nRowsTop = nHeadersTop + g_nRowHeight + 8;
	const int nBottom = nRowsTop + Row_Count * g_nRowHeight + 8 + 8;
	pWindow->Init("Money", { nWidth, nBottom + 22 + 8 });

	pWindow->AddLine(nHeadersTop + g_nRowHeight + 3);
	pWindow->AddLine(nRowsTop + Row_Total * g_nRowHeight + 3);
	for (int nColumn = 0; nColumn < s_nColumns; ++nColumn)
	{
		const int nX = g_nMargin + g_nNameWidth + nColumn * g_nColumnWidth;
		pWindow->m_aHeaders[nColumn] = pWindow->AddText({ nX, nHeadersTop }, g_nColumnWidth, EHA_Right, "", true);
	}
	for (int nRow = 0; nRow < Row_Count; ++nRow)
	{
		const int nY = nRowsTop + nRow * g_nRowHeight + (nRow >= Row_Total ? 8 : 0);
		const bool bBold = nRow == Row_Total;
		pWindow->AddText({ g_nMargin, nY }, g_nNameWidth, EHA_Left, aNames[nRow], bBold);
		for (int nColumn = 0; nColumn < s_nColumns; ++nColumn)
		{
			const int nX = g_nMargin + g_nNameWidth + nColumn * g_nColumnWidth;
			pWindow->m_aCells[nRow][nColumn] = pWindow->AddText({ nX, nY }, g_nColumnWidth, EHA_Right, "", bBold);
		}
	}

	pWindow->m_pDate = pWindow->AddText({ g_nMargin, nBottom + 2 }, nWidth - 2 * g_nMargin - 2 * g_nButtonWidth - 12, EHA_Left, "", false);
	pWindow->m_pOlder = pWindow->AddScrollButton(nWidth - g_nMargin - 2 * g_nButtonWidth - 4, "Older", 1);
	pWindow->m_pNewer = pWindow->AddScrollButton(nWidth - g_nMargin - g_nButtonWidth, "Newer", -1);
	pWindow->m_pOlder->SetPosition({ pWindow->m_pOlder->GetPosition().x, nBottom });
	pWindow->m_pNewer->SetPosition({ pWindow->m_pNewer->GetPosition().x, nBottom });
	return pWindow;
}

PGuiText CMoneyWindow::AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText, bool bBold)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont(bBold ? "tahomabd.ttf" : "tahoma.ttf", g_nFontSize);
	pText->SetColor(g_TextColor);
	pText->SetAlign(eAlign, EVA_Center);
	pText->SetText(sText);
	pText->SetPosition(vPos);
	pText->SetSize({ nWidth, g_nRowHeight });
	GetContent()->AddChild(pText);
	return pText;
}

void CMoneyWindow::AddLine(int nY)
{
	PGuiImage pLine = PNEW(CGuiImage);
	pLine->SetImage("resources/gui/line.png");
	pLine->SetPosition({ g_nMargin, nY });
	pLine->SetSize({ GetContent()->GetSize().x - 2 * g_nMargin, 2 });
	GetContent()->AddChild(pLine);
}

PGuiButton CMoneyWindow::AddScrollButton(int nX, const std::string& sText, int nMonths)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetText(sText, "tahoma.ttf", g_nFontSize, g_TextColor);
	pButton->SetPosition({ nX, 0 });
	pButton->SetSize({ g_nButtonWidth, 22 });
	pButton->AddClickEventListener([this, nMonths](SClickEvent& Event) {
		Event.m_bPropagation = false;
		m_nBack += nMonths; //Render keeps it between the limits
	});
	GetContent()->AddChild(pButton);
	return pButton;
}

void CMoneyWindow::Render()
{
	const CPark& Park = m_pMap->GetPark();
	const std::vector<SLedgerMonth>& aLedger = Park.GetLedger();
	const int nMaxBack = (std::max)(0, (int)aLedger.size() - s_nColumns);
	m_nBack = (std::max)(0, (std::min)(m_nBack, nMaxBack));
	m_pOlder->SetEnabled(m_nBack < nMaxBack);
	m_pNewer->SetEnabled(m_nBack > 0);
	m_pDate->SetText("Today: " + Park.GetCalendar().GetDate() + "     Bills so far: " + FormatMoney((long long)(Park.GetBills() + 0.5)));

	for (int nColumn = 0; nColumn < s_nColumns; ++nColumn)
	{
		//the oldest one is on the left
		const int nMonth = nMaxBack - m_nBack + nColumn;
		const bool bShown = nMonth < (int)aLedger.size();
		m_aHeaders[nColumn]->SetText(bShown ? Park.GetCalendar().GetMonthName(nMonth) : "");
		for (int nRow = 0; nRow < Row_Count; ++nRow)
		{
			long long nAmount = 0;
			if (bShown)
			{
				if (nRow == Row_Total) nAmount = aLedger[nMonth].GetTotal();
				else if (nRow == Row_Money) nAmount = Park.GetMoneyAtEnd(nMonth);
				else nAmount = aLedger[nMonth].m_aAmounts[nRow];
			}
			m_aCells[nRow][nColumn]->SetText(bShown ? FormatMoney(nAmount) : "");
			m_aCells[nRow][nColumn]->SetColor(nAmount < 0 ? g_NegativeColor : g_TextColor);
		}
	}

	CGuiWindow::Render();
}
