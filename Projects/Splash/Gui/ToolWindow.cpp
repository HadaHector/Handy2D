#include "ToolWindow.h"
#include "Map/TiledMap.h"
#include "PoolBuildWindow.h"
#include <algorithm>

namespace
{
	const char* g_sFont = "tahoma.ttf";
	const int g_nFontSize = 12;
	const Color g_TextColor = { 30,50,55,255 };
	const int g_nButtonSize = 36;
	const int g_nGap = 2;
	const int g_nMargin = 6;
	const int g_nColumns = 7;
	const int g_nNameHeight = 18;
	const int g_nMinWidth = 150; //the title needs some place
}

PToolWindow CToolWindow::Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions)
{
	PToolWindow pWindow = PNEW(CToolWindow);
	pWindow->InitOptions(pMap, sTitle, aOptions);
	return pWindow;
}

int CToolWindow::InitOptions(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions, IntVec vExtra)
{
	const int nOptions = (int)aOptions.size();
	const int nColumns = (std::min)(nOptions, g_nColumns);
	const int nRows = (nOptions + g_nColumns - 1) / g_nColumns;
	const int nStep = g_nButtonSize + g_nGap;
	const IntVec vSize = { (std::max)((std::max)(g_nMinWidth, vExtra.x), 2 * g_nMargin + nColumns * nStep - g_nGap), 2 * g_nMargin + nRows * nStep + g_nNameHeight + vExtra.y };

	m_pMap = pMap;
	m_aOptions = aOptions;
	Init(sTitle, vSize);

	for (int i = 0; i < nOptions; ++i)
	{
		PGuiButton pButton = PNEW(CGuiButton);
		pButton->SetImage("resources/gui/button.png", 3);
		pButton->SetIcon(aOptions[i].m_sIcon, { 26,26 });
		pButton->SetPosition({ g_nMargin + i % g_nColumns * nStep, g_nMargin + i / g_nColumns * nStep });
		pButton->SetSize({ g_nButtonSize,g_nButtonSize });
		pButton->AddClickEventListener([this, i](SClickEvent& Event) {
			Event.m_bPropagation = false;
			SelectOption(i);
		});
		GetContent()->AddChild(pButton);
		m_aButtons.push_back(pButton);
	}

	m_pName = PNEW(CGuiText);
	m_pName->SetFont(g_sFont, g_nFontSize);
	m_pName->SetColor(g_TextColor);
	m_pName->SetAlign(EHA_Left, EVA_Center);
	m_pName->SetPosition({ g_nMargin + 2, g_nMargin + nRows * nStep });
	m_pName->SetSize({ vSize.x - 2 * g_nMargin - 4, g_nNameHeight });
	GetContent()->AddChild(m_pName);
	return 2 * g_nMargin + nRows * nStep + g_nNameHeight;
}

void CToolWindow::AddTurnButton()
{
	const int nStep = g_nButtonSize + g_nGap;
	const int nRow = ((int)m_aOptions.size() - 1) / g_nColumns;
	m_pTurn = PNEW(CGuiButton);
	m_pTurn->SetImage("resources/gui/button.png", 3);
	m_pTurn->SetIcon("resources/gui/icons/turn_building.png", { 26,26 });
	m_pTurn->SetPosition({ g_nMargin + (g_nColumns - 1) * nStep, g_nMargin + nRow * nStep });
	m_pTurn->SetSize({ g_nButtonSize,g_nButtonSize });
	m_pTurn->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		m_pMap->TurnBuilding();
	});
	GetContent()->AddChild(m_pTurn);
}

PGuiButton CToolWindow::AddSmallButton(IntVec vPos, int nWidth, const std::string& sText, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetText(sText, g_sFont, g_nFontSize, g_TextColor);
	pButton->SetPosition(vPos);
	pButton->SetSize({ nWidth,s_nRowHeight });
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	GetContent()->AddChild(pButton);
	return pButton;
}

PGuiText CToolWindow::AddSmallText(IntVec vPos, int nWidth, EHorizontalAlign eAlign, const std::string& sText)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont(g_sFont, g_nFontSize);
	pText->SetColor(g_TextColor);
	pText->SetAlign(eAlign, EVA_Center);
	pText->SetText(sText);
	pText->SetPosition(vPos);
	pText->SetSize({ nWidth,s_nRowHeight });
	GetContent()->AddChild(pText);
	return pText;
}

void CToolWindow::SelectOption(int nOption)
{
	if (nOption < 0 || nOption >= (int)m_aOptions.size()) return;
	if (m_aOptions[nOption].m_bEditorOnly && !m_pMap->IsEditing()) return;
	m_nSelected = nOption;
	m_aOptions[nOption].m_Select();
}

void CToolWindow::Close()
{
	//the tools of a pool belong to its own window
	if (m_pMap->GetEditedPool() == 0) m_pMap->SetInteractionMode(EInteraction_Select);
	m_nSelected = -1;
	CGuiWindow::Close();
}

void CToolWindow::Render()
{
	//Escape puts the tool away, but the window stays open
	if (m_pMap->GetInteractionMode() == EInteraction_Select || m_pMap->GetEditedPool() != 0) m_nSelected = -1;

	for (int i = 0; i < (int)m_aButtons.size(); ++i)
	{
		m_aButtons[i]->SetSelected(i == m_nSelected);
		m_aButtons[i]->SetVisible(!m_aOptions[i].m_bEditorOnly || m_pMap->IsEditing());
	}
	const std::string sStatus = m_pMap->GetInteractionMode() == EInteraction_PoolBuild ? CPoolBuildWindow::GetStatusText(*m_pMap) : "";
	m_pName->SetText(m_nSelected < 0 ? "Nothing selected" : !sStatus.empty() ? sStatus : m_aOptions[m_nSelected].m_sName);
	if (m_pTurn)
	{
		m_pTurn->SetVisible(m_pMap->CanTurnBuilding());
		if (m_pMap->CanTurnBuilding() && m_pLayer->IsHovered(m_pTurn.get())) m_pName->SetText("Turn the building (R)");
	}

	CGuiWindow::Render();
}
