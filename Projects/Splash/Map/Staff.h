#pragma once
#include "Handy2D.h"
#include <random>
#include <string>
#include <vector>

class CTiledMap;
class CTiledMapRenderer;
class CWalkMap;
class CPark;
struct SWalkSurface;

//Someone who works in the park. Only mechanics for now
struct SWorker
{
	int m_nID = 0;
	std::string m_sName;
	Vec m_vPos; //in tiles
	int m_nLevel = 0; //of the surface it is on
	Vec m_vTarget; //it walks there, always on this tile or on one next to it
	int m_nTargetLevel = 0;
	int m_nDirection = -1; //the edge of its last step
	float m_fWait = 0; //seconds until it goes on
	int m_nMachine = 0; //the ID of the one it goes to or repairs, 0: it has nothing to do
	bool m_bRepairing = false; //it is there
	bool m_bFired = false; //it only walks home, and isn't on the list any more
};

//The staff: hiring, wages, and what they do. The mechanics walk around in the park until a machine breaks, then the nearest one goes there.
//They walk on the walk map like the guests.
class CStaff
{
public:
	CStaff(const CTiledMap& Map, const CWalkMap& WalkMap, CTiledMapRenderer& Renderer, CPark& Park) : m_Map(Map), m_WalkMap(WalkMap), m_Renderer(Renderer), m_Park(Park) {}

	static const int s_nMechanicWage = 400; //dollars in a month

	bool Hire(); //a mechanic, it starts at an entrance. false: there is no path in the park
	void Fire(int nID); //it goes home
	const std::vector<SWorker>& GetWorkers() const { return m_aWorkers; } //also the fired ones, until they are gone
	const SWorker* GetWorker(int nID) const; //nullptr: it doesn't work here (any more)
	std::string GetStatus(const SWorker& Worker) const;
	int CountUnreachable() const; //the broken machines that no mechanic can get to

	void Restore(const SWorker& Worker); //after loading
	void Clear() { m_aWorkers.clear(); m_nLastID = 0; }
	void OnWalkMapChanged(); //the ones whose road is gone start again at an entrance
	void Update(float fFrame); //after the guests, it adds the staff to their pictures. fFrame: the seconds of the game in this frame, 0: paused
private:
	void AssignJobs();
	bool Move(SWorker& Worker, float fFrame); //false: it went home
	bool PickStep(SWorker& Worker); //the next tile. false: it went home
	bool PutToStart(SWorker& Worker); //false: there is no place
	uint16_t GetDistance(const SWorker& Worker, int nDestination) const; //in steps, 0xFFFF: no way
	const SWalkSurface* GetSurface(const SWorker& Worker) const;
	void Show(); //puts them into the renderer's lists of the guests
	float Random(float fFrom, float fTo) { return std::uniform_real_distribution<float>(fFrom, fTo)(m_Random); }

	const CTiledMap& m_Map;
	const CWalkMap& m_WalkMap;
	CTiledMapRenderer& m_Renderer;
	CPark& m_Park;
	std::vector<SWorker> m_aWorkers;
	int m_nLastID = 0;
	std::mt19937 m_Random{ std::random_device{}() };
};
