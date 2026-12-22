#include "GuestWindow.h"
#include "Map/TiledMap.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const IntVec g_vPageSize = { 252,340 };
	const int g_nTabsTop = 4; //space between the title and the tabs

	std::string FormatTime(float fSeconds)
	{
		const int nSeconds = (int)fSeconds;
		char sTime[16];
		snprintf(sTime, sizeof(sTime), "%d:%02d", nSeconds / 60, nSeconds % 60);
		return sTime;
	}
}

PGuiWindow CGuestWindow::Create(CTiledMap* pMap, uint32_t nGuestID)
{
	std::shared_ptr<CGuestWindow> pWindow = PNEW(CGuestWindow);
	pWindow->m_pMap = pMap;
	pWindow->m_nGuestID = nGuestID;
	pWindow->Init("Guest " + std::to_string(nGuestID), CGuiTabs::GetFullSize(g_vPageSize) + IntVec(0, g_nTabsTop));

	//one tab for now, the later ones (like the things it carries) go next to it
	PGuiTabs pTabs = CGuiTabs::Create(g_vPageSize);
	pTabs->SetPosition({ 0,g_nTabsTop });
	pWindow->GetContent()->AddChild(pTabs);
	pWindow->InitOverview(pTabs->AddTab("resources/gui/tab_overview.png"));
	return pWindow;
}

PGuiText CGuestWindow::AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText)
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

PGuiButton CGuestWindow::AddButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetPosition(vPos);
	pButton->SetSize({ 80,26 });
	pButton->SetText(sText, g_sFont, g_nFontSize, g_TextColor);
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	pPage->AddChild(pButton);
	return pButton;
}

void CGuestWindow::InitOverview(const PGuiElement& pPage)
{
	//the picture follows the guest, clicking it moves the camera there
	PGuiFrame pFrame = PNEW(CGuiFrame);
	pFrame->SetImage("resources/gui/progress_back.png", 3);
	pFrame->SetPosition({ 8,8 });
	pFrame->SetSize({ g_vPageSize.x - 16,110 });
	pPage->AddChild(pFrame);

	m_pPreview = std::make_shared<CGuiMapPreview>(m_pMap);
	m_pPreview->SetPosition({ 2,2 });
	m_pPreview->SetSize(pFrame->GetSize() - IntVec(4, 4));
	pFrame->AddChild(m_pPreview);

	m_pStatus = AddText(pPage, { 10,122 }, { g_vPageSize.x - 20,16 }, EHA_Left);

	m_pThought = AddText(pPage, { 10,140 }, { g_vPageSize.x - 20,16 }, EHA_Left);

	const char* aBarNames[Bar_Count] = { "Mood", "Hunger", "Thirst", "Toilet" };
	const Color aColors[Bar_Count] = { { 90,180,80,255 },{ 215,130,60,255 },{ 60,160,230,255 },{ 170,150,60,255 } };
	for (int i = 0; i < Bar_Count; ++i)
	{
		const int nY = 162 + i * 18;
		AddText(pPage, { 10,nY }, { 60,14 }, EHA_Left, aBarNames[i]);
		m_aBars[i] = PNEW(CGuiProgressBar);
		m_aBars[i]->SetBarColor(aColors[i]);
		m_aBars[i]->SetPosition({ 72,nY });
		m_aBars[i]->SetSize({ 170,14 });
		pPage->AddChild(m_aBars[i]);
	}

	const char* aNames[Stat_Count] = { "Time in the park", "Money", "Spent", "Wears" };
	for (int i = 0; i < Stat_Count; ++i)
	{
		const int nY = 236 + i * 17;
		AddText(pPage, { 10,nY }, { 140,16 }, EHA_Left, aNames[i]);
		m_aStats[i] = AddText(pPage, { 152,nY }, { 90,16 }, EHA_Right);
	}

	AddButton(pPage, { 10,g_vPageSize.y - 34 }, "Locate", [this]() {
		SGuestInfo Info;
		if (m_pMap->GetGuests().GetInfo(m_nGuestID, Info))
		{
			m_pMap->m_Renderer.LookAt({ IntVec((int)std::floor(Info.m_vPos.x), (int)std::floor(Info.m_vPos.y)) }, Info.m_nLevel);
		}
	});
	m_pSendHome = AddButton(pPage, { 96,g_vPageSize.y - 34 }, "Send home", [this]() { m_pMap->GetGuests().SendHome(m_nGuestID); });
}

void CGuestWindow::Render()
{
	SGuestInfo Info;
	if (!m_bGone && m_pMap->GetGuests().GetInfo(m_nGuestID, Info))
	{
		m_pPreview->SetTiles({ IntVec((int)std::floor(Info.m_vPos.x), (int)std::floor(Info.m_vPos.y)) }, Info.m_nLevel);
		m_pStatus->SetText(Info.m_sStatus);
		m_aStats[Stat_Time]->SetText(FormatTime(Info.m_fTimeInPark));
		m_aStats[Stat_Money]->SetText(FormatMoney(Info.m_nMoney));
		m_aStats[Stat_Spent]->SetText(FormatMoney(Info.m_nSpent));
		m_aStats[Stat_Clothes]->SetText(Info.m_bSwimwear ? "Swimwear" : "Clothes");
		m_pThought->SetText(Info.m_sThought.empty() ? "" : "\"" + Info.m_sThought + "\"");
		const float aValues[Bar_Count] = { Info.m_fMood, Info.m_fHunger, Info.m_fThirst, Info.m_fToilet };
		for (int i = 0; i < Bar_Count; ++i) m_aBars[i]->SetValue(aValues[i]);
		m_pSendHome->SetVisible(!Info.m_bLeaving);
	}
	else if (!m_bGone)
	{
		//the last picture and stats stay
		m_bGone = true;
		m_pStatus->SetText("Left the park");
		m_pSendHome->SetVisible(false);
	}

	CGuiWindow::Render();
}
