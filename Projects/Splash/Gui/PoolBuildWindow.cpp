#include "PoolBuildWindow.h"
#include "Map/TiledMap.h"
#include "Assets/Asset.h"
#include "Assets/PoolAsset.h"
#include "Assets/RoadAsset.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 6;
	const int g_nGap = 2;
	const int g_nSeparator = 8;
	const IntVec g_vButton = { 68,60 };
	const int g_nTextWidth = 236;
	const int g_nDoneWidth = 38;
	const int g_nToolsWidth = 3 * (g_vButton.x + g_nGap);
	const int g_nPartsX = g_nMargin + g_nToolsWidth + g_nSeparator;
	const int g_nShowerX = g_nPartsX + 3 * (g_vButton.x + g_nGap); //it is with the parts, the machines are after it
	const int g_nDevicesX = g_nShowerX + g_vButton.x + g_nGap + g_nSeparator;
	const int g_nTextX = g_nDevicesX + g_nToolsWidth + g_nSeparator;
	const IntVec g_vSize = { g_nTextX + g_nTextWidth + g_nDoneWidth + g_nMargin, g_vButton.y + 2 * g_nMargin };

	struct STool
	{
		const char* m_sName;
		const char* m_sIcon;
	};
	const STool g_aTools[] = { //in the order of EPoolTool
		{ "Shallow", "resources/gui/icons/pool_shallow.png" },
		{ "Deep", "resources/gui/icons/pool_deep.png" },
		{ "Remove", "resources/gui/icons/pool_remove.png" }
	};
	const STool g_aParts[] = { //from EPoolTool::Ladder
		{ "Ladder", "resources/gui/icons/pool_ladder.png" },
		{ "Stairs", "resources/gui/icons/pool_stairs.png" },
		{ "Foot-washing pool", "resources/gui/icons/pool_footbath.png" }
	};
	const IntVec g_vToolIcon = { 64,56 };
	EPoolTool GetPartTool(int i) { return (EPoolTool)((int)EPoolTool::Ladder + i); }

	struct SDevice
	{
		const char* m_sName;
		const char* m_sAsset;
		const char* m_sImage; //the same as on the map
		int m_nImageY; //on the button, the upper part of these images is empty
	};
	const SDevice g_aDevices[] = { //the shower is the first
		{ "Shower", "shower", "resources/facilities/shower.png", -9 },
		{ "Pump", "pump", "resources/facilities/pump.png", -16 },
		{ "Heater", "heater", "resources/facilities/heater.png", -16 },
		{ "Filter", "filter", "resources/facilities/filter.png", -16 }
	};
	const IntVec g_vDeviceImage = { 64,72 };

	int GetDeviceX(int i) { return i == 0 ? g_nShowerX : g_nDevicesX + (i - 1) * (g_vButton.x + g_nGap); }
	const CAsset* GetDevice(int i) { return CDataStore::GetInstance().Get<CAsset>(g_aDevices[i].m_sAsset); }
}

PGuiWindow CPoolBuildWindow::Create(CTiledMap* pMap)
{
	std::shared_ptr<CPoolBuildWindow> pWindow = PNEW(CPoolBuildWindow);
	pWindow->m_pMap = pMap;
	pWindow->Init("", g_vSize);

	for (int i = 0; i < s_nTools; ++i)
	{
		pWindow->m_aTools[i] = pWindow->AddButton(g_nMargin + i * (g_vButton.x + g_nGap), g_vButton.x, [pMap, i]() { pMap->EditPool(pMap->GetEditedPool(), (EPoolTool)i); });
		pWindow->m_aTools[i]->SetIcon(g_aTools[i].m_sIcon, g_vToolIcon);
	}
	pWindow->AddSeparator(g_nPartsX - g_nSeparator);
	for (int i = 0; i < s_nParts; ++i)
	{
		pWindow->m_aParts[i] = pWindow->AddButton(g_nPartsX + i * (g_vButton.x + g_nGap), g_vButton.x, [pMap, i]() { pMap->EditPool(pMap->GetEditedPool(), GetPartTool(i)); });
		pWindow->m_aParts[i]->SetIcon(g_aParts[i].m_sIcon, g_vToolIcon);
	}
	pWindow->AddSeparator(g_nDevicesX - g_nSeparator);
	for (int i = 0; i < s_nDevices; ++i)
	{
		pWindow->m_aDevices[i] = pWindow->AddButton(GetDeviceX(i), g_vButton.x, [pMap, i]() { pMap->BuildPoolDevice(GetDevice(i)); });
		PGuiImage pImage = PNEW(CGuiImage);
		pImage->SetClickable(false); //the click is for the button
		pImage->SetImage(g_aDevices[i].m_sImage);
		pImage->SetSize(g_vDeviceImage);
		pWindow->m_aDevices[i]->AddChild(pImage);
		pWindow->m_aDeviceImages[i] = pImage;
	}
	pWindow->AddSeparator(g_nTextX - g_nSeparator);
	pWindow->m_pStatus = pWindow->AddText(18);
	pWindow->m_pHint = pWindow->AddText(38);
	PGuiButton pDone = pWindow->AddButton(g_vSize.x - g_nMargin - g_nDoneWidth, g_nDoneWidth, [pMap]() { pMap->SetInteractionMode(EInteraction_Select); });
	pDone->SetIcon("resources/gui/icons/done.png", { 26,26 });
	return pWindow;
}

PGuiButton CPoolBuildWindow::AddButton(int nX, int nWidth, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetPosition({ nX, g_nMargin });
	pButton->SetSize({ nWidth, g_vButton.y });
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	GetContent()->AddChild(pButton);
	return pButton;
}

void CPoolBuildWindow::AddSeparator(int nX)
{
	PGuiImage pSeparator = PNEW(CGuiImage);
	pSeparator->SetImage("resources/gui/toolbar_separator.png");
	pSeparator->SetPosition({ nX + 2, g_nMargin + 2 });
	pSeparator->SetSize({ 2, g_vButton.y - 4 });
	GetContent()->AddChild(pSeparator);
}

PGuiText CPoolBuildWindow::AddText(int nY)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont(g_sFont, g_nFontSize);
	pText->SetColor(g_TextColor);
	pText->SetAlign(EHA_Left, EVA_Center);
	pText->SetPosition({ g_nTextX, nY });
	pText->SetSize({ g_nTextWidth, 16 });
	GetContent()->AddChild(pText);
	return pText;
}

void CPoolBuildWindow::Close()
{
	//leaving the mode closes the window
	if (m_pMap->GetEditedPool() != 0) m_pMap->SetInteractionMode(EInteraction_Select);
	else CGuiWindow::Close();
}

std::string CPoolBuildWindow::GetStatusText(const CTiledMap& Map)
{
	const SPoolStatus& Status = Map.GetPoolStatus();
	const std::string sPrice = "$" + std::to_string(Status.m_nPrice);
	const std::string sTiles = std::to_string(Status.m_nTiles) + (Status.m_nTiles == 1 ? " tile" : " tiles");
	std::string sRemoved; //besides the tiles
	auto AddRemoved = [&](int nCount, const char* sOne, const char* sMore)
	{
		if (nCount > 0) sRemoved += (sRemoved.empty() ? "" : ", ") + std::to_string(nCount) + (nCount == 1 ? sOne : sMore);
	};
	AddRemoved(Status.m_nLadders, " ladder", " ladders");
	AddRemoved(Status.m_nStairs, " stairs", " stairs");
	AddRemoved(Status.m_nFootBaths, " foot-washing pool", " foot-washing pools");
	AddRemoved(Status.m_nShowers, " shower", " showers");
	AddRemoved(Status.m_nMachines, " machine", " machines");
	switch (Status.m_eResult)
	{
	case EPoolResult::Possible:
		if (Map.GetEditedPool() != 0 && Map.GetPoolTool() >= EPoolTool::Device) return ""; //the window shows what it is
		if (!sRemoved.empty()) return (Status.m_nTiles > 0 ? sTiles + ", " : "") + sRemoved + ": " + sPrice;
		return Status.m_nTiles == 0 ? "Changes the depth" : sTiles + ": " + sPrice;
	case EPoolResult::Blocked: return "It can't be there";
	case EPoolResult::Apart: return "The pool would fall apart";
	case EPoolResult::NoMoney: return "Not enough money: " + sPrice;
	default: return "";
	}
}

std::string CPoolBuildWindow::GetToolText(int nTool) const
{
	const CPool* pPool = m_pMap->GetPool(m_pMap->GetEditedPool());
	const CPoolAsset* pAsset = pPool ? m_pMap->GetPoolAsset(*pPool) : nullptr;
	if (!pAsset) return g_aTools[nTool].m_sName;
	const int nPrice = (EPoolTool)nTool == EPoolTool::Remove ? pAsset->GetDestroyPrice() : pAsset->GetBuildPrice();
	return std::string(g_aTools[nTool].m_sName) + " - $" + std::to_string(nPrice) + " a tile";
}

std::string CPoolBuildWindow::GetPartText(int nPart) const
{
	const CPool* pPool = m_pMap->GetPool(m_pMap->GetEditedPool());
	const CPoolAsset* pAsset = pPool ? m_pMap->GetPoolAsset(*pPool) : nullptr;
	const CRoadAsset* pFootBath = CDataStore::GetInstance().Get<CRoadAsset>("footbath");
	if (!pAsset || !pFootBath) return g_aParts[nPart].m_sName;
	const EPoolTool eTool = GetPartTool(nPart);
	const int nPrice = eTool == EPoolTool::Ladder ? pAsset->GetLadder().m_nBuildPrice : eTool == EPoolTool::Stairs ? pAsset->GetStairs().m_nBuildPrice : pFootBath->GetBuildPrice();
	return std::string(g_aParts[nPart].m_sName) + " - $" + std::to_string(nPrice);
}

std::string CPoolBuildWindow::GetDeviceText(int nDevice) const
{
	const CAsset* pDevice = GetDevice(nDevice);
	std::string sText = g_aDevices[nDevice].m_sName;
	if (!pDevice) return sText;
	sText += " - $" + std::to_string(pDevice->GetBuildPrice());
	if (pDevice->GetMonthlyCost() > 0) sText += ", $" + std::to_string(pDevice->GetMonthlyCost()) + " a month";
	return sText;
}

void CPoolBuildWindow::Render()
{
	const CPool* pPool = m_pMap->GetPool(m_pMap->GetEditedPool());
	if (pPool) SetTitle("Building " + pPool->GetName());
	const bool bTiles = pPool && pPool->CanChangeTiles();
	const CAsset* pSelected = m_pMap->GetPoolDeviceToBuild();
	const std::string sStatus = GetStatusText(*m_pMap);

	//the selected tool and what it would do now, or the one under the mouse
	std::string sText, sHovered;
	std::string sHint = bTiles ? "Drag for more, right click cancels" : "Drain the pool to change its tiles";
	for (int i = 0; i < s_nTools; ++i)
	{
		const bool bEnabled = bTiles || (EPoolTool)i == EPoolTool::Remove; //that is for the machines too
		const bool bSelected = bEnabled && (int)m_pMap->GetPoolTool() == i;
		m_aTools[i]->SetEnabled(bEnabled);
		m_aTools[i]->SetSelected(bSelected);
		if (bSelected) sText = sStatus.empty() ? GetToolText(i) : std::string(g_aTools[i].m_sName) + " - " + sStatus;
		if (bSelected && !bTiles) sHint = "Drain the pool to remove its tiles too";
		if (m_pLayer->IsHovered(m_aTools[i].get())) sHovered = GetToolText(i);
	}
	for (int i = 0; i < s_nParts; ++i)
	{
		const bool bEnabled = bTiles || GetPartTool(i) != EPoolTool::Stairs;
		const bool bSelected = bEnabled && m_pMap->GetPoolTool() == GetPartTool(i);
		m_aParts[i]->SetEnabled(bEnabled);
		m_aParts[i]->SetSelected(bSelected);
		if (bSelected) sText = sStatus.empty() ? GetPartText(i) : std::string(g_aParts[i].m_sName) + " - " + sStatus;
		if (bSelected) sHint = GetPartTool(i) == EPoolTool::Ladder ? "Place it on the edge of the pool" : GetPartTool(i) == EPoolTool::FootBath ? "Place it on a tile next to the pool" : "Place them on a shallow edge of the pool";
		if (m_pLayer->IsHovered(m_aParts[i].get())) sHovered = GetPartText(i);
	}
	if (pSelected) sHint = pSelected->IsFacility() ? "Place it on a path near the pool" : "Place it next to the pool";
	for (int i = 0; i < s_nDevices; ++i)
	{
		const bool bSelected = pSelected && GetDevice(i) == pSelected;
		m_aDevices[i]->SetSelected(bSelected);
		m_aDeviceImages[i]->SetPosition(IntVec(2, g_aDevices[i].m_nImageY) + (bSelected ? IntVec(1, 1) : IntVec(0, 0))); //it moves with the pressed button
		if (bSelected) sText = sStatus.empty() ? GetDeviceText(i) : std::string(g_aDevices[i].m_sName) + " - " + sStatus;
		if (m_pLayer->IsHovered(m_aDevices[i].get())) sHovered = GetDeviceText(i);
	}
	m_pStatus->SetText(sHovered.empty() ? sText : sHovered);
	m_pHint->SetText(sHint);

	CGuiWindow::Render();
}
