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
