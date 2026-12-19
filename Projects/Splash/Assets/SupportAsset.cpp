#include "SupportAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CSupportAsset)
REGISTER_DATATABLE(CSupportAsset)

void CSupportAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_pFlat, "flat");
	IO_MEMBER(m_aSlope, "slope");
	IO_MEMBER(m_pLeg, "leg");
	IO_MEMBER(m_pPillar, "pillar");
	IO_MEMBER(m_pLegFoot, "legfoot");
	IO_MEMBER(m_pPillarFoot, "pillarfoot");
	IO_MEMBER(m_aBraces, "braces");
	IO_MEMBER(m_pRailing, "railing");
}
