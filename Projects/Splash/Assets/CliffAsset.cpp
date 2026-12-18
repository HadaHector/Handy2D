#include "CliffAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CCliffAsset)
REGISTER_DATATABLE(CCliffAsset)

void SCliffSide::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_pFull, "full");
	IO_MEMBER(m_pLowerLeft, "lowerleft");
	IO_MEMBER(m_pLowerRight, "lowerright");
	IO_MEMBER(m_pUpperLeft, "upperleft");
	IO_MEMBER(m_pUpperRight, "upperright");
}

void CCliffAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_Left, "left");
	IO_MEMBER(m_Right, "right");
}
