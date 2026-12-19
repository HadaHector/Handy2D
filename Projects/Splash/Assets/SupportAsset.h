#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"
#include "Data/DataLink.h"
#include "EdgeAsset.h"

//A style of supports: what holds a road that isn't on the ground.
//The deck is below the road and fills the whole tile. The images are 64x64 and placed like the ground tiles, the sides of the deck can hang lower.
class CSupportAsset
{
public:
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	const Sprite& GetFlat() const { return m_pFlat; }
	const std::vector<Sprite>& GetSlope() const { return m_aSlope; }
	const Sprite& GetLeg() const { return m_pLeg; }
	const Sprite& GetPillar() const { return m_pPillar; }
	const Sprite& GetLegFoot() const { return m_pLegFoot; }
	const Sprite& GetPillarFoot() const { return m_pPillarFoot; }
	const std::vector<Sprite>& GetBraces() const { return m_aBraces; }
	const CEdgeAsset* GetRailing() const { return m_pRailing.Get(); }
private:
	Sprite m_pFlat;
	std::vector<Sprite> m_aSlope; //going up to the back right, front right, front left and back left
	//Optional, a style can have any of them. The images show one level, so they are 16 tall and repeated down to the ground. They can have any width.
	Sprite m_pLeg;    //in the four corners
	Sprite m_pPillar; //in the middle
	//Optional, what a leg or pillar stands on. The middle of it is a quarter of its width below the top of the image, the leg ends there
	Sprite m_pLegFoot;
	Sprite m_pPillarFoot;
	//Optional, between the legs on the open sides, one for every level. Two images, 22x26: going down to the right, and to the left.
	//The higher end is at the top of the image, 16 px tall, the other one is 10 px lower
	std::vector<Sprite> m_aBraces;
	TDataLink<CEdgeAsset> m_pRailing; //optional, on the open sides of the road
};
