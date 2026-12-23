#include "TiledMap.h"
#include "Handy2D.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <queue>
#include "SplashGame.h"
#include "Assets/Asset.h"
#include "Assets/PipeAsset.h"
#include "Assets/PoolAsset.h"
#include "Assets/TileAsset.h"

//The pipes: their pieces and sprites, the way they find between two places, and the tool that builds them

namespace
{
	const int g_nMaxPipeLevel = 31;
	const int g_nMaxAbove = 6; //how high the tool can go above the ground
	const int g_nMaxOver = 6; //how much higher it can go by itself, over the things on the ground
	const double g_fPickDistance = 8; //pixels between the mouse and the middle of a pipe
	const int g_nUp = 4, g_nDown = 5; //the directions after the four edges

	//the costs of the way, a piece straight on is 10
	const int g_nStepCost = 10;
	const int g_nOldPipeCost = 9; //where a pipe is already there
	const int g_nBendCost = 4;
	const int g_nDepthCost = 3; //for every level away from the chosen depth
	const int g_nSurfaceCost = 30; //above the ground when the pipe should be below it

	int GetOpposite(int nDirection) { return nDirection == g_nUp ? g_nDown : nDirection == g_nDown ? g_nUp : (nDirection + 2) % 4; }

	SPipeCell GetNext(const SPipeCell& Cell, int nDirection)
	{
		if (nDirection == g_nUp) return { Cell.m_vTile, Cell.m_nLevel + 1 };
		if (nDirection == g_nDown) return { Cell.m_vTile, Cell.m_nLevel - 1 };
		return { Cell.m_vTile + g_aWalkDirections[nDirection], Cell.m_nLevel };
	}

	//Close to the surface it is light blue, deeper it gets darker and purple. Above the ground it is like metal
	Color GetPipeColor(int nDepth)
	{
		static const Color s_aColors[] = { { 175,200,210,255 },{ 130,240,250,255 },{ 85,195,255,255 },{ 75,140,255,255 },{ 100,95,250,255 },{ 145,75,230,255 },{ 175,60,190,255 } };
		return s_aColors[(std::max)(0, (std::min)(nDepth, (int)(sizeof(s_aColors) / sizeof(s_aColors[0])) - 1))];
	}
}

int CTiledMap::GetPipeDepthOf(const SPipeCell& Cell) const
{
	const int* aHeights = m_aTiles[Cell.m_vTile.y * m_vSize.x + Cell.m_vTile.x].m_aHeights;
	const int nLowest = *std::min_element(aHeights, aHeights + 4);
	if (Cell.m_nLevel < nLowest) return nLowest - Cell.m_nLevel;
	return *std::max_element(aHeights, aHeights + 4) - Cell.m_nLevel;
}

int CTiledMap::GetPipeLevelAt(IntVec vTile, int nDepth) const
{
	const int nIndex = vTile.y * m_vSize.x + vTile.x;
	const int* aHeights = m_aTiles[nIndex].m_aHeights;
	if (nDepth <= 0)
	{
		//over the paths, plants and buildings
		const int nWanted = *std::max_element(aHeights, aHeights + 4) - nDepth;
		for (int nLevel = nWanted; nLevel < nWanted + g_nMaxOver; ++nLevel)
		{
			if (FindPipe({ vTile, nLevel }) || CanPlacePipe({ vTile, nLevel })) return nLevel;
		}
		return nWanted;
	}

	int nLevel = *std::min_element(aHeights, aHeights + 4) - nDepth;
	for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
	{
		//right below the floor of the pool, if it would be in it
		const CPool* pPool = GetPool(Tile.m_nPoolID);
		if (pPool) nLevel = (std::min)(nLevel, (GetPoolBox(Tile, pPool->GetPoolType(), vTile).m_nBottom >> 4) - 1);
	}
	return (std::max)(0, nLevel);
}

void CTiledMap::SetPipeDepth(int nDepth)
{
	int nHighest = 1;
	for (const STileData& Tile : m_aTiles) nHighest = (std::max)(nHighest, *std::min_element(Tile.m_aHeights, Tile.m_aHeights + 4));
	m_nPipeDepth = (std::max)(-g_nMaxAbove, (std::min)(nDepth, nHighest));
}

const SPipe* CTiledMap::FindPipe(const SPipeCell& Cell) const
{
	if (Cell.m_vTile.x < 0 || Cell.m_vTile.x >= m_vSize.x || Cell.m_vTile.y < 0 || Cell.m_vTile.y >= m_vSize.y) return nullptr;
	for (const SPipe& Pipe : m_aPipes[Cell.m_vTile.y * m_vSize.x + Cell.m_vTile.x])
	{
		if (Pipe.m_nLevel == Cell.m_nLevel) return &Pipe;
	}
	return nullptr;
}

SBox CTiledMap::GetPipeBox(const SPipeCell& Cell) const
{
	SBox Box;
	Box.m_vPos = Cell.m_vTile * 16;
	Box.m_vSize = { 16,16 };
	Box.m_nBottom = Cell.m_nLevel * 16;
	Box.m_nHeight = 16;
	return Box;
}

bool CTiledMap::CanPlacePipe(const SPipeCell& Cell) const
{
	if (Cell.m_vTile.x < 0 || Cell.m_vTile.x >= m_vSize.x || Cell.m_vTile.y < 0 || Cell.m_vTile.y >= m_vSize.y) return false;
	if (Cell.m_nLevel < 0 || Cell.m_nLevel > g_nMaxPipeLevel || !CanBuildAt(Cell.m_vTile)) return false;

	//completely below the ground, or above it and the water
	const STileData& Data = m_aTiles[Cell.m_vTile.y * m_vSize.x + Cell.m_vTile.x];
	if (Cell.m_nLevel >= *std::min_element(Data.m_aHeights, Data.m_aHeights + 4))
	{
		if (Cell.m_nLevel < *std::max_element(Data.m_aHeights, Data.m_aHeights + 4)) return false;
		if (GetWaterShape(Data) != Water_Dry && Cell.m_nLevel < Data.m_nWaterHeight) return false;
	}
	return IsFree(GetPipeBox(Cell));
}

bool CTiledMap::CanPipesStay(IntVec vPos, const int* aNewHeights) const
{
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const int* aOldHeights = m_aTiles[nIndex].m_aHeights;
	const int nOldLowest = *std::min_element(aOldHeights, aOldHeights + 4);
	const int nLowest = *std::min_element(aNewHeights, aNewHeights + 4);
	const int nHighest = *std::max_element(aNewHeights, aNewHeights + 4);
	for (const SPipe& Pipe : m_aPipes[nIndex])
	{
		if (Pipe.m_nLevel < nOldLowest ? Pipe.m_nLevel >= nLowest : Pipe.m_nLevel < nHighest) return false;
	}
	return true;
}

std::vector<SPipeCell> CTiledMap::FindPipeRoute(const SPipeCell& From, const SPipeCell& To) const
{
	//Every cell is there once for each direction it can be reached from, because the bends have a cost too. 6: the start
	int nLevels = (std::max)(From.m_nLevel, To.m_nLevel);
	for (const STileData& Tile : m_aTiles) nLevels = (std::max)(nLevels, *std::max_element(Tile.m_aHeights, Tile.m_aHeights + 4));
	nLevels = (std::min)(nLevels + 3, g_nMaxPipeLevel) + 1;
	auto GetIndex = [&](const SPipeCell& Cell) { return (Cell.m_nLevel * m_vSize.y + Cell.m_vTile.y) * m_vSize.x + Cell.m_vTile.x; };
	auto GetCell = [&](int nIndex) { return SPipeCell{ { nIndex % m_vSize.x, nIndex / m_vSize.x % m_vSize.y }, nIndex / m_vSize.x / m_vSize.y }; };

	enum : uint8_t { Unknown, Blocked, Free, Pipe };
	std::vector<uint8_t> aCells(m_vSize.x * m_vSize.y * nLevels, Unknown);
	auto GetState = [&](const SPipeCell& Cell)
	{
		uint8_t& nState = aCells[GetIndex(Cell)];
		if (nState == Unknown) nState = FindPipe(Cell) ? Pipe : CanPlacePipe(Cell) ? Free : Blocked;
		return nState;
	};
	if (GetState(From) == Blocked || GetState(To) == Blocked) return {};

	struct SStep
	{
		int m_nTotal; //with what is left at least
		int m_nNode;
		bool operator<(const SStep& Other) const { return m_nTotal > Other.m_nTotal; } //the queue gives the largest one first
	};
	std::vector<int> aCosts(aCells.size() * 7, INT_MAX);
	std::vector<uint8_t> aLast(aCosts.size(), 6); //the direction the cell before was reached from
	std::priority_queue<SStep> Queue;
	auto GetLeft = [&](const SPipeCell& Cell)
	{
		return (std::abs(Cell.m_vTile.x - To.m_vTile.x) + std::abs(Cell.m_vTile.y - To.m_vTile.y) + std::abs(Cell.m_nLevel - To.m_nLevel)) * g_nOldPipeCost;
	};
	const int nStart = GetIndex(From) * 7 + 6;
	aCosts[nStart] = 0;
	Queue.push({ GetLeft(From), nStart });

	while (!Queue.empty())
	{
		const SStep Step = Queue.top();
		Queue.pop();
		const SPipeCell Cell = GetCell(Step.m_nNode / 7);
		const int nDirection = Step.m_nNode % 7;
		const int nCost = aCosts[Step.m_nNode];
		if (Step.m_nTotal > nCost + GetLeft(Cell)) continue; //a better way was found since then

		if (Cell == To)
		{
			std::vector<SPipeCell> aRoute = { Cell };
			for (int nNode = Step.m_nNode; nNode % 7 != 6;)
			{
				const SPipeCell Before = GetNext(aRoute.back(), GetOpposite(nNode % 7));
				nNode = GetIndex(Before) * 7 + aLast[nNode];
				aRoute.push_back(Before);
			}
			std::reverse(aRoute.begin(), aRoute.end());
			return aRoute;
		}

		for (int i = 0; i < 6; ++i)
		{
			const SPipeCell Next = GetNext(Cell, i);
			if (Next.m_vTile.x < 0 || Next.m_vTile.x >= m_vSize.x || Next.m_vTile.y < 0 || Next.m_vTile.y >= m_vSize.y || Next.m_nLevel < 0 || Next.m_nLevel >= nLevels) continue;
			if (nDirection != 6 && i == GetOpposite(nDirection)) continue;
			const uint8_t nState = GetState(Next);
			if (nState == Blocked) continue;

			int nNextCost = nCost + (nDirection != 6 && i != nDirection ? g_nBendCost : 0);
			if (nState == Pipe)
			{
				nNextCost += g_nOldPipeCost;
			}
			else
			{
				nNextCost += g_nStepCost + (std::min)(4, std::abs(Next.m_nLevel - GetPipeLevelAt(Next.m_vTile, m_nPipeDepth))) * g_nDepthCost;
				if (m_nPipeDepth > 0 && GetPipeDepthOf(Next) <= 0) nNextCost += g_nSurfaceCost;
			}
			const int nNode = GetIndex(Next) * 7 + i;
			if (nNextCost >= aCosts[nNode]) continue;
			aCosts[nNode] = nNextCost;
			aLast[nNode] = (uint8_t)nDirection;
			Queue.push({ nNextCost + GetLeft(Next), nNode });
		}
	}
	return {};
}

int CTiledMap::GetRoutePrice(const std::vector<SPipeCell>& aRoute, int& nNew) const
{
	const CPipeAsset* pAsset = m_PipeType.Get();
	nNew = (int)std::count_if(aRoute.begin(), aRoute.end(), [&](const SPipeCell& Cell) { return !FindPipe(Cell); });
	return pAsset ? nNew * pAsset->GetBuildPrice() : 0;
}

bool CTiledMap::BuildPipes(const SPipeCell& From, const SPipeCell& To)
{
	const std::vector<SPipeCell> aRoute = FindPipeRoute(From, To);
	int nNew = 0;
	const int nPrice = GetRoutePrice(aRoute, nNew);
	if (nNew == 0 || !CanPay(nPrice)) return false;
	PayForBuilding(nPrice);
	for (const SPipeCell& Cell : aRoute)
	{
		if (!FindPipe(Cell)) AddPipe(Cell);
	}
	for (const SPipeCell& Cell : aRoute) UpdatePipesAround(Cell.m_vTile);
	m_bPipeRouteChanged = true;
	return true;
}

void CTiledMap::AddPipe(const SPipeCell& Cell)
{
	//from the bottom up
	std::vector<SPipe>& aPipes = m_aPipes[Cell.m_vTile.y * m_vSize.x + Cell.m_vTile.x];
	auto itPos = std::find_if(aPipes.begin(), aPipes.end(), [&](const SPipe& Other) { return Other.m_nLevel > Cell.m_nLevel; });
	SPipe Pipe;
	Pipe.m_nLevel = Cell.m_nLevel;
	aPipes.insert(itPos, Pipe);
}

bool CTiledMap::IsUnderground() const
{
	const CAsset* pDevice = GetPoolDeviceToBuild();
	return m_bUnderground || m_eMode == EInteraction_PipeBuild || (pDevice && pDevice->GetWaterPart() != EWaterPart::None)
		|| (m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetWaterPart() != EWaterPart::None);
}

void CTiledMap::AddWaterPart(const SPlacedObject& Object, IntVec vPos)
{
	const SPipeCell Cell(vPos, Object.m_nHeight / 16 - 1);
	if (!FindPipe(Cell)) AddPipe(Cell);
	for (SPipe& Pipe : m_aPipes[vPos.y * m_vSize.x + vPos.x])
	{
		if (Pipe.m_nLevel == Cell.m_nLevel) Pipe.m_pPart = Object.m_pAsset;
	}
}

void CTiledMap::AddOutsidePipe(const SPipeCell& Intake)
{
	//the nearest edge of the map that isn't behind the park
	SPipeCell End;
	int nShortest = INT_MAX;
	for (int i = 0; i < 4; ++i)
	{
		IntVec vTile = Intake.m_vTile;
		int nLength = 0;
		for (;; ++nLength)
		{
			const IntVec vNext = vTile + g_aWalkDirections[i];
			if (vNext.x < 0 || vNext.x >= m_vSize.x || vNext.y < 0 || vNext.y >= m_vSize.y) break;
			vTile = vNext;
			if (IsOwned(vTile)) nLength = m_vSize.x + m_vSize.y;
		}
		if (nLength >= (std::min)(nShortest, m_vSize.x + m_vSize.y)) continue;
		nShortest = nLength;
		End = { vTile, GetPipeLevelAt(vTile, 1) };
	}
	if (End == SPipeCell()) return;

	const int nOldDepth = m_nPipeDepth;
	m_nPipeDepth = 1; //right below the ground
	BuildPipes(Intake, End);
	m_nPipeDepth = nOldDepth;
}

void CTiledMap::UpdatePipeWater()
{
	m_bPipesChanged = false;
	std::vector<SPipeCell> aReached; //goes on from the intakes, pipe by pipe
	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x)
		{
			for (SPipe& Pipe : m_aPipes[y * m_vSize.x + x])
			{
				Pipe.m_bWater = Pipe.m_pPart && Pipe.m_pPart->GetWaterPart() == EWaterPart::Intake;
				if (Pipe.m_bWater) aReached.push_back({ { x,y }, Pipe.m_nLevel });
			}
		}
	}
	while (!aReached.empty())
	{
		const SPipeCell Cell = aReached.back();
		aReached.pop_back();
		for (int i = 0; i < 6; ++i)
		{
			const SPipeCell Next = GetNext(Cell, i);
			const SPipe* pNext = FindPipe(Next);
			if (!pNext || pNext->m_bWater) continue;
			for (SPipe& Pipe : m_aPipes[Next.m_vTile.y * m_vSize.x + Next.m_vTile.x])
			{
				if (Pipe.m_nLevel == Next.m_nLevel) Pipe.m_bWater = true;
			}
			aReached.push_back(Next);
		}
	}
}

bool CTiledMap::RemovePipe(const SPipeCell& Cell)
{
	const SPipe* pPipe = FindPipe(Cell);
	if (pPipe && pPipe->m_pPart)
	{
		SSpriteHit Object;
		Object.m_vTile = Cell.m_vTile;
		Object.m_eSlot = STileSpriteData::Object;
		Object.m_nSortHeight = (Cell.m_nLevel + 1) * 16;
		return RemoveAt(Object);
	}

	const CPipeAsset* pAsset = m_PipeType.Get();
	const int nPrice = pAsset ? pAsset->GetDestroyPrice() : 0;
	if (!FindPipe(Cell) || !CanBuildAt(Cell.m_vTile) || !CanPay(nPrice)) return false;
	PayForBuilding(nPrice);
	std::vector<SPipe>& aPipes = m_aPipes[Cell.m_vTile.y * m_vSize.x + Cell.m_vTile.x];
	aPipes.erase(std::remove_if(aPipes.begin(), aPipes.end(), [&](const SPipe& Pipe) { return Pipe.m_nLevel == Cell.m_nLevel; }), aPipes.end());
	UpdatePipesAround(Cell.m_vTile);
	m_bPipeRouteChanged = true;
	return true;
}

void CTiledMap::UpdatePipeConnections(IntVec vPos)
{
	for (SPipe& Pipe : m_aPipes[vPos.y * m_vSize.x + vPos.x])
	{
		Pipe.m_nConnections = 0;
		for (int i = 0; i < 6; ++i)
		{
			if (FindPipe(GetNext({ vPos, Pipe.m_nLevel }, i))) Pipe.m_nConnections |= 1 << i;
		}
		//outside of the park it goes on over the edge of the map
		for (int i = 0; i < 4 && !IsOwned(vPos); ++i)
		{
			const IntVec vNext = vPos + g_aWalkDirections[i];
			const bool bOutside = vNext.x < 0 || vNext.x >= m_vSize.x || vNext.y < 0 || vNext.y >= m_vSize.y;
			if (bOutside && (Pipe.m_nConnections & (1 << ((i + 2) % 4)))) Pipe.m_nConnections |= 1 << i;
		}
	}
}

void CTiledMap::UpdatePipesAround(IntVec vPos)
{
	m_bPipesChanged = true;
	m_bPipeRouteChanged = true;
	for (const IntVec& vOffset : { IntVec(0,0), IntVec(0,-1), IntVec(1,0), IntVec(0,1), IntVec(-1,0) })
	{
		const IntVec vTile = vPos + vOffset;
		if (vTile.x < 0 || vTile.x >= m_vSize.x || vTile.y < 0 || vTile.y >= m_vSize.y) continue;
		UpdatePipeConnections(vTile);
		UpdatePipeSprites(vTile);
	}
}

std::vector<SSpriteData> CTiledMap::GetPipeSprites(int nLevel, uint8_t nConnections, Color PipeColor) const
{
	std::vector<SSpriteData> aResult;
	const CPipeAsset* pAsset = m_PipeType.Get();
	if (!pAsset || pAsset->GetSides().size() != 4) return aResult;

	auto Add = [&](const std::vector<std::shared_ptr<CImageSprite>>& aSprites)
	{
		if (!aSprites[0]) return;
		SSpriteData Sprite(aSprites, nLevel * 16 + 16);
		Sprite.m_nSortHeight = nLevel * 16;
		Sprite.m_Color = PipeColor;
		aResult.push_back(Sprite);
	};
	auto IsConnected = [&](int nDirection) { return (nConnections & (1 << nDirection)) != 0; };

	if (IsConnected(g_nDown)) Add({ pAsset->GetDown() });
	for (int i = 0; i < 4; ++i)
	{
		if (!IsConnected(i)) continue;
		std::vector<std::shared_ptr<CImageSprite>> aSides;
		for (int k = 0; k < 4; ++k) aSides.push_back(pAsset->GetSides()[(i + k) % 4]);
		Add(aSides);
	}
	if (IsConnected(g_nUp)) Add({ pAsset->GetUp() });
	const bool bStraight = nConnections == 0x05 || nConnections == 0x0A || nConnections == 0x30; //only two, opposite to each other
	if (!bStraight) Add({ pAsset->GetJoint() });
	return aResult;
}

void CTiledMap::UpdatePipeSprites(IntVec vPos)
{
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	m_Renderer.GetTileData(vPos).m_aSprites[STileSpriteData::Pipe].clear();
	const CPipeAsset* pAsset = m_PipeType.Get();
	const int* aHeights = m_aTiles[nIndex].m_aHeights;
	int nTop = *std::max_element(aHeights, aHeights + 4); //of the ground or the pipe below

	for (const SPipe& Pipe : m_aPipes[nIndex])
	{
		const int nDepth = GetPipeDepthOf({ vPos, Pipe.m_nLevel });
		const Color PipeColor = GetPipeColor(nDepth);

		//The posts below the ones above the ground. A road or a pool keeps its place, the pipe is a bridge there
		if (nDepth <= 0 && pAsset && m_aRoads[nIndex].empty() && m_aPoolTiles[nIndex].empty() && (Pipe.m_nConnections & (1 << g_nDown)) == 0)
		{
			for (int nLevel = nTop; nLevel <= Pipe.m_nLevel; ++nLevel)
			{
				const std::shared_ptr<CImageSprite>& pPost = nLevel < Pipe.m_nLevel ? pAsset->GetPost() : pAsset->GetHalfPost();
				if (!pPost) continue;
				SSpriteData Post(pPost, nLevel * 16 + 16);
				Post.m_nSortHeight = nLevel * 16;
				Post.m_sData = "pipepost";
				m_Renderer.AddSprite(vPos, STileSpriteData::Pipe, Post);
			}
		}
		for (SSpriteData& Sprite : GetPipeSprites(Pipe.m_nLevel, Pipe.m_nConnections, PipeColor))
		{
			Sprite.m_sData = nDepth > 0 ? "pipeunder" : "pipe";
			m_Renderer.AddSprite(vPos, STileSpriteData::Pipe, Sprite);
		}
		if (Pipe.m_pPart && Pipe.m_pPart->GetUndergroundSprite())
		{
			SSpriteData Part(Pipe.m_pPart->GetUndergroundSprite(), Pipe.m_nLevel * 16 + 16);
			Part.m_nSortHeight = Pipe.m_nLevel * 16;
			Part.m_sData = "pipeunder";
			m_Renderer.AddSprite(vPos, STileSpriteData::Pipe, Part);
		}
		nTop = (std::max)(nTop, Pipe.m_nLevel + 1);
	}
}

bool CTiledMap::GetPipeUnderCursor(SPipeCell& Found) const
{
	const IntVec vMouse = m_Renderer.ScreenToView(Input::GetMousePos());
	static const IntVec s_aParts[6] = { { 16,-8 },{ 16,8 },{ -16,8 },{ -16,-8 },{ 0,-8 },{ 0,8 } }; //where the directions go on the screen
	double fNearest = g_fPickDistance;
	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x)
		{
			const std::vector<SPipe>& aPipes = m_aPipes[y * m_vSize.x + x];
			if (aPipes.empty()) continue;
			const IntVec vTile = m_Renderer.GetTileRenderPos({ x,y }) + IntVec(32, 16);
			for (const SPipe& Pipe : aPipes)
			{
				const double fX = vMouse.x - vTile.x, fY = vMouse.y - (vTile.y - Pipe.m_nLevel * 16 - 8);
				if (std::abs(fX) > 16 + g_fPickDistance || std::abs(fY) > 8 + g_fPickDistance) continue;
				double fDistance = std::sqrt(fX * fX + fY * fY);
				for (int i = 0; i < 6; ++i)
				{
					if ((Pipe.m_nConnections & (1 << i)) == 0) continue;
					const IntVec vPart = i < 4 ? s_aParts[(i + m_Renderer.GetRotation()) % 4] : s_aParts[i];
					const double fT = (std::max)(0., (std::min)(1., (fX * vPart.x + fY * vPart.y) / (vPart.x * vPart.x + vPart.y * vPart.y)));
					const double fA = fX - fT * vPart.x, fB = fY - fT * vPart.y;
					fDistance = (std::min)(fDistance, std::sqrt(fA * fA + fB * fB));
				}
				if (fDistance >= fNearest) continue;
				fNearest = fDistance;
				Found = { { x,y }, Pipe.m_nLevel };
			}
		}
	}
	return fNearest < g_fPickDistance;
}

SPipeCell CTiledMap::FindPipeTarget() const
{
	SPipeCell Cell;
	if (GetPipeUnderCursor(Cell)) return Cell; //continues that one, or connects to it

	//The place at the chosen depth that is seen at the mouse. On uneven land this can be on any level, the highest one is in front
	for (int nLevel = g_nMaxPipeLevel; nLevel >= 0; --nLevel)
	{
		const IntVec vTile = GetLevelHit(Input::GetMousePos(), nLevel, 8).m_vTile; //the pipe is in the middle of its level
		if (vTile != IntVec(-1, -1) && GetPipeLevelAt(vTile, m_nPipeDepth) == nLevel) return { vTile, nLevel };
	}
	return Cell;
}

void CTiledMap::UpdatePipeTool()
{
	const SPipeCell None;
	const bool bOverGui = CSplashGame::GetInstance()->IsCursorAboveGui();
	const int nMouseY = Input::GetMousePos().y;
	if (Input::GetKey(KEY_PAGEUP).pressed) SetPipeDepth(m_nPipeDepth - 1);
	if (Input::GetKey(KEY_PAGEDOWN).pressed) SetPipeDepth(m_nPipeDepth + 1);

	//with Shift the tile stays, and the mouse moves up and down there
	SPipeCell Target;
	if ((Input::GetKey(KEY_LSHIFT).active || Input::GetKey(KEY_RSHIFT).active) && !(m_PipeTarget == None))
	{
		if (!m_bPipeShift) SetPipeDepth(GetPipeDepthOf(m_PipeTarget)); //from where it is
		else m_fPipeShift += (m_nPipeShiftY - nMouseY) * std::pow(2.0, -m_Renderer.GetZoom());
		m_bPipeShift = true;
		const int nSteps = (int)(m_fPipeShift / 16); //the size of a level
		m_fPipeShift -= nSteps * 16;
		if (nSteps != 0) SetPipeDepth(m_nPipeDepth - nSteps);
		Target = { m_PipeTarget.m_vTile, GetPipeLevelAt(m_PipeTarget.m_vTile, m_nPipeDepth) };
	}
	else
	{
		m_bPipeShift = false;
		m_fPipeShift = 0;
		if (!bOverGui) Target = FindPipeTarget();
	}
	m_nPipeShiftY = nMouseY;

	if (m_Renderer.IsRightClicked() && !bOverGui)
	{
		SPipeCell Cell;
		if (m_bPipeDragged) m_bPipeDragged = false; //only cancels it
		else if (GetPipeUnderCursor(Cell))
		{
			if (FindPipe(Cell)->m_pPart && EditPoolOf(Cell.m_vTile, false)) return;
			RemovePipe(Cell);
		}
	}
	if (Input::GetKey(MOUSE_LEFT).pressed && !bOverGui && !(Target == None))
	{
		m_bPipeDragged = true;
		m_PipeFrom = Target;
		if (FindPipe(Target)) SetPipeDepth(GetPipeDepthOf(Target)); //goes on as deep as that pipe is
	}
	else if (m_bPipeDragged && !Input::GetKey(MOUSE_LEFT).active)
	{
		m_bPipeDragged = false;
		if (!bOverGui && !(Target == None)) BuildPipes(m_PipeFrom, Target);
	}

	//what would be built
	const SPipeCell From = m_bPipeDragged ? m_PipeFrom : Target;
	if (m_bPipeRouteChanged || !(From == m_PipeRouteFrom) || !(Target == m_PipeTarget))
	{
		m_aPipeRoute.clear();
		if (!(From == None) && !(Target == None)) m_aPipeRoute = FindPipeRoute(From, Target);
		m_PipeRouteFrom = From;
		m_PipeTarget = Target;
		m_bPipeRouteChanged = false;
	}
	ShowPipeRoute();
}

void CTiledMap::ShowPipeRoute()
{
	m_PipeStatus = SPipeStatus();
	if (m_PipeTarget.m_vTile == IntVec(-1, -1)) return;
	const int nPrice = GetRoutePrice(m_aPipeRoute, m_PipeStatus.m_nPieces);
	m_PipeStatus.m_nPrice = nPrice;
	m_PipeStatus.m_eResult = m_aPipeRoute.empty() ? EPipeResult::Blocked : !CanPay(nPrice) ? EPipeResult::NoMoney : EPipeResult::Possible;
	const bool bPossible = m_PipeStatus.m_eResult == EPipeResult::Possible;

	std::vector<SPipeCell> aCells = m_aPipeRoute;
	if (aCells.empty()) aCells.push_back(m_PipeTarget);
	auto IsPipe = [&](const SPipeCell& Cell) { return FindPipe(Cell) || std::find(aCells.begin(), aCells.end(), Cell) != aCells.end(); };
	for (const SPipeCell& Cell : aCells)
	{
		uint8_t nConnections = 0;
		for (int i = 0; i < 6; ++i)
		{
			if (IsPipe(GetNext(Cell, i))) nConnections |= 1 << i;
		}
		//lighter than the pipes that are there, red if it isn't possible
		const Color DepthColor = GetPipeColor(GetPipeDepthOf(Cell));
		const Color Light = { (unsigned char)((DepthColor.r + 255) / 2), (unsigned char)((DepthColor.g + 255) / 2), (unsigned char)((DepthColor.b + 255) / 2), 235 };
		for (const SSpriteData& Sprite : GetPipeSprites(Cell.m_nLevel, nConnections, bPossible ? Light : Color(255, 80, 70, 235)))
		{
			m_Renderer.m_aOverlay.push_back({ Cell.m_vTile, Sprite });
		}
	}

	//a thin line between the end and the ground above or below it shows where it is
	const CPipeAsset* pAsset = m_PipeType.Get();
	const int* aHeights = GetTileData(m_PipeTarget.m_vTile).m_aHeights;
	const int nDepth = GetPipeDepthOf(m_PipeTarget);
	const int nFrom = nDepth > 0 ? m_PipeTarget.m_nLevel + 1 : *std::max_element(aHeights, aHeights + 4);
	const int nTo = nDepth > 0 ? *std::min_element(aHeights, aHeights + 4) : m_PipeTarget.m_nLevel;
	for (int nLevel = nFrom; pAsset && pAsset->GetPost() && nLevel < nTo; ++nLevel)
	{
		SSpriteData Post(pAsset->GetPost(), nLevel * 16 + 16);
		Post.m_Color = { 255,255,255,110 };
		m_Renderer.m_aOverlay.push_back({ m_PipeTarget.m_vTile, Post });
	}
	AddSelector(m_PipeTarget.m_vTile, Selector_Tile, -1);
}
