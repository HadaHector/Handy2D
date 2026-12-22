#include "Pool.h"
#include <algorithm>
#include <cmath>

namespace
{
	const double g_fDrainRate = 40; //water per second
	const double g_fHeatLoss = 0.05; //one tile gives away this much heat in a second for every degree of difference
	const double g_fSwimmerDirt = 0.025; //one swimmer makes this much water completely dirty in a second
	const double g_fSunHeat = 2; //the sun keeps the water this much warmer than the air
}

CPool::CPool(int nID, uint8_t nPoolType)
	: m_nID(nID), m_nPoolType(nPoolType), m_sName("Pool " + std::to_string(nID)), m_pWater(std::make_shared<SPoolWater>())
{
}

void CPool::Restore(EPoolState eState, const SPoolWater& Water)
{
	m_eState = eState;
	*m_pWater = Water;
	m_nShownSurface = -1; //the tiles are updated in the next frame
}

void CPool::RemoveTile(IntVec vPos)
{
	m_aTiles.erase(std::remove(m_aTiles.begin(), m_aTiles.end(), vPos), m_aTiles.end());
}

bool CPool::IsConnectedWithout(const std::vector<IntVec>& aRemoved) const
{
	std::vector<IntVec> aRest = m_aTiles;
	aRest.erase(std::remove_if(aRest.begin(), aRest.end(),
		[&](IntVec vTile) { return std::find(aRemoved.begin(), aRemoved.end(), vTile) != aRemoved.end(); }), aRest.end());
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

double CPool::Update(double fSeconds, double fCapacity, double fFillRate, double fTemperature)
{
	if (m_eState == EPoolState::Filling)
	{
		//the new water is clean, so it thins the dirt
		const double fOld = m_pWater->m_fAmount;
		const double fNew = (std::min)(fOld + fFillRate * fSeconds, fCapacity);
		if (fNew > fOld)
		{
			m_pWater->m_fDirt *= fOld / fNew;
			m_pWater->m_fTemperature = (m_pWater->m_fTemperature * fOld + fTemperature * (fNew - fOld)) / fNew;
		}
		m_pWater->m_fAmount = fNew;
		if (fNew >= fCapacity)
		{
			m_eState = EPoolState::Filled;
		}
		return (std::max)(0.0, fNew - fOld);
	}
	else if (m_eState == EPoolState::Draining)
	{
		m_pWater->m_fAmount -= g_fDrainRate * fSeconds;
		if (m_pWater->m_fAmount <= 0)
		{
			*m_pWater = SPoolWater();
			m_eState = EPoolState::Empty;
		}
	}
	return 0;
}

double CPool::ReplaceWater(double fSeconds, double fFillRate, double fTemperature)
{
	const double fAmount = m_pWater->m_fAmount;
	const double fNew = (std::min)((double)m_nReplacement, fFillRate) * fSeconds;
	if (m_eState != EPoolState::Filled || fAmount <= 0 || fNew <= 0) return 0;
	//the new water mixes with the old one, so some of it flows out too
	const double fOldPart = std::exp(-fNew / fAmount);
	m_pWater->m_fDirt *= fOldPart;
	m_pWater->m_fTemperature = fTemperature + (m_pWater->m_fTemperature - fTemperature) * fOldPart;
	return fNew;
}

double CPool::UpdateTemperature(double fSeconds, double fOutside, double fHeatPower)
{
	const double fAmount = m_pWater->m_fAmount;
	if (fAmount <= 0) return 0;
	const double fWeather = fOutside + g_fSunHeat;
	double& fTemperature = m_pWater->m_fTemperature;
	fTemperature = fWeather + (fTemperature - fWeather) * std::exp(-g_fHeatLoss * m_aTiles.size() * fSeconds / fAmount);

	if (m_eState == EPoolState::Draining || fTemperature >= m_nTarget) return 0;
	const double fHeat = (std::min)(fHeatPower * fSeconds, (m_nTarget - fTemperature) * fAmount);
	fTemperature += fHeat / fAmount;
	return fHeat;
}

void CPool::UpdateDirt(double fSeconds, double fSwimmers, double fCleanRate)
{
	const double fAmount = m_pWater->m_fAmount;
	if (fAmount <= 0) return;
	//the dirtier the water is, the more dirt the filters catch: with the same swimmers it settles somewhere
	double& fDirt = m_pWater->m_fDirt;
	if (m_eState != EPoolState::Draining) fDirt *= std::exp(-fCleanRate * fSeconds / fAmount);
	fDirt = (std::min)(1.0, fDirt + fSwimmers * g_fSwimmerDirt * fSeconds / fAmount);
}

void CPool::SetTargetTemperature(int nTarget)
{
	m_nTarget = (std::min)((std::max)(nTarget, (int)s_nMinTarget), (int)s_nMaxTarget);
}

void CPool::SetReplacement(int nReplacement)
{
	m_nReplacement = (std::min)((std::max)(nReplacement, 0), (int)s_nMaxReplacement);
}

void CPool::FillAtOnce(double fCapacity)
{
	m_pWater->m_fTemperature = m_nTarget;
	m_pWater->m_fAmount = fCapacity;
	m_eState = EPoolState::Filled;
}
