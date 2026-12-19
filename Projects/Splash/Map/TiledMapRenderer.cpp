#include "TiledMapRenderer.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include "SplashGame.h"
#include "Assets/Asset.h"
#include "Assets/TileAsset.h"
#include "Assets/CliffAsset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/RoadAsset.h"
#include "Assets/PoolAsset.h"

namespace
{
	std::vector<STileSpriteData::ETileSpriteSlot> g_aSlotRenderOrder[4] =
	{
		{ STileSpriteData::Cliff3, STileSpriteData::Cliff0, STileSpriteData::Cliff2, STileSpriteData::Cliff1, STileSpriteData::Ground, STileSpriteData::Side3, STileSpriteData::Side0, STileSpriteData::SmallObject0, STileSpriteData::SmallObject3, STileSpriteData::Object, STileSpriteData::SmallObject1, STileSpriteData::SmallObject2, STileSpriteData::Side2, STileSpriteData::Side1 },
		{ STileSpriteData::Cliff2, STileSpriteData::Cliff3, STileSpriteData::Cliff1, STileSpriteData::Cliff0, STileSpriteData::Ground, STileSpriteData::Side2, STileSpriteData::Side3, STileSpriteData::SmallObject3, STileSpriteData::SmallObject2, STileSpriteData::Object, STileSpriteData::SmallObject0, STileSpriteData::SmallObject1, STileSpriteData::Side1, STileSpriteData::Side0 },
		{ STileSpriteData::Cliff1, STileSpriteData::Cliff2, STileSpriteData::Cliff0, STileSpriteData::Cliff3, STileSpriteData::Ground, STileSpriteData::Side1, STileSpriteData::Side2, STileSpriteData::SmallObject2, STileSpriteData::SmallObject1, STileSpriteData::Object, STileSpriteData::SmallObject3, STileSpriteData::SmallObject0, STileSpriteData::Side0, STileSpriteData::Side3 },
		{ STileSpriteData::Cliff0, STileSpriteData::Cliff1, STileSpriteData::Cliff3, STileSpriteData::Cliff2, STileSpriteData::Ground, STileSpriteData::Side0, STileSpriteData::Side1, STileSpriteData::SmallObject1, STileSpriteData::SmallObject0, STileSpriteData::Object, STileSpriteData::SmallObject2, STileSpriteData::SmallObject3, STileSpriteData::Side3, STileSpriteData::Side2 }
	};
}


void CTiledMapRenderer::SetSize(IntVec vSize)
{
	m_vSize = vSize;
	m_aTiles.resize(vSize.x * vSize.y);
}

namespace
{
	const int g_nMinZoom = -2;
	const int g_nMaxZoom = 1;
}

IntVec CTiledMapRenderer::GetViewSize(int nZoom) const
{
	const IntVec vSize = m_Rect.GetSize();
	if (nZoom < 0) return{ vSize.x << -nZoom, vSize.y << -nZoom };
	const int nRound = (1 << nZoom) - 1; //the pixels at the edge can be cut
	return{ (vSize.x + nRound) >> nZoom, (vSize.y + nRound) >> nZoom };
}

IntVec CTiledMapRenderer::ScreenToView(IntVec vScreenPos) const
{
	if (m_nZoom < 0)
	{
		const int nHalf = (1 << -m_nZoom) / 2; //the middle of the pixel on the screen
		return{ (vScreenPos.x << -m_nZoom) + nHalf, (vScreenPos.y << -m_nZoom) + nHalf };
	}
	return{ vScreenPos.x >> m_nZoom, vScreenPos.y >> m_nZoom };
}

void CTiledMapRenderer::SetZoom(int nZoom, IntVec vFixedPos)
{
	nZoom = (std::max)(g_nMinZoom, (std::min)(nZoom, g_nMaxZoom));
	const IntVec vNewSize = GetViewSize(nZoom);
	if (nZoom < 0 && (std::max)(vNewSize.x, vNewSize.y) > CRenderTarget::GetMaxSize()) return;

	//how far the point is from the middle of the view, where the camera is
	const IntVec vOld = ScreenToView(vFixedPos) - GetViewSize() / 2;
	m_nZoom = nZoom;
	const IntVec vNew = ScreenToView(vFixedPos) - GetViewSize() / 2;

	//the camera has to move by the difference
	m_vCameraPos += ViewToCamera(vOld - vNew);
}

IntVec CTiledMapRenderer::ViewToCamera(IntVec vPos) const
{
	const double fA = vPos.x / 2.0;
	const double fB = vPos.y;
	double fX = 0, fY = 0;
	switch (m_nRotation)
	{
	case 0: fX = fB + fA; fY = fB - fA; break;
	case 1: fX = fB - fA; fY = -fB - fA; break;
	case 2: fX = -fB - fA; fY = fA - fB; break;
	case 3: fX = fA - fB; fY = fA + fB; break;
	}
	return{ (int)std::round(fX / 2), (int)std::round(fY / 2) };
}

IntRect CTiledMapRenderer::GetTileBounds(const std::vector<IntVec>& aTiles, int nLevel) const
{
	if (aTiles.empty()) return IntRect();

	IntVec vMin = { INT_MAX,INT_MAX }, vMax = { INT_MIN,INT_MIN };
	for (const IntVec& vTile : aTiles)
	{
		const IntVec vPos = GetTileScreenCoordPixel(vTile * nTilePixels, m_nRotation) - IntVec(0, nLevel * 16);
		vMin = { (std::min)(vMin.x, vPos.x), (std::min)(vMin.y, vPos.y) };
		vMax = { (std::max)(vMax.x, vPos.x + 64), (std::max)(vMax.y, vPos.y + 32) };
	}
	return IntRect(vMin.x, vMin.y, vMax.x - vMin.x, vMax.y - vMin.y);
}

void CTiledMapRenderer::LookAt(const std::vector<IntVec>& aTiles, int nLevel)
{
	if (aTiles.empty()) return;
	const IntRect Bounds = GetTileBounds(aTiles, nLevel);
	m_vCameraPos = ViewToCamera(Bounds.GetUpperLeft() + Bounds.GetSize() / 2);
}

void CTiledMapRenderer::RenderPreview(CRenderTarget& Target, IntVec vSize, const std::vector<IntVec>& aTiles, int nLevel)
{
	const IntRect Bounds = GetTileBounds(aTiles, nLevel);
	const int nMargin = 8; //around the tiles, on every side

	//the same steps as the zoom of the main view. If they don't fit even in the last one, the middle is visible
	int nShift = 0;
	while (nShift < -g_nMinZoom && ((vSize.x << nShift) < Bounds.GetSize().x + 2 * nMargin || (vSize.y << nShift) < Bounds.GetSize().y + 2 * nMargin)) ++nShift;
	const IntVec vViewSize = { vSize.x << nShift, vSize.y << nShift };

	SMapView View;
	View.m_nRotation = m_nRotation;
	View.m_vOrigin = vViewSize / 2 - (Bounds.GetUpperLeft() + Bounds.GetSize() / 2);

	if (Target.Begin(vViewSize, true))
	{
		RenderTiles(CSpriteRenderLayer(IntRect(0, 0, vViewSize.x, vViewSize.y)), View, true);
		Target.End();
	}
}

void CTiledMapRenderer::Render()
{
	if (!m_bVisible) return;

	//the window can become too large for the zoom
	while (m_nZoom < 0 && (std::max)(GetViewSize().x, GetViewSize().y) > CRenderTarget::GetMaxSize()) ++m_nZoom;

	const IntVec vViewSize = GetViewSize();
	SMapView View;
	View.m_vOrigin = GetTileRenderPos({ 0,0 });
	View.m_nRotation = m_nRotation;
	if (m_nZoom == 0 || !m_ZoomTarget.Begin(vViewSize, m_nZoom < 0))
	{
		m_nZoom = 0;
		View.m_vOrigin = GetTileRenderPos({ 0,0 });
		RenderTiles(*this, View, false);
		return;
	}

	RenderTiles(CSpriteRenderLayer(IntRect(0, 0, vViewSize.x, vViewSize.y)), View, false);
	m_ZoomTarget.End();

	const IntVec vPos = m_Rect.GetUpperLeft();
	const IntVec vSize = m_nZoom > 0 ? IntVec(vViewSize.x << m_nZoom, vViewSize.y << m_nZoom) : m_Rect.GetSize();
	m_ZoomTarget.Draw(IntRect(vPos.x, vPos.y, vSize.x, vSize.y));
}

//Layer: its rectangle is the visible part of the view
void CTiledMapRenderer::RenderTiles(const CRenderLayer& Layer, const SMapView& View, bool bPreview)
{
	const int nRotation = View.m_nRotation;
	//IntVec vRenderSize = { 4,4 }; //todo

	int nFromX, nFromY, nToX, nToY, nIncX, nIncY;
	switch (nRotation)
	{
	case 0:
		nFromX = 0;
		nToX = m_vSize.x;
		nIncX = 1;
		nFromY = 0;
		nToY = m_vSize.y;
		nIncY = 1;
		break;
	case 1:
		nFromX = 0;
		nToX = m_vSize.x;
		nIncX = 1;
		nFromY = m_vSize.y-1;
		nToY = -1;
		nIncY = -1;
		break;
	case 2:
		nFromX = m_vSize.x - 1;
		nToX = -1;
		nIncX = -1;
		nFromY = m_vSize.y-1;
		nToY = -1;
		nIncY = -1;
		break;
	case 3:
		nFromX = m_vSize.x - 1;
		nToX = -1;
		nIncX = -1;
		nFromY = 0;
		nToY = m_vSize.y;
		nIncY = 1;
		break;	
	}

	if (!bPreview) m_aSpritesUnderCursor.clear();

	for (int y = nFromY; y != nToY; y += nIncY)
	{
		for (int x = nFromX; x != nToX; x += nIncX)
		{
			//most of the map is outside of a small view
			const IntVec vTilePos = GetTileScreenCoordPixel(IntVec(x, y) * nTilePixels, nRotation) + View.m_vOrigin;
			if (vTilePos.x < -192 || vTilePos.x > Layer.GetRect().GetBottomRight().x + 128) continue;

			STileSpriteData& Tile = m_aTiles[y*m_vSize.x + x];

			//The tile is drawn in layers from the bottom up. Every height in the Ground slot (land, water, road) starts a new one:
			//first that surface, then the things in the other slots that are below the next surface.
			const std::vector<SSpriteData>& aGround = Tile.m_aSprites[STileSpriteData::Ground]; //sorted by AddSprite
			size_t nSurface = 0;
			int nFrom = INT_MIN, nTo = INT_MIN;
			while (nTo != INT_MAX)
			{
				nFrom = nTo;
				const size_t nFirst = nSurface;
				while (nSurface < aGround.size() && aGround[nSurface].m_nSortHeight == aGround[nFirst].m_nSortHeight) ++nSurface;
				nTo = nSurface < aGround.size() ? aGround[nSurface].m_nSortHeight : INT_MAX;

				for (unsigned int slot = 0; slot < g_aSlotRenderOrder[nRotation].size(); ++slot)
				{
					std::vector<SSpriteData>& aTiles = Tile.m_aSprites[g_aSlotRenderOrder[nRotation][slot]];
					for (unsigned int i = 0; i < aTiles.size(); ++i)
					{
						if (aTiles[i].m_nSortHeight < nFrom || aTiles[i].m_nSortHeight >= nTo) continue;

						if (bPreview && aTiles[i].m_sData == "selector") continue;

						Vec vRenderPos = vTilePos;
						vRenderPos.y -= aTiles[i].m_nHeight;
						std::shared_ptr<CImageSprite> pSprite = aTiles[i].m_aSprites[(nRotation + aTiles[i].m_nRotation) % (aTiles[i].m_aSprites.size())];

						//small objects stand in the middle of their quarter: the sprite is centered there, its height is measured from there
						const int nSlot = g_aSlotRenderOrder[nRotation][slot];
						if (nSlot >= STileSpriteData::SmallObject0 && nSlot <= STileSpriteData::SmallObject3)
						{
							static const IntVec s_aQuarters[4] = { { 32,8 },{ 48,16 },{ 32,24 },{ 16,16 } }; //back, right, front, left on the screen
							const IntVec vQuarter = s_aQuarters[(nSlot - STileSpriteData::SmallObject0 + nRotation) % 4];
							vRenderPos.x += vQuarter.x - (int)pSprite->GetSize().x / 2;
							vRenderPos.y += vQuarter.y;
						}

						//railings stand on the edge, inside of the tile
						if (nSlot >= STileSpriteData::Side0 && nSlot <= STileSpriteData::Side3)
						{
							static const IntVec s_aEdges[4] = { { 32,0 },{ 32,15 },{ 0,15 },{ 0,0 } }; //back right, front right, front left, back left
							const IntVec vEdge = s_aEdges[(nSlot - STileSpriteData::Side0 + nRotation) % 4];
							vRenderPos.x += vEdge.x;
							vRenderPos.y += vEdge.y;
						}

						pSprite->SetColor(aTiles[i].m_Color); //always set: the sprite objects are shared between the tiles
						pSprite->Render(Layer, vRenderPos);
						vRenderPos += pSprite->GetPos(); //Render adds it too

						IntRect Rect;
						Rect.SetPos(vRenderPos);
						Rect.SetSize(pSprite->GetSize());
						IntVec vMousePos = ScreenToView(Input::GetMousePos());
						if (!bPreview && Rect.IsInside(vMousePos))
						{
							SSpriteBinding Binding;
							Binding.m_vPos = { x,y };
							Binding.m_pSprite = pSprite;
							Binding.m_vClickCoord = vMousePos - vRenderPos;
							m_aSpritesUnderCursor.push_back(Binding);
						}
					
					}
				}
			}

			
		}
	}

}

void CTiledMapRenderer::HandleEvents()
{
}

void CTiledMapRenderer::AddSprite(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData Sprite)
{
	std::vector<SSpriteData>& aSprites = GetTileData(vTile).m_aSprites[eSlot];
	auto itPos = std::upper_bound(aSprites.begin(), aSprites.end(), Sprite.m_nSortHeight,
		[](int nHeight, const SSpriteData& Other) { return nHeight < Other.m_nSortHeight; });
	aSprites.insert(itPos, Sprite);
}

void CTiledMapRenderer::RemoveSprites(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, const std::string& sData)
{
	std::vector<SSpriteData>& aSprites = GetTileData(vTile).m_aSprites[eSlot];
	aSprites.erase(std::remove_if(aSprites.begin(), aSprites.end(),
		[&](const SSpriteData& Sprite) { return Sprite.m_sData == sData; }), aSprites.end());
}

STileSpriteData& CTiledMapRenderer::GetTileData(IntVec vPos)
{
	return m_aTiles[vPos.y * m_vSize.x + vPos.x];
}
#include <Windows.h>

void CTiledMapRenderer::Update()
{
	//if (Input::GetKey(MOUSE_RIGHT).pressed)
	{
		ClearSelector();
		m_vTileUnderCursor = { -1,-1 };

		if (!CSplashGame::GetInstance()->IsCursorAboveGui() && m_aSpritesUnderCursor.size() > 0)
		{
			for (int i = m_aSpritesUnderCursor.size() - 1; i >= 0; --i)
			{
				bool bOk = false;

				std::shared_ptr<CImageSprite> pSprite = m_aSpritesUnderCursor[i].m_pSprite.lock();
				if (pSprite && pSprite->GetTexture())
				{
					std::shared_ptr<CTexture> pTex = pSprite->GetTexture().m_tex.lock();
					if (pTex)
					{
						Color c = pTex->GetPixel(m_aSpritesUnderCursor[i].m_vClickCoord + pSprite->GetFramePos());
						if (c.a > 0)
						{
							bOk = true;
						}
					}
					
				}
				if (bOk)
				{
					m_vTileUnderCursor = m_aSpritesUnderCursor[i].m_vPos;
					break;
				}
			}
			
		}
	}

	int nDir = -1;
	if (Input::GetKey(KEY_LEFT).active || Input::GetMousePos().x < 10)
	{
		nDir = 3;
	}
	if (Input::GetKey(KEY_RIGHT).active || Input::GetMousePos().x > GetRect().GetSize().x - 10)
	{
		nDir = 1;
	}
	if (Input::GetKey(KEY_UP).active || Input::GetMousePos().y < 10)
	{
		nDir = 2;
	}
	if (Input::GetKey(KEY_DOWN).active || Input::GetMousePos().y > GetRect().GetSize().y - 10)
	{
		nDir = 0;
	}

	if (nDir != -1)
	{
		int nNewDir = (nDir + m_nRotation) % 4;

		int nSignX, nSignY;
		switch (nNewDir)
		{
		case 0: nSignX = 1; nSignY = 1; break;
		case 1: nSignX = 1; nSignY = -1; break;
		case 2: nSignX = -1; nSignY = -1; break;
		case 3: nSignX = -1; nSignY = 1; break;
		}

		if (nDir == 0 || nDir == 2)
		{
			nSignX *= 2;
			nSignY *= 2;
		}

		m_vCameraPos.x += (int)(Time::frame * 100) * nSignX;
		m_vCameraPos.y += (int)(Time::frame * 100) * nSignY;
	}

	

	if (Input::GetKey(MOUSE_RIGHT).pressed)
	{
		m_nRotation = (m_nRotation + 1) % 4;
	}

	if (Input::GetMouseWheel() != 0 && !CSplashGame::GetInstance()->IsCursorAboveGui())
	{
		SetZoom(m_nZoom + (Input::GetMouseWheel() > 0 ? 1 : -1), Input::GetMousePos());
	}
}

void CTiledMapRenderer::ClearSelector()
{
	if (m_vSelectorPos != IntVec(-1, -1))
	{
		RemoveSprites(m_vSelectorPos, STileSpriteData::Ground, "selector");
	}
	m_vSelectorPos = { -1,-1 };
}

void CTiledMapRenderer::AddSelector(IntVec vTile, SSpriteData Sprite)
{
	assert(m_vSelectorPos == IntVec(-1, -1) || m_vSelectorPos == vTile);
	Sprite.m_sData = "selector";
	AddSprite(vTile, STileSpriteData::Ground, Sprite);
	m_vSelectorPos = vTile;
}

void CTiledMapRenderer::SetCamera(IntVec vPos, int nRotation)
{
	m_vCameraPos = vPos;
	m_nRotation = nRotation;
}

IntVec CTiledMapRenderer::GetTileScreenCoord(IntVec vPos) const
{
	IntVec vOut;
	switch (m_nRotation)
	{
	case 0:	return{ m_vTileSize.x * (+vPos.x -vPos.y), m_vTileSize.y * (+vPos.x +vPos.y) }; break;
	case 1:	return{ m_vTileSize.x * (-vPos.x -vPos.y), m_vTileSize.y * (+vPos.x -vPos.y) }; break;
	case 2:	return{ m_vTileSize.x * (-vPos.x +vPos.y), m_vTileSize.y * (-vPos.x -vPos.y) }; break;
	case 3:	return{ m_vTileSize.x * (+vPos.x +vPos.y), m_vTileSize.y * (-vPos.x +vPos.y) }; break;
	default:
		assert(0);
		return IntVec();
	}
}

IntVec CTiledMapRenderer::GetTileScreenCoordPixel(IntVec vPos, int nRotation) const
{
	switch (nRotation)
	{
	case 0:	return{ m_vTileSizePixel.x * (+vPos.x - vPos.y), m_vTileSizePixel.y * (+vPos.x + vPos.y) }; break;
	case 1:	return{ m_vTileSizePixel.x * (-vPos.x - vPos.y), m_vTileSizePixel.y * (+vPos.x - vPos.y) }; break;
	case 2:	return{ m_vTileSizePixel.x * (-vPos.x + vPos.y), m_vTileSizePixel.y * (-vPos.x - vPos.y) }; break;
	case 3:	return{ m_vTileSizePixel.x * (+vPos.x + vPos.y), m_vTileSizePixel.y * (-vPos.x + vPos.y) }; break;
	default:
		assert(0);
		return Vec();
	}
}

IntVec CTiledMapRenderer::GetTileRenderPos(IntVec vTile) const
{
	return GetTileScreenCoordPixel(IntVec(vTile.x * nTilePixels, vTile.y * nTilePixels) - m_vCameraPos, m_nRotation) + GetViewSize() / 2;
}

void CTiledMap::SetSize(IntVec vSize)
{
	m_vSize = vSize;
	m_aTiles.resize(m_vSize.x*m_vSize.y);
	m_aRoads.resize(m_vSize.x*m_vSize.y);
	m_aPoolTiles.resize(m_vSize.x*m_vSize.y);
	m_Renderer.SetSize(vSize);
}

STileData & CTiledMap::GetTileData(IntVec vPos)
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) throw(0);
	return m_aTiles[vPos.y * m_vSize.x + vPos.x];
}


#include <random>
void CTiledMap::InitTestMap()
{
	std::random_device r;
	std::default_random_engine e1(r());
	std::uniform_int_distribution<int> random_4(0, 3);

	IntVec vMapSize = { 20,20 };
	SetSize(vMapSize);
	m_aTileTypes = { TDataLink<CTileAsset>("grass"), TDataLink<CTileAsset>("sand") };
	m_aRoadTypes = { TDataLink<CRoadAsset>("path") };
	m_aPoolTypes = { TDataLink<CPoolAsset>("testpool") };
	m_CliffType.SetName("dirt");
	m_SelectorType.SetName("selector");

	for (int y = 0; y < vMapSize.y; ++y)
	{
		for (int x = 0; x < vMapSize.x; ++x)
		{
			STileData& Tile = GetTileData({ x,y });

			//a patch of sand around the hollow
			/*
			if (x >= 1 && x <= 7 && y >= 1 && y <= 7)
			{
				Tile.m_nTileType = 1;
			}
			*/

			int nHeight = 3;
			if (x <= 4 && x>=2 && y >= 2 && y<= 4)
			{
				Tile.m_nHeigth = 2;
				Tile.m_nWaterHeight = nHeight; //a lake in the hollow
				Tile.m_aHeights[0] = nHeight;
				Tile.m_aHeights[1] = nHeight;
				Tile.m_aHeights[2] = nHeight;
				Tile.m_aHeights[3] = nHeight;
			}
			else
			{
				Tile.m_nHeigth = nHeight;
				Tile.m_aHeights[0] = nHeight;
				Tile.m_aHeights[1] = nHeight;
				Tile.m_aHeights[2] = nHeight;
				Tile.m_aHeights[3] = nHeight;
			}
			

			if (x == 2)
			{
				if (y == 2)
				{
					Tile.m_aHeights[2] = 2;
					Tile.m_nHeigth = nHeight;
				}
				if (y == 3)
				{
					Tile.m_aHeights[1] = 2;
					Tile.m_aHeights[2] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[1] = 2;
					Tile.m_nHeigth = nHeight;
				}
			}
			if (x == 3)
			{
				if (y == 2)
				{
					Tile.m_aHeights[2] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 3)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[1] = 2;
					Tile.m_aHeights[2] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[1] = 2;
				}
			}
			if (x == 4)
			{
				if (y == 2)
				{
					Tile.m_aHeights[3] = 2;
					Tile.m_nHeigth = nHeight;
				}
				if (y == 3)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_nHeigth = nHeight;
				}
			}

			
			/*
			if (random_4(e1) == 0)
			{
				std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
				pSprite->SetTexture(CTexture::GetTexture("resources/tree.png"));
				pSprite->SetSize({ 64,64 });
				m_Renderer.AddSprite({ x,y }, STileSpriteData::Object, { pSprite, 32 + nHeight * 16, random_4(e1) });
			}
			*/
			/*
			else if (random_4(e1) == 0)
			{
				std::vector<std::shared_ptr<CSprite>> aSprites;
				for (int i = 0; i < 4; ++i)
				{
					std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
					pSprite->SetTexture(CTexture::GetTexture(std::string("box") + std::to_string(i)));
					pSprite->SetSize({ 64,64 });
					aSprites.push_back(pSprite);
				}
				m_Renderer.AddSprite({ x,y }, STileSpriteData::Object, { aSprites, 32 + nHeight * 16, random_4(e1) });
			}

			if (random_4(e1) == 0)
			{
				std::vector<std::shared_ptr<CSprite>> aSprites;
				for (int i = 0; i < 4; ++i)
				{
					std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
					pSprite->SetTexture(CTexture::GetTexture(std::string("fence") + std::to_string(i)));
					pSprite->SetSize({ 64,48 });
					aSprites.push_back(pSprite);
				}
				int nSide = random_4(e1);
				m_Renderer.AddSprite({ x,y }, (STileSpriteData::ETileSpriteSlot) ((int)STileSpriteData::Side0 + nSide), { aSprites, 16 + nHeight * 16, nSide });
			}
			*/
		}
	}

	for (int y = 0; y < vMapSize.y; ++y)
	{
		for (int x = 0; x < vMapSize.x; ++x)
		{
			UpdateTerrainSprites({ x,y });
		}
	}

	//a pool with an island and some corners, X: shallow, O: deep
	{
		const std::vector<std::string> aPool = {
			"XXXOOO",
			"XXXOOO",
			"XX.XOO",
			"XXXX..",
			"..X..."
		};
		CPool& Pool = CreatePool(0);
		for (int y = 0; y < (int)aPool.size(); ++y)
		{
			for (int x = 0; x < (int)aPool[y].size(); ++x)
			{
				if (aPool[y][x] != '.') AddPoolTile(Pool, { x + 6, y + 1 }, aPool[y][x] == 'O' ? 1 : 0);
			}
		}
		Pool.FillAtOnce(GetPoolCapacity(Pool));
	}

	//a road in the shape of an 8, it crosses itself with a bridge
	{
		const int nGround = 3;
		const int nFrom = 6, nMiddle = 11, nTo = 16;

		auto AddTestRoad = [this](IntVec vPos, int nHeight, int nSlope = -1)
		{
			SRoad Road;
			Road.m_nHeight = nHeight;
			Road.m_nSlope = nSlope;
			AddRoad(Road, vPos);
		};

		//everything on the ground: the two loops, and the way under the bridge
		for (int i = nFrom; i <= nMiddle; ++i)
		{
			AddTestRoad({ i,nFrom }, nGround);
			AddTestRoad({ nFrom,i }, nGround);
		}
		for (int i = nMiddle; i <= nTo; ++i)
		{
			AddTestRoad({ i,nTo }, nGround);
			AddTestRoad({ nTo,i }, nGround);
		}
		for (int y = nFrom; y <= nTo; ++y)
		{
			AddTestRoad({ nMiddle,y }, nGround);
		}

		//the bridge: three levels up, three flat tiles, and down again
		for (int i = 0; i < 3; ++i)
		{
			AddTestRoad({ nFrom + 1 + i,nMiddle }, nGround + i, 1);
			AddTestRoad({ nMiddle - 1 + i,nMiddle }, nGround + 3);
			AddTestRoad({ nTo - 1 - i,nMiddle }, nGround + i, 3);
		}
	}
	

	
}


int CTiledMap::GetHeight(IntVec vPos)
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return 0;
	return m_aTiles[vPos.y * m_vSize.x + vPos.x].m_nHeigth;
}

int CTiledMap::GetMiddleHeight(IntVec vPos)
{
	const int* aHeights = GetTileData(vPos).m_aHeights;

	//the middle is always on the fold of the tile, same folding as in GetTerrainHit
	if (aHeights[1] == aHeights[3] && (aHeights[0] != aHeights[2] || aHeights[1] <= aHeights[0]))
	{
		return aHeights[1] * 16;
	}
	return (aHeights[0] + aHeights[2]) * 8;
}

int CTiledMap::GetQuarterHeight(IntVec vPos, int nCorner)
{
	const int* aHeights = GetTileData(vPos).m_aHeights;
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

STerrainHit CTiledMap::GetTerrainHit(IntVec vScreenPos, bool bWater) const
{
	vScreenPos = m_Renderer.ScreenToView(vScreenPos); //everything below is in the view
	const int nRotation = m_Renderer.GetRotation();
	const IntVec vOrigin = m_Renderer.GetTileRenderPos({ 0,0 });

	auto IsOnMap = [this](IntVec vTile) { return vTile.x >= 0 && vTile.x < m_vSize.x && vTile.y >= 0 && vTile.y < m_vSize.y; };

	//a and b are the tile coordinates as seen in the view: a grows to the lower right, b to the lower left
	auto ViewToTile = [nRotation](int a, int b) -> IntVec
	{
		switch (nRotation)
		{
		case 1:  return { b,-a };
		case 2:  return { -a,-b };
		case 3:  return { -b,a };
		default: return { a,b };
		}
	};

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

void CTiledMap::UpdateSelector(IntVec vTile, ESelector eType, int nPart)
{
	m_Renderer.ClearSelector();
	if (vTile == IntVec(-1, -1)) return;

	//the images are white
	const Color BrightColor = { 230,230,230,255 };
	const Color DarkColor = { 140,140,140,255 };

	const STileData& Data = GetTileData(vTile);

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

void CTiledMap::MoveWater(IntVec vPos, int nDirection)
{
	const STileData& Start = GetTileData(vPos);
	const bool bStartWet = GetWaterShape(Start) != Water_Dry;
	if (!bStartWet && nDirection < 0) return;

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

		//land that was raised out of this water: it keeps the level for the case when it is lowered again, but the water can't cross it
		auto IsIsland = [&](const STileData& Tile)
		{
			return nOldLevel > 0 && Tile.m_nWaterHeight == nOldLevel
				&& *std::min_element(Tile.m_aHeights, Tile.m_aHeights + 4) >= nFillLevel;
		};
		const bool bFromIsland = IsIsland(Data);

		for (int i = 0; i < 4; ++i)
		{
			static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //same sides as the cliffs
			const IntVec vNeighbour = { vTile.x + s_aDirections[i].x, vTile.y + s_aDirections[i].y };
			if (vNeighbour.x < 0 || vNeighbour.x >= m_vSize.x || vNeighbour.y < 0 || vNeighbour.y >= m_vSize.y) continue;
			const int nIndex = vNeighbour.y * m_vSize.x + vNeighbour.x;
			if (aVisited[nIndex]) continue;

			const STileData& Neighbour = m_aTiles[nIndex];
			bool bReached = IsIsland(Neighbour);
			if (!bReached && !bFromIsland)
			{
				//the water gets through if the edge is below it on both tiles
				const bool bOpen = (std::min)(Data.m_aHeights[i], Data.m_aHeights[(i + 1) % 4]) < nFillLevel
					&& (std::min)(Neighbour.m_aHeights[(i + 3) % 4], Neighbour.m_aHeights[(i + 2) % 4]) < nFillLevel;

				//up: everything but a higher water, down: only the same water
				const bool bSameWater = nDirection > 0
					? GetWaterShape(Neighbour) == Water_Dry || Neighbour.m_nWaterHeight <= nFillLevel
					: Neighbour.m_nWaterHeight == nOldLevel;
				bReached = bOpen && bSameWater;
			}
			if (bReached)
			{
				aVisited[nIndex] = true;
				aFound.push_back(vNeighbour);
			}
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
	SSpriteData Ground = GetGroundSprite(*pTile, Data);
	//a pool in the ground is deeper than the ground, so that has to be hidden
	const bool bFlat = std::count(Data.m_aHeights, Data.m_aHeights + 4, Data.m_aHeights[0]) == 4;
	const bool bPool = bFlat && FindPoolTile(vPos, Data.m_aHeights[0]);
	if (!Ground.m_aSprites.empty() && !bPool)
	{
		m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Ground);
	}

	UpdateWaterSprites(vPos);
	UpdateRoadSprites(vPos); //they are in the Ground slot too
	UpdatePoolSprites(vPos);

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

void CTiledMap::Update()
{
	m_Renderer.Update();

	//puts the tool away
	if (Input::GetKey(KEY_ESCAPE).pressed)
	{
		SetInteractionMode(EInteraction_Select);
	}

	//test key until something makes the water dirty: 10% more dirt in the pool under the mouse
	if (Input::GetKey(KEY_G).pressed)
	{
		const STerrainHit PoolHit = GetTerrainHit(Input::GetMousePos());
		const SPoolTile* pTile = PoolHit.m_vTile != IntVec(-1, -1) ? FindPoolTile(PoolHit.m_vTile, GetTileData(PoolHit.m_vTile).m_aHeights[0]) : nullptr;
		if (CPool* pPool = pTile ? GetPool(pTile->m_nPoolID) : nullptr)
		{
			if (pPool->GetState() != EPoolState::Empty)
			{
				pPool->GetWater()->m_fDirt = (std::min)(1.0, pPool->GetWater()->m_fDirt + 0.1);
			}
		}
	}
	UpdatePoolWater();

	//the terrain tools, roads, pools and small objects aim at the ground itself, whatever is standing in front of it
	const bool bTerrainTool = m_eMode == EInteraction_TerrainUp || m_eMode == EInteraction_TerrainDown;
	const bool bSmallObject = m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetSpriteSlot() == STileSpriteData::SmallObject0;
	const bool bWaterTool = m_eMode == EInteraction_WaterUp || m_eMode == EInteraction_WaterDown;
	const bool bEdgeTool = m_eMode == EInteraction_EdgeBuild;
	const bool bRoadTool = m_eMode == EInteraction_RoadBuild;
	const bool bPoolTool = m_eMode == EInteraction_PoolBuild;
	STerrainHit Hit;
	if (bTerrainTool || bSmallObject || bWaterTool || bEdgeTool || bRoadTool || bPoolTool)
	{
		if (!CSplashGame::GetInstance()->IsCursorAboveGui())
		{
			Hit = GetTerrainHit(Input::GetMousePos(), bWaterTool);
		}
	}
	else
	{
		Hit.m_vTile = m_Renderer.GetTileUnderCursor();
	}

	if (bTerrainTool)
		UpdateSelector(Hit.m_vTile, Selector_Corner, Hit.m_nCorner);
	else if (bSmallObject)
		UpdateSelector(Hit.m_vTile, Selector_Quarter, Hit.m_nCorner);
	else if (bEdgeTool)
		UpdateSelector(Hit.m_vTile, Selector_Edge, Hit.m_nEdge);
	else
		UpdateSelector(Hit.m_vTile, bWaterTool ? Selector_Water : Selector_Tile, -1);

	//roads and pools can be drawn: every tile the mouse goes over gets one while the button is held
	if (!(bRoadTool || bPoolTool) || !Input::GetKey(MOUSE_LEFT).active)
	{
		m_bDrawing = false;
	}
	if ((bRoadTool || bPoolTool) && Input::GetKey(MOUSE_LEFT).pressed && Hit.m_vTile != IntVec(-1, -1))
	{
		m_bDrawing = true;
		m_vLastDrawnTile = { -1,-1 };
	}
	if (m_bDrawing && Hit.m_vTile != IntVec(-1, -1) && Hit.m_vTile != m_vLastDrawnTile)
	{
		if (bRoadTool)
			CreateRoad(m_nRoadToBuild, Hit.m_vTile);
		else
			DrawPool(Hit.m_vTile, m_vLastDrawnTile == IntVec(-1, -1));
		m_vLastDrawnTile = Hit.m_vTile;
	}

	if (Input::GetKey(MOUSE_LEFT).pressed)
	{
		if (Hit.m_vTile != IntVec(-1, -1))
		{
			if (m_eMode == EInteraction_Select)
			{
				if (const SPoolTile* pTile = FindPoolTile(Hit.m_vTile, GetTileData(Hit.m_vTile).m_aHeights[0]))
				{
					CSplashGame::GetInstance()->OpenPoolWindow(pTile->m_nPoolID);
				}
			}
			if (m_eMode == EInteraction_ObjectBuild)
			{
				CreateObject(m_pAssetToBuild, Hit.m_vTile, 0, -1, Hit.m_nCorner);
			}
			if (m_eMode == EInteraction_TerrainUp)
			{
				MoveCorner(Hit.m_vTile, Hit.m_nCorner, 1);
			}
			if (m_eMode == EInteraction_TerrainDown)
			{
				MoveCorner(Hit.m_vTile, Hit.m_nCorner, -1);
			}
			if (bEdgeTool)
			{
				CreateEdge(m_pEdgeToBuild, Hit.m_vTile, Hit.m_nEdge);
			}
			if (bWaterTool)
			{
				MoveWater(Hit.m_vTile, m_eMode == EInteraction_WaterUp ? 1 : -1);
			}
		}
	}
}

void CTiledMap::MoveCorner(IntVec vPos, int nCorner, int nDirection)
{
	STileData& Data = GetTileData(vPos);
	int* aHeights = Data.m_aHeights;

	if (nDirection < 0 && aHeights[nCorner] <= 0) return;

	aHeights[nCorner] += nDirection;

	//a corner left behind by more than one level follows the one next to it
	auto Follow = [&](int nOther, int nMoved)
	{
		if ((aHeights[nMoved % 4] - aHeights[nOther % 4]) * nDirection > 1)
		{
			aHeights[nOther % 4] = aHeights[nMoved % 4] - nDirection;
		}
	};
	Follow(nCorner + 1, nCorner);
	Follow(nCorner + 3, nCorner);
	Follow(nCorner + 2, nCorner + 1);
	Follow(nCorner + 2, nCorner + 3);

	//the tile's own height is what GetGroundSprite compares the corners to
	const int nMin = *std::min_element(aHeights, aHeights + 4);
	const int nMax = *std::max_element(aHeights, aHeights + 4);
	if (nMax - nMin == 2)
		Data.m_nHeigth = nMin + 1; //one up, the opposite one down
	else if (std::count(aHeights, aHeights + 4, nMin) == 1)
		Data.m_nHeigth = nMax; //one down
	else
		Data.m_nHeigth = nMin; //flat, one up, slope or valley

	IntRect Rect;
	Rect.SetPos(vPos);
	Rect.SetSize({ 1,1 });
	Rect.Expand(1);
	UpdateTerrainSprites(Rect);
}

void CTiledMap::CreateObject(const CAsset* pAsset, IntVec vPos, int nRotation, int nHeight, int nCorner)
{
	if (!pAsset) return;

	const bool bSmallObject = pAsset->GetSpriteSlot() == STileSpriteData::SmallObject0;

	if (nHeight == -1)
	{
		nHeight = bSmallObject ? GetQuarterHeight(vPos, nCorner) : GetMiddleHeight(vPos);
	}

	if (pAsset->GetSpriteSlot() == STileSpriteData::Object)
	{
		SSpriteData Data = pAsset->GetSpriteData();
		Data.m_nHeight += nHeight;
		Data.m_nSortHeight = nHeight;
		Data.m_nRotation = nRotation;
		m_Renderer.AddSprite(vPos, STileSpriteData::Object, Data);
	}
	else if (bSmallObject)
	{
		SSpriteData Data = pAsset->GetSpriteData();
		Data.m_nHeight += nHeight;
		Data.m_nSortHeight = nHeight;
		Data.m_nRotation = nRotation;
		m_Renderer.AddSprite(vPos, (STileSpriteData::ETileSpriteSlot)(STileSpriteData::SmallObject0 + nCorner), Data);
	}
	//todo else others
}

void CTiledMap::CreateEdge(const CEdgeAsset* pAsset, IntVec vPos, int nEdge)
{
	if (!pAsset) return;

	const STileData& Data = GetTileData(vPos);
	std::vector<std::shared_ptr<CImageSprite>> aSprites;
	for (int k = 0; k < 4; ++k)
	{
		const SEdgeView View = GetEdgeView(Data, nEdge, k);
		const SEdgeSprites& Sprites = View.m_nSide % 2 == 0 ? pAsset->GetDownRight() : pAsset->GetDownLeft();
		std::shared_ptr<CImageSprite> pSprite = View.m_nSlope == 0 ? Sprites.m_pLevel : View.m_nSlope > 0 ? Sprites.m_pLeftUp : Sprites.m_pRightUp;
		aSprites.push_back(pSprite ? pSprite : std::make_shared<CImageSprite>()); //an empty one draws nothing
	}

	const int nLower = (std::min)(Data.m_aHeights[nEdge], Data.m_aHeights[(nEdge + 1) % 4]);
	const STileSpriteData::ETileSpriteSlot eSlot = (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + nEdge);
	m_Renderer.GetTileData(vPos).m_aSprites[eSlot].clear();
	SSpriteData Sprite(aSprites, nLower * 16 + pAsset->GetSpriteHeight());
	Sprite.m_nSortHeight = nLower * 16;
	m_Renderer.AddSprite(vPos, eSlot, Sprite);
}

void CTiledMap::SetEdgeToBuild(const CEdgeAsset* pAsset)
{
	m_pEdgeToBuild = pAsset;
}

int SRoad::GetEdgeHeight(int nEdge) const
{
	if (m_nSlope == -1 || nEdge == (m_nSlope + 2) % 4) return m_nHeight;
	return nEdge == m_nSlope ? m_nHeight + 1 : -1;
}

bool CTiledMap::CreateRoad(uint8_t nRoadType, IntVec vPos)
{
	const STileData& Data = GetTileData(vPos);
	if (GetWaterShape(Data) != Water_Dry) return false;

	const int* aHeights = Data.m_aHeights;
	SRoad Road;
	Road.m_nRoadType = nRoadType;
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

	if (FindPoolTile(vPos, Road.m_nHeight)) return false;

	AddRoad(Road, vPos);
	return true;
}

void CTiledMap::AddRoad(const SRoad& Road, IntVec vPos)
{
	std::vector<SRoad>& aRoads = m_aRoads[vPos.y * m_vSize.x + vPos.x];
	aRoads.erase(std::remove_if(aRoads.begin(), aRoads.end(),
		[&](const SRoad& Other) { return Other.m_nHeight == Road.m_nHeight; }), aRoads.end());
	aRoads.push_back(Road);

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

void CTiledMap::SetRoadToBuild(uint8_t nRoadType)
{
	m_nRoadToBuild = nRoadType;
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

void CTiledMap::UpdateRoads(IntVec vPos)
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i, same sides as the cliffs

	for (SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		Road.m_nConnections = 0;
		for (int i = 0; i < 4; ++i)
		{
			//two roads are connected if they are at the same height on their common edge
			const int nHeight = Road.GetEdgeHeight(i);
			if (nHeight != -1 && FindRoad(vPos + s_aDirections[i], (i + 2) % 4, nHeight))
			{
				Road.m_nConnections |= 1 << i;
			}

			//corner i is between edges i-1 and i, it is filled if all the four tiles around it have a flat road at this height
			const IntVec vA = s_aDirections[(i + 3) % 4];
			const IntVec vB = s_aDirections[i];
			if (Road.m_nSlope == -1
				&& HasFlatRoad(vPos + vA, Road.m_nHeight)
				&& HasFlatRoad(vPos + vB, Road.m_nHeight)
				&& HasFlatRoad(vPos + vA + vB, Road.m_nHeight))
			{
				Road.m_nConnections |= 16 << i;
			}
		}
	}
	UpdateRoadSprites(vPos);
}

void CTiledMap::UpdateRoadSprites(IntVec vPos)
{
	m_Renderer.RemoveSprites(vPos, STileSpriteData::Ground, "road");

	auto AddRoadSprite = [&](const SRoad& Road, SSpriteData Sprite)
	{
		Sprite.m_sData = "road";
		Sprite.m_nSortHeight = Road.m_nHeight * 16;
		m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
	};

	for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		const CRoadAsset* pAsset = Road.m_nRoadType < m_aRoadTypes.size() ? m_aRoadTypes[Road.m_nRoadType].Get() : nullptr;
		if (!pAsset) continue;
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
				AddRoadSprite(Road, SSpriteData(aSprites, nSpriteHeight, Road.m_nSlope));
			}
			continue;
		}

		//one piece for every edge
		for (int i = 0; i < 4; ++i)
		{
			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (int k = 0; k < 4; ++k)
			{
				aSprites.push_back(pAsset->GetFlat().MakePiece((i + k) % 4, Road.IsConnected(i), Road.IsFilled(i), Road.IsFilled((i + 1) % 4)));
			}
			AddRoadSprite(Road, SSpriteData(aSprites, nSpriteHeight));
		}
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

bool CTiledMap::AddPoolTile(CPool& Pool, IntVec vPos, uint8_t nDepth)
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } };

	if (!Pool.CanChangeTiles()) return false;

	const STileData& Data = GetTileData(vPos);
	const int nHeight = Data.m_aHeights[0];
	if (std::count(Data.m_aHeights, Data.m_aHeights + 4, nHeight) != 4) return false;
	if (GetWaterShape(Data) != Water_Dry) return false;

	//only a tile of this pool can be there already
	const SPoolTile* pOldTile = FindPoolTile(vPos, nHeight);
	if (pOldTile && pOldTile->m_nPoolID != Pool.GetID()) return false;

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

	for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
	{
		if (Road.m_nHeight == nHeight) return false;
	}

	//the floor is drawn lower than the ground, the tiles in front have to cover the part that hangs over the edge
	for (int y = vPos.y - 1; y <= vPos.y + 1; ++y)
	{
		for (int x = vPos.x - 1; x <= vPos.x + 1; ++x)
		{
			if (x < 0 || x >= m_vSize.x || y < 0 || y >= m_vSize.y) return false;
			const int* aHeights = GetTileData({ x,y }).m_aHeights;
			if (*std::min_element(aHeights, aHeights + 4) < nHeight) return false;
		}
	}

	std::vector<SPoolTile>& aTiles = m_aPoolTiles[vPos.y * m_vSize.x + vPos.x];
	if (pOldTile)
	{
		for (SPoolTile& Tile : aTiles)
		{
			if (Tile.m_nHeight == nHeight) Tile.m_nDepth = nDepth;
		}
	}
	else
	{
		SPoolTile Tile;
		Tile.m_nPoolID = Pool.GetID();
		Tile.m_nHeight = nHeight;
		Tile.m_nDepth = nDepth;
		aTiles.push_back(Tile);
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
	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		const CPoolAsset* pAsset = GetPoolAsset(*pPool);
		if (!pAsset) continue;

		if (pPool->GetState() == EPoolState::Filling || pPool->GetState() == EPoolState::Draining)
		{
			pPool->Update(Time::frame, GetPoolCapacity(*pPool));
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

void CTiledMap::UpdatePoolTiles(IntVec vPos)
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i, same sides as the cliffs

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

void CTiledMap::SetObjectToBuild(const CAsset* pAsset)
{
	m_pAssetToBuild = pAsset;
}

void CTiledMap::SetInteractionMode(EInteractionMode eMode)
{
	m_eMode = eMode;
}
