#pragma once
#include "Handy2D.h"

//The water of a pool. It is a separate object, because connected pools will share their water.
struct SPoolWater
{
	double m_fAmount = 0; //1 is the water on one tile, one pixel deep
	double m_fDirt = 0; //0: clean, 1: completely dirty
};

enum class EPoolState
{
	Empty,
	Filling,
	Filled,
	Draining
};

//A pool: its tiles, its state and its water. What is on a tile is stored in the map (SPoolTile), that refers to its pool by ID.
class CPool
{
public:
	CPool(int nID, uint8_t nPoolType);

	int GetID() const { return m_nID; }
	uint8_t GetPoolType() const { return m_nPoolType; } //index into CTiledMap::m_aPoolTypes
	const std::string& GetName() const { return m_sName; }
	void SetName(const std::string& sName) { m_sName = sName; }
	EPoolState GetState() const { return m_eState; }
	const std::shared_ptr<SPoolWater>& GetWater() const { return m_pWater; }

	bool CanChangeTiles() const { return m_eState == EPoolState::Empty; }
	const std::vector<IntVec>& GetTiles() const { return m_aTiles; }
	void AddTile(IntVec vPos) { m_aTiles.push_back(vPos); }
	void RemoveTile(IntVec vPos);
	bool IsConnectedWithout(IntVec vPos) const; //would the pool stay in one piece without this tile?

	void StartFilling();
	void StartDraining();
	//Moves the water while it is being filled or drained. fCapacity: the amount of water when it is full
	void Update(double fSeconds, double fCapacity);
	void FillAtOnce(double fCapacity);
	void Restore(EPoolState eState, double fWater, double fDirt); //after loading

	int m_nHeight = 0; //level of the ground around it, set by the first tile
	//what the tiles show now, the map updates them when these change
	int m_nShownSurface = 0; //how far the surface of the water is below the rim, in pixels. Tiles with a higher floor are dry
	int m_nShownDirt = 0; //in percent
private:
	int m_nID;
	uint8_t m_nPoolType;
	std::string m_sName;
	EPoolState m_eState = EPoolState::Empty;
	std::vector<IntVec> m_aTiles;
	std::shared_ptr<SPoolWater> m_pWater;
};
