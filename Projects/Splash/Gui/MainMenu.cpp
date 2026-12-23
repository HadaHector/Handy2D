#include "MainMenu.h"
#include "SplashGame.h"

namespace
{
	const IntVec g_vButton = { 240,40 };
	const int g_nMargin = 10;
	const int g_nGap = 6;
	const int g_nTitleHeight = 90;
}

PMainMenu CMainMenu::Create()
{
	PMainMenu pMenu = PNEW(CMainMenu);

	pMenu->m_pShade = PNEW(CGuiImage);
	pMenu->m_pShade->SetImage("resources/gui/menu_shade.png");
	pMenu->AddChild(pMenu->m_pShade);

	pMenu->m_pTitle = PNEW(CGuiText);
	pMenu->m_pTitle->SetFont("tahomabd.ttf", 56);
	pMenu->m_pTitle->SetColor({ 255,255,255,255 });
	pMenu->m_pTitle->SetAlign(EHA_Center, EVA_Center);
	pMenu->m_pTitle->SetText("Splash Tycoon");
	pMenu->AddChild(pMenu->m_pTitle);

	pMenu->m_pPanel = PNEW(CGuiFrame);
	pMenu->m_pPanel->SetImage("resources/gui/window.png", 4);
	pMenu->AddChild(pMenu->m_pPanel);

	int nY = g_nMargin;
	auto AddButton = [&](const std::string& sText, void (CSplashGame::*OnClick)())
	{
		PGuiButton pButton = PNEW(CGuiButton);
		pButton->SetImage("resources/gui/button.png", 3);
		pButton->SetText(sText, "tahoma.ttf", 16, { 30,50,55,255 });
		pButton->SetPosition({ g_nMargin, nY });
		pButton->SetSize(g_vButton);
		pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
			Event.m_bPropagation = false;
			CSplashGame::GetInstance()->DoLater([OnClick]() { (CSplashGame::GetInstance()->*OnClick)(); });
		});
		pMenu->m_pPanel->AddChild(pButton);
		nY += g_vButton.y + g_nGap;
	};
	AddButton("Start new park", &CSplashGame::OpenLevelList);
	AddButton("Load park", &CSplashGame::OpenLoadWindow);
	AddButton("Scenario editor", &CSplashGame::OpenEditorList);
	AddButton("Exit", &CSplashGame::Quit);
	pMenu->m_pPanel->SetSize({ g_vButton.x + 2 * g_nMargin, nY - g_nGap + g_nMargin });
	return pMenu;
}

void CMainMenu::Render()
{
	const IntVec vScreen = m_pLayer->GetRect().GetSize();
	const IntVec vPanel = m_pPanel->GetSize();
	m_pShade->SetSize(vScreen);
	m_pPanel->SetPosition((vScreen - vPanel) / 2);
	m_pPanel->SetVisible(!CSplashGame::GetInstance()->IsMenuWindowOpen());
	m_pTitle->SetSize({ vScreen.x, g_nTitleHeight });
	m_pTitle->SetPosition({ 0, (std::max)(0, (vScreen.y - vPanel.y) / 4 - g_nTitleHeight / 2) });
	CGuiElement::Render();
}
