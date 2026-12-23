#pragma once
#include "Handy2D.h"
#include "Assets/Facility.h"
#include "Calendar.h"
#include <algorithm>
#include <map>
#include <random>

class CAsset;

std::string FormatMoney(long long nCents); //like $12.50

//A building the guests use. On the map it is an object like the others (SPlacedObject), there is one facility on a tile at most
struct SFacility
{
	int m_nID = 0;
	const CAsset* m_pAsset = nullptr; //its GetFacility() says what it is
	IntVec m_vTile;
	int m_nLevel = 0; //of the ground
	int m_nRotation = 0; //of the object
	std::string m_sName;
	int m_nPrice = 0; //in cents. The entrances don't use it, see CPark::GetPrice
	int m_nVisitors = 0; //all the guests that paid here
	long long m_nIncome = 0; //in cents
	int m_nInside = 0; //the guests that use it now, counted in every frame
	int m_nComing = 0; //of a seat, the guests that go there, counted the same way
	bool m_bShownRunning = false; //of a shower, is the water drawn?
	int m_nTrash = 0; //the pieces in a trash can
	bool m_bShownFull = false; //of a trash can, is the trash drawn over it?
	int m_nDestination = -1; //in the walk map, -1: not made yet

	const SFacilityInfo& GetInfo() const;
	bool IsTrashCan() const { return GetInfo().m_eType == EFacilityType::TrashCan; }
	bool IsFull() const { return m_nTrash >= GetInfo().m_nTrashCapacity; } //only for the trash cans
};

//A pump, heater or filter: it breaks down sometimes, and doesn't work until a mechanic repairs it.
//On the map it is an object like the others (SPlacedObject), there is one on a tile at most
struct SMachine
{
	int m_nID = 0;
	const CAsset* m_pAsset = nullptr;
	IntVec m_vTile;
	int m_nLevel = 0; //of the ground
	double m_fAge = 0; //seconds since it was built or repaired. The older it is, the more likely it breaks
	bool m_bBroken = false;
	double m_fRepaired = 0; //how far the repair is, from 0 to 1
	int m_nDestination = -1; //in the walk map, -1: not made yet
	bool m_bShownBroken = false; //is the sign over it?

	std::string GetName() const; //like "pump"
};

//A piece of trash on a path
struct SLitter
{
	Vec m_vPos; //on the map, in tiles
	int m_nLevel = 0; //of the path
	int m_nLook = 0;
};

//The rows of the ledger
enum ELedgerItem
{
	Ledger_Entrance,
	Ledger_Changing,
	Ledger_Toilet,
	Ledger_Food,
	Ledger_Drink,
	Ledger_FoodSupplies,
	Ledger_DrinkSupplies,
	Ledger_Water, //the water bill
	Ledger_Heating,
	Ledger_Filters, //running them
	Ledger_Wages, //of the staff
	Ledger_Building, //also removing things
	Ledger_Count
};

//One month: the money in cents, what the park pays is negative, and the guests
struct SLedgerMonth
{
	long long m_aAmounts[Ledger_Count] = {};
	int m_nGuests = 0; //that came in

	long long GetTotal() const;
};

//What belongs to the park as a whole: its money, its facilities and its calendar
class CPark
{
public:
	SFacility& AddFacility(const CAsset* pAsset, IntVec vTile, int nLevel, int nRotation); //it gets an ID and a name
	void RemoveFacility(int nID) { m_mFacilities.erase(nID); }
	SFacility* GetFacility(int nID); //nullptr: there is none with this ID (any more)
	const SFacility* GetFacility(int nID) const { return const_cast<CPark*>(this)->GetFacility(nID); }
	SFacility* FindFacilityAt(IntVec vTile);
	const SFacility* FindFacilityAt(IntVec vTile) const { return const_cast<CPark*>(this)->FindFacilityAt(vTile); }
	std::map<int, SFacility>& GetFacilities() { return m_mFacilities; } //by ID
	const std::map<int, SFacility>& GetFacilities() const { return m_mFacilities; }

	void AddLitter(const SLitter& Litter) { m_aLitter.push_back(Litter); }
	std::vector<SLitter>& GetLitter() { return m_aLitter; }
	const std::vector<SLitter>& GetLitter() const { return m_aLitter; }

	void AddMachine(const CAsset* pAsset, IntVec vTile, int nLevel);
	void RemoveMachine(int nID) { m_mMachines.erase(nID); }
	SMachine* GetMachine(int nID); //nullptr: there is none with this ID (any more)
	SMachine* FindMachineAt(IntVec vTile);
	bool IsBrokenAt(IntVec vTile) const; //is there a broken machine?
	std::map<int, SMachine>& GetMachines() { return m_mMachines; } //by ID
	const std::map<int, SMachine>& GetMachines() const { return m_mMachines; }

	static const int s_nMaxPrice = 10000;
	int GetPrice(const SFacility& Facility) const; //at an entrance the fee of the park
	int GetEntranceFee() const { return m_nEntranceFee; } //the same at every entrance
	void SetEntranceFee(int nFee);
	void ChangePrice(int nID, int nChange); //in cents, it stays between 0 and s_nMaxPrice
	void Pay(SFacility& Facility, int nPrice); //a guest pays this, and is counted as a visitor. The park pays for the supplies
	void BuyWater(double fAmount); //the water that comes from the intakes, see SPoolWater. It gets on the bill, that is paid at the end of the month
	double GetWaterBill() const { return m_fWaterBill; } //in cents, for this month until now
	void SetWaterBill(double fCents) { m_fWaterBill = fCents; }
	void BuyHeat(double fHeat); //for the pools, see CPool::UpdateTemperature. It is paid like the water
	double GetHeatingBill() const { return m_fHeatingBill; }
	void SetHeatingBill(double fCents) { m_fHeatingBill = fCents; }
	void RunFilters(int nMonthlyCost, double fSeconds); //in dollars. It is paid like the water, only for the time they were running
	double GetFilterBill() const { return m_fFilterBill; }
	void SetFilterBill(double fCents) { m_fFilterBill = fCents; }
	void PayWages(int nMonthly, double fSeconds); //in dollars. The staff gets it at the end of the month too
	double GetWageBill() const { return m_fWageBill; }
	void SetWageBill(double fCents) { m_fWageBill = fCents; }
	double GetBills() const { return m_fWaterBill + m_fHeatingBill + m_fFilterBill + m_fWageBill; } //all of these together
	void Spend(ELedgerItem eItem, long long nCents);

	//What people say about the park, from 0 to 1. It follows the mood of the guests when they go home
	double GetRating() const { return m_fRating; }
	void SetRating(double fRating) { m_fRating = (std::min)((std::max)(fRating, 0.0), 1.0); }
	void AddVisitor() { ++m_aLedger.back().m_nGuests; } //a guest came in
	void AddReview(double fMood); //a guest that was inside went home
	double GetPopularity() const; //this part of the possible guests comes, from the rating. Never 0, so a bad park can get better

	double GetWeatherAppeal() const; //the same part from the temperature outside

	long long GetMoney() const { return m_nMoney; } //in cents
	void SetMoney(long long nMoney) { m_nMoney = nMoney; } //doesn't get into the ledger

	void Update(double fFrame); //in seconds of the game
	const CCalendar& GetCalendar() const { return m_Calendar; }
	void SetClimate(const SClimate& Climate) { m_Calendar.SetClimate(Climate); }
	void SetSeason(int nFirst, int nLast) { m_Calendar.SetSeason(nFirst, nLast); }

	const std::vector<SLedgerMonth>& GetLedger() const { return m_aLedger; } //every month since the start, the last one is the current one
	long long GetMoneyAtEnd(int nMonth) const; //of that month, for the current one what there is now
	void SetLedger(const std::vector<SLedgerMonth>& aLedger, double fMonthTime); //the date comes from it too
	void Clear();
private:
	long long m_nMoney = 0;
	double m_fWaterBill = 0, m_fHeatingBill = 0, m_fFilterBill = 0, m_fWageBill = 0; //in cents, not paid yet
	int m_nEntranceFee = 1000;
	double m_fRating = 0.5; //nobody knows a new park
	CCalendar m_Calendar;
	std::vector<SLedgerMonth> m_aLedger = std::vector<SLedgerMonth>(1);
	int m_nLastID = 0;
	std::map<int, SFacility> m_mFacilities;
	std::vector<SLitter> m_aLitter;
	int m_nLastMachineID = 0;
	std::map<int, SMachine> m_mMachines;
	std::mt19937 m_Random{ std::random_device{}() };
};
