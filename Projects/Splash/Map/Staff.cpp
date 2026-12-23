#include "Staff.h"
#include "TiledMap.h"
#include "Assets/Asset.h"
#include <cmath>

namespace
{
	const float g_fWorkerSpeed = 0.9f; //tiles per second, a bit faster than the guests
	const uint16_t g_nFar = 0xFFFF;
	enum EStaffLook { StaffLook_Standing, StaffLook_Working, StaffLook_Count }; //side by side in the image
	const int g_nJobs = (int)EStaffJob::Count;
	const int g_aWages[g_nJobs] = { 400, 300 };
	const char* g_aJobNames[g_nJobs] = { "Mechanic", "Handyman" };
	const char* g_aJobImages[g_nJobs] = { "resources/guests/mechanic.png", "resources/guests/handyman.png" };

	const int g_nSight = 5; //steps, how far the handymen see the trash
	const float g_fPickUpTime = 1.2f, g_fEmptyTime = 4; //seconds
	const float g_fWorthEmptying = 0.5f; //they empty the trash cans that are at least this full
	const float g_fReach = 0.1f; //tiles, they pick up the trash from here

	IntVec GetTile(Vec vPos) { return{ (int)std::floor(vPos.x), (int)std::floor(vPos.y) }; }
}

int CStaff::GetWage(EStaffJob eJob)
{
	return g_aWages[(int)eJob];
}

int CStaff::GetWages() const
{
	int nSum = 0;
	for (const SWorker& Worker : m_aWorkers)
	{
		if (!Worker.m_bFired) nSum += GetWage(Worker.m_eJob);
	}
	return nSum;
}

const SWorker* CStaff::GetWorker(int nID) const
{
	for (const SWorker& Worker : m_aWorkers)
	{
		if (Worker.m_nID == nID && !Worker.m_bFired) return &Worker;
	}
	return nullptr;
}

const SWalkSurface* CStaff::GetSurface(const SWorker& Worker) const
{
	return m_WalkMap.FindSurface(GetTile(Worker.m_vPos), Worker.m_nLevel);
}

uint16_t CStaff::GetDistance(const SWorker& Worker, int nDestination) const
{
	if (nDestination < 0 || nDestination >= (int)m_WalkMap.GetDestinations().size()) return g_nFar;
	const std::vector<uint16_t>& aDistance = m_WalkMap.GetDestinations()[nDestination].m_aDistance;
	const int nIndex = m_WalkMap.GetSurfaceIndex(GetTile(Worker.m_vPos), Worker.m_nLevel);
	return nIndex >= 0 && nIndex < (int)aDistance.size() ? aDistance[nIndex] : g_nFar;
}

bool CStaff::PutToStart(SWorker& Worker)
{
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (const auto& Item : m_Park.GetFacilities())
	{
		const SFacility& Facility = Item.second;
		if (Facility.GetInfo().m_eType == EFacilityType::Entrance && m_WalkMap.FindSurface(Facility.m_vTile, Facility.m_nLevel)) aPlaces.push_back({ Facility.m_vTile, Facility.m_nLevel });
	}
	if (aPlaces.empty())
	{
		//anywhere in the park
		for (const std::pair<IntVec, int>& Place : m_WalkMap.GetPlaces())
		{
			if (m_Map.IsOwned(Place.first) && !m_WalkMap.FindSurface(Place.first, Place.second)->m_bWater) aPlaces.push_back(Place);
		}
	}
	if (aPlaces.empty()) return false;

	const std::pair<IntVec, int>& Place = aPlaces[std::uniform_int_distribution<size_t>(0, aPlaces.size() - 1)(m_Random)];
	Worker.m_vPos = Vec(Place.first.x + Random(0.3f, 0.7f), Place.first.y + Random(0.3f, 0.7f));
	Worker.m_nLevel = Place.second;
	Worker.m_vTarget = Worker.m_vPos;
	Worker.m_nTargetLevel = Worker.m_nLevel;
	Worker.m_nDirection = -1;
	Worker.m_bRepairing = false;
	Worker.m_bCleaning = false;
	Worker.m_fWork = 0;
	return true;
}

bool CStaff::Hire(EStaffJob eJob)
{
	SWorker Worker;
	Worker.m_eJob = eJob;
	if (!PutToStart(Worker)) return false;
	Worker.m_nID = ++m_nLastID;
	for (int n = 1; Worker.m_sName.empty(); ++n)
	{
		const std::string sName = std::string(g_aJobNames[(int)eJob]) + " " + std::to_string(n);
		const bool bUsed = std::any_of(m_aWorkers.begin(), m_aWorkers.end(), [&](const SWorker& Other) { return !Other.m_bFired && Other.m_sName == sName; });
		if (!bUsed) Worker.m_sName = sName;
	}
	m_aWorkers.push_back(Worker);
	return true;
}

void CStaff::Restore(const SWorker& Worker)
{
	m_aWorkers.push_back(Worker);
	m_aWorkers.back().m_vTarget = Worker.m_vPos;
	m_aWorkers.back().m_nTargetLevel = Worker.m_nLevel;
	m_nLastID = (std::max)(m_nLastID, Worker.m_nID);
}

void CStaff::Fire(int nID)
{
	for (SWorker& Worker : m_aWorkers)
	{
		if (Worker.m_nID != nID) continue;
		Worker.m_bFired = true;
		Worker.m_bRepairing = false;
		Worker.m_nMachine = 0;
		Worker.m_bCleaning = false;
		Worker.m_fWork = 0;
		Worker.m_fWait = 0;
	}
}

std::string CStaff::GetStatus(const SWorker& Worker) const
{
	if (Worker.m_eJob == EStaffJob::Handyman)
	{
		if (Worker.m_fWork > 0) return Worker.m_nEmptied != 0 ? "Emptying a trash can" : "Picking up trash";
		return Worker.m_bCleaning ? "Going to clean up" : "Looking for trash";
	}
	const auto it = m_Park.GetMachines().find(Worker.m_nMachine);
	if (it == m_Park.GetMachines().end()) return "Nothing to do";
	return (Worker.m_bRepairing ? "Repairing the " : "Going to the ") + it->second.GetName();
}

void CStaff::AssignJobs()
{
	for (const auto& Item : m_Park.GetMachines())
	{
		const SMachine& Machine = Item.second;
		if (!Machine.m_bBroken) continue;
		SWorker* pNearest = nullptr;
		uint16_t nLeast = g_nFar;
		for (SWorker& Worker : m_aWorkers)
		{
			if (Worker.m_nMachine == Machine.m_nID)
			{
				pNearest = nullptr; //someone is on it already
				break;
			}
			if (Worker.m_bFired || Worker.m_eJob != EStaffJob::Mechanic || Worker.m_nMachine != 0) continue;
			const uint16_t nDistance = GetDistance(Worker, Machine.m_nDestination);
			if (nDistance >= nLeast) continue;
			nLeast = nDistance;
			pNearest = &Worker;
		}
		if (!pNearest) continue;
		pNearest->m_nMachine = Machine.m_nID;
		pNearest->m_fWait = 0;
	}
}

int CStaff::CountUnreachable() const
{
	int nCount = 0;
	for (const auto& Item : m_Park.GetMachines())
	{
		if (!Item.second.m_bBroken) continue;
		bool bAny = false, bReached = false;
		for (const SWorker& Worker : m_aWorkers)
		{
			if (Worker.m_bFired || Worker.m_eJob != EStaffJob::Mechanic) continue;
			bAny = true;
			if (GetDistance(Worker, Item.second.m_nDestination) != g_nFar) bReached = true;
		}
		if (bAny && !bReached) ++nCount;
	}
	return nCount;
}

bool CStaff::Move(SWorker& Worker, float fFrame)
{
	SMachine* pMachine = m_Park.GetMachine(Worker.m_nMachine);
	if (Worker.m_nMachine != 0 && (!pMachine || !pMachine->m_bBroken))
	{
		//it was removed
		Worker.m_nMachine = 0;
		Worker.m_bRepairing = false;
	}
	if (Worker.m_bRepairing)
	{
		pMachine->m_fRepaired += fFrame / (std::max)(1.0, pMachine->m_pAsset->GetRepairTime());
		if (pMachine->m_fRepaired < 1) return true;
		pMachine->m_bBroken = false;
		pMachine->m_fRepaired = 0;
		pMachine->m_fAge = 0;
		Worker.m_nMachine = 0;
		Worker.m_bRepairing = false;
		Worker.m_fWait = 1;
		return true;
	}
	if (Worker.m_fWork > 0)
	{
		Worker.m_fWork -= fFrame;
		if (Worker.m_fWork <= 0) Clean(Worker);
		return true;
	}
	if (Worker.m_fWait > 0)
	{
		Worker.m_fWait -= fFrame;
		return true;
	}

	const float fStep = g_fWorkerSpeed * fFrame;
	const float dx = Worker.m_vTarget.x - Worker.m_vPos.x, dy = Worker.m_vTarget.y - Worker.m_vPos.y;
	const float fDistance = std::sqrt(dx * dx + dy * dy);
	if (fDistance <= fStep)
	{
		Worker.m_vPos = Worker.m_vTarget;
		Worker.m_nLevel = Worker.m_nTargetLevel;
		return PickStep(Worker);
	}
	const IntVec vOldTile = GetTile(Worker.m_vPos);
	Worker.m_vPos = Vec(Worker.m_vPos.x + dx / fDistance * fStep, Worker.m_vPos.y + dy / fDistance * fStep);
	if (GetTile(Worker.m_vPos) != vOldTile) Worker.m_nLevel = Worker.m_nTargetLevel; //over the edge it is on the surface of the target
	return true;
}

void CStaff::Clean(SWorker& Worker)
{
	Worker.m_fWork = 0;
	if (Worker.m_nEmptied != 0)
	{
		if (SFacility* pTrashCan = m_Park.GetFacility(Worker.m_nEmptied)) pTrashCan->m_nTrash = 0;
		Worker.m_nEmptied = 0;
		return;
	}
	//the piece at its feet, if that is still there
	std::vector<SLitter>& aLitter = m_Park.GetLitter();
	const auto it = std::find_if(aLitter.begin(), aLitter.end(), [&](const SLitter& Litter)
	{
		return Litter.m_nLevel == Worker.m_nLevel && GetTile(Litter.m_vPos) == GetTile(Worker.m_vPos)
			&& std::abs(Litter.m_vPos.x - Worker.m_vPos.x) <= g_fReach && std::abs(Litter.m_vPos.y - Worker.m_vPos.y) <= g_fReach;
	});
	if (it != aLitter.end()) aLitter.erase(it);
}

bool CStaff::LookForTrash(SWorker& Worker, int& nEdge)
{
	Worker.m_bCleaning = false;

	//the surfaces near it, the nearest ones first
	struct SPlace
	{
		IntVec m_vTile;
		int m_nLevel;
		int m_nSteps;
		int m_nFirstEdge; //the first step to it
	};
	std::vector<SPlace> aPlaces = { { GetTile(Worker.m_vPos), Worker.m_nLevel, 0, -1 } };
	for (size_t i = 0; i < aPlaces.size(); ++i)
	{
		const SPlace Place = aPlaces[i];
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(Place.m_vTile, Place.m_nLevel);
		if (!pSurface) continue;

		const bool bTaken = std::any_of(m_aWorkers.begin(), m_aWorkers.end(), [&](const SWorker& Other)
		{
			return &Other != &Worker && Other.m_bCleaning && Other.m_vCleaned == Place.m_vTile && Other.m_nCleanedLevel == Place.m_nLevel;
		});
		if (!bTaken)
		{
			const SLitter* pNearest = nullptr; //on this tile
			float fLeast = 0;
			for (const SLitter& Litter : m_Park.GetLitter())
			{
				if (Litter.m_nLevel != Place.m_nLevel || GetTile(Litter.m_vPos) != Place.m_vTile) continue;
				const float dx = Litter.m_vPos.x - Worker.m_vPos.x, dy = Litter.m_vPos.y - Worker.m_vPos.y;
				const float fDistance = dx * dx + dy * dy;
				if (pNearest && fDistance >= fLeast) continue;
				pNearest = &Litter;
				fLeast = fDistance;
			}
			const SFacility* pTrashCan = m_Park.FindFacilityAt(Place.m_vTile);
			if (pTrashCan && (!pTrashCan->IsTrashCan() || pTrashCan->m_nLevel != Place.m_nLevel
				|| pTrashCan->m_nTrash < (std::max)(1.f, pTrashCan->GetInfo().m_nTrashCapacity * g_fWorthEmptying))) pTrashCan = nullptr;

			if (pNearest || pTrashCan)
			{
				Worker.m_bCleaning = true;
				Worker.m_vCleaned = Place.m_vTile;
				Worker.m_nCleanedLevel = Place.m_nLevel;
				nEdge = Place.m_nFirstEdge;
				if (Place.m_nSteps > 0) return true;

				//it is here: first the trash on the ground
				if (!pNearest)
				{
					Worker.m_nEmptied = pTrashCan->m_nID;
					Worker.m_fWork = g_fEmptyTime;
				}
				else if (fLeast <= g_fReach * g_fReach) Worker.m_fWork = g_fPickUpTime;
				else
				{
					Worker.m_vTarget = pNearest->m_vPos;
					Worker.m_nTargetLevel = Worker.m_nLevel;
				}
				return true;
			}
		}

		if (Place.m_nSteps == g_nSight) continue;
		for (int n = 0; n < 4; ++n)
		{
			const IntVec vNext = Place.m_vTile + g_aWalkDirections[n];
			if (!pSurface->HasLink(n) || !m_Map.IsOwned(vNext)) continue;
			const int nNextLevel = pSurface->m_aNextLevel[n];
			const bool bKnown = std::any_of(aPlaces.begin(), aPlaces.end(), [&](const SPlace& Other) { return Other.m_vTile == vNext && Other.m_nLevel == nNextLevel; });
			if (!bKnown) aPlaces.push_back({ vNext, nNextLevel, Place.m_nSteps + 1, Place.m_nFirstEdge < 0 ? n : Place.m_nFirstEdge });
		}
	}
	return false;
}

bool CStaff::PickStep(SWorker& Worker)
{
	const IntVec vTile = GetTile(Worker.m_vPos);
	const SWalkSurface* pSurface = GetSurface(Worker);
	if (!pSurface)
	{
		Worker.m_fWait = 1;
		return !Worker.m_bFired;
	}

	const SMachine* pMachine = m_Park.GetMachine(Worker.m_nMachine);
	const int nDestination = Worker.m_bFired ? m_WalkMap.GetExitDestination() : pMachine ? pMachine->m_nDestination : -1;
	int aEdges[4];
	int nEdges = 0;
	int nCleanEdge = -1;
	if (!Worker.m_bFired && Worker.m_eJob == EStaffJob::Handyman && LookForTrash(Worker, nCleanEdge))
	{
		if (nCleanEdge < 0) return true; //at its place
		aEdges[nEdges++] = nCleanEdge;
	}
	else if (Worker.m_bFired || pMachine)
	{
		const uint16_t nHere = GetDistance(Worker, nDestination);
		if (nHere == 0 || nHere == g_nFar)
		{
			if (Worker.m_bFired) return false;
			if (nHere == 0) Worker.m_bRepairing = true;
			else Worker.m_nMachine = 0; //there is no way any more
			return true;
		}
		const std::vector<uint16_t>& aDistance = m_WalkMap.GetDestinations()[nDestination].m_aDistance;
		for (int i = 0; i < 4; ++i)
		{
			if (!pSurface->HasLink(i)) continue;
			const int nIndex = m_WalkMap.GetSurfaceIndex(vTile + g_aWalkDirections[i], pSurface->m_aNextLevel[i]);
			if (nIndex >= 0 && nIndex < (int)aDistance.size() && aDistance[nIndex] < nHere) aEdges[nEdges++] = i;
		}
	}
	else
	{
		//walks around in the park, and stops sometimes
		if (Random(0, 1) < 0.15f)
		{
			Worker.m_fWait = Random(1, 4);
			return true;
		}
		const int nBack = Worker.m_nDirection < 0 ? -1 : (Worker.m_nDirection + 2) % 4;
		for (int i = 0; i < 4; ++i)
		{
			if (pSurface->HasLink(i) && i != nBack && m_Map.IsOwned(vTile + g_aWalkDirections[i])) aEdges[nEdges++] = i;
		}
		if (nEdges == 0 && nBack >= 0 && pSurface->HasLink(nBack) && m_Map.IsOwned(vTile + g_aWalkDirections[nBack])) aEdges[nEdges++] = nBack;
	}
	if (nEdges == 0)
	{
		Worker.m_fWait = 1;
		return true;
	}

	//it goes on straight more often
	int nEdge = aEdges[std::uniform_int_distribution<int>(0, nEdges - 1)(m_Random)];
	if (std::find(aEdges, aEdges + nEdges, Worker.m_nDirection) != aEdges + nEdges && Random(0, 1) < 0.7f) nEdge = Worker.m_nDirection;
	Worker.m_nDirection = nEdge;
	Worker.m_vTarget = GetStepPoint(vTile, nEdge, Random(0.25f, 0.75f), Random(0.35f, 0.65f));
	Worker.m_nTargetLevel = pSurface->m_aNextLevel[nEdge];
	return true;
}

void CStaff::OnWalkMapChanged()
{
	for (SWorker& Worker : m_aWorkers)
	{
		const SWalkSurface* pSurface = GetSurface(Worker);
		if (!pSurface)
		{
			PutToStart(Worker);
			continue;
		}
		if (Worker.m_bRepairing)
		{
			const SMachine* pMachine = m_Park.GetMachine(Worker.m_nMachine);
			if (!pMachine || GetDistance(Worker, pMachine->m_nDestination) != 0) Worker.m_bRepairing = false;
		}

		//the link it is walking over can be gone
		const IntVec vTile = GetTile(Worker.m_vPos), vTargetTile = GetTile(Worker.m_vTarget);
		if (vTile == vTargetTile) continue;
		bool bLinked = false;
		for (int i = 0; i < 4; ++i)
		{
			if (vTile + g_aWalkDirections[i] == vTargetTile && pSurface->HasLink(i) && pSurface->m_aNextLevel[i] == Worker.m_nTargetLevel) bLinked = true;
		}
		if (bLinked) continue;
		Worker.m_vTarget = Worker.m_vPos;
		Worker.m_nTargetLevel = Worker.m_nLevel;
	}
}

void CStaff::Update(float fFrame)
{
	AssignJobs();
	if (fFrame > 0)
	{
		m_Park.PayWages(GetWages(), fFrame);
		for (size_t i = 0; i < m_aWorkers.size();)
		{
			if (Move(m_aWorkers[i], fFrame)) ++i;
			else m_aWorkers.erase(m_aWorkers.begin() + i);
		}
	}
	Show();
}

void CStaff::Show()
{
	if (m_aWorkers.empty()) return;
	if (m_Renderer.m_aStaffLooks.empty())
	{
		for (const char* sImage : g_aJobImages)
		{
			const STextureRef Texture = CTexture::LoadTexture(sImage, "", true);
			for (int i = 0; i < StaffLook_Count; ++i)
			{
				std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
				pSprite->SetTexture(Texture);
				pSprite->SetSourceRect(IntRect(i * 10, 0, 10, 24));
				pSprite->SetSize(Vec(10, 24));
				m_Renderer.m_aStaffLooks.push_back(pSprite);
			}
		}
	}

	//the guests are sorted by tiles already, these go to the end of their tile
	const IntVec vSize = m_WalkMap.GetSize();
	std::vector<int>& aStart = m_Renderer.m_aGuestTileStart;
	for (const SWorker& Worker : m_aWorkers)
	{
		const IntVec vTile = GetTile(Worker.m_vPos);
		const SWalkSurface* pSurface = GetSurface(Worker);
		if (!pSurface) continue;
		SGuestSprite Sprite;
		Sprite.m_fX = Worker.m_vPos.x - vTile.x;
		Sprite.m_fY = Worker.m_vPos.y - vTile.y;
		Sprite.m_nHeight = (int)std::lround(pSurface->GetHeight(Sprite.m_fX, Sprite.m_fY) * 16);
		Sprite.m_bStaff = true;
		const SMachine* pMachine = Worker.m_bRepairing ? m_Park.GetMachine(Worker.m_nMachine) : nullptr;
		//the arm or the broom moves
		const bool bWorking = pMachine ? (int)(pMachine->m_fRepaired * pMachine->m_pAsset->GetRepairTime() * 2) % 2 == 0 : Worker.m_fWork > 0 && (int)(Worker.m_fWork * 3) % 2 == 0;
		Sprite.m_nLook = (int)Worker.m_eJob * StaffLook_Count + (bWorking ? StaffLook_Working : StaffLook_Standing);

		const size_t nTile = vTile.y * vSize.x + vTile.x;
		if (nTile + 1 >= aStart.size()) continue;
		m_Renderer.m_aGuestSprites.insert(m_Renderer.m_aGuestSprites.begin() + aStart[nTile + 1], Sprite);
		for (size_t n = nTile + 1; n < aStart.size(); ++n) ++aStart[n];
	}
}
