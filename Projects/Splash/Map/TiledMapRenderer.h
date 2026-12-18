#pragma once
#include "Handy2D.h"
#include <array>
#include "IO/EnumStrings.h"
#include "Data/DataLink.h"

class CAsset;
class CTileAsset;
class CCliffAsset;
class CEdgeAsset;


struct SSpriteData
{
	SSpriteData() = default;
	SSpriteData(std::shared_ptr<CImageSprite> pSprite, int nHeight = 0, int nRotation = 0)
	{
		m_aSprites.push_back(pSprite);
		m_nHeight = nHeight;
		m_nRotation = nRotation;
	}
	SSpriteData(std::vector<std::shared_ptr<CImageSprite>> aSprites, int nHeight = 0, int nRotation = 0)
	{
		m_aSprites = aSprites;
		m_nHeight = nHeight;
		m_nRotation = nRotation;
	}
	std::vector<std::shared_ptr<CImageSprite>> m_aSprites;
	int m_nHeight;
	int m_nRotation;
	std::string m_sData;
	Color m_Color = { 255,255,255,255 }; //tint, white leaves the sprite as it is
};

struct STileSpriteData
{
	enum ETileSpriteSlot
	{
		Ground,
		Object,
		SmallObject0, //one for each quarter of the tile, numbered by its corner
		SmallObject1,
		SmallObject2,
		SmallObject3,
		Side0, //the edge between corners 0 and 1, and so on
		Side1,
		Side2,
		Side3,
		Cliff0,
		Cliff1,
		Cliff2,
		Cliff3,
		Water,
		LAST
	};
	std::array<std::vector<SSpriteData>, (int)ETileSpriteSlot::LAST> m_aSprites;
};

ENUM_STRINGS(STileSpriteData::ETileSpriteSlot,
	{ STileSpriteData::ETileSpriteSlot::Object, "object" },
	{ STileSpriteData::ETileSpriteSlot::Side0,   "fence" },
	{ STileSpriteData::ETileSpriteSlot::SmallObject0, "smallobject" },
	{ STileSpriteData::ETileSpriteSlot::Ground, "ground" }
)

class CTiledMapRenderer : public CRenderLayer
{
public:

	IntVec m_vSize;
	std::vector<STileSpriteData> m_aTiles;

	CTiledMapRenderer(const IntRect& rect) : CRenderLayer(rect) {};
	void SetSize(IntVec vSize);

	void SetCamera(IntVec vPos, int nRotation);
	IntVec GetTileScreenCoord(IntVec vPos) const;
	IntVec GetTileScreenCoordPixel(IntVec vPos) const;
	IntVec GetTileRenderPos(IntVec vTile) const; //where the tile's 64 wide sprites go on the screen, at height 0
	int GetRotation() const { return m_nRotation; }

	virtual void Render() override;
	virtual void HandleEvents() override;

	void AddSprite(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData);
	STileSpriteData& GetTileData(IntVec vPos);

	IntVec GetSelectorPos() const { return m_vSelectorPos; }
	//draws the sprite on the tile, over everything in the slot (Ground or Water). All selector sprites have to be on the same tile
	void AddSelector(IntVec vTile, SSpriteData Sprite, STileSpriteData::ETileSpriteSlot eSlot = STileSpriteData::Ground);
	void ClearSelector();

	IntVec GetTileUnderCursor() const { return m_vTileUnderCursor; } //the tile of the topmost sprite at the mouse, {-1,-1}: none

	void Update();
private:

	IntVec m_vCameraPos;
	int m_nRotation = 0;

	IntVec m_vTileSize = { 32,16 };
	IntVec m_vTileSizePixel = { 2,1 };
	int nTilePixels = 16;

	struct SSpriteBinding
	{
		IntVec m_vPos;
		IntVec m_vClickCoord;
		std::weak_ptr<CImageSprite> m_pSprite;
	};
	std::vector<SSpriteBinding> m_aSpritesUnderCursor;
	IntVec m_vSelectorPos = { -1,-1 };
	IntVec m_vTileUnderCursor = { -1,-1 };
};


struct STileData
{
	int m_nHeigth;
	int m_aHeights[4];
	uint8_t m_nTileType = 0; //index into CTiledMap::m_aTileTypes
	int m_nWaterHeight = 0; //level of the water, the parts of the tile below it are under water. 0: no water
};

//the terrain under a point of the screen
struct STerrainHit
{
	IntVec m_vTile = { -1,-1 }; //{-1,-1}: no terrain there
	int m_nCorner = -1; //the nearest corner of the tile, numbered like STileData::m_aHeights in every view rotation
	int m_nEdge = -1; //the nearest edge of the tile, edge i is between corners i and i+1
};

enum EInteractionMode
{
	EInteraction_Select,
	EInteraction_TerrainUp,
	EInteraction_TerrainDown,
	EInteraction_WaterUp,
	EInteraction_WaterDown,
	EInteraction_ObjectBuild,
	EInteraction_EdgeBuild
};


class CTiledMap 
{
public:
	CTiledMap() : m_Renderer({ 0,0,512,512 }) {};

	CTiledMapRenderer m_Renderer;
	
	IntVec GetSize() const { return m_vSize; }
	void SetSize(IntVec vSize);
	
	STileData& GetTileData(IntVec vPos);
	int GetHeight(IntVec vPos);
	int GetMiddleHeight(IntVec vPos); //height of the ground in the middle of the tile, in pixels
	int GetQuarterHeight(IntVec vPos, int nCorner); //height of the ground in the middle of a quarter, in pixels

	//Finds the terrain at a screen position. Only looks at the ground and the cliffs, so objects never cover it.
	//A cliff counts as part of the tile above it, with the nearer corner of that edge.
	//bWater: the water surface counts too, it hides the ground below it. There is no corner and edge (-1) for a hit on the water.
	STerrainHit GetTerrainHit(IntVec vScreenPos, bool bWater = false) const;

	void InitTestMap();
	//Moves one corner of a tile up (nDirection 1) or down (-1) by one level. Corners next to each other can only be one level apart,
	//so the others are pulled along when needed. The neighbour tiles don't change. Nothing can go below height 0.
	void MoveCorner(IntVec vPos, int nCorner, int nDirection);

	void UpdateTerrainSprites(IntVec vPos);
	void UpdateWaterSprites(IntVec vPos);

	//Moves the level of the whole connected water up (nDirection 1) or down (-1) by one. Going up it floods every place it can reach,
	//going down the tiles that run dry lose their water. Up on a dry tile starts a new water there.
	void MoveWater(IntVec vPos, int nDirection);
	void UpdateTerrainSprites(IntRect vArea);
	void Update();

	//nCorner: which quarter of the tile gets it, only used by small objects
	void CreateObject(const CAsset* pAsset, IntVec vPos, int nRotation = 0, int nHeight = -1, int nCorner = 0);
	void SetObjectToBuild(const CAsset* pAsset);

	//puts a railing on an edge of the tile, replaces the one that is already there
	void CreateEdge(const CEdgeAsset* pAsset, IntVec vPos, int nEdge);
	void SetEdgeToBuild(const CEdgeAsset* pAsset);

	void SetInteractionMode(EInteractionMode eMode);

private:
	//the sprite of a tile look that fits the shape of the tile, no sprites in it if there is none
	SSpriteData GetGroundSprite(const CTileAsset& Asset, const STileData& Data) const;

	enum EWaterShape
	{
		Water_Dry = -1,
		//0-3: only the half at that corner is wet
		Water_Full = 4
	};
	int GetWaterShape(const STileData& Data) const;

	enum ESelector
	{
		Selector_Tile,    //the outline of the tile
		Selector_Corner,  //the outline of the tile, with one corner highlighted
		Selector_Edge,    //the outline of the tile, with one edge highlighted
		Selector_Quarter, //one quarter of the tile
		Selector_Water,   //the surface of the water, or the outline of the tile if it is dry
	};
	void UpdateSelector(IntVec vTile, ESelector eType, int nPart); //tile {-1,-1}: no selector, nPart: the number of the corner, edge or quarter

	//how an edge of a tile looks in a view rotation
	struct SEdgeView
	{
		int m_nSide; //0: back right, 1: front right, 2: front left, 3: back left
		int m_nSlope; //0: level, 1: the left end is higher, -1: the right end is higher
	};
	SEdgeView GetEdgeView(const STileData& Data, int nEdge, int nRotation) const;

	IntVec m_vSize;
	std::vector<STileData> m_aTiles;
	//the ground types used on this map, the tiles refer to them by index (STileData::m_nTileType)
	std::vector<TDataLink<CTileAsset>> m_aTileTypes;
	TDataLink<CCliffAsset> m_CliffType;
	TDataLink<CTileAsset> m_SelectorType;
	const CAsset* m_pAssetToBuild;
	const CEdgeAsset* m_pEdgeToBuild = nullptr;
	EInteractionMode m_eMode = EInteraction_Select;
};