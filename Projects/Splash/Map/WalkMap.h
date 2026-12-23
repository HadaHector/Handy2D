#pragma once
#include "Handy2D.h"
#include <algorithm>
#include <vector>

class CTiledMap;

//the next tile over edge i of a tile
extern const IntVec g_aWalkDirections[4];

//A point of the next tile over this edge. fSide: across the way, from left to right, fAlong: along it, both from 0 to 1.
//From a point inside this tile the way goes over the shared edge only, not through a third tile
Vec GetStepPoint(IntVec vTile, int nEdge, float fSide, float fAlong);

//Where guests can walk: one surface for every road of a tile (roads and floors are the same) and for every tile of a pool, with its links
//to the next tiles. The links lead out of the water but never into it, so no way goes through a pool. Going in is a link of its own kind.
//It is made from the roads, pools and railings (CWalkMap::Update), the guests never look at the roads themselves.
struct SWalkSurface
{
	int16_t m_nLevel = 0; //the m_nHeight of the road: its level, the lower end on a slope
	int8_t m_nSlope = -1; //-1: flat, 0-3: the edge it goes up to
	uint8_t m_nLinks = 0; //bit i: the guests can go over edge i
	uint8_t m_nWaterLinks = 0; //bit i: there is water over edge i, the swimmers can go in
	int16_t m_aNextLevel[4] = {}; //the level of the surface they get to on the next tile, if there is a link of either kind
	uint8_t m_nEntries = 0; //bit i: there is a ladder or stairs at edge i, between the water and the land
	int m_nPoolID = 0; //of the water, 0: this is not a pool
	uint8_t m_nRegion = 0; //its region in its chunk
	bool m_bWater = false; //a tile of a pool, m_nLevel is its rim
	bool m_bSwimming = false; //only in the water: the pool is full, the guests can swim there
	float m_fWashing = 0; //of a foot-washing pool, how much of their dirt the guests lose
	bool m_bSunbathing = false; //the guests can lie down here
	int8_t m_nTakenSide = -1; //there is a bench or trash can at this edge, the guests keep away from it. -1: none
	uint8_t m_nWaterDepth = 0; //how far the water is below the rim, in pixels

	bool HasLink(int nEdge) const { return (m_nLinks & (1 << nEdge)) != 0; }
	bool HasWaterLink(int nEdge) const { return (m_nWaterLinks & (1 << nEdge)) != 0; }
	bool HasEntry(int nEdge) const { return (m_nEntries & (1 << nEdge)) != 0; }
	float GetHeight(float u, float v) const; //in levels, at a point of the tile: u and v go from 0 to 1, from corner 0 to corners 1 and 3
};

//The walk map is cut into chunks of s_nWalkChunkSize x s_nWalkChunkSize tiles, a change only makes its chunks again.
//A region is a group of surfaces in one chunk that are connected inside the chunk: a short path, a wide road, a plaza, a part of a bridge.
//The guests can go between regions through portals. Regions are known everywhere by their ID: chunk index * 256 + their index in the chunk.
static const int s_nWalkChunkSize = 8;

//Getting in or out of a pool without a ladder or stairs is like this many more steps, so the guests look for a ladder that is near
static const int s_nPlainEdgeCost = 8;

struct SWalkRegion
{
	int m_nSurfaces = 0;
	std::vector<int> m_aPortals; //indices into CWalkMap::GetPortals()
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

enum class EDestinationType
{
	Unused, //what it was is gone
	Exit, //the exits of the map: the guests only go there to leave
	Facility,
	Pool,
	SunArea, //every place for sunbathing
	Machine //the pumps, heaters and filters, only the staff goes there
};

//A place the guests can go to: one or more surfaces (tile and level).
//Its distance field says for every surface of the walk map how many steps it is from there, so a guest only looks at the tiles next to it.
struct SDestination
{
	std::vector<std::pair<IntVec, int>> m_aPlaces;
	std::vector<uint8_t> m_aCosts; //of the places, at most s_nPlainEdgeCost: the distance starts from this there. Empty: 0 for all of them
	std::vector<uint16_t> m_aDistance; //by the index of the surface in the whole walk map (CWalkMap::GetSurfaceIndex), 0xFFFF: no way there
	EDestinationType m_eType = EDestinationType::Unused;
	int m_nObjectID = 0; //the ID of the facility, pool or machine
	std::string m_sName; //for the windows
	double m_fTemperature = 0, m_fDirt = 0; //of the water of a pool

	bool HasEntry() const { return std::find(m_aCosts.begin(), m_aCosts.end(), 0) != m_aCosts.end(); } //has the pool a ladder or stairs that the guests can use?
};

//Where the guests can walk, made from the map's roads and railings: the surfaces in chunks, their regions and portals,
//and the destinations with their distance fields. The guests use only this, never the roads themselves.
class CWalkMap
{
public:
	CWalkMap(const CTiledMap& Map) : m_Map(Map) {}

	void MarkChanged(IntVec vPos); //the roads or railings of this tile changed: its chunk, and the chunks next to it
	void MarkAllChanged() { m_aChunks.clear(); m_bChanged = true; } //everything is made again, like after a load
	bool IsChanged() const { return m_bChanged; }
	void Update(); //makes the changed chunks again, then the portals, the exits and the fields

	const CTiledMap& GetMap() const { return m_Map; }
	IntVec GetSize() const { return m_vSize; }
	const SWalkSurface* FindSurface(IntVec vPos, int nLevel) const; //nullptr: none (or not on the map)
	int GetSurfaceIndex(IntVec vPos, int nLevel) const; //in the whole walk map, -1: none
	int GetSurfaceCount() const { return m_aChunkSurfaceStart.empty() ? 0 : m_aChunkSurfaceStart.back(); }
	std::vector<std::pair<IntVec, int>> GetPlaces() const; //every surface: its tile and level
	int GetChunkIndex(IntVec vPos) const { return (vPos.y / s_nWalkChunkSize) * m_vChunks.x + vPos.x / s_nWalkChunkSize; }
	int GetRegionID(IntVec vPos, const SWalkSurface& Surface) const { return GetChunkIndex(vPos) * 256 + Surface.m_nRegion; }
	const std::vector<SWalkChunk>& GetChunks() const { return m_aChunks; }
	const std::vector<SPortal>& GetPortals() const { return m_aPortals; }

	//Returns its index, that stays the same and isn't used again. It has no places yet
	int AddDestination(EDestinationType eType, int nObjectID, const std::string& sName);
	void SetDestinationPlaces(int nDestination, const std::vector<std::pair<IntVec, int>>& aPlaces, const std::vector<uint8_t>& aCosts = {}); //surfaces: tile and level
	void SetDestinationWater(int nDestination, double fTemperature, double fDirt)
	{
		if (nDestination < 0) return;
		m_aDestinations[nDestination].m_fTemperature = fTemperature;
		m_aDestinations[nDestination].m_fDirt = fDirt;
	}
	void RemoveDestination(int nDestination); //it becomes unused
	void ClearDestinations();
	const std::vector<SDestination>& GetDestinations() const { return m_aDestinations; }
	int GetExitDestination() const { return m_nExitDestination; } //-1: before the first update
private:
	void UpdateChunk(int nChunk); //its surfaces and regions
	void UpdatePortals();
	void UpdateField(SDestination& Destination);

	const CTiledMap& m_Map;
	IntVec m_vSize;
	std::vector<SWalkChunk> m_aChunks;
	IntVec m_vChunks; //how many chunks there are in each direction
	std::vector<SPortal> m_aPortals;
	bool m_bChanged = true; //a chunk changed
	std::vector<int> m_aChunkSurfaceStart; //the index of the first surface of each chunk in the whole walk map, and the count of all at the end
	std::vector<SDestination> m_aDestinations;
	//The exits are the surfaces on the border of the map, one destination has all of them, so its field leads to the nearest one
	int m_nExitDestination = -1;
};
