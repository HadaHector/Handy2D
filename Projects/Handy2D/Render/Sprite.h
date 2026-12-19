#pragma once
#include <memory>
#include "Core/Macros.h"
#include "Texture.h"
#include "Core/Geometry.h"
#include "RenderLayer.h"
#include "Core/Color.h"

class CRenderLayer;

class CSprite
{
public:
	CSprite() {}
	virtual ~CSprite() {}
	virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec()) {}


	Vec GetPos() { return m_Position; }
	void SetPos(Vec Pos) { m_Position = Pos; }
	void SetPos(float x, float y) { m_Position = { x,y }; }
	void SetPosX(float x) { m_Position.x = x; }
	void SetPosY(float y) { m_Position.y = y; }
	void Move(Vec Delta) { m_Position += Delta; }

	Vec GetSize() { return m_Size; }
	void SetSize(Vec Pos) { m_Size = Pos; }
	void SetSize(float x, float y) { m_Size = { x,y }; }
	void SetSizeX(float x) { m_Size.x = x; }
	void SetSizeY(float y) { m_Size.y = y; }

	SDL_Rect GetRect();

protected:
	Vec m_Position, m_Size;
};

POINTER_TYPEDEFS(Sprite)


class CImageSprite : public CSprite
{
public:
	CImageSprite();
	virtual ~CImageSprite();
	virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec());

	virtual void SetTexture(STextureRef pTexture);
	virtual STextureRef GetTexture();

	//the part of the texture to draw, an empty rectangle means the whole texture. It doesn't change the size of the sprite.
	//(CAnimSprite doesn't use it, it has its rows and columns)
	void SetSourceRect(const IntRect& Rect) { m_SourceRect = Rect; }
	const IntRect& GetSourceRect() const { return m_SourceRect; }
	bool HasSourceRect() const { return m_SourceRect.GetSize() != IntVec(0, 0); }

	//Simple looping animation: the frames are next to each other in the texture, the source rect is the first one.
	//It uses the time since the start of the game, so every sprite with the same frames is in step, and they can be drawn many times in a frame.
	void SetFrames(int nFrames, double fFrameTime) { m_nFrames = nFrames; m_fFrameTime = fFrameTime; }
	int GetFrames() const { return m_nFrames; }
	double GetFrameTime() const { return m_fFrameTime; }
	IntVec GetFramePos() const; //upper left corner of the current frame in the texture

	//tint: the image is multiplied by this color (also the alpha), white leaves it as it is
	void SetColor(Color color) { m_Color = color; }
	Color GetColor() const { return m_Color; }

protected:
	void RenderTexture(SDL_Texture* pTexture, const SDL_Rect& Src, const SDL_Rect& Dest) const; //draws it with the tint

	STextureRef m_pTexture;
	IntRect m_SourceRect;
	int m_nFrames = 1;
	double m_fFrameTime = 0; //in seconds
	Color m_Color = { 255,255,255,255 };
};

POINTER_TYPEDEFS(ImageSprite)

//9-slice: the corners keep their size, the edges and the middle are stretched between them
class CFrameSprite : public CImageSprite
{
public:
	virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec()) override;
	void SetBorder(int nBorder) { m_nBorder = nBorder; } //size of the corners in the image, in pixels
private:
	int m_nBorder = 0;
};

POINTER_TYPEDEFS(FrameSprite)

class CAnimSprite : public CImageSprite
{
public:
	virtual ~CAnimSprite();

	virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec());
	void SetTexture(STextureRef pTexture);
	void SetRowsAndCols(int row, int col)
	{
		m_nRows = row;
		m_nCols = col;
		RefreshTileSizes();
	}
	void SetFrameTime(double time)
	{
		m_frametime = time;
	}
	void SetFrame(int n)
	{
		m_nFrame = n;
	}
private:
	void RefreshTileSizes();

	int m_nRows = 1, m_nCols = 1;
	Vec m_TileSize;
	double m_clock = 0, m_frametime = 0;
	int m_nFrame = 0;
};

POINTER_TYPEDEFS(AnimSprite)

struct _TTF_Font;



class CTextSprite : public CSprite
{
public:
	virtual ~CTextSprite();

	virtual void Render(const CRenderLayer& Layer, Vec vOffset = Vec());
	virtual void SetTexture(STextureRef pTexture) {}; //not used

	void SetText(const std::string& sText) { if (m_sText != sText) { m_sText = sText; m_bChanged = true; } } //UTF8
	std::string GetText() { return m_sText; }
	void SetColor(Color sColor) { m_Color = sColor; m_bChanged = true; }
	Color GetColor() { return m_Color; }
	void SetFont(const std::string& sFont, int nSize);
	void SetAlignX(float fAlign) { m_fAlignX = fAlign; }
	void SetAlignY(float fAlign) { m_fAlignY = fAlign; }
private:
	std::string m_sText;
	bool m_bChanged = true; //the texture has to be made again
	std::string m_sFont;
	int m_nFontSize = 12;
	Vec m_TextSize;
	bool m_bCreateError = false;
	Color m_Color = { 0,0,0,0 };
	SDL_Texture* m_pTextTexture = nullptr;
	_TTF_Font* m_pFont = nullptr;
	float m_fAlignX = 0.0f, m_fAlignY = 0.0f;
};

POINTER_TYPEDEFS(TextSprite)