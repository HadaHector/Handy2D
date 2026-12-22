#include "TerrainWindow.h"
#include "Map/TiledMap.h"

PToolWindow CTerrainWindow::Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions)
{
	std::shared_ptr<CTerrainWindow> pWindow = PNEW(CTerrainWindow);
	pWindow->InitSettings(pWindow->InitOptions(pMap, sTitle, aOptions, { 0,s_nRowHeight + 2 }));
	return pWindow;
}

void CTerrainWindow::InitSettings(int nTop)
{
	AddSmallText({ 8,nTop }, 36, EHA_Left, "Brush");
	m_pSmaller = AddSmallButton({ 46,nTop }, s_nRowHeight, "-", [this]() { m_pMap->SetBrushSize(m_pMap->GetBrushSize() - 1); });
	m_pSize = AddSmallText({ 70,nTop }, 32, EHA_Center, "");
	m_pLarger = AddSmallButton({ 104,nTop }, s_nRowHeight, "+", [this]() { m_pMap->SetBrushSize(m_pMap->GetBrushSize() + 1); });
	m_pSmooth = AddSmallButton({ 136,nTop }, 58, "Smooth", [this]() { m_pMap->SetLandSmooth(!m_pMap->IsLandSmooth()); });
}

void CTerrainWindow::Render()
{
	//the water tools don't use them
	const EInteractionMode eMode = m_pMap->GetInteractionMode();
	const bool bLand = eMode == EInteraction_LandMove;
	const bool bBrush = bLand || eMode == EInteraction_GroundPaint || eMode == EInteraction_LandOwn;
	const int nSize = m_pMap->GetBrushSize();

	m_pSize->SetText(std::to_string(nSize) + "x" + std::to_string(nSize));
	m_pSmaller->SetEnabled(bBrush && nSize > 1);
	m_pLarger->SetEnabled(bBrush && nSize < CTiledMap::s_nMaxBrushSize);
	m_pSmooth->SetEnabled(bLand);
	m_pSmooth->SetSelected(m_pMap->IsLandSmooth());

	CToolWindow::Render();
}
