#include "Assets.h"
#include "json11.hpp"
#include <fstream>
#include <streambuf>

REGISTER_IOSCHEMA(CAsset)

void CAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_sName, "name");
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_SpriteData.m_sData, "spritedata");
	IO_MEMBER(m_SpriteData.m_nHeight, "spriteheight");
	IO_MEMBER(m_eSpriteSlot, "spriteslot");

}

bool CAsset::LoadFromFile(const std::string & sPath)
{
	using namespace json11;
	std::ifstream file(sPath.c_str());
	std::string str((std::istreambuf_iterator<char>(file)),
		std::istreambuf_iterator<char>());

	std::string sError;
	Json jData = Json::parse(str.c_str(), sError);
	if (sError.size() > 0)
	{
		return false;
	}

	CIOSchemaStore::GetInstance().GetSchema<CAsset>()->Read(this, jData);

	if (jData["sprites"].is_array())
	{
		for (const Json& item : jData["sprites"].array_items())
		{
			std::string sTex = item.string_value();
			STextureRef Tex = CTexture::LoadTexture(sTex);
			
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(Tex);
			if (Tex)
			{
				pSprite->SetSize(Tex.lock()->GetSize());
			}
			m_SpriteData.m_aSprites.push_back(pSprite);
		}
	}

	return true;
}

void CAssetManager::LoadAssetFile(const std::string & sPath)
{
	CAsset Asset;
	if (Asset.LoadFromFile(sPath))
	{
		m_mAssets.insert(std::make_pair(Asset.GetName(), Asset));
	}
}

CAsset * CAssetManager::GetAsset(const std::string & sName)
{
	auto it = m_mAssets.find(sName);
	if (it != m_mAssets.end())
	{
		return &it->second;
	}
	return nullptr;
}
