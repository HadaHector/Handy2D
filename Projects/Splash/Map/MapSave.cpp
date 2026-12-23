#include "TiledMap.h"
#include "GuestSave.h"
#include <fstream>
#include <iterator>
#include <direct.h>
#define NOMINMAX
#include <Windows.h>
#include "IO/IOKinds.h"
#include "IO/GameFiles.h"
#include "Assets/Asset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/PoolAsset.h"

//Saving and loading the map. The file is json, written through the schemas of the structs below.
//The grid of the tiles is stored by field, one row of the map in each line, everything else is a list of the things on the map.
//The assets are stored by their names, the things on the map refer to the lists of the used types by index, like in the map itself.

ENUM_STRINGS(EPoolState,
	{ EPoolState::Empty,    "empty" },
	{ EPoolState::Filling,  "filling" },
	{ EPoolState::Filled,   "filled" },
	{ EPoolState::Draining, "draining" }
)

namespace
{
	//the version of the format. A file of a newer one isn't loaded, older ones can be converted when the format changes
	const int g_nSaveVersion = 1;

	struct SSavedObject
	{
		int m_nX = 0, m_nY = 0;
		std::string m_sAsset;
		int m_nHeight = 0; //in pixels
		int m_nCorner = 0;
		int m_nRotation = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_sAsset, "asset");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nCorner, "corner");
			IO_MEMBER(m_nRotation, "rotation");
		}
	};

	//what the object doesn't have, it is found by its tile
	struct SSavedMachine
	{
		int m_nX = 0, m_nY = 0;
		double m_fAge = 0;
		bool m_bBroken = false;
		double m_fRepaired = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_fAge, "age");
			IO_MEMBER(m_bBroken, "broken");
			IO_MEMBER(m_fRepaired, "repaired");
		}
	};

	struct SSavedWorker
	{
		int m_nID = 0;
		std::string m_sName;
		EStaffJob m_eJob = EStaffJob::Mechanic;
		double m_fX = 0, m_fY = 0;
		int m_nLevel = 0;
		//what it does now
		double m_fTargetX = 0, m_fTargetY = 0; //the next step
		int m_nTargetLevel = 0;
		int m_nDirection = -1;
		double m_fWait = 0;
		std::vector<int> m_aMachine; //x, y of the one it goes to or repairs, empty: none
		bool m_bRepairing = false;
		std::vector<int> m_aCleaned; //x, y, level of the tile it cleans or goes to, empty: none
		bool m_bEmptying = false; //the trash can on that tile
		double m_fWork = 0;
		bool m_bFired = false; //it is still on its way home

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nID, "id");
			IO_MEMBER(m_sName, "name");
			IO_MEMBER(m_eJob, "job");
			IO_MEMBER(m_fX, "x");
			IO_MEMBER(m_fY, "y");
			IO_MEMBER(m_nLevel, "level");
			IO_MEMBER(m_fTargetX, "targetx");
			IO_MEMBER(m_fTargetY, "targety");
			IO_MEMBER(m_nTargetLevel, "targetlevel");
			IO_MEMBER(m_nDirection, "direction");
			IO_MEMBER(m_fWait, "wait");
			IO_MEMBER(m_aMachine, "machine");
			IO_MEMBER(m_bRepairing, "repairing");
			IO_MEMBER(m_aCleaned, "cleaned");
			IO_MEMBER(m_bEmptying, "emptying");
			IO_MEMBER(m_fWork, "work");
			IO_MEMBER(m_bFired, "fired");
		}
	};

	struct SSavedEdge
	{
		int m_nX = 0, m_nY = 0;
		std::string m_sAsset;
		int m_nHeight = 0;
		int m_nSlope = 0;
		int m_nEdge = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_sAsset, "asset");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nSlope, "slope");
			IO_MEMBER(m_nEdge, "edge");
		}
	};

	struct SSavedRoad
	{
		int m_nX = 0, m_nY = 0;
		int m_nHeight = 0;
		int m_nSlope = -1;
		int m_nRoadType = 0;
		int m_nSupportType = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nSlope, "slope");
			IO_MEMBER(m_nRoadType, "type");
			IO_MEMBER(m_nSupportType, "support");
		}
	};

	//what a facility has besides its object, that is one of the saved objects
	struct SSavedFacility
	{
		int m_nX = 0, m_nY = 0;
		std::string m_sName;
		int m_nPrice = 0; //in cents
		int m_nVisitors = 0;
		std::string m_sIncome; //in cents. The numbers of the format are only 32 bit integers
		int m_nTrash = 0; //in a trash can

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nTrash, "trash");
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_sName, "name");
			IO_MEMBER(m_nPrice, "price");
			IO_MEMBER(m_nVisitors, "visitors");
			IO_MEMBER(m_sIncome, "income");
		}
	};

	struct SSavedLitter
	{
		double m_fX = 0, m_fY = 0;
		int m_nLevel = 0;
		int m_nLook = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_fX, "x");
			IO_MEMBER(m_fY, "y");
			IO_MEMBER(m_nLevel, "level");
			IO_MEMBER(m_nLook, "look");
		}
	};

	struct SSavedPoolTile
	{
		int m_nX = 0, m_nY = 0;
		int m_nHeight = 0;
		int m_nPoolID = 0;
		int m_nDepth = 0;
		int m_nLadders = 0, m_nStairs = -1;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_nPoolID, "pool");
			IO_MEMBER(m_nDepth, "depth");
			IO_MEMBER(m_nLadders, "ladders");
			IO_MEMBER(m_nStairs, "stairs");
		}
	};

	struct SSavedPipe
	{
		int m_nX = 0, m_nY = 0;
		int m_nLevel = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nX, "x");
			IO_MEMBER(m_nY, "y");
			IO_MEMBER(m_nLevel, "level");
		}
	};

	struct SSavedPool
	{
		int m_nID = 0;
		int m_nPoolType = 0;
		std::string m_sName;
		EPoolState m_eState = EPoolState::Empty;
		double m_fWater = 0;
		double m_fDirt = 0;
		double m_fTemperature = 0;
		int m_nTarget = 28;
		int m_nReplacement = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nID, "id");
			IO_MEMBER(m_nPoolType, "type");
			IO_MEMBER(m_sName, "name");
			IO_MEMBER(m_eState, "state");
			IO_MEMBER(m_fWater, "water");
			IO_MEMBER(m_fDirt, "dirt");
			IO_MEMBER(m_fTemperature, "temperature");
			IO_MEMBER(m_nTarget, "targettemperature");
			IO_MEMBER(m_nReplacement, "replacement");
		}
	};

	//in cents
	struct SSavedMonth
	{
		std::string m_sEntrance, m_sChanging, m_sToilet, m_sFood, m_sDrink, m_sFoodSupplies, m_sDrinkSupplies, m_sWater, m_sHeating, m_sFilters, m_sWages, m_sBuilding;
		int m_nGuests = 0;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_sEntrance, "entrance");
			IO_MEMBER(m_sChanging, "changing");
			IO_MEMBER(m_sToilet, "toilet");
			IO_MEMBER(m_sFood, "food");
			IO_MEMBER(m_sDrink, "drink");
			IO_MEMBER(m_sFoodSupplies, "foodsupplies");
			IO_MEMBER(m_sDrinkSupplies, "drinksupplies");
			IO_MEMBER(m_sWater, "water");
			IO_MEMBER(m_sHeating, "heating");
			IO_MEMBER(m_sFilters, "filters");
			IO_MEMBER(m_sWages, "wages");
			IO_MEMBER(m_sBuilding, "building");
			IO_MEMBER(m_nGuests, "guests");
		}
	};

	struct SMapSave
	{
		int m_nVersion = 0;
		std::string m_sLevel; //the park was started from this level, empty: the test map, or it is a level itself
		int m_nGuests = 0; //how many there are
		std::vector<SSavedGuest> m_aGuests;
		int m_nWidth = 0, m_nHeight = 0;

		//the types used on the map, by name
		std::vector<std::string> m_aTileTypes;
		std::vector<std::string> m_aRoadTypes;
		std::vector<std::string> m_aSupportTypes;
		std::vector<std::string> m_aPoolTypes;
		std::string m_sCliffType;

		//one row of the map in each: the four corners of every tile, the ground type, the level of the water
		std::vector<std::vector<int>> m_aHeights;
		std::vector<std::vector<int>> m_aGround;
		std::vector<std::vector<int>> m_aWater;
		std::vector<std::vector<int>> m_aOwned; //1: the land of the park

		std::vector<SSavedObject> m_aObjects;
		std::vector<SSavedEdge> m_aEdges;
		std::vector<SSavedRoad> m_aRoads;
		std::vector<SSavedPoolTile> m_aPoolTiles;
		std::vector<SSavedPool> m_aPools;
		std::vector<SSavedPipe> m_aPipes;
		std::vector<SSavedFacility> m_aFacilities;
		std::vector<SSavedLitter> m_aLitter;
		std::vector<SSavedMachine> m_aMachines;
		std::vector<SSavedWorker> m_aStaff;
		std::string m_sMoney; //in cents
		int m_nEntranceFee = 1000;
		double m_fRating = 0.5;
		double m_fGuestRate = 1;
		int m_nFirstMonth = 3, m_nLastMonth = 10; //the season, 1: January
		std::vector<SSavedMonth> m_aLedger; //every month since the start, the last one is the current one
		double m_fMonthTime = 0; //seconds since the start of the current month
		double m_fWaterBill = 0, m_fHeatingBill = 0, m_fFilterBill = 0, m_fWageBill = 0; //in cents, of the current month
		std::vector<double> m_aOutside; //the climate, 12 months
		double m_fTapBase = 12, m_fTapChange = 0.4;

		void DefineSchema(CIOSchema& Schema)
		{
			IO_MEMBER(m_nVersion, "version");
			IO_MEMBER(m_sLevel, "level");
			IO_MEMBER(m_nGuests, "guests");
			IO_MEMBER(m_nWidth, "width");
			IO_MEMBER(m_nHeight, "height");
			IO_MEMBER(m_aTileTypes, "groundtypes");
			IO_MEMBER(m_aRoadTypes, "roadtypes");
			IO_MEMBER(m_aSupportTypes, "supporttypes");
			IO_MEMBER(m_aPoolTypes, "pooltypes");
			IO_MEMBER(m_sCliffType, "cliff");
			IO_MEMBER(m_aHeights, "heights");
			IO_MEMBER(m_aGround, "ground");
			IO_MEMBER(m_aWater, "water");
			IO_MEMBER(m_aOwned, "owned");
			IO_MEMBER(m_aObjects, "objects");
			IO_MEMBER(m_aEdges, "railings");
			IO_MEMBER(m_aRoads, "roads");
			IO_MEMBER(m_aPoolTiles, "pooltiles");
			IO_MEMBER(m_aPools, "pools");
			IO_MEMBER(m_aPipes, "pipes");
			IO_MEMBER(m_aFacilities, "facilities");
			IO_MEMBER(m_aLitter, "litter");
			IO_MEMBER(m_aGuests, "guestlist");
			IO_MEMBER(m_aMachines, "machines");
			IO_MEMBER(m_aStaff, "staff");
			IO_MEMBER(m_sMoney, "money");
			IO_MEMBER(m_nEntranceFee, "entrancefee");
			IO_MEMBER(m_fRating, "rating");
			IO_MEMBER(m_fGuestRate, "guestrate");
			IO_MEMBER(m_nFirstMonth, "firstmonth");
			IO_MEMBER(m_nLastMonth, "lastmonth");
			IO_MEMBER(m_aLedger, "ledger");
			IO_MEMBER(m_fMonthTime, "monthtime");
			IO_MEMBER(m_fWaterBill, "waterbill");
			IO_MEMBER(m_fHeatingBill, "heatingbill");
			IO_MEMBER(m_fFilterBill, "filterbill");
			IO_MEMBER(m_fWageBill, "wagebill");
			IO_MEMBER(m_aOutside, "outsidetemperatures");
			IO_MEMBER(m_fTapBase, "taptemperature");
			IO_MEMBER(m_fTapChange, "tapchange");
		}
	};

	const CIOSchema& GetSaveSchema()
	{
		static const CIOSchema Schema = CIOSchema::Create<SMapSave>();
		return Schema;
	}

	//the name of an object of the data store, empty if it isn't there
	template <class T>
	std::string FindName(const T* pObject)
	{
		for (const auto& Item : CDataStore::GetInstance().GetAll<T>())
		{
			if (&Item.second == pObject) return Item.first;
		}
		return std::string();
	}

	template <class T>
	std::vector<std::string> GetNames(const std::vector<TDataLink<T>>& aLinks)
	{
		std::vector<std::string> aNames;
		for (const TDataLink<T>& Link : aLinks) aNames.push_back(Link.GetName());
		return aNames;
	}

	template <class T>
	std::vector<TDataLink<T>> MakeLinks(const std::vector<std::string>& aNames)
	{
		std::vector<TDataLink<T>> aLinks;
		for (const std::string& sName : aNames) aLinks.push_back(TDataLink<T>(sName));
		return aLinks;
	}

	//all the folders of the path, the ones that are there already are left as they are
	void MakeFolders(const std::wstring& sPath)
	{
		for (size_t i = sPath.find_first_of(L"/\\"); i != std::wstring::npos; i = sPath.find_first_of(L"/\\", i + 1))
		{
			if (i > 0) _wmkdir(sPath.substr(0, i).c_str());
		}
	}

	//Like json11's dump, but the lists of the top level are written one item in a line, so the file can be read and compared
	std::string DumpSave(const json11::Json& jSave)
	{
		std::string sResult = "{\n";
		bool bFirst = true;
		for (const auto& Item : jSave.object_items())
		{
			if (!bFirst) sResult += ",\n";
			bFirst = false;
			sResult += "\t" + json11::Json(Item.first).dump() + ": ";

			const json11::Json::array& aItems = Item.second.array_items();
			const bool bList = Item.second.is_array() && !aItems.empty() && (aItems[0].is_array() || aItems[0].is_object());
			if (!bList)
			{
				sResult += Item.second.dump();
				continue;
			}
			sResult += "[\n";
			for (size_t i = 0; i < aItems.size(); ++i)
			{
				sResult += "\t\t" + aItems[i].dump() + (i + 1 < aItems.size() ? ",\n" : "\n");
			}
			sResult += "\t]";
		}
		return sResult + "\n}\n";
	}
}

bool CTiledMap::SaveToFile(const std::string& sPath, std::string& sError) const
{
	SMapSave Save;
	Save.m_nVersion = g_nSaveVersion;
	Save.m_sLevel = m_sLevelName;
	Save.m_nGuests = (int)m_Guests.GetCount();
	Save.m_aGuests = m_Guests.GetSaved();
	Save.m_nWidth = m_vSize.x;
	Save.m_nHeight = m_vSize.y;
	Save.m_aTileTypes = GetNames(m_aTileTypes);
	Save.m_aRoadTypes = GetNames(m_aRoadTypes);
	Save.m_aSupportTypes = GetNames(m_aSupportTypes);
	Save.m_aPoolTypes = GetNames(m_aPoolTypes);
	Save.m_sCliffType = m_CliffType.GetName();

	for (int y = 0; y < m_vSize.y; ++y)
	{
		std::vector<int> aHeights, aGround, aWater, aOwned;
		for (int x = 0; x < m_vSize.x; ++x)
		{
			const STileData& Tile = m_aTiles[y * m_vSize.x + x];
			aHeights.insert(aHeights.end(), Tile.m_aHeights, Tile.m_aHeights + 4);
			aGround.push_back(Tile.m_nTileType);
			aWater.push_back(Tile.m_nWaterHeight);
			aOwned.push_back(Tile.m_bOwned ? 1 : 0);
		}
		Save.m_aHeights.push_back(aHeights);
		Save.m_aGround.push_back(aGround);
		Save.m_aWater.push_back(aWater);
		Save.m_aOwned.push_back(aOwned);
	}

	for (int y = 0; y < m_vSize.y; ++y)
	{
		for (int x = 0; x < m_vSize.x; ++x)
		{
			const int nIndex = y * m_vSize.x + x;
			for (const SPlacedObject& Object : m_aObjects[nIndex])
			{
				SSavedObject Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_sAsset = FindName(Object.m_pAsset);
				Saved.m_nHeight = Object.m_nHeight;
				Saved.m_nCorner = Object.m_nCorner;
				Saved.m_nRotation = Object.m_nRotation;
				Save.m_aObjects.push_back(Saved);
			}
			for (const SPlacedEdge& Edge : m_aEdges[nIndex])
			{
				SSavedEdge Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_sAsset = FindName(Edge.m_pAsset);
				Saved.m_nHeight = Edge.m_nHeight;
				Saved.m_nSlope = Edge.m_nSlope;
				Saved.m_nEdge = Edge.m_nEdge;
				Save.m_aEdges.push_back(Saved);
			}
			for (const SRoad& Road : m_aRoads[nIndex])
			{
				SSavedRoad Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_nHeight = Road.m_nHeight;
				Saved.m_nSlope = Road.m_nSlope;
				Saved.m_nRoadType = Road.m_nRoadType;
				Saved.m_nSupportType = Road.m_nSupportType;
				Save.m_aRoads.push_back(Saved);
			}
			for (const SPoolTile& Tile : m_aPoolTiles[nIndex])
			{
				SSavedPoolTile Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_nHeight = Tile.m_nHeight;
				Saved.m_nPoolID = Tile.m_nPoolID;
				Saved.m_nDepth = Tile.m_nDepth;
				Saved.m_nLadders = Tile.m_nLadders;
				Saved.m_nStairs = Tile.m_nStairs;
				Save.m_aPoolTiles.push_back(Saved);
			}
			for (const SPipe& Pipe : m_aPipes[nIndex])
			{
				if (Pipe.m_pPart) continue; //comes from its object
				SSavedPipe Saved;
				Saved.m_nX = x;
				Saved.m_nY = y;
				Saved.m_nLevel = Pipe.m_nLevel;
				Save.m_aPipes.push_back(Saved);
			}
		}
	}

	for (const std::unique_ptr<CPool>& pPool : m_aPools)
	{
		SSavedPool Saved;
		Saved.m_nID = pPool->GetID();
		Saved.m_nPoolType = pPool->GetPoolType();
		Saved.m_sName = pPool->GetName();
		Saved.m_eState = pPool->GetState();
		Saved.m_fWater = pPool->GetWater()->m_fAmount;
		Saved.m_fDirt = pPool->GetWater()->m_fDirt;
		Saved.m_fTemperature = pPool->GetWater()->m_fTemperature;
		Saved.m_nTarget = pPool->GetTargetTemperature();
		Saved.m_nReplacement = pPool->GetReplacement();
		Save.m_aPools.push_back(Saved);
	}

	for (const auto& Item : m_Park.GetFacilities())
	{
		SSavedFacility Saved;
		Saved.m_nX = Item.second.m_vTile.x;
		Saved.m_nY = Item.second.m_vTile.y;
		Saved.m_sName = Item.second.m_sName;
		Saved.m_nPrice = Item.second.m_nPrice;
		Saved.m_nVisitors = Item.second.m_nVisitors;
		Saved.m_sIncome = std::to_string(Item.second.m_nIncome);
		Saved.m_nTrash = Item.second.m_nTrash;
		Save.m_aFacilities.push_back(Saved);
	}
	for (const SLitter& Litter : m_Park.GetLitter())
	{
		SSavedLitter Saved;
		Saved.m_fX = Litter.m_vPos.x;
		Saved.m_fY = Litter.m_vPos.y;
		Saved.m_nLevel = Litter.m_nLevel;
		Saved.m_nLook = Litter.m_nLook;
		Save.m_aLitter.push_back(Saved);
	}
	for (const auto& Item : m_Park.GetMachines())
	{
		SSavedMachine Saved;
		Saved.m_nX = Item.second.m_vTile.x;
		Saved.m_nY = Item.second.m_vTile.y;
		Saved.m_fAge = Item.second.m_fAge;
		Saved.m_bBroken = Item.second.m_bBroken;
		Saved.m_fRepaired = Item.second.m_fRepaired;
		Save.m_aMachines.push_back(Saved);
	}
	for (const SWorker& Worker : m_Staff.GetWorkers())
	{
		SSavedWorker Saved;
		Saved.m_nID = Worker.m_nID;
		Saved.m_sName = Worker.m_sName;
		Saved.m_eJob = Worker.m_eJob;
		Saved.m_fX = Worker.m_vPos.x;
		Saved.m_fY = Worker.m_vPos.y;
		Saved.m_nLevel = Worker.m_nLevel;
		Saved.m_fTargetX = Worker.m_vTarget.x;
		Saved.m_fTargetY = Worker.m_vTarget.y;
		Saved.m_nTargetLevel = Worker.m_nTargetLevel;
		Saved.m_nDirection = Worker.m_nDirection;
		Saved.m_fWait = Worker.m_fWait;
		const auto itMachine = m_Park.GetMachines().find(Worker.m_nMachine);
		if (itMachine != m_Park.GetMachines().end()) Saved.m_aMachine = { itMachine->second.m_vTile.x, itMachine->second.m_vTile.y };
		Saved.m_bRepairing = Worker.m_bRepairing;
		if (Worker.m_bCleaning) Saved.m_aCleaned = { Worker.m_vCleaned.x, Worker.m_vCleaned.y, Worker.m_nCleanedLevel };
		Saved.m_bEmptying = Worker.m_nEmptied != 0;
		Saved.m_fWork = Worker.m_fWork;
		Saved.m_bFired = Worker.m_bFired;
		Save.m_aStaff.push_back(Saved);
	}
	Save.m_nEntranceFee = m_Park.GetEntranceFee();
	Save.m_fRating = m_Park.GetRating();
	Save.m_fGuestRate = m_fGuestRate;
	Save.m_sMoney = std::to_string(m_Park.GetMoney());
	Save.m_nFirstMonth = m_Park.GetCalendar().GetFirstMonth();
	Save.m_nLastMonth = m_Park.GetCalendar().GetLastMonth();
	Save.m_fMonthTime = m_Park.GetCalendar().GetMonthTime();
	Save.m_fWaterBill = m_Park.GetWaterBill();
	Save.m_fHeatingBill = m_Park.GetHeatingBill();
	Save.m_fFilterBill = m_Park.GetFilterBill();
	Save.m_fWageBill = m_Park.GetWageBill();
	const SClimate& Climate = m_Park.GetCalendar().GetClimate();
	Save.m_aOutside.assign(Climate.m_aOutside, Climate.m_aOutside + 12);
	Save.m_fTapBase = Climate.m_fTapBase;
	Save.m_fTapChange = Climate.m_fTapChange;
	for (const SLedgerMonth& Month : m_Park.GetLedger())
	{
		SSavedMonth Saved;
		Saved.m_sEntrance = std::to_string(Month.m_aAmounts[Ledger_Entrance]);
		Saved.m_sChanging = std::to_string(Month.m_aAmounts[Ledger_Changing]);
		Saved.m_sToilet = std::to_string(Month.m_aAmounts[Ledger_Toilet]);
		Saved.m_sFood = std::to_string(Month.m_aAmounts[Ledger_Food]);
		Saved.m_sDrink = std::to_string(Month.m_aAmounts[Ledger_Drink]);
		Saved.m_sFoodSupplies = std::to_string(Month.m_aAmounts[Ledger_FoodSupplies]);
		Saved.m_sDrinkSupplies = std::to_string(Month.m_aAmounts[Ledger_DrinkSupplies]);
		Saved.m_sWater = std::to_string(Month.m_aAmounts[Ledger_Water]);
		Saved.m_sHeating = std::to_string(Month.m_aAmounts[Ledger_Heating]);
		Saved.m_sFilters = std::to_string(Month.m_aAmounts[Ledger_Filters]);
		Saved.m_sWages = std::to_string(Month.m_aAmounts[Ledger_Wages]);
		Saved.m_sBuilding = std::to_string(Month.m_aAmounts[Ledger_Building]);
		Saved.m_nGuests = Month.m_nGuests;
		Save.m_aLedger.push_back(Saved);
	}

	//everything is written, also what equals the defaults, so the file doesn't change its meaning when the defaults change
	json11::Json jSave;
	GetSaveSchema().Write(&Save, jSave, false);

	//into a new file first, so a failed write doesn't destroy the old save
	const std::wstring sWidePath = GameFiles::ToWide(sPath);
	const std::wstring sTempPath = sWidePath + L".tmp";
	MakeFolders(sWidePath);
	{
		std::ofstream File(sTempPath.c_str(), std::ios::binary);
		File << DumpSave(jSave);
		if (!File)
		{
			sError = "Can't write " + sPath + ".tmp";
			return false;
		}
	}
	if (!MoveFileExW(sTempPath.c_str(), sWidePath.c_str(), MOVEFILE_REPLACE_EXISTING))
	{
		sError = "Can't replace " + sPath;
		return false;
	}
	return true;
}

bool CTiledMap::LoadFromFile(const std::string& sPath, std::string& sError)
{
	//everything is checked before the map is changed
	std::ifstream File(GameFiles::ToWide(sPath).c_str(), std::ios::binary);
	if (!File)
	{
		sError = "Can't open " + sPath;
		return false;
	}
	const std::string sContent((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
	std::string sParseError;
	const json11::Json jSave = json11::Json::parse(sContent, sParseError);
	if (!sParseError.empty())
	{
		sError = sPath + " is not valid json: " + sParseError;
		return false;
	}

	SMapSave Save;
	if (!GetSaveSchema().Read(&Save, jSave))
	{
		sError = sPath + " has values of a wrong type";
		return false;
	}
	if (Save.m_nVersion < 1 || Save.m_nVersion > g_nSaveVersion)
	{
		sError = sPath + " has an unknown version: " + std::to_string(Save.m_nVersion);
		return false;
	}
	const int nWidth = Save.m_nWidth, nHeight = Save.m_nHeight;
	auto IsGrid = [&](const std::vector<std::vector<int>>& aRows, int nPerTile)
	{
		if ((int)aRows.size() != nHeight) return false;
		for (const std::vector<int>& aRow : aRows)
		{
			if ((int)aRow.size() != nWidth * nPerTile) return false;
		}
		return true;
	};
	if (nWidth <= 0 || nHeight <= 0 || !IsGrid(Save.m_aHeights, 4) || !IsGrid(Save.m_aGround, 1) || !IsGrid(Save.m_aWater, 1) || !IsGrid(Save.m_aOwned, 1))
	{
		sError = sPath + " doesn't have a whole map in it";
		return false;
	}

	//the old map is gone from here
	ClearMap({ nWidth, nHeight });
	m_sLevelName = Save.m_sLevel;

	m_aTileTypes = MakeLinks<CTileAsset>(Save.m_aTileTypes);
	m_aRoadTypes = MakeLinks<CRoadAsset>(Save.m_aRoadTypes);
	m_aSupportTypes = MakeLinks<CSupportAsset>(Save.m_aSupportTypes);
	m_aPoolTypes = MakeLinks<CPoolAsset>(Save.m_aPoolTypes);
	m_CliffType.SetName(Save.m_sCliffType);
	AddMissingTypes();

	if (m_nRoadToBuild >= m_aRoadTypes.size()) m_nRoadToBuild = 0;
	if (m_nSupportToBuild >= m_aSupportTypes.size()) m_nSupportToBuild = 0;
	if (m_nPoolToBuild >= m_aPoolTypes.size()) m_nPoolToBuild = 0;
	if (m_nGroundToPaint >= m_aTileTypes.size()) m_nGroundToPaint = 0;

	//What doesn't fit (off the map, an unknown asset or type) is left out, and counted
	int nSkipped = 0;
	auto IsOnMap = [&](int x, int y) { return x >= 0 && x < nWidth && y >= 0 && y < nHeight; };

	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			STileData& Tile = m_aTiles[y * nWidth + x];
			for (int i = 0; i < 4; ++i) Tile.m_aHeights[i] = (std::max)(0, Save.m_aHeights[y][x * 4 + i]);
			const int nType = Save.m_aGround[y][x];
			Tile.m_nTileType = nType >= 0 && nType < (int)m_aTileTypes.size() ? (uint8_t)nType : 0;
			if (Tile.m_nTileType != nType) ++nSkipped;
			Tile.m_nWaterHeight = (std::max)(0, Save.m_aWater[y][x]);
			Tile.m_bOwned = Save.m_aOwned[y][x] != 0;
			UpdateTileHeight(Tile);
		}
	}

	for (const SSavedObject& Saved : Save.m_aObjects)
	{
		const CAsset* pAsset = CDataStore::GetInstance().Get<CAsset>(Saved.m_sAsset);
		if (!pAsset || !IsOnMap(Saved.m_nX, Saved.m_nY))
		{
			++nSkipped;
			continue;
		}
		SPlacedObject Object;
		Object.m_pAsset = pAsset;
		Object.m_nHeight = Saved.m_nHeight;
		Object.m_nCorner = (uint8_t)(Saved.m_nCorner & 3);
		Object.m_nRotation = (uint8_t)(Saved.m_nRotation & 3);
		m_aObjects[Saved.m_nY * nWidth + Saved.m_nX].push_back(Object);
		if (pAsset->IsFacility()) m_Park.AddFacility(pAsset, { Saved.m_nX, Saved.m_nY }, Saved.m_nHeight / 16, Saved.m_nRotation);
		if (pAsset->IsMachine()) m_Park.AddMachine(pAsset, { Saved.m_nX, Saved.m_nY }, Saved.m_nHeight / 16);
	}

	for (const SSavedFacility& Saved : Save.m_aFacilities)
	{
		SFacility* pFacility = m_Park.FindFacilityAt({ Saved.m_nX, Saved.m_nY });
		if (!pFacility)
		{
			++nSkipped;
			continue;
		}
		pFacility->m_sName = Saved.m_sName;
		pFacility->m_nPrice = (std::min)((std::max)(Saved.m_nPrice, 0), (int)CPark::s_nMaxPrice);
		pFacility->m_nVisitors = Saved.m_nVisitors;
		pFacility->m_nTrash = Saved.m_nTrash;
		pFacility->m_nIncome = std::strtoll(Saved.m_sIncome.c_str(), nullptr, 10);
	}
	for (const SSavedLitter& Saved : Save.m_aLitter)
	{
		if (!IsOnMap((int)std::floor(Saved.m_fX), (int)std::floor(Saved.m_fY)))
		{
			++nSkipped;
			continue;
		}
		SLitter Litter;
		Litter.m_vPos = Vec((float)Saved.m_fX, (float)Saved.m_fY);
		Litter.m_nLevel = Saved.m_nLevel;
		Litter.m_nLook = Saved.m_nLook;
		m_Park.AddLitter(Litter);
	}
	for (const SSavedMachine& Saved : Save.m_aMachines)
	{
		SMachine* pMachine = m_Park.FindMachineAt({ Saved.m_nX, Saved.m_nY });
		if (!pMachine)
		{
			++nSkipped;
			continue;
		}
		pMachine->m_fAge = Saved.m_fAge;
		pMachine->m_bBroken = Saved.m_bBroken;
		pMachine->m_fRepaired = Saved.m_fRepaired;
	}
	//they go on with what they did. The machines and trash cans have new IDs
	for (const SSavedWorker& Saved : Save.m_aStaff)
	{
		SWorker Worker;
		Worker.m_nID = Saved.m_nID;
		Worker.m_sName = Saved.m_sName;
		Worker.m_eJob = Saved.m_eJob;
		Worker.m_vPos = Vec((float)Saved.m_fX, (float)Saved.m_fY);
		Worker.m_nLevel = Saved.m_nLevel;
		Worker.m_vTarget = Vec((float)Saved.m_fTargetX, (float)Saved.m_fTargetY); //if there is no way there, OnWalkMapChanged corrects it
		Worker.m_nTargetLevel = Saved.m_nTargetLevel;
		Worker.m_nDirection = Saved.m_nDirection;
		Worker.m_fWait = (float)Saved.m_fWait;
		const SMachine* pMachine = Saved.m_aMachine.size() == 2 ? m_Park.FindMachineAt({ Saved.m_aMachine[0], Saved.m_aMachine[1] }) : nullptr;
		if (pMachine)
		{
			Worker.m_nMachine = pMachine->m_nID;
			Worker.m_bRepairing = Saved.m_bRepairing;
		}
		if (Saved.m_aCleaned.size() == 3)
		{
			Worker.m_bCleaning = true;
			Worker.m_vCleaned = { Saved.m_aCleaned[0], Saved.m_aCleaned[1] };
			Worker.m_nCleanedLevel = Saved.m_aCleaned[2];
			const SFacility* pTrashCan = Saved.m_bEmptying ? m_Park.FindFacilityAt(Worker.m_vCleaned) : nullptr;
			if (pTrashCan && pTrashCan->IsTrashCan()) Worker.m_nEmptied = pTrashCan->m_nID;
			if (!Saved.m_bEmptying || Worker.m_nEmptied != 0) Worker.m_fWork = (float)Saved.m_fWork;
		}
		Worker.m_bFired = Saved.m_bFired;
		m_Staff.Restore(Worker);
	}
	m_Park.SetEntranceFee(Save.m_nEntranceFee);
	m_Park.SetRating(Save.m_fRating);
	m_fGuestRate = (std::max)(0.0, Save.m_fGuestRate);
	m_Park.SetMoney(std::strtoll(Save.m_sMoney.c_str(), nullptr, 10));
	m_Park.SetSeason(Save.m_nFirstMonth, Save.m_nLastMonth);
	std::vector<SLedgerMonth> aLedger;
	for (const SSavedMonth& Saved : Save.m_aLedger)
	{
		SLedgerMonth Month;
		Month.m_aAmounts[Ledger_Entrance] = std::strtoll(Saved.m_sEntrance.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Changing] = std::strtoll(Saved.m_sChanging.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Toilet] = std::strtoll(Saved.m_sToilet.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Food] = std::strtoll(Saved.m_sFood.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Drink] = std::strtoll(Saved.m_sDrink.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_FoodSupplies] = std::strtoll(Saved.m_sFoodSupplies.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_DrinkSupplies] = std::strtoll(Saved.m_sDrinkSupplies.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Water] = std::strtoll(Saved.m_sWater.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Heating] = std::strtoll(Saved.m_sHeating.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Filters] = std::strtoll(Saved.m_sFilters.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Wages] = std::strtoll(Saved.m_sWages.c_str(), nullptr, 10);
		Month.m_aAmounts[Ledger_Building] = std::strtoll(Saved.m_sBuilding.c_str(), nullptr, 10);
		Month.m_nGuests = Saved.m_nGuests;
		aLedger.push_back(Month);
	}
	m_Park.SetLedger(aLedger, Save.m_fMonthTime);
	m_Park.SetWaterBill((std::max)(0.0, Save.m_fWaterBill));
	m_Park.SetHeatingBill((std::max)(0.0, Save.m_fHeatingBill));
	m_Park.SetFilterBill((std::max)(0.0, Save.m_fFilterBill));
	m_Park.SetWageBill((std::max)(0.0, Save.m_fWageBill));
	SClimate Climate;
	if (Save.m_aOutside.size() == 12) std::copy(Save.m_aOutside.begin(), Save.m_aOutside.end(), Climate.m_aOutside);
	Climate.m_fTapBase = Save.m_fTapBase;
	Climate.m_fTapChange = Save.m_fTapChange;
	m_Park.SetClimate(Climate);

	for (const SSavedEdge& Saved : Save.m_aEdges)
	{
		const CEdgeAsset* pAsset = CDataStore::GetInstance().Get<CEdgeAsset>(Saved.m_sAsset);
		if (!pAsset || !IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nSlope < -1 || Saved.m_nSlope > 1)
		{
			++nSkipped;
			continue;
		}
		SPlacedEdge Edge;
		Edge.m_pAsset = pAsset;
		Edge.m_nHeight = Saved.m_nHeight;
		Edge.m_nSlope = Saved.m_nSlope;
		Edge.m_nEdge = (uint8_t)(Saved.m_nEdge & 3);
		m_aEdges[Saved.m_nY * nWidth + Saved.m_nX].push_back(Edge);
	}

	for (const SSavedRoad& Saved : Save.m_aRoads)
	{
		if (!IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nSlope < -1 || Saved.m_nSlope > 3
			|| Saved.m_nRoadType < 0 || Saved.m_nRoadType >= (int)m_aRoadTypes.size()
			|| Saved.m_nSupportType < 0 || Saved.m_nSupportType >= (int)m_aSupportTypes.size())
		{
			++nSkipped;
			continue;
		}
		SRoad Road;
		Road.m_nHeight = Saved.m_nHeight;
		Road.m_nSlope = Saved.m_nSlope;
		Road.m_nRoadType = (uint8_t)Saved.m_nRoadType;
		Road.m_nSupportType = (uint8_t)Saved.m_nSupportType;
		m_aRoads[Saved.m_nY * nWidth + Saved.m_nX].push_back(Road);
	}

	for (const SSavedPool& Saved : Save.m_aPools)
	{
		if (Saved.m_nID <= 0 || GetPool(Saved.m_nID) || Saved.m_nPoolType < 0 || Saved.m_nPoolType >= (int)m_aPoolTypes.size())
		{
			++nSkipped;
			continue;
		}
		m_aPools.push_back(std::make_unique<CPool>(Saved.m_nID, (uint8_t)Saved.m_nPoolType));
		CPool& Pool = *m_aPools.back();
		Pool.SetName(Saved.m_sName);
		SPoolWater Water;
		Water.m_fAmount = Saved.m_fWater;
		Water.m_fDirt = Saved.m_fDirt;
		Water.m_fTemperature = Saved.m_fTemperature;
		Pool.Restore(Saved.m_eState, Water);
		Pool.SetTargetTemperature(Saved.m_nTarget);
		Pool.SetReplacement(Saved.m_nReplacement);
		m_nLastPoolID = (std::max)(m_nLastPoolID, Saved.m_nID);
	}

	for (const SSavedPoolTile& Saved : Save.m_aPoolTiles)
	{
		CPool* pPool = GetPool(Saved.m_nPoolID);
		if (!pPool || !IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nDepth < 0 || Saved.m_nDepth > 255)
		{
			++nSkipped;
			continue;
		}
		SPoolTile Tile;
		Tile.m_nHeight = Saved.m_nHeight;
		Tile.m_nPoolID = Saved.m_nPoolID;
		Tile.m_nDepth = (uint8_t)Saved.m_nDepth;
		Tile.m_nLadders = (uint8_t)(Saved.m_nLadders & 15);
		Tile.m_nStairs = Saved.m_nStairs >= 0 && Saved.m_nStairs < 4 ? (int8_t)Saved.m_nStairs : -1;
		m_aPoolTiles[Saved.m_nY * nWidth + Saved.m_nX].push_back(Tile);
		pPool->AddTile({ Saved.m_nX, Saved.m_nY });
		pPool->m_nHeight = Saved.m_nHeight;
	}

	for (const SSavedPipe& Saved : Save.m_aPipes)
	{
		const SPipeCell Cell({ Saved.m_nX, Saved.m_nY }, Saved.m_nLevel);
		if (!IsOnMap(Saved.m_nX, Saved.m_nY) || Saved.m_nLevel < 0 || FindPipe(Cell))
		{
			++nSkipped;
			continue;
		}
		AddPipe(Cell);
	}
	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			for (const SPlacedObject& Object : m_aObjects[y * nWidth + x])
			{
				if (Object.m_pAsset->GetWaterPart() != EWaterPart::None) AddWaterPart(Object, { x,y });
			}
		}
	}
	m_bPipesChanged = true;

	//The sprites, after everything is there: the roads and pools look at their neighbours, the supports at what is below them.
	//The connections first, the terrain draws the roads and pools again with them.
	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			for (SRoad& Road : m_aRoads[y * nWidth + x]) Road.m_nConnections = GetRoadConnections(Road, { x,y });
			UpdatePoolTiles({ x,y });
			UpdatePipeConnections({ x,y });
		}
	}
	for (int y = 0; y < nHeight; ++y)
	{
		for (int x = 0; x < nWidth; ++x)
		{
			const IntVec vPos = { x,y };
			UpdateTerrainSprites(vPos);
			for (const SPlacedObject& Object : m_aObjects[y * nWidth + x])
			{
				m_Renderer.AddSprite(vPos, GetObjectSlot(Object), GetObjectSprite(Object));
			}
			for (const SPlacedEdge& Edge : m_aEdges[y * nWidth + x])
			{
				STileData Surface = m_aTiles[y * nWidth + x];
				Surface.m_aHeights[Edge.m_nEdge] = Edge.GetFirstHeight();
				Surface.m_aHeights[(Edge.m_nEdge + 1) % 4] = Edge.GetSecondHeight();
				m_Renderer.AddSprite(vPos, (STileSpriteData::ETileSpriteSlot)(STileSpriteData::Side0 + Edge.m_nEdge), GetEdgeSprite(*Edge.m_pAsset, Edge.m_nEdge, Surface));
			}
		}
	}

	m_WalkMap.MarkAllChanged();
	if (!Save.m_aGuests.empty())
	{
		UpdateWalkMap();
		for (const std::unique_ptr<CPool>& pPool : m_aPools) m_WalkMap.SetDestinationWater(pPool->m_nDestination, pPool->GetWater()->m_fTemperature, pPool->GetWater()->m_fDirt); //they look at it right away
		m_Guests.Restore(Save.m_aGuests);
	}
	else AddGuests((std::max)(0, Save.m_nGuests)); //a save without the guests: the same number of new ones come

	if (nSkipped > 0)
	{
		sError = std::to_string(nSkipped) + " things in " + sPath + " didn't fit the map or the assets, they were left out";
	}
	return true;
}
