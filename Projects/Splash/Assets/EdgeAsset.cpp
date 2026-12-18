#include "EdgeAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CEdgeAsset)
REGISTER_DATATABLE(CEdgeAsset)

void SEdgeSprites::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_pLevel, "level");
	IO_MEMBER(m_pLeftUp, "leftup");
	IO_MEMBER(m_pRightUp, "rightup");
}

void CEdgeAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_nSpriteHeight, "spriteheight");
	IO_MEMBER(m_DownRight, "downright");
	IO_MEMBER(m_DownLeft, "downleft");
}
