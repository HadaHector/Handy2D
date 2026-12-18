#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"

//The images of a railing in one direction, for every way the ground can go below it.
struct SEdgeSprites
{
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	Sprite m_pLevel;   //both ends at the same height
	Sprite m_pLeftUp;  //the left end is one level higher
	Sprite m_pRightUp; //the right end is one level higher
};

//Something that stands on the edge of a tile, like a fence or a railing.
//It looks the same from both sides, so two directions are enough for the four edges.
//The images are 32 wide.
class CEdgeAsset
{
public:
	void DefineSchema( CIOSchema& Schema );

	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	int GetSpriteHeight() const { return m_nSpriteHeight; }
	const SEdgeSprites& GetDownRight() const { return m_DownRight; }
	const SEdgeSprites& GetDownLeft() const { return m_DownLeft; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;
	int m_nSpriteHeight = 0; //how far the top of the images is above the ground at the farther end, if that isn't raised

	SEdgeSprites m_DownRight; //back right and front left edges
	SEdgeSprites m_DownLeft;  //back left and front right edges
};
