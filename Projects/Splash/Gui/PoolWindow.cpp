#include "PoolWindow.h"
#include "Map/TiledMapRenderer.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const IntVec g_vPageSize = { 252,196 };
	const int g_nTabsTop = 4; //space between the title and the tabs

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
	pFrame->SetSize({ g_vPageSize.x - 16,128 });
	pPage->AddChild(pFrame);

	m_pPreview = std::make_shared<CGuiMapPreview>(m_pMap);
	m_pPreview->SetPosition({ 2,2 });
	m_pPreview->SetSize(pFrame->GetSize() - IntVec(4, 4));
	pFrame->AddChild(m_pPreview);

	m_pState = AddText(pPage, { 10,140 }, { 120,16 }, EHA_Left);
	m_pTiles = AddText(pPage, { 142,140 }, { 100,16 }, EHA_Right);

	m_pFillButton = PNEW(CGuiButton);
	m_pFillButton->SetImage("resources/gui/button.png", 3);
	m_pFillButton->SetPosition({ 10,162 });
	m_pFillButton->SetSize({ 80,26 });
	m_pFillButton->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		if (CPool* pPool = m_pMap->GetPool(m_nPoolID))
		{
			if (NeedsFilling(*pPool))
				pPool->StartFilling();
			else
				pPool->StartDraining();
		}
	});
	pPage->AddChild(m_pFillButton);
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
}

void CPoolWindow::Render()
{
	if (const CPool* pPool = m_pMap->GetPool(m_nPoolID))
	{
		const double fCapacity = m_pMap->GetPoolCapacity(*pPool);
		const double aValues[Row_Count] = { fCapacity > 0 ? pPool->GetWater()->m_fAmount / fCapacity : 0, pPool->GetWater()->m_fDirt };
		for (int i = 0; i < Row_Count; ++i)
		{
			m_aBars[i]->SetValue(aValues[i]);
			m_aPercents[i]->SetText(std::to_string((int)(m_aBars[i]->GetValue() * 100 + 0.5)) + "%");
		}

		m_pPreview->SetTiles(pPool->GetTiles(), pPool->m_nHeight);
		SetTitle(pPool->GetName());
		m_pState->SetText(GetStateText(pPool->GetState()));
		m_pTiles->SetText(std::to_string(pPool->GetTiles().size()) + " tiles");

		const std::string sFillText = NeedsFilling(*pPool) ? "Fill" : "Drain";
		if (sFillText != m_sFillText)
		{
			m_sFillText = sFillText;
			m_pFillButton->SetText(sFillText, g_sFont, g_nFontSize, g_TextColor);
		}
	}

	CGuiWindow::Render();
}
