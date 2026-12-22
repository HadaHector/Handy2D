#include "PoolAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CPoolAsset)
REGISTER_DATATABLE(CPoolAsset)

void SPoolPartAsset::SLayer::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nDepth, "depth");
	IO_MEMBER(m_aSprites, "sprites");
}

void SPoolPartAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_fRating, "rating");
	IO_MEMBER(m_aLayers, "layers");
}

int CPoolAsset::GetFloorDepth(int nDepth) const
{
	return nDepth >= 0 && nDepth < (int)m_aFloorDepths.size() ? m_aFloorDepths[nDepth] : 0;
}

void CPoolAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_nClearance, "clearance");
	IO_MEMBER(m_fAppeal, "appeal");
	IO_MEMBER(m_aFloorDepths, "floordepths");
	IO_MEMBER(m_nWaterDepth, "waterdepth");
	IO_MEMBER(m_nWaterSpacing, "waterspacing");
	IO_MEMBER(m_Rim, "rim");
	IO_MEMBER(m_Ladder, "ladder");
	IO_MEMBER(m_Stairs, "stairs");
	IO_MEMBER(m_pFloor, "floor");
	IO_MEMBER(m_pWallLeft, "wallleft");
	IO_MEMBER(m_pWallRight, "wallright");
	IO_MEMBER(m_pWater, "water");
	IO_MEMBER(m_aSurface, "surface");
	IO_MEMBER(m_aCaustics, "caustics");
}
