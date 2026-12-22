#pragma once
#include "Handy2D.h"
#include "Data/DataStore.h"

//A type of pipe. One piece fills a tile on one level, and connects to its six neighbours. It is drawn from the parts of these directions.
//The images are 64x64 and placed like the ground tiles, for a pipe that is right above the ground. They are grey, the code gives them their color.
class CPipeAsset
{
public:
	using Sprite = std::shared_ptr<CImageSprite>;

	void DefineSchema( CIOSchema& Schema );

	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	const std::vector<Sprite>& GetSides() const { return m_aSides; }
	const Sprite& GetUp() const { return m_pUp; }
	const Sprite& GetDown() const { return m_pDown; }
	const Sprite& GetJoint() const { return m_pJoint; }
	const Sprite& GetPost() const { return m_pPost; }
	const Sprite& GetHalfPost() const { return m_pHalfPost; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0; //of one piece
	std::vector<Sprite> m_aSides; //from the middle to the back right, front right, front left and back left
	Sprite m_pUp, m_pDown;
	Sprite m_pJoint; //in the middle, where it isn't straight
	Sprite m_pPost; //holds the pipes above the ground, one level of it
	Sprite m_pHalfPost; //the same, only up to the middle of the level
};
