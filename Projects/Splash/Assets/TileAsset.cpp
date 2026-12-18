#include "TileAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CTileAsset)
REGISTER_DATATABLE(CTileAsset)

void CTileAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_aFlat, "flat");
	IO_MEMBER(m_aOneUp, "oneup");
	IO_MEMBER(m_aOneDown, "onedown");
	IO_MEMBER(m_aOneUpOneDown, "oneuponedown");
	IO_MEMBER(m_aSlope, "slope");
	IO_MEMBER(m_aValley, "valley");
}
