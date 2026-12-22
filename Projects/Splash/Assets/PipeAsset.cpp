#include "PipeAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CPipeAsset)
REGISTER_DATATABLE(CPipeAsset)

void CPipeAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_aSides, "sides");
	IO_MEMBER(m_pUp, "up");
	IO_MEMBER(m_pDown, "down");
	IO_MEMBER(m_pJoint, "joint");
	IO_MEMBER(m_pPost, "post");
	IO_MEMBER(m_pHalfPost, "halfpost");
}
