#include "DebugWindow.h"
#include "Map/TiledMap.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 10;
	const int g_nRowHeight = 28;
	const int g_nTextWidth = 150;
	const IntVec g_vButtonSize = { 64,24 };
	const int g_nGap = 4;
	const int g_nButtons = 3; //the most in a row, the window is wide enough for these
}

PGuiWindow CDebugWindow::Create(CTiledMap* pMap)
{
	std::shared_ptr<CDebugWindow> pWindow = PNEW(CDebugWindow);
	auto AddGuests = [pMap](int nCount) { return [pMap, nCount]() { pMap->AddGuests(nCount); }; };
	auto SetNeed = [pMap](EFacilityType eType) { return [pMap, eType]() { pMap->GetGuests().SetNeed(eType); }; };
	auto AddMoney = [pMap](int nDollars) { return [pMap, nDollars]() { pMap->GetPark().SetMoney(pMap->GetPark().GetMoney() + nDollars * 100ll); }; };
	pWindow->m_aRows = {
		{ [pMap]() { return "Guests: " + std::to_string(pMap->GetGuests().GetCount()); },
			{ { "+10", AddGuests(10) }, { "+50", AddGuests(50) }, { "+200", AddGuests(200) } } },
		{ []() { return std::string("Make all guests"); },
			{ { "Hungry", SetNeed(EFacilityType::Food) }, { "Thirsty", SetNeed(EFacilityType::Drink) }, { "Need WC", SetNeed(EFacilityType::Toilet) } } },
		{ [pMap]() { return "Trash on the ground: " + std::to_string(pMap->GetPark().GetLitter().size()); },
			{ { "Clear", [pMap]() { pMap->GetPark().GetLitter().clear(); } } } },
		{ []() { return std::string("Money"); },
			{ { "+$1000", AddMoney(1000) }, { "+$10000", AddMoney(10000) } } }
	};

	pWindow->Init("Debug", { 2 * g_nMargin + g_nTextWidth + g_nButtons * (g_vButtonSize.x + g_nGap), 2 * g_nMargin + (int)pWindow->m_aRows.size() * g_nRowHeight - g_nGap });
	int nY = g_nMargin;
	for (const SRow& Row : pWindow->m_aRows)
	{
		PGuiText pText = PNEW(CGuiText);
		pText->SetFont(g_sFont, g_nFontSize);
		pText->SetColor(g_TextColor);
		pText->SetAlign(EHA_Left, EVA_Center);
		pText->SetPosition({ g_nMargin, nY });
		pText->SetSize({ g_nTextWidth, g_vButtonSize.y });
		pWindow->GetContent()->AddChild(pText);
		pWindow->m_aTexts.push_back(pText);

		int nX = g_nMargin + g_nTextWidth + g_nGap;
		for (const SButton& Button : Row.m_aButtons)
		{
			PGuiButton pButton = PNEW(CGuiButton);
			pButton->SetImage("resources/gui/button.png", 3);
			pButton->SetText(Button.m_sText, g_sFont, g_nFontSize, g_TextColor);
			pButton->SetPosition({ nX, nY });
			pButton->SetSize(g_vButtonSize);
			const std::function<void()> OnClick = Button.m_OnClick;
			pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
				Event.m_bPropagation = false;
				OnClick();
			});
			pWindow->GetContent()->AddChild(pButton);
			nX += g_vButtonSize.x + g_nGap;
		}
		nY += g_nRowHeight;
	}
	return pWindow;
}

void CDebugWindow::Render()
{
	for (size_t i = 0; i < m_aRows.size(); ++i) m_aTexts[i]->SetText(m_aRows[i].m_GetText());
	CGuiWindow::Render();
}
