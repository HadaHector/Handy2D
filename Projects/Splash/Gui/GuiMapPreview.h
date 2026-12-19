#pragma once
#include "Handy2D.h"

class CTiledMap;

//A live picture of some tiles of the map. Clicking it moves the camera there.
class CGuiMapPreview : public CGuiElement
{
public:
	CGuiMapPreview(CTiledMap* pMap);
	void SetTiles(const std::vector<IntVec>& aTiles, int nLevel) { m_aTiles = aTiles; m_nLevel = nLevel; }
	virtual void Render() override;
private:
	class CTargetSprite : public CSprite
	{
	public:
		CRenderTarget m_Target;
		virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec()) override;
	};

	CTiledMap* m_pMap;
	std::vector<IntVec> m_aTiles;
	int m_nLevel = 0;
	std::shared_ptr<CTargetSprite> m_pSprite;
};

POINTER_TYPEDEFS(GuiMapPreview)
