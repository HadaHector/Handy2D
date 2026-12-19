#pragma once
#include "Core/Geometry.h"

struct SDL_Texture;

//A picture that can be drawn into instead of the screen, then drawn to the screen in any size.
class CRenderTarget
{
public:
	CRenderTarget() {}
	~CRenderTarget();
	CRenderTarget(const CRenderTarget&) = delete;
	CRenderTarget& operator=(const CRenderTarget&) = delete;

	//Everything is drawn into the picture from now until End, it starts with the clear color. bSmooth: mix the pixels when its size is changed.
	//false: a picture of this size is not possible, the drawing still goes to the screen
	bool Begin(IntVec vSize, bool bSmooth);
	void End();
	void Draw(const IntRect& Dest) const;

	static int GetMaxSize(); //the largest width and height
private:
	SDL_Texture* m_pTexture = nullptr;
	IntVec m_vSize;
	bool m_bSmooth = false;
};
