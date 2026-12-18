#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"

//The look of a ground tile type (like grass): the sprites of every shape the terrain can take.
//The shape depends on which corners of the tile are higher or lower than the tile itself.
//Each shape has one sprite per rotation: 4 in general, 1 or 2 if the shape is symmetric.
class CTileAsset
{
public:
	using SpriteList = std::vector<std::shared_ptr<CImageSprite>>;

	void DefineSchema( CIOSchema& Schema );

	const SpriteList& GetFlat() const { return m_aFlat; }
	const SpriteList& GetOneUp() const { return m_aOneUp; }
	const SpriteList& GetOneDown() const { return m_aOneDown; }
	const SpriteList& GetOneUpOneDown() const { return m_aOneUpOneDown; }
	const SpriteList& GetSlope() const { return m_aSlope; }
	const SpriteList& GetValley() const { return m_aValley; }
private:
	SpriteList m_aFlat;         //all corners level (1 sprite)
	SpriteList m_aOneUp;        //one corner higher (4)
	SpriteList m_aOneDown;      //one corner lower (4)
	SpriteList m_aOneUpOneDown; //one corner higher, the opposite one lower (4)
	SpriteList m_aSlope;        //two neighbouring corners higher (4)
	SpriteList m_aValley;       //two opposite corners higher (2)
};
