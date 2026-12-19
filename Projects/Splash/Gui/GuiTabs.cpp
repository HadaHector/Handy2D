#include "GuiTabs.h"

namespace
{
	const IntVec g_vTabSize = { 32,26 };
	const int g_nIconSize = 20;
	const int g_nOverlap = 2; //the active tab covers the edge of the page, so they look like one piece
}

IntVec CGuiTabs::GetFullSize(IntVec vPageSize)
{
	return vPageSize + IntVec(0, g_vTabSize.y);
}

PGuiTabs CGuiTabs::Create(IntVec vPageSize)
{
	PGuiTabs pTabs = PNEW(CGuiTabs);
	pTabs->SetSize(GetFullSize(vPageSize));

	pTabs->m_pBackground = PNEW(CGuiFrame);
	pTabs->m_pBackground->SetImage("resources/gui/tab_page.png", 3);
	pTabs->m_pBackground->SetPosition({ 0, g_vTabSize.y });
	pTabs->m_pBackground->SetSize(vPageSize);
	pTabs->AddChild(pTabs->m_pBackground);
	return pTabs;
}

PGuiElement CGuiTabs::AddTab(const std::string& sIcon)
{
	const int nIndex = (int)m_aTabs.size();

	STab Tab;
	Tab.m_pTab = std::make_shared<CTab>();
	Tab.m_pTab->SetImage("resources/gui/tab.png", 3);
	Tab.m_pTab->SetPosition({ 4 + nIndex * (g_vTabSize.x + 2), 0 });
	Tab.m_pTab->SetSize(g_vTabSize);
	Tab.m_pTab->AddClickEventListener([this, nIndex](SClickEvent& Event) {
		if (Event.m_nButton == MOUSE_LEFT) SetActive(nIndex);
		Event.m_bPropagation = false;
	});
	AddChild(Tab.m_pTab);

	PGuiImage pIcon = PNEW(CGuiImage);
	pIcon->SetClickable(false); //the click is for the tab
	pIcon->SetImage(sIcon);
	pIcon->SetSize({ g_nIconSize,g_nIconSize });
	pIcon->SetPosition((g_vTabSize - IntVec(g_nIconSize, g_nIconSize)) / 2);
	Tab.m_pTab->AddChild(pIcon);

	Tab.m_pPage = PNEW(CGuiElement);
	Tab.m_pPage->SetPosition({ 0, g_vTabSize.y });
	Tab.m_pPage->SetSize(m_pBackground->GetSize());
	AddChild(Tab.m_pPage);

	m_aTabs.push_back(Tab);
	SetActive(m_nActive < 0 ? 0 : m_nActive);
	return Tab.m_pPage;
}

void CGuiTabs::SetActive(int nTab)
{
	m_nActive = nTab;
	for (int i = 0; i < (int)m_aTabs.size(); ++i)
	{
		const bool bActive = i == nTab;
		m_aTabs[i].m_pTab->m_bActive = bActive;
		m_aTabs[i].m_pTab->SetSize(g_vTabSize + IntVec(0, bActive ? g_nOverlap : 0));
		m_aTabs[i].m_pPage->SetVisible(bActive);
	}
}

void CGuiTabs::CTab::Render()
{
	//the image has 3 frames next to each other: normal, hover, active
	enum { Normal, Hover, Active, FrameCount };
	const int nFrame = m_bActive ? Active : m_pLayer->IsHovered(this) ? Hover : Normal;
	if (std::shared_ptr<CTexture> pTexture = m_pSprite->GetTexture().lock())
	{
		const IntVec vFrame = { pTexture->GetSize().x / FrameCount, pTexture->GetSize().y };
		m_pSprite->SetSourceRect(IntRect(nFrame * vFrame.x, 0, vFrame.x, vFrame.y));
	}
	CGuiFrame::Render();
}
