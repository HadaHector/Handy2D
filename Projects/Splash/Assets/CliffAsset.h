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

//The look of the cliffs: the walls drawn where a tile is higher than its neighbour.
//Only the two sides facing the viewer are visible.
class CCliffAsset
{
public:
	void DefineSchema( CIOSchema& Schema );

	const SCliffSide& GetLeft() const { return m_Left; }
	const SCliffSide& GetRight() const { return m_Right; }
private:
	SCliffSide m_Left, m_Right;
};
