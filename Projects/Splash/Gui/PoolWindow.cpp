#include "PoolWindow.h"
#include "Map/TiledMap.h"
#include "Assets/Asset.h"
#include "SplashGame.h"
#include <cmath>

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const IntVec g_vPageSize = { 252,220 };
	const Color g_ProblemColor = { 200,40,30,255 };
	const int g_nTabsTop = 4; //space between the title and the tabs

	std::string GetDegrees(double fTemperature)
	{
		return std::to_string((int)std::floor(fTemperature + 0.5)) + " \xC2\xB0" "C";
	}

	const char* GetStateText(EPoolState eState)
	{
		switch (eState)
		{
		case EPoolState::Empty: return "Empty";
		case EPoolState::Filling: return "Filling";
		case EPoolState::Filled: return "Filled";
		case EPoolState::Draining: return "Draining";
		}
		return "";
	}
}

PGuiWindow CPoolWindow::Create(CTiledMap* pMap, int nPoolID)
{
	std::shared_ptr<CPoolWindow> pWindow = PNEW(CPoolWindow);
	pWindow->m_pMap = pMap;
	pWindow->m_nPoolID = nPoolID;
	pWindow->Init("", CGuiTabs::GetFullSize(g_vPageSize) + IntVec(0, g_nTabsTop));
	pWindow->InitContent();
	return pWindow;
}

bool CPoolWindow::NeedsFilling(const CPool& Pool)
{
	return Pool.GetState() == EPoolState::Empty || Pool.GetState() == EPoolState::Draining;
}

PGuiText CPoolWindow::AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont(g_sFont, g_nFontSize);
	pText->SetColor(g_TextColor);
	pText->SetAlign(eAlign, EVA_Center);
	pText->SetText(sText);
	pText->SetPosition(vPos);
	pText->SetSize(vSize);
	pPage->AddChild(pText);
	return pText;
}

void CPoolWindow::InitContent()
{
	PGuiTabs pTabs = CGuiTabs::Create(g_vPageSize);
	pTabs->SetPosition({ 0,g_nTabsTop });
	GetContent()->AddChild(pTabs);

	InitOverview(pTabs->AddTab("resources/gui/tab_overview.png"));
	InitWater(pTabs->AddTab("resources/gui/tab_water.png"));

}

void CPoolWindow::InitOverview(const PGuiElement& pPage)
{
	PGuiFrame pFrame = PNEW(CGuiFrame);
	pFrame->SetImage("resources/gui/progress_back.png", 3);
	pFrame->SetPosition({ 8,8 });
	pFrame->SetSize({ g_vPageSize.x - 16,116 });
	pPage->AddChild(pFrame);

	m_pPreview = std::make_shared<CGuiMapPreview>(m_pMap);
	m_pPreview->SetPosition({ 2,2 });
	m_pPreview->SetSize(pFrame->GetSize() - IntVec(4, 4));
	pFrame->AddChild(m_pPreview);

	m_pState = AddText(pPage, { 10,128 }, { 120,16 }, EHA_Left);
	m_pTiles = AddText(pPage, { 142,128 }, { 100,16 }, EHA_Right);
	m_pRating = AddText(pPage, { 10,146 }, { 120,16 }, EHA_Left);
	m_pScenery = AddText(pPage, { 142,146 }, { 100,16 }, EHA_Right);

	m_pFillButton = PNEW(CGuiButton);
	m_pFillButton->SetImage("resources/gui/button.png", 3);
	m_pFillButton->SetPosition({ 10,186 });
	m_pFillButton->SetSize({ 80,26 });
	m_pFillButton->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		if (CPool* pPool = m_pMap->GetPool(m_nPoolID))
		{
			if (!NeedsFilling(*pPool))
				pPool->StartDraining();
			else if (m_pMap->GetPoolProblem(*pPool) == EPoolProblem::None)
				pPool->StartFilling();
		}
	});
	pPage->AddChild(m_pFillButton);

	//starts and ends the building mode of this pool
	m_pBuildButton = PNEW(CGuiButton);
	m_pBuildButton->SetImage("resources/gui/button.png", 3);
	m_pBuildButton->SetText("Build", g_sFont, g_nFontSize, g_TextColor);
	m_pBuildButton->SetPosition({ 94,186 });
	m_pBuildButton->SetSize({ 80,26 });
	m_pBuildButton->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		const CPool* pPool = m_pMap->GetPool(m_nPoolID);
		if (m_pMap->GetEditedPool() == m_nPoolID) m_pMap->SetInteractionMode(EInteraction_Select);
		else if (pPool) m_pMap->EditPool(m_nPoolID, EPoolTool::Shallow);
	});
	pPage->AddChild(m_pBuildButton);

	PGuiButton pDemolish = PNEW(CGuiButton);
	pDemolish->SetImage("resources/gui/button.png", 3);
	pDemolish->SetText("Demolish", g_sFont, g_nFontSize, g_TextColor);
	pDemolish->SetPosition({ 178,186 });
	pDemolish->SetSize({ 64,26 });
	pDemolish->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		CSplashGame::GetInstance()->AskDemolishPool(m_nPoolID);
	});
	pPage->AddChild(pDemolish);

	m_pProblem = AddText(pPage, { 10,164 }, { 232,16 }, EHA_Left);
	m_pProblem->SetColor(g_ProblemColor);
}

void CPoolWindow::InitWater(const PGuiElement& pPage)
{
	const char* aNames[Row_Count] = { "Water", "Dirt" };
	const Color aColors[Row_Count] = { { 60,160,230,255 },{ 130,120,50,255 } };
	for (int i = 0; i < Row_Count; ++i)
	{
		const int nY = 12 + i * 24;
		AddText(pPage, { 10,nY }, { 50,16 }, EHA_Left, aNames[i]);
		m_aPercents[i] = AddText(pPage, { 202,nY }, { 40,16 }, EHA_Right);

		m_aBars[i] = PNEW(CGuiProgressBar);
		m_aBars[i]->SetBarColor(aColors[i]);
		m_aBars[i]->SetPosition({ 60,nY });
		m_aBars[i]->SetSize({ 140,16 });
		pPage->AddChild(m_aBars[i]);
	}

	AddText(pPage, { 10,68 }, { 130,16 }, EHA_Left, "Temperature");
	m_pTemperature = AddText(pPage, { 162,68 }, { 58,16 }, EHA_Center);
	AddText(pPage, { 10,92 }, { 130,16 }, EHA_Left, "Heat it to");
	AddPoolButton(pPage, { 140,89 }, "-", [](CPool& Pool) { Pool.SetTargetTemperature(Pool.GetTargetTemperature() - 1); });
	m_pTarget = AddText(pPage, { 162,92 }, { 58,16 }, EHA_Center);
	AddPoolButton(pPage, { 220,89 }, "+", [](CPool& Pool) { Pool.SetTargetTemperature(Pool.GetTargetTemperature() + 1); });
	AddText(pPage, { 10,116 }, { 130,16 }, EHA_Left, "Heaters");
	m_pHeaters = AddText(pPage, { 140,116 }, { 102,16 }, EHA_Center);
	AddText(pPage, { 10,140 }, { 130,16 }, EHA_Left, "Filters");
	m_pFilters = AddText(pPage, { 140,140 }, { 102,16 }, EHA_Center);
	AddText(pPage, { 10,164 }, { 130,16 }, EHA_Left, "Replace water");
	AddPoolButton(pPage, { 140,161 }, "-", [](CPool& Pool) { Pool.SetReplacement(Pool.GetReplacement() - 1); });
	m_pReplacement = AddText(pPage, { 162,164 }, { 58,16 }, EHA_Center);
	AddPoolButton(pPage, { 220,161 }, "+", [](CPool& Pool) { Pool.SetReplacement(Pool.GetReplacement() + 1); });
	m_pWeather = AddText(pPage, { 10,188 }, { 232,16 }, EHA_Left);
}

void CPoolWindow::AddPoolButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, std::function<void(CPool&)> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetText(sText, g_sFont, g_nFontSize, g_TextColor);
	pButton->SetPosition(vPos);
	pButton->SetSize({ 22,22 });
	pButton->AddClickEventListener([this, OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		if (CPool* pPool = m_pMap->GetPool(m_nPoolID)) OnClick(*pPool);
	});
	pPage->AddChild(pButton);
}

void CPoolWindow::Render()
{
	if (const CPool* pPool = m_pMap->GetPool(m_nPoolID))
	{
		m_pBuildButton->SetSelected(m_pMap->GetEditedPool() == m_nPoolID);

		const double fCapacity = m_pMap->GetPoolCapacity(*pPool);
		const double aValues[Row_Count] = { fCapacity > 0 ? pPool->GetWater()->m_fAmount / fCapacity : 0, pPool->GetWater()->m_fDirt };
		for (int i = 0; i < Row_Count; ++i)
		{
			m_aBars[i]->SetValue(aValues[i]);
			m_aPercents[i]->SetText(std::to_string((int)(m_aBars[i]->GetValue() * 100 + 0.5)) + "%");
		}

		m_pPreview->SetTiles(pPool->GetTiles(), pPool->m_nHeight);
		SetTitle(pPool->GetName());
		const bool bWater = pPool->GetWater()->m_fAmount > 0;
		const std::string sTemperature = bWater ? GetDegrees(pPool->GetWater()->m_fTemperature) : "";
		m_pState->SetText(GetStateText(pPool->GetState()) + (bWater ? ", " + sTemperature : ""));
		m_pTemperature->SetText(bWater ? sTemperature : "-");
		m_pTarget->SetText(GetDegrees(pPool->GetTargetTemperature()));
		int aHeaters[2] = {}, aFilters[2] = {}; //all of them, and the ones that work
		for (int i = 0; i < 2; ++i)
		{
			for (const CAsset* pDevice : m_pMap->GetPoolDevices(*pPool, i == 1))
			{
				if (pDevice->IsHeater()) ++aHeaters[i];
				if (pDevice->IsFilter()) ++aFilters[i];
			}
		}
		auto GetCount = [](const int* aCounts) { return std::to_string(aCounts[0]) + (aCounts[1] < aCounts[0] ? " (" + std::to_string(aCounts[0] - aCounts[1]) + " broken)" : ""); };
		m_pHeaters->SetText(GetCount(aHeaters));
		m_pFilters->SetText(GetCount(aFilters));
		m_pReplacement->SetText(pPool->GetReplacement() > 0 ? std::to_string(pPool->GetReplacement()) + " /s" : "Off");
		const CCalendar& Calendar = m_pMap->GetPark().GetCalendar();
		m_pWeather->SetText("Outside " + GetDegrees(Calendar.GetOutsideTemperature()) + ", tap water " + GetDegrees(Calendar.GetTapTemperature()));
		m_pTiles->SetText(std::to_string(pPool->GetTiles().size()) + " tiles");
		m_pRating->SetText("Rating " + std::to_string((int)std::floor(m_pMap->GetPoolRating(*pPool) + 0.5)));
		const int nScenery = (int)std::floor(m_pMap->GetPoolSceneryRating(*pPool) + 0.5);
		m_pScenery->SetText("Scenery " + std::string(nScenery > 0 ? "+" : "") + std::to_string(nScenery));

		const EPoolProblem eProblem = m_pMap->GetPoolProblem(*pPool);
		m_pProblem->SetText(eProblem == EPoolProblem::NoPump ? "No pump next to it" : eProblem == EPoolProblem::Broken ? "The pump is broken" : eProblem == EPoolProblem::NoWater ? "The pump gets no water" : "");
		m_pFillButton->SetEnabled(!NeedsFilling(*pPool) || eProblem == EPoolProblem::None);

		const std::string sFillText = NeedsFilling(*pPool) ? "Fill" : "Drain";
		if (sFillText != m_sFillText)
		{
			m_sFillText = sFillText;
			m_pFillButton->SetText(sFillText, g_sFont, g_nFontSize, g_TextColor);
		}
	}

	CGuiWindow::Render();
}
