#include "FacilityWindow.h"
#include "Map/TiledMap.h"
#include "SplashGame.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const IntVec g_vPageSize = { 252,264 };
	const int g_nTabsTop = 4; //space between the title and the tabs
	const int g_nPriceStep = 50; //in cents
}

PGuiWindow CFacilityWindow::Create(CTiledMap* pMap, int nFacilityID)
{
	std::shared_ptr<CFacilityWindow> pWindow = PNEW(CFacilityWindow);
	pWindow->m_pMap = pMap;
	pWindow->m_nFacilityID = nFacilityID;
	pWindow->Init("", CGuiTabs::GetFullSize(g_vPageSize) + IntVec(0, g_nTabsTop));

	PGuiTabs pTabs = CGuiTabs::Create(g_vPageSize);
	pTabs->SetPosition({ 0,g_nTabsTop });
	pWindow->GetContent()->AddChild(pTabs);
	pWindow->InitOverview(pTabs->AddTab("resources/gui/tab_overview.png"));
	return pWindow;
}

PGuiText CFacilityWindow::AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText)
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

void CFacilityWindow::AddPriceButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, int nChange)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetText(sText, g_sFont, g_nFontSize, g_TextColor);
	pButton->SetPosition(vPos);
	pButton->SetSize({ 22,22 });
	pButton->AddClickEventListener([this, nChange](SClickEvent& Event) {
		Event.m_bPropagation = false;
		m_pMap->GetPark().ChangePrice(m_nFacilityID, nChange);
	});
	pPage->AddChild(pButton);
}

void CFacilityWindow::InitOverview(const PGuiElement& pPage)
{
	PGuiFrame pFrame = PNEW(CGuiFrame);
	pFrame->SetImage("resources/gui/progress_back.png", 3);
	pFrame->SetPosition({ 8,8 });
	pFrame->SetSize({ g_vPageSize.x - 16,110 });
	pPage->AddChild(pFrame);

	m_pPreview = std::make_shared<CGuiMapPreview>(m_pMap);
	m_pPreview->SetPosition({ 2,2 });
	m_pPreview->SetSize(pFrame->GetSize() - IntVec(4, 4));
	pFrame->AddChild(m_pPreview);

	const SFacility* pFacility = m_pMap->GetPark().GetFacility(m_nFacilityID);
	const bool bEntrance = pFacility && pFacility->GetInfo().m_eType == EFacilityType::Entrance;
	AddText(pPage, { 10,126 }, { 116,16 }, EHA_Left, bEntrance ? "Park entrance fee" : "Price");
	AddPriceButton(pPage, { 130,123 }, "-", -g_nPriceStep);
	m_pPrice = AddText(pPage, { 154,126 }, { 64,16 }, EHA_Center);
	AddPriceButton(pPage, { 220,123 }, "+", g_nPriceStep);

	const char* aNames[Stat_Count] = { "Guests now", "Guests so far", "Income", "Supplies for a guest" };
	for (int i = 0; i < Stat_Count; ++i)
	{
		const int nY = 152 + i * 18;
		AddText(pPage, { 10,nY }, { 140,16 }, EHA_Left, aNames[i]);
		m_aStats[i] = AddText(pPage, { 152,nY }, { 90,16 }, EHA_Right);
	}

	PGuiButton pDemolish = PNEW(CGuiButton);
	pDemolish->SetImage("resources/gui/button.png", 3);
	pDemolish->SetText("Demolish", g_sFont, g_nFontSize, g_TextColor);
	pDemolish->SetPosition({ 162,230 });
	pDemolish->SetSize({ 80,26 });
	pDemolish->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		CSplashGame::GetInstance()->AskDemolishFacility(m_nFacilityID);
	});
	pPage->AddChild(pDemolish);
}

void CFacilityWindow::Render()
{
	if (const SFacility* pFacility = m_pMap->GetPark().GetFacility(m_nFacilityID))
	{
		m_pPreview->SetTiles({ pFacility->m_vTile }, pFacility->m_nLevel);
		SetTitle(pFacility->m_sName);
		const int nPrice = m_pMap->GetPark().GetPrice(*pFacility);
		m_pPrice->SetText(nPrice == 0 ? "Free" : FormatMoney(nPrice));
		const bool bEntrance = pFacility->GetInfo().m_eType == EFacilityType::Entrance;
		m_aStats[Stat_Inside]->SetText(std::to_string(pFacility->m_nInside) + (bEntrance ? "" : " / " + std::to_string(pFacility->GetInfo().m_nCapacity)));
		m_aStats[Stat_Visitors]->SetText(std::to_string(pFacility->m_nVisitors));
		m_aStats[Stat_Income]->SetText(FormatMoney(pFacility->m_nIncome));
		m_aStats[Stat_Cost]->SetText(FormatMoney(pFacility->GetInfo().m_nCost));
	}

	CGuiWindow::Render();
}
