#include "RenderTarget.h"
#include "Core/sdlmanager.h"
#include "SDL.h"
#include <algorithm>
#include <string>

CRenderTarget::~CRenderTarget()
{
	if (m_pTexture) SDL_DestroyTexture(m_pTexture);
}

int CRenderTarget::GetMaxSize()
{
	SDL_RendererInfo Info;
	if (SDL_GetRendererInfo(SDLManager::Instance.GetRenderer(), &Info) != 0) return 0;
	if (Info.max_texture_width <= 0 || Info.max_texture_height <= 0) return 4096; //it doesn't know its limit
	return (std::min)(Info.max_texture_width, Info.max_texture_height);
}

bool CRenderTarget::Begin(IntVec vSize, bool bSmooth)
{
	SDL_Renderer* pRenderer = SDLManager::Instance.GetRenderer();
	if (!m_pTexture || m_vSize != vSize || m_bSmooth != bSmooth)
	{
		if (m_pTexture) SDL_DestroyTexture(m_pTexture);

		//SDL reads this setting when the texture is created, the other textures need the original
		const char* sHint = SDL_GetHint(SDL_HINT_RENDER_SCALE_QUALITY);
		const std::string sOldHint = sHint ? sHint : "0";
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, bSmooth ? "1" : "0");
		m_pTexture = SDL_CreateTexture(pRenderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, vSize.x, vSize.y);
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, sOldHint.c_str());
		if (!m_pTexture) return false;

		SDL_SetTextureBlendMode(m_pTexture, SDL_BLENDMODE_NONE); //it covers everything below it
		m_vSize = vSize;
		m_bSmooth = bSmooth;
	}

	if (SDL_SetRenderTarget(pRenderer, m_pTexture) != 0) return false;
	SDL_RenderClear(pRenderer);
	return true;
}

void CRenderTarget::End()
{
	SDL_SetRenderTarget(SDLManager::Instance.GetRenderer(), nullptr);
}

void CRenderTarget::Draw(const IntRect& Dest) const
{
	if (!m_pTexture) return;
	const SDL_Rect Rect = Dest;
	SDL_RenderCopy(SDLManager::Instance.GetRenderer(), m_pTexture, nullptr, &Rect);
	SDLManager::drawnum++;
}
