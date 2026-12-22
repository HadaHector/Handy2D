#include "Asset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CAsset)
REGISTER_DATATABLE(CAsset)

void CAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_fScenery, "scenery");
	IO_MEMBER(m_SpriteData.m_sData, "spritedata");
	IO_MEMBER(m_SpriteData.m_nHeight, "spriteheight");
	IO_MEMBER(m_SpriteData.m_aSprites, "sprites");
	IO_MEMBER(m_eSpriteSlot, "spriteslot");
	IO_MEMBER(m_aBoxes, "boxes");
	IO_MEMBER(m_Facility, "facility");
	IO_MEMBER(m_eWaterPart, "waterpart");
	IO_MEMBER(m_fFillRate, "fillrate");
	IO_MEMBER(m_fHeatPower, "heatpower");
	IO_MEMBER(m_fCleanRate, "cleanrate");
	IO_MEMBER(m_nMonthlyCost, "monthlycost");
	IO_MEMBER(m_fLifetime, "lifetime");
	IO_MEMBER(m_fRepairTime, "repairtime");
	IO_MEMBER(m_pUndergroundSprite, "undergroundsprite");
}
