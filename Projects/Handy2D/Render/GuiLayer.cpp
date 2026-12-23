#include "GuiLayer.h"
#include "Core/Input.h"
#include "SDL.h"
#include <algorithm>


CGuiElement::CGuiElement() :
	m_vPosition(0, 0), m_vSize(-1, -1) {};

void CGuiElement::Render()
{
	if (m_bVisible)
	{
		for (PGuiElement elem : m_aChildren)
		{
			if (elem) elem->Render();
		}
	}
}

void CGuiElement::AddChild(PGuiElement elem)
{
	elem->Remove();
	elem->SetLayer(m_pLayer);
	elem->m_pParent = shared_from_this();
	m_aChildren.push_back(elem);
}

void CGuiElement::RemoveChild(PGuiElement elem)
{
	auto it = std::find(m_aChildren.begin(), m_aChildren.end(), elem);
	if (it == m_aChildren.end()) return;
	m_aChildren.erase(it);
	elem->m_pParent.reset();
	elem->SetLayer(nullptr);
}

void CGuiElement::Remove()
{
	if (PGuiElement pParent = m_pParent.lock())
	{
		pParent->RemoveChild(shared_from_this());
	}
}

void CGuiElement::SetLayer(CGuiLayer* pLayer)
{
	m_pLayer = pLayer;
	for (PGuiElement& elem : m_aChildren)
	{
		if (elem) elem->SetLayer(pLayer);
	}
}

IntVec CGuiElement::GetScreenPosition() const
{
	PGuiElement pParent = m_pParent.lock();
	if (!pParent || pParent->m_eChildPositioning == EGuiPositioning::Fixed) return m_vPosition;
	return pParent->GetScreenPosition() + m_vPosition;
}

void CGuiElement::OnClick(SClickEvent& Event)
{
	for (auto&& func : m_aClickEventHandlers)
	{
		func(Event);
	}

	if (Event.m_bPropagation && !m_pParent.expired())
	{
		m_pParent.lock()->OnClick(Event);
	}
}

void CGuiElement::OnPress(SClickEvent& Event)
{
	if (PGuiElement pParent = m_pParent.lock())
	{
		pParent->OnPress(Event);
	}
}

void CGuiElement::BringToFront()
{
	PGuiElement pParent = m_pParent.lock();
	if (!pParent) return;
	std::vector<PGuiElement>& aElements = pParent->m_aChildren;
	auto it = std::find(aElements.begin(), aElements.end(), shared_from_this());
	if (it != aElements.end())
	{
		std::rotate(it, it + 1, aElements.end());
	}
}

int CGuiElement::AddClickEventListener(std::function<void(SClickEvent&)> Event)
{
	m_aClickEventHandlers.push_back(Event);
	return m_aClickEventHandlers.size() - 1;
}


CGuiLayer::CGuiLayer(const IntRect& Rect) : CRenderLayer(Rect)
{
	m_pRoot = PNEW(CGuiElement);
	m_pRoot->SetLayer(this);
}


CGuiLayer::~CGuiLayer()
{
}

void CGuiLayer::Render()
{
	m_aRenderArray.clear();
	m_pRoot->Render();

	for (auto&& Sprite : m_aRenderArray)
	{
		Sprite.lock()->Render(*this);
	}
}

namespace
{
	const int aButtons[3] = { MOUSE_LEFT, MOUSE_RIGHT, MOUSE_MIDDLE };
}

bool CGuiLayer::HasFocus() const
{
	const PGuiElement pElem = m_pFocusedElement.lock();
	return pElem && pElem->GetLayer() == this;
}

bool CGuiLayer::IsPressed(const CGuiElement* pElem, int nButton) const
{
	for (int i = 0; i < 3; ++i)
	{
		if (aButtons[i] == nButton) return pElem && m_aPressedElements[i].lock().get() == pElem;
	}
	return false;
}

void CGuiLayer::HandleEvents()
{
	m_bCursorAboveElement = false;
	IntVec mouse = Input::GetMousePos(); 
	PGuiElement pTop;
	IntRect TopRect;
	for (int i=m_aRects.size()-1; i>=0; --i)
	{
		if (!m_aRects[i].element.lock()->IsClickable()) continue;
		IntRect& rect = m_aRects[i].rect;
		if (rect.GetUpperLeft().x <= mouse.x && rect.GetUpperLeft().y <= mouse.y &&
			rect.GetBottomRight().x >= mouse.x && rect.GetBottomRight().y >= mouse.y)
		{
			m_bCursorAboveElement = true;

			pTop = m_aRects[i].element.lock();
			TopRect = rect;
			break;
		}
	}

	m_pHoveredElement = pTop;

	//it is a click only if the button was pressed and released above the same element
	for (int i = 0; i < 3; ++i)
	{
		SClickEvent Event;
		Event.m_nButton = aButtons[i];
		Event.m_vScreenPos = mouse;
		Event.m_vElemPos = mouse - TopRect.GetUpperLeft();
		Event.m_pInitiator = pTop;

		if (Input::GetKey(aButtons[i]).pressed)
		{
			m_aPressedElements[i] = pTop;
			if (!IsFocused(pTop.get())) m_pFocusedElement.reset();
			if (pTop) pTop->OnPress(Event);
		}
		if (Input::GetKey(aButtons[i]).released)
		{
			const bool bClick = pTop && m_aPressedElements[i].lock() == pTop;
			m_aPressedElements[i].reset();
			if (bClick) pTop->OnClick(Event);
		}
	}

	m_aRects.clear();
}

void CGuiLayer::AddRenderData(std::weak_ptr<CSprite> pSprite, WGuiElement pElem)
{
	m_aRenderArray.push_back(pSprite);
	ElementRect Rect;
	Rect.rect = pSprite.lock()->GetRect();
	Rect.element = pElem;
	m_aRects.push_back(Rect);
}

CGuiImage::CGuiImage() : CGuiElement(),
	m_vUsedSize(-1, -1) 
{
	m_bClickable = true;
};

void CGuiImage::SetImage(const std::string& sPath)
{
	m_sImagePath = sPath;
	m_pSprite = std::make_shared<CImageSprite>();
	m_pSprite->SetColor(m_Color);
	m_pSprite->SetTexture(CTexture::LoadTexture(sPath));
	m_eValid = EUnknown;
}

void CGuiImage::SetColor(Color color)
{
	m_Color = color;
	if (m_pSprite) m_pSprite->SetColor(color);
}

void CGuiImage::CalcSize()
{
	if (m_vSize.x >= 0) m_vUsedSize.x = m_vSize.x;
	if (m_vSize.y >= 0) m_vUsedSize.y = m_vSize.y;
	if (m_vUsedSize.x == -1 || m_vUsedSize.y == -1)
	{
		std::shared_ptr<CTexture> pTex = CTexture::GetTexture(m_sImagePath).lock();
		if (pTex)
		{
			IntVec vTexSize = pTex->GetSize();
			if (vTexSize.x <= 0 || vTexSize.y <= 0)
			{
				m_eValid = EInvalid;
				return;
			}

			if (m_vUsedSize.x == -1 && m_vUsedSize.y == -1)
			{
				m_vUsedSize = vTexSize;
			}
			else if (m_vUsedSize.x == -1)
			{
				m_vUsedSize.x = m_vUsedSize.y * vTexSize.x / vTexSize.y;
			}
			else
			{
				m_vUsedSize.y = m_vUsedSize.x * vTexSize.y / vTexSize.x;
			}
		}
		else
		{
			m_eValid = EInvalid;
			return;
		}
	}

	if (m_vUsedSize.x <= 0 || m_vUsedSize.y <= 0)
	{
		m_eValid = EInvalid;
		return;
	}

	m_eValid = EValid;

}

void CGuiImage::Render()
{
	if (!m_bVisible) return;

	if (m_pSprite)
	{

		if (m_eValid == EUnknown)
		{
			CalcSize();
		}

		if (m_eValid == EInvalid) return;

		m_pSprite->SetPos(GetScreenPosition());
		m_pSprite->SetSize(m_vUsedSize);
		m_pLayer->AddRenderData(m_pSprite, shared_from_this());
	}

	CGuiElement::Render();
}

CGuiText::CGuiText() : CGuiElement()
{
	m_vSize = IntVec(-1, -1);
	m_pSprite = std::make_shared<CTextSprite>();
};


void CGuiText::SetText(const std::string& sText)
{
	m_sText = sText;
	m_pSprite->SetText(sText);
	m_eValid = EUnknown;
}

void CGuiText::SetSize(const IntVec& size)
{
	if (m_vSize == size) return;
	m_vSize = size;
	m_eValid = EUnknown;
}

void CGuiText::CheckValidity()
{
	if (m_vSize.x > 0 && m_vSize.y > 0 && m_sText.size() > 0 && m_sFont.size() > 0)
	{
		m_eValid = EValidity::EValid;
	}
	else
	{
		m_eValid = EValidity::EInvalid;
	}
}

void CGuiText::SetFont(const std::string& sFont, int nFontSize)
{
	m_sFont = sFont;
	m_nFontSize = nFontSize;
	m_pSprite->SetFont(sFont, nFontSize);
	m_eValid = EUnknown;
}

void CGuiText::Render()
{
	if (!m_bVisible) return;

	if (m_pSprite)
	{

		if (m_eValid == EUnknown)
		{
			CheckValidity();
		}

		if (m_eValid == EInvalid) return;

		m_pSprite->SetPos(GetScreenPosition());
		m_pSprite->SetSize(m_vSize);
		m_pLayer->AddRenderData(m_pSprite, shared_from_this());
	}

	CGuiElement::Render();
}

void CGuiText::SetAlign(EHorizontalAlign eHAlign, EVerticalAlign eVAlign)
{
	m_eHAlign = eHAlign;
	m_eVAlign = eVAlign;
	float f;

	switch (m_eHAlign)
	{
	case EHA_Left: f = 0.0f; break;
	case EHA_Center: f = 0.5f; break;
	case EHA_Right: f = 1.0f; break;
	}

	m_pSprite->SetAlignX(f);

	switch (m_eVAlign)
	{
	case EVA_Bottom: f = 1.0f; break;
	case EVA_Center: f = 0.5f; break;
	case EVA_Top: f = 0.0f; break;
	}

	m_pSprite->SetAlignY(f);
}

void CGuiText::SetColor(Color color)
{
	m_Color = color;
	m_pSprite->SetColor(color);
}


CGuiTextbox::CGuiTextbox()
{
	m_vSize = IntVec(10, 10);
	m_pSprite = std::make_shared<CTextboxSprite>();
}

void CGuiTextbox::Render()
{
	if (!m_bVisible) return;

	if (m_pSprite)
	{

		m_pSprite->SetPos(GetScreenPosition());
		m_pSprite->SetSize(m_vSize);
		m_pLayer->AddRenderData(m_pSprite, shared_from_this());
	}

	CGuiElement::Render();
}


void CGuiTextbox::AddBlock(const STextBlock& Block)
{
	m_pSprite->AddBlock(Block);
}

void CGuiTextbox::Clear()
{
	m_pSprite->Clear();
}

void CGuiTextbox::SetAlign(EHorizontalAlign eHAlign, EVerticalAlign eVAlign)
{
	float f;

	switch (eHAlign)
	{
	case EHA_Left: f = 0.0f; break;
	case EHA_Center: f = 0.5f; break;
	case EHA_Right: f = 1.0f; break;
	}

	m_pSprite->SetHAlign(f);

	switch (eVAlign)
	{
	case EVA_Bottom: f = 1.0f; break;
	case EVA_Center: f = 0.5f; break;
	case EVA_Top: f = 0.0f; break;
	}

	m_pSprite->SetVAlign(f);
	m_pSprite->Invalidate();
}

void CGuiTextbox::SetSize(const IntVec& size)
{ 
	if (m_vSize == size) return;
	m_vSize = size; 
	m_eValid = EUnknown; 
	m_pSprite->Invalidate();
}