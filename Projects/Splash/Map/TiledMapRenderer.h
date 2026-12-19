#pragma once
#include "Handy2D.h"
#include <array>
#include "IO/EnumStrings.h"
#include "Data/DataLink.h"
#include "Map/Pool.h"

class CAsset;
class CTileAsset;
class CCliffAsset;
class CEdgeAsset;
class CRoadAsset;
class CPoolAsset;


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
	int m_nHeight; //where the image is drawn, this has the offset of the image in it too
	int m_nSortHeight = 0; //height of the thing itself in pixels: inside a slot the lower ones are drawn first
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

//where the map is seen from
struct SMapView
{
	IntVec m_vOrigin; //where the upper left corner of tile 0,0 is in the view, at height 0
	int m_nRotation = 0;
};

class CTiledMapRenderer : public CRenderLayer
{
public:

	IntVec m_vSize;
	std::vector<STileSpriteData> m_aTiles;

	CTiledMapRenderer(const IntRect& rect) : CRenderLayer(rect) {};
	void SetSize(IntVec vSize);

	void SetCamera(IntVec vPos, int nRotation);
	IntVec GetTileScreenCoord(IntVec vPos) const;
	IntVec GetTileScreenCoordPixel(IntVec vPos, int nRotation) const;
	//The map is drawn in view coordinates: the pixels of the images, before zooming. Without zoom they are the same as on the screen.
	IntVec GetTileRenderPos(IntVec vTile) const; //where the tile's 64 wide sprites go in the view, at height 0
	IntVec ScreenToView(IntVec vScreenPos) const;
	IntVec GetViewSize() const { return GetViewSize(m_nZoom); }
	//every step is double size: 1: double, 0: original, -1: half, -2: quarter. vFixedPos: this point of the screen stays where it is.
	void SetZoom(int nZoom, IntVec vFixedPos);
	int GetZoom() const { return m_nZoom; }

	//Draws the map around these tiles into a picture, as large as they fit into vSize. It has the rotation of the main view, but not its selector.
	void RenderPreview(CRenderTarget& Target, IntVec vSize, const std::vector<IntVec>& aTiles, int nLevel);
	void LookAt(const std::vector<IntVec>& aTiles, int nLevel); //moves the camera, the tiles will be in the middle
	int GetRotation() const { return m_nRotation; }

	virtual void Render() override;
	virtual void HandleEvents() override;

	//keeps the slot sorted by m_nSortHeight, at the same height the one added later is on top
	void AddSprite(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData);
	STileSpriteData& GetTileData(IntVec vPos);

	IntVec GetSelectorPos() const { return m_vSelectorPos; }
	//draws the sprite in the Ground slot, over the things at the same height. All selector sprites have to be on the same tile
	void AddSelector(IntVec vTile, SSpriteData Sprite);
	void ClearSelector();
	void RemoveSprites(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, const std::string& sData); //the ones with this m_sData

	IntVec GetTileUnderCursor() const { return m_vTileUnderCursor; } //the tile of the topmost sprite at the mouse, {-1,-1}: none

	void Update();
private:

	IntVec GetViewSize(int nZoom) const;
	void RenderTiles(const CRenderLayer& Layer, const SMapView& View, bool bPreview);
	IntRect GetTileBounds(const std::vector<IntVec>& aTiles, int nLevel) const; //the rectangle around them if the origin of the view is 0,0
	IntVec ViewToCamera(IntVec vPos) const; //GetTileScreenCoordPixel backwards, rounded

	IntVec m_vCameraPos;
	int m_nRotation = 0;
	int m_nZoom = 0;
	CRenderTarget m_ZoomTarget; //the zoomed map is drawn in its original size first, so the tiles always fit together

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

//One tile of a road. They aren't part of STileData: there can be more of them on a tile, at different heights.
struct SRoad
{
	int m_nHeight = 0; //level of the road, on a slope of its lower end
	int m_nSlope = -1; //-1: flat, 0-3: the edge it goes up to
	uint8_t m_nRoadType = 0; //index into CTiledMap::m_aRoadTypes
	//made by UpdateRoads. Bits 0-3: connected over edge i, bits 4-7: the road is filled around corner i, so there is no border
	uint8_t m_nConnections = 0;

	bool IsConnected(int nEdge) const { return (m_nConnections & (1 << nEdge)) != 0; }
	bool IsFilled(int nCorner) const { return (m_nConnections & (16 << nCorner)) != 0; }
	int GetEdgeHeight(int nEdge) const; //level of the road at an edge, -1: it can't be connected there (the sides of a slope)
};

//One tile of a pool. Its rim is at the height of the ground, and it is drawn instead of the ground.
struct SPoolTile
{
	int m_nHeight = 0; //level of the rim
	int m_nPoolID = 0; //the pool it belongs to, only tiles of the same pool are connected
	uint8_t m_nDepth = 0; //which depth of the pool type, tiles with different depths are connected too
	//made by UpdatePoolTiles. Bits 0-3: connected over edge i, bits 4-7: the pool is filled around corner i, so there is no rim
	uint8_t m_nConnections = 0;

	bool IsConnected(int nEdge) const { return (m_nConnections & (1 << nEdge)) != 0; }
	bool IsFilled(int nCorner) const { return (m_nConnections & (16 << nCorner)) != 0; }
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
	EInteraction_EdgeBuild,
	EInteraction_RoadBuild,
	EInteraction_PoolBuild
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

	//Puts a road on the ground and connects it to the ones next to it. Replaces the road that is already there at that height.
	//false: not possible, the ground has to be flat or a simple slope, and not under water
	bool CreateRoad(uint8_t nRoadType, IntVec vPos);
	void SetRoadToBuild(uint8_t nRoadType); //index into m_aRoadTypes

	//A new pool without tiles and water
	CPool& CreatePool(uint8_t nPoolType);
	CPool* GetPool(int nID) const; //nullptr: there is no pool with this ID
	double GetPoolCapacity(const CPool& Pool) const; //the amount of water when it is full
	//Adds a tile to a pool, or changes the depth of one that it already has.
	//false: not possible. The pool has to be empty and the tile next to it. The ground has to be flat, at the height of the pool,
	//without natural water, a road or an other pool, and nothing around it can be lower.
	bool AddPoolTile(CPool& Pool, IntVec vPos, uint8_t nDepth = 0);
	void SetPoolToBuild(uint8_t nPoolType); //index into m_aPoolTypes

	void SetInteractionMode(EInteractionMode eMode);

private:
	//the sprite of a tile look that fits the shape of the tile, no sprites in it if there is none
	SSpriteData GetGroundSprite(const CTileAsset& Asset, const STileData& Data) const;
	int GetGroundSortHeight(const STileData& Data) const; //its lowest corner, in pixels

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

	void AddRoad(const SRoad& Road, IntVec vPos); //at any height, replaces the road of the tile at the same height
	const SRoad* FindRoad(IntVec vPos, int nEdge, int nHeight) const; //the road that has this height at that edge, nullptr: none (or not on the map)
	bool HasFlatRoad(IntVec vPos, int nHeight) const;
	void UpdateRoads(IntVec vPos); //the connections and sprites of the roads on one tile
	void UpdateRoadSprites(IntVec vPos);

	const SPoolTile* FindPoolTile(IntVec vPos, int nHeight) const; //nullptr: none (or not on the map)
	void UpdatePoolTiles(IntVec vPos); //the connections and sprites of the pools on one tile
	void UpdatePoolSprites(IntVec vPos);
	const CPoolAsset* GetPoolAsset(const CPool& Pool) const;
	//how much water there is if its surface is this far below the rim, in all the pools that share it
	double GetWaterVolume(const CPool& Pool, int nSurface) const;
	void UpdatePoolWater(); //filling and draining, and shows the changes on the tiles
	void DrawPool(IntVec vTile, bool bStart); //the pool tool: starting on a pool extends that one, anywhere else starts a new one

	IntVec m_vSize;
	std::vector<STileData> m_aTiles;
	std::vector<std::vector<SRoad>> m_aRoads; //the roads of each tile
	std::vector<TDataLink<CRoadAsset>> m_aRoadTypes; //the road types used on this map, the roads refer to them by index
	uint8_t m_nRoadToBuild = 0;
	std::vector<std::vector<SPoolTile>> m_aPoolTiles; //the pool tiles of each tile
	std::vector<std::unique_ptr<CPool>> m_aPools;
	int m_nLastPoolID = 0;
	int m_nDrawnPool = 0; //ID of the pool that is being drawn, 0: none
	std::vector<TDataLink<CPoolAsset>> m_aPoolTypes; //the pool types used on this map
	uint8_t m_nPoolToBuild = 0;
	bool m_bDrawing = false; //the mouse button is held since it was pressed on the map
	IntVec m_vLastDrawnTile = { -1,-1 }; //the last tile of the drawing
	//the ground types used on this map, the tiles refer to them by index (STileData::m_nTileType)
	std::vector<TDataLink<CTileAsset>> m_aTileTypes;
	TDataLink<CCliffAsset> m_CliffType;
	TDataLink<CTileAsset> m_SelectorType;
	const CAsset* m_pAssetToBuild;
	const CEdgeAsset* m_pEdgeToBuild = nullptr;
	EInteractionMode m_eMode = EInteraction_Select;
};