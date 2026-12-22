#include "ParkWindow.h"
#include "Map/TiledMap.h"

namespace
{
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 10;
	const int g_nRowHeight = 20;
	const IntVec g_vSize = { 320, 246 };
}

PGuiWindow CParkWindow::Create(CTiledMap* pMap)
{
	std::shared_ptr<CParkWindow> pWindow = PNEW(CParkWindow);
	pWindow->m_pMap = pMap;
	pWindow->Init("Park", g_vSize);

	int nY = 8;
	auto AddRow = [&](const std::string& sName) {
		pWindow->AddText({ g_nMargin, nY }, 200, EHA_Left, sName);
		PGuiText pValue = pWindow->AddText({ 210, nY }, g_vSize.x - 210 - g_nMargin, EHA_Right);
		nY += g_nRowHeight;
		return pValue;
	};
	pWindow->m_pRating = AddRow("Rating");
	pWindow->m_pGuests = AddRow("Guests in the park");
	pWindow->m_pNew = AddRow("New guests this month");
	pWindow->m_pNewBefore = AddRow("Last month");

	nY += 8;
	pWindow->AddText({ g_nMargin, nY }, 300, EHA_Left, "What the guests say");
	nY += g_nRowHeight;
	for (int i = 0; i < s_nThoughts; ++i)
	{
		pWindow->m_aCounts[i] = pWindow->AddText({ g_nMargin, nY }, 30, EHA_Right);
		pWindow->m_aThoughts[i] = pWindow->AddText({ 50, nY }, g_vSize.x - 50 - g_nMargin, EHA_Left);
		nY += g_nRowHeight;
	}
	return pWindow;
}

PGuiText CParkWindow::AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont("tahoma.ttf", 12);
	pText->SetColor(g_TextColor);
	pText->SetAlign(eAlign, EVA_Center);
	pText->SetText(sText);
	pText->SetPosition(vPos);
	pText->SetSize({ nWidth, g_nRowHeight });
	GetContent()->AddChild(pText);
	return pText;
}

void CParkWindow::Render()
{
	const CPark& Park = m_pMap->GetPark();
	const std::vector<SLedgerMonth>& aMonths = Park.GetLedger();
	m_pRating->SetText(std::to_string((int)(Park.GetRating() * 100 + 0.5)) + "%");
	m_pGuests->SetText(std::to_string(m_pMap->GetGuests().CountInPark()));
	m_pNew->SetText(std::to_string(aMonths.back().m_nGuests));
	m_pNewBefore->SetText(aMonths.size() > 1 ? std::to_string(aMonths[aMonths.size() - 2].m_nGuests) : "-");

	const std::vector<std::pair<int, std::string>> aThoughts = m_pMap->GetGuests().CountThoughts();
	for (int i = 0; i < s_nThoughts; ++i)
	{
		const bool bShown = i < (int)aThoughts.size();
		m_aCounts[i]->SetText(bShown ? std::to_string(aThoughts[i].first) : "");
		m_aThoughts[i]->SetText(bShown ? "\"" + aThoughts[i].second + "\"" : "");
	}

	CGuiWindow::Render();
}
