#include "Park.h"
#include "Assets/Asset.h"
#include <algorithm>

std::string FormatMoney(long long nCents)
{
	const long long nPositive = nCents < 0 ? -nCents : nCents;
	char sMoney[32];
	snprintf(sMoney, sizeof(sMoney), "%s$%lld.%02d", nCents < 0 ? "-" : "", nPositive / 100, (int)(nPositive % 100));
	return sMoney;
}

namespace
{
	const double g_fWaterPrice = 10; //cents for one unit of water, filling a tile of the pools costs about a dollar
	const double g_fHeatPrice = 0.5; //cents for warming one unit of water by one degree

	const double g_fReviewWeight = 0.01; //of one guest in the rating, it mostly comes from the last 100 or so
	const double g_fWorstRating = 0.2, g_fBestRating = 0.9; //between these the rating changes how many guests come
	const double g_fLeastPopularity = 0.1;
	const double g_fColdDay = 8, g_fHotDay = 26; //in Celsius: nobody goes out for a swim, and everybody does

	ELedgerItem GetLedgerItem(EFacilityType eType)
	{
		switch (eType)
		{
		case EFacilityType::ChangingRoom: return Ledger_Changing;
		case EFacilityType::Toilet: return Ledger_Toilet;
		case EFacilityType::Food: return Ledger_Food;
		case EFacilityType::Drink: return Ledger_Drink;
		default: return Ledger_Entrance;
		}
	}
}

long long SLedgerMonth::GetTotal() const
{
	long long nTotal = 0;
	for (long long nAmount : m_aAmounts) nTotal += nAmount;
	return nTotal;
}

const SFacilityInfo& SFacility::GetInfo() const
{
	return m_pAsset->GetFacility();
}

SFacility& CPark::AddFacility(const CAsset* pAsset, IntVec vTile, int nLevel, int nRotation)
{
	SFacility& Facility = m_mFacilities[++m_nLastID];
	Facility.m_nID = m_nLastID;
	Facility.m_pAsset = pAsset;
	Facility.m_vTile = vTile;
	Facility.m_nLevel = nLevel;
	Facility.m_nRotation = nRotation;
	Facility.m_nPrice = pAsset->GetFacility().m_nPrice;

	//the first number that isn't used yet
	for (int n = 1; Facility.m_sName.empty(); ++n)
	{
		const std::string sName = pAsset->GetFacility().m_sName + " " + std::to_string(n);
		const bool bUsed = std::any_of(m_mFacilities.begin(), m_mFacilities.end(),
			[&](const std::pair<const int, SFacility>& Other) { return Other.second.m_sName == sName; });
		if (!bUsed) Facility.m_sName = sName;
	}
	return Facility;
}

std::string SMachine::GetName() const
{
	return m_pAsset->IsHeater() ? "heater" : m_pAsset->IsFilter() ? "filter" : "pump";
}

void CPark::AddMachine(const CAsset* pAsset, IntVec vTile, int nLevel)
{
	SMachine& Machine = m_mMachines[++m_nLastMachineID];
	Machine.m_nID = m_nLastMachineID;
	Machine.m_pAsset = pAsset;
	Machine.m_vTile = vTile;
	Machine.m_nLevel = nLevel;
}

SMachine* CPark::GetMachine(int nID)
{
	auto it = m_mMachines.find(nID);
	return it != m_mMachines.end() ? &it->second : nullptr;
}

SMachine* CPark::FindMachineAt(IntVec vTile)
{
	for (auto& Item : m_mMachines)
	{
		if (Item.second.m_vTile == vTile) return &Item.second;
	}
	return nullptr;
}

bool CPark::IsBrokenAt(IntVec vTile) const
{
	return std::any_of(m_mMachines.begin(), m_mMachines.end(),
		[&](const std::pair<const int, SMachine>& Item) { return Item.second.m_bBroken && Item.second.m_vTile == vTile; });
}

SFacility* CPark::GetFacility(int nID)
{
	auto it = m_mFacilities.find(nID);
	return it != m_mFacilities.end() ? &it->second : nullptr;
}

SFacility* CPark::FindFacilityAt(IntVec vTile)
{
	for (auto& Item : m_mFacilities)
	{
		if (Item.second.m_vTile == vTile) return &Item.second;
	}
	return nullptr;
}

int CPark::GetPrice(const SFacility& Facility) const
{
	return Facility.GetInfo().m_eType == EFacilityType::Entrance ? m_nEntranceFee : Facility.m_nPrice;
}

void CPark::SetEntranceFee(int nFee)
{
	m_nEntranceFee = (std::min)((std::max)(nFee, 0), (int)s_nMaxPrice);
}

void CPark::ChangePrice(int nID, int nChange)
{
	SFacility* pFacility = GetFacility(nID);
	if (!pFacility) return;
	if (pFacility->GetInfo().m_eType == EFacilityType::Entrance)
	{
		SetEntranceFee(m_nEntranceFee + nChange);
	}
	else
	{
		pFacility->m_nPrice = (std::min)((std::max)(pFacility->m_nPrice + nChange, 0), (int)s_nMaxPrice);
	}
}

void CPark::Pay(SFacility& Facility, int nPrice)
{
	++Facility.m_nVisitors;
	Facility.m_nIncome += nPrice;
	m_nMoney += nPrice;
	const EFacilityType eType = Facility.GetInfo().m_eType;
	m_aLedger.back().m_aAmounts[GetLedgerItem(eType)] += nPrice;
	if (eType == EFacilityType::Food) Spend(Ledger_FoodSupplies, Facility.GetInfo().m_nCost);
	if (eType == EFacilityType::Drink) Spend(Ledger_DrinkSupplies, Facility.GetInfo().m_nCost);
}

void CPark::BuyWater(double fAmount)
{
	m_fWaterBill += fAmount * g_fWaterPrice;
}

void CPark::AddReview(double fMood)
{
	SetRating(m_fRating + (fMood - m_fRating) * g_fReviewWeight);
}

double CPark::GetPopularity() const
{
	const double fPart = (std::min)((std::max)((m_fRating - g_fWorstRating) / (g_fBestRating - g_fWorstRating), 0.0), 1.0);
	return g_fLeastPopularity + (1 - g_fLeastPopularity) * fPart;
}

double CPark::GetWeatherAppeal() const
{
	return (std::min)((std::max)((m_Calendar.GetOutsideTemperature() - g_fColdDay) / (g_fHotDay - g_fColdDay), 0.0), 1.0);
}

void CPark::PayWages(int nMonthly, double fSeconds)
{
	m_fWageBill += nMonthly * 100.0 * fSeconds / CCalendar::s_nMonthLength;
}

void CPark::RunFilters(int nMonthlyCost, double fSeconds)
{
	m_fFilterBill += nMonthlyCost * 100.0 * fSeconds / CCalendar::s_nMonthLength;
}

void CPark::BuyHeat(double fHeat)
{
	m_fHeatingBill += fHeat * g_fHeatPrice;
}

void CPark::Spend(ELedgerItem eItem, long long nCents)
{
	m_nMoney -= nCents;
	m_aLedger.back().m_aAmounts[eItem] -= nCents;
}

void CPark::Update(double fFrame)
{
	m_Calendar.Update(fFrame);
	if (m_Calendar.GetMonth() >= (int)m_aLedger.size())
	{
		//the bills of the month that ended, they are still in its column
		Spend(Ledger_Water, (long long)(m_fWaterBill + 0.5));
		Spend(Ledger_Heating, (long long)(m_fHeatingBill + 0.5));
		Spend(Ledger_Filters, (long long)(m_fFilterBill + 0.5));
		Spend(Ledger_Wages, (long long)(m_fWageBill + 0.5));
		m_fWaterBill = m_fHeatingBill = m_fFilterBill = m_fWageBill = 0;
	}
	m_aLedger.resize(m_Calendar.GetMonth() + 1);

	//a new machine almost never breaks, then it gets more and more likely. It is exactly the lifetime on average
	for (auto& Item : m_mMachines)
	{
		SMachine& Machine = Item.second;
		if (Machine.m_bBroken || fFrame <= 0) continue;
		Machine.m_fAge += fFrame;
		const double fLifetime = Machine.m_pAsset->GetLifetime() * CCalendar::s_nMonthLength;
		const double fChance = 1.5708 * Machine.m_fAge / (fLifetime * fLifetime) * fFrame;
		if (std::uniform_real_distribution<double>(0, 1)(m_Random) < fChance) Machine.m_bBroken = true;
	}
}

long long CPark::GetMoneyAtEnd(int nMonth) const
{
	long long nMoney = m_nMoney;
	for (size_t i = nMonth + 1; i < m_aLedger.size(); ++i) nMoney -= m_aLedger[i].GetTotal();
	return nMoney;
}

void CPark::SetLedger(const std::vector<SLedgerMonth>& aLedger, double fMonthTime)
{
	m_aLedger = aLedger;
	if (m_aLedger.empty()) m_aLedger.resize(1);
	m_Calendar.SetTime((int)m_aLedger.size() - 1, fMonthTime);
}

void CPark::Clear()
{
	*this = CPark();
}
