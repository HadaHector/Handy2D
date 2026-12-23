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

//Paths on the ground and raised paths, with their supports

namespace
{
	//height of the ground in pixels, from the heights of the corners
	int GetMiddleHeightOf(const int* aHeights)
	{
		//the middle is always on the fold of the tile, same folding as in GetTerrainHit
		if (aHeights[1] == aHeights[3] && (aHeights[0] != aHeights[2] || aHeights[1] <= aHeights[0]))
		{
			return aHeights[1] * 16;
		}
		return (aHeights[0] + aHeights[2]) * 8;
	}

	int GetQuarterHeightOf(const int* aHeights, int nCorner)
	{
		const int nOwn = aHeights[nCorner];
		const int nNextA = aHeights[(nCorner + 1) % 4];
		const int nNextB = aHeights[(nCorner + 3) % 4];
		const int nOpposite = aHeights[(nCorner + 2) % 4];

		//same folding as in GetTerrainHit: along the line between the two next corners, or through this one
		if (nNextA == nNextB && (nOwn != nOpposite || nNextA <= nOwn))
		{
			return nOwn * 8 + (nNextA + nNextB) * 4;
		}
		return nOwn * 12 + nOpposite * 4;
	}
}

int SRoad::GetEdgeHeight(int nEdge) const
{
	if (m_nSlope == -1 || nEdge == (m_nSlope + 2) % 4) return m_nHeight;
	return nEdge == m_nSlope ? m_nHeight + 1 : -1;
}

bool CTiledMap::MakeRoad(uint8_t nRoadType, IntVec vPos, SRoad& Road) const
{
	const STileData& Data = m_aTiles[vPos.y * m_vSize.x + vPos.x];
	const int* aHeights = Data.m_aHeights;
	Road = SRoad();
	Road.m_nRoadType = nRoadType;
	Road.m_nSupportType = m_nSupportToBuild;
	Road.m_nHeight = *std::min_element(aHeights, aHeights + 4);

	const int nRaised = (int)std::count(aHeights, aHeights + 4, Road.m_nHeight + 1);
	if (nRaised == 2)
	{
		for (int i = 0; i < 4; ++i)
		{
			if (aHeights[i] > Road.m_nHeight && aHeights[(i + 1) % 4] > Road.m_nHeight)
			{
				Road.m_nSlope = i;
			}
		}
		if (Road.m_nSlope == -1) return false; //a valley, two opposite corners are raised
	}
	else if (std::count(aHeights, aHeights + 4, Road.m_nHeight) != 4) return false;
	if (GetWaterShape(Data) != Water_Dry) return false;

	return CanPlaceRoad(Road, vPos);
}

bool CTiledMap::CanPlaceRoad(const SRoad& Road, IntVec vPos) const
{
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const STileData& Data = m_aTiles[nIndex];
	if (Road.m_nHeight < 0 || !CanBuildAt(vPos)) return false;
	if (GetWaterShape(Data) != Water_Dry && Road.m_nHeight < Data.m_nWaterHeight) return false;
	for (int i = 0; i < 4; ++i)
	{
		if (Road.GetCornerHeight(i) < Data.m_aHeights[i]) return false;
	}

	const SRoad* pOldRoad = nullptr;
	for (const SRoad& Other : m_aRoads[nIndex])
	{
		if (Other.m_nHeight == Road.m_nHeight) pOldRoad = &Other;
	}
	return CanPay(GetRoadPrice(Road, vPos)) && IsFree(GetRoadBox(Road, vPos), pOldRoad);
}

int CTiledMap::GetRoadPrice(const SRoad& Road, IntVec vPos) const
{
	const int* aGround = m_aTiles[vPos.y * m_vSize.x + vPos.x].m_aHeights;
	bool bOnGround = true; //then the supports aren't visible
	for (int i = 0; i < 4; ++i) bOnGround &= Road.GetCornerHeight(i) == aGround[i];

	for (const SRoad& Other : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		if (Other.m_nHeight == Road.m_nHeight && Other.m_nSlope == Road.m_nSlope && Other.m_nRoadType == Road.m_nRoadType
			&& (bOnGround || Other.m_nSupportType == Road.m_nSupportType)) return 0;
	}
	const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
	return pAsset ? pAsset->GetBuildPrice() : 0;
}

SRoad CTiledMap::MakeRaisedRoad(int nLevel, int nDirection) const
{
	SRoad Road;
	Road.m_nRoadType = m_nRoadToBuild;
	Road.m_nSupportType = m_nSupportToBuild;
	Road.m_nHeight = nLevel;
	if (m_eRoadSlope == ERoadSlope::Up)
	{
		Road.m_nSlope = nDirection;
	}
	else if (m_eRoadSlope == ERoadSlope::Down)
	{
		Road.m_nSlope = (nDirection + 2) % 4; //it goes up to where it comes from
		Road.m_nHeight = nLevel - 1;
	}
	return Road;
}

int CTiledMap::FindRoadDirection(const STerrainHit& Hit, int nLevel) const
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } };
	for (int i = 0; i < 4; ++i)
	{
		if (FindRoad(Hit.m_vTile + s_aDirections[i], (i + 2) % 4, nLevel)) return (i + 2) % 4;
	}
	return Hit.m_nEdge;
}

void CTiledMap::DrawRaisedRoad(const STerrainHit& Hit)
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i

	//the level where the next tile starts
	auto GetEnd = [](const SRoad& Road, int nDirection) { return Road.GetEdgeHeight(nDirection); };

	if (Input::GetKey(MOUSE_LEFT).pressed)
	{
		//pressing on a road continues that one
		IntVec vRoadTile;
		if (const SRoad* pRoad = GetRoadUnderCursor(vRoadTile))
		{
			m_bDrawing = true;
			m_vLastDrawnTile = vRoadTile;
			m_LastDrawnRoad = *pRoad;
			m_nDrawLevel = pRoad->m_nHeight;
			return; //Hit is still at the old level
		}

		if (Hit.m_vTile == IntVec(-1, -1)) return;
		const int nDirection = FindRoadDirection(Hit, m_nRoadLevel);
		const SRoad Road = MakeRaisedRoad(m_nRoadLevel, nDirection);
		if (!CanPlaceRoad(Road, Hit.m_vTile)) return;
		AddRoad(Road, Hit.m_vTile);
		m_bDrawing = true;
		m_vLastDrawnTile = Hit.m_vTile;
		m_LastDrawnRoad = Road;
		m_nDrawLevel = m_nRoadLevel;
		m_nRoadLevel = GetEnd(Road, nDirection);
		return;
	}

	if (!m_bDrawing || Hit.m_vTile == IntVec(-1, -1)) return;

	//goes to the tile step by step, to be always connected
	while (m_vLastDrawnTile != Hit.m_vTile)
	{
		const IntVec vDiff = Hit.m_vTile - m_vLastDrawnTile;
		const int aTries[2] = { vDiff.x > 0 ? 1 : vDiff.x < 0 ? 3 : -1, vDiff.y > 0 ? 2 : vDiff.y < 0 ? 0 : -1 };
		bool bMoved = false;
		for (int nDirection : aTries)
		{
			if (nDirection == -1 || bMoved) continue;
			const int nLevel = GetEnd(m_LastDrawnRoad, nDirection);
			if (nLevel == -1) continue; //the side of a slope

			const IntVec vNext = m_vLastDrawnTile + s_aDirections[nDirection];
			SRoad Next;
			if (const SRoad* pRoad = FindRoad(vNext, (nDirection + 2) % 4, nLevel))
			{
				Next = *pRoad; //it is already connected
			}
			else
			{
				Next = MakeRaisedRoad(nLevel, nDirection);
				if (!CanPlaceRoad(Next, vNext)) continue;
				AddRoad(Next, vNext);
			}
			m_vLastDrawnTile = vNext;
			m_LastDrawnRoad = Next;
			m_nRoadLevel = GetEnd(Next, nDirection);
			bMoved = true;
		}
		if (!bMoved) break;
	}
}

bool CTiledMap::CreateRoad(uint8_t nRoadType, IntVec vPos)
{
	SRoad Road;
	if (!MakeRoad(nRoadType, vPos, Road)) return false;

	AddRoad(Road, vPos);
	return true;
}

void CTiledMap::AddRoad(const SRoad& Road, IntVec vPos)
{
	PayForBuilding(GetRoadPrice(Road, vPos));
	std::vector<SRoad>& aRoads = m_aRoads[vPos.y * m_vSize.x + vPos.x];
	aRoads.erase(std::remove_if(aRoads.begin(), aRoads.end(),
		[&](const SRoad& Other) { return Other.m_nHeight == Road.m_nHeight; }), aRoads.end());
	aRoads.push_back(Road);
	RemoveLooseEdges(vPos);
	UpdateRoadsAround(vPos);
}

void CTiledMap::UpdateRoadsAround(IntVec vPos)
{
	//the diagonal neighbours too, their corners can become filled
	for (int y = vPos.y - 1; y <= vPos.y + 1; ++y)
	{
		for (int x = vPos.x - 1; x <= vPos.x + 1; ++x)
		{
			if (x < 0 || x >= m_vSize.x || y < 0 || y >= m_vSize.y) continue;
			UpdateRoads({ x,y });
		}
	}
}

uint8_t CTiledMap::GetRoadType(const std::string& sRoadType)
{
	for (size_t i = 0; i < m_aRoadTypes.size(); ++i)
	{
		if (m_aRoadTypes[i].GetName() == sRoadType) return (uint8_t)i;
	}
	m_aRoadTypes.push_back(TDataLink<CRoadAsset>(sRoadType));
	return (uint8_t)(m_aRoadTypes.size() - 1);
}

double CTiledMap::GetRoadWashing(const SRoad& Road) const
{
	const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
	return pAsset ? pAsset->GetWashing() : 0;
}

bool CTiledMap::IsSunbathingRoad(const SRoad& Road, IntVec vPos) const
{
	const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
	if (!pAsset || !pAsset->IsSunbathing() || Road.m_nSlope != -1) return false;
	const SFacility* pFacility = m_Park.FindFacilityAt(vPos);
	return !pFacility || pFacility->m_nLevel != Road.m_nHeight; //nothing stands there
}

const SRoad* CTiledMap::FindRoad(IntVec vPos, int nEdge, int nHeight) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return nullptr;
	for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		if (Road.GetEdgeHeight(nEdge) == nHeight) return &Road;
	}
	return nullptr;
}

bool CTiledMap::HasFlatRoad(IntVec vPos, int nHeight) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return false;
	for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		if (Road.m_nSlope == -1 && Road.m_nHeight == nHeight) return true;
	}
	return false;
}

uint8_t CTiledMap::GetRoadConnections(const SRoad& Road, IntVec vPos) const
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i, same sides as the cliffs

	uint8_t nConnections = 0;
	for (int i = 0; i < 4; ++i)
	{
		//two roads are connected if they are at the same height on their common edge
		const int nHeight = Road.GetEdgeHeight(i);
		if (nHeight != -1 && FindRoad(vPos + s_aDirections[i], (i + 2) % 4, nHeight))
		{
			nConnections |= 1 << i;
		}

		//corner i is between edges i-1 and i, it is filled if all the four tiles around it have a flat road at this height
		const IntVec vA = s_aDirections[(i + 3) % 4];
		const IntVec vB = s_aDirections[i];
		if (Road.m_nSlope == -1
			&& HasFlatRoad(vPos + vA, Road.m_nHeight)
			&& HasFlatRoad(vPos + vB, Road.m_nHeight)
			&& HasFlatRoad(vPos + vA + vB, Road.m_nHeight))
		{
			nConnections |= 16 << i;
		}
	}
	return nConnections;
}

void CTiledMap::UpdateRoads(IntVec vPos)
{
	for (SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		Road.m_nConnections = GetRoadConnections(Road, vPos);
	}
	UpdateRoadSprites(vPos);
	UpdatePipeSprites(vPos); //their posts don't stand on a road
}

std::vector<SSpriteData> CTiledMap::GetRoadSprites(const SRoad& Road, IntVec vPos) const
{
	std::vector<SSpriteData> aResult;
	const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
	if (!pAsset) return aResult;
	const int nSpriteHeight = Road.m_nHeight * 16 + 16;

	if (Road.m_nSlope != -1)
	{
		//the images are in the order of the edges on the screen, so the edge is simply their rotation
		std::vector<std::shared_ptr<CImageSprite>> aSprites;
		for (const std::shared_ptr<CImageSprite>& pSprite : pAsset->GetSlope())
		{
			aSprites.push_back(pSprite ? pSprite : std::make_shared<CImageSprite>()); //an empty one draws nothing
		}
		if (aSprites.size() == 4)
		{
			aResult.push_back(SSpriteData(aSprites, nSpriteHeight, Road.m_nSlope));
		}
	}
	else
	{
		//It has no border next to a pool, a shower or the door of a building either, that is only how it looks: the connections are for walking too.
		//A corner has no border if there is a road, a pool or a shower on all the four tiles around it
		static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i
		auto IsPool = [&](IntVec vTile) { return FindPoolTile(vTile, Road.m_nHeight) != nullptr; };
		auto IsShower = [&](IntVec vTile)
		{
			const SFacility* pFacility = m_Park.FindFacilityAt(vTile);
			return pFacility && pFacility->GetInfo().m_eType == EFacilityType::Shower && pFacility->m_nLevel == Road.m_nHeight;
		};
		auto IsCovered = [&](IntVec vTile) { return HasFlatRoad(vTile, Road.m_nHeight) || IsPool(vTile) || IsShower(vTile); };
		const bool bBasin = pAsset->GetWashing() > 0; //that is only open to the basins next to it
		auto IsBasin = [&](IntVec vTile)
		{
			const SRoad* pOther = HasFlatRoad(vTile, Road.m_nHeight) ? FindRoad(vTile, 0, Road.m_nHeight) : nullptr;
			return pOther && pOther->m_nRoadType == Road.m_nRoadType;
		};
		bool aOpen[4], aFilled[4];
		for (int i = 0; i < 4; ++i)
		{
			const IntVec vA = s_aDirections[(i + 3) % 4], vB = s_aDirections[i];
			aOpen[i] = Road.IsConnected(i) || IsPool(vPos + vB) || OpensTo(vPos, i, Road.m_nHeight);
			aFilled[i] = IsCovered(vPos + vA) && IsCovered(vPos + vB) && IsCovered(vPos + vA + vB);
			if (!bBasin) continue;
			aOpen[i] = IsBasin(vPos + vB);
			aFilled[i] = IsBasin(vPos + vA) && IsBasin(vPos + vB) && IsBasin(vPos + vA + vB);
		}

		//one piece for every edge
		for (int i = 0; i < 4; ++i)
		{
			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (int k = 0; k < 4; ++k)
			{
				aSprites.push_back(pAsset->GetFlat().MakePiece((i + k) % 4, aOpen[i], aFilled[i], aFilled[(i + 1) % 4]));
			}
			aResult.push_back(SSpriteData(aSprites, nSpriteHeight));
		}
	}

	for (SSpriteData& Sprite : aResult)
	{
		Sprite.m_sData = "road";
		Sprite.m_nSortHeight = Road.m_nHeight * 16;
	}
	return aResult;
}

std::vector<CTiledMap::SlotSprite> CTiledMap::GetSupportSprites(const SRoad& Road, IntVec vPos) const
{
	std::vector<SlotSprite> aResult;
	const CSupportAsset* pAsset = Road.m_nSupportType < m_aSupportTypes.size() ? m_aSupportTypes[Road.m_nSupportType].Get() : nullptr;
	if (!pAsset) return aResult;

	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const int* aGround = m_aTiles[nIndex].m_aHeights;
	bool bRaised = false;
	for (int i = 0; i < 4; ++i)
	{
		if (Road.GetCornerHeight(i) > aGround[i]) bRaised = true;
	}
	if (!bRaised) return aResult;

	//What the legs stand on, in pixels: the ground, the floor of a pool, or a road below this one
	int aBottoms[4];
	int nMiddleBottom = GetMiddleHeightOf(aGround);
	for (int i = 0; i < 4; ++i) aBottoms[i] = aGround[i] * 16;
	for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
	{
		const CPool* pPool = GetPool(Tile.m_nPoolID);
		const CPoolAsset* pPoolAsset = pPool ? GetPoolAsset(*pPool) : nullptr;
		if (!pPoolAsset) continue;
		nMiddleBottom = Tile.m_nHeight * 16 - pPoolAsset->GetFloorDepth(Tile.m_nDepth);
		for (int& nBottom : aBottoms) nBottom = nMiddleBottom;
	}
	auto GetMiddle = [](const SRoad& Any) { return Any.m_nHeight * 16 + (Any.m_nSlope != -1 ? 8 : 0); };
	bool bRoadBelow = false;
	for (const SRoad& Other : m_aRoads[nIndex])
	{
		if (Other.m_nHeight >= Road.m_nHeight) continue;
		bRoadBelow = true;
		for (int i = 0; i < 4; ++i) aBottoms[i] = (std::max)(aBottoms[i], Other.GetCornerHeight(i) * 16);
		nMiddleBottom = (std::max)(nMiddleBottom, GetMiddle(Other));
	}

	//a part of an image
	auto MakePiece = [](CImageSprite& Image, IntRect Source, IntVec vAt)
	{
		std::shared_ptr<CImageSprite> pPiece = std::make_shared<CImageSprite>();
		pPiece->SetTexture(Image.GetTexture());
		pPiece->SetSourceRect(Source);
		pPiece->SetSize(Vec((float)Source.GetSize().x, (float)Source.GetSize().y));
		pPiece->SetPos(Vec((float)vAt.x, (float)vAt.y));
		return pPiece;
	};
	const int nDeck = Road.m_nHeight * 16;

	//aFeet: where it stands on a 64x64 ground image, for the back, right, front and left one
	auto AddLeg = [&](const std::shared_ptr<CImageSprite>& pImage, const std::shared_ptr<CImageSprite>& pFoot, const std::vector<IntVec>& aFeet, STileSpriteData::ETileSpriteSlot eSlot, int nRotation, int nBottom, int nTop)
	{
		if (!pImage) return;
		const IntVec vSource = pImage->GetSourceRect().GetUpperLeft();
		const int nWidth = (int)pImage->GetSize().x;

		if (pFoot && nBottom < nTop)
		{
			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (const IntVec& vFoot : aFeet)
			{
				const int nFootWidth = (int)pFoot->GetSize().x;
				aSprites.push_back(MakePiece(*pFoot, pFoot->GetSourceRect(), { vFoot.x - nFootWidth / 2, vFoot.y - nFootWidth / 4 }));
			}
			SSpriteData Sprite(aSprites, nBottom + 16, nRotation);
			Sprite.m_nSortHeight = (std::min)(nBottom, nDeck);
			aResult.push_back({ nBottom < nDeck ? eSlot : STileSpriteData::Ground, Sprite });
		}

		//One piece for every level, the first and the last one can be shorter. So water can be drawn between them
		for (int nFrom = nBottom; nFrom < nTop; )
		{
			const int nLevel = (int)std::floor(nFrom / 16.0) * 16;
			const int nTo = (std::min)(nLevel + 16, nTop);
			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (const IntVec& vFoot : aFeet)
			{
				aSprites.push_back(MakePiece(*pImage, IntRect(vSource.x, vSource.y + nLevel + 16 - nTo, nWidth, nTo - nFrom),
					{ vFoot.x - nWidth / 2, vFoot.y - (nTo - nFrom) }));
			}
			SSpriteData Sprite(aSprites, nFrom + 16, nRotation);
			//below a slope they can be higher than its lower end, that is the height of the deck. Those are drawn right before the deck
			Sprite.m_nSortHeight = (std::min)(nFrom, nDeck);
			aResult.push_back({ nFrom < nDeck ? eSlot : STileSpriteData::Ground, Sprite });
			nFrom = nTo;
		}
	};
	for (int i = 0; i < 4; ++i)
	{
		//the feet are for the corners on the screen, so the corner is simply their rotation
		AddLeg(pAsset->GetLeg(), pAsset->GetLegFoot(), { { 32,22 },{ 53,32 },{ 32,42 },{ 11,32 } }, (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Support0 + i), i, aBottoms[i], Road.GetCornerHeight(i) * 16);
	}
	AddLeg(pAsset->GetPillar(), pAsset->GetPillarFoot(), { { 32,32 } }, STileSpriteData::SupportMiddle, 0, nMiddleBottom, GetMiddle(Road));

	//The braces are in the slots of the railings: those at the back are behind the legs, those at the front are over them
	const std::vector<std::shared_ptr<CImageSprite>>& aBraces = pAsset->GetBraces();
	if (aBraces.size() == 2 && aBraces[0] && aBraces[1] && !bRoadBelow) //they would be in the way of the road below
	{
		//the upper left corner of the images on a 64x64 ground image, for every edge on the screen, and the position of the slot there
		static const IntVec s_aPositions[4] = { { 32,6 },{ 32,16 },{ 11,16 },{ 11,6 } };
		static const IntVec s_aSlots[4] = { { 32,0 },{ 32,15 },{ 0,15 },{ 0,0 } };
		std::vector<std::shared_ptr<CImageSprite>> aSprites;
		for (int k = 0; k < 4; ++k)
		{
			CImageSprite& Image = *aBraces[k % 2];
			aSprites.push_back(MakePiece(Image, Image.GetSourceRect(), s_aPositions[k] - s_aSlots[k]));
		}
		for (int i = 0; i < 4; ++i)
		{
			if (!IsOpenSide(Road, vPos, i)) continue;
			const int nOther = (i + 1) % 4;
			const int nTop = (std::min)(Road.GetCornerHeight(i), Road.GetCornerHeight(nOther)) * 16;
			for (int nFrom = (int)std::ceil((std::max)(aBottoms[i], aBottoms[nOther]) / 16.0) * 16; nFrom < nTop; nFrom += 16)
			{
				SSpriteData Sprite(aSprites, nFrom + 16, i);
				Sprite.m_nSortHeight = nFrom;
				aResult.push_back({ (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + i), Sprite });
			}
		}
	}

	std::vector<std::shared_ptr<CImageSprite>> aDeck;
	if (Road.m_nSlope == -1)
		aDeck.push_back(pAsset->GetFlat());
	else
		aDeck = pAsset->GetSlope();
	if (aDeck.size() == 1 || aDeck.size() == 4)
	{
		for (std::shared_ptr<CImageSprite>& pSprite : aDeck)
		{
			if (!pSprite) pSprite = std::make_shared<CImageSprite>(); //draws nothing
		}
		SSpriteData Deck(aDeck, Road.m_nHeight * 16 + 16, (std::max)(0, Road.m_nSlope));
		Deck.m_nSortHeight = Road.m_nHeight * 16;
		aResult.push_back({ STileSpriteData::Ground, Deck });
	}

	if (const CEdgeAsset* pRailing = pAsset->GetRailing())
	{
		const STileData Shape = GetRoadShape(Road, vPos);
		for (int i = 0; i < 4; ++i)
		{
			if (!HasOwnRailing(Road, vPos, i)) continue;
			aResult.push_back({ (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + i), GetEdgeSprite(*pRailing, i, Shape) });
		}
	}

	for (SlotSprite& Sprite : aResult) Sprite.second.m_sData = "road";
	return aResult;
}

void CTiledMap::UpdateRoadSprites(IntVec vPos)
{
	MarkWalkChanged(vPos); //every change of the roads comes here, also the ones by the terrain
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "road");
	for (int nSlot = STileSpriteData::Support0; nSlot <= STileSpriteData::SupportMiddle; ++nSlot)
	{
		m_Renderer.RemoveSprites(vPos, (STileSpriteData::ETileSpriteSlot)nSlot, "road");
	}
	for (int i = 0; i < 4; ++i)
	{
		m_Renderer.RemoveSprites(vPos, (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + i), "road");
	}

	for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		for (const SlotSprite& Support : GetSupportSprites(Road, vPos)) //the road is over the deck
		{
			m_Renderer.AddSprite(vPos, Support.first, Support.second);
		}
		for (const SSpriteData& Sprite : GetRoadSprites(Road, vPos))
		{
			m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
		}
	}
}
