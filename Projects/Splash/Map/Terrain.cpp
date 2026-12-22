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

//The terrain: heights, what is under the mouse, the ground and cliff sprites, the land tools, the editor's water

namespace
{
	//a and b are the tile coordinates as seen in the view: a grows to the lower right, b to the lower left
	IntVec ViewToTileOf(int nRotation, int a, int b)
	{
		switch (nRotation)
		{
		case 1:  return { b,-a };
		case 2:  return { -a,-b };
		case 3:  return { -b,a };
		default: return { a,b };
		}
	}
}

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

int CTiledMap::GetHeight(IntVec vPos)
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return 0;
	return m_aTiles[vPos.y * m_vSize.x + vPos.x].m_nHeigth;
}

int CTiledMap::GetMiddleHeight(IntVec vPos)
{
	return GetMiddleHeightOf(GetTileData(vPos).m_aHeights);
}

int CTiledMap::GetQuarterHeight(IntVec vPos, int nCorner)
{
	return GetQuarterHeightOf(GetTileData(vPos).m_aHeights, nCorner);
}

STerrainHit CTiledMap::GetLevelHit(IntVec vScreenPos, int nLevel, int nOffset) const
{
	const IntVec vPos = m_Renderer.ScreenToView(vScreenPos) - m_Renderer.GetTileRenderPos({ 0,0 });
	const double fX = (vPos.x + 0.5 - 32) / 32;
	const double fY = (vPos.y + 0.5 + nLevel * 16 + nOffset) / 16;
	const double fA = (fY + fX) / 2;
	const double fB = (fY - fX) / 2;
	const int a = (int)std::floor(fA);
	const int b = (int)std::floor(fB);

	STerrainHit Hit;
	const IntVec vTile = ViewToTileOf(m_Renderer.GetRotation(), a, b);
	if (vTile.x < 0 || vTile.x >= m_vSize.x || vTile.y < 0 || vTile.y >= m_vSize.y) return Hit;
	Hit.m_vTile = vTile;

	//how far the edges are: back right, front right, front left, back left
	const double aDistances[4] = { fB - b, 1 - (fA - a), 1 - (fB - b), fA - a };
	const int nSide = (int)(std::min_element(aDistances, aDistances + 4) - aDistances);
	Hit.m_nEdge = (nSide + 4 - m_Renderer.GetRotation()) % 4;
	return Hit;
}

STerrainHit CTiledMap::GetTerrainHit(IntVec vScreenPos, bool bWater) const
{
	vScreenPos = m_Renderer.ScreenToView(vScreenPos); //everything below is in the view
	const int nRotation = m_Renderer.GetRotation();
	const IntVec vOrigin = m_Renderer.GetTileRenderPos({ 0,0 });

	auto IsOnMap = [this](IntVec vTile) { return vTile.x >= 0 && vTile.x < m_vSize.x && vTile.y >= 0 && vTile.y < m_vSize.y; };

	auto ViewToTile = [nRotation](int a, int b) { return ViewToTileOf(nRotation, a, b); };

	//corners in the view, turned into the map's corner numbers
	const int nBack = (4 - nRotation) % 4;
	const int nRight = (nBack + 1) % 4;
	const int nFront = (nBack + 2) % 4;
	const int nLeft = (nBack + 3) % 4;

	//the screen is made of 32 pixel wide columns, each one shows the left half of some tiles and the right half of others
	const int nColumn = (int)std::floor((vScreenPos.x - vOrigin.x) / 32.0);
	const int nColumnX = vScreenPos.x - vOrigin.x - nColumn * 32;
	const double fT = (nColumnX + 0.5) / 32; //0-1 from the left to the right side of the column

	//go through the tiles of the column from the front to the back, the first hit is the visible one
	for (int nDepth = m_vSize.x + m_vSize.y; nDepth >= -(m_vSize.x + m_vSize.y); --nDepth)
	{
		const bool bLeftHalf = (nDepth - nColumn) % 2 == 0;
		const int nDiff = bLeftHalf ? nColumn : nColumn - 1;
		const int a = (nDepth + nDiff) / 2;
		const int b = (nDepth - nDiff) / 2;

		const IntVec vTile = ViewToTile(a, b);
		if (!IsOnMap(vTile)) continue;

		const STileData& Data = m_aTiles[vTile.y * m_vSize.x + vTile.x];
		const int* aHeights = Data.m_aHeights;
		const int nTileY = vOrigin.y + nDepth * 16;

		//screen y of the corners
		const int nBackY = nTileY - aHeights[nBack] * 16;
		const int nRightY = nTileY + 16 - aHeights[nRight] * 16;
		const int nFrontY = nTileY + 32 - aHeights[nFront] * 16;
		const int nLeftY = nTileY + 16 - aHeights[nLeft] * 16;

		//y of the line between two corners in this pixel column
		auto Line = [fT](int nFromY, int nToY) { return nFromY + (nToY - nFromY) * fT; };

		const double fTop = bLeftHalf ? Line(nLeftY, nBackY) : Line(nBackY, nRightY);
		const double fBottom = bLeftHalf ? Line(nLeftY, nFrontY) : Line(nFrontY, nRightY);

		STerrainHit Hit;
		Hit.m_vTile = vTile;

		//the water is over the ground of its tile
		const int nWaterShape = bWater ? GetWaterShape(Data) : Water_Dry;
		if (nWaterShape != Water_Dry)
		{
			const int nMiddleY = nTileY + 16 - Data.m_nWaterHeight * 16;
			const double fWaterTop = bLeftHalf ? Line(nMiddleY, nMiddleY - 16) : Line(nMiddleY - 16, nMiddleY);
			const double fWaterBottom = bLeftHalf ? Line(nMiddleY, nMiddleY + 16) : Line(nMiddleY + 16, nMiddleY);
			const bool bWetHalf = nWaterShape == Water_Full
				|| (nWaterShape == nBack && vScreenPos.y < nMiddleY)
				|| (nWaterShape == nFront && vScreenPos.y >= nMiddleY)
				|| (nWaterShape == nLeft && bLeftHalf)
				|| (nWaterShape == nRight && !bLeftHalf);
			if (bWetHalf && vScreenPos.y >= std::floor(fWaterTop) && vScreenPos.y < std::floor(fWaterBottom))
			{
				return Hit;
			}
		}

		//the ground, the edges are rounded like in the tile masks
		if (vScreenPos.y >= std::floor(fTop) && vScreenPos.y < std::floor(fBottom))
		{
			//0 in the middle of the tile, 1 at the left and right corners
			const double fSide = bLeftHalf ? 1 - fT : fT;

			//where the line between the left and right corners is in this pixel column
			double fMiddle = (fTop + fBottom) / 2;
			if (nLeftY == nRightY && (aHeights[nBack] != aHeights[nFront] || aHeights[nLeft] <= aHeights[nBack]))
			{
				fMiddle = nLeftY; //the tile is folded along that line
			}

			//depth inside the tile: 0 at the back corner, 1 on the middle line, 2 at the front corner
			const double fY = vScreenPos.y + 0.5;
			double fDepth;
			if (fY < fMiddle)
				fDepth = 1 - (1 - fSide) * (fMiddle - fY) / (fMiddle - fTop);
			else if (fBottom > fMiddle)
				fDepth = 1 + (1 - fSide) * (fY - fMiddle) / (fBottom - fMiddle);
			else
				fDepth = 1;

			if (fDepth < 1 - fSide)
				Hit.m_nCorner = nBack;
			else if (fDepth > 1 + fSide)
				Hit.m_nCorner = nFront;
			else
				Hit.m_nCorner = bLeftHalf ? nLeft : nRight;

			Hit.m_bMiddle = fSide + std::abs(fDepth - 1) < 0.5;

			//edge i starts at corner i: back right, front right, front left, back left
			if (fDepth < 1)
				Hit.m_nEdge = bLeftHalf ? nLeft : nBack;
			else
				Hit.m_nEdge = bLeftHalf ? nFront : nRight;
			return Hit;
		}

		//the cliff below it, down to the edge of the neighbour in front (the outside of the map is at height 0)
		const IntVec vNeighbour = bLeftHalf ? ViewToTile(a, b + 1) : ViewToTile(a + 1, b);
		int nNeighbourLeft = 0, nNeighbourRight = 0;
		if (IsOnMap(vNeighbour))
		{
			const int* aNeighbourHeights = m_aTiles[vNeighbour.y * m_vSize.x + vNeighbour.x].m_aHeights;
			nNeighbourLeft = aNeighbourHeights[bLeftHalf ? nBack : nLeft];
			nNeighbourRight = aNeighbourHeights[bLeftHalf ? nRight : nBack];
		}
		const double fCliffBottom = bLeftHalf
			? Line(nTileY + 16 - nNeighbourLeft * 16, nTileY + 32 - nNeighbourRight * 16)
			: Line(nTileY + 32 - nNeighbourLeft * 16, nTileY + 16 - nNeighbourRight * 16);

		if (vScreenPos.y >= std::floor(fBottom) && vScreenPos.y < std::floor(fCliffBottom))
		{
			if (bLeftHalf)
				Hit.m_nCorner = fT < 0.5 ? nLeft : nFront;
			else
				Hit.m_nCorner = fT < 0.5 ? nFront : nRight;
			Hit.m_nEdge = bLeftHalf ? nFront : nRight;
			return Hit;
		}
	}

	return STerrainHit();
}

void CTiledMap::UpdateTerrainSprites(IntRect vArea)
{
	for (int y = 0; y < vArea.GetSize().y; ++y)
	{
		for (int x = 0; x < vArea.GetSize().x; ++x)
		{
			IntVec vPos = vArea.GetUpperLeft();
			vPos.x += x;
			vPos.y += y;
			if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) continue;
			UpdateTerrainSprites(vPos);
		}
	}
}

int CTiledMap::GetGroundSortHeight(const STileData& Data) const
{
	return *std::min_element(Data.m_aHeights, Data.m_aHeights + 4) * 16;
}

SSpriteData CTiledMap::GetGroundSprite(const CTileAsset& Asset, const STileData& Data) const
{
	unsigned char flags = 0x00000000;
	unsigned char nLow = 0, nHigh = 0;
	//0-3 bit: is lower, 4-7 bit is higher
	for (int i = 0; i < 4; ++i)
	{
		if (Data.m_aHeights[i] > Data.m_nHeigth)
		{
			flags |= (char)1 << (7 - (i + 4)); 
			nHigh++;
		}
		else if (Data.m_aHeights[i] < Data.m_nHeigth)
		{
			flags |= (char)1 << (7 - i);
			nLow++;
		}
	}

	const CTileAsset::SpriteList* pSprites = nullptr;
	int nRot = 0;
	
	switch (flags)
	{
	case 0b00000000: pSprites = &Asset.GetFlat(); nRot = 0; break;
	case 0b00001000: pSprites = &Asset.GetOneUp(); nRot = 0; break;
	case 0b00000100: pSprites = &Asset.GetOneUp(); nRot = 1; break;
	case 0b00000010: pSprites = &Asset.GetOneUp(); nRot = 2; break;
	case 0b00000001: pSprites = &Asset.GetOneUp(); nRot = 3; break;
	case 0b00001100: pSprites = &Asset.GetSlope(); nRot = 0; break;
	case 0b00000110: pSprites = &Asset.GetSlope(); nRot = 1; break;
	case 0b00000011: pSprites = &Asset.GetSlope(); nRot = 2; break;
	case 0b00001001: pSprites = &Asset.GetSlope(); nRot = 3; break;
	case 0b00001010: pSprites = &Asset.GetValley(); nRot = 0; break;
	case 0b00000101: pSprites = &Asset.GetValley(); nRot = 1; break;
	case 0b10000000: pSprites = &Asset.GetOneDown(); nRot = 0; break;
	case 0b01000000: pSprites = &Asset.GetOneDown(); nRot = 1; break;
	case 0b00100000: pSprites = &Asset.GetOneDown(); nRot = 2; break;
	case 0b00010000: pSprites = &Asset.GetOneDown(); nRot = 3; break;
	case 0b10000010: pSprites = &Asset.GetOneUpOneDown(); nRot = 0; break;
	case 0b01000001: pSprites = &Asset.GetOneUpOneDown(); nRot = 1; break;
	case 0b00101000: pSprites = &Asset.GetOneUpOneDown(); nRot = 2; break;
	case 0b00010100: pSprites = &Asset.GetOneUpOneDown(); nRot = 3; break;
	}

	const int nHeight = Data.m_nHeigth * 16 + 16;
	SSpriteData Sprite = pSprites ? SSpriteData(*pSprites, nHeight, nRot) : SSpriteData(CTileAsset::SpriteList(), nHeight);
	Sprite.m_nSortHeight = GetGroundSortHeight(Data);
	return Sprite;
}

CTiledMap::SEdgeView CTiledMap::GetEdgeView(const STileData& Data, int nEdge, int nRotation) const
{
	SEdgeView View;
	View.m_nSide = (nEdge + nRotation) % 4;

	//the corners go clockwise, so the first end is on the left on the back edges, and on the right on the front ones
	const int nDiff = Data.m_aHeights[nEdge] - Data.m_aHeights[(nEdge + 1) % 4];
	const bool bBack = View.m_nSide == 0 || View.m_nSide == 3;
	View.m_nSlope = nDiff == 0 ? 0 : (nDiff > 0) == bBack ? 1 : -1;
	return View;
}

int CTiledMap::GetWaterShape(const STileData& Data) const
{
	const int* aHeights = Data.m_aHeights;

	//The shore is always on the edges or on the fold of the tile, so both halves are completely wet or dry.
	//Same folding as in GetTerrainHit: the two halves are at corners 0 and 2, or at 1 and 3
	const bool bFold13 = aHeights[1] == aHeights[3] && (aHeights[0] != aHeights[2] || aHeights[1] <= aHeights[0]);
	const int nFirst = bFold13 ? 0 : 1;
	const int nSecond = nFirst + 2;

	//a half is wet if any of its corners is below the water
	auto IsWet = [&](int nCorner)
	{
		return aHeights[nCorner] < Data.m_nWaterHeight
			|| aHeights[(nCorner + 1) % 4] < Data.m_nWaterHeight
			|| aHeights[(nCorner + 3) % 4] < Data.m_nWaterHeight;
	};
	const bool bFirst = IsWet(nFirst);
	const bool bSecond = IsWet(nSecond);
	if (bFirst && bSecond) return Water_Full;
	return bFirst ? nFirst : bSecond ? nSecond : Water_Dry;
}

bool CTiledMap::IsInWater(const SPlacedObject& Object, const STileData& Data) const
{
	return GetWaterShape(Data) == Water_Full || Object.m_nHeight < Data.m_nWaterHeight * 16;
}

bool CTiledMap::IsAnythingInWater(IntVec vPos, const STileData& Data) const
{
	if (GetWaterShape(Data) == Water_Dry) return false;

	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	auto IsBelow = [&](const auto& Thing) { return Thing.m_nHeight < Data.m_nWaterHeight; }; //their heights are levels
	return std::any_of(m_aObjects[nIndex].begin(), m_aObjects[nIndex].end(), [&](const SPlacedObject& Object) { return IsInWater(Object, Data); })
		|| std::any_of(m_aEdges[nIndex].begin(), m_aEdges[nIndex].end(), IsBelow)
		|| std::any_of(m_aRoads[nIndex].begin(), m_aRoads[nIndex].end(), IsBelow)
		|| std::any_of(m_aPoolTiles[nIndex].begin(), m_aPoolTiles[nIndex].end(), IsBelow);
}

bool CTiledMap::MoveWater(IntVec vPos, int nDirection)
{
	const STileData& Start = GetTileData(vPos);
	const bool bStartWet = GetWaterShape(Start) != Water_Dry;
	if (!bStartWet && nDirection < 0) return false;

	const int nOldLevel = bStartWet ? Start.m_nWaterHeight : 0;
	const int nNewLevel = bStartWet ? nOldLevel + nDirection : *std::min_element(Start.m_aHeights, Start.m_aHeights + 4) + 1;
	const int nFillLevel = (std::max)(nOldLevel, nNewLevel); //going down, the water is collected at its old level

	//flood fill from the start, first only collecting the tiles
	std::vector<bool> aVisited(m_aTiles.size(), false);
	std::vector<IntVec> aFound = { vPos };
	aVisited[vPos.y * m_vSize.x + vPos.x] = true;

	for (size_t n = 0; n < aFound.size(); ++n)
	{
		const IntVec vTile = aFound[n];
		const STileData& Data = GetTileData(vTile);

		for (int i = 0; i < 4; ++i)
		{
			static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //same sides as the cliffs
			const IntVec vNeighbour = { vTile.x + s_aDirections[i].x, vTile.y + s_aDirections[i].y };
			if (vNeighbour.x < 0 || vNeighbour.x >= m_vSize.x || vNeighbour.y < 0 || vNeighbour.y >= m_vSize.y) continue;
			const int nIndex = vNeighbour.y * m_vSize.x + vNeighbour.x;
			if (aVisited[nIndex]) continue;

			const STileData& Neighbour = m_aTiles[nIndex];
			//the water gets through if the edge is below it on both tiles
			const bool bOpen = (std::min)(Data.m_aHeights[i], Data.m_aHeights[(i + 1) % 4]) < nFillLevel
				&& (std::min)(Neighbour.m_aHeights[(i + 3) % 4], Neighbour.m_aHeights[(i + 2) % 4]) < nFillLevel;

			//up: everything but a higher water, down: only the same water
			const bool bSameWater = nDirection > 0
				? Neighbour.m_nWaterHeight <= nFillLevel
				: Neighbour.m_nWaterHeight == nOldLevel;
			if (bOpen && bSameWater)
			{
				aVisited[nIndex] = true;
				aFound.push_back(vNeighbour);
			}
		}
	}

	if (nDirection > 0)
	{
		for (const IntVec& vTile : aFound)
		{
			STileData NewData = GetTileData(vTile);
			NewData.m_nWaterHeight = nNewLevel;
			if (IsAnythingInWater(vTile, NewData)) return false;
		}
	}

	for (const IntVec& vTile : aFound)
	{
		STileData& Data = GetTileData(vTile);
		Data.m_nWaterHeight = nNewLevel;
		if (nDirection < 0 && GetWaterShape(Data) == Water_Dry)
		{
			Data.m_nWaterHeight = 0;
		}
		UpdateWaterSprites(vTile);
	}
	return true;
}

void CTiledMap::UpdateWaterSprites(IntVec vPos)
{
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "water");

	const STileData& Data = GetTileData(vPos);
	const int nShape = GetWaterShape(Data);
	if (nShape == Water_Dry) return;

	auto MakeSprite = [](const std::string& sTexture)
	{
		std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(CTexture::GetTexture(sTexture));
		pSprite->SetSize({ 64,64 });
		return pSprite;
	};

	SSpriteData Sprite;
	Sprite.m_sData = "water";
	Sprite.m_nHeight = Data.m_nWaterHeight * 16 + 16;
	Sprite.m_nSortHeight = Data.m_nWaterHeight * 16;
	Sprite.m_nRotation = 0;
	Sprite.m_Color = { 70,140,210,160 }; //the images are white
	if (nShape == Water_Full)
	{
		Sprite.m_aSprites.push_back(MakeSprite("water_full"));
	}
	else
	{
		//the halves are the back, right, front and left one on the screen, so the corner is simply their rotation
		for (int i = 0; i < 4; ++i)
		{
			Sprite.m_aSprites.push_back(MakeSprite("water_half" + std::to_string(i)));
		}
		Sprite.m_nRotation = nShape;
	}
	m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
}

void CTiledMap::UpdateTerrainSprites(IntVec vPos)
{
	STileData& Data = GetTileData(vPos);
	STileSpriteData& SpriteData = m_Renderer.GetTileData(vPos);

	//maga a terep

	assert(Data.m_nTileType < m_aTileTypes.size() && "UpdateTerrainSprites: tile type is not in the map's list");
	if (Data.m_nTileType >= m_aTileTypes.size()) return;
	const CTileAsset* pTile = m_aTileTypes[Data.m_nTileType].Get();
	if (!pTile) return;

	SpriteData.m_aSprites[STileSpriteData::Ground].clear();
	SpriteData.m_aSprites[STileSpriteData::Grid].clear();
	SSpriteData Ground = GetGroundSprite(*pTile, Data);
	//a pool in the ground is deeper than the ground, so that has to be hidden
	const bool bFlat = std::count(Data.m_aHeights, Data.m_aHeights + 4, Data.m_aHeights[0]) == 4;
	const bool bPool = bFlat && FindPoolTile(vPos, Data.m_aHeights[0]);
	if (!Ground.m_aSprites.empty() && !bPool)
	{
		m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Ground);

		//the outline of the tile for the underground view
		if (const CTileAsset* pSelector = m_SelectorType.Get())
		{
			SSpriteData Grid = GetGroundSprite(*pSelector, Data);
			Grid.m_Color = { 150,130,100,36 };
			if (!Grid.m_aSprites.empty()) m_Renderer.AddSprite(vPos, STileSpriteData::Grid, Grid);
		}
	}

	UpdateWaterSprites(vPos);
	UpdateRoadSprites(vPos); //they are in the Ground slot too
	UpdatePoolSprites(vPos);
	UpdateFence(vPos);
	UpdatePipeSprites(vPos); //their color depends on the ground

	//a cliff

	const CCliffAsset* pCliff = m_CliffType.Get();
	const SCliffSide* pLeft = pCliff ? &pCliff->GetLeft() : nullptr;
	const SCliffSide* pRight = pCliff ? &pCliff->GetRight() : nullptr;

	IntVec vNeighbour;
	std::array<const SCliffSide*, 4> aSides; //which side is seen in each rotation, nullptr: facing away
	for (int i = 0; i < 4; ++i)
	{
		SpriteData.m_aSprites[STileSpriteData::Cliff0 + i].clear();
		vNeighbour = vPos;
		switch (i)
		{
		case 0: 
			vNeighbour.y--;
			aSides = { nullptr, pRight, pLeft, nullptr };
			break;
		case 1:
			vNeighbour.x++;
			aSides = { pRight, pLeft, nullptr, nullptr };
			break;
		case 2:
			vNeighbour.y++;
			aSides = { pLeft, nullptr, nullptr, pRight };
			break;
		case 3:
			vNeighbour.x--;
			aSides = { nullptr, nullptr, pRight, pLeft };
			break;
		}

		//the corners at the two ends of this edge: ours are i and i+1, the neighbour's at the same places are i+3 and i+2
		int nNeighbourA = 0, nNeighbourB = 0;
		if (vNeighbour.x >= 0 && vNeighbour.x < m_vSize.x && vNeighbour.y >= 0 && vNeighbour.y < m_vSize.y)
		{
			const STileData& Neighbour = GetTileData(vNeighbour);
			nNeighbourA = Neighbour.m_aHeights[(i + 3) % 4];
			nNeighbourB = Neighbour.m_aHeights[(i + 2) % 4];
		}
		const int nOwnA = Data.m_aHeights[i];
		const int nOwnB = Data.m_aHeights[(i + 1) % 4];

		//the trim of the back edges. Seen from behind, end A is on the left, end B on the right.
		if (pCliff && (nOwnA > nNeighbourA || nOwnB > nNeighbourB))
		{
			std::vector<std::shared_ptr<CImageSprite>> aTrims;
			for (int k = 0; k < 4; ++k)
			{
				const int nScreenSide = (i + k) % 4; //0: back right, 1: front right, 2: front left, 3: back left
				const SCliffTrim* pTrim = nScreenSide == 0 ? &pCliff->GetTrimRight() : nScreenSide == 3 ? &pCliff->GetTrimLeft() : nullptr;
				std::shared_ptr<CImageSprite> pSprite;
				if (pTrim)
				{
					pSprite = nOwnA > nOwnB ? pTrim->m_pLeftUp : nOwnA < nOwnB ? pTrim->m_pRightUp : pTrim->m_pLevel;
				}
				aTrims.push_back(pSprite ? pSprite : std::make_shared<CImageSprite>()); //an empty one draws nothing
			}
			SpriteData.m_aSprites[STileSpriteData::Cliff0 + i].push_back({
				aTrims, (std::min)(nOwnA, nOwnB) * 16 + 17, 0
			});
		}

		//(the parentheses keep windows.h's min and max macros out)
		for (int j = (std::min)(nNeighbourA, nNeighbourB); j < (std::max)(nOwnA, nOwnB); ++j)
		{
			//no wall where the slopes meet: at least one end has to be open at this level
			const bool bOpenA = nOwnA > j && nNeighbourA <= j;
			const bool bOpenB = nOwnB > j && nNeighbourB <= j;
			if (!bOpenA && !bOpenB) continue;

			//open at one end only: a triangle. Seen from the front, end A is always on the right, end B on the left.
			//lower: our edge slopes down to the closed end, upper: the neighbour's edge slopes up to it
			SCliffSide::Sprite SCliffSide::* pPiece = &SCliffSide::m_pFull;
			if (!bOpenB)
				pPiece = nOwnB <= j ? &SCliffSide::m_pLowerRight : &SCliffSide::m_pUpperRight;
			else if (!bOpenA)
				pPiece = nOwnA <= j ? &SCliffSide::m_pLowerLeft : &SCliffSide::m_pUpperLeft;

			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (int k = 0; k < 4; ++k)
			{
				std::shared_ptr<CImageSprite> pSprite = aSides[k] ? aSides[k]->*pPiece : nullptr;
				if (!pSprite)
				{
					pSprite = std::make_shared<CImageSprite>(); //draws nothing
				}
				aSprites.push_back(pSprite);
			}
			SpriteData.m_aSprites[STileSpriteData::Cliff0 + i].push_back({
				aSprites, j * 16, 0
			});
		}
	}
}

void CTiledMap::UpdateTileHeight(STileData& Data) const
{
	//this is what GetGroundSprite compares the corners to
	const int* aHeights = Data.m_aHeights;
	const int nMin = *std::min_element(aHeights, aHeights + 4);
	const int nMax = *std::max_element(aHeights, aHeights + 4);
	if (nMax - nMin == 2)
		Data.m_nHeigth = nMin + 1; //one up, the opposite one down
	else if (std::count(aHeights, aHeights + 4, nMin) == 1)
		Data.m_nHeigth = nMax; //one down
	else
		Data.m_nHeigth = nMin; //flat, one up, slope or valley
}

bool CTiledMap::MoveLand(const std::vector<IntVec>& aTiles, int nCorner, int nDirection, bool bSmooth)
{
	if (aTiles.empty()) return false;

	struct SCorner
	{
		IntVec m_vTile;
		int m_nCorner;
	};
	std::vector<SCorner> aMoved;
	std::vector<uint8_t> aMovedCorners(m_aTiles.size(), 0); //bit i: corner i of the tile moves
	auto Move = [&](IntVec vTile, int nMoved)
	{
		uint8_t& nBits = aMovedCorners[vTile.y * m_vSize.x + vTile.x];
		if (nBits & (1 << nMoved)) return;
		nBits |= 1 << nMoved;
		aMoved.push_back({ vTile, nMoved });
	};

	//the lowest or highest corners
	int nStart = nDirection > 0 ? INT_MAX : INT_MIN;
	for (const IntVec& vTile : aTiles)
	{
		for (int i = 0; i < 4; ++i)
		{
			if (nCorner != -1 && i != nCorner) continue;
			const int nHeight = GetTileData(vTile).m_aHeights[i];
			nStart = nDirection > 0 ? (std::min)(nStart, nHeight) : (std::max)(nStart, nHeight);
		}
	}
	if (nStart + nDirection < 0) return false;
	for (const IntVec& vTile : aTiles)
	{
		for (int i = 0; i < 4; ++i)
		{
			if ((nCorner == -1 || i == nCorner) && GetTileData(vTile).m_aHeights[i] == nStart) Move(vTile, i);
		}
	}

	//and everything that has to come with them. Every corner moves only one level
	static const IntVec s_aCorners[4] = { { 0,0 },{ 1,0 },{ 1,1 },{ 0,1 } };
	for (size_t n = 0; n < aMoved.size(); ++n)
	{
		const SCorner Corner = aMoved[n];
		const int* aHeights = GetTileData(Corner.m_vTile).m_aHeights;
		const int nHeight = aHeights[Corner.m_nCorner];

		//the corners next to it on the same tile
		for (int nOther : { (Corner.m_nCorner + 1) % 4, (Corner.m_nCorner + 3) % 4 })
		{
			if ((nHeight + nDirection - aHeights[nOther]) * nDirection > 1) Move(Corner.m_vTile, nOther);
		}

		//the corners of the other tiles at the same place
		for (int i = 0; bSmooth && i < 4; ++i)
		{
			const IntVec vTile = Corner.m_vTile + s_aCorners[Corner.m_nCorner] - s_aCorners[i];
			if (vTile.x < 0 || vTile.x >= m_vSize.x || vTile.y < 0 || vTile.y >= m_vSize.y) continue;
			if (!CanBuildAt(vTile)) continue; //the land outside of the park stays, there will be a cliff
			if (GetTileData(vTile).m_aHeights[i] == nHeight) Move(vTile, i);
		}
	}

	//all of it, or nothing
	std::vector<IntVec> aChanged;
	for (const SCorner& Corner : aMoved)
	{
		if (std::find(aChanged.begin(), aChanged.end(), Corner.m_vTile) == aChanged.end()) aChanged.push_back(Corner.m_vTile);
	}
	for (const IntVec& vTile : aChanged)
	{
		int aNewHeights[4];
		for (int i = 0; i < 4; ++i)
		{
			const bool bMoved = (aMovedCorners[vTile.y * m_vSize.x + vTile.x] & (1 << i)) != 0;
			aNewHeights[i] = GetTileData(vTile).m_aHeights[i] + (bMoved ? nDirection : 0);
		}
		if (!CanChangeTerrain(vTile, aNewHeights)) return false;
	}
	for (const SCorner& Corner : aMoved)
	{
		GetTileData(Corner.m_vTile).m_aHeights[Corner.m_nCorner] += nDirection;
	}

	//the cliffs depend on the neighbours too
	IntVec vFrom = aChanged[0], vTo = aChanged[0];
	for (const IntVec& vTile : aChanged)
	{
		STileData& Data = GetTileData(vTile);
		UpdateTileHeight(Data);
		if (GetWaterShape(Data) == Water_Dry) Data.m_nWaterHeight = 0;
		vFrom = { (std::min)(vFrom.x, vTile.x), (std::min)(vFrom.y, vTile.y) };
		vTo = { (std::max)(vTo.x, vTile.x), (std::max)(vTo.y, vTile.y) };
	}
	UpdateTerrainSprites(IntRect(vFrom.x - 1, vFrom.y - 1, vTo.x - vFrom.x + 3, vTo.y - vFrom.y + 3));
	return true;
}

void CTiledMap::DragLand(const STerrainHit& Hit)
{
	if (m_eMode != EInteraction_LandMove || !Input::GetKey(MOUSE_LEFT).active)
	{
		m_bLandDragged = false;
		return;
	}

	const int nMouseY = Input::GetMousePos().y;
	if (Input::GetKey(MOUSE_LEFT).pressed && Hit.m_vTile != IntVec(-1, -1))
	{
		m_bLandDragged = true;
		m_LandDragHit = Hit;
		m_nLandDragY = nMouseY;
		m_fLandDrag = 0;
	}
	if (!m_bLandDragged) return;

	m_fLandDrag += (m_nLandDragY - nMouseY) * std::pow(2.0, -m_Renderer.GetZoom());
	m_nLandDragY = nMouseY;

	//one level is 16 pixels, so the land stays at the mouse
	while (std::abs(m_fLandDrag) >= 16)
	{
		const int nDirection = m_fLandDrag > 0 ? 1 : -1;
		const int nCorner = IsLandCorner(m_LandDragHit) ? m_LandDragHit.m_nCorner : -1;
		if (!MoveLand(GetBrushTiles(m_LandDragHit.m_vTile), nCorner, nDirection, m_bLandSmooth))
		{
			m_fLandDrag = 0; //it can be dragged back at once
			break;
		}
		m_fLandDrag -= nDirection * 16;
	}
}

void CTiledMap::PaintGround(const std::vector<IntVec>& aTiles, uint8_t nTileType)
{
	for (const IntVec& vTile : aTiles)
	{
		STileData& Data = GetTileData(vTile);
		if (Data.m_nTileType == nTileType) continue;
		Data.m_nTileType = nTileType;
		UpdateTerrainSprites(vTile);
	}
}

void CTiledMap::SetBrushSize(int nSize)
{
	m_nBrushSize = (std::max)(1, (std::min)(nSize, s_nMaxBrushSize));
}

std::vector<IntVec> CTiledMap::GetBrushTiles(IntVec vMiddle) const
{
	std::vector<IntVec> aTiles;
	const IntVec vFrom = vMiddle - IntVec(1, 1) * ((m_nBrushSize - 1) / 2);
	for (int y = (std::max)(0, vFrom.y); y < (std::min)(m_vSize.y, vFrom.y + m_nBrushSize); ++y)
	{
		for (int x = (std::max)(0, vFrom.x); x < (std::min)(m_vSize.x, vFrom.x + m_nBrushSize); ++x)
		{
			if (CanBuildAt({ x,y })) aTiles.push_back({ x,y });
		}
	}
	return aTiles;
}

bool CTiledMap::CanChangeTerrain(IntVec vPos, const int* aNewHeights) const
{
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const int* aOldHeights = m_aTiles[nIndex].m_aHeights;

	if (!CanBuildAt(vPos) || !m_aPoolTiles[nIndex].empty() || !CanPipesStay(vPos, aNewHeights)) return false;

	for (const SPlacedObject& Object : m_aObjects[nIndex])
	{
		const bool bSmallObject = Object.m_pAsset->GetSpriteSlot() == STileSpriteData::SmallObject0;
		const int nNewHeight = bSmallObject ? GetQuarterHeightOf(aNewHeights, Object.m_nCorner) : GetMiddleHeightOf(aNewHeights);
		if (nNewHeight != Object.m_nHeight) return false;
	}

	for (const SPlacedEdge& Edge : m_aEdges[nIndex])
	{
		if (IsOnRoad(Edge, vPos)) continue;
		const int nOther = (Edge.m_nEdge + 1) % 4;
		if (aNewHeights[Edge.m_nEdge] != aOldHeights[Edge.m_nEdge] || aNewHeights[nOther] != aOldHeights[nOther]) return false;
	}

	//a road can be above the ground, but not below it
	for (const SRoad& Road : m_aRoads[nIndex])
	{
		for (int i = 0; i < 4; ++i)
		{
			if (aNewHeights[i] > Road.GetCornerHeight(i)) return false;
		}
	}

	STileData NewData = m_aTiles[nIndex];
	std::copy(aNewHeights, aNewHeights + 4, NewData.m_aHeights);
	if (IsAnythingInWater(vPos, NewData)) return false;

	SBox Ground; //everything up to its highest corner
	Ground.m_vPos = vPos * 16;
	Ground.m_vSize = { 16,16 };
	Ground.m_nHeight = *std::max_element(aNewHeights, aNewHeights + 4) * 16;
	const int nLowest = *std::min_element(aNewHeights, aNewHeights + 4);

	for (int y = (std::max)(0, vPos.y - 1); y <= (std::min)(m_vSize.y - 1, vPos.y + 1); ++y)
	{
		for (int x = (std::max)(0, vPos.x - 1); x <= (std::min)(m_vSize.x - 1, vPos.x + 1); ++x)
		{
			if (IntVec(x, y) == vPos) continue;
			const int nNeighbour = y * m_vSize.x + x;

			//the floor of a pool would hang over the edge
			for (const SPoolTile& Tile : m_aPoolTiles[nNeighbour])
			{
				if (nLowest < Tile.m_nHeight) return false;
			}

			//things that reach over to this tile
			for (const SPlacedObject& Object : m_aObjects[nNeighbour])
			{
				for (const SBox& Box : GetObjectBoxes(Object, { x,y }))
				{
					if (Ground.Overlaps(Box)) return false;
				}
			}
		}
	}
	return true;
}
