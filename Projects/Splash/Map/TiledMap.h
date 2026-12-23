#pragma once
#include "Map/TiledMapRenderer.h"
#include <algorithm>
#include <random>
#include "Data/DataLink.h"
#include "Map/Pool.h"
#include "Map/Box.h"
#include "Map/WalkMap.h"
#include "Map/Guests.h"
#include "Map/Park.h"
#include "Map/Staff.h"

class CAsset;
class CTileAsset;
class CCliffAsset;
class CEdgeAsset;
class CRoadAsset;
class CPoolAsset;
class CSupportAsset;
class CPipeAsset;


struct STileData
{
	int m_nHeigth;
	int m_aHeights[4];
	uint8_t m_nTileType = 0; //index into CTiledMap::m_aTileTypes
	bool m_bOwned = false; //it belongs to the park, the player can only build there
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

//One piece of a pipe, it fills the tile on this level
struct SPipe
{
	int m_nLevel = 0;
	uint8_t m_nConnections = 0; //made by UpdatePipeConnections. Bits 0-3: over edge i, 4: up, 5: down
	const CAsset* m_pPart = nullptr; //the intake or pump on the ground above it, this is its water part. It is there as long as that object
	bool m_bWater = false; //connected to an intake, made by UpdatePipeWater
};

//A place for a pipe
struct SPipeCell
{
	IntVec m_vTile = { -1,-1 }; //{-1,-1}: none
	int m_nLevel = 0;

	SPipeCell() = default;
	SPipeCell(IntVec vTile, int nLevel) : m_vTile(vTile), m_nLevel(nLevel) {}
	bool operator==(const SPipeCell& Other) const { return m_vTile == Other.m_vTile && m_nLevel == Other.m_nLevel; }
};

enum class EPipeResult
{
	Nothing, //the mouse isn't on the map
	Possible,
	Blocked, //there is no way
	NoMoney
};

//What the pipe tool would build now
struct SPipeStatus
{
	EPipeResult m_eResult = EPipeResult::Nothing;
	int m_nPieces = 0; //the new ones
	int m_nPrice = 0; //in dollars
};

//What the mouse does with the tiles of a pool
enum class EPoolTool
{
	Shallow, //adds tiles with this depth, or changes the depth
	Deep,
	Remove, //the tiles, the ladders and stairs, and the machines next to the pool
	Device, //builds a pump, heater or filter next to the pool
	Ladder, //on an edge of a tile, any time
	Stairs, //they fill a shallow tile, down from one of its edges
	FootBath //a foot-washing pool on a tile next to the pool. It is a type of road, the guests walk through it
};

enum class EPoolResult
{
	Nothing, //the mouse isn't on the map, or nothing would change
	Possible,
	Blocked, //something is in the way, or the pool isn't next to it
	Apart, //the pool would fall into pieces
	NoMoney
};

//What the pool tool would do now
struct SPoolStatus
{
	EPoolResult m_eResult = EPoolResult::Nothing;
	int m_nTiles = 0; //new or removed, 0: only the depth changes
	int m_nMachines = 0; //removed pumps, heaters and filters
	int m_nLadders = 0, m_nStairs = 0; //removed without their tiles
	int m_nFootBaths = 0; //removed
	int m_nPrice = 0; //in dollars
};

//Why a pool can't be filled
enum class EPoolProblem
{
	None,
	NoPump, //there is none next to it
	Broken, //all of its pumps are broken
	NoWater //its pumps aren't connected to an intake
};

//One tile of a pool. Its rim is at the height of the ground, and it is drawn instead of the ground.
struct SPoolTile
{
	int m_nHeight = 0; //level of the rim
	int m_nPoolID = 0; //the pool it belongs to, only tiles of the same pool are connected
	uint8_t m_nDepth = 0; //which depth of the pool type, tiles with different depths are connected too
	//made by UpdatePoolTiles. Bits 0-3: connected over edge i, bits 4-7: the pool is filled around corner i, so there is no rim
	uint8_t m_nConnections = 0;
	//the guests like to get in and out here. Only on the edges of the pool, UpdatePoolTiles removes the others
	uint8_t m_nLadders = 0; //bit i: there is one on edge i
	int8_t m_nStairs = -1; //they go down from this edge, -1: none

	bool HasLadder(int nEdge) const { return (m_nLadders & (1 << nEdge)) != 0; }
	bool HasEntry(int nEdge) const { return HasLadder(nEdge) || m_nStairs == nEdge; }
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
	EInteraction_LandOwn, //the land of the park, only while editing
	EInteraction_WaterUp,
	EInteraction_WaterDown,
	EInteraction_ObjectBuild,
	EInteraction_EdgeBuild,
	EInteraction_RoadBuild,
	EInteraction_RaisedRoadBuild,
	EInteraction_PoolBuild, //a new one
	EInteraction_PoolEdit, //changes the tiles of one pool, see EditPool
	EInteraction_PipeBuild
};


class CTiledMap 
{
public:
	CTiledMap() : m_Renderer({ 0,0,512,512 }), m_WalkMap(*this), m_Guests(m_WalkMap, m_Renderer, m_Park), m_Staff(*this, m_WalkMap, m_Renderer, m_Park) {};
	//The walk map, the guests and the staff point back into the map, a copy would still point into the original
	CTiledMap(const CTiledMap&) = delete;
	CTiledMap& operator=(const CTiledMap&) = delete;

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
	void InitNewLevel(IntVec vSize); //flat grass, for the scenario editor
	void LookAtPark(); //the camera goes to the middle of its land, or of the map if it has none

	//The level this park was started from, saved with it. Empty: the test map
	const std::string& GetLevelName() const { return m_sLevelName; }
	void SetLevelName(const std::string& sName) { m_sLevelName = sName; }

	//Saving and loading, in MapSave.cpp. The file is json, the path is UTF-8, its folders are made when needed.
	//false: it couldn't be done, sError says why. A failed load leaves the map as it was.
	//A load can succeed with sError set: the things that didn't fit were left out.
	bool SaveToFile(const std::string& sPath, std::string& sError) const;
	bool LoadFromFile(const std::string& sPath, std::string& sError);

	void AddGuests(int nCount) { UpdateWalkMap(); m_Guests.Add(nCount); } //at random exits, if there are any
	//How many new guests come. The level says how many people could come in a second, a part of them does: more to a park with much to offer,
	//in warm weather, and with a good rating
	void SetGuestRate(double fPerSecond) { m_fGuestRate = fPerSecond; }
	double GetGuestRate() const { return m_fGuestRate; }
	double GetArrivalRate() const; //in a second, now
	double GetAppeal() const; //what the park offers: its open pools, sunbathing areas and services. More of the same adds less
	double GetPoolRating(const CPool& Pool) const { return GetPoolSizeRating(Pool) + GetPoolSceneryRating(Pool) + GetPoolPartRating(Pool); } //of the pool alone, without the others
	double GetPoolSizeRating(const CPool& Pool) const;
	double GetPoolPartRating(const CPool& Pool) const; //of its ladders and stairs
	double GetPoolSceneryRating(const CPool& Pool) const; //the part of its surroundings, negative if they are ugly
	double GetScenery(IntVec vPos) const; //of the objects on the tile
	double GetSceneryAround(IntVec vPos, int nDistance) const; //the sum in a square around the tile
	//How fast the game goes: the guests and the pools. The camera and the tools don't change
	void ChangeGameSpeed(int nSteps); //+1: the next faster speed, -1: the next slower. The slowest is paused
	double GetGameSpeed() const;
	double GetGameFrame() const { return Time::frame * GetGameSpeed(); } //the seconds of the game in this frame
	CGuests& GetGuests() { return m_Guests; }
	const CGuests& GetGuests() const { return m_Guests; }
	CStaff& GetStaff() { return m_Staff; }
	const CPark& GetPark() const { return m_Park; }
	CPark& GetPark() { return m_Park; } //the money and the facilities
	//A debug view, it changes on every call: off, the regions (the outline of every walkable surface in the color of its region, the portals white),
	//then the distance field of each destination (white: the destination, yellow to blue: near to far)
	void CycleWalkView();

	//The editor mode is for making levels: everything can be built everywhere, and there are more tools.
	//Without it the player can only change the land of the park
	bool IsEditing() const { return m_bEditing; }
	void SetEditing(bool bEditing);
	bool IsLevelEditor() const { return m_bLevelEditor; }
	void SetLevelEditor(bool bOn); //the editor mode of the scenario editor: the time stands still too
	void ResetGameSpeed() { m_nGameSpeed = s_nNormalSpeed; }

	//The land of the park. There is a fence around it, open only at the entrances: those stand outside, on the path right before the land
	void SetLandToPaint(bool bOwned) { m_bOwnedToPaint = bOwned; } //for the land brush: to the park, or away from it
	void SetOwned(const std::vector<IntVec>& aTiles, bool bOwned);
	bool IsOwned(IntVec vPos) const; //false outside of the map too
	bool CanBuildAt(IntVec vPos) const { return m_bEditing || IsOwned(vPos); } //also for changing the land and removing things
	bool CanPay(int nPrice) const { return m_bEditing || nPrice <= 0 || m_Park.GetMoney() >= nPrice * 100LL; } //in dollars
	bool IsFenceAt(IntVec vPos, int nEdge) const; //the fence of the park, on either side of the edge

	//for the walk map
	bool IsWayClosed(IntVec vPos, int nEdge, int nFirst, int nSecond) const; //a railing with its ends at these levels on either side of the edge, or the fence of the park
	const std::vector<SRoad>& GetRoads(IntVec vPos) const { return m_aRoads[vPos.y * m_vSize.x + vPos.x]; }
	const SRoad* FindRoad(IntVec vPos, int nEdge, int nHeight) const; //the road that has this height at that edge, nullptr: none (or not on the map)
	bool IsRailingAt(IntVec vPos, int nEdge, int nFirst, int nSecond) const; //a railing on this edge, with its ends at these levels
	const std::vector<SPoolTile>& GetPoolTiles(IntVec vPos) const { return m_aPoolTiles[vPos.y * m_vSize.x + vPos.x]; }
	bool IsSideTakenAt(IntVec vPos, int nEdge, int nHeight) const; //is there a bench or a trash can?
	const SPoolTile* FindPoolNextTo(IntVec vPos, const SRoad& Road, int nEdge) const; //over this edge of the road, without a railing between them. nullptr: none
	const SRoad* FindRoadNextToPool(IntVec vPos, const SPoolTile& Tile, int nEdge) const; //the same from the pool
	bool IsPoolOpen(const SPoolTile& Tile) const; //can the guests swim there?
	int GetPoolWaterDepth(const SPoolTile& Tile) const; //how far the water is below the rim when it is full, in pixels
	bool IsSunbathingRoad(const SRoad& Road, IntVec vPos) const; //can the guests lie down on it?
	double GetRoadWashing(const SRoad& Road) const; //over 0: it is a foot-washing pool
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
	bool CanTurnBuilding() const; //is a building with a door selected to build?
	void TurnBuilding(); //its door goes to the next side

	//Puts a railing on an edge of the tile, replaces the one that is already there at this height. Surface: what it stands on, the tile itself
	//or the shape of a road on it (GetRoadShape). false: an end of the edge is under water
	bool CreateEdge(const CEdgeAsset* pAsset, IntVec vPos, int nEdge, const STileData& Surface);
	STileData GetRoadShape(const SRoad& Road, IntVec vPos) const; //the tile, as if its ground was at the road
	void SetEdgeToBuild(const CEdgeAsset* pAsset);

	//Puts a road on the ground and connects it to the ones next to it. Replaces the road that is already there at that height.
	//false: not possible, the ground has to be flat or a simple slope, not under water, and nothing can be in the way
	bool CreateRoad(uint8_t nRoadType, IntVec vPos);
	void SetRoadToBuild(const std::string& sRoadType) { m_nRoadToBuild = GetRoadType(sRoadType); }
	uint8_t GetRoadType(const std::string& sRoadType); //by the name of its asset, the map gets it if it isn't there yet

	//The settings of the raised road tool. The level is where the next tile starts, it changes when slopes are built
	int GetRoadLevel() const { return m_nRoadLevel; }
	void SetRoadLevel(int nLevel) { m_nRoadLevel = (std::max)(0, nLevel); }
	ERoadSlope GetRoadSlope() const { return m_eRoadSlope; }
	void SetRoadSlope(ERoadSlope eSlope) { m_eRoadSlope = eSlope; }
	uint8_t GetSupportToBuild() const { return m_nSupportToBuild; } //index into m_aSupportTypes, used by all roads
	void SetSupportToBuild(uint8_t nSupportType) { m_nSupportToBuild = nSupportType; }

	//A new pool without tiles and water
	CPool& CreatePool(uint8_t nPoolType);
	void DeletePool(int nID); //its tiles have to be gone already
	CPool* GetPool(int nID) const; //nullptr: there is no pool with this ID
	double GetPoolCapacity(const CPool& Pool) const; //the amount of water when it is full
	//Adds a tile to a pool, or changes the depth of one that it already has.
	//false: not possible. The pool has to be empty and the tile next to it. The ground has to be flat, at the height of the pool,
	//without natural water or anything else in the way, and nothing around it can be lower.
	bool AddPoolTile(CPool& Pool, IntVec vPos, uint8_t nDepth = 0);
	//A ladder or stairs (EPoolTool) at this edge of a tile, it has to be an edge of the pool. A tile can have either of them.
	//Stairs need a shallow tile and an empty pool. false: not possible
	bool AddPoolPart(IntVec vPos, int nHeight, EPoolTool ePart, int nEdge);
	bool RemovePoolParts(IntVec vPos, int nHeight); //all of the tile, the stairs only while the pool is empty
	EPoolProblem GetPoolProblem(const CPool& Pool) const; //filling waits until there is none
	double GetPoolFillRate(const CPool& Pool) const; //water per second, from all the pumps next to it that are connected to an intake
	std::vector<const CAsset*> GetPoolDevices(const CPool& Pool, bool bWorking) const; //the heaters and filters next to it, each of them once. bWorking: without the broken ones
	double GetPoolHeatPower(const CPool& Pool) const; //of all its heaters
	double GetPoolCleanRate(const CPool& Pool) const; //of all its filters
	int GetPoolMonthlyCost(const CPool& Pool) const; //of all its filters, in dollars
	//A new pool is placed with EInteraction_PoolBuild: a click makes a small one, dragging a rectangle. Then its building mode starts
	void SetPoolToBuild(uint8_t nPoolType); //index into m_aPoolTypes
	//Starts the building mode of a pool, or changes its tool. The tools work on this pool only, also with rectangles, and are in a window of their own.
	//The tiles can only be changed while the pool is empty, the machines next to it any time.
	//Any other interaction mode ends it, EInteraction_Select opens the window of the pool then
	void EditPool(int nPoolID, EPoolTool eTool);
	void BuildPoolDevice(const CAsset* pAsset); //the tool for this pump, heater or filter, only in the building mode
	const CAsset* GetPoolDeviceToBuild() const { return GetEditedPool() != 0 && m_ePoolTool == EPoolTool::Device ? m_pAssetToBuild : nullptr; }
	const CPoolAsset* GetPoolAsset(const CPool& Pool) const;
	int GetEditedPool() const { return m_eMode == EInteraction_PoolEdit ? m_nEditedPool : 0; } //0: none
	EPoolTool GetPoolTool() const { return m_ePoolTool; }
	const SPoolStatus& GetPoolStatus() const { return m_PoolStatus; }

	//The pipes can be on any level, below the ground too. A piece connects to all the pipes next to it, above and below it.
	//Builds the missing pieces of the best way between two places. false: there is no way, no money, or everything is there already
	bool BuildPipes(const SPipeCell& From, const SPipeCell& To);
	//How deep the tool builds, compared to the ground: 1 is right below it, 0 is on it, -1 is one level above that...
	int GetPipeDepth() const { return m_nPipeDepth; }
	void SetPipeDepth(int nDepth);
	const SPipeStatus& GetPipeStatus() const { return m_PipeStatus; }
	//The underground view: the pipes are visible through everything. It is always on with the tools of the pipes, intakes and pumps
	bool IsUnderground() const;
	void ToggleUnderground() { m_bUnderground = !m_bUnderground; }

	//Removes what this sprite belongs to: an object, a railing, a road or a tile of a pool.
	//false: nothing to remove there, or it isn't possible (see RemovePoolTile)
	bool RemoveAt(const SSpriteHit& Hit);
	//false: not possible. The pool has to be empty and has to stay in one piece. Without its last tile the pool is gone.
	bool RemovePoolTile(IntVec vPos, int nHeight);
	bool RemovePoolTiles(CPool& Pool, const std::vector<IntVec>& aTiles, bool bWithWater = false); //all or none of them. bWithWater: it doesn't have to be empty
	//The whole thing at once, the guests in it come out. The prices are in dollars. false: it isn't possible, or there isn't enough money
	int GetFacilityDemolishPrice(int nFacilityID) const;
	bool DemolishFacility(int nFacilityID);
	int GetPoolDemolishPrice(int nPoolID) const;
	bool HasPoolThings(int nPoolID) const; //is there anything that is demolished with it?
	bool DemolishPool(int nPoolID); //with the machines and foot-washing pools that no other pool uses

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
	void AddSelector(IntVec vTile, ESelector eType, int nPart, const STileData* pSurface = nullptr, const Color* pColor = nullptr);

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
	std::vector<IntVec> GetBrushTiles(IntVec vMiddle) const; //only the ones on the map that can be changed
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
	//Building and removing cost money, except while editing. The prices of the assets are in dollars
	void PayForBuilding(int nPrice) { if (!m_bEditing) m_Park.Spend(Ledger_Building, nPrice * 100LL); }
	int GetRoadPrice(const SRoad& Road, IntVec vPos) const; //0: the same road is already there
	int GetEdgePrice(const CEdgeAsset& Asset, IntVec vPos, int nEdge, const STileData& Surface) const; //the same for a railing
	bool CanPlaceEdge(IntVec vPos, int nEdge, const STileData& Surface) const;
	void UpdateFence(IntVec vPos); //the sprites of the park's fence on one tile
	void UpdateFencesAround(IntVec vPos); //the tile and the four next to it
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
	STerrainHit GetLevelHit(IntVec vScreenPos, int nLevel, int nOffset = 0) const; //the tile and edge at this point, as if the map was flat at this level (and this many pixels above it)
	void DrawRaisedRoad(const STerrainHit& Hit); //the raised road tool
	//the sprites of the supports and their railings with their slots, none if the road is on the ground
	using SlotSprite = std::pair<STileSpriteData::ETileSpriteSlot, SSpriteData>;
	std::vector<SlotSprite> GetSupportSprites(const SRoad& Road, IntVec vPos) const;
	uint8_t GetRoadConnections(const SRoad& Road, IntVec vPos) const;
	std::vector<SSpriteData> GetRoadSprites(const SRoad& Road, IntVec vPos) const;
	bool CanAddPoolTile(const CPool& Pool, IntVec vPos, uint8_t nDepth) const;
	bool CanBePoolTile(const CPool& Pool, int nHeight, IntVec vPos, uint8_t nDepth) const; //only the place, without its neighbours and the price
	//What the pool tool does with a rectangle
	struct SPoolPlan
	{
		std::vector<IntVec> m_aTiles; //these change, in the order they can be built
		std::vector<IntVec> m_aSame; //already like that
		std::vector<IntVec> m_aBlocked;
		std::vector<IntVec> m_aMachines; //the tiles of the ones to remove, and of the foot-washing pools
		std::vector<IntVec> m_aParts; //the tiles that lose only their ladders or stairs
		SPoolStatus m_Status;
	};
	bool CanPlacePoolPart(IntVec vPos, const SPoolTile& Tile, EPoolTool ePart, int nEdge) const; //only the place, without the price
	const SPlacedObject* FindPoolMachine(const CPool& Pool, IntVec vPos) const; //the pump, heater or filter on this tile, if it is next to the pool
	SPoolPlan MakePoolPlan(IntVec vFrom, IntVec vTo) const;
	void BuildPoolPlan(const SPoolPlan& Plan);
	void UpdatePoolTool(STerrainHit Hit);
	void UpdatePoolDeviceTool(const CPool& Pool, const STerrainHit& Hit);
	void UpdateFootBathTool(const CPool& Pool, const STerrainHit& Hit);
	bool IsNextToPool(const CPool& Pool, IntVec vPos) const;
	const SRoad* FindFootBath(const CPool& Pool, IntVec vPos) const; //on this tile, if the pool is next to it. nullptr: none
	int GetPoolPartsPrice(const CPool& Pool, const SPoolTile& Tile) const; //of removing the ladders and stairs of the tile
	void UpdatePoolPartTool(const CPool& Pool, const STerrainHit& Hit);
	bool AskToRemove(const SSpriteHit& Hit); //a pool or a thing that belongs to it starts the building mode, a facility with a window asks first. false: the rest, these are removed at once
	//Starts the building mode of the pool that the pump, heater or filter on this tile belongs to, or the foot-washing pool.
	//false: it is on already, or there is no such thing or pool
	bool EditPoolOf(IntVec vTile, bool bFootBath);
	const SPoolTile* FindPoolTileAt(const SSpriteHit& Hit) const; //the one this sprite belongs to, nullptr: none
	std::vector<IntVec> GetPoolThings(const CPool& Pool) const; //the tiles with the machines and foot-washing pools that only this pool uses
	void RemovePoolThing(const CPool& Pool, IntVec vTile);
	void RemoveUnderCursor(); //what the right click does: the thing there, or the pipe in the underground view
	void UpdateGhost(const STerrainHit& Hit); //only where the thing can be placed

	void AddRoad(const SRoad& Road, IntVec vPos); //at any height, without checking the place. Replaces the road of the tile at the same height
	bool HasFlatRoad(IntVec vPos, int nHeight) const;
	bool OpensTo(IntVec vPos, int nEdge, int nHeight) const; //is there a shower or the door of a building over this edge of a path?
	bool IsPathSide(IntVec vPos, int nEdge, int nHeight) const; //can a bench or trash can stand at this side of the path? Not where the guests go over it
	void UpdateRoadsAround(IntVec vPos); //the tile and all the eight around it
	void UpdateRoads(IntVec vPos); //the connections and sprites of the roads on one tile
	void UpdateRoadSprites(IntVec vPos);

	const SPoolTile* FindPoolTile(IntVec vPos, int nHeight) const; //nullptr: none (or not on the map)
	void UpdatePoolTiles(IntVec vPos); //the connections and sprites of the pools on one tile
	void UpdatePoolSprites(IntVec vPos);

	int GetPipeDepthOf(const SPipeCell& Cell) const; //see GetPipeDepth
	int GetPipeLevelAt(IntVec vTile, int nDepth) const; //the level of this depth on the tile. Below a pool it is always under its floor, above the ground it is over the things there
	const SPipe* FindPipe(const SPipeCell& Cell) const; //nullptr: none (or not on the map)
	SBox GetPipeBox(const SPipeCell& Cell) const;
	bool CanPlacePipe(const SPipeCell& Cell) const;
	bool CanPipesStay(IntVec vPos, const int* aNewHeights) const; //if the ground of the tile is changed to this. They can't get from below the ground to above it
	std::vector<SPipeCell> FindPipeRoute(const SPipeCell& From, const SPipeCell& To) const; //around everything that is in the way, empty: there is none
	int GetRoutePrice(const std::vector<SPipeCell>& aRoute, int& nNew) const; //nNew: how many pieces aren't there yet
	void AddPipe(const SPipeCell& Cell); //without checking the place and updating anything
	bool RemovePipe(const SPipeCell& Cell); //for the part of an intake or pump the whole object
	void AddWaterPart(const SPlacedObject& Object, IntVec vPos); //the part below the ground, an ordinary pipe there becomes this
	void AddOutsidePipe(const SPipeCell& Intake); //from the intake to the edge of the map, on the land that isn't the park's
	void UpdatePipeWater(); //which pipes are connected to an intake
	void UpdatePipeConnections(IntVec vPos);
	void UpdatePipesAround(IntVec vPos); //the connections and sprites on the tile and the four next to it
	void UpdatePipeSprites(IntVec vPos);
	std::vector<SSpriteData> GetPipeSprites(int nLevel, uint8_t nConnections, Color PipeColor) const;
	bool GetPipeUnderCursor(SPipeCell& Found) const; //whatever is in front of it
	SPipeCell FindPipeTarget() const; //the pipe at the mouse, or the place at the chosen depth
	void UpdatePipeTool();
	void ShowPipeRoute();

	//how much water there is if its surface is this far below the rim, in all the pools that share it
	double GetWaterVolume(const CPool& Pool, int nSurface) const;
	std::vector<const SPipe*> GetPoolPumps(const CPool& Pool, bool bWorking) const; //the ones next to it, each of them once. bWorking: without the broken ones
	void UpdateMachines(); //the signs over the broken ones
	void UpdateShowers(); //the water in the ones that are used
	void UpdateTrashCans(); //the trash on the full ones
	void UpdatePoolWater(); //filling and draining, and shows the changes on the tiles
	void MarkWalkChanged(IntVec vPos) { m_WalkMap.MarkChanged(vPos); } //the roads or railings of this tile changed
	void UpdateWalkMap(); //if something changed: the walk map, the guests on it and the debug view
	void UpdateDestinations(); //where the guests can get to the facilities, pools and sunbathing areas from
	void RemoveFacility(IntVec vTile); //with its window. The object itself has to be removed too
	void UpdateRegionView(); //the debug view

	IntVec m_vSize;
	void ClearMap(IntVec vSize); //everything is gone from it, with the park, the guests and the staff
	void AddMissingTypes(); //the types that aren't in the lists of this map yet, an older level doesn't know the new ones

	bool m_bEditing = false;
	bool m_bLevelEditor = false;
	std::string m_sLevelName;
	TDataLink<CEdgeAsset> m_ParkFence;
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
	int m_nEditedPool = 0; //the ID for EInteraction_PoolEdit
	EPoolTool m_ePoolTool = EPoolTool::Shallow;
	IntVec m_vPoolFrom = { -1,-1 }; //the pool tool is dragged from here, it is built when the button is released
	SPoolStatus m_PoolStatus;
	std::vector<TDataLink<CPoolAsset>> m_aPoolTypes; //the pool types used on this map
	uint8_t m_nPoolToBuild = 0;
	bool m_bDrawing = false; //the mouse button is held since it was pressed on the map
	IntVec m_vLastDrawnTile = { -1,-1 }; //the last tile of the drawing

	std::vector<std::vector<SPipe>> m_aPipes; //the pipes of each tile, from the bottom up
	TDataLink<CPipeAsset> m_PipeType;
	bool m_bPipesChanged = true; //for UpdatePipeWater
	int m_nPipeDepth = 3; //this is below the pools too
	bool m_bUnderground = false;
	bool m_bPipeDragged = false; //from m_PipeFrom, it is built when the button is released
	SPipeCell m_PipeFrom;
	SPipeCell m_PipeTarget; //the end of m_aPipeRoute
	SPipeCell m_PipeRouteFrom; //the start of it
	std::vector<SPipeCell> m_aPipeRoute; //what would be built now
	bool m_bPipeRouteChanged = true; //something on the map changed, it has to be searched again
	SPipeStatus m_PipeStatus;
	bool m_bPipeShift = false; //the mouse changes the depth
	int m_nPipeShiftY = 0; //the mouse in the last frame, on the screen
	double m_fPipeShift = 0; //the pixels of the view since the last level

	int m_nBrushSize = 1;
	bool m_bLandSmooth = true;
	uint8_t m_nGroundToPaint = 0;
	bool m_bOwnedToPaint = true;
	bool m_bLandDragged = false;
	STerrainHit m_LandDragHit; //where the land was pressed
	int m_nLandDragY = 0; //the mouse in the last frame, on the screen
	double m_fLandDrag = 0; //how far the mouse went up since the last step, in the pixels of the view
	//the ground types used on this map, the tiles refer to them by index (STileData::m_nTileType)
	std::vector<TDataLink<CTileAsset>> m_aTileTypes;
	TDataLink<CCliffAsset> m_CliffType;
	TDataLink<CTileAsset> m_SelectorType;
	const CAsset* m_pAssetToBuild = nullptr;
	int m_nBuildingSide = 2; //where the door of the next building will be
	int GetRotationToBuild(const STerrainHit& Hit) const; //of m_pAssetToBuild
	const CEdgeAsset* m_pEdgeToBuild = nullptr;
	STileData m_EdgeSurface; //what is under the mouse while railings are built
	EInteractionMode m_eMode = EInteraction_Select;
	CPark m_Park;
	CWalkMap m_WalkMap;
	CGuests m_Guests; //after m_WalkMap, m_Park and m_Renderer, it uses them
	CStaff m_Staff; //the same
	double m_fGuestRate = 0;
	double CountPoolScenery(const CPool& Pool) const;
	double m_fSunAppeal = 0; //the sum of the sunbathing tiles, counted in UpdateDestinations
	int m_nSunDestination = -1; //in the walk map
	static const int s_nNormalSpeed = 3;
	int m_nGameSpeed = s_nNormalSpeed; //an index into the speeds, 0 is paused
	int m_nWalkView = 0; //0: off, 1: regions, 2+: the field of a destination
};