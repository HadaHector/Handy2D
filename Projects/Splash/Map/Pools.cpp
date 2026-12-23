#include "TiledMap.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include <random>
#include <set>
#include "SplashGame.h"
#include "Assets/Asset.h"
#include "Assets/TileAsset.h"
#include "Assets/CliffAsset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/RoadAsset.h"
#include "Assets/PoolAsset.h"
#include "Assets/SupportAsset.h"

//Pools: their tiles, water and sprites. CPool itself is in Pool.cpp

namespace
{
	const char* g_sFootBath = "footbath"; //the name of its road asset

	SSpriteData MakePoolPartSprite(const SPoolPartAsset::SLayer& Layer, int nEdge, int nHeight)
	{
		std::vector<std::shared_ptr<CImageSprite>> aSprites; //for each view
		for (int k = 0; k < 4; ++k) aSprites.push_back(Layer.m_aSprites[(nEdge + k) % Layer.m_aSprites.size()]);
		SSpriteData Sprite(aSprites, nHeight * 16 + 16);
		Sprite.m_nSortHeight = nHeight * 16 - Layer.m_nDepth;
		return Sprite;
	}
}

CPool& CTiledMap::CreatePool(uint8_t nPoolType)
{
	m_aPools.push_back(std::make_unique<CPool>(++m_nLastPoolID, nPoolType));
	return *m_aPools.back();
}

CPool* CTiledMap::GetPool(int nID) const
{
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		if (pPool->GetID() == nID) return pPool.get();
	}
	return nullptr;
}

bool CTiledMap::CanBePoolTile(const CPool& Pool, int nHeight, IntVec vPos, uint8_t nDepth) const
{
	if (!CanBuildAt(vPos)) return false;
	const STileData& Data = m_aTiles[vPos.y * m_vSize.x + vPos.x];
	if (std::count(Data.m_aHeights, Data.m_aHeights + 4, nHeight) != 4) return false;
	if (GetWaterShape(Data) != Water_Dry) return false;

	//only a tile of this pool can be there already
	const SPoolTile* pOldTile = FindPoolTile(vPos, nHeight);
	if (pOldTile && pOldTile->m_nPoolID != Pool.GetID()) return false;

	SPoolTile NewTile;
	NewTile.m_nPoolID = Pool.GetID();
	NewTile.m_nHeight = nHeight;
	NewTile.m_nDepth = nDepth;
	if (!IsFree(GetPoolBox(NewTile, Pool.GetPoolType(), vPos), nullptr, pOldTile)) return false;

	//the floor is drawn lower than the ground, the tiles in front have to cover the part that hangs over the edge
	for (int y = vPos.y - 1; y <= vPos.y + 1; ++y)
	{
		for (int x = vPos.x - 1; x <= vPos.x + 1; ++x)
		{
			if (x < 0 || x >= m_vSize.x || y < 0 || y >= m_vSize.y) return false;
			const int* aHeights = m_aTiles[y * m_vSize.x + x].m_aHeights;
			if (*std::min_element(aHeights, aHeights + 4) < nHeight) return false;
		}
	}

	return true;
}

bool CTiledMap::CanAddPoolTile(const CPool& Pool, IntVec vPos, uint8_t nDepth) const
{
	if (!Pool.CanChangeTiles() || !CanBuildAt(vPos)) return false;
	const int nHeight = Pool.GetTiles().empty() ? m_aTiles[vPos.y * m_vSize.x + vPos.x].m_aHeights[0] : Pool.m_nHeight;
	if (!CanBePoolTile(Pool, nHeight, vPos, nDepth)) return false;
	if (FindPoolTile(vPos, nHeight)) return true; //changing the depth is free
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	if (pAsset && !CanPay(pAsset->GetBuildPrice())) return false;

	return Pool.GetTiles().empty() || std::any_of(g_aWalkDirections, g_aWalkDirections + 4, [&](IntVec vDirection)
	{
		const SPoolTile* pNeighbour = FindPoolTile(vPos + vDirection, nHeight);
		return pNeighbour && pNeighbour->m_nPoolID == Pool.GetID();
	});
}

bool CTiledMap::AddPoolTile(CPool& Pool, IntVec vPos, uint8_t nDepth)
{
	if (!CanAddPoolTile(Pool, vPos, nDepth)) return false;

	const int nHeight = GetTileData(vPos).m_aHeights[0];
	std::vector<SPoolTile>& aTiles = m_aPoolTiles[vPos.y * m_vSize.x + vPos.x];
	if (FindPoolTile(vPos, nHeight))
	{
		for (SPoolTile& Tile : aTiles)
		{
			if (Tile.m_nHeight == nHeight) Tile.m_nDepth = nDepth;
		}
	}
	else
	{
		SPoolTile NewTile;
		NewTile.m_nPoolID = Pool.GetID();
		NewTile.m_nHeight = nHeight;
		NewTile.m_nDepth = nDepth;
		aTiles.push_back(NewTile);
		if (const CPoolAsset* pAsset = GetPoolAsset(Pool)) PayForBuilding(pAsset->GetBuildPrice());
		Pool.AddTile(vPos);
		Pool.m_nHeight = nHeight;
	}

	UpdateTerrainSprites(vPos); //hides the ground
	for (int y = vPos.y - 1; y <= vPos.y + 1; ++y)
	{
		for (int x = vPos.x - 1; x <= vPos.x + 1; ++x)
		{
			UpdatePoolTiles({ x,y });
		}
	}
	return true;
}

bool CTiledMap::RemovePoolTile(IntVec vPos, int nHeight)
{
	const SPoolTile* pTile = FindPoolTile(vPos, nHeight);
	CPool* pPool = pTile ? GetPool(pTile->m_nPoolID) : nullptr;
	return pPool && RemovePoolTiles(*pPool, { vPos });
}

bool CTiledMap::RemovePoolTiles(CPool& Pool, const std::vector<IntVec>& aTiles, bool bWithWater)
{
	if (!(Pool.CanChangeTiles() || bWithWater) || !Pool.IsConnectedWithout(aTiles)) return false;
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	const int nPrice = pAsset ? pAsset->GetDestroyPrice() * (int)aTiles.size() : 0;
	if (!CanPay(nPrice)) return false;
	PayForBuilding(nPrice);

	const int nHeight = Pool.m_nHeight;
	for (const IntVec& vPos : aTiles)
	{
		std::vector<SPoolTile>& aHere = m_aPoolTiles[vPos.y * m_vSize.x + vPos.x];
		aHere.erase(std::remove_if(aHere.begin(), aHere.end(),
			[&](const SPoolTile& Tile) { return Tile.m_nHeight == nHeight; }), aHere.end());
		Pool.RemoveTile(vPos);
		UpdateTerrainSprites(vPos); //shows the ground again
	}
	for (const IntVec& vPos : aTiles)
	{
		for (int y = (std::max)(0, vPos.y - 1); y <= (std::min)(m_vSize.y - 1, vPos.y + 1); ++y)
		{
			for (int x = (std::max)(0, vPos.x - 1); x <= (std::min)(m_vSize.x - 1, vPos.x + 1); ++x) UpdatePoolTiles({ x,y });
		}
	}

	if (Pool.GetTiles().empty()) DeletePool(Pool.GetID());
	return true;
}

bool CTiledMap::CanPlacePoolPart(IntVec vPos, const SPoolTile& Tile, EPoolTool ePart, int nEdge) const
{
	if (nEdge < 0 || Tile.IsConnected(nEdge) || Tile.m_nStairs >= 0 || !CanBuildAt(vPos)) return false;
	if (ePart == EPoolTool::Ladder) return !Tile.HasLadder(nEdge);
	const CPool* pPool = GetPool(Tile.m_nPoolID);
	return pPool && pPool->CanChangeTiles() && Tile.m_nDepth == 0 && Tile.m_nLadders == 0;
}

bool CTiledMap::AddPoolPart(IntVec vPos, int nHeight, EPoolTool ePart, int nEdge)
{
	const SPoolTile* pFound = FindPoolTile(vPos, nHeight);
	const CPool* pPool = pFound ? GetPool(pFound->m_nPoolID) : nullptr;
	const CPoolAsset* pAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
	if (!pAsset || !CanPlacePoolPart(vPos, *pFound, ePart, nEdge)) return false;
	const int nPrice = (ePart == EPoolTool::Ladder ? pAsset->GetLadder() : pAsset->GetStairs()).m_nBuildPrice;
	if (!CanPay(nPrice)) return false;
	PayForBuilding(nPrice);
	for (SPoolTile& Tile : m_aPoolTiles[vPos.y * m_vSize.x + vPos.x])
	{
		if (Tile.m_nHeight != nHeight) continue;
		if (ePart == EPoolTool::Ladder) Tile.m_nLadders |= 1 << nEdge;
		else Tile.m_nStairs = (int8_t)nEdge;
	}
	UpdatePoolTiles(vPos);
	return true;
}

bool CTiledMap::RemovePoolParts(IntVec vPos, int nHeight)
{
	const SPoolTile* pFound = FindPoolTile(vPos, nHeight);
	const CPool* pPool = pFound ? GetPool(pFound->m_nPoolID) : nullptr;
	if (!pPool || (pFound->m_nStairs >= 0 && !pPool->CanChangeTiles())) return false;
	const int nPrice = GetPoolPartsPrice(*pPool, *pFound);
	if ((pFound->m_nLadders == 0 && pFound->m_nStairs < 0) || !CanPay(nPrice)) return false;
	PayForBuilding(nPrice);
	for (SPoolTile& Tile : m_aPoolTiles[vPos.y * m_vSize.x + vPos.x])
	{
		if (Tile.m_nHeight != nHeight) continue;
		Tile.m_nLadders = 0;
		Tile.m_nStairs = -1;
	}
	UpdatePoolTiles(vPos);
	return true;
}

bool CTiledMap::IsNextToPool(const CPool& Pool, IntVec vPos) const
{
	return std::any_of(g_aWalkDirections, g_aWalkDirections + 4, [&](const IntVec& vDirection)
	{
		const SPoolTile* pTile = FindPoolTile(vPos + vDirection, Pool.m_nHeight);
		return pTile && pTile->m_nPoolID == Pool.GetID();
	});
}

const SRoad* CTiledMap::FindFootBath(const CPool& Pool, IntVec vPos) const
{
	if (!HasFlatRoad(vPos, Pool.m_nHeight) || !IsNextToPool(Pool, vPos)) return nullptr;
	const SRoad* pRoad = FindRoad(vPos, 0, Pool.m_nHeight);
	return pRoad && GetRoadWashing(*pRoad) > 0 ? pRoad : nullptr;
}

int CTiledMap::GetPoolPartsPrice(const CPool& Pool, const SPoolTile& Tile) const
{
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	if (!pAsset) return 0;
	int nPrice = Tile.m_nStairs >= 0 ? pAsset->GetStairs().m_nDestroyPrice : 0;
	for (int i = 0; i < 4; ++i) nPrice += Tile.HasLadder(i) ? pAsset->GetLadder().m_nDestroyPrice : 0;
	return nPrice;
}

void CTiledMap::RemovePoolThing(const CPool& Pool, IntVec vTile)
{
	const SPlacedObject* pMachine = FindPoolMachine(Pool, vTile);
	const SRoad* pFootBath = FindFootBath(Pool, vTile);
	if (!pMachine && !pFootBath) return;
	SSpriteHit Object;
	Object.m_vTile = vTile;
	Object.m_eSlot = pMachine ? GetObjectSlot(*pMachine) : STileSpriteData::Ground;
	Object.m_nSortHeight = pMachine ? pMachine->m_nHeight : pFootBath->m_nHeight * 16;
	if (!pMachine) Object.m_sData = "road";
	RemoveAt(Object);
}

std::vector<IntVec> CTiledMap::GetPoolThings(const CPool& Pool) const
{
	std::vector<IntVec> aThings;
	if (Pool.GetTiles().empty()) return aThings;
	IntVec vMin = Pool.GetTiles()[0], vMax = vMin;
	for (const IntVec& vTile : Pool.GetTiles())
	{
		vMin = { (std::min)(vMin.x, vTile.x), (std::min)(vMin.y, vTile.y) };
		vMax = { (std::max)(vMax.x, vTile.x), (std::max)(vMax.y, vTile.y) };
	}
	for (int y = (std::max)(vMin.y - 1, 0); y <= (std::min)(vMax.y + 1, m_vSize.y - 1); ++y)
	{
		for (int x = (std::max)(vMin.x - 1, 0); x <= (std::min)(vMax.x + 1, m_vSize.x - 1); ++x)
		{
			const IntVec vTile(x, y);
			auto IsUsedBy = [&](const CPool& Other) { return FindPoolMachine(Other, vTile) || FindFootBath(Other, vTile); };
			if (!CanBuildAt(vTile) || !IsUsedBy(Pool)) continue;
			const bool bShared = std::any_of(m_aPools.begin(), m_aPools.end(), [&](const std::unique_ptr<CPool>& pOther) { return pOther.get() != &Pool && IsUsedBy(*pOther); });
			if (!bShared) aThings.push_back(vTile);
		}
	}
	return aThings;
}

bool CTiledMap::HasPoolThings(int nPoolID) const
{
	const CPool* pPool = GetPool(nPoolID);
	return pPool && !GetPoolThings(*pPool).empty();
}

int CTiledMap::GetPoolDemolishPrice(int nPoolID) const
{
	const CPool* pPool = GetPool(nPoolID);
	const CPoolAsset* pAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
	if (!pAsset) return 0;
	int nPrice = pAsset->GetDestroyPrice() * (int)pPool->GetTiles().size();
	for (const IntVec& vTile : GetPoolThings(*pPool))
	{
		const SPlacedObject* pMachine = FindPoolMachine(*pPool, vTile);
		nPrice += pMachine ? pMachine->m_pAsset->GetDestroyPrice() : m_aRoadTypes[FindFootBath(*pPool, vTile)->m_nRoadType]->GetDestroyPrice();
	}
	return nPrice;
}

bool CTiledMap::DemolishPool(int nPoolID)
{
	CPool* pPool = GetPool(nPoolID);
	if (!pPool || !CanPay(GetPoolDemolishPrice(nPoolID))) return false;
	if (GetEditedPool() == nPoolID) SetInteractionMode(EInteraction_Select);
	for (const IntVec& vTile : GetPoolThings(*pPool)) RemovePoolThing(*pPool, vTile);
	const std::vector<IntVec> aTiles = pPool->GetTiles(); //a copy, they are removed from the pool one by one
	for (const IntVec& vTile : aTiles) MarkWalkChanged(vTile);
	return RemovePoolTiles(*pPool, aTiles, true);
}

void CTiledMap::DeletePool(int nID)
{
	if (const CPool* pPool = GetPool(nID)) m_WalkMap.RemoveDestination(pPool->m_nDestination);
	CSplashGame::GetInstance()->DeletePoolWindow(nID);
	m_aPools.erase(std::remove_if(m_aPools.begin(), m_aPools.end(),
		[&](const std::unique_ptr<CPool>& pOther) { return pOther->GetID() == nID; }), m_aPools.end());
}

const CPoolAsset* CTiledMap::GetPoolAsset(const CPool& Pool) const
{
	return Pool.GetPoolType() < m_aPoolTypes.size() ? m_aPoolTypes[Pool.GetPoolType()].Get() : nullptr;
}

double CTiledMap::GetWaterVolume(const CPool& Pool, int nSurface) const
{
	double fVolume = 0;
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		const CPoolAsset* pAsset = GetPoolAsset(*pPool);
		if (pPool->GetWater() != Pool.GetWater() || !pAsset) continue;
		for (const IntVec& vTile : pPool->GetTiles())
		{
			const SPoolTile* pTile = FindPoolTile(vTile, pPool->m_nHeight);
			if (pTile) fVolume += (std::max)(0, pAsset->GetFloorDepth(pTile->m_nDepth) - nSurface);
		}
	}
	return fVolume;
}

double CTiledMap::GetPoolCapacity(const CPool& Pool) const
{
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	return pAsset ? GetWaterVolume(Pool, pAsset->GetWaterDepth()) : 0;
}

void CTiledMap::UpdatePoolWater()
{
	const CCalendar& Calendar = m_Park.GetCalendar();
	const std::vector<double> aSwimmers = m_Guests.CountSwimmers();
	const std::vector<std::pair<int, int>> aGuests = m_Guests.CountPoolGuests();
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		const CPoolAsset* pAsset = GetPoolAsset(*pPool);
		if (!pAsset) continue;
		pPool->m_fScenery = CountPoolScenery(*pPool);

		if (pPool->GetState() == EPoolState::Draining || (pPool->GetState() == EPoolState::Filling && GetPoolProblem(*pPool) == EPoolProblem::None))
		{
			m_Park.BuyWater(pPool->Update(GetGameFrame(), GetPoolCapacity(*pPool), GetPoolFillRate(*pPool), Calendar.GetTapTemperature()));
		}
		if (pPool->GetState() == EPoolState::Filled && pPool->GetReplacement() > 0 && GetPoolProblem(*pPool) == EPoolProblem::None)
		{
			m_Park.BuyWater(pPool->ReplaceWater(GetGameFrame(), GetPoolFillRate(*pPool), Calendar.GetTapTemperature()));
		}
		if (pPool->GetState() == EPoolState::Filled || pPool->GetState() == EPoolState::Filling) m_Park.RunFilters(GetPoolMonthlyCost(*pPool), GetGameFrame());
		m_Park.BuyHeat(pPool->UpdateTemperature(GetGameFrame(), Calendar.GetOutsideTemperature(), GetPoolHeatPower(*pPool)));
		const int nDestination = pPool->m_nDestination;
		if (nDestination >= 0 && nDestination < (int)aGuests.size()) pPool->SetGuests(aGuests[nDestination].first, aGuests[nDestination].second);
		else pPool->SetGuests(0, 0);
		pPool->UpdateDirt(GetGameFrame(), nDestination >= 0 && nDestination < (int)aSwimmers.size() ? aSwimmers[nDestination] : 0, GetPoolCleanRate(*pPool));
		m_WalkMap.SetDestinationWater(nDestination, pPool->GetWater()->m_fTemperature, pPool->GetWater()->m_fDirt);

		if ((pPool->GetState() == EPoolState::Filled) != pPool->m_bShownOpen)
		{
			pPool->m_bShownOpen = !pPool->m_bShownOpen;
			for (const IntVec& vTile : pPool->GetTiles()) MarkWalkChanged(vTile);
		}

		//the deep parts are filled first: look for the highest surface that this much water can reach
		const double fAmount = pPool->GetWater()->m_fAmount;
		int nSurface = pAsset->GetWaterDepth();
		while (nSurface < 32 && (fAmount <= 0 || GetWaterVolume(*pPool, nSurface) > fAmount + 0.001)) ++nSurface;
		const int nDirt = (int)(pPool->GetWater()->m_fDirt * 100 + 0.5);

		if (nSurface != pPool->m_nShownSurface || nDirt != pPool->m_nShownDirt)
		{
			pPool->m_nShownSurface = nSurface;
			pPool->m_nShownDirt = nDirt;
			for (const IntVec& vTile : pPool->GetTiles())
			{
				UpdatePoolSprites(vTile);
			}
		}
	}
}

std::vector<const SPipe*> CTiledMap::GetPoolPumps(const CPool& Pool, bool bWorking) const
{
	std::vector<const SPipe*> aPumps;
	for (const IntVec& vTile : Pool.GetTiles())
	{
		for (int i = 0; i < 4; ++i)
		{
			const SPipe* pPipe = FindPipe({ vTile + g_aWalkDirections[i], Pool.m_nHeight - 1 });
			if (!pPipe || !pPipe->m_pPart || pPipe->m_pPart->GetWaterPart() != EWaterPart::Pump) continue;
			if (bWorking && m_Park.IsBrokenAt(vTile + g_aWalkDirections[i])) continue;
			if (std::find(aPumps.begin(), aPumps.end(), pPipe) == aPumps.end()) aPumps.push_back(pPipe);
		}
	}
	return aPumps;
}

EPoolProblem CTiledMap::GetPoolProblem(const CPool& Pool) const
{
	if (GetPoolPumps(Pool, false).empty()) return EPoolProblem::NoPump;
	const std::vector<const SPipe*> aPumps = GetPoolPumps(Pool, true);
	if (aPumps.empty()) return EPoolProblem::Broken;
	const bool bWater = std::any_of(aPumps.begin(), aPumps.end(), [](const SPipe* pPump) { return pPump->m_bWater; });
	return bWater ? EPoolProblem::None : EPoolProblem::NoWater;
}

double CTiledMap::GetPoolFillRate(const CPool& Pool) const
{
	double fRate = 0;
	for (const SPipe* pPump : GetPoolPumps(Pool, true))
	{
		if (pPump->m_bWater) fRate += pPump->m_pPart->GetFillRate();
	}
	return fRate;
}

std::vector<const CAsset*> CTiledMap::GetPoolDevices(const CPool& Pool, bool bWorking) const
{
	std::vector<const CAsset*> aDevices;
	std::vector<IntVec> aChecked;
	for (const IntVec& vTile : Pool.GetTiles())
	{
		for (const IntVec& vDirection : g_aWalkDirections)
		{
			const IntVec vNext = vTile + vDirection;
			if (vNext.x < 0 || vNext.x >= m_vSize.x || vNext.y < 0 || vNext.y >= m_vSize.y) continue;
			for (const SPlacedObject& Object : m_aObjects[vNext.y * m_vSize.x + vNext.x])
			{
				if (!Object.m_pAsset->IsPoolDevice() || Object.m_nHeight != Pool.m_nHeight * 16) continue;
				if (std::find(aChecked.begin(), aChecked.end(), vNext) != aChecked.end()) continue;
				aChecked.push_back(vNext);
				if (bWorking && m_Park.IsBrokenAt(vNext)) continue;
				aDevices.push_back(Object.m_pAsset);
			}
		}
	}
	return aDevices;
}

double CTiledMap::GetPoolHeatPower(const CPool& Pool) const
{
	double fPower = 0;
	for (const CAsset* pDevice : GetPoolDevices(Pool, true)) fPower += pDevice->GetHeatPower();
	return fPower;
}

int CTiledMap::GetPoolMonthlyCost(const CPool& Pool) const
{
	int nCost = 0;
	for (const CAsset* pDevice : GetPoolDevices(Pool, true)) nCost += pDevice->GetMonthlyCost();
	return nCost;
}

double CTiledMap::GetPoolCleanRate(const CPool& Pool) const
{
	double fRate = 0;
	for (const CAsset* pDevice : GetPoolDevices(Pool, true)) fRate += pDevice->GetCleanRate();
	return fRate;
}

void CTiledMap::SetPoolToBuild(uint8_t nPoolType)
{
	m_nPoolToBuild = nPoolType;
}

void CTiledMap::EditPool(int nPoolID, EPoolTool eTool)
{
	SetInteractionMode(EInteraction_PoolEdit);
	m_nEditedPool = nPoolID;
	m_ePoolTool = eTool;
	CSplashGame::GetInstance()->OpenPoolBuildWindow();
}

void CTiledMap::BuildPoolDevice(const CAsset* pAsset)
{
	if (GetEditedPool() == 0 || !pAsset) return;
	EditPool(m_nEditedPool, EPoolTool::Device);
	m_pAssetToBuild = pAsset;
}

const SPlacedObject* CTiledMap::FindPoolMachine(const CPool& Pool, IntVec vPos) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return nullptr;
	for (const SPlacedObject& Object : m_aObjects[vPos.y * m_vSize.x + vPos.x])
	{
		if (Object.m_nHeight != Pool.m_nHeight * 16 || !IsNextToPool(Pool, vPos)) continue;
		if (Object.m_pAsset->IsPoolDevice() || Object.m_pAsset->GetWaterPart() == EWaterPart::Pump) return &Object;
	}
	return nullptr;
}

CTiledMap::SPoolPlan CTiledMap::MakePoolPlan(IntVec vFrom, IntVec vTo) const
{
	SPoolPlan Plan;
	const bool bNew = m_eMode == EInteraction_PoolBuild;
	const CPool NewPool(0, m_nPoolToBuild);
	const CPool* pPool = bNew ? &NewPool : GetPool(m_nEditedPool);
	const CPoolAsset* pAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
	if (!pAsset || vFrom == IntVec(-1, -1) || vTo == IntVec(-1, -1)) return Plan;

	IntVec vMin((std::min)(vFrom.x, vTo.x), (std::min)(vFrom.y, vTo.y));
	IntVec vMax((std::max)(vFrom.x, vTo.x), (std::max)(vFrom.y, vTo.y));
	if (bNew && vFrom == vTo)
	{
		//only a click
		vMin = vMin - IntVec(1, 1);
		vMax = vMax + IntVec(1, 1);
	}
	const int nHeight = bNew ? m_aTiles[vFrom.y * m_vSize.x + vFrom.x].m_aHeights[0] : pPool->m_nHeight;
	const uint8_t nDepth = !bNew && m_ePoolTool == EPoolTool::Deep ? 1 : 0;

	std::vector<IntVec> aPossible; //the new tiles
	for (int y = (std::max)(vMin.y, 0); y <= (std::min)(vMax.y, m_vSize.y - 1); ++y)
	{
		for (int x = (std::max)(vMin.x, 0); x <= (std::min)(vMax.x, m_vSize.x - 1); ++x)
		{
			const IntVec vTile(x, y);
			const SPoolTile* pTile = bNew ? nullptr : FindPoolTile(vTile, nHeight);
			const bool bOwn = pTile && pTile->m_nPoolID == pPool->GetID();
			if (!bNew && m_ePoolTool == EPoolTool::Remove)
			{
				const SPlacedObject* pMachine = CanBuildAt(vTile) ? FindPoolMachine(*pPool, vTile) : nullptr;
				const SRoad* pFootBath = CanBuildAt(vTile) ? FindFootBath(*pPool, vTile) : nullptr;
				//a click on a ladder or stairs takes only those, the next one takes the tile
				const bool bParts = bOwn && (pTile->m_nLadders != 0 || pTile->m_nStairs >= 0) && CanBuildAt(vTile);
				if (bParts && (pPool->CanChangeTiles() ? vFrom == vTo : pTile->m_nStairs < 0))
				{
					Plan.m_aParts.push_back(vTile);
					Plan.m_Status.m_nPrice += GetPoolPartsPrice(*pPool, *pTile);
					for (int i = 0; i < 4; ++i) Plan.m_Status.m_nLadders += pTile->HasLadder(i) ? 1 : 0;
					Plan.m_Status.m_nStairs += pTile->m_nStairs >= 0 ? 1 : 0;
				}
				else if (bOwn && pPool->CanChangeTiles()) Plan.m_aTiles.push_back(vTile);
				else if (bOwn) Plan.m_aBlocked.push_back(vTile);
				else if (pMachine)
				{
					Plan.m_aMachines.push_back(vTile);
					Plan.m_Status.m_nPrice += pMachine->m_pAsset->GetDestroyPrice();
					++Plan.m_Status.m_nMachines;
				}
				else if (pFootBath)
				{
					Plan.m_aMachines.push_back(vTile);
					Plan.m_Status.m_nPrice += m_aRoadTypes[pFootBath->m_nRoadType]->GetDestroyPrice();
					++Plan.m_Status.m_nFootBaths;
				}
			}
			else if (bOwn && pTile->m_nDepth == nDepth) Plan.m_aSame.push_back(vTile);
			else if (!CanBePoolTile(*pPool, nHeight, vTile, nDepth)) Plan.m_aBlocked.push_back(vTile);
			else if (bOwn) Plan.m_aTiles.push_back(vTile);
			else aPossible.push_back(vTile);
		}
	}

	if (!bNew && m_ePoolTool == EPoolTool::Remove)
	{
		Plan.m_Status.m_nTiles = (int)Plan.m_aTiles.size();
		Plan.m_Status.m_nPrice += Plan.m_Status.m_nTiles * pAsset->GetDestroyPrice();
		if (Plan.m_aTiles.empty() && Plan.m_aMachines.empty() && Plan.m_aParts.empty()) return Plan;
		Plan.m_Status.m_eResult = !pPool->IsConnectedWithout(Plan.m_aTiles) ? EPoolResult::Apart : !CanPay(Plan.m_Status.m_nPrice) ? EPoolResult::NoMoney : EPoolResult::Possible;
		return Plan;
	}

	if (bNew)
	{
		//all or nothing
		const bool bWhole = vMin.x >= 0 && vMin.y >= 0 && vMax.x < m_vSize.x && vMax.y < m_vSize.y;
		if (!bWhole || !Plan.m_aBlocked.empty()) Plan.m_Status.m_eResult = EPoolResult::Blocked;
		Plan.m_aTiles = aPossible;
		Plan.m_Status.m_nTiles = (int)aPossible.size();
	}
	else
	{
		//from the tiles of the pool to the next ones, so every tile has a neighbour when it is built. The ones that can't be reached are left out
		std::vector<IntVec> aReached = pPool->GetTiles();
		std::set<std::pair<int, int>> aRest;
		for (const IntVec& vTile : aPossible) aRest.insert({ vTile.x, vTile.y });
		for (size_t n = 0; n < aReached.size() && !aRest.empty(); ++n)
		{
			const IntVec vTile = aReached[n];
			for (const IntVec& vDirection : g_aWalkDirections)
			{
				const IntVec vNext = vTile + vDirection;
				if (aRest.erase({ vNext.x, vNext.y }) == 0) continue;
				aReached.push_back(vNext);
				Plan.m_aTiles.push_back(vNext);
				++Plan.m_Status.m_nTiles;
			}
		}
		for (const std::pair<int, int>& Tile : aRest) Plan.m_aBlocked.push_back({ Tile.first, Tile.second });
	}
	Plan.m_Status.m_nPrice = Plan.m_Status.m_nTiles * pAsset->GetBuildPrice(); //changing the depth is free
	if (Plan.m_Status.m_eResult == EPoolResult::Blocked) return Plan;
	if (Plan.m_aTiles.empty()) Plan.m_Status.m_eResult = Plan.m_aBlocked.empty() ? EPoolResult::Nothing : EPoolResult::Blocked;
	else Plan.m_Status.m_eResult = CanPay(Plan.m_Status.m_nPrice) ? EPoolResult::Possible : EPoolResult::NoMoney;
	return Plan;
}

void CTiledMap::BuildPoolPlan(const SPoolPlan& Plan)
{
	if (Plan.m_Status.m_eResult != EPoolResult::Possible) return;
	const bool bNew = m_eMode == EInteraction_PoolBuild;
	if (!bNew && m_ePoolTool == EPoolTool::Remove)
	{
		for (const IntVec& vTile : Plan.m_aMachines)
		{
			if (const CPool* pPool = GetPool(m_nEditedPool)) RemovePoolThing(*pPool, vTile);
		}
		CPool* pPool = GetPool(m_nEditedPool);
		for (const IntVec& vTile : Plan.m_aParts)
		{
			if (pPool) RemovePoolParts(vTile, pPool->m_nHeight);
		}
		if (pPool && !Plan.m_aTiles.empty()) RemovePoolTiles(*pPool, Plan.m_aTiles);
		return;
	}

	CPool* pPool = bNew ? &CreatePool(m_nPoolToBuild) : GetPool(m_nEditedPool);
	if (!pPool) return;
	for (const IntVec& vTile : Plan.m_aTiles) AddPoolTile(*pPool, vTile, !bNew && m_ePoolTool == EPoolTool::Deep ? 1 : 0);
	if (bNew) EditPool(pPool->GetID(), EPoolTool::Shallow); //it goes on with the building mode
}

void CTiledMap::UpdatePoolTool(STerrainHit Hit)
{
	m_PoolStatus = SPoolStatus();
	if (m_eMode == EInteraction_PoolEdit && !GetPool(m_nEditedPool))
	{
		SetInteractionMode(EInteraction_Select);
		return;
	}

	if (m_Renderer.IsRightClicked())
	{
		if (m_vPoolFrom != IntVec(-1, -1)) m_vPoolFrom = { -1,-1 }; //only cancels it
		else RemoveUnderCursor();
	}
	if (GetPoolDeviceToBuild())
	{
		//the right click could remove the last tile of the pool
		if (const CPool* pPool = GetPool(m_nEditedPool)) UpdatePoolDeviceTool(*pPool, Hit);
		return;
	}
	const CPool* pEdited = GetPool(GetEditedPool());
	if (pEdited && m_ePoolTool == EPoolTool::FootBath)
	{
		UpdateFootBathTool(*pEdited, Hit);
		return;
	}
	if (pEdited && (m_ePoolTool == EPoolTool::Ladder || (m_ePoolTool == EPoolTool::Stairs && pEdited->CanChangeTiles())))
	{
		UpdatePoolPartTool(*pEdited, Hit);
		return;
	}
	const bool bRemove = pEdited && m_ePoolTool == EPoolTool::Remove;
	if (pEdited && !bRemove && !pEdited->CanChangeTiles())
	{
		//the tools of the tiles wait until it is empty
		m_vPoolFrom = { -1,-1 };
		AddSelector(Hit.m_vTile, Selector_Tile, -1);
		return;
	}
	if (bRemove)
	{
		//a machine is higher than its tile, all of it can be clicked
		const SSpriteHit& Sprite = m_Renderer.GetSpriteUnderCursor();
		if (Sprite.m_eSlot == STileSpriteData::Object && FindPoolMachine(*pEdited, Sprite.m_vTile)) Hit.m_vTile = Sprite.m_vTile;
		if (Sprite.m_sData == "poolpart") Hit.m_vTile = Sprite.m_vTile; //the same for the ladders
	}
	if (Input::GetKey(MOUSE_LEFT).pressed)
	{
		m_vPoolFrom = Hit.m_vTile; //{-1,-1} over the windows
	}
	else if (m_vPoolFrom != IntVec(-1, -1) && !Input::GetKey(MOUSE_LEFT).active)
	{
		const SPoolPlan Plan = MakePoolPlan(m_vPoolFrom, Hit.m_vTile);
		m_vPoolFrom = { -1,-1 };
		BuildPoolPlan(Plan);
	}
	else if (m_vPoolFrom == IntVec(-1, -1) && Input::GetKey(MOUSE_LEFT).active) return; //it was cancelled, or pressed somewhere else

	//what would be built
	const SPoolPlan Plan = MakePoolPlan(m_vPoolFrom != IntVec(-1, -1) ? m_vPoolFrom : Hit.m_vTile, Hit.m_vTile);
	m_PoolStatus = Plan.m_Status;
	const bool bPossible = Plan.m_Status.m_eResult == EPoolResult::Possible;
	const Color BlockedColor = { 230,70,60,255 };
	for (const IntVec& vTile : Plan.m_aBlocked) AddSelector(vTile, Selector_Tile, -1, nullptr, &BlockedColor);
	for (const IntVec& vTile : Plan.m_aSame) AddSelector(vTile, Selector_Tile, -1);
	for (const IntVec& vTile : Plan.m_aTiles) AddSelector(vTile, Selector_Tile, -1, nullptr, bPossible ? nullptr : &BlockedColor);
	for (const IntVec& vTile : Plan.m_aParts) AddSelector(vTile, Selector_Tile, -1, nullptr, bPossible ? nullptr : &BlockedColor);
	for (const IntVec& vTile : Plan.m_aMachines) AddSelector(vTile, Selector_Tile, -1, nullptr, bPossible ? nullptr : &BlockedColor);
	if (Plan.m_aTiles.empty() && Plan.m_aBlocked.empty() && Plan.m_aSame.empty() && Plan.m_aMachines.empty() && Plan.m_aParts.empty()) AddSelector(Hit.m_vTile, Selector_Tile, -1);
	if (!bPossible || bRemove) return;

	//only the floor, at the height of the ground: the ground would hide a real pool
	const CPool* pPool = GetPool(m_nEditedPool);
	const uint8_t nType = m_eMode == EInteraction_PoolBuild || !pPool ? m_nPoolToBuild : pPool->GetPoolType();
	const CPoolAsset* pAsset = nType < m_aPoolTypes.size() ? m_aPoolTypes[nType].Get() : nullptr;
	if (!pAsset || !pAsset->GetFloor()) return;
	for (const IntVec& vTile : Plan.m_aTiles)
	{
		const int nHeight = GetTileData(vTile).m_aHeights[0] * 16;
		if (FindPoolTile(vTile, nHeight / 16)) continue; //only its depth changes
		SSpriteData Sprite(pAsset->GetFloor(), nHeight + 16);
		Sprite.m_nSortHeight = nHeight;
		m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
	}
}

void CTiledMap::UpdatePoolPartTool(const CPool& Pool, const STerrainHit& Hit)
{
	if (Hit.m_vTile == IntVec(-1, -1)) return;
	auto FindOwnTile = [&](IntVec vPos)
	{
		const SPoolTile* pTile = FindPoolTile(vPos, Pool.m_nHeight);
		return pTile && pTile->m_nPoolID == Pool.GetID() ? pTile : nullptr;
	};

	//the edge of the pool that is the nearest to the mouse, it can be on the path next to it too
	IntVec vTile = Hit.m_vTile;
	int nEdge = Hit.m_nEdge;
	const SPoolTile* pTile = FindOwnTile(vTile);
	if (!pTile && nEdge >= 0)
	{
		pTile = FindOwnTile(vTile + g_aWalkDirections[nEdge]);
		if (pTile)
		{
			vTile = vTile + g_aWalkDirections[nEdge];
			nEdge = (nEdge + 2) % 4;
		}
	}
	else if (pTile && nEdge >= 0 && pTile->IsConnected(nEdge))
	{
		//over the middle of the tile: an other edge of it
		for (int i = 1; i < 4; ++i)
		{
			if (pTile->IsConnected((nEdge + i) % 4)) continue;
			nEdge = (nEdge + i) % 4;
			break;
		}
	}

	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	if (!pAsset) return;
	const SPoolPartAsset& Part = m_ePoolTool == EPoolTool::Ladder ? pAsset->GetLadder() : pAsset->GetStairs();
	m_PoolStatus.m_nPrice = Part.m_nBuildPrice;
	if (pTile && Input::GetKey(MOUSE_LEFT).pressed && AddPoolPart(vTile, Pool.m_nHeight, m_ePoolTool, nEdge))
	{
		m_PoolStatus.m_eResult = EPoolResult::Nothing; //it is there now
		return;
	}
	const bool bPlace = pTile && CanPlacePoolPart(vTile, *pTile, m_ePoolTool, nEdge);
	const bool bPossible = bPlace && CanPay(Part.m_nBuildPrice);
	m_PoolStatus.m_eResult = bPossible ? EPoolResult::Possible : bPlace ? EPoolResult::NoMoney : EPoolResult::Blocked;
	const Color BlockedColor = { 230,70,60,255 };
	const bool bEdge = pTile && nEdge >= 0;
	AddSelector(vTile, bEdge ? Selector_Edge : Selector_Tile, bEdge ? nEdge : -1, nullptr, bPossible ? nullptr : &BlockedColor);
	if (!bPossible) return;
	for (const SPoolPartAsset::SLayer& Layer : Part.m_aLayers)
	{
		if (Layer.m_aSprites.empty()) continue;
		SSpriteData Sprite = MakePoolPartSprite(Layer, nEdge, Pool.m_nHeight);
		Sprite.m_nSortHeight = Pool.m_nHeight * 16; //over the water
		m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
	}
}

void CTiledMap::UpdateFootBathTool(const CPool& Pool, const STerrainHit& Hit)
{
	const IntVec vTile = Hit.m_vTile;
	if (vTile == IntVec(-1, -1)) return;
	const uint8_t nType = GetRoadType(g_sFootBath);
	const CRoadAsset* pAsset = m_aRoadTypes[nType].Get();
	if (!pAsset) return;

	//it replaces the path or sunbathing area that is there
	SRoad Road;
	auto IsPossible = [&]()
	{
		return IsNextToPool(Pool, vTile) && !FindFootBath(Pool, vTile) && !m_Park.FindFacilityAt(vTile) && MakeRoad(nType, vTile, Road) && Road.m_nSlope == -1 && Road.m_nHeight == Pool.m_nHeight;
	};
	if (Input::GetKey(MOUSE_LEFT).pressed && IsPossible()) AddRoad(Road, vTile);

	m_PoolStatus.m_nPrice = pAsset->GetBuildPrice();
	if (FindFootBath(Pool, vTile))
	{
		AddSelector(vTile, Selector_Tile, -1); //there is one already
		return;
	}
	const bool bPossible = IsPossible();
	m_PoolStatus.m_eResult = bPossible ? EPoolResult::Possible : CanPay(m_PoolStatus.m_nPrice) ? EPoolResult::Blocked : EPoolResult::NoMoney;
	const Color BlockedColor = { 230,70,60,255 };
	AddSelector(vTile, Selector_Tile, -1, nullptr, bPossible ? nullptr : &BlockedColor);
	if (!bPossible) return;
	for (const SSpriteData& Sprite : GetRoadSprites(Road, vTile)) m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
}

void CTiledMap::UpdatePoolDeviceTool(const CPool& Pool, const STerrainHit& Hit)
{
	const IntVec vTile = Hit.m_vTile;
	if (vTile == IntVec(-1, -1)) return;

	const SPlacedObject Object = MakeObject(m_pAssetToBuild, vTile, 0, 0);
	const bool bInReach = Object.m_nHeight == Pool.m_nHeight * 16 && IsNextToPool(Pool, vTile);
	if (Input::GetKey(MOUSE_LEFT).pressed && bInReach) CreateObject(m_pAssetToBuild, vTile);

	//after the click, so it already shows if there is place for one more
	const bool bPossible = bInReach && CanPlaceObject(Object, vTile);
	m_PoolStatus.m_nPrice = m_pAssetToBuild->GetBuildPrice();
	m_PoolStatus.m_eResult = bPossible ? EPoolResult::Possible : CanPay(m_PoolStatus.m_nPrice) ? EPoolResult::Blocked : EPoolResult::NoMoney;
	const Color BlockedColor = { 230,70,60,255 };
	AddSelector(vTile, Selector_Tile, -1, nullptr, bPossible ? nullptr : &BlockedColor);
	if (bPossible) m_Renderer.AddGhost(vTile, GetObjectSlot(Object), GetObjectSprite(Object));
}

const SPoolTile* CTiledMap::FindPoolTile(IntVec vPos, int nHeight) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return nullptr;
	for (const SPoolTile& Pool : m_aPoolTiles[vPos.y * m_vSize.x + vPos.x])
	{
		if (Pool.m_nHeight == nHeight) return &Pool;
	}
	return nullptr;
}

const SPoolTile* CTiledMap::FindPoolNextTo(IntVec vPos, const SRoad& Road, int nEdge) const
{
	const int nFirst = Road.GetCornerHeight(nEdge), nSecond = Road.GetCornerHeight((nEdge + 1) % 4);
	const IntVec vNext = vPos + g_aWalkDirections[nEdge];
	const SPoolTile* pTile = nFirst == nSecond ? FindPoolTile(vNext, nFirst) : nullptr;
	if (!pTile || IsWayClosed(vPos, nEdge, nFirst, nSecond)) return nullptr;
	return pTile;
}

const SRoad* CTiledMap::FindRoadNextToPool(IntVec vPos, const SPoolTile& Tile, int nEdge) const
{
	const IntVec vNext = vPos + g_aWalkDirections[nEdge];
	const SRoad* pRoad = FindRoad(vNext, (nEdge + 2) % 4, Tile.m_nHeight);
	return pRoad && FindPoolNextTo(vNext, *pRoad, (nEdge + 2) % 4) == &Tile ? pRoad : nullptr;
}

bool CTiledMap::IsPoolOpen(const SPoolTile& Tile) const
{
	const CPool* pPool = GetPool(Tile.m_nPoolID);
	return pPool && pPool->GetState() == EPoolState::Filled;
}

int CTiledMap::GetPoolWaterDepth(const SPoolTile& Tile) const
{
	const CPool* pPool = GetPool(Tile.m_nPoolID);
	const CPoolAsset* pAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
	return pAsset ? pAsset->GetWaterDepth() : 0;
}

void CTiledMap::UpdatePoolTiles(IntVec vPos)
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i, same sides as the cliffs
	MarkWalkChanged(vPos);

	for (SPoolTile& Pool : m_aPoolTiles[vPos.y * m_vSize.x + vPos.x])
	{
		auto IsSamePool = [&](IntVec vTile)
		{
			const SPoolTile* pOther = FindPoolTile(vTile, Pool.m_nHeight);
			return pOther && pOther->m_nPoolID == Pool.m_nPoolID;
		};

		Pool.m_nConnections = 0;
		for (int i = 0; i < 4; ++i)
		{
			//corner i is between edges i-1 and i
			const IntVec vA = s_aDirections[(i + 3) % 4];
			const IntVec vB = s_aDirections[i];
			if (!IsSamePool(vPos + vB)) continue;
			Pool.m_nConnections |= 1 << i;
			if (IsSamePool(vPos + vA) && IsSamePool(vPos + vA + vB))
			{
				Pool.m_nConnections |= 16 << i;
			}
		}
		//the pool goes on there now
		Pool.m_nLadders &= ~Pool.m_nConnections;
		if (Pool.m_nStairs >= 0 && (Pool.IsConnected(Pool.m_nStairs) || Pool.m_nDepth != 0)) Pool.m_nStairs = -1;
	}
	UpdatePoolSprites(vPos);
	UpdateRoadSprites(vPos); //without a border next to the pool
	UpdatePipeSprites(vPos); //their posts don't stand in a pool
}

void CTiledMap::UpdatePoolSprites(IntVec vPos)
{
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "pool");
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "poolpart");

	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i, same sides as the cliffs
	const Color WaterColor = { 60,170,225,90 }; //of one plane, they add up. The image is white
	const Color DirtyColor = { 105,120,50,150 }; //completely dirty water

	for (const SPoolTile& Pool : m_aPoolTiles[vPos.y * m_vSize.x + vPos.x])
	{
		const CPool* pPool = GetPool(Pool.m_nPoolID);
		const CPoolAsset* pAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
		if (!pAsset) continue;

		//nDepth: how far it is moved down, nSortDepth: how far the thing itself is below the rim
		auto AddPoolSprite = [&](std::vector<std::shared_ptr<CImageSprite>> aSprites, int nDepth, int nSortDepth, Color TintColor)
		{
			for (std::shared_ptr<CImageSprite>& pSprite : aSprites)
			{
				if (!pSprite) pSprite = std::make_shared<CImageSprite>(); //draws nothing
			}
			SSpriteData Sprite(aSprites, Pool.m_nHeight * 16 + 16 - nDepth);
			Sprite.m_sData = "pool";
			Sprite.m_nSortHeight = Pool.m_nHeight * 16 - nSortDepth;
			Sprite.m_Color = TintColor;
			m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
		};
		const Color White = { 255,255,255,255 };
		const int nFloor = pAsset->GetFloorDepth(Pool.m_nDepth);
		const int nWater = pPool->m_nShownSurface;
		const bool bWater = nWater < nFloor;

		//dirty water has an other color, and the light doesn't get through it
		const double fDirt = pPool->m_nShownDirt / 100.0;
		auto Mix = [fDirt](int nClean, int nDirty) { return (unsigned char)(nClean + (nDirty - nClean) * fDirt); };
		const Color MixedColor = { Mix(WaterColor.r, DirtyColor.r), Mix(WaterColor.g, DirtyColor.g), Mix(WaterColor.b, DirtyColor.b), Mix(WaterColor.a, DirtyColor.a) };

		//a pattern that covers more tiles, it repeats after nSize tiles
		auto AddPattern = [&](const std::vector<std::shared_ptr<CImageSprite>>& aPattern, int nDepth, int nSortDepth, Color TintColor)
		{
			int nSize = 0;
			while ((nSize + 1) * (nSize + 1) <= (int)aPattern.size()) ++nSize;
			if (nSize > 0)
			{
				//where the tile is as seen in each view: the first grows to the lower right, the second to the lower left
				const IntVec aViewPos[4] = { { vPos.x,vPos.y },{ -vPos.y,vPos.x },{ -vPos.x,-vPos.y },{ vPos.y,-vPos.x } };
				std::vector<std::shared_ptr<CImageSprite>> aSprites;
				for (const IntVec& vView : aViewPos)
				{
					const int nColumn = (vView.x % nSize + nSize) % nSize;
					const int nRow = (vView.y % nSize + nSize) % nSize;
					aSprites.push_back(aPattern[nRow * nSize + nColumn]);
				}
				AddPoolSprite(aSprites, nDepth, nSortDepth, TintColor);
			}
		};

		//the walls, only the ones below the two back edges are visible
		for (int i = 0; i < 4; ++i)
		{
			//the wall starts at the ground, or at the floor of the neighbour if that is shallower
			int nWallTop = 0;
			if (Pool.IsConnected(i))
			{
				const SPoolTile* pNeighbour = FindPoolTile(vPos + s_aDirections[i], Pool.m_nHeight);
				nWallTop = pNeighbour ? pAsset->GetFloorDepth(pNeighbour->m_nDepth) : nFloor;
				if (nWallTop >= nFloor) continue;
			}

			std::vector<std::shared_ptr<CImageSprite>> aWalls;
			for (int k = 0; k < 4; ++k)
			{
				const int nSide = (i + k) % 4; //0: back right, 1: front right, 2: front left, 3: back left
				aWalls.push_back(nSide == 0 ? pAsset->GetWallRight() : nSide == 3 ? pAsset->GetWallLeft() : nullptr);
			}
			AddPoolSprite(aWalls, nWallTop, nFloor, White);
		}

		AddPoolSprite({ pAsset->GetFloor() }, nFloor, nFloor, White); //after the walls, it covers their lower end

		//The light is on the floor, but it is drawn right below the surface: the planes between them would hide it.
		//It is weaker on the deeper floors instead
		const int nStrength = nFloor > 0 ? (std::min)(255, 255 * pAsset->GetFloorDepth(0) / nFloor) : 255;
		if (bWater)
		{
			AddPattern(pAsset->GetCaustics(), nFloor, nWater + 1, { 255,255,255,Mix(nStrength, 0) });
		}

		//the surface of the water, and more planes below it until the floor
		for (int nPlane = nWater; nPlane < nFloor; nPlane += pAsset->GetWaterSpacing())
		{
			AddPoolSprite({ pAsset->GetWater() }, nPlane, nPlane, MixedColor);
			if (pAsset->GetWaterSpacing() <= 0) break;
		}

		if (bWater)
		{
			AddPattern(pAsset->GetSurface(), nWater, nWater, { 255,255,255,Mix(255, 110) });
		}

		for (int i = 0; i < 4; ++i)
		{
			std::vector<std::shared_ptr<CImageSprite>> aRims;
			for (int k = 0; k < 4; ++k)
			{
				aRims.push_back(pAsset->GetRim().MakePiece((i + k) % 4, Pool.IsConnected(i), Pool.IsFilled(i), Pool.IsFilled((i + 1) % 4)));
			}
			AddPoolSprite(aRims, 0, 0, White);
		}

		//the water covers the lower layers
		auto AddPart = [&](const SPoolPartAsset& Part, int nEdge)
		{
			for (const SPoolPartAsset::SLayer& Layer : Part.m_aLayers)
			{
				if (Layer.m_aSprites.empty()) continue;
				SSpriteData Sprite = MakePoolPartSprite(Layer, nEdge, Pool.m_nHeight);
				Sprite.m_sData = "poolpart";
				m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
			}
		};
		for (int i = 0; i < 4; ++i)
		{
			if (Pool.HasLadder(i)) AddPart(pAsset->GetLadder(), i);
		}
		if (Pool.m_nStairs >= 0) AddPart(pAsset->GetStairs(), Pool.m_nStairs);
	}
}
