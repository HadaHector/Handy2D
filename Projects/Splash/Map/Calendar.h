#pragma once
#include <string>

//The weather of the level, in Celsius
struct SClimate
{
	double m_aOutside[12] = { 2,4,9,14,19,23,26,25,20,14,8,3 }; //the average of each month, from January
	double m_fTapBase = 12; //the average of the tap water in the year
	double m_fTapChange = 0.4; //how much it follows the weather. 0: it is always the same, 1: it changes as much as the outside temperature
};

//The date in the park. A year has only the months of the open season, the level says which ones:
//after the last one the next year starts with the first one.
class CCalendar
{
public:
	static const int s_nMonthLength = 600; //in seconds of the game

	void SetSeason(int nFirst, int nLast); //1: January, 12: December. It can go over the new year, like from 11 to 2
	int GetFirstMonth() const { return m_nFirst; }
	int GetLastMonth() const { return m_nLast; }

	void Update(double fFrame); //in seconds of the game
	void SetTime(int nMonth, double fMonthTime);

	int GetMonth() const { return m_nMonth; } //counted from the start of the level, that is 0
	double GetMonthTime() const { return m_fMonthTime; } //seconds since the start of the month
	const SClimate& GetClimate() const { return m_Climate; }
	void SetClimate(const SClimate& Climate) { m_Climate = Climate; }
	double GetOutsideTemperature() const; //today, it changes slowly from the middle of a month to the middle of the next one
	double GetTapTemperature() const; //of the water from the intakes
	std::string GetMonthName(int nMonth) const; //like Mar, year 1
	std::string GetDate() const; //like 12 Mar, year 1
private:
	int GetMonthOfYear(int nMonth) const; //0: January

	int m_nFirst = 3, m_nLast = 10;
	int m_nMonth = 0;
	double m_fMonthTime = 0;
	SClimate m_Climate;
};
