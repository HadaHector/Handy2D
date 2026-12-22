#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"
#include "Assets/ConnectedTiles.h"

//A ladder or stairs. It is drawn between the planes of the water, so it is cut into layers.
//The images are 64x64, placed like the rim, for the back right, front right, front left and back left edge of the tile
struct SPoolPartAsset
{
	struct SLayer
	{
		void DefineSchema( CIOSchema& Schema );

		int m_nDepth = 0; //how far its lowest pixels are below the rim, in pixels
		std::vector<std::shared_ptr<CImageSprite>> m_aSprites;
	};

	void DefineSchema( CIOSchema& Schema );

	int m_nBuildPrice = 0, m_nDestroyPrice = 0;
	double m_fRating = 0; //what the pool gets for having one, more of them don't add more
	std::vector<SLayer> m_aLayers;
};

//A style of pool. The parts are drawn over each other: walls, floor, water, rim.
//All images are 64x64, placed like the ground tiles, the code moves the floor and the water down.
class CPoolAsset
{
public:
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	int GetClearance() const { return m_nClearance; }
	double GetAppeal() const { return m_fAppeal; }
	int GetFloorDepth(int nDepth) const; //how far the floor is below the rim, in pixels. nDepth: 0 is the first one in the list
	int GetWaterDepth() const { return m_nWaterDepth; }
	int GetWaterSpacing() const { return m_nWaterSpacing; }
	const SConnectedTiles& GetRim() const { return m_Rim; }
	const SPoolPartAsset& GetLadder() const { return m_Ladder; }
	const SPoolPartAsset& GetStairs() const { return m_Stairs; }
	const Sprite& GetFloor() const { return m_pFloor; }
	const Sprite& GetWallLeft() const { return m_pWallLeft; }
	const Sprite& GetWallRight() const { return m_pWallRight; }
	const Sprite& GetWater() const { return m_pWater; }
	const std::vector<Sprite>& GetSurface() const { return m_aSurface; }
	const std::vector<Sprite>& GetCaustics() const { return m_aCaustics; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;
	double m_fAppeal = 0; //of a tile with water in it, what it adds to the appeal of the park
	int m_nClearance = 0; //the free space above it in pixels, for the swimmers
	//The depths this pool can have, in pixels below the rim, at most 32.
	//The pattern of the walls meets at the steps if the differences are multiples of its height.
	std::vector<int> m_aFloorDepths;
	int m_nWaterDepth = 0; //how far the surface of the water is below the rim, in pixels
	//The water is drawn as more planes over each other, down to the floor, so deeper water is darker.
	//This is the distance between them in pixels, 0: only the surface
	int m_nWaterSpacing = 0;

	SConnectedTiles m_Rim; //optional, at the height of the ground, only the border is drawn
	SPoolPartAsset m_Ladder;
	SPoolPartAsset m_Stairs; //they fill a tile with the first depth
	Sprite m_pFloor;
	//The walls are 32 tall, they hang from the ground or from a shallower floor. The floor covers the part that is too long.
	Sprite m_pWallLeft;  //below the back left edge
	Sprite m_pWallRight; //below the back right edge
	Sprite m_pWater;     //white, the code gives it its color
	//Optional patterns: waves and sparkles over the surface, and the moving light on the floor.
	//They can be larger than a tile: the images are the tiles of a square (1, 4, 9...),
	//as seen on the screen: the first row goes from the back corner to the right, the next ones are in front of it.
	std::vector<Sprite> m_aSurface;
	std::vector<Sprite> m_aCaustics;
};
