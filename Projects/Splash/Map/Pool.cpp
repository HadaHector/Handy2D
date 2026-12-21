#include "Pool.h"
#include <algorithm>

namespace
{
	const double g_fFlow = 40; //water per second, later it will come from the pumps
}

CPool::CPool(int nID, uint8_t nPoolType)
	: m_nID(nID), m_nPoolType(nPoolType), m_sName("Pool " + std::to_string(nID)), m_pWater(std::make_shared<SPoolWater>())
{
}

void CPool::Restore(EPoolState eState, double fWater, double fDirt)
{
	m_eState = eState;
	m_pWater->m_fAmount = fWater;
	m_pWater->m_fDirt = fDirt;
	m_nShownSurface = -1; //the tiles are updated in the next frame
}

void CPool::RemoveTile(IntVec vPos)
{
	m_aTiles.erase(std::remove(m_aTiles.begin(), m_aTiles.end(), vPos), m_aTiles.end());
}

bool CPool::IsConnectedWithout(IntVec vPos) const
{
	std::vector<IntVec> aRest = m_aTiles;
	aRest.erase(std::remove(aRest.begin(), aRest.end(), vPos), aRest.end());
	if (aRest.empty()) return true;

	//goes from tile to tile from the first one, and takes out everything it reaches
	std::vector<IntVec> aReached = { aRest.back() };
	aRest.pop_back();
	for (size_t n = 0; n < aReached.size(); ++n)
	{
		const IntVec vTile = aReached[n];
		for (const IntVec& vDirection : { IntVec(0,-1), IntVec(1,0), IntVec(0,1), IntVec(-1,0) })
		{
			auto it = std::find(aRest.begin(), aRest.end(), vTile + vDirection);
			if (it != aRest.end())
			{
				aReached.push_back(*it);
				aRest.erase(it);
			}
		}
	}
	return aRest.empty();
}

void CPool::StartFilling()
{
	if (m_eState == EPoolState::Empty || m_eState == EPoolState::Draining)
	{
		m_eState = EPoolState::Filling;
	}
}

void CPool::StartDraining()
{
	if (m_eState == EPoolState::Filled || m_eState == EPoolState::Filling)
	{
		m_eState = EPoolState::Draining;
	}
}

void CPool::Update(double fSeconds, double fCapacity)
{
	if (m_eState == EPoolState::Filling)
	{
		//the new water is clean, so it thins the dirt
		const double fOld = m_pWater->m_fAmount;
		const double fNew = (std::min)(fOld + g_fFlow * fSeconds, fCapacity);
		if (fNew > fOld)
		{
			m_pWater->m_fDirt *= fOld / fNew;
		}
		m_pWater->m_fAmount = fNew;
		if (fNew >= fCapacity)
		{
			m_eState = EPoolState::Filled;
		}
	}
	else if (m_eState == EPoolState::Draining)
	{
		m_pWater->m_fAmount -= g_fFlow * fSeconds;
		if (m_pWater->m_fAmount <= 0)
		{
			*m_pWater = SPoolWater();
			m_eState = EPoolState::Empty;
		}
	}
}

void CPool::FillAtOnce(double fCapacity)
{
	m_pWater->m_fAmount = fCapacity;
	m_eState = EPoolState::Filled;
}
