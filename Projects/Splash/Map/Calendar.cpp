#include "Calendar.h"
#include <algorithm>
#include <cmath>

namespace
{
	const char* g_aMonthNames[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
	const int g_aMonthDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
}

void CCalendar::SetSeason(int nFirst, int nLast)
{
	m_nFirst = (std::min)((std::max)(nFirst, 1), 12);
	m_nLast = (std::min)((std::max)(nLast, 1), 12);
}

void CCalendar::Update(double fFrame)
{
	m_fMonthTime += fFrame;
	while (m_fMonthTime >= s_nMonthLength)
	{
		m_fMonthTime -= s_nMonthLength;
		++m_nMonth;
	}
}

void CCalendar::SetTime(int nMonth, double fMonthTime)
{
	m_nMonth = (std::max)(nMonth, 0);
	m_fMonthTime = fMonthTime >= 0 && fMonthTime < s_nMonthLength ? fMonthTime : 0;
}

int CCalendar::GetMonthOfYear(int nMonth) const
{
	const int nSeason = (m_nLast - m_nFirst + 12) % 12 + 1;
	return (m_nFirst - 1 + nMonth % nSeason) % 12;
}

double CCalendar::GetOutsideTemperature() const
{
	const int nMonth = GetMonthOfYear(m_nMonth);
	const double fFromMiddle = m_fMonthTime / s_nMonthLength - 0.5;
	const double fOther = m_Climate.m_aOutside[(nMonth + (fFromMiddle < 0 ? 11 : 1)) % 12];
	return m_Climate.m_aOutside[nMonth] + (fOther - m_Climate.m_aOutside[nMonth]) * std::abs(fFromMiddle);
}

double CCalendar::GetTapTemperature() const
{
	double fAverage = 0;
	for (double fMonth : m_Climate.m_aOutside) fAverage += fMonth / 12;
	return (std::max)(0.0, m_Climate.m_fTapBase + (GetOutsideTemperature() - fAverage) * m_Climate.m_fTapChange);
}

std::string CCalendar::GetMonthName(int nMonth) const
{
	const int nSeason = (m_nLast - m_nFirst + 12) % 12 + 1;
	return std::string(g_aMonthNames[GetMonthOfYear(nMonth)]) + ", year " + std::to_string(nMonth / nSeason + 1);
}

std::string CCalendar::GetDate() const
{
	const int nDay = (int)(m_fMonthTime / s_nMonthLength * g_aMonthDays[GetMonthOfYear(m_nMonth)]) + 1;
	return std::to_string(nDay) + " " + GetMonthName(m_nMonth);
}
