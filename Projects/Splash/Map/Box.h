#pragma once
#include "Handy2D.h"
#include "IO/IOSchema.h"

//A part of the space that something takes up. Horizontally a tile is 16x16, vertically the unit is a pixel, so a level is 16 too.
//In the assets it is relative to the tile (small objects: to their quarter, that is 8x8) and to the ground, in the map it is absolute.
struct SBox
{
	IntVec m_vPos; //towards +x and +y
	int m_nBottom = 0;
	IntVec m_vSize;
	int m_nHeight = 0;

	void DefineSchema(CIOSchema& Schema)
	{
		IO_MEMBER(m_vPos.x, "x");
		IO_MEMBER(m_vPos.y, "y");
		IO_MEMBER(m_nBottom, "bottom");
		IO_MEMBER(m_vSize.x, "sizex");
		IO_MEMBER(m_vSize.y, "sizey");
		IO_MEMBER(m_nHeight, "height");
	}

	//touching is not overlapping
	bool Overlaps(const SBox& Other) const
	{
		return m_vPos.x < Other.m_vPos.x + Other.m_vSize.x && Other.m_vPos.x < m_vPos.x + m_vSize.x
			&& m_vPos.y < Other.m_vPos.y + Other.m_vSize.y && Other.m_vPos.y < m_vPos.y + m_vSize.y
			&& m_nBottom < Other.m_nBottom + Other.m_nHeight && Other.m_nBottom < m_nBottom + m_nHeight;
	}

	//turned around the middle of a square with this size, corner 0 goes to corner 1
	SBox GetRotated(int nRotation, int nSquare) const
	{
		SBox Box = *this;
		for (int i = 0; i < nRotation % 4; ++i)
		{
			Box.m_vPos = IntVec(nSquare - Box.m_vPos.y - Box.m_vSize.y, Box.m_vPos.x);
			Box.m_vSize = IntVec(Box.m_vSize.y, Box.m_vSize.x);
		}
		return Box;
	}
};
