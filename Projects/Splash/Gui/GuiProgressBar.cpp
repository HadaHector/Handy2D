#include "GuiProgressBar.h"
#include <algorithm>

namespace
{
	const int g_nInset = 2; //the edge of the background around the bar
}

CGuiProgressBar::CGuiProgressBar()
{
	SetImage("resources/gui/progress_back.png", 3);
	m_pBar = PNEW(CGuiFrame);
	m_pBar->SetImage("resources/gui/progress_bar.png", 2);
	m_pBar->SetPosition({ g_nInset, g_nInset });
}

void CGuiProgressBar::SetValue(double fValue)
{
	m_fValue = (std::max)(0.0, (std::min)(fValue, 1.0));
}

void CGuiProgressBar::Render()
{
	if (m_aChildren.empty()) AddChild(m_pBar); //not possible in the constructor

	const int nWidth = (int)((m_vSize.x - 2 * g_nInset) * m_fValue + 0.5);
	m_pBar->SetVisible(nWidth > 0);
	m_pBar->SetSize({ nWidth, m_vSize.y - 2 * g_nInset });

	CGuiFrame::Render();
}
