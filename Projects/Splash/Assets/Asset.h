#pragma once
#include "Handy2D.h"
#include "Map/TiledMapRenderer.h"
#include "Map/Box.h"
#include "Data/DataStore.h"

//an asset is a description of an object that can be placed on the map
//Assets are in the data store (CDataStore), loaded from files like: { "tree": { "$type": "CAsset", ... } }
class CAsset
{
public:

	void DefineSchema( CIOSchema& Schema );
	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	STileSpriteData::ETileSpriteSlot GetSpriteSlot() const { return m_eSpriteSlot; }
	const SSpriteData& GetSpriteData() const { return m_SpriteData; }
	const std::vector<SBox>& GetBoxes() const { return m_aBoxes; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;

	SSpriteData m_SpriteData;
	STileSpriteData::ETileSpriteSlot m_eSpriteSlot = STileSpriteData::Object;
	std::vector<SBox> m_aBoxes; //the space it takes up, nothing else can be built there
};
