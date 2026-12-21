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

//Objects, railings, and the space the things take up

std::vector<SBox> CTiledMap::GetObjectBoxes(const SPlacedObject& Object, IntVec vPos) const
{
	const bool bSmallObject = Object.m_pAsset->GetSpriteSlot() == STileSpriteData::SmallObject0;
	static const IntVec s_aQuarters[4] = { { 0,0 },{ 8,0 },{ 8,8 },{ 0,8 } };

	std::vector<SBox> aBoxes;
	for (const SBox& AssetBox : Object.m_pAsset->GetBoxes())
	{
		SBox Box = AssetBox.GetRotated(Object.m_nRotation, bSmallObject ? 8 : 16);
		Box.m_vPos += vPos * 16;
		if (bSmallObject) Box.m_vPos += s_aQuarters[Object.m_nCorner];
		Box.m_nBottom += Object.m_nHeight;
		aBoxes.push_back(Box);
	}
	return aBoxes;
}

SBox CTiledMap::GetRoadBox(const SRoad& Road, IntVec vPos) const
{
	const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
	SBox Box;
	Box.m_vPos = vPos * 16;
	Box.m_vSize = { 16,16 };
	Box.m_nBottom = Road.m_nHeight * 16;
	Box.m_nHeight = (Road.m_nSlope >= 0 ? 16 : 0) + (pAsset ? pAsset->GetClearance() : 0);
	return Box;
}

SBox CTiledMap::GetPoolBox(const SPoolTile& Tile, int nPoolType, IntVec vPos) const
{
	const CPoolAsset* pAsset = nPoolType < (int)m_aPoolTypes.size() ? m_aPoolTypes[nPoolType].Get() : nullptr;
	const int nFloor = pAsset ? pAsset->GetFloorDepth(Tile.m_nDepth) : 0;
	SBox Box;
	Box.m_vPos = vPos * 16;
	Box.m_vSize = { 16,16 };
	Box.m_nBottom = Tile.m_nHeight * 16 - nFloor;
	Box.m_nHeight = nFloor + (pAsset ? pAsset->GetClearance() : 0);
	return Box;
}

bool CTiledMap::IsFree(const SBox& Box, const SRoad* pIgnoredRoad, const SPoolTile* pIgnoredPool) const
{
	//things can reach over to the tiles next to theirs, but not further
	const IntVec vLast = Box.m_vPos + Box.m_vSize - IntVec(1, 1);
	for (int y = (std::max)(0, Box.m_vPos.y / 16 - 1); y <= (std::min)(m_vSize.y - 1, vLast.y / 16 + 1); ++y)
	{
		for (int x = (std::max)(0, Box.m_vPos.x / 16 - 1); x <= (std::min)(m_vSize.x - 1, vLast.x / 16 + 1); ++x)
		{
			const int nIndex = y * m_vSize.x + x;
			for (const SPlacedObject& Object : m_aObjects[nIndex])
			{
				for (const SBox& Other : GetObjectBoxes(Object, { x,y }))
				{
					if (Box.Overlaps(Other)) return false;
				}
			}
			for (const SRoad& Road : m_aRoads[nIndex])
			{
				if (&Road != pIgnoredRoad && Box.Overlaps(GetRoadBox(Road, { x,y }))) return false;
			}
			for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
			{
				const CPool* pPool = GetPool(Tile.m_nPoolID);
				if (pPool && &Tile != pIgnoredPool && Box.Overlaps(GetPoolBox(Tile, pPool->GetPoolType(), { x,y }))) return false;
			}
		}
	}
	return true;
}

SPlacedObject CTiledMap::MakeObject(const CAsset* pAsset, IntVec vPos, int nRotation, int nCorner)
{
	const bool bSmallObject = pAsset->GetSpriteSlot() == STileSpriteData::SmallObject0;
	SPlacedObject Object;
	Object.m_pAsset = pAsset;
	Object.m_nHeight = bSmallObject ? GetQuarterHeight(vPos, nCorner) : GetMiddleHeight(vPos);
	Object.m_nCorner = bSmallObject ? (uint8_t)nCorner : 0;
	Object.m_nRotation = (uint8_t)nRotation;
	return Object;
}

bool CTiledMap::CanPlaceObject(const SPlacedObject& Object, IntVec vPos) const
{
	const STileSpriteData::ETileSpriteSlot eSlot = Object.m_pAsset->GetSpriteSlot();
	if (eSlot != STileSpriteData::SmallObject0 && eSlot != STileSpriteData::Object) return false; //todo others

	if (IsInWater(Object, m_aTiles[vPos.y * m_vSize.x + vPos.x])) return false;

	for (const SBox& Box : GetObjectBoxes(Object, vPos))
	{
		if (!IsFree(Box)) return false;
	}
	return true;
}

SSpriteData CTiledMap::GetObjectSprite(const SPlacedObject& Object) const
{
	SSpriteData Data = Object.m_pAsset->GetSpriteData();
	Data.m_nHeight += Object.m_nHeight;
	Data.m_nSortHeight = Object.m_nHeight;
	Data.m_nRotation = Object.m_nRotation;
	return Data;
}

STileSpriteData::ETileSpriteSlot CTiledMap::GetObjectSlot(const SPlacedObject& Object) const
{
	const STileSpriteData::ETileSpriteSlot eSlot = Object.m_pAsset->GetSpriteSlot();
	return eSlot == STileSpriteData::SmallObject0 ? (STileSpriteData::ETileSpriteSlot)(eSlot + Object.m_nCorner) : eSlot;
}

bool CTiledMap::CreateObject(const CAsset* pAsset, IntVec vPos, int nRotation, int nCorner)
{
	if (!pAsset) return false;

	const SPlacedObject Object = MakeObject(pAsset, vPos, nRotation, nCorner);
	if (!CanPlaceObject(Object, vPos)) return false;

	m_aObjects[vPos.y * m_vSize.x + vPos.x].push_back(Object);
	m_Renderer.AddSprite(vPos, GetObjectSlot(Object), GetObjectSprite(Object));
	return true;
}

SSpriteData CTiledMap::GetEdgeSprite(const CEdgeAsset& Asset, int nEdge, const STileData& Data) const
{
	std::vector<std::shared_ptr<CImageSprite>> aSprites;
	for (int k = 0; k < 4; ++k)
	{
		const SEdgeView View = GetEdgeView(Data, nEdge, k);
		const SEdgeSprites& Sprites = View.m_nSide % 2 == 0 ? Asset.GetDownRight() : Asset.GetDownLeft();
		std::shared_ptr<CImageSprite> pSprite = View.m_nSlope == 0 ? Sprites.m_pLevel : View.m_nSlope > 0 ? Sprites.m_pLeftUp : Sprites.m_pRightUp;
		aSprites.push_back(pSprite ? pSprite : std::make_shared<CImageSprite>()); //an empty one draws nothing
	}

	const int nLower = (std::min)(Data.m_aHeights[nEdge], Data.m_aHeights[(nEdge + 1) % 4]);
	SSpriteData Sprite(aSprites, nLower * 16 + Asset.GetSpriteHeight());
	Sprite.m_nSortHeight = nLower * 16;
	return Sprite;
}

bool CTiledMap::CanPlaceEdge(int nEdge, const STileData& Surface) const
{
	return (std::min)(Surface.m_aHeights[nEdge], Surface.m_aHeights[(nEdge + 1) % 4]) >= Surface.m_nWaterHeight;
}

STileData CTiledMap::GetRoadShape(const SRoad& Road, IntVec vPos) const
{
	STileData Shape = m_aTiles[vPos.y * m_vSize.x + vPos.x];
	for (int i = 0; i < 4; ++i)
	{
		Shape.m_aHeights[i] = Road.GetCornerHeight(i);
	}
	UpdateTileHeight(Shape);
	return Shape;
}

const SRoad* CTiledMap::GetRoadUnderCursor(IntVec& vTile) const
{
	const SSpriteHit& Surface = m_Renderer.GetSurfaceUnderCursor();
	if (Surface.m_vTile == IntVec(-1, -1) || Surface.m_sData != "road") return nullptr;
	for (const SRoad& Road : m_aRoads[Surface.m_vTile.y * m_vSize.x + Surface.m_vTile.x])
	{
		if (Road.m_nHeight * 16 != Surface.m_nSortHeight) continue;
		vTile = Surface.m_vTile;
		return &Road;
	}
	return nullptr;
}

STerrainHit CTiledMap::GetSurfaceHit(IntVec vScreenPos, IntVec vTile, const STileData& Surface) const
{
	//the corners on the screen, only three are needed because it is a plane
	const int nRotation = m_Renderer.GetRotation();
	const int nBack = (4 - nRotation) % 4;
	const IntVec vOrigin = m_Renderer.GetTileRenderPos(vTile);
	const IntVec vBack = vOrigin + IntVec(32, -Surface.m_aHeights[nBack] * 16);
	const IntVec vRight = vOrigin + IntVec(64, 16 - Surface.m_aHeights[(nBack + 1) % 4] * 16) - vBack;
	const IntVec vLeft = vOrigin + IntVec(0, 16 - Surface.m_aHeights[(nBack + 3) % 4] * 16) - vBack;
	const IntVec vPos = m_Renderer.ScreenToView(vScreenPos) - vBack;

	//vPos = fA * vRight + fB * vLeft
	const double fDet = vRight.x * vLeft.y - vRight.y * vLeft.x;
	const double fA = ((vPos.x + 0.5) * vLeft.y - (vPos.y + 0.5) * vLeft.x) / fDet;
	const double fB = (vRight.x * (vPos.y + 0.5) - vRight.y * (vPos.x + 0.5)) / fDet;

	STerrainHit Hit;
	Hit.m_vTile = vTile;
	const double aDistances[4] = { fB, 1 - fA, 1 - fB, fA }; //back right, front right, front left, back left
	const int nSide = (int)(std::min_element(aDistances, aDistances + 4) - aDistances);
	Hit.m_nEdge = (nSide + 4 - nRotation) % 4;
	return Hit;
}

bool CTiledMap::IsOnRoad(const SPlacedEdge& Edge, IntVec vPos) const
{
	const std::vector<SRoad>& aRoads = m_aRoads[vPos.y * m_vSize.x + vPos.x];
	return std::any_of(aRoads.begin(), aRoads.end(), [&](const SRoad& Road)
	{
		return Road.GetCornerHeight(Edge.m_nEdge) == Edge.GetFirstHeight() && Road.GetCornerHeight((Edge.m_nEdge + 1) % 4) == Edge.GetSecondHeight();
	});
}

bool CTiledMap::IsOpenSide(const SRoad& Road, IntVec vPos, int nEdge) const
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const int nFirst = Road.GetCornerHeight(nEdge);
	const int nSecond = Road.GetCornerHeight((nEdge + 1) % 4);

	const int* aGround = m_aTiles[nIndex].m_aHeights;
	if (nFirst <= aGround[nEdge] && nSecond <= aGround[(nEdge + 1) % 4]) return false;

	//The roads that go on without a step. Slopes next to each other aren't connected, but they don't need a railing between them
	const IntVec vNext = vPos + s_aDirections[nEdge];
	if (vNext.x < 0 || vNext.x >= m_vSize.x || vNext.y < 0 || vNext.y >= m_vSize.y) return true;
	for (const SRoad& Other : m_aRoads[vNext.y * m_vSize.x + vNext.x])
	{
		if (Other.GetCornerHeight((nEdge + 3) % 4) == nFirst && Other.GetCornerHeight((nEdge + 2) % 4) == nSecond) return false;
	}
	return true;
}

bool CTiledMap::HasOwnRailing(const SRoad& Road, IntVec vPos, int nEdge) const
{
	if (!IsOpenSide(Road, vPos, nEdge)) return false;

	const int nHeight = (std::min)(Road.GetCornerHeight(nEdge), Road.GetCornerHeight((nEdge + 1) % 4));
	const std::vector<SPlacedEdge>& aEdges = m_aEdges[vPos.y * m_vSize.x + vPos.x];
	return std::none_of(aEdges.begin(), aEdges.end(), [&](const SPlacedEdge& Edge) { return Edge.m_nEdge == nEdge && Edge.m_nHeight == nHeight; });
}

void CTiledMap::RemoveLooseEdges(IntVec vPos)
{
	MarkWalkChanged(vPos);
	const int* aGround = GetTileData(vPos).m_aHeights;
	std::vector<SPlacedEdge>& aEdges = m_aEdges[vPos.y * m_vSize.x + vPos.x];
	for (size_t i = 0; i < aEdges.size(); )
	{
		const SPlacedEdge Edge = aEdges[i];
		const bool bOnGround = aGround[Edge.m_nEdge] == Edge.GetFirstHeight() && aGround[(Edge.m_nEdge + 1) % 4] == Edge.GetSecondHeight();
		if (bOnGround || IsOnRoad(Edge, vPos))
		{
			++i;
			continue;
		}

		aEdges.erase(aEdges.begin() + i);
		std::vector<SSpriteData>& aSprites = m_Renderer.GetTileData(vPos).m_aSprites[STileSpriteData::Side0 + Edge.m_nEdge];
		aSprites.erase(std::remove_if(aSprites.begin(), aSprites.end(),
			[&](const SSpriteData& Sprite) { return Sprite.m_sData != "road" && Sprite.m_nSortHeight == Edge.m_nHeight * 16; }), aSprites.end());
	}
}

bool CTiledMap::CreateEdge(const CEdgeAsset* pAsset, IntVec vPos, int nEdge, const STileData& Surface)
{
	if (!pAsset || !CanPlaceEdge(nEdge, Surface)) return false;
	MarkWalkChanged(vPos);

	const SSpriteData Sprite = GetEdgeSprite(*pAsset, nEdge, Surface);
	const int nLower = Sprite.m_nSortHeight / 16;
	const STileSpriteData::ETileSpriteSlot eSlot = (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + nEdge);

	//replaces the one at the same height
	std::vector<SPlacedEdge>& aEdges = m_aEdges[vPos.y * m_vSize.x + vPos.x];
	aEdges.erase(std::remove_if(aEdges.begin(), aEdges.end(),
		[&](const SPlacedEdge& Other) { return Other.m_nEdge == nEdge && Other.m_nHeight == nLower; }), aEdges.end());
	SPlacedEdge Edge;
	Edge.m_pAsset = pAsset;
	Edge.m_nHeight = nLower;
	Edge.m_nSlope = Surface.m_aHeights[nEdge] - Surface.m_aHeights[(nEdge + 1) % 4];
	Edge.m_nEdge = (uint8_t)nEdge;
	aEdges.push_back(Edge);

	std::vector<SSpriteData>& aOldSprites = m_Renderer.GetTileData(vPos).m_aSprites[eSlot];
	aOldSprites.erase(std::remove_if(aOldSprites.begin(), aOldSprites.end(),
		[&](const SSpriteData& Other) { return Other.m_sData != "road" && Other.m_nSortHeight == nLower * 16; }), aOldSprites.end());

	m_Renderer.AddSprite(vPos, eSlot, Sprite);
	UpdateRoadSprites(vPos); //a road doesn't need its own railing there
	return true;
}

void CTiledMap::SetEdgeToBuild(const CEdgeAsset* pAsset)
{
	m_pEdgeToBuild = pAsset;
}

bool CTiledMap::IsRailingAt(IntVec vPos, int nEdge, int nFirst, int nSecond) const
{
	for (const SPlacedEdge& Edge : m_aEdges[vPos.y * m_vSize.x + vPos.x])
	{
		if (Edge.m_nEdge == nEdge && Edge.GetFirstHeight() == nFirst && Edge.GetSecondHeight() == nSecond) return true;
	}
	return false;
}
