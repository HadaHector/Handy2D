#include "RoadAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CRoadAsset)
REGISTER_DATATABLE(CRoadAsset)

void CRoadAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_nClearance, "clearance");
	IO_MEMBER(m_fAppeal, "appeal");
	IO_MEMBER(m_bSunbathing, "sunbathing");
	IO_MEMBER(m_fWashing, "washing");
	IO_MEMBER(m_Flat, "flat");
	IO_MEMBER(m_aSlope, "slope");
}
