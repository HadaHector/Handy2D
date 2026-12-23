#include "GuiControls.h"
#include "Core/Input.h"
#include "Core/GameTime.h"
#include <algorithm>

CGuiFrame::CGuiFrame()
{
	m_bClickable = true;
	m_pSprite = std::make_shared<CFrameSprite>();
}

void CGuiFrame::SetImage(const std::string& sPath, int nBorder)
{
	m_pSprite->SetTexture(CTexture::LoadTexture(sPath));
	m_pSprite->SetBorder(nBorder);
}

void CGuiFrame::Render()
{
	if (!m_bVisible) return;

	if (m_vSize.x > 0 && m_vSize.y > 0)
	{
		m_pSprite->SetPos(GetScreenPosition());
		m_pSprite->SetSize(m_vSize);
		m_pLayer->AddRenderData(m_pSprite, shared_from_this());
	}

	CGuiElement::Render();
}

void CGuiButton::SetText(const std::string& sText, const std::string& sFont, int nFontSize, Color color)
{
	if (!m_pText)
	{
		m_pText = PNEW(CGuiText);
		m_pText->SetAlign(EHA_Center, EVA_Center);
		AddChild(m_pText);
	}
	m_TextColor = color;
	m_pText->SetFont(sFont, nFontSize);
	m_pText->SetText(sText);
	UpdateTextColor();
}

void CGuiButton::SetEnabled(bool bEnabled)
{
	if (m_bEnabled == bEnabled) return;
	m_bEnabled = bEnabled;
	UpdateTextColor();
}

void CGuiButton::UpdateTextColor()
{
	if (!m_pText) return;
	Color TextColor = m_TextColor;
	if (!m_bEnabled)
	{
		//closer to gray, the alpha of a text has no effect
		TextColor.r = (unsigned char)((m_TextColor.r + 2 * 160) / 3);
		TextColor.g = (unsigned char)((m_TextColor.g + 2 * 160) / 3);
		TextColor.b = (unsigned char)((m_TextColor.b + 2 * 160) / 3);
	}
	m_pText->SetColor(TextColor);
}

void CGuiButton::SetIcon(const std::string& sPath, IntVec vSize)
{
	if (!m_pIcon)
	{
		m_pIcon = PNEW(CGuiImage);
		m_pIcon->SetClickable(false); //the click is for the button
		AddChild(m_pIcon);
	}
	m_pIcon->SetImage(sPath);
	m_pIcon->SetSize(vSize);
}

void CGuiButton::Render()
{
	if (!m_bVisible) return;

	enum { Normal, Hover, Pressed, Disabled, FrameCount };
	int nFrame = Normal;
	if (!m_bEnabled) nFrame = Disabled;
	else if (m_bSelected) nFrame = Pressed;
	else if (m_pLayer->IsHovered(this)) nFrame = m_pLayer->IsPressed(this, MOUSE_LEFT) ? Pressed : Hover;

	if (std::shared_ptr<CTexture> pTexture = m_pSprite->GetTexture().lock())
	{
		const IntVec vFrame = { pTexture->GetSize().x / FrameCount, pTexture->GetSize().y };
		m_pSprite->SetSourceRect(IntRect(nFrame * vFrame.x, 0, vFrame.x, vFrame.y));
	}

	//the content moves with the pressed button
	const IntVec vOffset = nFrame == Pressed ? IntVec(1, 1) : IntVec(0, 0);
	if (m_pText)
	{
		m_pText->SetSize(m_vSize);
		m_pText->SetPosition(vOffset);
	}
	if (m_pIcon)
	{
		m_pIcon->SetPosition((m_vSize - m_pIcon->GetSize()) / 2 + vOffset);
		m_pIcon->SetColor({ 255,255,255,(unsigned char)(m_bEnabled ? 255 : 110) });
	}

	CGuiFrame::Render();
}

namespace
{
	const int g_nInputMargin = 6;
	const double g_fEraseDelay = 0.4, g_fEraseStep = 0.04; //in seconds, while backspace is held

	bool IsLetterStart(char c) { return ((unsigned char)c & 0xC0) != 0x80; } //the other bytes of an UTF-8 letter aren't
}

void CGuiTextInput::SetFont(const std::string& sFont, int nFontSize, Color color)
{
	if (!m_pText)
	{
		m_pText = PNEW(CGuiText);
		m_pText->SetAlign(EHA_Left, EVA_Center);
		AddChild(m_pText);
	}
	m_pText->SetFont(sFont, nFontSize);
	m_pText->SetColor(color);
}

void CGuiTextInput::Type()
{
	const std::string sOld = m_sText;
	const std::string& sTyped = Input::GetText();
	for (size_t i = 0; i < sTyped.size();)
	{
		size_t nEnd = i + 1;
		while (nEnd < sTyped.size() && !IsLetterStart(sTyped[nEnd])) ++nEnd;
		if (std::count_if(m_sText.begin(), m_sText.end(), IsLetterStart) < m_nMaxLength) m_sText += sTyped.substr(i, nEnd - i);
		i = nEnd;
	}

	const SToggleState& Erase = Input::GetKey(KEY_BACKSPACE);
	if (Erase.pressed) m_fNextErase = g_fEraseDelay;
	if (Erase.pressed || (Erase.active && Erase.downtime >= m_fNextErase))
	{
		if (!Erase.pressed) m_fNextErase = Erase.downtime + g_fEraseStep;
		while (!m_sText.empty() && !IsLetterStart(m_sText.back())) m_sText.pop_back();
		if (!m_sText.empty()) m_sText.pop_back();
	}
	m_fBlink = m_sText == sOld ? m_fBlink + Time::frame : 0;
}

void CGuiTextInput::Render()
{
	if (!m_bVisible) return;

	if (m_bTakeFocus)
	{
		m_bTakeFocus = false;
		m_fBlink = 0;
		m_pLayer->SetFocus(shared_from_this());
	}
	const bool bFocused = m_pLayer->IsFocused(this);
	if (bFocused) Type();
	if (m_pText)
	{
		m_pText->SetText(m_sText + (bFocused && (int)(m_fBlink * 2) % 2 == 0 ? "|" : ""));
		m_pText->SetPosition({ g_nInputMargin, 0 });
		m_pText->SetSize({ m_vSize.x - 2 * g_nInputMargin, m_vSize.y });
	}
	CGuiFrame::Render();
	if (bFocused && m_OnEnter && (Input::GetKey(KEY_RETURN).pressed || Input::GetKey(KEY_KP_ENTER).pressed)) m_OnEnter();
}

void CGuiTextInput::OnPress(SClickEvent& Event)
{
	if (Event.m_nButton == MOUSE_LEFT)
	{
		m_fBlink = 0;
		m_pLayer->SetFocus(shared_from_this());
	}
	CGuiFrame::OnPress(Event);
}

void CGuiButton::OnClick(SClickEvent& Event)
{
	if (m_bEnabled && Event.m_nButton == MOUSE_LEFT)
	{
		CGuiFrame::OnClick(Event);
	}
}
