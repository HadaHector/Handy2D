#include "RoadWindow.h"
#include "Map/TiledMapRenderer.h"

namespace
{
	const int g_nRowStep = 24;
	const int g_nWidth = 200;
	const int g_nLeft = 60; //where the buttons start, the names of the settings are before them
}

PToolWindow CRoadWindow::Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions)
{
	std::shared_ptr<CRoadWindow> pWindow = PNEW(CRoadWindow);
	pWindow->InitSettings(pWindow->InitOptions(pMap, sTitle, aOptions, { g_nWidth, 3 * g_nRowStep }));
	return pWindow;
}

void CRoadWindow::InitSettings(int nTop)
{
	AddSmallText({ 8,nTop }, g_nLeft - 8, EHA_Left, "Level");
	m_pLower = AddSmallButton({ g_nLeft,nTop }, s_nRowHeight, "-", [this]() { m_pMap->SetRoadLevel(m_pMap->GetRoadLevel() - 1); });
	m_pLevel = AddSmallText({ g_nLeft + 24,nTop }, 28, EHA_Center, "");
	m_pHigher = AddSmallButton({ g_nLeft + 54,nTop }, s_nRowHeight, "+", [this]() { m_pMap->SetRoadLevel(m_pMap->GetRoadLevel() + 1); });

	nTop += g_nRowStep;
	AddSmallText({ 8,nTop }, g_nLeft - 8, EHA_Left, "Slope");
	const char* aSlopes[3] = { "Down", "Flat", "Up" };
	for (int i = 0; i < 3; ++i)
	{
		m_aSlopes[i] = AddSmallButton({ g_nLeft + i * 45,nTop }, 43, aSlopes[i], [this, i]() { m_pMap->SetRoadSlope((ERoadSlope)i); });
	}

	nTop += g_nRowStep;
	AddSmallText({ 8,nTop }, g_nLeft - 8, EHA_Left, "Support");
	const char* aSupports[2] = { "Wooden", "Concrete" };
	for (int i = 0; i < 2; ++i)
	{
		m_aSupports.push_back(AddSmallButton({ g_nLeft + i * 67,nTop }, 66, aSupports[i], [this, i]() { m_pMap->SetSupportToBuild((uint8_t)i); }));
	}
}

void CRoadWindow::Render()
{
	//the roads on the ground use the supports too, they are visible when the ground is lowered
	const bool bRaised = m_pMap->GetInteractionMode() == EInteraction_RaisedRoadBuild;

	m_pLevel->SetText(std::to_string(m_pMap->GetRoadLevel()));
	m_pLower->SetEnabled(bRaised && m_pMap->GetRoadLevel() > 0);
	m_pHigher->SetEnabled(bRaised);
	for (int i = 0; i < 3; ++i)
	{
		m_aSlopes[i]->SetEnabled(bRaised);
		m_aSlopes[i]->SetSelected((int)m_pMap->GetRoadSlope() == i);
	}
	for (int i = 0; i < (int)m_aSupports.size(); ++i)
	{
		m_aSupports[i]->SetSelected(m_pMap->GetSupportToBuild() == i);
	}

	CToolWindow::Render();
}
