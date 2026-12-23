#pragma once
#include "Handy2D.h"

//The water of a pool. It is a separate object, because connected pools will share their water.
struct SPoolWater
{
	double m_fAmount = 0; //1 is the water on one tile, one pixel deep
	double m_fDirt = 0; //0: clean, 1: completely dirty
	double m_fTemperature = 0; //in Celsius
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
	//Pools with a different kind of water are different attractions
	enum EKind { Kind_Cool, Kind_Warm, Kind_Hot, Kind_Count };
	static EKind GetKind(double fTemperature) { return fTemperature < 30 ? Kind_Cool : fTemperature < 35 ? Kind_Warm : Kind_Hot; }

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
	bool IsConnectedWithout(const std::vector<IntVec>& aRemoved) const; //would the pool stay in one piece without these tiles?

	void StartFilling();
	void StartDraining();
	//Moves the water while it is being filled or drained. fCapacity: the amount of water when it is full, fFillRate: the water per second from its pumps,
	//fTemperature: of the new water.
	//Returns how much new water it got
	double Update(double fSeconds, double fCapacity, double fFillRate, double fTemperature);
	//Lets out some of the water of a full pool, and fills the same amount of new water in. fFillRate: its pumps can't do more than this.
	//Returns how much new water it got
	double ReplaceWater(double fSeconds, double fFillRate, double fTemperature);
	//The water gets colder or warmer by the weather, and warmer by the heaters until it has its target. fOutside: the temperature there,
	//fHeatPower: how much water the heaters warm by one degree in a second. Returns the heat it used from them
	double UpdateTemperature(double fSeconds, double fOutside, double fHeatPower);
	void FillAtOnce(double fCapacity); //with warm water
	void Restore(EPoolState eState, const SPoolWater& Water); //after loading

	//The swimmers make the water dirty, the filters clean it. fCleanRate: this much water goes through the filters in a second
	//fSwimmers: how many there are, one who washed before counts less
	void UpdateDirt(double fSeconds, double fSwimmers, double fCleanRate);

	static const int s_nMinTarget = 15, s_nMaxTarget = 38;
	static const int s_nComfortable = 25; //in Celsius, warm enough for all the guests
	int GetTargetTemperature() const { return m_nTarget; } //the heaters stop there
	void SetTargetTemperature(int nTarget);
	static const int s_nMaxReplacement = 20;
	int GetReplacement() const { return m_nReplacement; } //water per second
	void SetReplacement(int nReplacement);

	//How full it is: the guests in it and on their way to it, for every tile
	void SetGuests(int nSwimming, int nComing) { m_nSwimming = nSwimming; m_nComing = nComing; } //counted in every frame
	double GetDensity() const { return GetSwimmerDensity() + (m_aTiles.empty() ? 0 : (double)m_nComing / m_aTiles.size()); }
	double GetSwimmerDensity() const { return m_aTiles.empty() ? 0 : (double)m_nSwimming / m_aTiles.size(); } //only the ones in it

	int m_nHeight = 0; //level of the ground around it, set by the first tile
	//what the tiles show now, the map updates them when these change
	int m_nShownSurface = 0; //how far the surface of the water is below the rim, in pixels. Tiles with a higher floor are dry
	int m_nShownDirt = 0; //in percent
	bool m_bShownOpen = false; //can the guests swim in it?
	int m_nDestination = -1; //in the walk map, -1: not made yet
	double m_fScenery = 0; //of the tiles around it on average, updated by the map in every frame
private:
	int m_nID;
	uint8_t m_nPoolType;
	std::string m_sName;
	EPoolState m_eState = EPoolState::Empty;
	std::vector<IntVec> m_aTiles;
	std::shared_ptr<SPoolWater> m_pWater;
	int m_nTarget = 28;
	int m_nReplacement = 0;
	int m_nSwimming = 0, m_nComing = 0;
};
