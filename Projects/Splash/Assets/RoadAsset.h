#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"

//A type of road.
//Flat roads are put together from four pieces, the tile is cut in the middle vertically and horizontally, so each piece has one edge.
//The pieces come from the same place of five whole tiles. All images are 64x64, placed like the ground tiles.
class CRoadAsset
{
public:
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }

	//One piece of a flat road, already moved to its place in the tile.
	//nSide: 0: back right, 1: front right, 2: front left, 3: back left
	//bOpen: the road goes on over that edge
	//bFirstFilled, bSecondFilled: no border at the two corners of the edge, clockwise. Only used if it is open.
	Sprite MakePiece(int nSide, bool bOpen, bool bFirstFilled, bool bSecondFilled) const;

	const std::vector<Sprite>& GetSlope() const { return m_aSlope; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;

	Sprite m_pClosed;           //border on all four edges
	Sprite m_pFilled;           //no border at all
	Sprite m_pCorners;          //border only in the four corners
	Sprite m_pCornersBackFront; //border only in the back and front corners
	Sprite m_pCornersLeftRight; //border only in the left and right corners
	std::vector<Sprite> m_aSlope; //going up to the back right, front right, front left and back left
};
