#include "GuiWindow.h"
#include <algorithm>

namespace
{
	const int g_nBorder = 4; //of the window, around the title bar and the content
	const int g_nTitleHeight = 22;
	const int g_nMinVisible = 40; //this much of the title bar always stays on the screen, so it can be dragged back
}

PGuiWindow CGuiWindow::Create(const std::string& sTitle, IntVec vContentSize)
{
	PGuiWindow pWindow = PNEW(CGuiWindow);
	pWindow->Init(sTitle, vContentSize);
	return pWindow;
}

void CGuiWindow::Init(const std::string& sTitle, IntVec vContentSize)
{
	SetImage("resources/gui/window.png", 4);
	SetSize(vContentSize + IntVec(2 * g_nBorder, 2 * g_nBorder + g_nTitleHeight));

	m_pTitleBar = PNEW(CGuiFrame);
	m_pTitleBar->SetImage("resources/gui/window_title.png", 3);
	m_pTitleBar->SetPosition({ g_nBorder, g_nBorder });
	m_pTitleBar->SetSize({ vContentSize.x, g_nTitleHeight });
	AddChild(m_pTitleBar);

	m_pTitle = PNEW(CGuiText);
	m_pTitle->SetFont("tahomabd.ttf", 12);
	m_pTitle->SetColor({ 255,255,255,255 });
	m_pTitle->SetAlign(EHA_Left, EVA_Center);
	m_pTitle->SetText(sTitle);
	m_pTitle->SetPosition({ 6, 0 });
	m_pTitle->SetSize({ vContentSize.x - g_nTitleHeight - 8, g_nTitleHeight });
	m_pTitleBar->AddChild(m_pTitle);

	m_pCloseButton = PNEW(CGuiButton);
	m_pCloseButton->SetImage("resources/gui/button.png", 3);
	m_pCloseButton->SetIcon("resources/gui/icon_close.png", { 8,8 });
	m_pCloseButton->SetPosition({ vContentSize.x - g_nTitleHeight + 2, 2 });
	m_pCloseButton->SetSize({ g_nTitleHeight - 4, g_nTitleHeight - 4 });
	//only a plain pointer: a shared one would keep the window alive forever
	m_pCloseButton->AddClickEventListener([this](SClickEvent& Event) {
		Event.m_bPropagation = false;
		Close();
	});
	m_pTitleBar->AddChild(m_pCloseButton);

	m_pContent = PNEW(CGuiElement);
	m_pContent->SetPosition({ g_nBorder, g_nBorder + g_nTitleHeight });
	m_pContent->SetSize(vContentSize);
	AddChild(m_pContent);
}

void CGuiWindow::Close()
{
	m_bDragged = false;
	Remove();
}

void CGuiWindow::OnPress(SClickEvent& Event)
{
	BringToFront();
	if (Event.m_nButton == MOUSE_LEFT && Event.m_pInitiator.lock() == m_pTitleBar)
	{
		m_bDragged = true;
		m_vGrabPos = Event.m_vScreenPos - GetScreenPosition();
	}
	CGuiFrame::OnPress(Event);
}

void CGuiWindow::Render()
{
	if (m_bDragged && !m_pLayer->IsPressed(m_pTitleBar.get(), MOUSE_LEFT))
	{
		m_bDragged = false;
	}

	const IntVec vOldPos = GetScreenPosition();
	IntVec vNewPos = m_bDragged ? Input::GetMousePos() - m_vGrabPos : vOldPos;
	const IntVec vScreen = m_pLayer->GetRect().GetSize();
	vNewPos.x = (std::max)(g_nMinVisible - m_vSize.x, (std::min)(vNewPos.x, vScreen.x - g_nMinVisible));
	vNewPos.y = (std::max)(0, (std::min)(vNewPos.y, vScreen.y - g_nBorder - g_nTitleHeight));
	m_vPosition += vNewPos - vOldPos;

	CGuiFrame::Render();
}
