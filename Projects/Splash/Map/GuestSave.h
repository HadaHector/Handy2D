#pragma once
#include "Map/Guests.h"
#include "IO/IOKinds.h"
#include "IO/EnumStrings.h"

//A guest in a saved park. What it refers to is saved by its place or name, the indices and most of the IDs are new after loading

ENUM_STRINGS(EGuestState,
	{ GuestState_Walking,    "walking" },
	{ GuestState_Wandering,  "wandering" },
	{ GuestState_Stopped,    "stopped" },
	{ GuestState_Queueing,   "queueing" },
	{ GuestState_Using,      "using" },
	{ GuestState_Swimming,   "swimming" },
	{ GuestState_Sunbathing, "sunbathing" },
	{ GuestState_Eating,     "eating" }
)

ENUM_STRINGS(EGuestTrash,
	{ GuestTrash_None,  "none" },
	{ GuestTrash_Food,  "food" },
	{ GuestTrash_Drink, "drink" }
)

ENUM_STRINGS(EGuestGoal,
	{ GuestGoal_None,         "none" },
	{ GuestGoal_Enter,        "enter" },
	{ GuestGoal_Toilet,       "toilet" },
	{ GuestGoal_Drink,        "drink" },
	{ GuestGoal_Eat,          "eat" },
	{ GuestGoal_Sit,          "sit" },
	{ GuestGoal_ThrowAway,    "throwaway" },
	{ GuestGoal_EatFromHand,  "eatfromhand" },
	{ GuestGoal_ChangeToSwim, "changetoswim" },
	{ GuestGoal_Shower,       "shower" },
	{ GuestGoal_ChangeBack,   "changeback" },
	{ GuestGoal_Swim,         "swim" },
	{ GuestGoal_Sunbathe,     "sunbathe" },
	{ GuestGoal_Stroll,       "stroll" },
	{ GuestGoal_Leave,        "leave" }
)

ENUM_STRINGS(EGuestLeaving,
	{ GuestLeaving_No,        "no" },
	{ GuestLeaving_Done,      "done" },
	{ GuestLeaving_NoMoney,   "nomoney" },
	{ GuestLeaving_Unhappy,   "unhappy" },
	{ GuestLeaving_NotInside, "notinside" },
	{ GuestLeaving_SentHome,  "senthome" }
)

ENUM_STRINGS(EGuestThought,
	{ GuestThought_None,                 "none" },
	{ GuestThought_NoToilet,             "notoilet" },
	{ GuestThought_NoDrink,              "nodrink" },
	{ GuestThought_NoFood,               "nofood" },
	{ GuestThought_NoChangingRoom,       "nochangingroom" },
	{ GuestThought_NoPool,               "nopool" },
	{ GuestThought_TooCold,              "toocold" },
	{ GuestThought_TooDirty,             "toodirty" },
	{ GuestThought_DirtyPoolNear,        "dirtypoolnear" },
	{ GuestThought_NoSunArea,            "nosunarea" },
	{ GuestThought_TooExpensive,         "tooexpensive" },
	{ GuestThought_EntranceTooExpensive, "entrancetooexpensive" },
	{ GuestThought_TooFull,              "toofull" },
	{ GuestThought_NoLadder,             "noladder" },
	{ GuestThought_CrowdedPool,          "crowdedpool" },
	{ GuestThought_NoSeat,               "noseat" },
	{ GuestThought_Litter,               "litter" },
	{ GuestThought_NoMoney,              "nomoney" },
	{ GuestThought_GoodSwim,             "goodswim" },
	{ GuestThought_BusyPool,             "busypool" },
	{ GuestThought_SamePools,            "samepools" },
	{ GuestThought_GoodSun,              "goodsun" },
	{ GuestThought_GoodFood,             "goodfood" },
	{ GuestThought_GoodDrink,            "gooddrink" },
	{ GuestThought_Pretty,               "pretty" }
)

ENUM_STRINGS(EDestinationType,
	{ EDestinationType::Unused,   "none" },
	{ EDestinationType::Exit,     "exit" },
	{ EDestinationType::Facility, "facility" },
	{ EDestinationType::Pool,     "pool" },
	{ EDestinationType::SunArea,  "sunarea" },
	{ EDestinationType::Machine,  "machine" }
)

struct SSavedGuest
{
	int m_nID = 0;
	int m_nLook = 0;
	double m_fX = 0, m_fY = 0;
	int m_nLevel = 0;
	double m_fTargetX = 0, m_fTargetY = 0; //the next step
	int m_nTargetLevel = 0;
	EGuestState m_eState = GuestState_Stopped;
	EGuestGoal m_eGoal = GuestGoal_None;
	EGuestLeaving m_eLeaving = GuestLeaving_No;
	EGuestThought m_eThought = GuestThought_None;
	EGuestTrash m_eTrash = GuestTrash_None;
	std::string m_sMeal; //the asset of the stall it is from, empty: none

	EDestinationType m_eDestination = EDestinationType::Unused;
	int m_nDestinationX = 0, m_nDestinationY = 0; //of a facility
	int m_nDestinationPool = 0; //the ID of a pool, that stays the same
	bool m_bUsing = false; //it uses that facility now
	double m_fSeatX = 0, m_fSeatY = 0;
	std::vector<int> m_aTriedPools;

	double m_fTimeInPark = 0;
	double m_fWait = 0;
	double m_fGoalTime = 0;
	int m_nTries = 0;
	int m_nPlans = 0;
	bool m_bEntered = false;
	bool m_bSwimwear = false;
	bool m_bSwamLast = false;
	double m_fMealTime = 0;
	double m_fTrashTime = 0;
	bool m_bSeated = false;
	double m_fSeatWay = 0;
	double m_fHunger = 0;
	double m_fThirst = 0;
	double m_fToilet = 0;
	double m_fDirt = 0;
	double m_fMood = 0;
	double m_fRetry = 0;
	int m_nMoney = 0;
	int m_nSpent = 0;
	double m_fGenerosity = 0;
	double m_fColdLimit = 0;
	double m_fLikedTemperature = 0;
	double m_fDirtLimit = 0;
	int m_nDirection = 0;
	int m_nSlack = 0;
	double m_fLane = 0;

	void DefineSchema(CIOSchema& Schema)
	{
		IO_MEMBER(m_nID, "id");
		IO_MEMBER(m_nLook, "look");
		IO_MEMBER(m_fX, "x");
		IO_MEMBER(m_fY, "y");
		IO_MEMBER(m_nLevel, "level");
		IO_MEMBER(m_fTargetX, "targetx");
		IO_MEMBER(m_fTargetY, "targety");
		IO_MEMBER(m_nTargetLevel, "targetlevel");
		IO_MEMBER(m_eState, "state");
		IO_MEMBER(m_eGoal, "goal");
		IO_MEMBER(m_eLeaving, "leaving");
		IO_MEMBER(m_eThought, "thought");
		IO_MEMBER(m_eTrash, "trash");
		IO_MEMBER(m_sMeal, "meal");
		IO_MEMBER(m_eDestination, "destination");
		IO_MEMBER(m_nDestinationX, "destinationx");
		IO_MEMBER(m_nDestinationY, "destinationy");
		IO_MEMBER(m_nDestinationPool, "destinationpool");
		IO_MEMBER(m_bUsing, "using");
		IO_MEMBER(m_fSeatX, "seatx");
		IO_MEMBER(m_fSeatY, "seaty");
		IO_MEMBER(m_aTriedPools, "triedpools");
		IO_MEMBER(m_fTimeInPark, "time");
		IO_MEMBER(m_fWait, "wait");
		IO_MEMBER(m_fGoalTime, "goaltime");
		IO_MEMBER(m_nTries, "tries");
		IO_MEMBER(m_nPlans, "plans");
		IO_MEMBER(m_bEntered, "entered");
		IO_MEMBER(m_bSwimwear, "swimwear");
		IO_MEMBER(m_bSwamLast, "swamlast");
		IO_MEMBER(m_fMealTime, "mealtime");
		IO_MEMBER(m_fTrashTime, "trashtime");
		IO_MEMBER(m_bSeated, "seated");
		IO_MEMBER(m_fSeatWay, "seatway");
		IO_MEMBER(m_fHunger, "hunger");
		IO_MEMBER(m_fThirst, "thirst");
		IO_MEMBER(m_fToilet, "toilet");
		IO_MEMBER(m_fDirt, "dirt");
		IO_MEMBER(m_fMood, "mood");
		IO_MEMBER(m_fRetry, "retry");
		IO_MEMBER(m_nMoney, "money");
		IO_MEMBER(m_nSpent, "spent");
		IO_MEMBER(m_fGenerosity, "generosity");
		IO_MEMBER(m_fColdLimit, "coldlimit");
		IO_MEMBER(m_fLikedTemperature, "likedtemperature");
		IO_MEMBER(m_fDirtLimit, "dirtlimit");
		IO_MEMBER(m_nDirection, "direction");
		IO_MEMBER(m_nSlack, "slack");
		IO_MEMBER(m_fLane, "lane");
	}
};
