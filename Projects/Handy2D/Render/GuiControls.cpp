#include "GuiControls.h"
#include "Core/Input.h"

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

void CGuiButton::OnClick(SClickEvent& Event)
{
	if (m_bEnabled && Event.m_nButton == MOUSE_LEFT)
	{
		CGuiFrame::OnClick(Event);
	}
}
