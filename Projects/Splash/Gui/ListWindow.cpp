#include "ListWindow.h"
#include "SplashGame.h"
#include "IO/GameFiles.h"
#include <algorithm>

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nMargin = 8;
	const int g_nRowHeight = 24;
	const int g_nScrollWidth = 24;
	const int g_nInfoWidth = 120;
	const int g_nWidth = 420;
	const IntVec g_vButton = { 120,28 };
	const int g_nMaxName = 40; //letters
}

PGuiWindow CListWindow::Create(const SSettings& Settings)
{
	std::shared_ptr<CListWindow> pWindow = PNEW(CListWindow);
	CListWindow* pThis = pWindow.get(); //only a plain pointer: a shared one would keep the window alive forever
	pWindow->m_Settings = Settings;
	const int nListHeight = s_nRows * g_nRowHeight;
	const int nInputHeight = Settings.m_bNameInput ? 26 + g_nMargin : 0;
	pWindow->Init(Settings.m_sTitle, { g_nWidth, nListHeight + nInputHeight + g_vButton.y + 3 * g_nMargin });

	const int nRowWidth = g_nWidth - 2 * g_nMargin - g_nScrollWidth - 2;
	for (int i = 0; i < s_nRows; ++i)
	{
		pWindow->m_aRows[i] = pWindow->AddTextButton({ g_nMargin, g_nMargin + i * g_nRowHeight }, { nRowWidth, g_nRowHeight - 1 }, "", [pThis, i]() { pThis->Choose(pThis->m_nFirst + i); });
		auto AddText = [&](int nX, int nWidth, EHorizontalAlign eAlign)
		{
			PGuiText pText = PNEW(CGuiText);
			pText->SetFont(g_sFont, 12);
			pText->SetColor(g_TextColor);
			pText->SetAlign(eAlign, EVA_Center);
			pText->SetPosition({ nX, 0 });
			pText->SetSize({ nWidth, g_nRowHeight - 1 });
			pWindow->m_aRows[i]->AddChild(pText);
			return pText;
		};
		pWindow->m_aNames[i] = AddText(8, nRowWidth - g_nInfoWidth - 20, EHA_Left);
		pWindow->m_aInfos[i] = AddText(nRowWidth - g_nInfoWidth - 8, g_nInfoWidth, EHA_Right);
	}
	const int nScrollX = g_nWidth - g_nMargin - g_nScrollWidth;
	pWindow->m_pUp = pWindow->AddTextButton({ nScrollX, g_nMargin }, { g_nScrollWidth, g_nScrollWidth }, "", [pThis]() { pThis->Scroll(-1); });
	pWindow->m_pUp->SetIcon("resources/gui/icons/list_up.png", { 12,12 });
	pWindow->m_pDown = pWindow->AddTextButton({ nScrollX, g_nMargin + nListHeight - g_nScrollWidth - 1 }, { g_nScrollWidth, g_nScrollWidth }, "", [pThis]() { pThis->Scroll(1); });
	pWindow->m_pDown->SetIcon("resources/gui/icons/list_down.png", { 12,12 });

	int nY = nListHeight + 2 * g_nMargin;
	if (Settings.m_bNameInput)
	{
		pWindow->m_pName = PNEW(CGuiTextInput);
		pWindow->m_pName->SetImage("resources/gui/progress_back.png", 3);
		pWindow->m_pName->SetFont(g_sFont, 12, { 235,248,250,255 }); //the field is dark
		pWindow->m_pName->SetMaxLength(g_nMaxName);
		pWindow->m_pName->SetText(Settings.m_sName);
		pWindow->m_pName->SetPosition({ g_nMargin, nY });
		pWindow->m_pName->SetSize({ g_nWidth - 2 * g_nMargin, 26 });
		pWindow->m_pName->TakeFocus();
		//it comes while the window is drawn, it can't be closed there
		pWindow->m_pName->SetEnterListener([pThis]()
		{
			WGuiElement pWeak = pThis->shared_from_this();
			CSplashGame::GetInstance()->DoLater([pWeak]() { if (PGuiElement pElement = pWeak.lock()) std::static_pointer_cast<CListWindow>(pElement)->DoAction(); });
		});
		pWindow->GetContent()->AddChild(pWindow->m_pName);
		nY += nInputHeight;
	}

	pWindow->m_pAction = pWindow->AddTextButton({ g_nWidth - g_nMargin - g_vButton.x, nY }, g_vButton, Settings.m_sAction, [pThis]() { pThis->DoAction(); });
	if (!Settings.m_sExtra.empty())
	{
		pWindow->AddTextButton({ g_nMargin, nY }, g_vButton, Settings.m_sExtra, [pThis]()
		{
			const std::function<void()> OnExtra = pThis->m_Settings.m_OnExtra;
			pThis->Close();
			CSplashGame::GetInstance()->DoLater(OnExtra);
		});
	}
	if (!Settings.m_bNameInput && !Settings.m_aItems.empty()) pWindow->m_nChosen = 0;
	return pWindow;
}

PGuiButton CListWindow::AddTextButton(IntVec vPos, IntVec vSize, const std::string& sText, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	if (!sText.empty()) pButton->SetText(sText, g_sFont, 12, g_TextColor);
	pButton->SetPosition(vPos);
	pButton->SetSize(vSize);
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	GetContent()->AddChild(pButton);
	return pButton;
}

void CListWindow::Choose(int nItem)
{
	if (nItem < 0 || nItem >= (int)m_Settings.m_aItems.size()) return;
	m_nChosen = nItem;
	if (!m_pName) return;
	m_pName->SetText(m_Settings.m_aItems[nItem].m_sName);
	m_pName->TakeFocus();
}

std::string CListWindow::GetValue(bool& bValid) const
{
	if (m_pName)
	{
		const std::string sName = GameFiles::CleanName(m_pName->GetText());
		bValid = !sName.empty();
		return sName;
	}
	bValid = m_nChosen >= 0;
	return bValid ? m_Settings.m_aItems[m_nChosen].m_sValue : std::string();
}

void CListWindow::DoAction()
{
	bool bValid;
	const std::string sValue = GetValue(bValid);
	if (!bValid || !IsOpen()) return;
	const std::function<void(const std::string&)> OnAction = m_Settings.m_OnAction;
	Close();
	CSplashGame::GetInstance()->DoLater([OnAction, sValue]() { OnAction(sValue); });
}

void CListWindow::Scroll(int nRows)
{
	m_nFirst = (std::max)(0, (std::min)(m_nFirst + nRows, (int)m_Settings.m_aItems.size() - s_nRows));
}

void CListWindow::Render()
{
	const int nItems = (int)m_Settings.m_aItems.size();
	const IntVec vMouse = Input::GetMousePos() - GetScreenPosition();
	if (Input::GetMouseWheel() != 0 && vMouse.x >= 0 && vMouse.y >= 0 && vMouse.x < m_vSize.x && vMouse.y < m_vSize.y) Scroll(Input::GetMouseWheel() > 0 ? -3 : 3);

	for (int i = 0; i < s_nRows; ++i)
	{
		const int nItem = m_nFirst + i;
		const bool bUsed = nItem < nItems;
		const bool bEmptyText = nItems == 0 && i == 0;
		m_aRows[i]->SetVisible(bUsed || bEmptyText);
		m_aRows[i]->SetEnabled(bUsed);
		m_aRows[i]->SetSelected(bUsed && nItem == m_nChosen && !m_pName);
		m_aNames[i]->SetText(bUsed ? m_Settings.m_aItems[nItem].m_sName : bEmptyText ? m_Settings.m_sEmpty : "");
		m_aInfos[i]->SetText(bUsed ? m_Settings.m_aItems[nItem].m_sInfo : "");
	}
	m_pUp->SetVisible(nItems > s_nRows);
	m_pDown->SetVisible(nItems > s_nRows);
	m_pUp->SetEnabled(m_nFirst > 0);
	m_pDown->SetEnabled(m_nFirst + s_nRows < nItems);

	bool bValid;
	GetValue(bValid);
	m_pAction->SetEnabled(bValid);

	CGuiWindow::Render();
}
