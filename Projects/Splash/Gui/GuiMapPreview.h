#pragma once
#include "Handy2D.h"

class CTiledMap;

//A live picture of some tiles of the map, or of a guest. Clicking it moves the camera there.
class CGuiMapPreview : public CGuiElement
{
public:
	CGuiMapPreview(CTiledMap* pMap);
	void SetTiles(const std::vector<IntVec>& aTiles, int nLevel) { m_aTiles = aTiles; m_nLevel = nLevel; }
	void SetGuest(Vec vPos, int nHeight) { m_bGuest = true; m_vGuest = vPos; m_nGuestHeight = nHeight; } //follows it exactly. In tiles, and in pixels
	virtual void Render() override;
private:
	class CTargetSprite : public CSprite
	{
	public:
		CRenderTarget m_Target;
		virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec()) override;
	};

	IntRect GetBounds() const; //what is in the middle

	CTiledMap* m_pMap;
	std::vector<IntVec> m_aTiles;
	int m_nLevel = 0;
	bool m_bGuest = false;
	Vec m_vGuest;
	int m_nGuestHeight = 0;
	std::shared_ptr<CTargetSprite> m_pSprite;
};

POINTER_TYPEDEFS(GuiMapPreview)
