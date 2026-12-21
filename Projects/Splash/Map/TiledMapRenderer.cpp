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
#include "Assets/SupportAsset.h"

namespace
{
	std::vector<STileSpriteData::ETileSpriteSlot> g_aSlotRenderOrder[4] =
	{
		{ STileSpriteData::Cliff3, STileSpriteData::Cliff0, STileSpriteData::Cliff2, STileSpriteData::Cliff1, STileSpriteData::Ground, STileSpriteData::Side3, STileSpriteData::Side0, STileSpriteData::Support0, STileSpriteData::SmallObject0, STileSpriteData::SmallObject3, STileSpriteData::Support3, STileSpriteData::Support1, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Guest, STileSpriteData::SmallObject1, STileSpriteData::SmallObject2, STileSpriteData::Support2, STileSpriteData::Side2, STileSpriteData::Side1 },
		{ STileSpriteData::Cliff2, STileSpriteData::Cliff3, STileSpriteData::Cliff1, STileSpriteData::Cliff0, STileSpriteData::Ground, STileSpriteData::Side2, STileSpriteData::Side3, STileSpriteData::Support3, STileSpriteData::SmallObject3, STileSpriteData::SmallObject2, STileSpriteData::Support2, STileSpriteData::Support0, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Guest, STileSpriteData::SmallObject0, STileSpriteData::SmallObject1, STileSpriteData::Support1, STileSpriteData::Side1, STileSpriteData::Side0 },
		{ STileSpriteData::Cliff1, STileSpriteData::Cliff2, STileSpriteData::Cliff0, STileSpriteData::Cliff3, STileSpriteData::Ground, STileSpriteData::Side1, STileSpriteData::Side2, STileSpriteData::Support2, STileSpriteData::SmallObject2, STileSpriteData::SmallObject1, STileSpriteData::Support1, STileSpriteData::Support3, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Guest, STileSpriteData::SmallObject3, STileSpriteData::SmallObject0, STileSpriteData::Support0, STileSpriteData::Side0, STileSpriteData::Side3 },
		{ STileSpriteData::Cliff0, STileSpriteData::Cliff1, STileSpriteData::Cliff3, STileSpriteData::Cliff2, STileSpriteData::Ground, STileSpriteData::Side0, STileSpriteData::Side1, STileSpriteData::Support1, STileSpriteData::SmallObject1, STileSpriteData::SmallObject0, STileSpriteData::Support0, STileSpriteData::Support2, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Guest, STileSpriteData::SmallObject2, STileSpriteData::SmallObject3, STileSpriteData::Support3, STileSpriteData::Side3, STileSpriteData::Side2 }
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
					if (g_aSlotRenderOrder[nRotation][slot] == STileSpriteData::Guest)
					{
						RenderGuests(Layer, y * m_vSize.x + x, vTilePos, nRotation, nFrom, nTo);
						continue;
					}
					std::vector<SSpriteData>& aTiles = Tile.m_aSprites[g_aSlotRenderOrder[nRotation][slot]];
					for (unsigned int i = 0; i < aTiles.size(); ++i)
					{
						if (aTiles[i].m_nSortHeight < nFrom || aTiles[i].m_nSortHeight >= nTo) continue;

						const bool bGhost = aTiles[i].m_sData == "ghost";
						if (bPreview && (bGhost || aTiles[i].m_sData == "selector")) continue;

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
						if (!bPreview && !bGhost && Rect.IsInside(vMousePos))
						{
							SSpriteBinding Binding;
							Binding.m_Hit.m_vTile = { x,y };
							Binding.m_Hit.m_eSlot = g_aSlotRenderOrder[nRotation][slot];
							Binding.m_Hit.m_nSortHeight = aTiles[i].m_nSortHeight;
							Binding.m_Hit.m_sData = aTiles[i].m_sData;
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

void CTiledMapRenderer::RenderGuests(const CRenderLayer& Layer, int nTile, IntVec vTilePos, int nRotation, int nFrom, int nTo) const
{
	if (nTile + 1 >= (int)m_aGuestTileStart.size()) return;
	const int nFirst = m_aGuestTileStart[nTile], nLast = m_aGuestTileStart[nTile + 1];
	if (nFirst == nLast) return;

	//their place on the screen, the farther ones are drawn first
	struct SPlace { float m_fX, m_fY; const SGuestSprite* m_pSprite; };
	SPlace aPlaces[64];
	int nCount = 0;
	for (int i = nFirst; i < nLast && nCount < 64; ++i)
	{
		const SGuestSprite& Sprite = m_aGuestSprites[i];
		if (Sprite.m_nHeight < nFrom || Sprite.m_nHeight >= nTo || Sprite.m_nLook >= m_aGuestLooks.size()) continue;

		//a and b are the tile coordinates as seen in the view, from the middle of the tile
		const float cx = Sprite.m_fX - 0.5f, cy = Sprite.m_fY - 0.5f;
		float a = cx, b = cy;
		switch (nRotation)
		{
		case 1: a = -cy; b = cx; break;
		case 2: a = -cx; b = -cy; break;
		case 3: a = cy; b = -cx; break;
		}
		aPlaces[nCount++] = { 32 + (a - b) * 32, 16 + (a + b) * 16 - Sprite.m_nHeight, &Sprite };
	}
	std::sort(aPlaces, aPlaces + nCount, [](const SPlace& A, const SPlace& B) { return A.m_fY + A.m_pSprite->m_nHeight < B.m_fY + B.m_pSprite->m_nHeight; });

	for (int i = 0; i < nCount; ++i)
	{
		const std::shared_ptr<CImageSprite>& pLook = m_aGuestLooks[aPlaces[i].m_pSprite->m_nLook];
		const Vec vSize = pLook->GetSize();
		pLook->SetPos(Vec(std::round(aPlaces[i].m_fX) - std::floor(vSize.x / 2), std::round(aPlaces[i].m_fY) - vSize.y + 1));
		pLook->Render(Layer, Vec((float)vTilePos.x, (float)vTilePos.y));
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
		m_SpriteUnderCursor = SSpriteHit();
		m_SurfaceUnderCursor = SSpriteHit();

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
					const SSpriteHit& Hit = m_aSpritesUnderCursor[i].m_Hit;
					if (m_vTileUnderCursor == IntVec(-1, -1)) m_vTileUnderCursor = Hit.m_vTile;
					if (Hit.m_sData != "selector")
					{
						if (m_SpriteUnderCursor.m_vTile == IntVec(-1, -1)) m_SpriteUnderCursor = Hit;
						if (Hit.m_eSlot == STileSpriteData::Ground || (Hit.m_eSlot >= STileSpriteData::Cliff0 && Hit.m_eSlot <= STileSpriteData::Cliff3))
						{
							m_SurfaceUnderCursor = Hit;
							break;
						}
					}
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

	

	if (Input::GetMouseWheel() != 0 && !CSplashGame::GetInstance()->IsCursorAboveGui())
	{
		SetZoom(m_nZoom + (Input::GetMouseWheel() > 0 ? 1 : -1), Input::GetMousePos());
	}
}

void CTiledMapRenderer::ClearSelector()
{
	for (const IntVec& vTile : m_aSelectorTiles)
	{
		RemoveSprites(vTile, STileSpriteData::Ground, "selector");
	}
	m_aSelectorTiles.clear();
}

void CTiledMapRenderer::AddSelector(IntVec vTile, SSpriteData Sprite)
{
	Sprite.m_sData = "selector";
	AddSprite(vTile, STileSpriteData::Ground, Sprite);
	m_aSelectorTiles.push_back(vTile);
}

void CTiledMapRenderer::AddGhost(IntVec vTile, STileSpriteData::ETileSpriteSlot eSlot, SSpriteData Sprite)
{
	assert(m_vGhostPos == IntVec(-1, -1) || m_vGhostPos == vTile);
	Sprite.m_sData = "ghost";
	Sprite.m_Color = Color(255, 255, 255, 128);
	for (std::shared_ptr<CImageSprite>& pSprite : Sprite.m_aSprites)
	{
		pSprite = MakeGhostSprite(*pSprite);
	}
	AddSprite(vTile, eSlot, Sprite);
	m_vGhostPos = vTile;
}

std::shared_ptr<CImageSprite> CTiledMapRenderer::MakeGhostSprite(CImageSprite& Original)
{
	std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
	pSprite->SetPos(Original.GetPos());
	pSprite->SetSize(Original.GetSize());
	pSprite->SetSourceRect(Original.GetSourceRect());
	pSprite->SetFrames(Original.GetFrames(), Original.GetFrameTime());

	STextureRef Texture = Original.GetTexture();
	if (!Texture) return pSprite; //draws nothing

	std::string& sName = m_mGhostTextures[Texture.m_hash];
	if (sName.empty())
	{
		sName = "ghost_" + std::to_string(Texture.m_hash);
		CTexture::AddGreyCopy(Texture, sName);
	}
	const STextureRef Grey = CTexture::GetTexture(sName);
	pSprite->SetTexture(Grey ? Grey : Texture); //without a copy it has its own colors
	return pSprite;
}

void CTiledMapRenderer::ClearGhostTextures()
{
	ClearGhost();
	for (const auto& Item : m_mGhostTextures)
	{
		CTexture::DelTexture(Item.second);
	}
	m_mGhostTextures.clear();
}

void CTiledMapRenderer::ClearGhost()
{
	if (m_vGhostPos != IntVec(-1, -1))
	{
		for (int i = 0; i < STileSpriteData::LAST; ++i)
		{
			RemoveSprites(m_vGhostPos, (STileSpriteData::ETileSpriteSlot)i, "ghost");
		}
	}
	m_vGhostPos = { -1,-1 };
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
	m_aObjects.resize(m_vSize.x*m_vSize.y);
	m_aEdges.resize(m_vSize.x*m_vSize.y);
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
	m_aSupportTypes = { TDataLink<CSupportAsset>("wooden"), TDataLink<CSupportAsset>("concrete") };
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

		//two ways out of the map: from the left side of the upper loop, and down from the lower loop
		for (int x = 0; x < nFrom; ++x) AddTestRoad({ x,nMiddle }, nGround);
		for (int y = nTo + 1; y < vMapSize.y; ++y) AddTestRoad({ nTo,y }, nGround);

		//places for the guests to go to: two corners, and the top of the bridge
		AddDestination({ { { nFrom,nFrom }, nGround } });
		AddDestination({ { { nTo,nTo }, nGround } });
		AddDestination({ { { nMiddle,nMiddle }, nGround + 3 } });
	}
	

	
	SetGuestArrivalRate(1);
}


int CTiledMap::GetHeight(IntVec vPos)
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y) return 0;
	return m_aTiles[vPos.y * m_vSize.x + vPos.x].m_nHeigth;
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

int CTiledMap::GetMiddleHeight(IntVec vPos)
{
	return GetMiddleHeightOf(GetTileData(vPos).m_aHeights);
}

int CTiledMap::GetQuarterHeight(IntVec vPos, int nCorner)
{
	return GetQuarterHeightOf(GetTileData(vPos).m_aHeights, nCorner);
}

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

STerrainHit CTiledMap::GetLevelHit(IntVec vScreenPos, int nLevel) const
{
	const IntVec vPos = m_Renderer.ScreenToView(vScreenPos) - m_Renderer.GetTileRenderPos({ 0,0 });
	const double fX = (vPos.x + 0.5 - 32) / 32;
	const double fY = (vPos.y + 0.5 + nLevel * 16) / 16;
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

void CTiledMap::AddSelector(IntVec vTile, ESelector eType, int nPart, const STileData* pSurface)
{
	if (vTile == IntVec(-1, -1)) return;

	//the images are white
	const Color BrightColor = { 230,230,230,255 };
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

namespace
{
	const double g_aGameSpeeds[] = { 0, 0.25, 0.5, 1, 2, 4, 8 }; //0: paused
	const int g_nGameSpeeds = sizeof(g_aGameSpeeds) / sizeof(g_aGameSpeeds[0]);
}

void CTiledMap::ChangeGameSpeed(int nSteps)
{
	m_nGameSpeed = (std::min)((std::max)(m_nGameSpeed + nSteps, 0), g_nGameSpeeds - 1);
}

double CTiledMap::GetGameSpeed() const
{
	return g_aGameSpeeds[m_nGameSpeed];
}

void CTiledMap::Update()
{
	UpdateGuests();

	m_Renderer.ClearGhost();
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
	const bool bLandTool = m_eMode == EInteraction_LandMove;
	const bool bPaintTool = m_eMode == EInteraction_GroundPaint;
	const bool bSmallObject = m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild && m_pAssetToBuild->GetSpriteSlot() == STileSpriteData::SmallObject0;
	const bool bWaterTool = m_eMode == EInteraction_WaterUp || m_eMode == EInteraction_WaterDown;
	const bool bEdgeTool = m_eMode == EInteraction_EdgeBuild;
	const bool bRoadTool = m_eMode == EInteraction_RoadBuild;
	const bool bRaisedRoadTool = m_eMode == EInteraction_RaisedRoadBuild;
	const bool bPoolTool = m_eMode == EInteraction_PoolBuild;
	STerrainHit Hit;
	if (bRaisedRoadTool)
	{
		if (!CSplashGame::GetInstance()->IsCursorAboveGui())
		{
			const bool bContinued = m_bDrawing && !Input::GetKey(MOUSE_LEFT).pressed;
			Hit = GetLevelHit(Input::GetMousePos(), bContinued ? m_nDrawLevel : m_nRoadLevel);
		}
	}
	else if (bLandTool || bPaintTool || bSmallObject || bWaterTool || bEdgeTool || bRoadTool || bPoolTool)
	{
		if (!CSplashGame::GetInstance()->IsCursorAboveGui())
		{
			Hit = GetTerrainHit(Input::GetMousePos(), bWaterTool);
			if (bEdgeTool)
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

	DragLand(Hit);

	//roads, pools and the ground can be drawn: every tile the mouse goes over gets it while the button is held
	if (!(bRoadTool || bRaisedRoadTool || bPoolTool || bPaintTool) || !Input::GetKey(MOUSE_LEFT).active)
	{
		m_bDrawing = false;
	}
	if (bRaisedRoadTool)
	{
		DrawRaisedRoad(Hit);
	}
	else if ((bRoadTool || bPoolTool || bPaintTool) && Input::GetKey(MOUSE_LEFT).pressed && Hit.m_vTile != IntVec(-1, -1))
	{
		m_bDrawing = true;
		m_vLastDrawnTile = { -1,-1 };
	}
	if (!bRaisedRoadTool && m_bDrawing && Hit.m_vTile != IntVec(-1, -1) && Hit.m_vTile != m_vLastDrawnTile)
	{
		if (bRoadTool)
			CreateRoad(m_nRoadToBuild, Hit.m_vTile);
		else if (bPaintTool)
			PaintGround(GetBrushTiles(Hit.m_vTile), m_nGroundToPaint);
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
				CreateObject(m_pAssetToBuild, Hit.m_vTile, 0, Hit.m_nCorner);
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

	if (Input::GetKey(MOUSE_RIGHT).pressed)
	{
		RemoveAt(m_Renderer.GetSpriteUnderCursor());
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
	else
		AddSelector(Hit.m_vTile, bWaterTool ? Selector_Water : Selector_Tile, -1);

	UpdateGhost(Hit); //after the click, so it already shows if there is place for one more
}

void CTiledMap::UpdateGhost(const STerrainHit& Hit)
{
	const IntVec vTile = Hit.m_vTile;
	if (vTile == IntVec(-1, -1)) return;

	if (m_eMode == EInteraction_ObjectBuild && m_pAssetToBuild)
	{
		const SPlacedObject Object = MakeObject(m_pAssetToBuild, vTile, 0, Hit.m_nCorner);
		if (!CanPlaceObject(Object, vTile)) return;
		m_Renderer.AddGhost(vTile, GetObjectSlot(Object), GetObjectSprite(Object));
	}
	else if (m_eMode == EInteraction_EdgeBuild && m_pEdgeToBuild)
	{
		if (!CanPlaceEdge(Hit.m_nEdge, m_EdgeSurface)) return;
		const STileSpriteData::ETileSpriteSlot eSlot = (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + Hit.m_nEdge);
		m_Renderer.AddGhost(vTile, eSlot, GetEdgeSprite(*m_pEdgeToBuild, Hit.m_nEdge, m_EdgeSurface));
	}
	else if (m_eMode == EInteraction_RoadBuild)
	{
		SRoad Road;
		if (!MakeRoad(m_nRoadToBuild, vTile, Road)) return;
		Road.m_nConnections = GetRoadConnections(Road, vTile);
		for (const SSpriteData& Sprite : GetRoadSprites(Road))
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
		for (const SSpriteData& Sprite : GetRoadSprites(Road))
		{
			m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
		}
	}
	else if (m_eMode == EInteraction_PoolBuild)
	{
		const int* aHeights = GetTileData(vTile).m_aHeights;
		if (FindPoolTile(vTile, aHeights[0])) return; //nothing new is built there

		//while drawing, only the drawn pool can get the tile, and nothing if the drawing started at a wrong place
		const CPool NewPool(0, m_nPoolToBuild);
		const CPool* pPool = m_bDrawing ? GetPool(m_nDrawnPool) : &NewPool;
		if (!pPool || !CanAddPoolTile(*pPool, vTile, 0)) return;

		//only the floor, at the height of the ground: the ground would hide a real pool
		const CPoolAsset* pAsset = GetPoolAsset(*pPool);
		if (!pAsset || !pAsset->GetFloor()) return;
		const int nHeight = aHeights[0] * 16;
		SSpriteData Sprite(pAsset->GetFloor(), nHeight + 16);
		Sprite.m_nSortHeight = nHeight;
		m_Renderer.AddGhost(vTile, STileSpriteData::Ground, Sprite);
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
			aTiles.push_back({ x,y });
		}
	}
	return aTiles;
}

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

bool CTiledMap::CanChangeTerrain(IntVec vPos, const int* aNewHeights) const
{
	const int nIndex = vPos.y * m_vSize.x + vPos.x;
	const int* aOldHeights = m_aTiles[nIndex].m_aHeights;

	if (!m_aPoolTiles[nIndex].empty()) return false;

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
	if (Road.m_nHeight < 0) return false;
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
	return IsFree(GetRoadBox(Road, vPos), pOldRoad);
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
}

std::vector<SSpriteData> CTiledMap::GetRoadSprites(const SRoad& Road) const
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
		//one piece for every edge
		for (int i = 0; i < 4; ++i)
		{
			std::vector<std::shared_ptr<CImageSprite>> aSprites;
			for (int k = 0; k < 4; ++k)
			{
				aSprites.push_back(pAsset->GetFlat().MakePiece((i + k) % 4, Road.IsConnected(i), Road.IsFilled(i), Road.IsFilled((i + 1) % 4)));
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
		for (const SSpriteData& Sprite : GetRoadSprites(Road))
		{
			m_Renderer.AddSprite(vPos, STileSpriteData::Ground, Sprite);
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

bool CTiledMap::CanAddPoolTile(const CPool& Pool, IntVec vPos, uint8_t nDepth) const
{
	static const IntVec s_aDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } };

	if (!Pool.CanChangeTiles()) return false;

	const STileData& Data = m_aTiles[vPos.y * m_vSize.x + vPos.x];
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
		CSplashGame::GetInstance()->DeletePoolWindow(nID);
		m_aPools.erase(std::remove_if(m_aPools.begin(), m_aPools.end(),
			[&](const std::unique_ptr<CPool>& pOther) { return pOther->GetID() == nID; }), m_aPools.end());
	}
	return true;
}

bool CTiledMap::RemoveAt(const SSpriteHit& Hit)
{
	if (Hit.m_vTile == IntVec(-1, -1)) return false;
	MarkWalkChanged(Hit.m_vTile);
	const int nIndex = Hit.m_vTile.y * m_vSize.x + Hit.m_vTile.x;

	if (Hit.m_eSlot == STileSpriteData::Ground)
	{
		if (Hit.m_sData == "road")
		{
			std::vector<SRoad>& aRoads = m_aRoads[nIndex];
			aRoads.erase(std::remove_if(aRoads.begin(), aRoads.end(),
				[&](const SRoad& Road) { return Road.m_nHeight * 16 == Hit.m_nSortHeight; }), aRoads.end());
			RemoveLooseEdges(Hit.m_vTile);
			UpdateRoadsAround(Hit.m_vTile);
			return true;
		}
		if (Hit.m_sData == "pool")
		{
			//the sprites of a pool are at its rim or below it
			const SPoolTile* pFound = nullptr;
			for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
			{
				if (Tile.m_nHeight * 16 >= Hit.m_nSortHeight && (!pFound || Tile.m_nHeight < pFound->m_nHeight)) pFound = &Tile;
			}
			return pFound && RemovePoolTile(Hit.m_vTile, pFound->m_nHeight);
		}
		return false; //the terrain or its water
	}

	if (Hit.m_eSlot >= STileSpriteData::Side0 && Hit.m_eSlot <= STileSpriteData::Side3)
	{
		if (Hit.m_sData == "road") return false; //the road's own railing, it is there as long as the road

		std::vector<SPlacedEdge>& aEdges = m_aEdges[nIndex];
		aEdges.erase(std::remove_if(aEdges.begin(), aEdges.end(), [&](const SPlacedEdge& Edge)
		{
			return STileSpriteData::Side0 + Edge.m_nEdge == Hit.m_eSlot && Edge.m_nHeight * 16 == Hit.m_nSortHeight;
		}), aEdges.end());
	}
	else
	{
		std::vector<SPlacedObject>& aObjects = m_aObjects[nIndex];
		auto it = std::find_if(aObjects.begin(), aObjects.end(),
			[&](const SPlacedObject& Object) { return GetObjectSlot(Object) == Hit.m_eSlot && Object.m_nHeight == Hit.m_nSortHeight; });
		if (it == aObjects.end()) return false; //a cliff
		aObjects.erase(it);
	}

	//the sprites in these slots are in the order of building at the same height, like the lists
	std::vector<SSpriteData>& aSprites = m_Renderer.GetTileData(Hit.m_vTile).m_aSprites[Hit.m_eSlot];
	auto itSprite = std::find_if(aSprites.begin(), aSprites.end(),
		[&](const SSpriteData& Sprite) { return Sprite.m_sData != "road" && Sprite.m_nSortHeight == Hit.m_nSortHeight; });
	if (itSprite != aSprites.end()) aSprites.erase(itSprite);
	UpdateRoadSprites(Hit.m_vTile); //a road can get its own railing back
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
			pPool->Update(GetGameFrame(), GetPoolCapacity(*pPool));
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
	m_Renderer.ClearGhostTextures(); //the next tool has other images
}

namespace
{
	const float g_fGuestSpeed = 0.7f; //tiles per second
	const char* g_sGuestImage = "resources/guests/guests.png"; //the looks of the guests side by side
	const IntVec g_vGuestSize = { 10,24 };
	const int g_nGuestLooks = 4;
	const IntVec s_aGuestDirections[4] = { { 0,-1 },{ 1,0 },{ 0,1 },{ -1,0 } }; //over edge i
}

float SWalkSurface::GetHeight(float u, float v) const
{
	//a road is always a plane: the corners at the edge it goes up to are one higher
	auto Corner = [this](int nCorner) { return (float)m_nLevel + (m_nSlope >= 0 && (nCorner == m_nSlope || nCorner == (m_nSlope + 1) % 4) ? 1.f : 0.f); };
	const float h0 = Corner(0), h1 = Corner(1), h2 = Corner(2), h3 = Corner(3);
	return h0 + (h1 - h0) * u + (h3 - h0) * v + (h0 - h1 + h2 - h3) * u * v;
}

void SGuestList::Clear()
{
	*this = SGuestList();
}

void SGuestList::Add(Vec vPos, int nLevel, uint8_t nLook)
{
	m_aPos.push_back(vPos);
	m_aTarget.push_back(vPos);
	m_aLevel.push_back((int16_t)nLevel);
	m_aTargetLevel.push_back((int16_t)nLevel);
	m_aDirection.push_back(-1);
	m_aWait.push_back(0);
	m_aLook.push_back(nLook);
	m_aDestination.push_back(-1);
	m_aSlack.push_back(0);
	m_aLane.push_back(0);
	m_aVisits.push_back(0);
}

void SGuestList::Remove(size_t nGuest)
{
	auto RemoveFrom = [nGuest](auto& aValues)
	{
		aValues[nGuest] = aValues.back();
		aValues.pop_back();
	};
	RemoveFrom(m_aPos);
	RemoveFrom(m_aTarget);
	RemoveFrom(m_aLevel);
	RemoveFrom(m_aTargetLevel);
	RemoveFrom(m_aDirection);
	RemoveFrom(m_aWait);
	RemoveFrom(m_aLook);
	RemoveFrom(m_aDestination);
	RemoveFrom(m_aSlack);
	RemoveFrom(m_aLane);
	RemoveFrom(m_aVisits);
}

bool CTiledMap::IsRailingAt(IntVec vPos, int nEdge, int nFirst, int nSecond) const
{
	for (const SPlacedEdge& Edge : m_aEdges[vPos.y * m_vSize.x + vPos.x])
	{
		if (Edge.m_nEdge == nEdge && Edge.GetFirstHeight() == nFirst && Edge.GetSecondHeight() == nSecond) return true;
	}
	return false;
}

void CTiledMap::MarkWalkChanged(IntVec vPos)
{
	m_bWalkMapChanged = true;
	if (m_aWalkChunks.empty()) return; //everything is made at once
	//the links of a tile look at the roads and railings of the tiles next to it
	for (const IntVec& vOffset : { IntVec(0,0), IntVec(0,-1), IntVec(1,0), IntVec(0,1), IntVec(-1,0) })
	{
		const IntVec vTile = vPos + vOffset;
		if (vTile.x < 0 || vTile.x >= m_vSize.x || vTile.y < 0 || vTile.y >= m_vSize.y) continue;
		m_aWalkChunks[GetChunkIndex(vTile)].m_bChanged = true;
	}
}

void CTiledMap::UpdateWalkMap()
{
	m_bWalkMapChanged = false;
	const IntVec vChunks = { (m_vSize.x + s_nWalkChunkSize - 1) / s_nWalkChunkSize, (m_vSize.y + s_nWalkChunkSize - 1) / s_nWalkChunkSize };
	if (vChunks != m_vChunks || (int)m_aWalkChunks.size() != vChunks.x * vChunks.y)
	{
		m_vChunks = vChunks;
		m_aWalkChunks.assign(vChunks.x * vChunks.y, SWalkChunk());
	}
	for (int n = 0; n < (int)m_aWalkChunks.size(); ++n)
	{
		if (m_aWalkChunks[n].m_bChanged) UpdateWalkChunk(n);
	}
	UpdatePortals();
	m_aChunkSurfaceStart.assign(m_aWalkChunks.size() + 1, 0);
	for (size_t n = 0; n < m_aWalkChunks.size(); ++n) m_aChunkSurfaceStart[n + 1] = m_aChunkSurfaceStart[n] + (int)m_aWalkChunks[n].m_aSurfaces.size();
	//the exits: every surface on the border of the map
	if (m_nExitDestination < 0)
	{
		SDestination Exits;
		Exits.m_bExit = true;
		m_aDestinations.push_back(Exits);
		m_nExitDestination = (int)m_aDestinations.size() - 1;
	}
	std::vector<std::pair<IntVec, int>>& aExits = m_aDestinations[m_nExitDestination].m_aPlaces;
	aExits.clear();
	for (const std::pair<IntVec, int>& Place : GetWalkPlaces())
	{
		if (Place.first.x == 0 || Place.first.y == 0 || Place.first.x == m_vSize.x - 1 || Place.first.y == m_vSize.y - 1) aExits.push_back(Place);
	}

	//The surfaces got new indices, every field is made again. Later this can be spread over frames, and skipped for the fields the change can't affect
	for (SDestination& Destination : m_aDestinations) UpdateField(Destination);

	//the guests whose road is gone go to an other one, the ones whose target is gone choose again
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (size_t i = 0; i < m_Guests.GetCount(); ++i)
	{
		const Vec vPos = m_Guests.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const Vec vTarget = m_Guests.m_aTarget[i];
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const SWalkSurface* pSurface = FindWalkSurface(vTile, m_Guests.m_aLevel[i]);
		if (!pSurface)
		{
			if (aPlaces.empty()) aPlaces = GetWalkPlaces();
			if (aPlaces.empty()) break;
			const std::pair<IntVec, int>& Place = aPlaces[std::uniform_int_distribution<size_t>(0, aPlaces.size() - 1)(m_Random)];
			std::uniform_real_distribution<float> Offset(0.2f, 0.8f);
			m_Guests.m_aPos[i] = Vec(Place.first.x + Offset(m_Random), Place.first.y + Offset(m_Random));
			m_Guests.m_aLevel[i] = (int16_t)Place.second;
			m_Guests.m_aTarget[i] = m_Guests.m_aPos[i];
			m_Guests.m_aTargetLevel[i] = (int16_t)Place.second;
			m_Guests.m_aDirection[i] = -1;
		}
		else if (vTargetTile != vTile)
		{
			//the link it is walking over can be gone
			int nEdge = -1;
			for (int k = 0; k < 4; ++k)
			{
				if (vTile + s_aGuestDirections[k] == vTargetTile) nEdge = k;
			}
			if (nEdge == -1 || !pSurface->HasLink(nEdge) || pSurface->m_aNextLevel[nEdge] != m_Guests.m_aTargetLevel[i])
			{
				m_Guests.m_aTarget[i] = vPos;
				m_Guests.m_aTargetLevel[i] = m_Guests.m_aLevel[i];
			}
		}
	}

	if (m_nWalkView != 0) UpdateRegionView();
}

void CTiledMap::UpdateWalkChunk(int nChunk)
{
	SWalkChunk& Chunk = m_aWalkChunks[nChunk];
	Chunk.m_bChanged = false;
	Chunk.m_aSurfaces.clear();
	Chunk.m_aRegions.clear();
	Chunk.m_aFirst.assign(s_nWalkChunkSize * s_nWalkChunkSize + 1, 0);
	const IntVec vOrigin = { (nChunk % m_vChunks.x) * s_nWalkChunkSize, (nChunk / m_vChunks.x) * s_nWalkChunkSize };

	//the surfaces: one for every road, with its links
	for (int nTile = 0; nTile < s_nWalkChunkSize * s_nWalkChunkSize; ++nTile)
	{
		Chunk.m_aFirst[nTile] = (uint16_t)Chunk.m_aSurfaces.size();
		const IntVec vPos = vOrigin + IntVec(nTile % s_nWalkChunkSize, nTile / s_nWalkChunkSize);
		if (vPos.x >= m_vSize.x || vPos.y >= m_vSize.y) continue;
		for (const SRoad& Road : m_aRoads[vPos.y * m_vSize.x + vPos.x])
		{
			SWalkSurface Surface;
			Surface.m_nLevel = (int16_t)Road.m_nHeight;
			Surface.m_nSlope = (int8_t)Road.m_nSlope;
			for (int i = 0; i < 4; ++i)
			{
				//connected roads, if a railing doesn't close the way, on either side of the edge
				if (!Road.IsConnected(i)) continue;
				const int nFirst = Road.GetCornerHeight(i), nSecond = Road.GetCornerHeight((i + 1) % 4);
				const IntVec vNext = vPos + s_aGuestDirections[i];
				const SRoad* pNext = FindRoad(vNext, (i + 2) % 4, Road.GetEdgeHeight(i));
				if (!pNext || IsRailingAt(vPos, i, nFirst, nSecond) || IsRailingAt(vNext, (i + 2) % 4, nSecond, nFirst)) continue;
				Surface.m_nLinks |= 1 << i;
				Surface.m_aNextLevel[i] = (int16_t)pNext->m_nHeight;
			}
			Chunk.m_aSurfaces.push_back(Surface);
		}
	}
	Chunk.m_aFirst[s_nWalkChunkSize * s_nWalkChunkSize] = (uint16_t)Chunk.m_aSurfaces.size();

	//The regions: flood fill over the links that stay in the chunk. Over 256 regions the rest is put into the last one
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
					const IntVec vNext = vLocal + s_aGuestDirections[i];
					if (vNext.x < 0 || vNext.x >= s_nWalkChunkSize || vNext.y < 0 || vNext.y >= s_nWalkChunkSize) continue;
					const int nNext = FindInChunk(vNext, Surface.m_aNextLevel[i]);
					if (nNext == nNone || aRegions[nNext] != nNone) continue;
					aRegions[nNext] = nRegion;
					aQueue.push_back({ nNext, vNext });
				}
			}
		}
	}
	for (size_t n = 0; n < Chunk.m_aSurfaces.size(); ++n) Chunk.m_aSurfaces[n].m_nRegion = (uint8_t)aRegions[n];
}

void CTiledMap::UpdatePortals()
{
	//Along every border of the chunks: the links that go over it, by the pair of regions they connect.
	//A pair that goes on from the previous tile of the border makes that portal longer
	m_aPortals.clear();
	for (SWalkChunk& Chunk : m_aWalkChunks)
	{
		for (SWalkRegion& Region : Chunk.m_aRegions) Region.m_aPortals.clear();
	}

	std::map<std::pair<int, int>, int> mOpen, mNext; //pair of regions -> portal
	auto AddLinks = [&](IntVec vPos, int nEdge, int nAlong)
	{
		mNext.clear();
		const int nChunk = GetChunkIndex(vPos);
		const SWalkChunk& Chunk = m_aWalkChunks[nChunk];
		const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
		for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
		{
			const SWalkSurface& Surface = Chunk.m_aSurfaces[n];
			if (!Surface.HasLink(nEdge)) continue;
			const IntVec vNext = vPos + s_aGuestDirections[nEdge];
			const SWalkSurface* pNext = FindWalkSurface(vNext, Surface.m_aNextLevel[nEdge]);
			if (!pNext) continue;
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
			SWalkChunk& Chunk = m_aWalkChunks[nID / 256];
			if (nID % 256 < (int)Chunk.m_aRegions.size()) Chunk.m_aRegions[nID % 256].m_aPortals.push_back(n);
		}
	}
}

std::vector<std::pair<IntVec, int>> CTiledMap::GetWalkPlaces() const
{
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (int nChunk = 0; nChunk < (int)m_aWalkChunks.size(); ++nChunk)
	{
		const SWalkChunk& Chunk = m_aWalkChunks[nChunk];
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

int CTiledMap::GetSurfaceIndex(IntVec vPos, int nLevel) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y || m_aWalkChunks.empty()) return -1;
	const int nChunk = GetChunkIndex(vPos);
	const SWalkChunk& Chunk = m_aWalkChunks[nChunk];
	if (Chunk.m_aFirst.empty() || nChunk + 1 >= (int)m_aChunkSurfaceStart.size()) return -1;
	const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
	for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
	{
		if (Chunk.m_aSurfaces[n].m_nLevel == nLevel) return m_aChunkSurfaceStart[nChunk] + n;
	}
	return -1;
}

int CTiledMap::AddDestination(const std::vector<std::pair<IntVec, int>>& aPlaces)
{
	SDestination Destination;
	Destination.m_aPlaces = aPlaces;
	m_aDestinations.push_back(Destination);
	m_bWalkMapChanged = true; //its field is made with the walk map
	return (int)m_aDestinations.size() - 1;
}

void CTiledMap::UpdateField(SDestination& Destination)
{
	//Breadth first from the destination, backwards over the links: a surface gets one more than the surface its link goes to
	const uint16_t nFar = 0xFFFF;
	std::vector<uint16_t>& aDistance = Destination.m_aDistance;
	aDistance.assign(m_aChunkSurfaceStart.empty() ? 0 : m_aChunkSurfaceStart.back(), nFar);
	struct SItem { IntVec m_vTile; int m_nLevel; int m_nIndex; };
	std::vector<SItem> aQueue;
	for (const std::pair<IntVec, int>& Place : Destination.m_aPlaces)
	{
		const int nIndex = GetSurfaceIndex(Place.first, Place.second);
		if (nIndex < 0 || aDistance[nIndex] == 0) continue;
		aDistance[nIndex] = 0;
		aQueue.push_back({ Place.first, Place.second, nIndex });
	}
	for (size_t q = 0; q < aQueue.size(); ++q)
	{
		const SItem Item = aQueue[q];
		const uint16_t nNext = (uint16_t)(std::min)(aDistance[Item.m_nIndex] + 1, nFar - 1);
		for (int i = 0; i < 4; ++i)
		{
			//the surfaces of the next tile whose link comes back over this edge to this surface
			const IntVec vFrom = Item.m_vTile + s_aGuestDirections[i];
			if (vFrom.x < 0 || vFrom.x >= m_vSize.x || vFrom.y < 0 || vFrom.y >= m_vSize.y) continue;
			const int nChunk = GetChunkIndex(vFrom);
			const SWalkChunk& Chunk = m_aWalkChunks[nChunk];
			const int nTile = (vFrom.y % s_nWalkChunkSize) * s_nWalkChunkSize + vFrom.x % s_nWalkChunkSize;
			const int nBack = (i + 2) % 4;
			for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
			{
				const SWalkSurface& Surface = Chunk.m_aSurfaces[n];
				if (!Surface.HasLink(nBack) || Surface.m_aNextLevel[nBack] != Item.m_nLevel) continue;
				const int nIndex = m_aChunkSurfaceStart[nChunk] + n;
				if (aDistance[nIndex] != nFar) continue;
				aDistance[nIndex] = nNext;
				aQueue.push_back({ vFrom, Surface.m_nLevel, nIndex });
			}
		}
	}
}

void CTiledMap::PickDestination(size_t nGuest)
{
	m_Guests.m_aDestination[nGuest] = -1;
	const Vec vPos = m_Guests.m_aPos[nGuest];
	const int nIndex = GetSurfaceIndex({ (int)std::floor(vPos.x), (int)std::floor(vPos.y) }, m_Guests.m_aLevel[nGuest]);
	if (nIndex < 0) return;
	auto CanGo = [&](int nDestination)
	{
		const std::vector<uint16_t>& aDistance = m_aDestinations[nDestination].m_aDistance;
		return nIndex < (int)aDistance.size() && aDistance[nIndex] != 0 && aDistance[nIndex] != 0xFFFF;
	};
	auto GoTo = [&](int nDestination)
	{
		m_Guests.m_aDestination[nGuest] = (int16_t)nDestination;
		m_Guests.m_aSlack[nGuest] = (uint8_t)std::uniform_int_distribution<int>(0, 6)(m_Random);
	};

	//a few tries, the ones it can't get to or is at already are skipped
	if (m_Guests.m_aVisits[nGuest] > 0 && !m_aDestinations.empty())
	{
		for (int nTry = 0; nTry < 4; ++nTry)
		{
			const int nDestination = std::uniform_int_distribution<int>(0, (int)m_aDestinations.size() - 1)(m_Random);
			if (m_aDestinations[nDestination].m_bExit || !CanGo(nDestination)) continue;
			--m_Guests.m_aVisits[nGuest];
			GoTo(nDestination);
			return;
		}
	}

	//it has seen enough, or it found nothing to go to: it leaves
	if (m_nExitDestination >= 0 && CanGo(m_nExitDestination)) GoTo(m_nExitDestination);
}
void CTiledMap::CycleWalkView()
{
	m_nWalkView = (m_nWalkView + 1) % (2 + (int)m_aDestinations.size());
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
	const std::vector<uint16_t>* pField = m_nWalkView >= 2 && m_nWalkView - 2 < (int)m_aDestinations.size() ? &m_aDestinations[m_nWalkView - 2].m_aDistance : nullptr;
	int nMax = 1;
	if (pField)
	{
		for (uint16_t nDistance : *pField)
		{
			if (nDistance != 0xFFFF) nMax = (std::max)(nMax, (int)nDistance);
		}
	}
	for (const std::pair<IntVec, int>& Place : GetWalkPlaces())
	{
		const SWalkSurface* pSurface = FindWalkSurface(Place.first, Place.second);
		Color SurfaceColor;
		if (pField)
		{
			const int nIndex = GetSurfaceIndex(Place.first, Place.second);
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
	for (const SPortal& Portal : m_aPortals)
	{
		for (int k = 0; k < Portal.m_nLength; ++k)
		{
			const IntVec vPos = Portal.m_vTile + (Portal.m_nEdge == 1 ? IntVec(0, k) : IntVec(k, 0));
			const int nChunk = GetChunkIndex(vPos);
			const SWalkChunk& Chunk = m_aWalkChunks[nChunk];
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

const SWalkSurface* CTiledMap::FindWalkSurface(IntVec vPos, int nLevel) const
{
	if (vPos.x < 0 || vPos.x >= m_vSize.x || vPos.y < 0 || vPos.y >= m_vSize.y || m_aWalkChunks.empty()) return nullptr;
	const SWalkChunk& Chunk = m_aWalkChunks[GetChunkIndex(vPos)];
	if (Chunk.m_aFirst.empty()) return nullptr;
	const int nTile = (vPos.y % s_nWalkChunkSize) * s_nWalkChunkSize + vPos.x % s_nWalkChunkSize;
	for (int n = Chunk.m_aFirst[nTile]; n < Chunk.m_aFirst[nTile + 1]; ++n)
	{
		if (Chunk.m_aSurfaces[n].m_nLevel == nLevel) return &Chunk.m_aSurfaces[n];
	}
	return nullptr;
}

void CTiledMap::AddGuests(int nCount)
{
	if (m_bWalkMapChanged) UpdateWalkMap();

	//the images are shared by all the guests
	if (m_Renderer.m_aGuestLooks.empty())
	{
		const STextureRef Texture = CTexture::LoadTexture(g_sGuestImage, "", true);
		for (int nLook = 0; nLook < g_nGuestLooks; ++nLook)
		{
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(Texture);
			pSprite->SetSourceRect(IntRect(nLook * g_vGuestSize.x, 0, g_vGuestSize.x, g_vGuestSize.y));
			pSprite->SetSize(Vec((float)g_vGuestSize.x, (float)g_vGuestSize.y));
			m_Renderer.m_aGuestLooks.push_back(pSprite);
		}
	}

	if (m_nExitDestination < 0) return;
	const std::vector<std::pair<IntVec, int>> aPlaces = m_aDestinations[m_nExitDestination].m_aPlaces;
	if (aPlaces.empty()) return;
	std::uniform_real_distribution<float> Offset(0.2f, 0.8f);
	for (int n = 0; n < nCount; ++n)
	{
		const std::pair<IntVec, int>& Place = aPlaces[std::uniform_int_distribution<size_t>(0, aPlaces.size() - 1)(m_Random)];
		const Vec vPos(Place.first.x + Offset(m_Random), Place.first.y + Offset(m_Random));
		m_Guests.Add(vPos, Place.second, (uint8_t)std::uniform_int_distribution<int>(0, g_nGuestLooks - 1)(m_Random));
		m_Guests.m_aVisits.back() = (uint8_t)std::uniform_int_distribution<int>(2, 5)(m_Random);
		m_Guests.m_aLane.back() = std::uniform_real_distribution<float>(-0.25f, 0.25f)(m_Random);
		PickDestination(m_Guests.GetCount() - 1);
	}
}

bool CTiledMap::PickGuestTarget(size_t nGuest)
{
	const Vec vPos = m_Guests.m_aPos[nGuest];
	const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
	const int nLevel = m_Guests.m_aLevel[nGuest];
	const SWalkSurface* pSurface = FindWalkSurface(vTile, nLevel);
	std::uniform_real_distribution<float> Chance(0, 1);
	auto Random = [this](int nCount) { return std::uniform_int_distribution<int>(0, nCount - 1)(m_Random); };
	if (!pSurface)
	{
		m_Guests.m_aWait[nGuest] = 1;
		return true;
	}

	//how far it is from its destination
	const uint16_t nFar = 0xFFFF;
	const int nDestination = m_Guests.m_aDestination[nGuest];
	const std::vector<uint16_t>* pField = nDestination >= 0 && nDestination < (int)m_aDestinations.size() ? &m_aDestinations[nDestination].m_aDistance : nullptr;
	auto GetDistance = [&](IntVec vPos, int nLevel)
	{
		const int nIndex = GetSurfaceIndex(vPos, nLevel);
		return pField && nIndex >= 0 && nIndex < (int)pField->size() ? (*pField)[nIndex] : nFar;
	};
	const uint16_t nHere = GetDistance(vTile, nLevel);
	if (pField && nHere == 0)
	{
		if (m_aDestinations[nDestination].m_bExit) return false; //it leaves
		//it is there: it stays for a while, then goes somewhere else
		m_Guests.m_aWait[nGuest] = std::uniform_real_distribution<float>(2, 6)(m_Random);
		PickDestination(nGuest);
		return true;
	}

	const int nLast = m_Guests.m_aDirection[nGuest];
	const int nBack = nLast == -1 ? -1 : (nLast + 2) % 4;
	int nEdge = -1;
	if (nHere != nFar)
	{
		//On the way: a step that gets closer. On a wide road or a plaza there are usually two of these, it likes to go on straight,
		//so the guests stay in their lanes and spread over the road. Sometimes it goes out of the shortest way a bit, while its slack lasts
		if (Chance(m_Random) < 0.03f)
		{
			m_Guests.m_aWait[nGuest] = std::uniform_real_distribution<float>(1, 3)(m_Random);
			return true;
		}
		int aCloser[4], aOther[4];
		int nCloser = 0, nOther = 0;
		int aCrowd[4] = {};
		for (int i = 0; i < 4; ++i)
		{
			if (!pSurface->HasLink(i)) continue;
			const IntVec vNext = vTile + s_aGuestDirections[i];
			const uint16_t nNext = GetDistance(vNext, pSurface->m_aNextLevel[i]);
			const int nIndex = GetSurfaceIndex(vNext, pSurface->m_aNextLevel[i]);
			aCrowd[i] = nIndex >= 0 && nIndex < (int)m_aSurfaceCrowd.size() ? m_aSurfaceCrowd[nIndex] : 0;
			if (nNext < nHere) aCloser[nCloser++] = i;
			else if (nNext != nFar && i != nBack) aOther[nOther++] = i;
		}

		//The crowd cost: a step is chosen by a weight that gets smaller fast with the guests on that tile,
		//going on straight weighs more, so the guests keep their lanes unless their lane is crowded
		auto PickByCrowd = [&](const int* aEdges, int nEdges)
		{
			float aWeights[4];
			float fSum = 0;
			for (int k = 0; k < nEdges; ++k)
			{
				const float fFree = 1.f / (1 + aCrowd[aEdges[k]]);
				aWeights[k] = fFree * fFree * (aEdges[k] == nLast ? 3.f : aEdges[k] == nBack ? 0.2f : 1.f);
				fSum += aWeights[k];
			}
			float fPick = std::uniform_real_distribution<float>(0, fSum)(m_Random);
			for (int k = 0; k < nEdges; ++k)
			{
				fPick -= aWeights[k];
				if (fPick <= 0) return aEdges[k];
			}
			return aEdges[nEdges - 1];
		};
		int nLeastCrowd = INT_MAX, nLeastOther = INT_MAX;
		for (int k = 0; k < nCloser; ++k) nLeastCrowd = (std::min)(nLeastCrowd, aCrowd[aCloser[k]]);
		for (int k = 0; k < nOther; ++k) nLeastOther = (std::min)(nLeastOther, aCrowd[aOther[k]]);
		//a step out of the way: sometimes, or more often when the way on is crowded and the side is not
		const bool bAvoid = nOther > 0 && nCloser > 0 && nLeastCrowd >= 3 && nLeastOther + 2 <= nLeastCrowd;
		if (nOther > 0 && m_Guests.m_aSlack[nGuest] >= 2 && Chance(m_Random) < (bAvoid ? 0.5f : 0.15f))
		{
			nEdge = PickByCrowd(aOther, nOther);
			m_Guests.m_aSlack[nGuest] -= 2; //one step away and one back
		}
		else if (nCloser > 0)
		{
			nEdge = PickByCrowd(aCloser, nCloser);
		}
	}
	else
	{
		//no destination, or no way there: it walks around, and sometimes chooses an other place
		if (Chance(m_Random) < 0.1f) PickDestination(nGuest);
		if (Chance(m_Random) < 0.15f)
		{
			m_Guests.m_aWait[nGuest] = std::uniform_real_distribution<float>(1, 4)(m_Random);
			return true;
		}
		int aEdges[4];
		int nEdges = 0;
		for (int i = 0; i < 4; ++i)
		{
			if (pSurface->HasLink(i)) aEdges[nEdges++] = i;
		}
		if (nEdges > 0)
		{
			//it likes to go on straight, and rarely turns back
			nEdge = aEdges[Random(nEdges)];
			if (nLast != -1 && pSurface->HasLink(nLast) && Chance(m_Random) < 0.6f) nEdge = nLast;
			else if (nEdge == nBack && nEdges > 1) nEdge = aEdges[Random(nEdges)];
		}
	}
	if (nEdge == -1)
	{
		m_Guests.m_aWait[nGuest] = 1;
		return true;
	}
	m_Guests.m_aDirection[nGuest] = (int8_t)nEdge;

	//A point of the next tile in its lane: somewhere along the way, and to the side by its lane, so the guests don't walk in one line.
	//From a point inside this tile the way goes over the shared edge only, not through a third tile
	const IntVec vDirection = s_aGuestDirections[nEdge];
	const float fAlong = std::uniform_real_distribution<float>(0.25f, 0.75f)(m_Random);
	const float fSide = (std::min)((std::max)(0.5f + m_Guests.m_aLane[nGuest] + std::uniform_real_distribution<float>(-0.1f, 0.1f)(m_Random), 0.15f), 0.85f);
	Vec vInTile; //right of the direction (x,y) is (-y,x)
	switch (nEdge)
	{
	case 0: vInTile = Vec(fSide, fAlong); break;
	case 1: vInTile = Vec(fAlong, fSide); break;
	case 2: vInTile = Vec(1 - fSide, fAlong); break;
	default: vInTile = Vec(fAlong, 1 - fSide); break;
	}
	const IntVec vNext = vTile + vDirection;
	m_Guests.m_aTarget[nGuest] = Vec(vNext.x + vInTile.x, vNext.y + vInTile.y);
	m_Guests.m_aTargetLevel[nGuest] = pSurface->m_aNextLevel[nEdge];
	return true;
}

void CTiledMap::CountCrowd()
{
	//where they are, and where they go: the ones coming there will be there soon
	m_aSurfaceCrowd.assign(m_aChunkSurfaceStart.empty() ? 0 : m_aChunkSurfaceStart.back(), 0);
	for (size_t i = 0; i < m_Guests.GetCount(); ++i)
	{
		const Vec vPos = m_Guests.m_aPos[i], vTarget = m_Guests.m_aTarget[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const int nIndex = GetSurfaceIndex(vTile, m_Guests.m_aLevel[i]);
		if (nIndex >= 0 && m_aSurfaceCrowd[nIndex] < 0xFFFF) ++m_aSurfaceCrowd[nIndex];
		if (vTargetTile == vTile) continue;
		const int nTarget = GetSurfaceIndex(vTargetTile, m_Guests.m_aTargetLevel[i]);
		if (nTarget >= 0 && m_aSurfaceCrowd[nTarget] < 0xFFFF) ++m_aSurfaceCrowd[nTarget];
	}

	//the guests by tiles: counted on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = m_vSize.x * m_vSize.y;
	const int nCount = (int)m_Guests.GetCount();
	m_aBucketStart.assign(nTiles + 1, 0);
	m_aBucketGuests.resize(nCount);
	std::vector<int> aTiles(nCount);
	for (int i = 0; i < nCount; ++i)
	{
		const Vec vPos = m_Guests.m_aPos[i];
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), m_vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), m_vSize.y - 1);
		aTiles[i] = y * m_vSize.x + x;
		++m_aBucketStart[aTiles[i] + 1];
	}
	for (int n = 0; n < nTiles; ++n) m_aBucketStart[n + 1] += m_aBucketStart[n];
	std::vector<int> aNext(m_aBucketStart.begin(), m_aBucketStart.end() - 1);
	for (int i = 0; i < nCount; ++i) m_aBucketGuests[aNext[aTiles[i]]++] = i;
}

void CTiledMap::SeparateGuests()
{
	//Each guest looks at the ones on its tile and the 8 around it, on the same level, and steps away from the ones that are too close.
	//A push never takes it to an other tile, so it stays on its road
	const float fRadius = 0.25f; //in tiles
	const float fPush = 0.8f * (float)GetGameFrame(); //tiles per second, when they are at the same place
	const int nMaxLooks = 24; //in a big crowd it doesn't look at everyone
	const int nCount = (int)m_Guests.GetCount();
	if ((int)m_aBucketGuests.size() != nCount) return;
	for (int i = 0; i < nCount; ++i)
	{
		Vec& vPos = m_Guests.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const int nLevel = m_Guests.m_aLevel[i];
		float fPushX = 0, fPushY = 0;
		int nLooks = 0;
		for (int dy = -1; dy <= 1 && nLooks < nMaxLooks; ++dy)
		{
			for (int dx = -1; dx <= 1 && nLooks < nMaxLooks; ++dx)
			{
				const IntVec vOther = vTile + IntVec(dx, dy);
				if (vOther.x < 0 || vOther.x >= m_vSize.x || vOther.y < 0 || vOther.y >= m_vSize.y) continue;
				const int nTile = vOther.y * m_vSize.x + vOther.x;
				for (int b = m_aBucketStart[nTile]; b < m_aBucketStart[nTile + 1] && nLooks < nMaxLooks; ++b)
				{
					const int j = m_aBucketGuests[b];
					if (j == i || m_Guests.m_aLevel[j] != nLevel) continue;
					++nLooks;
					float ox = vPos.x - m_Guests.m_aPos[j].x, oy = vPos.y - m_Guests.m_aPos[j].y;
					float fDistance = std::sqrt(ox * ox + oy * oy);
					if (fDistance >= fRadius) continue;
					if (fDistance < 0.001f)
					{
						//at the same place: they go to opposite sides, by their index
						const float fAngle = (float)((i < j ? i : j) % 8) * 0.785f;
						ox = std::cos(fAngle) * (i < j ? 1.f : -1.f);
						oy = std::sin(fAngle) * (i < j ? 1.f : -1.f);
						fDistance = 1;
					}
					const float fStrength = (fRadius - (std::min)(fDistance, fRadius)) / fRadius;
					fPushX += ox / fDistance * fStrength;
					fPushY += oy / fDistance * fStrength;
				}
			}
		}
		if (fPushX == 0 && fPushY == 0) continue;
		const float fLength = std::sqrt(fPushX * fPushX + fPushY * fPushY);
		const float fScale = fPush * (std::min)(fLength, 1.f) / fLength;
		//a push that would take it over an edge is dropped on that axis, its own walking still can
		const float x = vPos.x + fPushX * fScale, y = vPos.y + fPushY * fScale;
		if ((int)std::floor(x) == vTile.x) vPos.x = x;
		if ((int)std::floor(y) == vTile.y) vPos.y = y;
	}
}

void CTiledMap::UpdateGuests()
{
	if (m_bWalkMapChanged) UpdateWalkMap();
	if (GetGameFrame() <= 0)
	{
		//paused: they only have to be drawn
		ShowGuests();
		return;
	}

	//new guests come at the exits
	m_fGuestArrival += m_fGuestArrivalRate * (float)GetGameFrame();
	if (m_fGuestArrival >= 1)
	{
		const int nNew = (int)m_fGuestArrival;
		m_fGuestArrival -= nNew;
		AddGuests(nNew);
	}
	CountCrowd();

	std::vector<size_t> aLeaving;
	const float fFrame = (float)GetGameFrame();
	const float fStep = g_fGuestSpeed * fFrame;
	const size_t nCount = m_Guests.GetCount();
	for (size_t i = 0; i < nCount; ++i)
	{
		if (m_Guests.m_aWait[i] > 0)
		{
			m_Guests.m_aWait[i] -= fFrame;
			continue;
		}

		Vec& vPos = m_Guests.m_aPos[i];
		const Vec vTarget = m_Guests.m_aTarget[i];
		const float dx = vTarget.x - vPos.x, dy = vTarget.y - vPos.y;
		const float fDistance = std::sqrt(dx * dx + dy * dy);
		const IntVec vOldTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		if (fDistance <= fStep)
		{
			vPos = vTarget;
			m_Guests.m_aLevel[i] = m_Guests.m_aTargetLevel[i];
			if (!PickGuestTarget(i)) aLeaving.push_back(i);
		}
		else
		{
			vPos = Vec(vPos.x + dx / fDistance * fStep, vPos.y + dy / fDistance * fStep);
			//over the edge it is on the surface of the target
			if (IntVec((int)std::floor(vPos.x), (int)std::floor(vPos.y)) != vOldTile) m_Guests.m_aLevel[i] = m_Guests.m_aTargetLevel[i];
		}
	}

	//from the back, so the ones moved to their places are not on the list any more
	for (auto it = aLeaving.rbegin(); it != aLeaving.rend(); ++it) m_Guests.Remove(*it);
	if (!aLeaving.empty()) CountCrowd(); //the buckets have the old indices

	SeparateGuests();
	ShowGuests();
}

void CTiledMap::ShowGuests()
{
	//sorted by tiles: count them on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = m_vSize.x * m_vSize.y;
	const size_t nCount = m_Guests.GetCount();
	std::vector<int>& aStart = m_Renderer.m_aGuestTileStart;
	aStart.assign(nTiles + 1, 0);
	std::vector<int> aTiles(nCount);
	for (size_t i = 0; i < nCount; ++i)
	{
		const Vec vPos = m_Guests.m_aPos[i];
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), m_vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), m_vSize.y - 1);
		aTiles[i] = y * m_vSize.x + x;
		++aStart[aTiles[i] + 1];
	}
	for (int n = 0; n < nTiles; ++n) aStart[n + 1] += aStart[n];

	std::vector<SGuestSprite>& aSprites = m_Renderer.m_aGuestSprites;
	aSprites.resize(nCount);
	std::vector<int> aNext(aStart.begin(), aStart.end() - 1);
	for (size_t i = 0; i < nCount; ++i)
	{
		const int nTile = aTiles[i];
		const Vec vPos = m_Guests.m_aPos[i];
		const float u = vPos.x - (nTile % m_vSize.x), v = vPos.y - (nTile / m_vSize.x);
		const SWalkSurface* pSurface = FindWalkSurface({ nTile % m_vSize.x, nTile / m_vSize.x }, m_Guests.m_aLevel[i]);

		SGuestSprite& Sprite = aSprites[aNext[nTile]++];
		Sprite.m_fX = u;
		Sprite.m_fY = v;
		Sprite.m_nHeight = (int)std::lround((pSurface ? pSurface->GetHeight(u, v) : m_Guests.m_aLevel[i]) * 16);
		Sprite.m_nLook = m_Guests.m_aLook[i];
	}
}
