#include "TiledMap.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include <functional>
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

//The map: its tiles, the update of every frame, the tools' ghost and selector, removing things, the walk map's debug view

namespace
{
	const double g_aGameSpeeds[] = { 0, 0.25, 0.5, 1, 2, 4, 8 }; //0: paused
	//The appeal of the park
	const double g_fBestSizeRating = 100, g_fHalfPoolSize = 60; //the rating of a pool from its size gets near to the best one, it is the half of it at this many tiles
	const int g_nSceneryDistance = 3; //the things this near to a pool are its surroundings, in tiles
	const double g_fBestScenery = 0.35; //the prettiest surroundings add this part of the rating from the size, the ugliest take it away
	const double g_fHalfScenery = 0.2; //the scenery on a tile on average that is worth half of the best, a tree is 3
	const double g_fNextPool = 0.5; //a pool counts this much compared to the one before it, if they have the same kind of water
	const double g_fNextService = 0.1; //the ones after the first of the same type
	const double g_fBestSunAppeal = 60; //all the sunbathing areas together get near to this
	const double g_fHalfAppeal = 110; //a park with this appeal gets half of the possible guests. More is always better, but less and less
	const int g_nGameSpeeds = sizeof(g_aGameSpeeds) / sizeof(g_aGameSpeeds[0]);
}

void CTiledMap::SetSize(IntVec vSize)
{
	m_vSize = vSize;
	m_aTiles.resize(m_vSize.x*m_vSize.y);
	m_aObjects.resize(m_vSize.x*m_vSize.y);
	m_aEdges.resize(m_vSize.x*m_vSize.y);
	m_aRoads.resize(m_vSize.x*m_vSize.y);
	m_aPoolTiles.resize(m_vSize.x*m_vSize.y);
	m_aPipes.resize(m_vSize.x*m_vSize.y);
	m_Renderer.SetSize(vSize);
}

void CTiledMap::ClearMap(IntVec vSize)
{
	m_Guests.Clear();
	m_Staff.Clear();
	m_Park.Clear();
	m_WalkMap.ClearDestinations();
	m_nSunDestination = -1;
	m_Renderer.ClearSelector();
	m_Renderer.ClearGhost();
	m_Renderer.ClearUnderCursor();
	m_aTiles.clear();
	m_aObjects.clear();
	m_aEdges.clear();
	m_aRoads.clear();
	m_aPoolTiles.clear();
	m_aPipes.clear();
	m_aPools.clear();
	m_nLastPoolID = 0;
	m_Renderer.m_aTiles.clear();
	SetSize(vSize);
	m_sLevelName.clear();

	m_aTileTypes.clear();
	m_aRoadTypes.clear();
	m_aSupportTypes.clear();
	m_aPoolTypes.clear();
	m_CliffType.SetName("dirt");
	m_SelectorType.SetName("selector");
	m_ParkFence.SetName("parkfence");
	m_PipeType.SetName("pipe");
	m_bPipesChanged = true;

	//the tools start again
	m_bDrawing = false;
	m_bLandDragged = false;
	m_nEditedPool = 0;
	m_vPoolFrom = { -1,-1 };
	m_bPipeDragged = false;
	m_bPipeRouteChanged = true;
	m_PipeTarget = SPipeCell();
	m_aPipeRoute.clear();
}

namespace
{
	template <class T>
	void AddMissing(std::vector<TDataLink<T>>& aTypes, std::initializer_list<const char*> aNames)
	{
		for (const char* sName : aNames)
		{
			const bool bThere = std::any_of(aTypes.begin(), aTypes.end(), [&](const TDataLink<T>& Type) { return Type.GetName() == sName; });
			if (!bThere) aTypes.push_back(TDataLink<T>(sName));
		}
	}
}

void CTiledMap::AddMissingTypes()
{
	AddMissing(m_aTileTypes, { "grass", "sand" });
	AddMissing(m_aRoadTypes, { "path", "sundeck", "footbath" });
	AddMissing(m_aSupportTypes, { "wooden", "concrete" });
	AddMissing(m_aPoolTypes, { "testpool" });
}

void CTiledMap::InitNewLevel(IntVec vSize)
{
	const int nGround = 6; //there is place below it for the pipes
	ClearMap(vSize);
	AddMissingTypes();
	for (STileData& Tile : m_aTiles)
	{
		std::fill(Tile.m_aHeights, Tile.m_aHeights + 4, nGround);
		UpdateTileHeight(Tile);
	}
	for (int y = 0; y < vSize.y; ++y)
	{
		for (int x = 0; x < vSize.x; ++x) UpdateTerrainSprites({ x,y });
	}
	m_nRoadLevel = nGround + 2;
	m_Park.SetSeason(5, 9);
	m_Park.SetMoney(1000000);
	SetGuestRate(1);
	m_WalkMap.MarkAllChanged();
}

void CTiledMap::LookAtPark()
{
	IntVec vSum = { 0,0 };
	int nCount = 0;
	for (int i = 0; i < (int)m_aTiles.size(); ++i)
	{
		if (!m_aTiles[i].m_bOwned) continue;
		vSum += IntVec(i % m_vSize.x, i / m_vSize.x);
		++nCount;
	}
	const IntVec vMiddle = nCount > 0 ? vSum / nCount : m_vSize / 2;
	m_Renderer.LookAt({ vMiddle }, GetHeight(vMiddle));
}

STileData & CTiledMap::GetTileData(IntVec vPos)
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) throw(0);
	return m_aTiles[vPos.y * m_vSize.x + vPos.x];
}

void CTiledMap::AddSelector(IntVec vTile, ESelector eType, int nPart, const STileData* pSurface, const Color* pColor)
{
	if (vTile == IntVec(-1, -1)) return;

	//the images are white
	const Color BrightColor = pColor ? *pColor : Color{ 230,230,230,255 };
	const Color DarkColor = { 140,140,140,255 };

	const STileData& Data = pSurface ? *pSurface : GetTileData(vTile);

	if (eType == Selector_Water && GetWaterShape(Data) != Water_Dry)
	{
		const CTileAsset* pSelector = m_SelectorType.Get();
		if (!pSelector) return;
		SSpriteData Sprite(pSelector->GetFlat(), Data.m_nWaterHeight * 16 + 16);
		Sprite.m_nSortHeight = Data.m_nWaterHeight * 16;
		Sprite.m_Color = BrightColor;
		m_Renderer.AddSelector(vTile, Sprite);
		return;
	}

	if (eType != Selector_Quarter)
	{
		const CTileAsset* pSelector = m_SelectorType.Get();
		if (!pSelector) return;
		SSpriteData Sprite = GetGroundSprite(*pSelector, Data);
		if (!Sprite.m_aSprites.empty())
		{
			Sprite.m_Color = eType == Selector_Corner || eType == Selector_Edge ? DarkColor : BrightColor;
			m_Renderer.AddSelector(vTile, Sprite);
		}
		if (eType != Selector_Corner && eType != Selector_Edge) return;
	}

	if (eType == Selector_Edge)
	{
		std::vector<std::shared_ptr<CImageSprite>> aSprites;
		for (int k = 0; k < 4; ++k)
		{
			const SEdgeView View = GetEdgeView(Data, nPart, k);
			const std::string sShape = View.m_nSlope == 0 ? "_level" : View.m_nSlope > 0 ? "_leftup" : "_rightup";
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(CTexture::GetTexture("selector_edge" + std::to_string(View.m_nSide) + sShape));
			pSprite->SetSize({ 64,64 });
			aSprites.push_back(pSprite);
		}
		const int nLower = (std::min)(Data.m_aHeights[nPart], Data.m_aHeights[(nPart + 1) % 4]);
		SSpriteData Sprite(aSprites, nLower * 16 + 16);
		Sprite.m_nSortHeight = GetGroundSortHeight(Data);
		Sprite.m_Color = BrightColor;
		m_Renderer.AddSelector(vTile, Sprite);
		return;
	}

	std::string sName, sShape;
	int nHeight;
	if (eType == Selector_Corner)
	{
		//the shape is how the two edges go from this corner to the next and to the previous one: 0 down, 1 level, 2 up
		auto GetEdge = [&](int nOther)
		{
			const int nDiff = Data.m_aHeights[nOther % 4] - Data.m_aHeights[nPart];
			return std::to_string(nDiff < 0 ? 0 : nDiff > 0 ? 2 : 1);
		};
		sName = "selector_corner";
		sShape = "_" + GetEdge(nPart + 1) + GetEdge(nPart + 3);
		nHeight = Data.m_aHeights[nPart] * 16;
	}
	else
	{
		//the quarters are flat: on a slope they are at the height of the middle of the quarter, rounded up to half a level,
		//so the tile in front doesn't cover them
		sName = "selector_quarter";
		nHeight = (int)std::ceil(GetQuarterHeight(vTile, nPart) / 8.0) * 8;
	}

	//the images are for the back, right, front and left one on the screen, so the corner is simply their rotation
	std::vector<std::shared_ptr<CImageSprite>> aSprites;
	for (int i = 0; i < 4; ++i)
	{
		std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(CTexture::GetTexture(sName + std::to_string(i) + sShape));
		pSprite->SetSize({ 64,64 });
		aSprites.push_back(pSprite);
	}
	SSpriteData Sprite(aSprites, nHeight + 16, nPart);
	Sprite.m_nSortHeight = GetGroundSortHeight(Data); //right over the ground
	Sprite.m_Color = BrightColor;
	m_Renderer.AddSelector(vTile, Sprite);
}

void CTiledMap::ChangeGameSpeed(int nSteps)
{
	m_nGameSpeed = (std::min)((std::max)(m_nGameSpeed + nSteps, 0), g_nGameSpeeds - 1);
}

double CTiledMap::GetGameSpeed() const
{
	return m_bLevelEditor ? 0 : g_aGameSpeeds[m_nGameSpeed];
}

void CTiledMap::Update()
{
	UpdateWalkMap();
	m_Park.Update(GetGameFrame());
	m_Guests.SetArrivalRate((float)GetArrivalRate());
	m_Guests.Update((float)GetGameFrame());
	m_Staff.Update((float)GetGameFrame());
	UpdateMachines();
	UpdateShowers();
	UpdateTrashCans();

	m_Renderer.ClearGhost();
	m_Renderer.Update();

	//puts the tool away
	if (Input::GetKey(KEY_ESCAPE).pressed)
	{
		SetInteractionMode(EInteraction_Select);
	}

	if (m_bPipesChanged) UpdatePipeWater();
	UpdatePoolWater();

	m_Renderer.m_aOverlay.clear();
	m_Renderer.m_bUnderground = IsUnderground();
	if (m_eMode == EInteraction_PipeBuild)
	{
		UpdatePipeTool(); //it has its own way to use the mouse
		return;
	}

	//the terrain tools, roads, pools and small objects aim at the ground itself, whatever is standing in front of it
	const bool bLandTool = m_eMode == EInteraction_LandMove;
	const bool bOwnTool = m_eMode == EInteraction_LandOwn;
	const bool bPaintTool = m_eMode == EInteraction_GroundPaint || bOwnTool;
	const bool bSmallObject = m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetSpriteSlot() == STileSpriteData::SmallObject0;
	const bool bWaterTool = m_eMode == EInteraction_WaterUp || m_eMode == EInteraction_WaterDown;
	const bool bEdgeTool = m_eMode == EInteraction_EdgeBuild;
	const bool bPathSide = m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetFacility().IsAtSide(); //at the side of the path that is under the mouse
	const bool bRoadTool = m_eMode == EInteraction_RoadBuild;
	const bool bRaisedRoadTool = m_eMode == EInteraction_RaisedRoadBuild;
	const bool bPoolTool = m_eMode == EInteraction_PoolBuild || m_eMode == EInteraction_PoolEdit;
	STerrainHit Hit;
	if (bRaisedRoadTool)
	{
		if (!CSplashGame::GetInstance()->IsCursorAboveGui())
		{
			const bool bContinued = m_bDrawing && !Input::GetKey(MOUSE_LEFT).pressed;
			Hit = GetLevelHit(Input::GetMousePos(), bContinued ? m_nDrawLevel : m_nRoadLevel);
		}
	}
	else if (bLandTool || bPaintTool || bSmallObject || bWaterTool || bEdgeTool || bPathSide || bRoadTool || bPoolTool)
	{
		if (!CSplashGame::GetInstance()->IsCursorAboveGui())
		{
			Hit = GetTerrainHit(Input::GetMousePos(), bWaterTool);
			if (bEdgeTool || bPathSide)
			{
				//railings can stand on a road too
				IntVec vRoadTile;
				if (const SRoad* pRoad = GetRoadUnderCursor(vRoadTile))
				{
					m_EdgeSurface = GetRoadShape(*pRoad, vRoadTile);
					Hit = GetSurfaceHit(Input::GetMousePos(), vRoadTile, m_EdgeSurface);
				}
				else if (Hit.m_vTile != IntVec(-1, -1))
				{
					m_EdgeSurface = GetTileData(Hit.m_vTile);
				}
			}
		}
	}
	else
	{
		Hit.m_vTile = m_Renderer.GetTileUnderCursor();
	}

	if (bPoolTool)
	{
		m_bDrawing = false;
		UpdatePoolTool(Hit);
		return;
	}

	DragLand(Hit);

	//roads and the ground can be drawn: every tile the mouse goes over gets it while the button is held
	if (!(bRoadTool || bRaisedRoadTool || bPaintTool) || !Input::GetKey(MOUSE_LEFT).active)
	{
		m_bDrawing = false;
	}
	if (bRaisedRoadTool)
	{
		DrawRaisedRoad(Hit);
	}
	else if ((bRoadTool || bPaintTool) && Input::GetKey(MOUSE_LEFT).pressed && Hit.m_vTile != IntVec(-1, -1))
	{
		m_bDrawing = true;
		m_vLastDrawnTile = { -1,-1 };
	}
	if (!bRaisedRoadTool && m_bDrawing && Hit.m_vTile != IntVec(-1, -1) && Hit.m_vTile != m_vLastDrawnTile)
	{
		if (bRoadTool)
			CreateRoad(m_nRoadToBuild, Hit.m_vTile);
		else if (bOwnTool)
			SetOwned(GetBrushTiles(Hit.m_vTile), m_bOwnedToPaint);
		else
			PaintGround(GetBrushTiles(Hit.m_vTile), m_nGroundToPaint);
		m_vLastDrawnTile = Hit.m_vTile;
	}

	if (Input::GetKey(MOUSE_LEFT).pressed)
	{
		if (Hit.m_vTile != IntVec(-1, -1))
		{
			if (m_eMode == EInteraction_Select)
			{
				if (const uint32_t nGuest = m_Renderer.GetGuestUnderCursor())
				{
					CSplashGame::GetInstance()->OpenGuestWindow(nGuest);
				}
				else if (const SFacility* pFacility = m_Renderer.GetSpriteUnderCursor().m_eSlot == STileSpriteData::Object ? m_Park.FindFacilityAt(m_Renderer.GetSpriteUnderCursor().m_vTile) : nullptr)
				{
					if (pFacility->GetInfo().HasWindow()) CSplashGame::GetInstance()->OpenFacilityWindow(pFacility->m_nID);
				}
				else if (const SPoolTile* pTile = FindPoolTile(Hit.m_vTile, GetTileData(Hit.m_vTile).m_aHeights[0]))
				{
					CSplashGame::GetInstance()->OpenPoolWindow(pTile->m_nPoolID);
				}
			}
			if (m_eMode == EInteraction_ObjectBuild)
			{
				CreateObject(m_pAssetToBuild, Hit.m_vTile, GetRotationToBuild(Hit), Hit.m_nCorner);
			}
			if (bEdgeTool)
			{
				CreateEdge(m_pEdgeToBuild, Hit.m_vTile, Hit.m_nEdge, m_EdgeSurface);
			}
			if (bWaterTool)
			{
				MoveWater(Hit.m_vTile, m_eMode == EInteraction_WaterUp ? 1 : -1);
			}
		}
	}

	if (m_Renderer.IsRightClicked())
	{
		RemoveUnderCursor();
	}

	//after everything that changes the ground, because that removes the selector. The dragged land keeps it
	const STerrainHit& SelectedHit = m_bLandDragged ? m_LandDragHit : Hit;
	if (bLandTool && IsLandCorner(SelectedHit))
		AddSelector(SelectedHit.m_vTile, Selector_Corner, SelectedHit.m_nCorner);
	else if ((bLandTool || bPaintTool) && SelectedHit.m_vTile != IntVec(-1, -1))
	{
		for (const IntVec& vTile : GetBrushTiles(SelectedHit.m_vTile))
		{
			AddSelector(vTile, Selector_Tile, -1);
		}
	}
	else if (bSmallObject)
		AddSelector(Hit.m_vTile, Selector_Quarter, Hit.m_nCorner);
	else if (bEdgeTool)
		AddSelector(Hit.m_vTile, Selector_Edge, Hit.m_nEdge, &m_EdgeSurface);
	else if (m_eMode != EInteraction_Select)
		AddSelector(Hit.m_vTile, bWaterTool ? Selector_Water : Selector_Tile, -1);

	UpdateGhost(Hit); //after the click, so it already shows if there is place for one more
}

void CTiledMap::UpdateGhost(const STerrainHit& Hit)
{
	const IntVec vTile = Hit.m_vTile;
	if (vTile == IntVec(-1, -1)) return;

	if (m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild)
	{
		const SPlacedObject Object = MakeObject(m_pAssetToBuild, vTile, GetRotationToBuild(Hit), Hit.m_nCorner);
		if (!CanPlaceObject(Object, vTile)) return;
		m_Renderer.AddGhost(vTile, GetObjectSlot(Object), GetObjectSprite(Object));

		//an arrow to the door, it can be on the other side of the building
		const IntVec vFront = vTile + g_aWalkDirections[Object.m_nRotation];
		if (!m_pAssetToBuild->GetFacility().m_bDoor || vFront.x < 0 || vFront.x >= m_vSize.x || vFront.y < 0 || vFront.y >= m_vSize.y) return;
		std::vector<std::shared_ptr<CImageSprite>> aSprites;
		for (int i = 0; i < 4; ++i)
		{
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(CTexture::GetTexture("selector_door" + std::to_string(i)));
			pSprite->SetSize({ 64,64 });
			aSprites.push_back(pSprite);
		}
		SSpriteData Arrow(aSprites, Object.m_nHeight + 16, Object.m_nRotation);
		Arrow.m_nSortHeight = GetGroundSortHeight(GetTileData(vFront));
		m_Renderer.AddSelector(vFront, Arrow);
	}
	else if (m_eMode == EInteraction_EdgeBuild && m_pEdgeToBuild)
	{
		if (!CanPlaceEdge(vTile, Hit.m_nEdge, m_EdgeSurface) || !CanPay(GetEdgePrice(*m_pEdgeToBuild, vTile, Hit.m_nEdge, m_EdgeSurface))) return;
		const STileSpriteData::ETileSpriteSlot eSlot = (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + Hit.m_nEdge);
		m_Renderer.AddGhost(vTile, eSlot, GetEdgeSprite(*m_pEdgeToBuild, Hit.m_nEdge, m_EdgeSurface));
	}
	else if (m_eMode == EInteraction_RoadBuild)
	{
		SRoad Road;
		if (!MakeRoad(m_nRoadToBuild, vTile, Road)) return;
		Road.m_nConnections = GetRoadConnections(Road, vTile);
		for (const SSpriteData& Sprite : GetRoadSprites(Road, vTile))
		{
			m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
		}
	}
	else if (m_eMode == EInteraction_RaisedRoadBuild)
	{
		if (m_bDrawing) return;
		IntVec vRoadTile;
		if (GetRoadUnderCursor(vRoadTile)) return; //pressing there continues that road

		SRoad Road = MakeRaisedRoad(m_nRoadLevel, FindRoadDirection(Hit, m_nRoadLevel));
		if (!CanPlaceRoad(Road, vTile)) return;
		Road.m_nConnections = GetRoadConnections(Road, vTile);
		for (const SlotSprite& Support : GetSupportSprites(Road, vTile))
		{
			m_Renderer.AddGhost(vTile, Support.first, Support.second);
		}
		for (const SSpriteData& Sprite : GetRoadSprites(Road, vTile))
		{
			m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
		}
	}

}

void CTiledMap::RemoveUnderCursor()
{
	SPipeCell Cell;
	if (!IsUnderground())
	{
		const SSpriteHit Hit = m_Renderer.GetSpriteUnderCursor();
		if (!AskToRemove(Hit)) RemoveAt(Hit);
	}
	else if (!CSplashGame::GetInstance()->IsCursorAboveGui() && GetPipeUnderCursor(Cell))
	{
		//the other things are only shadows there
		if (!FindPipe(Cell)->m_pPart || !EditPoolOf(Cell.m_vTile, false)) RemovePipe(Cell);
	}
}

bool CTiledMap::AskToRemove(const SSpriteHit& Hit)
{
	if (Hit.m_vTile == IntVec(-1, -1) || !CanBuildAt(Hit.m_vTile)) return false;
	if (const SPoolTile* pTile = FindPoolTileAt(Hit))
	{
		if (pTile->m_nPoolID == GetEditedPool()) return false;
		EditPool(pTile->m_nPoolID, EPoolTool::Remove);
		return true;
	}
	if (Hit.m_eSlot == STileSpriteData::Object && EditPoolOf(Hit.m_vTile, false)) return true;
	if (Hit.m_eSlot == STileSpriteData::Ground && Hit.m_sData == "road")
	{
		//not a bridge over it
		const SRoad* pRoad = FindRoad(Hit.m_vTile, 0, Hit.m_nSortHeight / 16);
		if (pRoad && GetRoadWashing(*pRoad) > 0 && EditPoolOf(Hit.m_vTile, true)) return true;
	}
	const SFacility* pFacility = Hit.m_eSlot == STileSpriteData::Object ? m_Park.FindFacilityAt(Hit.m_vTile) : nullptr;
	if (!pFacility || !pFacility->GetInfo().HasWindow()) return false;
	CSplashGame::GetInstance()->AskDemolishFacility(pFacility->m_nID);
	return true;
}

bool CTiledMap::EditPoolOf(IntVec vTile, bool bFootBath)
{
	if (!CanBuildAt(vTile)) return false;
	int nPoolID = 0;
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		if (bFootBath ? !FindFootBath(*pPool, vTile) : !FindPoolMachine(*pPool, vTile)) continue;
		if (pPool->GetID() == GetEditedPool()) return false;
		if (nPoolID == 0) nPoolID = pPool->GetID();
	}
	if (nPoolID == 0) return false; //it can be removed like the other things
	m_bUnderground = false; //the pool isn't visible there
	EditPool(nPoolID, EPoolTool::Remove);
	return true;
}

const SPoolTile* CTiledMap::FindPoolTileAt(const SSpriteHit& Hit) const
{
	if (Hit.m_eSlot != STileSpriteData::Ground || (Hit.m_sData != "pool" && Hit.m_sData != "poolpart")) return nullptr;
	//the sprites of a pool are at its rim or below it
	const SPoolTile* pFound = nullptr;
	for (const SPoolTile& Tile : m_aPoolTiles[Hit.m_vTile.y * m_vSize.x + Hit.m_vTile.x])
	{
		if (Tile.m_nHeight * 16 >= Hit.m_nSortHeight && (!pFound || Tile.m_nHeight < pFound->m_nHeight)) pFound = &Tile;
	}
	return pFound;
}

int CTiledMap::GetFacilityDemolishPrice(int nFacilityID) const
{
	const SFacility* pFacility = m_Park.GetFacility(nFacilityID);
	return pFacility ? pFacility->m_pAsset->GetDestroyPrice() : 0;
}

bool CTiledMap::DemolishFacility(int nFacilityID)
{
	const SFacility* pFacility = m_Park.GetFacility(nFacilityID);
	if (!pFacility) return false;
	for (const SPlacedObject& Object : m_aObjects[pFacility->m_vTile.y * m_vSize.x + pFacility->m_vTile.x])
	{
		if (Object.m_pAsset != pFacility->m_pAsset) continue;
		SSpriteHit Hit;
		Hit.m_vTile = pFacility->m_vTile;
		Hit.m_eSlot = GetObjectSlot(Object);
		Hit.m_nSortHeight = Object.m_nHeight;
		return RemoveAt(Hit);
	}
	return false;
}

bool CTiledMap::RemoveAt(const SSpriteHit& Hit)
{
	if (Hit.m_vTile == IntVec(-1, -1) || !CanBuildAt(Hit.m_vTile)) return false;
	MarkWalkChanged(Hit.m_vTile);
	const int nIndex = Hit.m_vTile.y * m_vSize.x + Hit.m_vTile.x;

	if (Hit.m_eSlot == STileSpriteData::Pipe)
	{
		return Hit.m_sData == "pipe" && RemovePipe({ Hit.m_vTile, Hit.m_nSortHeight / 16 });
	}

	if (Hit.m_eSlot == STileSpriteData::Ground)
	{
		if (Hit.m_sData == "road")
		{
			//an entrance has to be removed first
			const SFacility* pFacility = m_Park.FindFacilityAt(Hit.m_vTile);
			if (pFacility && pFacility->m_nLevel * 16 == Hit.m_nSortHeight) return false;

			std::vector<SRoad>& aRoads = m_aRoads[nIndex];
			auto itRoad = std::find_if(aRoads.begin(), aRoads.end(),
				[&](const SRoad& Road) { return Road.m_nHeight * 16 == Hit.m_nSortHeight; });
			if (itRoad == aRoads.end()) return false;
			const CRoadAsset* pAsset = itRoad->m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[itRoad->m_nRoadType].Get() : nullptr;
			const int nPrice = pAsset ? pAsset->GetDestroyPrice() : 0;
			if (!CanPay(nPrice)) return false;
			PayForBuilding(nPrice);
			aRoads.erase(itRoad);
			RemoveLooseEdges(Hit.m_vTile);
			UpdateRoadsAround(Hit.m_vTile);
			return true;
		}
		if (Hit.m_sData == "pool" || Hit.m_sData == "poolpart")
		{
			const SPoolTile* pFound = FindPoolTileAt(Hit);
			if (!pFound) return false;
			return Hit.m_sData == "poolpart" ? RemovePoolParts(Hit.m_vTile, pFound->m_nHeight) : RemovePoolTile(Hit.m_vTile, pFound->m_nHeight);
		}
		return false; //the terrain or its water
	}

	if (Hit.m_eSlot >= STileSpriteData::Side0 && Hit.m_eSlot <= STileSpriteData::Side3)
	{
		if (Hit.m_sData == "road" || Hit.m_sData == "parkfence") return false; //the road's own railing is there as long as the road, the fence as long as the land

		std::vector<SPlacedEdge>& aEdges = m_aEdges[nIndex];
		auto itEdge = std::find_if(aEdges.begin(), aEdges.end(), [&](const SPlacedEdge& Edge)
		{
			return STileSpriteData::Side0 + Edge.m_nEdge == Hit.m_eSlot && Edge.m_nHeight * 16 == Hit.m_nSortHeight;
		});
		if (itEdge == aEdges.end() || !CanPay(itEdge->m_pAsset->GetDestroyPrice())) return false;
		PayForBuilding(itEdge->m_pAsset->GetDestroyPrice());
		aEdges.erase(itEdge);
	}
	else
	{
		std::vector<SPlacedObject>& aObjects = m_aObjects[nIndex];
		auto it = std::find_if(aObjects.begin(), aObjects.end(),
			[&](const SPlacedObject& Object) { return GetObjectSlot(Object) == Hit.m_eSlot && Object.m_nHeight == Hit.m_nSortHeight; });
		if (it == aObjects.end()) return false; //a cliff
		if (!CanPay(it->m_pAsset->GetDestroyPrice())) return false;
		PayForBuilding(it->m_pAsset->GetDestroyPrice());
		if (it->m_pAsset->IsFacility()) RemoveFacility(Hit.m_vTile);
		if (const SMachine* pMachine = it->m_pAsset->IsMachine() ? m_Park.FindMachineAt(Hit.m_vTile) : nullptr)
		{
			m_Renderer.RemoveSprites(Hit.m_vTile, STileSpriteData::Object, "broken");
			m_WalkMap.RemoveDestination(pMachine->m_nDestination);
			m_Park.RemoveMachine(pMachine->m_nID);
		}
		if (it->m_pAsset->GetWaterPart() != EWaterPart::None)
		{
			const int nLevel = it->m_nHeight / 16 - 1;
			std::vector<SPipe>& aPipes = m_aPipes[nIndex];
			aPipes.erase(std::remove_if(aPipes.begin(), aPipes.end(), [&](const SPipe& Pipe) { return Pipe.m_nLevel == nLevel; }), aPipes.end());
			UpdatePipesAround(Hit.m_vTile);
		}
		aObjects.erase(it);
		UpdateFencesAround(Hit.m_vTile); //without an entrance it is closed
	}

	//the sprites in these slots are in the order of building at the same height, like the lists
	std::vector<SSpriteData>& aSprites = m_Renderer.GetTileData(Hit.m_vTile).m_aSprites[Hit.m_eSlot];
	auto itSprite = std::find_if(aSprites.begin(), aSprites.end(),
		[&](const SSpriteData& Sprite) { return Sprite.m_sData != "road" && Sprite.m_sData != "parkfence" && Sprite.m_nSortHeight == Hit.m_nSortHeight; });
	if (itSprite != aSprites.end()) aSprites.erase(itSprite);
	UpdateRoadSprites(Hit.m_vTile); //a road can get its own railing back
	return true;
}

bool CTiledMap::CanTurnBuilding() const
{
	return m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetFacility().m_bDoor;
}

void CTiledMap::TurnBuilding()
{
	if (CanTurnBuilding()) m_nBuildingSide = (m_nBuildingSide + 1) % 4;
}

int CTiledMap::GetRotationToBuild(const STerrainHit& Hit) const
{
	const SFacilityInfo& Info = m_pAssetToBuild->GetFacility();
	return Info.IsAtSide() ? Hit.m_nEdge : Info.m_bDoor ? m_nBuildingSide : 0;
}

void CTiledMap::SetObjectToBuild(const CAsset* pAsset)
{
	m_pAssetToBuild = pAsset;
}

void CTiledMap::SetInteractionMode(EInteractionMode eMode)
{
	const bool bPoolEdited = m_eMode == EInteraction_PoolEdit;
	m_eMode = eMode;
	m_vPoolFrom = { -1,-1 };
	m_PoolStatus = SPoolStatus();
	m_bPipeDragged = false;
	m_bPipeRouteChanged = true;
	m_PipeStatus = SPipeStatus();
	m_Renderer.ClearGhostTextures(); //the next tool has other images
	if (bPoolEdited && eMode != EInteraction_PoolEdit)
	{
		CSplashGame::GetInstance()->ClosePoolBuildWindow();
		//it goes on with filling and setting it up. Not with an other tool, the window would be in its way
		if (eMode == EInteraction_Select && GetPool(m_nEditedPool)) CSplashGame::GetInstance()->OpenPoolWindow(m_nEditedPool);
	}
}

void CTiledMap::SetEditing(bool bEditing)
{
	m_bEditing = bEditing;
	SetInteractionMode(EInteraction_Select); //the tool can be one that isn't there in the other mode
}

void CTiledMap::SetLevelEditor(bool bOn)
{
	m_bLevelEditor = bOn;
	SetEditing(bOn);
}

double CTiledMap::GetPoolSizeRating(const CPool& Pool) const
{
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	const double fSize = pAsset ? Pool.GetTiles().size() * pAsset->GetAppeal() : 0;
	return g_fBestSizeRating * fSize / (fSize + g_fHalfPoolSize);
}

double CTiledMap::GetPoolPartRating(const CPool& Pool) const
{
	const CPoolAsset* pAsset = GetPoolAsset(Pool);
	if (!pAsset) return 0;
	bool bLadder = false, bStairs = false;
	for (const IntVec& vTile : Pool.GetTiles())
	{
		const SPoolTile* pTile = FindPoolTile(vTile, Pool.m_nHeight);
		if (!pTile) continue;
		bLadder |= pTile->m_nLadders != 0;
		bStairs |= pTile->m_nStairs >= 0;
	}
	return (bLadder ? pAsset->GetLadder().m_fRating : 0) + (bStairs ? pAsset->GetStairs().m_fRating : 0);
}

double CTiledMap::GetPoolSceneryRating(const CPool& Pool) const
{
	//it can't save a bad pool, so it is only a part of the other rating
	const double fScenery = Pool.m_fScenery;
	const double fPart = fScenery >= 0 ? fScenery / (fScenery + g_fHalfScenery) : (std::max)(fScenery / g_fHalfScenery, -1.0);
	return GetPoolSizeRating(Pool) * g_fBestScenery * fPart;
}

double CTiledMap::GetScenery(IntVec vPos) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return 0;
	double fScenery = 0;
	for (const SPlacedObject& Object : m_aObjects[vPos.y * m_vSize.x + vPos.x]) fScenery += Object.m_pAsset->GetScenery();
	return fScenery;
}

double CTiledMap::GetSceneryAround(IntVec vPos, int nDistance) const
{
	double fScenery = 0;
	for (int y = -nDistance; y <= nDistance; ++y)
	{
		for (int x = -nDistance; x <= nDistance; ++x) fScenery += GetScenery(vPos + IntVec(x, y));
	}
	return fScenery;
}

double CTiledMap::CountPoolScenery(const CPool& Pool) const
{
	if (Pool.GetTiles().empty()) return 0;
	IntVec vMin = Pool.GetTiles()[0], vMax = vMin;
	for (const IntVec& vTile : Pool.GetTiles())
	{
		vMin = { (std::min)(vMin.x, vTile.x), (std::min)(vMin.y, vTile.y) };
		vMax = { (std::max)(vMax.x, vTile.x), (std::max)(vMax.y, vTile.y) };
	}
	vMin = vMin - IntVec(g_nSceneryDistance, g_nSceneryDistance);
	const IntVec vSize = vMax - vMin + IntVec(g_nSceneryDistance + 1, g_nSceneryDistance + 1);

	//the tiles that are near enough to any of its tiles, each only once. Its own tiles count too, a pump can be on an island
	std::vector<uint8_t> aNear(vSize.x * vSize.y, 0);
	for (const IntVec& vTile : Pool.GetTiles())
	{
		for (int y = -g_nSceneryDistance; y <= g_nSceneryDistance; ++y)
		{
			for (int x = -g_nSceneryDistance; x <= g_nSceneryDistance; ++x)
			{
				const IntVec vNear = vTile + IntVec(x, y) - vMin;
				aNear[vNear.y * vSize.x + vNear.x] = 1;
			}
		}
	}
	double fScenery = 0;
	int nTiles = -(int)Pool.GetTiles().size(); //only the ones around it
	for (int y = 0; y < vSize.y; ++y)
	{
		for (int x = 0; x < vSize.x; ++x)
		{
			if (!aNear[y * vSize.x + x]) continue;
			++nTiles;
			fScenery += GetScenery(vMin + IntVec(x, y));
		}
	}
	return nTiles > 0 ? fScenery / nTiles : 0;
}

double CTiledMap::GetAppeal() const
{
	//the best pool of each kind counts, the next ones less and less
	std::vector<double> aRatings[CPool::Kind_Count];
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		if (pPool->GetState() == EPoolState::Filled) aRatings[CPool::GetKind(pPool->GetWater()->m_fTemperature)].push_back(GetPoolRating(*pPool));
	}
	double fAppeal = 0;
	for (std::vector<double>& aKind : aRatings)
	{
		std::sort(aKind.begin(), aKind.end(), std::greater<double>());
		double fPart = 1;
		for (double fRating : aKind)
		{
			fAppeal += fRating * fPart;
			fPart *= g_fNextPool;
		}
	}

	//the first service of each type counts, the next ones only a little
	std::set<const CAsset*> aServices;
	for (const auto& Item : m_Park.GetFacilities())
	{
		const bool bFirst = aServices.insert(Item.second.m_pAsset).second;
		fAppeal += Item.second.GetInfo().m_fAppeal * (bFirst ? 1 : g_fNextService);
	}

	return fAppeal + g_fBestSunAppeal * m_fSunAppeal / (m_fSunAppeal + g_fBestSunAppeal);
}

double CTiledMap::GetArrivalRate() const
{
	const double fAppeal = GetAppeal();
	return m_fGuestRate * fAppeal / (fAppeal + g_fHalfAppeal) * m_Park.GetWeatherAppeal() * m_Park.GetPopularity();
}

void CTiledMap::UpdateWalkMap()
{
	if (!m_WalkMap.IsChanged()) return;
	UpdateDestinations();
	m_WalkMap.Update();
	m_Guests.OnWalkMapChanged();
	m_Staff.OnWalkMapChanged();
	if (m_nWalkView != 0) UpdateRegionView();
}

void CTiledMap::RemoveFacility(IntVec vTile)
{
	const SFacility* pFacility = m_Park.FindFacilityAt(vTile);
	if (!pFacility) return;
	m_WalkMap.RemoveDestination(pFacility->m_nDestination);
	m_Renderer.RemoveSprites(vTile, STileSpriteData::Object, "showerwater");
	m_Renderer.RemoveSprites(vTile, STileSpriteData::Object, "trashcanfull");
	const int nID = pFacility->m_nID;
	const bool bOpen = pFacility->GetInfo().m_eType == EFacilityType::Shower || pFacility->GetInfo().m_bDoor;
	CSplashGame::GetInstance()->DeleteFacilityWindow(nID);
	m_Park.RemoveFacility(nID);
	if (bOpen) UpdateRoadsAround(vTile); //they get their border back
}

void CTiledMap::UpdateMachines()
{
	for (auto& Item : m_Park.GetMachines())
	{
		SMachine& Machine = Item.second;
		if (Machine.m_bBroken == Machine.m_bShownBroken) continue;
		Machine.m_bShownBroken = Machine.m_bBroken;
		if (!Machine.m_bBroken)
		{
			m_Renderer.RemoveSprites(Machine.m_vTile, STileSpriteData::Object, "broken");
			continue;
		}
		//over the machine, clicking on it is like clicking on the machine
		std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(CTexture::GetTexture("broken"));
		pSprite->SetSize({ 64,72 });
		SSpriteData Sprite(pSprite, Machine.m_nLevel * 16 + 40);
		Sprite.m_nSortHeight = Machine.m_nLevel * 16;
		Sprite.m_sData = "broken";
		m_Renderer.AddSprite(Machine.m_vTile, STileSpriteData::Object, Sprite);
	}
}

void CTiledMap::UpdateTrashCans()
{
	for (auto& Item : m_Park.GetFacilities())
	{
		SFacility& Facility = Item.second;
		if (!Facility.IsTrashCan() || Facility.IsFull() == Facility.m_bShownFull) continue;
		Facility.m_bShownFull = Facility.IsFull();
		if (!Facility.m_bShownFull)
		{
			m_Renderer.RemoveSprites(Facility.m_vTile, STileSpriteData::Object, "trashcanfull");
			continue;
		}
		const CAsset* pAsset = CDataStore::GetInstance().Get<CAsset>("trashcanfull");
		if (!pAsset) continue;
		SSpriteData Sprite = pAsset->GetSpriteData();
		Sprite.m_nHeight += Facility.m_nLevel * 16;
		Sprite.m_nSortHeight = Facility.m_nLevel * 16;
		Sprite.m_nRotation = Facility.m_nRotation;
		Sprite.m_nSide = (int8_t)Facility.m_nRotation;
		Sprite.m_sData = "trashcanfull";
		m_Renderer.AddSprite(Facility.m_vTile, STileSpriteData::Object, Sprite);
	}
}

void CTiledMap::UpdateShowers()
{
	for (auto& Item : m_Park.GetFacilities())
	{
		SFacility& Facility = Item.second;
		if (Facility.GetInfo().m_eType != EFacilityType::Shower) continue;
		const bool bRunning = Facility.m_nInside > 0;
		if (bRunning == Facility.m_bShownRunning) continue;
		Facility.m_bShownRunning = bRunning;
		if (!bRunning)
		{
			m_Renderer.RemoveSprites(Facility.m_vTile, STileSpriteData::Object, "showerwater");
			continue;
		}
		std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(CTexture::GetTexture("showerwater"));
		pSprite->SetSize({ 64,72 });
		SSpriteData Sprite(pSprite, Facility.m_nLevel * 16 + 40);
		Sprite.m_nSortHeight = Facility.m_nLevel * 16;
		Sprite.m_sData = "showerwater";
		m_Renderer.AddSprite(Facility.m_vTile, STileSpriteData::Object, Sprite);
	}
}

void CTiledMap::UpdateDestinations()
{
	std::vector<std::pair<IntVec, int>> aPlaces;

	//An entrance is on the path itself, like the things at its side. The others are used from every path next to them that gets there on their level, without a railing between them. If it has a door, only from there
	for (auto& Item : m_Park.GetFacilities())
	{
		SFacility& Facility = Item.second;
		if (Facility.m_nDestination < 0) Facility.m_nDestination = m_WalkMap.AddDestination(EDestinationType::Facility, Facility.m_nID, Facility.m_sName);
		aPlaces.clear();
		const int nLevel = Facility.m_nLevel;
		if (Facility.GetInfo().IsOnPath())
		{
			aPlaces.push_back({ Facility.m_vTile, nLevel });
		}
		else
		{
			for (int i = 0; i < 4; ++i)
			{
				if (Facility.GetInfo().m_bDoor && i != Facility.m_nRotation) continue;
				const IntVec vNext = Facility.m_vTile + g_aWalkDirections[i];
				const SRoad* pRoad = FindRoad(vNext, (i + 2) % 4, nLevel);
				if (!pRoad || IsWayClosed(Facility.m_vTile, i, nLevel, nLevel)) continue;
				aPlaces.push_back({ vNext, pRoad->m_nHeight });
			}
		}
		m_WalkMap.SetDestinationPlaces(Facility.m_nDestination, aPlaces);
	}

	//The machines are repaired from the paths next to them. If there is none, from the nearest ones: the pump can be on an island in the pool
	const int nMaxReach = 3;
	for (auto& Item : m_Park.GetMachines())
	{
		SMachine& Machine = Item.second;
		if (Machine.m_nDestination < 0) Machine.m_nDestination = m_WalkMap.AddDestination(EDestinationType::Machine, Machine.m_nID, "the " + Machine.GetName());
		aPlaces.clear();
		for (int nReach = 1; nReach <= nMaxReach && aPlaces.empty(); ++nReach)
		{
			for (int y = -nReach; y <= nReach; ++y)
			{
				for (int x = -nReach; x <= nReach; ++x)
				{
					const IntVec vPlace = Machine.m_vTile + IntVec(x, y);
					if (std::abs(x) + std::abs(y) != nReach || vPlace.x < 0 || vPlace.x >= m_vSize.x || vPlace.y < 0 || vPlace.y >= m_vSize.y) continue;
					if (HasFlatRoad(vPlace, Machine.m_nLevel)) aPlaces.push_back({ vPlace, Machine.m_nLevel });
				}
			}
		}
		m_WalkMap.SetDestinationPlaces(Machine.m_nDestination, aPlaces);
	}

	//the paths along the pools, when there is water in them
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		if (pPool->m_nDestination < 0) pPool->m_nDestination = m_WalkMap.AddDestination(EDestinationType::Pool, pPool->GetID(), pPool->GetName());
		aPlaces.clear();
		std::vector<uint8_t> aCosts; //the guests can go in anywhere, but they like the ladders and stairs more
		if (pPool->GetState() == EPoolState::Filled)
		{
			for (const IntVec& vTile : pPool->GetTiles())
			{
				const SPoolTile* pTile = FindPoolTile(vTile, pPool->m_nHeight);
				for (int i = 0; i < 4 && pTile; ++i)
				{
					const SRoad* pRoad = pTile->IsConnected(i) ? nullptr : FindRoadNextToPool(vTile, *pTile, i);
					if (!pRoad) continue;
					aPlaces.push_back({ vTile + g_aWalkDirections[i], pRoad->m_nHeight });
					aCosts.push_back(pTile->HasEntry(i) ? 0 : s_nPlainEdgeCost);
				}
			}
		}
		m_WalkMap.SetDestinationPlaces(pPool->m_nDestination, aPlaces, aCosts);
	}

	if (m_nSunDestination < 0) m_nSunDestination = m_WalkMap.AddDestination(EDestinationType::SunArea, 0, "the sunbathing area");
	aPlaces.clear();
	m_fSunAppeal = 0;
	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x)
		{
			for (const SRoad& Road : GetRoads({ x,y }))
			{
				const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
				if (pAsset) m_fSunAppeal += pAsset->GetAppeal();
				if (IsSunbathingRoad(Road, { x,y })) aPlaces.push_back({ { x,y }, Road.m_nHeight });
			}
		}
	}
	m_WalkMap.SetDestinationPlaces(m_nSunDestination, aPlaces);
}

void CTiledMap::CycleWalkView()
{
	m_nWalkView = (m_nWalkView + 1) % (2 + (int)m_WalkMap.GetDestinations().size());
	UpdateRegionView();
}

void CTiledMap::UpdateRegionView()
{
	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x) m_Renderer.RemoveSprites({ x,y }, STileSpriteData::Ground, "regions");
	}
	const CTileAsset* pSelector = m_SelectorType.Get();
	if (m_nWalkView == 0 || !pSelector) return;

	//the shape of a surface, like a tile
	auto GetShape = [&](IntVec vPos, const SWalkSurface& Surface)
	{
		STileData Shape = m_aTiles[vPos.y * m_vSize.x + vPos.x];
		for (int i = 0; i < 4; ++i) Shape.m_aHeights[i] = Surface.m_nLevel + (Surface.m_nSlope >= 0 && (i == Surface.m_nSlope || i == (Surface.m_nSlope + 1) % 4) ? 1 : 0);
		UpdateTileHeight(Shape);
		return Shape;
	};

	//neighbouring chunks get different colors
	static const Color s_aColors[8] = { { 255,80,80,255 },{ 80,200,255,255 },{ 255,220,60,255 },{ 160,90,255,255 },
		{ 80,255,120,255 },{ 255,140,30,255 },{ 255,90,220,255 },{ 30,120,255,255 } };
	//or the distance field: from yellow to blue by the distance
	const std::vector<uint16_t>* pField = m_nWalkView >= 2 && m_nWalkView - 2 < (int)m_WalkMap.GetDestinations().size() ? &m_WalkMap.GetDestinations()[m_nWalkView - 2].m_aDistance : nullptr;
	int nMax = 1;
	if (pField)
	{
		for (uint16_t nDistance : *pField)
		{
			if (nDistance != 0xFFFF) nMax = (std::max)(nMax, (int)nDistance);
		}
	}
	for (const std::pair<IntVec, int>& Place : m_WalkMap.GetPlaces())
	{
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(Place.first, Place.second);
		Color SurfaceColor;
		if (pField)
		{
			const int nIndex = m_WalkMap.GetSurfaceIndex(Place.first, Place.second);
			const int nDistance = nIndex >= 0 && nIndex < (int)pField->size() ? (*pField)[nIndex] : 0xFFFF;
			if (nDistance == 0xFFFF) continue;
			const float t = (float)nDistance / nMax;
			SurfaceColor = nDistance == 0 ? Color{ 255,255,255,255 } : Color{ (uint8_t)(255 - 215 * t), (uint8_t)(230 - 150 * t), (uint8_t)(60 + 195 * t), 255 };
		}
		else
		{
			const IntVec vChunk = { Place.first.x / s_nWalkChunkSize, Place.first.y / s_nWalkChunkSize };
			SurfaceColor = s_aColors[(pSurface->m_nRegion * 3 + vChunk.x + vChunk.y * 2) % 8];
		}
		SSpriteData Sprite = GetGroundSprite(*pSelector, GetShape(Place.first, *pSurface));
		if (Sprite.m_aSprites.empty()) continue;
		Sprite.m_Color = SurfaceColor;
		Sprite.m_nSortHeight = pSurface->m_nLevel * 16;
		Sprite.m_sData = "regions";
		m_Renderer.AddSprite(Place.first, STileSpriteData::Ground, Sprite);
	}

	//the portals: the edges of their tiles on side A, white
	if (pField) return;
	for (const SPortal& Portal : m_WalkMap.GetPortals())
	{
		for (int k = 0; k < Portal.m_nLength; ++k)
		{
			const IntVec vPos = Portal.m_vTile + (Portal.m_nEdge == 1 ? IntVec(0, k) : IntVec(k, 0));
			const int nChunk = m_WalkMap.GetChunkIndex(vPos);
			const SWalkChunk& Chunk = m_WalkMap.GetChunks()[nChunk];
			const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
			for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
			{
				const SWalkSurface& Surface = Chunk.m_aSurfaces[n];
				if (nChunk * 256 + Surface.m_nRegion != Portal.m_nRegionA || !Surface.HasLink(Portal.m_nEdge)) continue;
				const STileData Shape = GetShape(vPos, Surface);
				std::vector<std::shared_ptr<CImageSprite>> aSprites;
				for (int r = 0; r < 4; ++r)
				{
					const SEdgeView View = GetEdgeView(Shape, Portal.m_nEdge, r);
					const std::string sShape = View.m_nSlope == 0 ? "_level" : View.m_nSlope > 0 ? "_leftup" : "_rightup";
					std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
					pSprite->SetTexture(CTexture::GetTexture("selector_edge" + std::to_string(View.m_nSide) + sShape));
					pSprite->SetSize({ 64,64 });
					aSprites.push_back(pSprite);
				}
				const int nLower = (std::min)(Shape.m_aHeights[Portal.m_nEdge], Shape.m_aHeights[(Portal.m_nEdge + 1) % 4]);
				SSpriteData Sprite(aSprites, nLower * 16 + 16);
				Sprite.m_nSortHeight = Surface.m_nLevel * 16;
				Sprite.m_sData = "regions";
				m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
			}
		}
	}
}
