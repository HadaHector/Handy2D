#pragma once
#include "Handy2D.h"
#include "IO/IOSchema.h"
#include "IO/EnumStrings.h"

//What the guests can do at an object
enum class EFacilityType
{
	None, //only a decoration
	Entrance, //stands over a path on the ground, the guests pay there to get into the park
	ChangingRoom,
	Toilet,
	Food,
	Drink,
	Shower //stands over a path near a pool, some guests wash there before they swim. Always free
};

ENUM_STRINGS(EFacilityType,
	{ EFacilityType::None,         "none" },
	{ EFacilityType::Entrance,     "entrance" },
	{ EFacilityType::ChangingRoom, "changing" },
	{ EFacilityType::Toilet,       "toilet" },
	{ EFacilityType::Food,         "food" },
	{ EFacilityType::Drink,        "drink" },
	{ EFacilityType::Shower,       "shower" }
)

//The part of an asset that makes it a facility
struct SFacilityInfo
{
	EFacilityType m_eType = EFacilityType::None;
	std::string m_sName;
	int m_nPrice = 0; //in cents. A new one starts with this price, and the guests find this one fair
	int m_nCost = 0; //in cents, the park pays this for the supplies of every guest
	double m_fAppeal = 0; //what it adds to the appeal of the park, more appeal brings more guests
	int m_nCapacity = 1; //how many guests can use it at the same time
	double m_fUseTime = 1; //seconds
	bool m_bInside = false; //the guests go inside, they aren't visible while they use it

	bool IsOnPath() const { return m_eType == EFacilityType::Entrance || m_eType == EFacilityType::Shower; } //it stands over a path, and is used there

	void DefineSchema(CIOSchema& Schema)
	{
		IO_MEMBER(m_eType, "type");
		IO_MEMBER(m_sName, "name");
		IO_MEMBER(m_nPrice, "price");
		IO_MEMBER(m_nCost, "cost");
		IO_MEMBER(m_fAppeal, "appeal");
		IO_MEMBER(m_nCapacity, "capacity");
		IO_MEMBER(m_fUseTime, "usetime");
		IO_MEMBER(m_bInside, "inside");
	}
};
