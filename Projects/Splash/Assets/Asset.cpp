#include "Asset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CAsset)
REGISTER_DATATABLE(CAsset)

void CAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_SpriteData.m_sData, "spritedata");
	IO_MEMBER(m_SpriteData.m_nHeight, "spriteheight");
	IO_MEMBER(m_SpriteData.m_aSprites, "sprites");
	IO_MEMBER(m_eSpriteSlot, "spriteslot");
	IO_MEMBER(m_aBoxes, "boxes");
}
