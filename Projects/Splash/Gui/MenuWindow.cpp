#include "MenuWindow.h"
#include "SplashGame.h"

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 10;
	const int g_nLineHeight = 18;
	const int g_nButtonHeight = 30;
	const int g_nGap = 4;
	const int g_nRowHeight = 28;
	const int g_nSettingsWidth = 330;
	const int g_nValueWidth = 90;

	PGuiText AddText(const PGuiElement& pParent, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText)
	{
		PGuiText pText = PNEW(CGuiText);
		pText->SetFont(g_sFont, 12);
		pText->SetColor(g_TextColor);
		pText->SetAlign(eAlign, EVA_Center);
		pText->SetText(sText);
		pText->SetPosition(vPos);
		pText->SetSize(vSize);
		pParent->AddChild(pText);
		return pText;
	}

	void AddTextButton(const PGuiElement& pParent, IntVec vPos, IntVec vSize, const std::string& sText, std::function<void()> OnClick)
	{
		PGuiButton pButton = PNEW(CGuiButton);
		pButton->SetImage("resources/gui/button.png", 3);
		pButton->SetText(sText, g_sFont, 12, g_TextColor);
		pButton->SetPosition(vPos);
		pButton->SetSize(vSize);
		pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
			Event.m_bPropagation = false;
			OnClick();
		});
		pParent->AddChild(pButton);
	}

	std::function<void()> CloseAndDo(CGuiWindow* pWindow, const std::function<void()>& OnClick)
	{
		return [pWindow, OnClick]()
		{
			pWindow->Close();
			if (OnClick) CSplashGame::GetInstance()->DoLater(OnClick);
		};
	}
}

PGuiWindow CMenuWindow::Create(const std::string& sTitle, const std::vector<std::string>& aLines, const std::vector<SOption>& aOptions, int nWidth)
{
	std::shared_ptr<CMenuWindow> pWindow = PNEW(CMenuWindow);
	const int nTextHeight = aLines.empty() ? 0 : (int)aLines.size() * g_nLineHeight + g_nMargin;
	pWindow->Init(sTitle, { nWidth, nTextHeight + (int)aOptions.size() * (g_nButtonHeight + g_nGap) - g_nGap + 2 * g_nMargin });

	int nY = g_nMargin;
	for (const std::string& sLine : aLines)
	{
		AddText(pWindow->GetContent(), { g_nMargin, nY }, { nWidth - 2 * g_nMargin, g_nLineHeight }, EHA_Left, sLine);
		nY += g_nLineHeight;
	}
	if (!aLines.empty()) nY += g_nMargin;
	for (const SOption& Option : aOptions)
	{
		AddTextButton(pWindow->GetContent(), { g_nMargin, nY }, { nWidth - 2 * g_nMargin, g_nButtonHeight }, Option.m_sText, CloseAndDo(pWindow.get(), Option.m_OnClick));
		nY += g_nButtonHeight + g_nGap;
	}
	return pWindow;
}

PGuiWindow CSettingsWindow::Create(const std::string& sTitle, const std::vector<SRow>& aRows, const std::string& sButton, std::function<void()> OnClick)
{
	std::shared_ptr<CSettingsWindow> pWindow = PNEW(CSettingsWindow);
	pWindow->m_aRows = aRows;
	pWindow->Init(sTitle, { g_nSettingsWidth, 2 * g_nMargin + (int)aRows.size() * g_nRowHeight + (sButton.empty() ? 0 : g_nButtonHeight + g_nMargin) });

	int nY = g_nMargin;
	for (const SRow& Row : aRows)
	{
		const int nPlus = g_nSettingsWidth - g_nMargin - 24;
		const int nValue = nPlus - g_nValueWidth;
		AddText(pWindow->GetContent(), { g_nMargin, nY }, { nValue - 24 - 2 * g_nMargin, 24 }, EHA_Left, Row.m_sName);
		AddTextButton(pWindow->GetContent(), { nValue - 24, nY }, { 24,24 }, "-", [Row]() { Row.m_Change(-1); });
		pWindow->m_aValues.push_back(AddText(pWindow->GetContent(), { nValue, nY }, { g_nValueWidth, 24 }, EHA_Center, ""));
		AddTextButton(pWindow->GetContent(), { nPlus, nY }, { 24,24 }, "+", [Row]() { Row.m_Change(1); });
		nY += g_nRowHeight;
	}
	if (!sButton.empty())
	{
		AddTextButton(pWindow->GetContent(), { g_nMargin, nY + g_nMargin }, { g_nSettingsWidth - 2 * g_nMargin, g_nButtonHeight }, sButton, CloseAndDo(pWindow.get(), OnClick));
	}
	return pWindow;
}

void CSettingsWindow::Render()
{
	for (size_t i = 0; i < m_aRows.size(); ++i) m_aValues[i]->SetText(m_aRows[i].m_GetText());
	CGuiWindow::Render();
}
