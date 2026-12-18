#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"

//The wall pieces of one visible side of a cliff, each one height level tall.
//The triangles are for edges that are open at one end only, where a slope meets the other end.
//Left and right are as seen on the screen.
struct SCliffSide
{
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	Sprite m_pFull;       //open at both ends
	Sprite m_pLowerLeft;  //open at the left end, the top edge slopes down to the right
	Sprite m_pLowerRight; //open at the right end, the top edge slopes down to the left
	Sprite m_pUpperLeft;  //open at the left end, the bottom edge slopes up to the right
	Sprite m_pUpperRight; //open at the right end, the bottom edge slopes up to the left
};

//A thin line along one of the two back edges of a tile, so raised land stands out from the ground behind it.
//The images are 64x32 and start one pixel above the images of the tile.
struct SCliffTrim
{
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	Sprite m_pLevel;   //both ends at the same height
	Sprite m_pLeftUp;  //the left end is higher
	Sprite m_pRightUp; //the right end is higher
};

//The look of the cliffs, drawn where a tile is higher than its neighbour:
//walls on the two sides facing the viewer, and trims on the two sides facing away.
class CCliffAsset
{
public:
	void DefineSchema( CIOSchema& Schema );

	const SCliffSide& GetLeft() const { return m_Left; }
	const SCliffSide& GetRight() const { return m_Right; }
	const SCliffTrim& GetTrimLeft() const { return m_TrimLeft; }
	const SCliffTrim& GetTrimRight() const { return m_TrimRight; }
private:
	SCliffSide m_Left, m_Right;
	SCliffTrim m_TrimLeft, m_TrimRight;
};
