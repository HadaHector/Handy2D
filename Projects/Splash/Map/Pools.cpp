#include "TiledMap.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include <random>
#include "SplashGame.h"
#include "Assets/Asset.h"
#include "Assets/TileAsset.h"
#include "Assets/CliffAsset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/RoadAsset.h"
#include "Assets/PoolAsset.h"
#include "Assets/SupportAsset.h"

//Pools: their tiles, water and sprites. CPool itself is in Pool.cpp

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

bool CTiledMap::CanAddPoolTile(const CPool& Pool, IntVec vPos, uint8_t nDepth) const
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } };

	if (!Pool.CanChangeTiles() || !CanBuildAt(vPos)) return false;

	const STileData& Data = m_aTiles[vPos.y * m_vSize.x + vPos.x];
	const int nHeight = Data.m_aHeights[0];
	if (std::count(Data.m_aHeights, Data.m_aHeights + 4, nHeight) != 4) return false;
	if (GetWaterShape(Data) != Water_Dry) return false;

	//only a tile of this pool can be there already
	const SPoolTile* pOldTile = FindPoolTile(vPos, nHeight);
	if (pOldTile && pOldTile->m_nPoolID != Pool.GetID()) return false;
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	if (!pOldTile && pAsset && !CanPay(pAsset->GetBuildPrice())) return false; //changing the depth is free

	if (!Pool.GetTiles().empty())
	{
		if (nHeight != Pool.m_nHeight) return false;
		const bool bNextToPool = std::any_of(s_aDirections, s_aDirections + 4, [&](IntVec vDirection)
		{
			const SPoolTile* pNeighbour = FindPoolTile(vPos + vDirection, nHeight);
			return pNeighbour && pNeighbour->m_nPoolID == Pool.GetID();
		});
		if (!pOldTile && !bNextToPool) return false;
	}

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
	if (!pPool || !pPool->CanChangeTiles() || !pPool->IsConnectedWithout(vPos)) return false;
	const CPoolAsset* pAsset = GetPoolAsset(*pPool);
	const int nPrice = pAsset ? pAsset->GetDestroyPrice() : 0;
	if (!CanPay(nPrice)) return false;
	PayForBuilding(nPrice);

	std::vector<SPoolTile>& aTiles = m_aPoolTiles[vPos.y * m_vSize.x + vPos.x];
	aTiles.erase(std::remove_if(aTiles.begin(), aTiles.end(),
		[&](const SPoolTile& Tile) { return Tile.m_nHeight == nHeight; }), aTiles.end());
	pPool->RemoveTile(vPos);

	UpdateTerrainSprites(vPos); //shows the ground again
	for (int y = (std::max)(0, vPos.y - 1); y <= (std::min)(m_vSize.y - 1, vPos.y + 1); ++y)
	{
		for (int x = (std::max)(0, vPos.x - 1); x <= (std::min)(m_vSize.x - 1, vPos.x + 1); ++x)
		{
			UpdatePoolTiles({ x,y });
		}
	}

	if (pPool->GetTiles().empty())
	{
		const int nID = pPool->GetID();
		m_WalkMap.RemoveDestination(pPool->m_nDestination);
		CSplashGame::GetInstance()->DeletePoolWindow(nID);
		m_aPools.erase(std::remove_if(m_aPools.begin(), m_aPools.end(),
			[&](const std::unique_ptr<CPool>& pOther) { return pOther->GetID() == nID; }), m_aPools.end());
	}
	return true;
}

void CTiledMap::DrawPool(IntVec vTile, bool bStart)
{
	if (bStart)
	{
		m_nDrawnPool = 0;
		if (const SPoolTile* pTile = FindPoolTile(vTile, GetTileData(vTile).m_aHeights[0]))
		{
			m_nDrawnPool = pTile->m_nPoolID;
			return;
		}

		CPool& Pool = CreatePool(m_nPoolToBuild);
		if (AddPoolTile(Pool, vTile))
			m_nDrawnPool = Pool.GetID();
		else
			m_aPools.pop_back();
		return;
	}

	CPool* pPool = GetPool(m_nDrawnPool);
	if (!pPool) return;

	//the mouse can jump over tiles, and the tiles have to be next to each other: go there step by step
	IntVec vStep = m_vLastDrawnTile;
	while (vStep != vTile)
	{
		if (vStep.x != vTile.x)
			vStep.x += vStep.x < vTile.x ? 1 : -1;
		else
			vStep.y += vStep.y < vTile.y ? 1 : -1;

		//the tiles it already has keep their depth
		if (!FindPoolTile(vStep, pPool->m_nHeight))
		{
			AddPoolTile(*pPool, vStep);
		}
	}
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
	const std::vector<int> aSwimmers = m_Guests.CountSwimmers();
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
	}
	UpdatePoolSprites(vPos);
	UpdatePipeSprites(vPos); //their posts don't stand in a pool
}

void CTiledMap::UpdatePoolSprites(IntVec vPos)
{
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "pool");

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
	}
}
