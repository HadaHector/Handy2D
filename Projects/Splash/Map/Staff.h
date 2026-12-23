#pragma once
#include "Handy2D.h"
#include "IO/EnumStrings.h"
#include <random>
#include <string>
#include <vector>

class CTiledMap;
class CTiledMapRenderer;
class CWalkMap;
class CPark;
struct SWalkSurface;

enum class EStaffJob
{
	Mechanic, //repairs the machines
	Handyman, //picks up the trash and empties the trash cans
	Count
};

ENUM_STRINGS(EStaffJob,
	{ EStaffJob::Mechanic, "mechanic" },
	{ EStaffJob::Handyman, "handyman" }
)

//Someone who works in the park
struct SWorker
{
	int m_nID = 0;
	std::string m_sName;
	EStaffJob m_eJob = EStaffJob::Mechanic;
	Vec m_vPos; //in tiles
	int m_nLevel = 0; //of the surface it is on
	Vec m_vTarget; //it walks there, always on this tile or on one next to it
	int m_nTargetLevel = 0;
	int m_nDirection = -1; //the edge of its last step
	float m_fWait = 0; //seconds until it goes on
	int m_nMachine = 0; //the ID of the one it goes to or repairs, 0: it has nothing to do
	bool m_bRepairing = false; //it is there
	//of a handyman:
	IntVec m_vCleaned; //the tile with trash or a trash can it goes to or works on, with its level. The others leave it to this one
	int m_nCleanedLevel = 0;
	bool m_bCleaning = false; //has it a tile like that?
	int m_nEmptied = 0; //the ID of the trash can it is emptying, 0: it doesn't do that
	float m_fWork = 0; //seconds until it is ready with the trash can or a piece of trash, 0: it isn't working now
	bool m_bFired = false; //it only walks home, and isn't on the list any more
};

//The staff: hiring, wages, and what they do. The mechanics walk around in the park until a machine breaks, then the nearest one goes there.
//The handymen walk around too, but they only do what they see in a few steps from them.
//They walk on the walk map like the guests.
class CStaff
{
public:
	CStaff(const CTiledMap& Map, const CWalkMap& WalkMap, CTiledMapRenderer& Renderer, CPark& Park) : m_Map(Map), m_WalkMap(WalkMap), m_Renderer(Renderer), m_Park(Park) {}

	static int GetWage(EStaffJob eJob); //dollars in a month
	int GetWages() const; //of all of them

	bool Hire(EStaffJob eJob); //it starts at an entrance. false: there is no path in the park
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
	void Clean(SWorker& Worker); //the work of a handyman is ready
	bool LookForTrash(SWorker& Worker, int& nEdge); //of a handyman. true: there is something to do, at its place (it starts that) or in the direction of nEdge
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
