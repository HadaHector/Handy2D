#include "TiledMapRenderer.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include "SplashGame.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
	const int g_nMinZoom = -2;
	const int g_nMaxZoom = 1;

	//how the things that aren't pipes look in the underground view
	Color GetUndergroundColor(const SSpriteData& Sprite, int nSlot)
	{
		auto Tint = [&](int r, int g, int b) { return Color((unsigned char)(Sprite.m_Color.r * r / 255), (unsigned char)(Sprite.m_Color.g * g / 255), (unsigned char)(Sprite.m_Color.b * b / 255), Sprite.m_Color.a); };
		if (Sprite.m_sData == "selector" || Sprite.m_sData == "ghost" || nSlot == STileSpriteData::Grid) return Sprite.m_Color;
		if (nSlot == STileSpriteData::Ground)
		{
			if (Sprite.m_sData == "pool" || Sprite.m_sData == "poolpart") return Tint(150, 150, 150);
			if (Sprite.m_sData == "road") return Tint(100, 95, 90);
			return Tint(150, 80, 110); //the grass gets brown
		}
		if (nSlot >= STileSpriteData::Cliff0 && nSlot <= STileSpriteData::Cliff3) return Tint(110, 105, 100);
		Color Faint = Sprite.m_Color;
		Faint.a = 60;
		return Faint;
	}
}

namespace
{
	std::vector<STileSpriteData::ETileSpriteSlot> g_aSlotRenderOrder[4] =
	{
		{ STileSpriteData::Cliff3, STileSpriteData::Cliff0, STileSpriteData::Cliff2, STileSpriteData::Cliff1, STileSpriteData::Ground, STileSpriteData::Grid, STileSpriteData::Side3, STileSpriteData::Side0, STileSpriteData::Support0, STileSpriteData::SmallObject0, STileSpriteData::SmallObject3, STileSpriteData::Support3, STileSpriteData::Support1, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Pipe, STileSpriteData::Guest, STileSpriteData::SmallObject1, STileSpriteData::SmallObject2, STileSpriteData::Support2, STileSpriteData::Side2, STileSpriteData::Side1 },
		{ STileSpriteData::Cliff2, STileSpriteData::Cliff3, STileSpriteData::Cliff1, STileSpriteData::Cliff0, STileSpriteData::Ground, STileSpriteData::Grid, STileSpriteData::Side2, STileSpriteData::Side3, STileSpriteData::Support3, STileSpriteData::SmallObject3, STileSpriteData::SmallObject2, STileSpriteData::Support2, STileSpriteData::Support0, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Pipe, STileSpriteData::Guest, STileSpriteData::SmallObject0, STileSpriteData::SmallObject1, STileSpriteData::Support1, STileSpriteData::Side1, STileSpriteData::Side0 },
		{ STileSpriteData::Cliff1, STileSpriteData::Cliff2, STileSpriteData::Cliff0, STileSpriteData::Cliff3, STileSpriteData::Ground, STileSpriteData::Grid, STileSpriteData::Side1, STileSpriteData::Side2, STileSpriteData::Support2, STileSpriteData::SmallObject2, STileSpriteData::SmallObject1, STileSpriteData::Support1, STileSpriteData::Support3, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Pipe, STileSpriteData::Guest, STileSpriteData::SmallObject3, STileSpriteData::SmallObject0, STileSpriteData::Support0, STileSpriteData::Side0, STileSpriteData::Side3 },
		{ STileSpriteData::Cliff0, STileSpriteData::Cliff1, STileSpriteData::Cliff3, STileSpriteData::Cliff2, STileSpriteData::Ground, STileSpriteData::Grid, STileSpriteData::Side0, STileSpriteData::Side1, STileSpriteData::Support1, STileSpriteData::SmallObject1, STileSpriteData::SmallObject0, STileSpriteData::Support0, STileSpriteData::Support2, STileSpriteData::SupportMiddle, STileSpriteData::Object, STileSpriteData::Pipe, STileSpriteData::Guest, STileSpriteData::SmallObject2, STileSpriteData::SmallObject3, STileSpriteData::Support3, STileSpriteData::Side3, STileSpriteData::Side2 }
	};
}

void CTiledMapRenderer::SetSize(IntVec vSize)
{
	m_vSize = vSize;
	m_aTiles.resize(vSize.x * vSize.y);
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
	const bool bUnderground = m_bUnderground && !bPreview;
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

	if (!bPreview)
	{
		m_aSpritesUnderCursor.clear();
		m_nGuestUnderCursor = 0;
	}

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
						if (!bUnderground) RenderGuests(Layer, y * m_vSize.x + x, vTilePos, nRotation, nFrom, nTo, bPreview);
						continue;
					}
					if (g_aSlotRenderOrder[nRotation][slot] == STileSpriteData::Grid && !bUnderground) continue;
					if (g_aSlotRenderOrder[nRotation][slot] == STileSpriteData::Pipe && bUnderground) continue; //they are drawn at the end
					std::vector<SSpriteData>& aTiles = Tile.m_aSprites[g_aSlotRenderOrder[nRotation][slot]];
					for (unsigned int i = 0; i < aTiles.size(); ++i)
					{
						if (aTiles[i].m_nSortHeight < nFrom || aTiles[i].m_nSortHeight >= nTo) continue;

						if (aTiles[i].m_sData == "pipeunder") continue;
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

						pSprite->SetColor(bUnderground ? GetUndergroundColor(aTiles[i], nSlot) : aTiles[i].m_Color); //always set: the sprite objects are shared between the tiles
						pSprite->Render(Layer, vRenderPos);
						vRenderPos += pSprite->GetPos(); //Render adds it too

						IntRect Rect;
						Rect.SetPos(vRenderPos);
						Rect.SetSize(pSprite->GetSize());
						IntVec vMousePos = ScreenToView(Input::GetMousePos());
						if (!bPreview && !bGhost && nSlot != STileSpriteData::Grid && Rect.IsInside(vMousePos))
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

	if (bUnderground) RenderUnderground(Layer, View, { nFromX,nFromY }, { nToX,nToY }, { nIncX,nIncY });
}

void CTiledMapRenderer::RenderUnderground(const CRenderLayer& Layer, const SMapView& View, IntVec vFrom, IntVec vTo, IntVec vStep)
{
	auto Draw = [&](IntVec vTile, const SSpriteData& Data)
	{
		const IntVec vTilePos = GetTileScreenCoordPixel(vTile * nTilePixels, View.m_nRotation) + View.m_vOrigin;
		if (vTilePos.x < -192 || vTilePos.x > Layer.GetRect().GetBottomRight().x + 128) return;
		const std::shared_ptr<CImageSprite>& pSprite = Data.m_aSprites[(View.m_nRotation + Data.m_nRotation) % Data.m_aSprites.size()];
		pSprite->SetColor(Data.m_Color);
		pSprite->Render(Layer, vTilePos - IntVec(0, Data.m_nHeight));
	};
	for (int y = vFrom.y; y != vTo.y; y += vStep.y)
	{
		for (int x = vFrom.x; x != vTo.x; x += vStep.x)
		{
			for (const SSpriteData& Data : m_aTiles[y * m_vSize.x + x].m_aSprites[STileSpriteData::Pipe]) Draw({ x,y }, Data);
		}
	}
	for (const auto& Item : m_aOverlay) Draw(Item.first, Item.second);
}

void CTiledMapRenderer::RenderGuests(const CRenderLayer& Layer, int nTile, IntVec vTilePos, int nRotation, int nFrom, int nTo, bool bPreview)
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
		if (Sprite.m_nHeight < nFrom || Sprite.m_nHeight >= nTo || Sprite.m_nLook >= (Sprite.m_bStaff ? m_aStaffLooks : m_aGuestLooks).size()) continue;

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
		const SGuestSprite& Sprite = *aPlaces[i].m_pSprite;
		const std::shared_ptr<CImageSprite>& pLook = (Sprite.m_bStaff ? m_aStaffLooks : m_aGuestLooks)[Sprite.m_nLook];
		const Vec vSize = pLook->GetSize();
		pLook->SetPos(Vec(std::round(aPlaces[i].m_fX) - std::floor(vSize.x / 2), std::round(aPlaces[i].m_fY) - vSize.y + 1));
		pLook->Render(Layer, Vec((float)vTilePos.x, (float)vTilePos.y));

		//the one drawn last is in front
		if (bPreview) continue;
		const IntRect Rect((int)(vTilePos.x + pLook->GetPos().x), (int)(vTilePos.y + pLook->GetPos().y), (int)vSize.x, (int)vSize.y);
		if (Rect.IsInside(ScreenToView(Input::GetMousePos()))) 
		{
			m_nGuestUnderCursor = Sprite.m_nGuest; //0 for the staff
			m_nSpritesBelowGuest = m_aSpritesUnderCursor.size();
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
						if (i >= (int)m_nSpritesBelowGuest) m_nGuestUnderCursor = 0; //something is in front of the guest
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
	Sprite.m_sData = "ghost";
	Sprite.m_Color = Color(255, 255, 255, 128);
	for (std::shared_ptr<CImageSprite>& pSprite : Sprite.m_aSprites)
	{
		pSprite = MakeGhostSprite(*pSprite);
	}
	AddSprite(vTile, eSlot, Sprite);
	if (m_aGhostTiles.empty() || m_aGhostTiles.back() != vTile) m_aGhostTiles.push_back(vTile);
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
	for (const IntVec& vTile : m_aGhostTiles)
	{
		for (int i = 0; i < STileSpriteData::LAST; ++i)
		{
			RemoveSprites(vTile, (STileSpriteData::ETileSpriteSlot)i, "ghost");
		}
	}
	m_aGhostTiles.clear();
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
