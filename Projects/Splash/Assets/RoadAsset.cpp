#include "RoadAsset.h"
#include "IO/IOSprite.h"

REGISTER_IOSCHEMA(CRoadAsset)
REGISTER_DATATABLE(CRoadAsset)

void CRoadAsset::DefineSchema(CIOSchema& Schema)
{
	IO_MEMBER(m_nBuildPrice, "buildprice");
	IO_MEMBER(m_nDestroyPrice, "destroyprice");
	IO_MEMBER(m_pClosed, "closed");
	IO_MEMBER(m_pFilled, "filled");
	IO_MEMBER(m_pCorners, "corners");
	IO_MEMBER(m_pCornersBackFront, "cornersbackfront");
	IO_MEMBER(m_pCornersLeftRight, "cornersleftright");
	IO_MEMBER(m_aSlope, "slope");
}

CRoadAsset::Sprite CRoadAsset::MakePiece(int nSide, bool bOpen, bool bFirstFilled, bool bSecondFilled) const
{
	const Sprite* pTile = &m_pCorners;
	if (!bOpen)
	{
		pTile = &m_pClosed;
	}
	else if (bFirstFilled && bSecondFilled)
	{
		pTile = &m_pFilled;
	}
	else if (bFirstFilled || bSecondFilled)
	{
		//the corners clockwise: 0 back, 1 right, 2 front, 3 left. Side i is between corners i and i+1
		const int nBorderCorner = bFirstFilled ? nSide + 1 : nSide;
		pTile = nBorderCorner % 2 == 0 ? &m_pCornersBackFront : &m_pCornersLeftRight;
	}

	Sprite pPiece = std::make_shared<CImageSprite>(); //draws nothing if the image is missing
	if (!*pTile) return pPiece;

	static const IntVec s_aPlaces[4] = { { 32,16 },{ 32,32 },{ 0,32 },{ 0,16 } };
	const IntVec vSize = { 32,16 };
	const IntVec vPlace = s_aPlaces[nSide];
	const IntVec vSource = (*pTile)->GetSourceRect().GetUpperLeft() + vPlace;
	pPiece->SetTexture((*pTile)->GetTexture());
	pPiece->SetSourceRect({ vSource.x, vSource.y, vSize.x, vSize.y });
	pPiece->SetSize(vSize);
	pPiece->SetPos(vPlace);
	return pPiece;
}
