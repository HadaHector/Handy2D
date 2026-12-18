#pragma once
#include <memory>
#include <string>
#include <cassert>
#include "Handy2D.h"
#include "IO/JsonIO.h"

//Value kind handler of image sprites: a sprite is stored as the file path of its texture,
//or if it uses only a part of the texture: { "image": "path", "rect": [x, y, width, height] }
//Reading loads the texture (CTexture::LoadTexture, shared with every other user of the same file)
//and creates a new sprite sized to it (or to the rect). A null or empty string is a null sprite.
//The texture keeps its surface: sprites in data files are drawn on the map, and picking them with the mouse reads their pixels.
struct SIOImageSpriteType : public SIOType
{
	using Sprite = std::shared_ptr<CImageSprite>;

	//the texture file path of a sprite, empty for a null sprite or one without a texture
	static std::string GetPath(const Sprite& pSprite)
	{
		if (!pSprite)
			return std::string();
		STextureRef Texture = pSprite->GetTexture();
		std::shared_ptr<CTexture> pTexture = Texture.lock();
		return pTexture ? pTexture->GetFilePath() : std::string();
	}

	//the rect of the object form, false if the object isn't correct
	static bool ReadSourceRect(const json11::Json& jValue, IntRect& Rect)
	{
		const json11::Json::array& aRect = jValue["rect"].array_items();
		if (!jValue["image"].is_string() || aRect.size() != 4)
			return false;
		for (const json11::Json& jNumber : aRect)
		{
			if (!jNumber.is_number())
				return false;
		}
		Rect = IntRect(aRect[0].int_value(), aRect[1].int_value(), aRect[2].int_value(), aRect[3].int_value());
		return Rect.GetUpperLeft().x >= 0 && Rect.GetUpperLeft().y >= 0 && Rect.GetSize().x > 0 && Rect.GetSize().y > 0;
	}

	virtual EIOKind GetKind() const override { return EIOKind::Value; }

	//a wrong json type or a rect that isn't inside the texture gives the reference sprite; a texture that fails to load still gives a sprite (with zero size)
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		Sprite& pValueSprite = *static_cast<Sprite*>(pValue);
		IntRect SourceRect; //empty: the whole texture
		if (!jValue.is_string() && !ReadSourceRect(jValue, SourceRect))
		{
			pValueSprite = *static_cast<const Sprite*>(pReference);
			return false;
		}

		const std::string& sPath = jValue.is_string() ? jValue.string_value() : jValue["image"].string_value();
		if (sPath.empty())
		{
			pValueSprite = nullptr;
			return true;
		}

		STextureRef Texture = CTexture::LoadTexture(sPath, "", true);
		Sprite pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(Texture);
		if (Texture)
			pSprite->SetSize(Texture.lock()->GetSize());
		if (!jValue.is_string())
		{
			//a texture that failed to load has zero size, there is nothing to compare with then
			const IntVec vTextureSize = Texture ? Texture.lock()->GetSize() : IntVec();
			const IntVec vEnd = SourceRect.GetBottomRight();
			if (vTextureSize != IntVec(0, 0) && (vEnd.x > vTextureSize.x || vEnd.y > vTextureSize.y))
			{
				pValueSprite = *static_cast<const Sprite*>(pReference);
				return false;
			}
			pSprite->SetSourceRect(SourceRect);
			pSprite->SetSize(SourceRect.GetSize());
		}
		pValueSprite = pSprite;
		return true;
	}

	//a sprite whose texture has no file path (made from a surface) can't be written: asserts, and writes an empty string
	virtual json11::Json WriteValue(const void* pValue, const void* /*pReference*/, bool /*bSkipDefaults*/) const override
	{
		const Sprite& pSprite = *static_cast<const Sprite*>(pValue);
		const std::string sPath = GetPath(pSprite);
		assert((!pSprite || !sPath.empty()) && "SIOImageSpriteType: sprite has no texture file path, it can't be written");
		if (pSprite && pSprite->HasSourceRect())
		{
			const IntVec vPos = pSprite->GetSourceRect().GetUpperLeft();
			const IntVec vSize = pSprite->GetSourceRect().GetSize();
			return json11::Json::object{
				{ "image", sPath },
				{ "rect", json11::Json::array{ vPos.x, vPos.y, vSize.x, vSize.y } }
			};
		}
		return json11::Json(sPath);
	}

	//sprites are equal if both are null, or both use the same part of the same texture file
	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		const Sprite& pA = *static_cast<const Sprite*>(pValueA);
		const Sprite& pB = *static_cast<const Sprite*>(pValueB);
		if (!pA || !pB)
			return pA == pB;
		const IntRect& RectA = pA->GetSourceRect();
		const IntRect& RectB = pB->GetSourceRect();
		return GetPath(pA) == GetPath(pB)
			&& RectA.GetUpperLeft() == RectB.GetUpperLeft()
			&& RectA.GetSize() == RectB.GetSize();
	}

	//copies share the sprite object
	virtual void CopyValue(void* pTo, const void* pFrom) const override
	{
		*static_cast<Sprite*>(pTo) = *static_cast<const Sprite*>(pFrom);
	}

	virtual const void* GetDefaultValue() const override
	{
		static const Sprite Default;
		return &Default;
	}
};

template <>
struct TIOTypeFor<std::shared_ptr<CImageSprite>> { using Type = SIOImageSpriteType; };
