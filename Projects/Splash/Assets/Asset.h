#pragma once
#include "Handy2D.h"
#include "Map/TiledMapRenderer.h"
#include "Map/Box.h"
#include "Assets/Facility.h"
#include "Data/DataStore.h"

//What an object does with the water. These have a part right below the ground, the pipes connect to it from every side
enum class EWaterPart
{
	None,
	Intake, //the water comes from here. The level says where they are
	Pump //fills the pools next to it
};

ENUM_STRINGS(EWaterPart,
	{ EWaterPart::None,   "none" },
	{ EWaterPart::Intake, "intake" },
	{ EWaterPart::Pump,   "pump" }
)

//an asset is a description of an object that can be placed on the map
//Assets are in the data store (CDataStore), loaded from files like: { "tree": { "$type": "CAsset", ... } }
class CAsset
{
public:

	void DefineSchema( CIOSchema& Schema );
	int GetBuildPrice() const { return m_nBuildPrice; }
	int GetDestroyPrice() const { return m_nDestroyPrice; }
	double GetScenery() const { return m_fScenery; }
	STileSpriteData::ETileSpriteSlot GetSpriteSlot() const { return m_eSpriteSlot; }
	const SSpriteData& GetSpriteData() const { return m_SpriteData; }
	const std::vector<SBox>& GetBoxes() const { return m_aBoxes; }
	const SFacilityInfo& GetFacility() const { return m_Facility; }
	EWaterPart GetWaterPart() const { return m_eWaterPart; }
	double GetFillRate() const { return m_fFillRate; } //of a pump, the water per second it gives to a pool (see SPoolWater)
	double GetHeatPower() const { return m_fHeatPower; } //of a heater, it warms this much water by one degree in a second
	bool IsHeater() const { return m_fHeatPower > 0; }
	double GetCleanRate() const { return m_fCleanRate; } //of a filter, this much water goes through it in a second
	bool IsFilter() const { return m_fCleanRate > 0; }
	int GetMonthlyCost() const { return m_nMonthlyCost; } //of a filter while there is water in the pool, in dollars
	bool IsPoolDevice() const { return IsHeater() || IsFilter(); } //works on the pool next to it
	double GetLifetime() const { return m_fLifetime; } //of a machine, it breaks down after this many months on average
	bool IsMachine() const { return m_fLifetime > 0; }
	double GetRepairTime() const { return m_fRepairTime; } //in seconds, for one mechanic
	const std::shared_ptr<CImageSprite>& GetUndergroundSprite() const { return m_pUndergroundSprite; } //of its water part, placed like the pipes
	bool IsFacility() const { return m_Facility.m_eType != EFacilityType::None; }
private:
	int m_nBuildPrice = 0, m_nDestroyPrice = 0;
	double m_fScenery = 0; //how much prettier it makes the place around it, negative: it is ugly

	SSpriteData m_SpriteData;
	STileSpriteData::ETileSpriteSlot m_eSpriteSlot = STileSpriteData::Object;
	std::vector<SBox> m_aBoxes; //the space it takes up, nothing else can be built there
	SFacilityInfo m_Facility; //optional
	EWaterPart m_eWaterPart = EWaterPart::None;
	double m_fFillRate = 0;
	double m_fHeatPower = 0;
	double m_fCleanRate = 0;
	int m_nMonthlyCost = 0;
	double m_fLifetime = 0, m_fRepairTime = 0;
	std::shared_ptr<CImageSprite> m_pUndergroundSprite;
};
