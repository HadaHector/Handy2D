#include <algorithm>
#include "SDL.h"
#include "SDL_ttf.h"
#include "Sprite.h"
#include "Core/SDLManager.h"
#include "Font.h"


//CSprite

SDL_Rect CSprite::GetRect()
{
	SDL_Rect Rect;
	Rect.x = (int)roundf(m_Position.x);
	Rect.y = (int)roundf(m_Position.y);
	Rect.w = (int)roundf(m_Size.x);
	Rect.h = (int)roundf(m_Size.y);
	return Rect;
}

//CImageSprite

CImageSprite::CImageSprite() { SDLManager::spritenum++; }

CImageSprite::~CImageSprite() { SDLManager::spritenum--; }

void CImageSprite::Render(const CRenderLayer& Layer, Vec vOffset)
{
	SDL_Rect Rect = GetRect();
	Rect.x += (int)vOffset.x;
	Rect.y += (int)vOffset.y;
	SDL_Rect Rect2 = Layer.GetRect();
	if (!SDL_HasIntersection(&Rect2, &Rect)) return;

	if (!m_pTexture) return;
	auto pTextureShared = m_pTexture.lock();
	auto pData = pTextureShared.get()->GetTexture();
	const IntVec vOriginalSize = HasSourceRect() ? m_SourceRect.GetSize() : pTextureShared->GetSize();

	SDL_Rect Result;
	SDL_IntersectRect(&Rect, &Rect2, &Result);

	SDL_Rect Src;
	Src.x = Rect.x < Rect2.x ? Rect2.x - Rect.x : 0;
	Src.y = Rect.y < Rect2.y ? Rect2.y - Rect.y : 0;
	Src.x = (int)(Src.x * vOriginalSize.x / m_Size.x);
	Src.y = (int)(Src.y *vOriginalSize.y / m_Size.y);
	const IntVec vFramePos = GetFramePos();
	Src.x += vFramePos.x;
	Src.y += vFramePos.y;
	Src.w = (int)(Result.w * (vOriginalSize.x / m_Size.x));
	Src.h = (int)(Result.h * (vOriginalSize.y / m_Size.y));

	RenderTexture(pData, Src, Result);
	SDLManager::drawnum++;
}

IntVec CImageSprite::GetFramePos() const
{
	IntVec vPos = m_SourceRect.GetUpperLeft();
	if (m_nFrames > 1 && m_fFrameTime > 0)
	{
		const int nFrame = (int)(fmod(Time::full, m_nFrames * m_fFrameTime) / m_fFrameTime);
		vPos.x += (nFrame % m_nFrames) * m_SourceRect.GetSize().x;
	}
	return vPos;
}

void CImageSprite::RenderTexture(SDL_Texture* pTexture, const SDL_Rect& Src, const SDL_Rect& Dest) const
{
	const bool bTinted = m_Color.r != 255 || m_Color.g != 255 || m_Color.b != 255 || m_Color.a != 255;
	if (bTinted)
	{
		SDL_SetTextureColorMod(pTexture, m_Color.r, m_Color.g, m_Color.b);
		SDL_SetTextureAlphaMod(pTexture, m_Color.a);
	}

	SDL_RenderCopy(SDLManager::Instance.GetRenderer(), pTexture, &Src, &Dest);

	if (bTinted)
	{
		//SDL keeps the tint in the texture, and other sprites use the same one
		SDL_SetTextureColorMod(pTexture, 255, 255, 255);
		SDL_SetTextureAlphaMod(pTexture, 255);
	}
}

void CImageSprite::SetTexture(STextureRef pTexture)
{
	if (m_pTexture == pTexture) return;
	m_pTexture = pTexture;
}

STextureRef CImageSprite::GetTexture()
{
	return m_pTexture;
}

//CFrameSprite

void CFrameSprite::Render(const CRenderLayer& Layer, Vec vOffset)
{
	auto pTexture = m_pTexture.lock();
	if (!pTexture) return;

	SDL_Rect Dest = GetRect();
	Dest.x += (int)vOffset.x;
	Dest.y += (int)vOffset.y;
	const IntVec vSrc = GetFramePos();
	const IntVec vSrcSize = HasSourceRect() ? m_SourceRect.GetSize() : pTexture->GetSize();

	//the corners are cut if there is no place for them
	const int nBorderX = (std::min)(m_nBorder, (std::min)(Dest.w, vSrcSize.x) / 2);
	const int nBorderY = (std::min)(m_nBorder, (std::min)(Dest.h, vSrcSize.y) / 2);

	const int aSrcX[4] = { 0, nBorderX, vSrcSize.x - nBorderX, vSrcSize.x };
	const int aSrcY[4] = { 0, nBorderY, vSrcSize.y - nBorderY, vSrcSize.y };
	const int aDestX[4] = { 0, nBorderX, Dest.w - nBorderX, Dest.w };
	const int aDestY[4] = { 0, nBorderY, Dest.h - nBorderY, Dest.h };

	for (int y = 0; y < 3; ++y)
	{
		for (int x = 0; x < 3; ++x)
		{
			const SDL_Rect SrcPart = { vSrc.x + aSrcX[x], vSrc.y + aSrcY[y], aSrcX[x + 1] - aSrcX[x], aSrcY[y + 1] - aSrcY[y] };
			const SDL_Rect DestPart = { Dest.x + aDestX[x], Dest.y + aDestY[y], aDestX[x + 1] - aDestX[x], aDestY[y + 1] - aDestY[y] };
			if (SrcPart.w <= 0 || SrcPart.h <= 0 || DestPart.w <= 0 || DestPart.h <= 0) continue;
			RenderTexture(pTexture->GetTexture(), SrcPart, DestPart);
			SDLManager::drawnum++;
		}
	}
}

//CAnimSprite

CAnimSprite::~CAnimSprite() { SDLManager::spritenum--; }

void CAnimSprite::Render(const CRenderLayer& Layer, Vec vOffset)
{
	int nFrame = m_nFrame;
	if (m_frametime != 0.0f)
	{
		m_clock = fmod(m_clock + Time::frame, m_nRows*m_nCols*m_frametime);
		nFrame = (int)floor(m_clock / m_frametime);
	}
	int nRow = nFrame / m_nCols;
	int nCol = nFrame % m_nCols;

	if (!m_pTexture) return;
	auto pTextureShared = m_pTexture.lock();
	auto pData = pTextureShared.get()->GetTexture();

	SDL_Rect FromRect;
	FromRect.x = (int) (nCol * m_TileSize.x);
	FromRect.y = (int) (nRow * m_TileSize.y);
	FromRect.w = (int) m_TileSize.x;
	FromRect.h = (int) m_TileSize.y;

	SDL_Rect Rect = GetRect();
	Rect.x += (int) vOffset.x;
	Rect.y += (int) vOffset.y;
	SDL_Rect Rect2 = Layer.GetRect();
	if (!SDL_HasIntersection(&Rect2, &Rect)) return;


	SDL_Rect Result;
	SDL_IntersectRect(&Rect, &Rect2, &Result);

	SDL_Rect Src;
	Src.x = Rect.x < Rect2.x ? Rect2.x - Rect.x : 0;
	Src.y = Rect.y < Rect2.y ? Rect2.y - Rect.y : 0;
	Src.x = (int)(Src.x * m_TileSize.x / m_Size.x);
	Src.y = (int)(Src.y * m_TileSize.y / m_Size.y);
	Src.x += FromRect.x;
	Src.y += FromRect.y;
	Src.w = (int)(FromRect.w * (Result.w / m_Size.x));
	Src.h = (int)(FromRect.h * (Result.h / m_Size.y));


	RenderTexture(pData, Src, Result);
	SDLManager::drawnum++;

}

void CAnimSprite::SetTexture(STextureRef pTexture)
{
	CImageSprite::SetTexture(pTexture);
	RefreshTileSizes();
}

void CAnimSprite::RefreshTileSizes()
{
	if (!m_pTexture) return;
	auto pTex = m_pTexture.lock();
	m_Size = pTex->GetSize();
	m_TileSize.x = m_Size.x / m_nCols;
	m_TileSize.y = m_Size.y / m_nRows;
}

//CTextSprite

void CTextSprite::Render(const CRenderLayer & Layer, Vec vOffset)
{
	if (!m_pFont) return;

	if (m_bChanged)
	{
		m_bChanged = false;
		m_bCreateError = false;
		SDL_Surface* pSurface = TTF_RenderUTF8_Blended(m_pFont, m_sText.c_str(), m_Color);
		if (pSurface)
		{
			m_TextSize.x = (float) pSurface->w;
			m_TextSize.y = (float) pSurface->h;
			if (m_pTextTexture)
			{
				SDL_DestroyTexture(m_pTextTexture);
			}
			m_pTextTexture = SDL_CreateTextureFromSurface(SDLManager::Instance.GetRenderer(), pSurface);
			SDL_FreeSurface(pSurface);
		}
		else
		{
			m_bCreateError = true;
		}
	}
	if (m_bCreateError) return;

	SDL_Rect Rect = GetRect();
	SDL_Rect Src = { 0, 0, (int)m_TextSize.x, (int)m_TextSize.y };
	//egyelore egyfele mod van: kozepre igazit, ha tul kicsi
	//majd kesobb lehetne tobb align
	if (Rect.w > m_TextSize.x)
	{
		Rect.x += (int) ((Rect.w - m_TextSize.x) * m_fAlignX);
		Rect.w = (int) m_TextSize.x;
	}
	else //too long, the end that is away from the alignment is cut off
	{
		Src.x = (int)((m_TextSize.x - Rect.w) * m_fAlignX);
		Src.w = Rect.w;
	}
	if (Rect.h > m_TextSize.y)
	{
		Rect.y += (int)((Rect.h - m_TextSize.y) * m_fAlignY);
		Rect.h = (int) m_TextSize.y;
	}
	else
	{
		Src.y = (int)((m_TextSize.y - Rect.h) * m_fAlignY);
		Src.h = Rect.h;
	}
	SDL_RenderCopy(SDLManager::Instance.GetRenderer(), m_pTextTexture, &Src, &Rect);
	SDLManager::drawnum++;
}

CTextSprite::~CTextSprite()
{
	SDL_DestroyTexture(m_pTextTexture);
}

void CTextSprite::SetFont(const std::string& sFont, int nFontSize)
{
	m_sFont = sFont;
	m_nFontSize = nFontSize;
	m_pFont = FontCache::Instance.GetFont(sFont, nFontSize)->m_pFont;
	m_bChanged = true;
}