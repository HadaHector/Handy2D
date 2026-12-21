#pragma once
#include "Handy2D.h"
#include <array>
#include <algorithm>
#include <random>
#include "IO/EnumStrings.h"
#include "Data/DataLink.h"
#include "Map/Pool.h"
#include "Map/Box.h"

class CAsset;
class CTileAsset;
class CCliffAsset;
class CEdgeAsset;
class CRoadAsset;
class CPoolAsset;
class CSupportAsset;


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
		Support0, //the leg of the supports at corner 0, and so on
		Support1,
		Support2,
		Support3,
		SupportMiddle,
		Guest, //the people, in the tile where their feet are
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

//a sprite of the map that is visible at a point of the screen
struct SSpriteHit
{
	IntVec m_vTile = { -1,-1 }; //{-1,-1}: nothing there
	STileSpriteData::ETileSpriteSlot m_eSlot = STileSpriteData::Ground;
	int m_nSortHeight = 0;
	std::string m_sData;
};

//What the renderer needs to draw a guest
struct SGuestSprite
{
	float m_fX = 0, m_fY = 0; //the place in its tile, from 0 to 1
	int m_nHeight = 0; //in pixels, also the sort height
	uint8_t m_nLook = 0;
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
	void Rotate() { m_nRotation = (m_nRotation + 1) % 4; } //to the next direction

	virtual void Render() override;
	virtual void HandleEvents() override;

	//keeps the slot sorted by m_nSortHeight, at the same height the one added later is on top
	void AddSprite(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData);
	STileSpriteData& GetTileData(IntVec vPos);

	//draws the sprite in the Ground slot, over the things at the same height
	void AddSelector(IntVec vTile, SSpriteData Sprite);
	void ClearSelector();
	//The ghost shows what would be built: light grey and half transparent. The mouse doesn't hit it.
	//All of its sprites have to be on the same tile
	void AddGhost(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData Sprite);
	void ClearGhost();
	void ClearGhostTextures(); //they are made when a ghost needs them, and kept until this is called
	void RemoveSprites(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, const std::string& sData); //the ones with this m_sData

	//The guests are drawn in the Guest slot of their tile from these, the map fills them every frame.
	//The sprites of tile i are from m_aGuestTileStart[i] to m_aGuestTileStart[i+1]. The mouse doesn't hit them.
	std::vector<SGuestSprite> m_aGuestSprites;
	std::vector<int> m_aGuestTileStart;
	std::vector<std::shared_ptr<CImageSprite>> m_aGuestLooks; //by SGuestSprite::m_nLook, shared by all the guests

	IntVec GetTileUnderCursor() const { return m_vTileUnderCursor; } //the tile of the topmost sprite at the mouse, {-1,-1}: none

	const SSpriteHit& GetSurfaceUnderCursor() const { return m_SurfaceUnderCursor; } //the same, but only the ground, the roads, the water and the cliffs, whatever is standing in front of them
	const SSpriteHit& GetSpriteUnderCursor() const { return m_SpriteUnderCursor; } //the topmost sprite at the mouse, without the selector

	void Update();
private:

	IntVec GetViewSize(int nZoom) const;
	std::shared_ptr<CImageSprite> MakeGhostSprite(CImageSprite& Original);
	void RenderTiles(const CRenderLayer& Layer, const SMapView& View, bool bPreview);
	void RenderGuests(const CRenderLayer& Layer, int nTile, IntVec vTilePos, int nRotation, int nFrom, int nTo) const; //the ones of a tile in this layer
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
		SSpriteHit m_Hit;
		IntVec m_vClickCoord;
		std::weak_ptr<CImageSprite> m_pSprite;
	};
	std::vector<SSpriteBinding> m_aSpritesUnderCursor;
	std::vector<IntVec> m_aSelectorTiles; //the tiles that have selector sprites
	IntVec m_vGhostPos = { -1,-1 };
	std::map<size_t, std::string> m_mGhostTextures; //the names of the grey copies, by the hash of the original
	IntVec m_vTileUnderCursor = { -1,-1 };
	SSpriteHit m_SpriteUnderCursor;
	SSpriteHit m_SurfaceUnderCursor;
};


struct STileData
{
	int m_nHeigth;
	int m_aHeights[4];
	uint8_t m_nTileType = 0; //index into CTiledMap::m_aTileTypes
	int m_nWaterHeight = 0; //level of the water, the parts of the tile below it are under water. 0: no water, a tile that runs dry is always reset to this
};

//One tile of a road. They aren't part of STileData: there can be more of them on a tile, at different heights.
struct SRoad
{
	int m_nHeight = 0; //level of the road, on a slope of its lower end
	int m_nSlope = -1; //-1: flat, 0-3: the edge it goes up to
	uint8_t m_nRoadType = 0; //index into CTiledMap::m_aRoadTypes
	uint8_t m_nSupportType = 0; //index into CTiledMap::m_aSupportTypes, only visible where the road isn't on the ground
	//made by UpdateRoads. Bits 0-3: connected over edge i, bits 4-7: the road is filled around corner i, so there is no border
	uint8_t m_nConnections = 0;

	bool IsConnected(int nEdge) const { return (m_nConnections & (1 << nEdge)) != 0; }
	bool IsFilled(int nCorner) const { return (m_nConnections & (16 << nCorner)) != 0; }
	int GetCornerHeight(int nCorner) const { return m_nHeight + (m_nSlope >= 0 && (nCorner == m_nSlope || nCorner == (m_nSlope + 1) % 4) ? 1 : 0); }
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

//Something that was placed on a tile, like a tree. It has no ID, it is only known by its place in the list of the tile.
//These all stand on the ground.
struct SPlacedObject
{
	const CAsset* m_pAsset = nullptr;
	int m_nHeight = 0; //of the ground below it, in pixels
	uint8_t m_nCorner = 0; //its quarter of the tile, only for small objects
	uint8_t m_nRotation = 0;
};

//A railing on an edge of a tile. It stands on the ground or on a road, and it can't be there without them. It has no boxes, there can be one on an edge at each height.
struct SPlacedEdge
{
	const CEdgeAsset* m_pAsset = nullptr;
	int m_nHeight = 0; //level of its lower end
	int m_nSlope = 0; //0: level, 1: the end at corner m_nEdge is one higher, -1: the other end is
	uint8_t m_nEdge = 0;

	int GetFirstHeight() const { return m_nHeight + (m_nSlope > 0 ? 1 : 0); } //at corner m_nEdge
	int GetSecondHeight() const { return m_nHeight + (m_nSlope < 0 ? 1 : 0); } //at the next corner
};

//Where guests can walk: one surface for every road of a tile (roads and floors are the same), with its links to the next tiles.
//It is made from the roads and railings (CTiledMap::UpdateWalkMap), the guests never look at the roads themselves.
struct SWalkSurface
{
	int16_t m_nLevel = 0; //the m_nHeight of the road: its level, the lower end on a slope
	int8_t m_nSlope = -1; //-1: flat, 0-3: the edge it goes up to
	uint8_t m_nLinks = 0; //bit i: the guests can go over edge i
	int16_t m_aNextLevel[4] = {}; //the level of the surface they get to on the next tile, if there is a link
	uint8_t m_nRegion = 0; //its region in its chunk

	bool HasLink(int nEdge) const { return (m_nLinks & (1 << nEdge)) != 0; }
	float GetHeight(float u, float v) const; //in levels, at a point of the tile: u and v go from 0 to 1, from corner 0 to corners 1 and 3
};

//The walk map is cut into chunks of s_nWalkChunkSize x s_nWalkChunkSize tiles, a change only makes its chunks again.
//A region is a group of surfaces in one chunk that are connected inside the chunk: a short path, a wide road, a plaza, a part of a bridge.
//The guests can go between regions through portals. Regions are known everywhere by their ID: chunk index * 256 + their index in the chunk.
static const int s_nWalkChunkSize = 8;

struct SWalkRegion
{
	int m_nSurfaces = 0;
	std::vector<int> m_aPortals; //indices into CTiledMap::m_aPortals
};

struct SWalkChunk
{
	std::vector<SWalkSurface> m_aSurfaces;
	std::vector<uint16_t> m_aFirst; //the surfaces of the chunk's tile i (in rows) are from m_aFirst[i] to m_aFirst[i+1]
	std::vector<SWalkRegion> m_aRegions; //at most 256
	bool m_bChanged = true;
};

//Where two regions of neighbouring chunks meet: a run of tiles along the border of the chunks, where the guests can go over.
//One side is always the left or upper chunk, the portal goes over the right (edge 1) or lower (edge 2) edge of its tiles.
struct SPortal
{
	IntVec m_vTile; //the first tile on side A
	int8_t m_nEdge = 1; //1: to +x, 2: to +y. The tiles of the run go along the other axis
	int m_nLength = 1;
	int m_nRegionA = 0, m_nRegionB = 0; //IDs
};

//A place the guests can go to: one or more surfaces (tile and level).
//Its distance field says for every surface of the walk map how many steps it is from there, so a guest only looks at the tiles next to it.
struct SDestination
{
	std::vector<std::pair<IntVec, int>> m_aPlaces;
	std::vector<uint16_t> m_aDistance; //by the index of the surface in the whole walk map (CTiledMap::GetSurfaceIndex), 0xFFFF: no way there
	bool m_bExit = false; //the exits of the map: the guests only go there to leave
};

//The guests, in arrays: one element for each guest in every array. They are only walking around for now.
struct SGuestList
{
	std::vector<Vec> m_aPos; //on the map, in tiles: tile x,y is from x to x+1
	std::vector<Vec> m_aTarget; //where it walks now, on its tile or the next one
	std::vector<int16_t> m_aLevel; //the surface it is on, on the tile of m_aPos
	std::vector<int16_t> m_aTargetLevel; //the surface of the target
	std::vector<int8_t> m_aDirection; //the edge it went over last, it likes to go on that way. -1: none
	std::vector<float> m_aWait; //seconds it still stands there
	std::vector<uint8_t> m_aLook; //which image
	std::vector<int16_t> m_aDestination; //where it goes, an index into CTiledMap::m_aDestinations. -1: it just walks around
	std::vector<uint8_t> m_aSlack; //how many steps it can still go out of the shortest way, on the way to its destination
	std::vector<float> m_aLane; //how far right of the middle of the tiles it likes to walk, in tiles
	std::vector<uint8_t> m_aVisits; //how many places it still goes to before it leaves

	size_t GetCount() const { return m_aPos.size(); }
	void Clear();
	void Add(Vec vPos, int nLevel, uint8_t nLook);
	void Remove(size_t nGuest); //the last one is moved to its place
};

//the terrain under a point of the screen
struct STerrainHit
{
	IntVec m_vTile = { -1,-1 }; //{-1,-1}: no terrain there
	int m_nCorner = -1; //the nearest corner of the tile, numbered like STileData::m_aHeights in every view rotation
	bool m_bMiddle = false; //it is on the ground and near the middle of the tile, not to a corner
	int m_nEdge = -1; //the nearest edge of the tile, edge i is between corners i and i+1
};

enum class ERoadSlope
{
	Down,
	Flat,
	Up
};

enum EInteractionMode
{
	EInteraction_Select,
	EInteraction_LandMove,
	EInteraction_GroundPaint,
	EInteraction_WaterUp,
	EInteraction_WaterDown,
	EInteraction_ObjectBuild,
	EInteraction_EdgeBuild,
	EInteraction_RoadBuild,
	EInteraction_RaisedRoadBuild,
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

	//Saving and loading, in MapSave.cpp. The file is json, the path is UTF-8, its folders are made when needed.
	//false: it couldn't be done, sError says why. A failed load leaves the map as it was.
	//A load can succeed with sError set: the things that didn't fit were left out.
	bool SaveToFile(const std::string& sPath, std::string& sError) const;
	bool LoadFromFile(const std::string& sPath, std::string& sError);

	void AddGuests(int nCount); //at random exits, if there are any
	void SetGuestArrivalRate(float fPerSecond) { m_fGuestArrivalRate = fPerSecond; } //new guests come at the exits
	//How fast the game goes: the guests and the pools. The camera and the tools don't change
	void ChangeGameSpeed(int nSteps); //+1: the next faster speed, -1: the next slower. The slowest is paused
	double GetGameSpeed() const;
	double GetGameFrame() const { return Time::frame * GetGameSpeed(); } //the seconds of the game in this frame
	int AddDestination(const std::vector<std::pair<IntVec, int>>& aPlaces); //surfaces: tile and level. Returns its index
	//A debug view, it changes on every call: off, the regions (the outline of every walkable surface in the color of its region, the portals white),
	//then the distance field of each destination (white: the destination, yellow to blue: near to far)
	void CycleWalkView();
	//Moves the land up (nDirection 1) or down (-1) by one level. Going up only the lowest corners of these tiles move, going down
	//only the highest ones, so uneven land becomes flat first. nCorner: only this corner of them, -1: all.
	//Corners next to each other on a tile can only be one level apart, so the others are pulled along when needed.
	//bSmooth: the other tiles follow where they are at the same height, otherwise they don't change, so there will be cliffs.
	//A tile that is raised out of the water loses it, lowering it again doesn't bring it back.
	//false: not possible and nothing is changed. Something is in the way (see CanChangeTerrain), or it would go below height 0.
	bool MoveLand(const std::vector<IntVec>& aTiles, int nCorner, int nDirection, bool bSmooth);
	void PaintGround(const std::vector<IntVec>& aTiles, uint8_t nTileType); //index into m_aTileTypes
	void SetGroundToPaint(uint8_t nTileType) { m_nGroundToPaint = nTileType; }

	//the settings of the land and ground tools
	static const int s_nMaxBrushSize = 7;
	int GetBrushSize() const { return m_nBrushSize; } //in tiles, the brush is a square
	void SetBrushSize(int nSize);
	bool IsLandSmooth() const { return m_bLandSmooth; }
	void SetLandSmooth(bool bSmooth) { m_bLandSmooth = bSmooth; }

	void UpdateTerrainSprites(IntVec vPos);
	void UpdateWaterSprites(IntVec vPos);

	//Moves the level of the whole connected water up (nDirection 1) or down (-1) by one. Going up it floods every place it can reach,
	//going down the tiles that run dry lose their water. Up on a dry tile starts a new water there.
	//false: not possible and nothing is changed, it would flood something
	bool MoveWater(IntVec vPos, int nDirection);
	void UpdateTerrainSprites(IntRect vArea);
	void Update();

	//Puts an object on the ground. nCorner: which quarter of the tile gets it, only used by small objects
	//false: there is no place for it
	bool CreateObject(const CAsset* pAsset, IntVec vPos, int nRotation = 0, int nCorner = 0);
	void SetObjectToBuild(const CAsset* pAsset);

	//Puts a railing on an edge of the tile, replaces the one that is already there at this height. Surface: what it stands on, the tile itself
	//or the shape of a road on it (GetRoadShape). false: an end of the edge is under water
	bool CreateEdge(const CEdgeAsset* pAsset, IntVec vPos, int nEdge, const STileData& Surface);
	STileData GetRoadShape(const SRoad& Road, IntVec vPos) const; //the tile, as if its ground was at the road
	void SetEdgeToBuild(const CEdgeAsset* pAsset);

	//Puts a road on the ground and connects it to the ones next to it. Replaces the road that is already there at that height.
	//false: not possible, the ground has to be flat or a simple slope, not under water, and nothing can be in the way
	bool CreateRoad(uint8_t nRoadType, IntVec vPos);
	void SetRoadToBuild(uint8_t nRoadType); //index into m_aRoadTypes

	//The settings of the raised road tool. The level is where the next tile starts, it changes when slopes are built
	int GetRoadLevel() const { return m_nRoadLevel; }
	void SetRoadLevel(int nLevel) { m_nRoadLevel = (std::max)(0, nLevel); }
	ERoadSlope GetRoadSlope() const { return m_eRoadSlope; }
	void SetRoadSlope(ERoadSlope eSlope) { m_eRoadSlope = eSlope; }
	uint8_t GetSupportToBuild() const { return m_nSupportToBuild; } //index into m_aSupportTypes, used by all roads
	void SetSupportToBuild(uint8_t nSupportType) { m_nSupportToBuild = nSupportType; }

	//A new pool without tiles and water
	CPool& CreatePool(uint8_t nPoolType);
	CPool* GetPool(int nID) const; //nullptr: there is no pool with this ID
	double GetPoolCapacity(const CPool& Pool) const; //the amount of water when it is full
	//Adds a tile to a pool, or changes the depth of one that it already has.
	//false: not possible. The pool has to be empty and the tile next to it. The ground has to be flat, at the height of the pool,
	//without natural water or anything else in the way, and nothing around it can be lower.
	bool AddPoolTile(CPool& Pool, IntVec vPos, uint8_t nDepth = 0);
	void SetPoolToBuild(uint8_t nPoolType); //index into m_aPoolTypes

	//Removes what this sprite belongs to: an object, a railing, a road or a tile of a pool.
	//false: nothing to remove there, or it isn't possible (see RemovePoolTile)
	bool RemoveAt(const SSpriteHit& Hit);
	//false: not possible. The pool has to be empty and has to stay in one piece. Without its last tile the pool is gone.
	bool RemovePoolTile(IntVec vPos, int nHeight);

	void SetInteractionMode(EInteractionMode eMode);
	EInteractionMode GetInteractionMode() const { return m_eMode; }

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
	bool IsInWater(const SPlacedObject& Object, const STileData& Data) const; //it can stand at the shore
	bool IsAnythingInWater(IntVec vPos, const STileData& Data) const; //would the things on this tile be under water, if it was like this?

	enum ESelector
	{
		Selector_Tile,    //the outline of the tile
		Selector_Corner,  //the outline of the tile, with one corner highlighted
		Selector_Edge,    //the outline of the tile, with one edge highlighted
		Selector_Quarter, //one quarter of the tile
		Selector_Water,   //the surface of the water, or the outline of the tile if it is dry
	};
	//tile {-1,-1}: no selector, nPart: the number of the corner, edge or quarter, pSurface: an other shape instead of the tile's own
	void AddSelector(IntVec vTile, ESelector eType, int nPart, const STileData* pSurface = nullptr);

	//how an edge of a tile looks in a view rotation
	struct SEdgeView
	{
		int m_nSide; //0: back right, 1: front right, 2: front left, 3: back left
		int m_nSlope; //0: level, 1: the left end is higher, -1: the right end is higher
	};
	SEdgeView GetEdgeView(const STileData& Data, int nEdge, int nRotation) const;

	//the space that the placed things take up, in the coordinates of the map
	std::vector<SBox> GetObjectBoxes(const SPlacedObject& Object, IntVec vPos) const;
	SBox GetRoadBox(const SRoad& Road, IntVec vPos) const;
	SBox GetPoolBox(const SPoolTile& Tile, int nPoolType, IntVec vPos) const;
	//Is there nothing in this space? It doesn't check the ground. The road and pool tile that will be replaced can be ignored.
	bool IsFree(const SBox& Box, const SRoad* pIgnoredRoad = nullptr, const SPoolTile* pIgnoredPool = nullptr) const;
	void UpdateTileHeight(STileData& Data) const; //the tile's own height, from its corners
	std::vector<IntVec> GetBrushTiles(IntVec vMiddle) const; //only the ones on the map
	bool IsLandCorner(const STerrainHit& Hit) const { return m_nBrushSize == 1 && !m_bLandSmooth && !Hit.m_bMiddle; } //only that corner is moved, not the whole tile
	void DragLand(const STerrainHit& Hit); //the land tool: press on the land, and move the mouse up or down
	//Can the corners of the tile get these heights? The ground can't move below the things that are attached to it (pools, objects, railings),
	//it can't go into anything else, it can't be lower than a pool next to it, and the water of the tile can't flood anything.
	bool CanChangeTerrain(IntVec vPos, const int* aNewHeights) const;

	//The steps of building something: what it would be at this place, can it be there, and how it looks. The ghost uses them too.
	SPlacedObject MakeObject(const CAsset* pAsset, IntVec vPos, int nRotation, int nCorner);
	bool CanPlaceObject(const SPlacedObject& Object, IntVec vPos) const;
	SSpriteData GetObjectSprite(const SPlacedObject& Object) const;
	STileSpriteData::ETileSpriteSlot GetObjectSlot(const SPlacedObject& Object) const;
	bool CanPlaceEdge(int nEdge, const STileData& Surface) const;
	bool IsOnRoad(const SPlacedEdge& Edge, IntVec vPos) const;
	bool IsOpenSide(const SRoad& Road, IntVec vPos, int nEdge) const; //is it above the ground, without an other road that goes on there?
	//Does a raised road get a railing here by itself? On the open sides, if there isn't one built by hand
	bool HasOwnRailing(const SRoad& Road, IntVec vPos, int nEdge) const;
	void RemoveLooseEdges(IntVec vPos); //the railings that have nothing below them after a road was changed
	const SRoad* GetRoadUnderCursor(IntVec& vTile) const; //nullptr: the topmost surface at the mouse isn't a road
	STerrainHit GetSurfaceHit(IntVec vScreenPos, IntVec vTile, const STileData& Surface) const; //the nearest edge of this flat or sloped tile
	SSpriteData GetEdgeSprite(const CEdgeAsset& Asset, int nEdge, const STileData& Surface) const; //its sort height is the height of the lower end
	bool MakeRoad(uint8_t nRoadType, IntVec vPos, SRoad& Road) const; //false: it can't be there
	//Can the road be there, at any height? It can't go into the ground, water, or anything else. It replaces the one at the same height.
	bool CanPlaceRoad(const SRoad& Road, IntVec vPos) const;
	//The next tile of a raised road with the current settings. nLevel: where it starts, nDirection: the edge it goes to
	SRoad MakeRaisedRoad(int nLevel, int nDirection) const;
	int FindRoadDirection(const STerrainHit& Hit, int nLevel) const; //away from a road that can be continued, or to the nearest edge
	STerrainHit GetLevelHit(IntVec vScreenPos, int nLevel) const; //the tile and edge at this point, as if the map was flat at this level
	void DrawRaisedRoad(const STerrainHit& Hit); //the raised road tool
	//the sprites of the supports and their railings with their slots, none if the road is on the ground
	using SlotSprite = std::pair<STileSpriteData::ETileSpriteSlot, SSpriteData>;
	std::vector<SlotSprite> GetSupportSprites(const SRoad& Road, IntVec vPos) const;
	uint8_t GetRoadConnections(const SRoad& Road, IntVec vPos) const;
	std::vector<SSpriteData> GetRoadSprites(const SRoad& Road) const;
	bool CanAddPoolTile(const CPool& Pool, IntVec vPos, uint8_t nDepth) const;
	void UpdateGhost(const STerrainHit& Hit); //only where the thing can be placed

	void AddRoad(const SRoad& Road, IntVec vPos); //at any height, without checking the place. Replaces the road of the tile at the same height
	const SRoad* FindRoad(IntVec vPos, int nEdge, int nHeight) const; //the road that has this height at that edge, nullptr: none (or not on the map)
	bool HasFlatRoad(IntVec vPos, int nHeight) const;
	void UpdateRoadsAround(IntVec vPos); //the tile and all the eight around it
	void UpdateRoads(IntVec vPos); //the connections and sprites of the roads on one tile
	void UpdateRoadSprites(IntVec vPos);

	const SPoolTile* FindPoolTile(IntVec vPos, int nHeight) const; //nullptr: none (or not on the map)
	void UpdatePoolTiles(IntVec vPos); //the connections and sprites of the pools on one tile
	void UpdatePoolSprites(IntVec vPos);
	const CPoolAsset* GetPoolAsset(const CPool& Pool) const;
	//how much water there is if its surface is this far below the rim, in all the pools that share it
	double GetWaterVolume(const CPool& Pool, int nSurface) const;
	void UpdatePoolWater(); //filling and draining, and shows the changes on the tiles
	//the guests
	//the walk map
	void MarkWalkChanged(IntVec vPos); //the roads or railings of this tile changed: its chunk, and the chunks next to it
	void UpdateWalkMap(); //makes the changed chunks again from the roads and railings, then the portals
	void UpdateWalkChunk(int nChunk); //its surfaces and regions
	void UpdatePortals();
	void UpdateRegionView(); //the debug view
	const SWalkSurface* FindWalkSurface(IntVec vPos, int nLevel) const; //nullptr: none (or not on the map)
	int GetChunkIndex(IntVec vPos) const { return (vPos.y / s_nWalkChunkSize) * m_vChunks.x + vPos.x / s_nWalkChunkSize; }
	int GetRegionID(IntVec vPos, const SWalkSurface& Surface) const { return GetChunkIndex(vPos) * 256 + Surface.m_nRegion; }
	std::vector<std::pair<IntVec, int>> GetWalkPlaces() const; //every surface: its tile and level
	int GetSurfaceIndex(IntVec vPos, int nLevel) const; //in the whole walk map, -1: none
	void UpdateField(SDestination& Destination);
	void PickDestination(size_t nGuest); //a random one it can get to from where it is
	void CountCrowd(); //m_aSurfaceCrowd, and the guests by tiles
	void SeparateGuests(); //pushes the ones that are too close apart
	bool IsRailingAt(IntVec vPos, int nEdge, int nFirst, int nSecond) const; //a railing on this edge, with its ends at these levels
	bool PickGuestTarget(size_t nGuest); //false: it left the map
	void UpdateGuests();
	void ShowGuests(); //puts them into the renderer's lists
	void DrawPool(IntVec vTile, bool bStart); //the pool tool: starting on a pool extends that one, anywhere else starts a new one

	IntVec m_vSize;
	std::vector<STileData> m_aTiles;
	std::vector<std::vector<SPlacedObject>> m_aObjects; //the objects of each tile
	std::vector<std::vector<SPlacedEdge>> m_aEdges; //the railings of each tile
	std::vector<std::vector<SRoad>> m_aRoads; //the roads of each tile
	std::vector<TDataLink<CRoadAsset>> m_aRoadTypes; //the road types used on this map, the roads refer to them by index
	uint8_t m_nRoadToBuild = 0;
	std::vector<TDataLink<CSupportAsset>> m_aSupportTypes; //the styles of supports used on this map
	uint8_t m_nSupportToBuild = 0;
	int m_nRoadLevel = 5;
	ERoadSlope m_eRoadSlope = ERoadSlope::Flat;
	int m_nDrawLevel = 0; //while a raised road is drawn, the mouse is at this level. It doesn't follow the slopes, otherwise the tile below the mouse would change
	SRoad m_LastDrawnRoad; //on m_vLastDrawnTile
	std::vector<std::vector<SPoolTile>> m_aPoolTiles; //the pool tiles of each tile
	std::vector<std::unique_ptr<CPool>> m_aPools;
	int m_nLastPoolID = 0;
	int m_nDrawnPool = 0; //ID of the pool that is being drawn, 0: none
	std::vector<TDataLink<CPoolAsset>> m_aPoolTypes; //the pool types used on this map
	uint8_t m_nPoolToBuild = 0;
	bool m_bDrawing = false; //the mouse button is held since it was pressed on the map
	IntVec m_vLastDrawnTile = { -1,-1 }; //the last tile of the drawing

	int m_nBrushSize = 1;
	bool m_bLandSmooth = true;
	uint8_t m_nGroundToPaint = 0;
	bool m_bLandDragged = false;
	STerrainHit m_LandDragHit; //where the land was pressed
	int m_nLandDragY = 0; //the mouse in the last frame, on the screen
	double m_fLandDrag = 0; //how far the mouse went up since the last step, in the pixels of the view
	//the ground types used on this map, the tiles refer to them by index (STileData::m_nTileType)
	std::vector<TDataLink<CTileAsset>> m_aTileTypes;
	TDataLink<CCliffAsset> m_CliffType;
	TDataLink<CTileAsset> m_SelectorType;
	const CAsset* m_pAssetToBuild = nullptr;
	const CEdgeAsset* m_pEdgeToBuild = nullptr;
	STileData m_EdgeSurface; //what is under the mouse while railings are built
	EInteractionMode m_eMode = EInteraction_Select;
	SGuestList m_Guests;
	std::vector<SWalkChunk> m_aWalkChunks;
	IntVec m_vChunks; //how many chunks there are in each direction
	std::vector<SPortal> m_aPortals;
	bool m_bWalkMapChanged = true; //a chunk changed
	std::vector<int> m_aChunkSurfaceStart; //the index of the first surface of each chunk in the whole walk map, and the count of all at the end
	std::vector<SDestination> m_aDestinations;
	//The exits are the surfaces on the border of the map, one destination has all of them, so its field leads to the nearest one
	int m_nExitDestination = -1;
	float m_fGuestArrivalRate = 0; //guests per second
	float m_fGuestArrival = 0; //when it gets to 1, a guest comes
	int m_nGameSpeed = 3; //an index into the speeds, 0 is paused
	std::vector<uint16_t> m_aSurfaceCrowd; //by surface index: the guests on it and the ones going there, counted every frame
	std::vector<int> m_aBucketStart, m_aBucketGuests; //the guests of tile i are m_aBucketGuests[m_aBucketStart[i]] to [m_aBucketStart[i+1]], made every frame
	int m_nWalkView = 0; //0: off, 1: regions, 2+: the field of a destination
	std::mt19937 m_Random{ std::random_device{}() };
};