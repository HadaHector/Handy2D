#include "PipeWindow.h"
#include "Map/TiledMap.h"

namespace
{
	const int g_nRowStep = 24;
	const int g_nTextStep = 18;
	const int g_nWidth = 250;
}

PToolWindow CPipeWindow::Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions)
{
	std::shared_ptr<CPipeWindow> pWindow = PNEW(CPipeWindow);
	pWindow->InitSettings(pWindow->InitOptions(pMap, sTitle, aOptions, { g_nWidth, 2 * g_nRowStep + 3 * g_nTextStep + 4 }));
	return pWindow;
}

void CPipeWindow::InitSettings(int nTop)
{
	m_pDeeper = AddSmallButton({ 8,nTop }, 52, "Deeper", [this]() { m_pMap->SetPipeDepth(m_pMap->GetPipeDepth() + 1); });
	m_pDepth = AddSmallText({ 62,nTop }, g_nWidth - 124, EHA_Center, "");
	m_pHigher = AddSmallButton({ g_nWidth - 60,nTop }, 52, "Higher", [this]() { m_pMap->SetPipeDepth(m_pMap->GetPipeDepth() - 1); });

	nTop += g_nRowStep;
	m_pStatus = AddSmallText({ 8,nTop }, g_nWidth - 16, EHA_Left, "");

	nTop += g_nRowStep;
	for (const char* sHint : { "Drag: finds the way between two places", "Shift + mouse up or down: other height", "Right click cancels, or removes a pipe" })
	{
		AddSmallText({ 8,nTop }, g_nWidth - 16, EHA_Left, sHint);
		nTop += g_nTextStep;
	}
}

void CPipeWindow::Render()
{
	const bool bActive = m_pMap->GetInteractionMode() == EInteraction_PipeBuild;
	const int nDepth = m_pMap->GetPipeDepth();
	m_pDeeper->SetEnabled(bActive);
	m_pHigher->SetEnabled(bActive);
	m_pDepth->SetText(nDepth == 0 ? "On the ground" : std::to_string(nDepth > 0 ? nDepth : -nDepth) + (nDepth > 0 ? " below ground" : " above ground"));

	const SPipeStatus& Status = m_pMap->GetPipeStatus();
	std::string sStatus;
	switch (Status.m_eResult)
	{
	case EPipeResult::Possible:
		sStatus = Status.m_nPieces == 0 ? "Continue or connect this pipe" : std::to_string(Status.m_nPieces) + (Status.m_nPieces == 1 ? " piece: $" : " pieces: $") + std::to_string(Status.m_nPrice);
		break;
	case EPipeResult::Blocked: sStatus = "There is no way for it"; break;
	case EPipeResult::NoMoney: sStatus = "Not enough money: $" + std::to_string(Status.m_nPrice); break;
	default: break;
	}
	m_pStatus->SetText(sStatus);

	CToolWindow::Render();
}
