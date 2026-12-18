#pragma once
#include <memory>
#include <string>
#include <cassert>
#include "Handy2D.h"
#include "IO/JsonIO.h"

//Value kind handler of image sprites: a sprite is stored as the file path of its texture.
//Reading loads the texture (CTexture::LoadTexture, shared with every other user of the same file)
//and creates a new sprite sized to it. A null or empty string is a null sprite.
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

	virtual EIOKind GetKind() const override { return EIOKind::Value; }

	//a wrong json type gives the reference sprite; a texture that fails to load still gives a sprite (with zero size)
	virtual bool ReadValue(void* pValue, const json11::Json& jValue, const void* pReference) const override
	{
		Sprite& pValueSprite = *static_cast<Sprite*>(pValue);
		if (!jValue.is_string())
		{
			pValueSprite = *static_cast<const Sprite*>(pReference);
			return false;
		}

		const std::string& sPath = jValue.string_value();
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
		pValueSprite = pSprite;
		return true;
	}

	//a sprite whose texture has no file path (made from a surface) can't be written: asserts, and writes an empty string
	virtual json11::Json WriteValue(const void* pValue, const void* /*pReference*/, bool /*bSkipDefaults*/) const override
	{
		const Sprite& pSprite = *static_cast<const Sprite*>(pValue);
		const std::string sPath = GetPath(pSprite);
		assert((!pSprite || !sPath.empty()) && "SIOImageSpriteType: sprite has no texture file path, it can't be written");
		return json11::Json(sPath);
	}

	//sprites are equal if both are null, or both use the same texture file
	virtual bool EqualsValue(const void* pValueA, const void* pValueB) const override
	{
		const Sprite& pA = *static_cast<const Sprite*>(pValueA);
		const Sprite& pB = *static_cast<const Sprite*>(pValueB);
		if (!pA || !pB)
			return pA == pB;
		return GetPath(pA) == GetPath(pB);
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
