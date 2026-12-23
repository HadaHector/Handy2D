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
	Shower, //next to a path, some guests wash there before they swim. Always free
	Table, //stands on a path, nobody can walk there any more. The guests sit down with their food and drinks, it costs nothing, like the bench
	Bench, //at a side of a path, the guests can still walk there
	TrashCan //the same way
};

ENUM_STRINGS(EFacilityType,
	{ EFacilityType::None,         "none" },
	{ EFacilityType::Entrance,     "entrance" },
	{ EFacilityType::ChangingRoom, "changing" },
	{ EFacilityType::Toilet,       "toilet" },
	{ EFacilityType::Food,         "food" },
	{ EFacilityType::Drink,        "drink" },
	{ EFacilityType::Shower,       "shower" },
	{ EFacilityType::Table,        "table" },
	{ EFacilityType::Bench,        "bench" },
	{ EFacilityType::TrashCan,     "trashcan" }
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
	double m_fUseTime = 1; //seconds. Not for the seats
	double m_fEatTime = 0; //seconds, how long the guests eat or drink what they get here
	bool m_bNeedsSeat = false; //they don't like to eat it standing
	bool m_bTrash = false; //something remains in their hands when they ate it
	int m_nTrashCapacity = 0; //of a trash can, it is full with this many pieces
	bool m_bDoor = false; //the guests can only use it from one side, that is its rotation
	bool m_bInside = false; //the guests go inside, they aren't visible while they use it

	bool HasWindow() const { return m_nPrice > 0; } //the ones that are always free have nothing to set
	bool IsOnPath() const { return m_eType == EFacilityType::Entrance || IsAtSide(); } //it is used on the path where it stands
	bool IsAtSide() const { return m_eType == EFacilityType::Bench || m_eType == EFacilityType::TrashCan; } //at a side of the path, its rotation is the edge
	bool NeedsPath() const { return IsOnPath() || m_eType == EFacilityType::Table; } //it can only stand on a path
	bool IsSeat() const { return m_eType == EFacilityType::Table || m_eType == EFacilityType::Bench; }

	void DefineSchema(CIOSchema& Schema)
	{
		IO_MEMBER(m_eType, "type");
		IO_MEMBER(m_sName, "name");
		IO_MEMBER(m_nPrice, "price");
		IO_MEMBER(m_nCost, "cost");
		IO_MEMBER(m_fAppeal, "appeal");
		IO_MEMBER(m_nCapacity, "capacity");
		IO_MEMBER(m_fUseTime, "usetime");
		IO_MEMBER(m_fEatTime, "eattime");
		IO_MEMBER(m_bNeedsSeat, "needsseat");
		IO_MEMBER(m_bTrash, "trash");
		IO_MEMBER(m_nTrashCapacity, "trashcapacity");
		IO_MEMBER(m_bDoor, "door");
		IO_MEMBER(m_bInside, "inside");
	}
};
