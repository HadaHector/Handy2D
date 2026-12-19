#include "GuiMapPreview.h"
#include "Map/TiledMapRenderer.h"

CGuiMapPreview::CGuiMapPreview(CTiledMap* pMap)
	: m_pMap(pMap), m_pSprite(std::make_shared<CTargetSprite>())
{
	m_bClickable = true;
	AddClickEventListener([this](SClickEvent& Event) {
		if (Event.m_nButton == MOUSE_LEFT) m_pMap->m_Renderer.LookAt(m_aTiles, m_nLevel);
	});
}

void CGuiMapPreview::Render()
{
	if (!m_bVisible) return;

	if (!m_aTiles.empty() && m_vSize.x > 0 && m_vSize.y > 0)
	{
		m_pMap->m_Renderer.RenderPreview(m_pSprite->m_Target, m_vSize, m_aTiles, m_nLevel);
		m_pSprite->SetPos(GetScreenPosition());
		m_pSprite->SetSize(m_vSize);
		m_pLayer->AddRenderData(m_pSprite, shared_from_this());
	}

	CGuiElement::Render();
}

void CGuiMapPreview::CTargetSprite::Render(const CRenderLayer& Layer, Vec vOffset)
{
	m_Target.Draw(GetRect());
}
