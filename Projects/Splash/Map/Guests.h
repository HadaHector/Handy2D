#pragma once
#include "WalkMap.h"
#include <random>

class CTiledMapRenderer;

//The guests, in arrays: one element for each guest in every array. 
struct SGuestList
{
	std::vector<Vec> m_aPos; //on the map, in tiles: tile x,y is from x to x+1
	std::vector<Vec> m_aTarget; //where it walks now, on its tile or the next one
	std::vector<int16_t> m_aLevel; //the surface it is on, on the tile of m_aPos
	std::vector<int16_t> m_aTargetLevel; //the surface of the target
	std::vector<int8_t> m_aDirection; //the edge it went over last, it likes to go on that way. -1: none
	std::vector<float> m_aWait; //seconds it still stands there
	std::vector<uint8_t> m_aLook; //which image
	std::vector<int16_t> m_aDestination; //where it goes, an index into CWalkMap::GetDestinations(). -1: it just walks around
	std::vector<uint8_t> m_aSlack; //how many steps it can still go out of the shortest way, on the way to its destination
	std::vector<float> m_aLane; //how far right of the middle of the tiles it likes to walk, in tiles
	std::vector<uint8_t> m_aVisits; //how many places it still goes to before it leaves

	size_t GetCount() const { return m_aPos.size(); }
	void Clear();
	void Add(Vec vPos, int nLevel, uint8_t nLook);
	void Remove(size_t nGuest); //the last one is moved to its place
};

//The guests: they come at the exits, go to a few destinations by their distance fields, and leave.
//Each frame it moves them and fills the renderer's guest lists.
class CGuests
{
public:
	CGuests(const CWalkMap& WalkMap, CTiledMapRenderer& Renderer) : m_WalkMap(WalkMap), m_Renderer(Renderer) {}

	void Add(int nCount); //at random exits, if there are any. The walk map has to be up to date
	void Clear() { m_List.Clear(); }
	size_t GetCount() const { return m_List.GetCount(); }
	void SetArrivalRate(float fPerSecond) { m_fArrivalRate = fPerSecond; } //new guests come at the exits
	void OnWalkMapChanged(); //the ones whose road is gone go to an other one, the ones whose next tile is gone choose again
	void Update(float fFrame); //fFrame: the seconds of the game in this frame, 0: paused
private:
	void PickDestination(size_t nGuest); //a random one it can get to from where it is
	bool PickTarget(size_t nGuest); //false: it left the map
	void CountCrowd(); //m_aSurfaceCrowd, and the guests by tiles
	void Separate(float fFrame); //pushes the ones that are too close apart
	void Show(); //puts them into the renderer's lists

	const CWalkMap& m_WalkMap;
	CTiledMapRenderer& m_Renderer;
	SGuestList m_List;
	float m_fArrivalRate = 0; //guests per second
	float m_fArrival = 0; //when it gets to 1, a guest comes
	std::vector<uint16_t> m_aSurfaceCrowd; //by surface index: the guests on it and the ones going there, counted every frame
	std::vector<int> m_aBucketStart, m_aBucketGuests; //the guests of tile i are m_aBucketGuests[m_aBucketStart[i]] to [m_aBucketStart[i+1]], made every frame
	std::mt19937 m_Random{ std::random_device{}() };
};
