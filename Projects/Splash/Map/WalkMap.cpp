#include "WalkMap.h"
#include "TiledMap.h"
#include "Assets/RoadAsset.h"
#include <map>

const IntVec g_aWalkDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } };

Vec GetStepPoint(IntVec vTile, int nEdge, float fSide, float fAlong)
{
	Vec vInTile; //right of the direction (x,y) is (-y,x)
	switch (nEdge)
	{
	case 0: vInTile = Vec(fSide, fAlong); break;
	case 1: vInTile = Vec(fAlong, fSide); break;
	case 2: vInTile = Vec(1 - fSide, fAlong); break;
	default: vInTile = Vec(fAlong, 1 - fSide); break;
	}
	const IntVec vNext = vTile + g_aWalkDirections[nEdge];
	return Vec(vNext.x + vInTile.x, vNext.y + vInTile.y);
}

float SWalkSurface::GetHeight(float u, float v) const
{
	//a road is always a plane: the corners at the edge it goes up to are one higher
	auto Corner = [this](int nCorner) { return (float)m_nLevel + (m_nSlope >= 0 && (nCorner == m_nSlope || nCorner == (m_nSlope + 1) % 4) ? 1.f : 0.f); };
	const float h0 = Corner(0), h1 = Corner(1), h2 = Corner(2), h3 = Corner(3);
	return h0 + (h1 - h0) * u + (h3 - h0) * v + (h0 - h1 + h2 - h3) * u * v;
}

void CWalkMap::MarkChanged(IntVec vPos)
{
	m_bChanged = true;
	if (m_aChunks.empty()) return; //everything is made at once
	//the links of a tile look at the roads and railings of the tiles next to it
	for (const IntVec& vOffset : { IntVec(0,0), IntVec(0,-1), IntVec(1,0), IntVec(0,1), IntVec(-1,0) })
	{
		const IntVec vTile = vPos + vOffset;
		if (vTile.x < 0 || vTile.x >= m_vSize.x || vTile.y < 0 || vTile.y >= m_vSize.y) continue;
		m_aChunks[GetChunkIndex(vTile)].m_bChanged = true;
	}
}

void CWalkMap::Update()
{
	m_bChanged = false;
	m_vSize = m_Map.GetSize();
	const IntVec vChunks = { (m_vSize.x + s_nWalkChunkSize - 1) / s_nWalkChunkSize, (m_vSize.y + s_nWalkChunkSize - 1) / s_nWalkChunkSize };
	if (vChunks != m_vChunks || (int)m_aChunks.size() != vChunks.x * vChunks.y)
	{
		m_vChunks = vChunks;
		m_aChunks.assign(vChunks.x * vChunks.y, SWalkChunk());
	}
	for (int n = 0; n < (int)m_aChunks.size(); ++n)
	{
		if (m_aChunks[n].m_bChanged) UpdateChunk(n);
	}
	UpdatePortals();
	m_aChunkSurfaceStart.assign(m_aChunks.size() + 1, 0);
	for (size_t n = 0; n < m_aChunks.size(); ++n) m_aChunkSurfaceStart[n + 1] = m_aChunkSurfaceStart[n] + (int)m_aChunks[n].m_aSurfaces.size();
	//the exits: every surface on the border of the map
	if (m_nExitDestination < 0)
	{
		SDestination Exits;
		Exits.m_eType = EDestinationType::Exit;
		Exits.m_sName = "the exit";
		m_aDestinations.push_back(Exits);
		m_nExitDestination = (int)m_aDestinations.size() - 1;
	}
	std::vector<std::pair<IntVec, int>>& aExits = m_aDestinations[m_nExitDestination].m_aPlaces;
	aExits.clear();
	for (const std::pair<IntVec, int>& Place : GetPlaces())
	{
		if (Place.first.x == 0 || Place.first.y == 0 || Place.first.x == m_vSize.x - 1 || Place.first.y == m_vSize.y - 1) aExits.push_back(Place);
	}

	//The surfaces got new indices, every field is made again. Later this can be spread over frames, and skipped for the fields the change can't affect
	for (SDestination& Destination : m_aDestinations)
	{
		if (Destination.m_eType != EDestinationType::Unused) UpdateField(Destination);
	}
}

void CWalkMap::UpdateChunk(int nChunk)
{
	SWalkChunk& Chunk = m_aChunks[nChunk];
	Chunk.m_bChanged = false;
	Chunk.m_aSurfaces.clear();
	Chunk.m_aRegions.clear();
	Chunk.m_aFirst.assign(s_nWalkChunkSize * s_nWalkChunkSize + 1, 0);
	const IntVec vOrigin = { (nChunk % m_vChunks.x) * s_nWalkChunkSize, (nChunk / m_vChunks.x) * s_nWalkChunkSize };

	//a table takes up its whole path tile
	auto IsTableAt = [this](IntVec vPos, int nLevel)
	{
		const SFacility* pFacility = m_Map.GetPark().FindFacilityAt(vPos);
		return pFacility && pFacility->GetInfo().m_eType == EFacilityType::Table && pFacility->m_nLevel == nLevel;
	};

	//the surfaces: one for every road and pool tile, with its links
	for (int nTile = 0; nTile < s_nWalkChunkSize * s_nWalkChunkSize; ++nTile)
	{
		Chunk.m_aFirst[nTile] = (uint16_t)Chunk.m_aSurfaces.size();
		const IntVec vPos = vOrigin + IntVec(nTile % s_nWalkChunkSize, nTile / s_nWalkChunkSize);
		if (vPos.x >= m_vSize.x || vPos.y >= m_vSize.y) continue;
		for (const SRoad& Road : m_Map.GetRoads(vPos))
		{
			if (IsTableAt(vPos, Road.m_nHeight)) continue;
			SWalkSurface Surface;
			Surface.m_nLevel = (int16_t)Road.m_nHeight;
			Surface.m_nSlope = (int8_t)Road.m_nSlope;
			Surface.m_fWashing = (float)m_Map.GetRoadWashing(Road);
			Surface.m_bSunbathing = m_Map.IsSunbathingRoad(Road, vPos);
			for (int i = 0; i < 4; ++i)
			{
				if (m_Map.IsSideTakenAt(vPos, i, Road.m_nHeight)) Surface.m_nTakenSide = (int8_t)i;
			}
			for (int i = 0; i < 4; ++i)
			{
				if (const SPoolTile* pPoolTile = m_Map.FindPoolNextTo(vPos, Road, i))
				{
					if (!m_Map.IsPoolOpen(*pPoolTile)) continue;
					Surface.m_nWaterLinks |= 1 << i;
					if (pPoolTile->HasEntry((i + 2) % 4)) Surface.m_nEntries |= 1 << i;
					Surface.m_aNextLevel[i] = (int16_t)pPoolTile->m_nHeight;
					continue;
				}
				//connected roads, if no railing or fence closes the way
				if (!Road.IsConnected(i)) continue;
				const int nFirst = Road.GetCornerHeight(i), nSecond = Road.GetCornerHeight((i + 1) % 4);
				const IntVec vNext = vPos + g_aWalkDirections[i];
				const SRoad* pNext = m_Map.FindRoad(vNext, (i + 2) % 4, Road.GetEdgeHeight(i));
				if (!pNext || m_Map.IsWayClosed(vPos, i, nFirst, nSecond) || IsTableAt(vNext, pNext->m_nHeight)) continue;
				Surface.m_nLinks |= 1 << i;
				Surface.m_aNextLevel[i] = (int16_t)pNext->m_nHeight;
			}
			Chunk.m_aSurfaces.push_back(Surface);
		}
		for (const SPoolTile& Tile : m_Map.GetPoolTiles(vPos))
		{
			SWalkSurface Surface;
			Surface.m_nLevel = (int16_t)Tile.m_nHeight;
			Surface.m_bWater = true;
			Surface.m_nPoolID = Tile.m_nPoolID;
			Surface.m_bSwimming = m_Map.IsPoolOpen(Tile);
			Surface.m_nWaterDepth = (uint8_t)m_Map.GetPoolWaterDepth(Tile);
			for (int i = 0; i < 4; ++i)
			{
				//over the pool, or out of it
				if (!Tile.IsConnected(i) && (!m_Map.FindRoadNextToPool(vPos, Tile, i) || IsTableAt(vPos + g_aWalkDirections[i], Tile.m_nHeight))) continue;
				if (Tile.HasEntry(i)) Surface.m_nEntries |= 1 << i;
				Surface.m_nLinks |= 1 << i;
				Surface.m_aNextLevel[i] = Tile.IsConnected(i) ? (int16_t)Tile.m_nHeight : (int16_t)m_Map.FindRoadNextToPool(vPos, Tile, i)->m_nHeight;
			}
			Chunk.m_aSurfaces.push_back(Surface);
		}
	}
	Chunk.m_aFirst[s_nWalkChunkSize * s_nWalkChunkSize] = (uint16_t)Chunk.m_aSurfaces.size();

	//The regions: flood fill over the links that stay in the chunk, the water and the land are always separate. Over 256 regions the rest is put into the last one
	const int nNone = -1;
	std::vector<int> aRegions(Chunk.m_aSurfaces.size(), nNone);
	auto FindInChunk = [&](IntVec vLocal, int nLevel)
	{
		const int nTile = vLocal.y * s_nWalkChunkSize + vLocal.x;
		for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
		{
			if (Chunk.m_aSurfaces[n].m_nLevel == nLevel) return n;
		}
		return nNone;
	};
	std::vector<std::pair<int, IntVec>> aQueue; //surface index, tile in the chunk
	for (int nTile = 0; nTile < s_nWalkChunkSize * s_nWalkChunkSize; ++nTile)
	{
		for (int nStart = Chunk.m_aFirst[nTile]; nStart < Chunk.m_aFirst[nTile + 1]; ++nStart)
		{
			if (aRegions[nStart] != nNone) continue;
			const int nRegion = (std::min)((int)Chunk.m_aRegions.size(), 255);
			if (nRegion == (int)Chunk.m_aRegions.size()) Chunk.m_aRegions.push_back(SWalkRegion());
			aQueue.assign(1, { nStart, IntVec(nTile % s_nWalkChunkSize, nTile / s_nWalkChunkSize) });
			aRegions[nStart] = nRegion;
			for (size_t q = 0; q < aQueue.size(); ++q)
			{
				const int nSurface = aQueue[q].first;
				const IntVec vLocal = aQueue[q].second;
				const SWalkSurface& Surface = Chunk.m_aSurfaces[nSurface];
				++Chunk.m_aRegions[nRegion].m_nSurfaces;
				for (int i = 0; i < 4; ++i)
				{
					if (!Surface.HasLink(i)) continue;
					const IntVec vNext = vLocal + g_aWalkDirections[i];
					if (vNext.x < 0 || vNext.x >= s_nWalkChunkSize || vNext.y < 0 || vNext.y >= s_nWalkChunkSize) continue;
					const int nNext = FindInChunk(vNext, Surface.m_aNextLevel[i]);
					if (nNext == nNone || aRegions[nNext] != nNone || Chunk.m_aSurfaces[nNext].m_bWater != Surface.m_bWater) continue;
					aRegions[nNext] = nRegion;
					aQueue.push_back({ nNext, vNext });
				}
			}
		}
	}
	for (size_t n = 0; n < Chunk.m_aSurfaces.size(); ++n) Chunk.m_aSurfaces[n].m_nRegion = (uint8_t)aRegions[n];
}

void CWalkMap::UpdatePortals()
{
	//Along every border of the chunks: the links that go over it, by the pair of regions they connect.
	//A pair that goes on from the previous tile of the border makes that portal longer
	m_aPortals.clear();
	for (SWalkChunk& Chunk : m_aChunks)
	{
		for (SWalkRegion& Region : Chunk.m_aRegions) Region.m_aPortals.clear();
	}

	std::map<std::pair<int, int>, int> mOpen, mNext; //pair of regions -> portal
	auto AddLinks = [&](IntVec vPos, int nEdge, int nAlong)
	{
		mNext.clear();
		const int nChunk = GetChunkIndex(vPos);
		const SWalkChunk& Chunk = m_aChunks[nChunk];
		const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
		for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
		{
			const SWalkSurface& Surface = Chunk.m_aSurfaces[n];
			if (!Surface.HasLink(nEdge)) continue;
			const IntVec vNext = vPos + g_aWalkDirections[nEdge];
			const SWalkSurface* pNext = FindSurface(vNext, Surface.m_aNextLevel[nEdge]);
			if (!pNext || pNext->m_bWater != Surface.m_bWater) continue; //the portals don't have the ways out of the water
			const std::pair<int, int> Pair = { nChunk * 256 + Surface.m_nRegion, GetRegionID(vNext, *pNext) };
			auto it = mOpen.find(Pair);
			if (it != mOpen.end())
			{
				++m_aPortals[it->second].m_nLength;
				mNext[Pair] = it->second;
				continue;
			}
			SPortal Portal;
			Portal.m_vTile = vPos;
			Portal.m_nEdge = (int8_t)nEdge;
			Portal.m_nRegionA = Pair.first;
			Portal.m_nRegionB = Pair.second;
			mNext[Pair] = (int)m_aPortals.size();
			m_aPortals.push_back(Portal);
		}
		std::swap(mOpen, mNext);
	};
	for (int x = s_nWalkChunkSize - 1; x + 1 < m_vSize.x; x += s_nWalkChunkSize)
	{
		mOpen.clear();
		for (int y = 0; y < m_vSize.y; ++y) AddLinks({ x,y }, 1, y);
	}
	for (int y = s_nWalkChunkSize - 1; y + 1 < m_vSize.y; y += s_nWalkChunkSize)
	{
		mOpen.clear();
		for (int x = 0; x < m_vSize.x; ++x) AddLinks({ x,y }, 2, x);
	}

	//the regions know their portals
	for (int n = 0; n < (int)m_aPortals.size(); ++n)
	{
		for (int nID : { m_aPortals[n].m_nRegionA, m_aPortals[n].m_nRegionB })
		{
			SWalkChunk& Chunk = m_aChunks[nID / 256];
			if (nID % 256 < (int)Chunk.m_aRegions.size()) Chunk.m_aRegions[nID % 256].m_aPortals.push_back(n);
		}
	}
}

std::vector<std::pair<IntVec, int>> CWalkMap::GetPlaces() const
{
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (int nChunk = 0; nChunk < (int)m_aChunks.size(); ++nChunk)
	{
		const SWalkChunk& Chunk = m_aChunks[nChunk];
		const IntVec vOrigin = { (nChunk % m_vChunks.x) * s_nWalkChunkSize, (nChunk / m_vChunks.x) * s_nWalkChunkSize };
		for (int nTile = 0; nTile + 1 < (int)Chunk.m_aFirst.size(); ++nTile)
		{
			for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
			{
				aPlaces.push_back({ vOrigin + IntVec(nTile % s_nWalkChunkSize, nTile / s_nWalkChunkSize), Chunk.m_aSurfaces[n].m_nLevel });
			}
		}
	}
	return aPlaces;
}

int CWalkMap::GetSurfaceIndex(IntVec vPos, int nLevel) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y || m_aChunks.empty()) return -1;
	const int nChunk = GetChunkIndex(vPos);
	const SWalkChunk& Chunk = m_aChunks[nChunk];
	if (Chunk.m_aFirst.empty() || nChunk + 1 >= (int)m_aChunkSurfaceStart.size()) return -1;
	const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
	for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
	{
		if (Chunk.m_aSurfaces[n].m_nLevel == nLevel) return m_aChunkSurfaceStart[nChunk] + n;
	}
	return -1;
}

int CWalkMap::AddDestination(EDestinationType eType, int nObjectID, const std::string& sName)
{
	SDestination Destination;
	Destination.m_eType = eType;
	Destination.m_nObjectID = nObjectID;
	Destination.m_sName = sName;
	m_aDestinations.push_back(Destination);
	m_bChanged = true; //its field is made with the walk map
	return (int)m_aDestinations.size() - 1;
}

void CWalkMap::SetDestinationPlaces(int nDestination, const std::vector<std::pair<IntVec, int>>& aPlaces, const std::vector<uint8_t>& aCosts)
{
	m_aDestinations[nDestination].m_aPlaces = aPlaces;
	m_aDestinations[nDestination].m_aCosts = aCosts;
	m_bChanged = true;
}

void CWalkMap::RemoveDestination(int nDestination)
{
	if (nDestination < 0 || nDestination >= (int)m_aDestinations.size()) return;
	m_aDestinations[nDestination] = SDestination();
	m_bChanged = true;
}

void CWalkMap::ClearDestinations()
{
	m_aDestinations.clear();
	m_nExitDestination = -1;
	m_bChanged = true;
}

void CWalkMap::UpdateField(SDestination& Destination)
{
	//From the destination, backwards over the links: a surface gets one more than the surface its link goes to.
	//Climbing out of the water over a plain edge costs more. The surfaces wait in a list for each distance, the costs are small, so a few lists are enough
	const uint16_t nFar = 0xFFFF;
	std::vector<uint16_t>& aDistance = Destination.m_aDistance;
	aDistance.assign(m_aChunkSurfaceStart.empty() ? 0 : m_aChunkSurfaceStart.back(), nFar);
	struct SItem { IntVec m_vTile; int m_nLevel; int m_nIndex; bool m_bWater; };
	const int nLists = s_nPlainEdgeCost + 2;
	std::vector<SItem> aLists[nLists];
	int nWaiting = 0;
	auto Add = [&](const SItem& Item, int nDistance)
	{
		if (nDistance >= aDistance[Item.m_nIndex]) return;
		aDistance[Item.m_nIndex] = (uint16_t)nDistance;
		aLists[nDistance % nLists].push_back(Item);
		++nWaiting;
	};
	for (size_t n = 0; n < Destination.m_aPlaces.size(); ++n)
	{
		const std::pair<IntVec, int>& Place = Destination.m_aPlaces[n];
		const int nIndex = GetSurfaceIndex(Place.first, Place.second);
		if (nIndex < 0) continue;
		Add({ Place.first, Place.second, nIndex, FindSurface(Place.first, Place.second)->m_bWater }, n < Destination.m_aCosts.size() ? Destination.m_aCosts[n] : 0);
	}
	for (int nDistance = 0; nWaiting > 0; ++nDistance)
	{
		std::vector<SItem>& aList = aLists[nDistance % nLists];
		for (const SItem& Item : aList) //the new ones never get into this list
		{
			--nWaiting;
			if (aDistance[Item.m_nIndex] != nDistance) continue; //a shorter way was found since
			for (int i = 0; i < 4; ++i)
			{
				//the surfaces of the next tile whose link comes back over this edge to this surface
				const IntVec vFrom = Item.m_vTile + g_aWalkDirections[i];
				if (vFrom.x < 0 || vFrom.x >= m_vSize.x || vFrom.y < 0 || vFrom.y >= m_vSize.y) continue;
				const int nChunk = GetChunkIndex(vFrom);
				const SWalkChunk& Chunk = m_aChunks[nChunk];
				const int nTile = (vFrom.y % s_nWalkChunkSize) * s_nWalkChunkSize + vFrom.x % s_nWalkChunkSize;
				const int nBack = (i + 2) % 4;
				for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
				{
					const SWalkSurface& Surface = Chunk.m_aSurfaces[n];
					if (!Surface.HasLink(nBack) || Surface.m_aNextLevel[nBack] != Item.m_nLevel) continue;
					const bool bPlainEdge = Surface.m_bWater && !Item.m_bWater && !Surface.HasEntry(nBack);
					Add({ vFrom, Surface.m_nLevel, m_aChunkSurfaceStart[nChunk] + n, Surface.m_bWater }, nDistance + 1 + (bPlainEdge ? s_nPlainEdgeCost : 0));
				}
			}
		}
		aList.clear();
	}
}

const SWalkSurface* CWalkMap::FindSurface(IntVec vPos, int nLevel) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y || m_aChunks.empty()) return nullptr;
	const SWalkChunk& Chunk = m_aChunks[GetChunkIndex(vPos)];
	if (Chunk.m_aFirst.empty()) return nullptr;
	const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
	for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
	{
		if (Chunk.m_aSurfaces[n].m_nLevel == nLevel) return &Chunk.m_aSurfaces[n];
	}
	return nullptr;
}
