#include "StaffWindow.h"
#include "Map/TiledMap.h"
#include <cmath>

namespace
{
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 10;
	const int g_nRowHeight = 26;
	const int g_nButtonHeight = 22;
	const IntVec g_vSize = { 400, 300 };
}

PGuiWindow CStaffWindow::Create(CTiledMap* pMap)
{
	std::shared_ptr<CStaffWindow> pWindow = PNEW(CStaffWindow);
	pWindow->m_pMap = pMap;
	pWindow->Init("Staff", g_vSize);

	CStaffWindow* pThis = pWindow.get(); //only a plain pointer: a shared one would keep the window alive forever
	for (int i = 0; i < s_nRows; ++i)
	{
		const int nY = 8 + i * g_nRowHeight;
		pWindow->m_aNames[i] = pWindow->AddText({ g_nMargin, nY }, 90, EHA_Left);
		pWindow->m_aStatus[i] = pWindow->AddText({ 104, nY }, 168, EHA_Left);
		pWindow->m_aLocate[i] = pWindow->AddButton({ 276, nY }, 60, "Locate", [pThis, i]() {
			const SWorker* pWorker = pThis->m_pMap->GetStaff().GetWorker(pThis->m_aRowIDs[i]);
			if (pWorker) pThis->m_pMap->m_Renderer.LookAt({ IntVec((int)std::floor(pWorker->m_vPos.x), (int)std::floor(pWorker->m_vPos.y)) }, pWorker->m_nLevel);
		});
		pWindow->m_aFire[i] = pWindow->AddButton({ 340, nY }, 50, "Fire", [pThis, i]() { pThis->m_pMap->GetStaff().Fire(pThis->m_aRowIDs[i]); });
	}

	const int nInfo = 8 + s_nRows * g_nRowHeight + 6;
	pWindow->m_pCount = pWindow->AddText({ g_nMargin, nInfo }, 260, EHA_Left);
	pWindow->m_pUp = pWindow->AddButton({ 276, nInfo }, 55, "Up", [pThis]() { --pThis->m_nFirst; }); //Render keeps it between the limits
	pWindow->m_pDown = pWindow->AddButton({ 335, nInfo }, 55, "Down", [pThis]() { ++pThis->m_nFirst; });
	pWindow->m_pBroken = pWindow->AddText({ g_nMargin, nInfo + 20 }, 380, EHA_Left);
	const std::pair<EStaffJob, const char*> aJobs[] = { { EStaffJob::Mechanic, "Mechanic" }, { EStaffJob::Handyman, "Handyman" } };
	for (int i = 0; i < 2; ++i)
	{
		const EStaffJob eJob = aJobs[i].first;
		pWindow->AddButton({ g_nMargin + i * 192, nInfo + 46 }, 188, std::string("Hire: ") + aJobs[i].second + " - $" + std::to_string(CStaff::GetWage(eJob)) + " a month",
			[pThis, eJob]() { pThis->m_pMap->GetStaff().Hire(eJob); });
	}
	return pWindow;
}

PGuiText CStaffWindow::AddText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont("tahoma.ttf", g_nFontSize);
	pText->SetColor(g_TextColor);
	pText->SetAlign(eAlign, EVA_Center);
	pText->SetText(sText);
	pText->SetPosition(vPos);
	pText->SetSize({ nWidth, g_nButtonHeight });
	GetContent()->AddChild(pText);
	return pText;
}

PGuiButton CStaffWindow::AddButton(IntVec vPos, int nWidth, const std::string& sText, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetText(sText, "tahoma.ttf", g_nFontSize, g_TextColor);
	pButton->SetPosition(vPos);
	pButton->SetSize({ nWidth, g_nButtonHeight });
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	GetContent()->AddChild(pButton);
	return pButton;
}

void CStaffWindow::Render()
{
	const CStaff& Staff = m_pMap->GetStaff();
	std::vector<const SWorker*> aWorkers;
	for (const SWorker& Worker : Staff.GetWorkers())
	{
		if (!Worker.m_bFired) aWorkers.push_back(&Worker);
	}
	const int nCount = (int)aWorkers.size();
	const int nMaxFirst = (std::max)(0, nCount - s_nRows);
	m_nFirst = (std::max)(0, (std::min)(m_nFirst, nMaxFirst));
	m_pUp->SetVisible(nMaxFirst > 0);
	m_pDown->SetVisible(nMaxFirst > 0);
	m_pUp->SetEnabled(m_nFirst > 0);
	m_pDown->SetEnabled(m_nFirst < nMaxFirst);

	for (int i = 0; i < s_nRows; ++i)
	{
		const SWorker* pWorker = m_nFirst + i < nCount ? aWorkers[m_nFirst + i] : nullptr;
		m_aRowIDs[i] = pWorker ? pWorker->m_nID : 0;
		m_aNames[i]->SetText(pWorker ? pWorker->m_sName : "");
		m_aStatus[i]->SetText(pWorker ? Staff.GetStatus(*pWorker) : "");
		m_aLocate[i]->SetVisible(pWorker != nullptr);
		m_aFire[i]->SetVisible(pWorker != nullptr);
	}

	const int nHandymen = (int)std::count_if(aWorkers.begin(), aWorkers.end(), [](const SWorker* pWorker) { return pWorker->m_eJob == EStaffJob::Handyman; });
	const int nMechanics = nCount - nHandymen;
	std::string sCount;
	if (nMechanics > 0) sCount = std::to_string(nMechanics) + (nMechanics == 1 ? " mechanic, " : " mechanics, ");
	if (nHandymen > 0) sCount += std::to_string(nHandymen) + (nHandymen == 1 ? " handyman, " : " handymen, ");
	m_pCount->SetText(nCount == 0 ? "Nobody works here yet" : sCount + "$" + std::to_string(Staff.GetWages()) + " a month");
	int nBroken = 0;
	for (const auto& Item : m_pMap->GetPark().GetMachines())
	{
		if (Item.second.m_bBroken) ++nBroken;
	}
	const int nUnreachable = Staff.CountUnreachable();
	m_pBroken->SetText("Broken machines: " + std::to_string(nBroken) + (nUnreachable > 0 ? ", " + std::to_string(nUnreachable) + " with no path to it" : ""));

	CGuiWindow::Render();
}
