#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"
#include "Assets/ConnectedTiles.h"

//A type of road.
//The slopes don't connect to the sides, so they are whole images, 64x64 and placed like the ground tiles.
class CRoadAsset
{
public:
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	int GetClearance() const { return m_nClearance; }
	double GetAppeal() const { return m_fAppeal; }

	bool IsSunbathing() const { return m_bSunbathing; }
	const SConnectedTiles& GetFlat() const { return m_Flat; }
	const std::vector<Sprite>& GetSlope() const { return m_aSlope; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;
	double m_fAppeal = 0; //of a tile, what it adds to the appeal of the park
	int m_nClearance = 0; //the free space above it in pixels, for the guests on the road
	bool m_bSunbathing = false; //the guests lie down on it, it is a road in everything else

	SConnectedTiles m_Flat;
	std::vector<Sprite> m_aSlope; //going up to the back right, front right, front left and back left
};
