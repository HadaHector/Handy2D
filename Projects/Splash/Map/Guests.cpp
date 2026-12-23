#include "Guests.h"
#include "TiledMap.h"
#include "Park.h"
#include <algorithm>
#include <climits>
#include <map>

namespace
{
	const float g_fGuestSpeed = 0.7f; //tiles per second
	const float g_fSwimSpeed = 0.35f;
	const float g_fCarryingSpeed = 0.35f; //with food or a drink in the hand
	const int g_nGuestPeople = 4;

	//the images: the people side by side. m_nLook of a sprite is the pose * g_nGuestPeople + the person
	enum EGuestPose { GuestPose_Clothes, GuestPose_Swimwear, GuestPose_Swimming, GuestPose_Sunbathing, GuestPose_Sitting, GuestPose_SittingSwimwear, GuestPose_Count };
	struct SGuestImage { const char* m_sFile; IntVec m_vSize; };
	const SGuestImage g_aGuestImages[GuestPose_Count] = {
		{ "resources/guests/guests.png", { 10,24 } },
		{ "resources/guests/swimwear.png", { 10,24 } },
		{ "resources/guests/swimming.png", { 12,11 } },
		{ "resources/guests/sunbathing.png", { 24,16 } },
		{ "resources/guests/sitting.png", { 10,20 } },
		{ "resources/guests/sitting_swimwear.png", { 10,20 } }
	};
	const SGuestImage g_TrashImage = { "resources/guests/trash.png", { 6,7 } }; //the same two, empty
	const SGuestImage g_LitterImage = { "resources/guests/litter.png", { 8,5 } }; //on the ground, two of each
	const SGuestImage g_MealImage = { "resources/guests/meals.png", { 6,7 } }; //food and drink, side by side

	//The balance of the game. The needs go from 0 to 1 in this many seconds
	const float g_fHungerTime = 420, g_fThirstTime = 260, g_fToiletTime = 500;
	const float g_fDirtTime = 120; //seconds out of the water until a clean one is completely dirty
	const float g_fShowerDirt = 0.5f; //only the ones that are dirtier than this take a shower
	const float g_fShowerChance = 0.6f; //and not all of them, each time before they swim
	const float g_fAfterShower = 0.1f; //their dirt
	const int g_nMaxShowerDetour = 12; //in steps
	const int g_nMaxShowerTries = 3; //seconds they wait for it, then they swim without it
	const int g_nFootBathDepth = 3; //in pixels, they stand this much lower there
	const float g_fNeedLevel = 0.6f; //it looks for something from here
	const float g_fNeedUrgent = 0.85f; //it makes it unhappy from here
	const float g_fUnhappyMood = 0.25f; //it goes home below this
	const int g_nMaxSeatWay = 15; //in steps, they don't carry their food farther
	const float g_fMinTrashTime = 15, g_fMaxTrashTime = 40; //seconds they hold it
	const int g_nTrashCanWay = 10, g_nTrashCanDetour = 4; //in steps, right after they ate it, and while they go somewhere else
	const int g_nMaxLitterOnTile = 12; //more isn't visible
	const float g_fLitterChance = 0.012f, g_fMaxLitterChance = 0.1f; //to notice it, on each tile for every piece around
	const int g_nMaxQueueTries = 20; //seconds it waits at a full facility
	const uint16_t g_nFar = 0xFFFF;
	const float g_fMinLiked = 24, g_fMaxLiked = 36; //the water temperature a guest likes the most, in Celsius
	const float g_fLikedRange = 5; //a pool that is this much warmer or colder is chosen half as often
	const float g_fNewPool = 3; //a pool it has not tried yet is chosen this many times as often
	const float g_fFullPool = 0.7f; //guests on a tile, such a pool is chosen half as often as an empty one, and a fuller one much less
	const float g_fPoolWay = 25; //in steps, a pool this far is chosen half as often as one right here
	const int g_nNoticeDistance = 2; //it can notice a dirty pool from this many tiles from its edge
	const float g_fNoticeChance = 0.04f; //on each tile
	const int g_nPrettyDistance = 2; //it sees the plants this near
	const double g_fPrettyScenery = 6; //two trees or six bushes there are pretty
	const float g_fPrettyChance = 0.05f; //on each tile
	const float g_fSamePoolsChance = 0.15f; //to say that after a swim
	const float g_fNoLadderChance = 0.3f; //the same, about the missing ladder
	const float g_fCrowdedPool = 0.8f, g_fMaxCrowdedPool = 1.5f; //swimmers on a tile: from the first some of them mind it, at the second all of them
	const float g_fBusyPool = 0.6f; //from this part of what is too crowded for them, a swim doesn't make them happier
	const float g_fJumpChance = 0.05f; //to go in at a plain edge on the way to the ladder, on each tile

	//the places to lie on a tile
	const Vec g_aSunSpots[4] = { { 0.28f,0.28f },{ 0.72f,0.72f },{ 0.72f,0.28f },{ 0.28f,0.72f } };

	//the seats on a tile, of a bench at edge 0
	const Vec g_aTableSeats[4] = { { 0.5f,0.12f },{ 0.12f,0.5f },{ 0.88f,0.5f },{ 0.5f,0.88f } };
	const Vec g_aBenchSeats[2] = { { 0.28f,0.14f },{ 0.72f,0.14f } };

	IntVec GetTile(Vec vPos) { return{ (int)std::floor(vPos.x), (int)std::floor(vPos.y) }; }

	const char* GetThoughtText(uint8_t nThought)
	{
		switch (nThought)
		{
		case GuestThought_NoToilet: return "I can't find a toilet!";
		case GuestThought_NoDrink: return "I'm thirsty, but I can't find a drink";
		case GuestThought_NoFood: return "I'm hungry, but I can't find any food";
		case GuestThought_NoChangingRoom: return "Where can I change my clothes?";
		case GuestThought_NoPool: return "I want to swim, but there is no pool";
		case GuestThought_TooCold: return "The water is too cold to swim";
		case GuestThought_TooDirty: return "The water is too dirty";
		case GuestThought_DirtyPoolNear: return "That pool is dirty";
		case GuestThought_NoSunArea: return "There is no place to lie in the sun";
		case GuestThought_TooExpensive: return "I'm not paying that much!";
		case GuestThought_EntranceTooExpensive: return "The entrance fee is too high";
		case GuestThought_TooFull: return "I waited too long here";
		case GuestThought_NoLadder: return "There is no ladder or stairs in the pool";
		case GuestThought_CrowdedPool: return "The pool was too crowded";
		case GuestThought_NoSeat: return "There was no place to sit down and eat";
		case GuestThought_Litter: return "There is trash all over the ground";
		case GuestThought_NoMoney: return "I'm out of money";
		case GuestThought_GoodSwim: return "That was a good swim";
		case GuestThought_BusyPool: return "Nice pool, but a bit busy";
		case GuestThought_SamePools: return "All the pools here are the same";
		case GuestThought_GoodSun: return "The sun is lovely";
		case GuestThought_GoodFood: return "That was tasty";
		case GuestThought_GoodDrink: return "I really needed that drink";
		case GuestThought_Pretty: return "It's pretty here";
		}
		return "";
	}

	const char* GetLeavingText(uint8_t nLeaving)
	{
		switch (nLeaving)
		{
		case GuestLeaving_Done: return "Going home after a nice day";
		case GuestLeaving_NoMoney: return "Going home, out of money";
		case GuestLeaving_Unhappy: return "Going home, unhappy";
		case GuestLeaving_NotInside: return "Going home without coming in";
		}
		return "Going home";
	}
}

void SGuestList::Clear()
{
	*this = SGuestList();
}

void SGuestList::Add(Vec vPos, int nLevel, uint8_t nLook, uint32_t nID)
{
	m_aPos.push_back(vPos);
	m_aTarget.push_back(vPos);
	m_aLevel.push_back((int16_t)nLevel);
	m_aTargetLevel.push_back((int16_t)nLevel);
	m_aDirection.push_back(-1);
	m_aWait.push_back(0);
	m_aLook.push_back(nLook);
	m_aDestination.push_back(-1);
	m_aSlack.push_back(0);
	m_aLane.push_back(0);
	m_aID.push_back(nID);
	m_aTimeInPark.push_back(0);
	m_aState.push_back(GuestState_Stopped);
	m_aGoal.push_back(GuestGoal_None);
	m_aGoalTime.push_back(0);
	m_aTries.push_back(0);
	m_aPlans.push_back(0);
	m_aLeaving.push_back(GuestLeaving_No);
	m_aEntered.push_back(0);
	m_aSwimwear.push_back(0);
	m_aSwamLast.push_back(0);
	m_aFacility.push_back(0);
	m_aMeal.push_back(nullptr);
	m_aMealTime.push_back(0);
	m_aTrash.push_back(GuestTrash_None);
	m_aTrashTime.push_back(0);
	m_aSeated.push_back(0);
	m_aSeat.push_back(vPos);
	m_aSeatWay.push_back(0);
	m_aHunger.push_back(0);
	m_aThirst.push_back(0);
	m_aToilet.push_back(0);
	m_aDirt.push_back(1);
	m_aMood.push_back(0.7f);
	m_aRetry.push_back(0);
	m_aThought.push_back(GuestThought_None);
	m_aMoney.push_back(0);
	m_aSpent.push_back(0);
	m_aGenerosity.push_back(1);
	m_aColdLimit.push_back(0);
	m_aTriedPools.push_back({});
	m_aLikedTemperature.push_back(0);
	m_aDirtLimit.push_back(1);
}

void SGuestList::Remove(size_t nGuest)
{
	auto RemoveFrom = [nGuest](auto& aValues)
	{
		aValues[nGuest] = aValues.back();
		aValues.pop_back();
	};
	RemoveFrom(m_aPos);
	RemoveFrom(m_aTarget);
	RemoveFrom(m_aLevel);
	RemoveFrom(m_aTargetLevel);
	RemoveFrom(m_aDirection);
	RemoveFrom(m_aWait);
	RemoveFrom(m_aLook);
	RemoveFrom(m_aDestination);
	RemoveFrom(m_aSlack);
	RemoveFrom(m_aLane);
	RemoveFrom(m_aID);
	RemoveFrom(m_aTimeInPark);
	RemoveFrom(m_aState);
	RemoveFrom(m_aGoal);
	RemoveFrom(m_aGoalTime);
	RemoveFrom(m_aTries);
	RemoveFrom(m_aPlans);
	RemoveFrom(m_aLeaving);
	RemoveFrom(m_aEntered);
	RemoveFrom(m_aSwimwear);
	RemoveFrom(m_aSwamLast);
	RemoveFrom(m_aFacility);
	RemoveFrom(m_aMeal);
	RemoveFrom(m_aMealTime);
	RemoveFrom(m_aTrash);
	RemoveFrom(m_aTrashTime);
	RemoveFrom(m_aSeated);
	RemoveFrom(m_aSeat);
	RemoveFrom(m_aSeatWay);
	RemoveFrom(m_aHunger);
	RemoveFrom(m_aThirst);
	RemoveFrom(m_aToilet);
	RemoveFrom(m_aDirt);
	RemoveFrom(m_aMood);
	RemoveFrom(m_aRetry);
	RemoveFrom(m_aThought);
	RemoveFrom(m_aMoney);
	RemoveFrom(m_aSpent);
	RemoveFrom(m_aGenerosity);
	RemoveFrom(m_aColdLimit);
	RemoveFrom(m_aTriedPools);
	RemoveFrom(m_aLikedTemperature);
	RemoveFrom(m_aDirtLimit);
}

const SWalkSurface* CGuests::GetSurface(size_t nGuest) const
{
	return m_WalkMap.FindSurface(GetTile(m_List.m_aPos[nGuest]), m_List.m_aLevel[nGuest]);
}

uint16_t CGuests::GetDistance(size_t nGuest, int nDestination) const
{
	if (nDestination < 0 || nDestination >= (int)m_WalkMap.GetDestinations().size()) return g_nFar;
	const std::vector<uint16_t>& aDistance = m_WalkMap.GetDestinations()[nDestination].m_aDistance;
	const int nIndex = m_WalkMap.GetSurfaceIndex(GetTile(m_List.m_aPos[nGuest]), m_List.m_aLevel[nGuest]);
	return nIndex >= 0 && nIndex < (int)aDistance.size() ? aDistance[nIndex] : g_nFar;
}

int CGuests::FindNearest(size_t nGuest, EDestinationType eType, double fMinTemperature, double fMaxDirt) const
{
	int nNearest = -1;
	uint16_t nLeast = g_nFar;
	for (int n = 0; n < (int)m_WalkMap.GetDestinations().size(); ++n)
	{
		if (m_WalkMap.GetDestinations()[n].m_eType != eType) continue;
		if (eType == EDestinationType::Pool)
		{
			const SDestination& Pool = m_WalkMap.GetDestinations()[n];
			if (Pool.m_fTemperature < fMinTemperature || Pool.m_fDirt > fMaxDirt) continue;
		}
		const uint16_t nDistance = GetDistance(nGuest, n);
		if (nDistance >= nLeast) continue;
		nLeast = nDistance;
		nNearest = n;
	}
	return nNearest;
}

int CGuests::FindPool(size_t nGuest)
{
	int nPool = -1;
	float fSum = 0;
	for (int n = 0; n < (int)m_WalkMap.GetDestinations().size(); ++n)
	{
		const SDestination& Pool = m_WalkMap.GetDestinations()[n];
		if (Pool.m_eType != EDestinationType::Pool || Pool.m_fTemperature < m_List.m_aColdLimit[nGuest] || Pool.m_fDirt > m_List.m_aDirtLimit[nGuest]) continue;
		const uint16_t nDistance = GetDistance(nGuest, n);
		if (nDistance == g_nFar) continue;
		const float fDifference = ((float)Pool.m_fTemperature - m_List.m_aLikedTemperature[nGuest]) / g_fLikedRange;
		const std::vector<int>& aTried = m_List.m_aTriedPools[nGuest];
		const bool bNew = std::find(aTried.begin(), aTried.end(), Pool.m_nObjectID) == aTried.end();
		const CPool* pPool = m_WalkMap.GetMap().GetPool(Pool.m_nObjectID);
		const float fFull = pPool ? (float)pPool->GetDensity() / g_fFullPool : 0;
		const float fWeight = (bNew ? g_fNewPool : 1) / (1 + fDifference * fDifference) / (1 + nDistance / g_fPoolWay) / (1 + fFull * fFull);
		fSum += fWeight;
		if (nPool < 0 || Random(0, fSum) < fWeight) nPool = n; //so each one has a chance by its weight
	}
	return nPool;
}

int CGuests::FindShower(size_t nGuest, int nPool) const
{
	const SDestination& Pool = m_WalkMap.GetDestinations()[nPool];
	int nBest = -1;
	int nLeast = GetDistance(nGuest, nPool) + g_nMaxShowerDetour + 1;
	for (const auto& Item : m_Park.GetFacilities())
	{
		const SFacility& Facility = Item.second;
		if (Facility.GetInfo().m_eType != EFacilityType::Shower || Facility.m_nDestination < 0) continue;
		const uint16_t nToShower = GetDistance(nGuest, Facility.m_nDestination);
		uint16_t nToPool = g_nFar; //from the paths next to it
		for (const std::pair<IntVec, int>& Place : m_WalkMap.GetDestinations()[Facility.m_nDestination].m_aPlaces)
		{
			const int nIndex = m_WalkMap.GetSurfaceIndex(Place.first, Place.second);
			if (nIndex >= 0 && nIndex < (int)Pool.m_aDistance.size()) nToPool = (std::min)(nToPool, Pool.m_aDistance[nIndex]);
		}
		if (nToShower == g_nFar || nToPool == g_nFar) continue;
		const int nWay = nToShower + nToPool + Facility.m_nInside * 6; //a free one is better
		if (nWay >= nLeast) continue;
		nLeast = nWay;
		nBest = Facility.m_nDestination;
	}
	return nBest;
}

int CGuests::GetPriceFor(size_t nGuest, const SFacility& Facility) const
{
	return m_List.m_aGoal[nGuest] == GuestGoal_ChangeBack || m_List.m_aLeaving[nGuest] != GuestLeaving_No ? 0 : m_Park.GetPrice(Facility);
}

CGuests::ESearch CGuests::FindFacility(size_t nGuest, EFacilityType eType, int& nDestination)
{
	nDestination = -1;
	float fBest = 0;
	bool bAny = false, bFair = false;
	for (int n = 0; n < (int)m_WalkMap.GetDestinations().size(); ++n)
	{
		const SDestination& Destination = m_WalkMap.GetDestinations()[n];
		if (Destination.m_eType != EDestinationType::Facility) continue;
		const SFacility* pFacility = m_Park.GetFacility(Destination.m_nObjectID);
		if (!pFacility || pFacility->GetInfo().m_eType != eType) continue;
		const uint16_t nDistance = GetDistance(nGuest, n);
		if (nDistance == g_nFar) continue;
		bAny = true;
		const int nPrice = GetPriceFor(nGuest, *pFacility);
		if (nPrice > pFacility->GetInfo().m_nPrice * m_List.m_aGenerosity[nGuest]) continue;
		bFair = true;
		if (nPrice > m_List.m_aMoney[nGuest]) continue;

		//a full one is like a longer way, and they don't all choose the same
		const float fFull = (float)pFacility->m_nInside / (std::max)(1, pFacility->GetInfo().m_nCapacity);
		const float fScore = nDistance + fFull * 8 + Random(0, 5);
		if (nDestination >= 0 && fScore >= fBest) continue;
		fBest = fScore;
		nDestination = n;
	}
	return nDestination >= 0 ? ESearch::Found : !bAny ? ESearch::None : !bFair ? ESearch::TooExpensive : ESearch::NoMoney;
}

void CGuests::ChangeMood(size_t nGuest, float fChange)
{
	m_List.m_aMood[nGuest] = (std::min)((std::max)(m_List.m_aMood[nGuest] + fChange, 0.f), 1.f);
}

void CGuests::Think(size_t nGuest, EGuestThought eThought, float fMoodChange)
{
	m_List.m_aThought[nGuest] = eThought;
	ChangeMood(nGuest, fMoodChange);
}

void CGuests::GoTo(size_t nGuest, EGuestGoal eGoal, int nDestination)
{
	m_List.m_aGoal[nGuest] = eGoal;
	m_List.m_aDestination[nGuest] = (int16_t)nDestination;
	m_List.m_aSlack[nGuest] = (uint8_t)RandomInt(0, 6);
	m_List.m_aTries[nGuest] = 0;
	m_List.m_aGoalTime[nGuest] = 0;
}

void CGuests::Leave(size_t nGuest, EGuestLeaving eReason)
{
	m_List.m_aLeaving[nGuest] = eReason;
	int nDestination = -1;
	if (m_List.m_aSwimwear[nGuest] && FindFacility(nGuest, EFacilityType::ChangingRoom, nDestination) == ESearch::Found)
	{
		GoTo(nGuest, GuestGoal_ChangeBack, nDestination);
		return;
	}
	//without a way out it walks around
	nDestination = m_WalkMap.GetExitDestination();
	GoTo(nGuest, GuestGoal_Leave, GetDistance(nGuest, nDestination) != g_nFar ? nDestination : -1);
	m_List.m_aGoalTime[nGuest] = 10;
}

void CGuests::PickGoal(size_t nGuest)
{
	if (m_List.m_aLeaving[nGuest] != GuestLeaving_No)
	{
		m_List.m_aMeal[nGuest] = nullptr; //it throws it away
		Leave(nGuest, (EGuestLeaving)m_List.m_aLeaving[nGuest]);
		return;
	}
	if (!m_List.m_aEntered[nGuest])
	{
		//it only sees the fee when it gets there
		int nNearest = -1;
		uint16_t nLeast = g_nFar;
		for (int n = 0; n < (int)m_WalkMap.GetDestinations().size(); ++n)
		{
			const SDestination& Destination = m_WalkMap.GetDestinations()[n];
			const SFacility* pFacility = Destination.m_eType == EDestinationType::Facility ? m_Park.GetFacility(Destination.m_nObjectID) : nullptr;
			if (!pFacility || pFacility->GetInfo().m_eType != EFacilityType::Entrance || GetDistance(nGuest, n) >= nLeast) continue;
			nLeast = GetDistance(nGuest, n);
			nNearest = n;
		}
		if (nNearest >= 0) GoTo(nGuest, GuestGoal_Enter, nNearest);
		else Leave(nGuest, GuestLeaving_NotInside);
		return;
	}
	if (m_List.m_aMeal[nGuest])
	{
		PickSeat(nGuest);
		return;
	}
	if (m_List.m_aTrash[nGuest])
	{
		//otherwise it goes on with it in its hand
		const int nTrashCan = FindTrashCan(nGuest, g_nTrashCanWay);
		if (nTrashCan >= 0)
		{
			GoTo(nGuest, GuestGoal_ThrowAway, nTrashCan);
			return;
		}
	}
	if (m_List.m_aMood[nGuest] < g_fUnhappyMood)
	{
		Leave(nGuest, GuestLeaving_Unhappy);
		return;
	}

	//out of money: it couldn't buy anything to eat or drink any more, or it has nothing at all
	int nCheapest = 1;
	for (const auto& Item : m_Park.GetFacilities())
	{
		const EFacilityType eType = Item.second.GetInfo().m_eType;
		if (eType != EFacilityType::Food && eType != EFacilityType::Drink) continue;
		nCheapest = nCheapest == 1 ? Item.second.m_nPrice : (std::min)(nCheapest, Item.second.m_nPrice);
	}
	//a price that is only too high is an other problem, that makes it angry instead
	if (m_List.m_aMoney[nGuest] < (std::min)(nCheapest, 300))
	{
		Think(nGuest, GuestThought_NoMoney, 0);
		Leave(nGuest, GuestLeaving_NoMoney);
		return;
	}

	if (PickNeed(nGuest)) return;
	if (m_List.m_aPlans[nGuest] == 0)
	{
		Leave(nGuest, m_List.m_aMood[nGuest] < 0.4f ? GuestLeaving_Unhappy : GuestLeaving_Done);
		return;
	}
	PickPlan(nGuest);
}

bool CGuests::PickNeed(size_t nGuest)
{
	if (m_List.m_aRetry[nGuest] > 0) return false;
	struct SNeed { float m_fValue; EFacilityType m_eType; EGuestGoal m_eGoal; EGuestThought m_eNone; };
	SNeed aNeeds[3] = {
		{ m_List.m_aToilet[nGuest], EFacilityType::Toilet, GuestGoal_Toilet, GuestThought_NoToilet },
		{ m_List.m_aThirst[nGuest], EFacilityType::Drink, GuestGoal_Drink, GuestThought_NoDrink },
		{ m_List.m_aHunger[nGuest], EFacilityType::Food, GuestGoal_Eat, GuestThought_NoFood }
	};
	std::sort(aNeeds, aNeeds + 3, [](const SNeed& A, const SNeed& B) { return A.m_fValue > B.m_fValue; });

	//the strongest one it can do something about
	EGuestThought eThought = GuestThought_None;
	for (const SNeed& Need : aNeeds)
	{
		if (Need.m_fValue < g_fNeedLevel) break;
		int nDestination;
		const ESearch eResult = FindFacility(nGuest, Need.m_eType, nDestination);
		if (eResult == ESearch::Found)
		{
			GoTo(nGuest, Need.m_eGoal, nDestination);
			return true;
		}
		if (eThought == GuestThought_None) eThought = eResult == ESearch::None ? Need.m_eNone : eResult == ESearch::NoMoney ? GuestThought_NoMoney : GuestThought_TooExpensive;
	}
	if (eThought == GuestThought_None) return false;
	Think(nGuest, eThought, -0.08f);
	m_List.m_aRetry[nGuest] = 20;
	if (eThought != GuestThought_NoMoney) return false;
	Leave(nGuest, GuestLeaving_NoMoney);
	return true;
}

void CGuests::PickPlan(size_t nGuest)
{
	EGuestThought eProblem = GuestThought_None;
	int nDestination = -1;
	if (m_List.m_aSwamLast[nGuest])
	{
		nDestination = FindNearest(nGuest, EDestinationType::SunArea);
		if (nDestination >= 0)
		{
			GoTo(nGuest, GuestGoal_Sunbathe, nDestination);
			m_List.m_aTries[nGuest] = (int8_t)RandomInt(1, 10); //not all of them stay at the way in
			return;
		}
		Think(nGuest, GuestThought_NoSunArea, -0.05f);
		m_List.m_aSwamLast[nGuest] = 0; //swimming again
	}

	nDestination = FindPool(nGuest);
	if (nDestination < 0)
	{
		if (FindNearest(nGuest, EDestinationType::Pool, m_List.m_aColdLimit[nGuest]) >= 0) eProblem = GuestThought_TooDirty;
		else eProblem = FindNearest(nGuest, EDestinationType::Pool) >= 0 ? GuestThought_TooCold : GuestThought_NoPool;
	}
	else if (m_List.m_aSwimwear[nGuest])
	{
		const int nShower = m_List.m_aDirt[nGuest] > g_fShowerDirt && Random(0, 1) < g_fShowerChance ? FindShower(nGuest, nDestination) : -1;
		if (nShower >= 0) GoTo(nGuest, GuestGoal_Shower, nShower);
		else GoTo(nGuest, GuestGoal_Swim, nDestination);
		return;
	}
	else
	{
		const ESearch eResult = FindFacility(nGuest, EFacilityType::ChangingRoom, nDestination);
		if (eResult == ESearch::Found)
		{
			GoTo(nGuest, GuestGoal_ChangeToSwim, nDestination);
			return;
		}
		eProblem = eResult == ESearch::None ? GuestThought_NoChangingRoom : eResult == ESearch::NoMoney ? GuestThought_NoMoney : GuestThought_TooExpensive;
	}

	//it can't do what it came for: it walks around, and tries it again later
	Think(nGuest, eProblem, -0.1f);
	--m_List.m_aPlans[nGuest];
	GoTo(nGuest, GuestGoal_Stroll, -1);
	m_List.m_aGoalTime[nGuest] = Random(10, 25);
}

void CGuests::UpdateNeeds(size_t nGuest, float fFrame)
{
	if (m_List.m_aRetry[nGuest] > 0) m_List.m_aRetry[nGuest] -= fFrame;
	if (m_List.m_aGoalTime[nGuest] > 0) m_List.m_aGoalTime[nGuest] -= fFrame;
	if (m_List.m_aTrash[nGuest]) m_List.m_aTrashTime[nGuest] -= fFrame;
	if (m_List.m_aState[nGuest] != GuestState_Swimming) m_List.m_aDirt[nGuest] = (std::min)(m_List.m_aDirt[nGuest] + fFrame / g_fDirtTime, 1.f);
	if (!m_List.m_aEntered[nGuest]) return;
	auto Grow = [&](float& fNeed, float fTime)
	{
		fNeed = (std::min)(fNeed + fFrame / fTime, 1.f);
		if (fNeed > g_fNeedUrgent) ChangeMood(nGuest, -0.004f * fFrame);
	};
	Grow(m_List.m_aHunger[nGuest], g_fHungerTime);
	Grow(m_List.m_aThirst[nGuest], g_fThirstTime);
	Grow(m_List.m_aToilet[nGuest], g_fToiletTime);
	if (m_List.m_aState[nGuest] == GuestState_Swimming || m_List.m_aState[nGuest] == GuestState_Sunbathing) ChangeMood(nGuest, 0.003f * fFrame);
}

void CGuests::EnterFacility(size_t nGuest)
{
	const SDestination& Destination = m_WalkMap.GetDestinations()[m_List.m_aDestination[nGuest]];
	SFacility* pFacility = m_Park.GetFacility(Destination.m_nObjectID);
	if (!pFacility)
	{
		PickGoal(nGuest);
		return;
	}

	if (pFacility->GetInfo().m_eType == EFacilityType::TrashCan)
	{
		//it can be full by now, then it looks for an other one
		if (m_List.m_aTrash[nGuest] && !pFacility->IsFull())
		{
			m_Park.Pay(*pFacility, 0);
			++pFacility->m_nTrash;
			m_List.m_aTrash[nGuest] = GuestTrash_None;
			m_List.m_aWait[nGuest] = 0.5f;
		}
		PickGoal(nGuest);
		return;
	}
	if (pFacility->GetInfo().IsSeat())
	{
		if (m_List.m_aMeal[nGuest]) Sit(nGuest, *pFacility);
		else PickGoal(nGuest);
		return;
	}

	//the price can be an other one since it chose this place
	const SFacilityInfo& Info = pFacility->GetInfo();
	const int nPrice = GetPriceFor(nGuest, *pFacility);
	const bool bTooExpensive = nPrice > Info.m_nPrice * m_List.m_aGenerosity[nGuest];
	if (nPrice > m_List.m_aMoney[nGuest] || bTooExpensive)
	{
		if (Info.m_eType == EFacilityType::Entrance)
		{
			Think(nGuest, bTooExpensive ? GuestThought_EntranceTooExpensive : GuestThought_NoMoney, -0.2f);
			Leave(nGuest, GuestLeaving_NotInside);
			return;
		}
		Think(nGuest, bTooExpensive ? GuestThought_TooExpensive : GuestThought_NoMoney, -0.05f);
		PickGoal(nGuest);
		return;
	}

	if (pFacility->m_nInside >= Info.m_nCapacity)
	{
		m_List.m_aState[nGuest] = GuestState_Queueing;
		m_List.m_aWait[nGuest] = Random(0.8f, 1.2f);
		if (Info.m_eType == EFacilityType::Shower)
		{
			if (++m_List.m_aTries[nGuest] < g_nMaxShowerTries) return;
			const int nPool = FindPool(nGuest);
			if (nPool >= 0) GoTo(nGuest, GuestGoal_Swim, nPool);
			else PickGoal(nGuest);
			return;
		}
		if (++m_List.m_aTries[nGuest] < g_nMaxQueueTries) return;
		Think(nGuest, GuestThought_TooFull, -0.1f);
		m_List.m_aRetry[nGuest] = 10;
		if (m_List.m_aGoal[nGuest] == GuestGoal_ChangeBack) m_List.m_aSwimwear[nGuest] = 0; //it changes behind a bush, or it would never get home
		PickGoal(nGuest);
		return;
	}

	m_List.m_aMoney[nGuest] -= nPrice;
	m_List.m_aSpent[nGuest] += nPrice;
	m_Park.Pay(*pFacility, nPrice);
	if (nPrice > Info.m_nPrice * 1.2f) ChangeMood(nGuest, -0.05f);
	++pFacility->m_nInside;
	m_List.m_aFacility[nGuest] = pFacility->m_nID;
	m_List.m_aWait[nGuest] = (float)Info.m_fUseTime * Random(0.8f, 1.3f);
	m_List.m_aState[nGuest] = GuestState_Using;
	if (Info.m_eType == EFacilityType::Shower)
	{
		//it goes under it from the path
		m_List.m_aSeated[nGuest] = 1;
		m_List.m_aSeat[nGuest] = Vec(pFacility->m_vTile.x + 0.5f, pFacility->m_vTile.y + 0.5f);
		m_List.m_aSeatWay[nGuest] = 0;
	}
}

void CGuests::FinishFacility(size_t nGuest)
{
	const SFacility* pFacility = m_Park.GetFacility(m_List.m_aFacility[nGuest]);
	m_List.m_aFacility[nGuest] = 0;
	if (pFacility) //it wasn't removed in the meantime
	{
		switch (pFacility->GetInfo().m_eType)
		{
		case EFacilityType::Entrance:
			m_List.m_aEntered[nGuest] = 1;
			m_Park.AddVisitor();
			break;
		case EFacilityType::ChangingRoom:
			m_List.m_aSwimwear[nGuest] = m_List.m_aGoal[nGuest] == GuestGoal_ChangeToSwim ? 1 : 0;
			break;
		case EFacilityType::Toilet:
			m_List.m_aToilet[nGuest] = 0;
			ChangeMood(nGuest, 0.05f);
			break;
		case EFacilityType::Food:
		case EFacilityType::Drink:
			//it only got it here, PickGoal looks for a place to eat it
			if (m_List.m_aTrash[nGuest]) DropTrash(nGuest); //its hands are full
			m_List.m_aMeal[nGuest] = &pFacility->GetInfo();
			m_List.m_aMealTime[nGuest] = (float)pFacility->GetInfo().m_fEatTime * Random(0.8f, 1.3f);
			break;
		case EFacilityType::Shower:
			m_List.m_aDirt[nGuest] = (std::min)(m_List.m_aDirt[nGuest], g_fAfterShower);
			break;
		default:
			break;
		}
	}
	PickGoal(nGuest);
}

void CGuests::PickSeat(size_t nGuest)
{
	for (EFacilityType eType : { EFacilityType::Table, EFacilityType::Bench })
	{
		SFacility* pNearest = nullptr;
		uint16_t nLeast = g_nMaxSeatWay + 1;
		for (auto& Item : m_Park.GetFacilities())
		{
			SFacility& Seat = Item.second;
			if (Seat.GetInfo().m_eType != eType || Seat.m_nInside + Seat.m_nComing >= Seat.GetInfo().m_nCapacity) continue;
			const uint16_t nDistance = GetDistance(nGuest, Seat.m_nDestination);
			if (nDistance >= nLeast) continue;
			nLeast = nDistance;
			pNearest = &Seat;
		}
		if (!pNearest) continue;
		++pNearest->m_nComing; //nobody else goes to that place
		GoTo(nGuest, GuestGoal_Sit, pNearest->m_nDestination);
		return;
	}
	GoTo(nGuest, GuestGoal_EatFromHand, -1); //while it walks around
	m_List.m_aGoalTime[nGuest] = m_List.m_aMealTime[nGuest];
}

void CGuests::Sit(size_t nGuest, SFacility& Seat)
{
	//the nearest place that is free
	const bool bTable = Seat.GetInfo().m_eType == EFacilityType::Table;
	const Vec vPos = m_List.m_aPos[nGuest];
	Vec vBest;
	float fLeast = -1;
	for (int n = 0; n < (std::min)(Seat.GetInfo().m_nCapacity, bTable ? 4 : 2); ++n)
	{
		Vec vPlace = bTable ? g_aTableSeats[n] : g_aBenchSeats[n];
		for (int r = 0; !bTable && r < Seat.m_nRotation; ++r) vPlace = Vec(1 - vPlace.y, vPlace.x);
		vPlace = Vec(vPlace.x + Seat.m_vTile.x, vPlace.y + Seat.m_vTile.y);
		bool bTaken = false;
		for (size_t j = 0; j < m_List.GetCount() && !bTaken; ++j)
		{
			bTaken = m_List.m_aSeated[j] && std::abs(m_List.m_aSeat[j].x - vPlace.x) < 0.02f && std::abs(m_List.m_aSeat[j].y - vPlace.y) < 0.02f;
		}
		const float fDistance = std::abs(vPlace.x - vPos.x) + std::abs(vPlace.y - vPos.y);
		if (bTaken || (fLeast >= 0 && fDistance >= fLeast)) continue;
		fLeast = fDistance;
		vBest = vPlace;
	}
	if (fLeast < 0)
	{
		PickGoal(nGuest); //it was faster than this one
		return;
	}
	m_Park.Pay(Seat, 0);
	++Seat.m_nInside;
	m_List.m_aFacility[nGuest] = Seat.m_nID;
	m_List.m_aSeated[nGuest] = 1;
	m_List.m_aSeat[nGuest] = vBest;
	m_List.m_aSeatWay[nGuest] = 0;
	m_List.m_aWait[nGuest] = m_List.m_aMealTime[nGuest];
	m_List.m_aState[nGuest] = GuestState_Eating;
}

void CGuests::MoveSeated(size_t nGuest, float fFrame)
{
	const float dx = m_List.m_aSeat[nGuest].x - m_List.m_aPos[nGuest].x, dy = m_List.m_aSeat[nGuest].y - m_List.m_aPos[nGuest].y;
	const float fStep = (m_List.m_aMeal[nGuest] ? g_fCarryingSpeed : g_fGuestSpeed) * fFrame / (std::max)(std::sqrt(dx * dx + dy * dy), 0.01f);
	float& fWay = m_List.m_aSeatWay[nGuest];
	if (m_List.m_aWait[nGuest] > 0)
	{
		if (fWay < 1)
		{
			fWay = (std::min)(fWay + fStep, 1.f);
			return;
		}
		m_List.m_aWait[nGuest] -= fFrame;
		if (m_List.m_aMeal[nGuest]) m_List.m_aMealTime[nGuest] = m_List.m_aWait[nGuest];
		if (m_List.m_aWait[nGuest] <= 0) FinishMeal(nGuest);
		return;
	}
	//it is ready, or its place was removed: then it takes the rest to an other place
	fWay -= fStep;
	if (fWay > 0) return;
	m_List.m_aSeated[nGuest] = 0;
	m_List.m_aState[nGuest] = GuestState_Stopped;
	FinishFacility(nGuest);
}

void CGuests::FinishMeal(size_t nGuest)
{
	const SFacilityInfo* pMeal = m_List.m_aMeal[nGuest];
	m_List.m_aMeal[nGuest] = nullptr;
	if (!pMeal) return;
	const bool bFood = pMeal->m_eType == EFacilityType::Food;
	(bFood ? m_List.m_aHunger : m_List.m_aThirst)[nGuest] = 0;
	if (pMeal->m_bTrash)
	{
		m_List.m_aTrash[nGuest] = bFood ? GuestTrash_Food : GuestTrash_Drink;
		m_List.m_aTrashTime[nGuest] = Random(g_fMinTrashTime, g_fMaxTrashTime);
	}
	m_List.m_aToilet[nGuest] = (std::min)(m_List.m_aToilet[nGuest] + (bFood ? 0.15f : 0.25f), 1.f);
	if (pMeal->m_bNeedsSeat && !m_List.m_aSeated[nGuest]) Think(nGuest, GuestThought_NoSeat, -0.04f);
	else Think(nGuest, bFood ? GuestThought_GoodFood : GuestThought_GoodDrink, bFood ? 0.08f : 0.06f);
}

int CGuests::FindTrashCan(size_t nGuest, int nMaxSteps) const
{
	int nNearest = -1;
	int nLeast = nMaxSteps + 1;
	for (const auto& Item : m_Park.GetFacilities())
	{
		if (!Item.second.IsTrashCan() || Item.second.IsFull()) continue;
		const uint16_t nDistance = GetDistance(nGuest, Item.second.m_nDestination);
		if (nDistance >= nLeast) continue;
		nLeast = nDistance;
		nNearest = Item.second.m_nDestination;
	}
	return nNearest;
}

void CGuests::DropTrash(size_t nGuest)
{
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	const int nKind = m_List.m_aTrash[nGuest] - 1;
	m_List.m_aTrash[nGuest] = GuestTrash_None;
	const int nIndex = vTile.y * m_WalkMap.GetSize().x + vTile.x;
	if (nIndex < 0 || nIndex >= (int)m_aLitterCount.size() || m_aLitterCount[nIndex] >= g_nMaxLitterOnTile) return;
	++m_aLitterCount[nIndex];

	//next to it, but on the same tile
	auto Clamp = [](float fValue, int nTile) { return (std::min)((std::max)(fValue, nTile + 0.1f), nTile + 0.9f); };
	SLitter Litter;
	Litter.m_vPos.x = Clamp(m_List.m_aPos[nGuest].x + Random(-0.2f, 0.2f), vTile.x);
	Litter.m_vPos.y = Clamp(m_List.m_aPos[nGuest].y + Random(-0.2f, 0.2f), vTile.y);
	Litter.m_nLevel = m_List.m_aLevel[nGuest];
	Litter.m_nLook = nKind * 2 + RandomInt(0, 1);
	m_Park.AddLitter(Litter);
}

Vec CGuests::GetShownPos(size_t nGuest) const
{
	const Vec vPos = m_List.m_aPos[nGuest], vSeat = m_List.m_aSeat[nGuest];
	if (!m_List.m_aSeated[nGuest]) return vPos;
	const float fWay = m_List.m_aSeatWay[nGuest];
	return Vec(vPos.x + (vSeat.x - vPos.x) * fWay, vPos.y + (vSeat.y - vPos.y) * fWay);
}

int CGuests::GetShownHeight(size_t nGuest) const
{
	const Vec vPos = GetShownPos(nGuest);
	const IntVec vTile = GetTile(vPos);
	const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile, m_List.m_aLevel[nGuest]);
	if (!pSurface) return m_List.m_aLevel[nGuest] * 16;
	int nHeight = (int)std::lround(pSurface->GetHeight(vPos.x - vTile.x, vPos.y - vTile.y) * 16);
	if (pSurface->m_bWater) nHeight -= pSurface->m_nWaterDepth;
	if (pSurface->m_fWashing > 0) nHeight -= g_nFootBathDepth;
	return nHeight;
}

void CGuests::Swim(size_t nGuest)
{
	//over the water only. It goes on straight more often, and rests sometimes
	const SWalkSurface* pSurface = GetSurface(nGuest);
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	m_List.m_aState[nGuest] = GuestState_Swimming;
	int aEdges[4];
	int nEdges = 0;
	const int nLast = m_List.m_aDirection[nGuest];
	for (int i = 0; i < 4; ++i)
	{
		const SWalkSurface* pNext = pSurface->HasLink(i) ? m_WalkMap.FindSurface(vTile + g_aWalkDirections[i], pSurface->m_aNextLevel[i]) : nullptr;
		if (!pNext || !pNext->m_bWater) continue;
		if (i == nLast && Random(0, 1) < 0.5f)
		{
			Step(nGuest, i);
			return;
		}
		aEdges[nEdges++] = i;
	}
	if (nEdges == 0 || Random(0, 1) < 0.2f) m_List.m_aWait[nGuest] = Random(1, 4);
	else Step(nGuest, aEdges[RandomInt(0, nEdges - 1)]);
}

void CGuests::Sunbathe(size_t nGuest)
{
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	if (m_List.m_aState[nGuest] == GuestState_Sunbathing)
	{
		//it got up
		m_List.m_aSwamLast[nGuest] = 0;
		if (m_List.m_aPlans[nGuest] > 0) --m_List.m_aPlans[nGuest];
		Think(nGuest, GuestThought_GoodSun, 0.05f);
		PickGoal(nGuest);
		return;
	}

	//it is at the place it chose
	const Vec vInTile = Vec(m_List.m_aPos[nGuest].x - vTile.x, m_List.m_aPos[nGuest].y - vTile.y);
	auto IsAt = [](Vec vA, Vec vB) { return std::abs(vA.x - vB.x) < 0.02f && std::abs(vA.y - vB.y) < 0.02f; };
	const bool bAtSpot = m_List.m_aTries[nGuest] <= 0 && std::any_of(g_aSunSpots, g_aSunSpots + 4, [&](Vec vSpot) { return IsAt(vInTile, vSpot); });

	//the places nobody lies on or goes to
	if (m_List.m_aTries[nGuest] <= 0)
	{
		const int nFirst = RandomInt(0, 3);
		for (int k = 0; k < 4; ++k)
		{
			const Vec vSpot = g_aSunSpots[(nFirst + k) % 4];
			if (bAtSpot && !IsAt(vInTile, vSpot)) continue;
			const Vec vPlace((float)vTile.x + vSpot.x, (float)vTile.y + vSpot.y);
			bool bTaken = false;
			const int nTile = vTile.y * m_WalkMap.GetSize().x + vTile.x;
			for (int b = m_aBucketStart[nTile]; b < m_aBucketStart[nTile + 1] && !bTaken; ++b)
			{
				const size_t j = m_aBucketGuests[b];
				bTaken = j != nGuest && m_List.m_aGoal[j] == GuestGoal_Sunbathe && m_List.m_aLevel[j] == m_List.m_aLevel[nGuest]
					&& (bAtSpot ? m_List.m_aState[j] == GuestState_Sunbathing && IsAt(m_List.m_aPos[j], vPlace) : IsAt(m_List.m_aTarget[j], vPlace));
			}
			if (bTaken) continue;
			if (bAtSpot)
			{
				m_List.m_aState[nGuest] = GuestState_Sunbathing;
				m_List.m_aWait[nGuest] = Random(20, 45);
				return;
			}
			m_List.m_aTarget[nGuest] = vPlace;
			m_List.m_aTargetLevel[nGuest] = m_List.m_aLevel[nGuest];
			m_List.m_aState[nGuest] = GuestState_Walking;
			return;
		}
	}

	//further on the sunbathing area
	if (--m_List.m_aTries[nGuest] < -20)
	{
		Think(nGuest, GuestThought_TooFull, -0.1f);
		m_List.m_aSwamLast[nGuest] = 0;
		PickGoal(nGuest);
		return;
	}
	const SWalkSurface* pSurface = GetSurface(nGuest);
	int aEdges[4];
	int nEdges = 0;
	for (int i = 0; i < 4; ++i)
	{
		const SWalkSurface* pNext = pSurface->HasLink(i) ? m_WalkMap.FindSurface(vTile + g_aWalkDirections[i], pSurface->m_aNextLevel[i]) : nullptr;
		if (pNext && pNext->m_bSunbathing && i != (m_List.m_aDirection[nGuest] + 2) % 4) aEdges[nEdges++] = i;
	}
	const int nLast = m_List.m_aDirection[nGuest];
	if (nEdges > 0) Step(nGuest, std::find(aEdges, aEdges + nEdges, nLast) != aEdges + nEdges && Random(0, 1) < 0.5f ? nLast : aEdges[RandomInt(0, nEdges - 1)]);
	else m_List.m_aDirection[nGuest] = -1; //it can turn back
}

void CGuests::LoadLooks()
{
	//the images are shared by all the guests
	if (!m_Renderer.m_aGuestLooks.empty()) return;
	for (const SGuestImage& Image : g_aGuestImages)
	{
		const STextureRef Texture = CTexture::LoadTexture(Image.m_sFile, "", true);
		for (int nPerson = 0; nPerson < g_nGuestPeople; ++nPerson)
		{
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(Texture);
			pSprite->SetSourceRect(IntRect(nPerson * Image.m_vSize.x, 0, Image.m_vSize.x, Image.m_vSize.y));
			pSprite->SetSize(Vec((float)Image.m_vSize.x, (float)Image.m_vSize.y));
			m_Renderer.m_aGuestLooks.push_back(pSprite);
		}
	}
	const STextureRef Meals = CTexture::LoadTexture(g_MealImage.m_sFile, "", true);
	for (int n = 0; n < 2; ++n)
	{
		const IntVec vSize = g_MealImage.m_vSize;
		std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
		pSprite->SetTexture(Meals);
		pSprite->SetSourceRect(IntRect(n * vSize.x, 0, vSize.x, vSize.y));
		pSprite->SetSize(Vec((float)vSize.x, (float)vSize.y));
		m_Renderer.m_aItemLooks.push_back(pSprite);
	}
	auto LoadRow = [](const SGuestImage& Image, int nCount, std::vector<std::shared_ptr<CImageSprite>>& aLooks)
	{
		const STextureRef Texture = CTexture::LoadTexture(Image.m_sFile, "", true);
		for (int n = 0; n < nCount; ++n)
		{
			std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
			pSprite->SetTexture(Texture);
			pSprite->SetSourceRect(IntRect(n * Image.m_vSize.x, 0, Image.m_vSize.x, Image.m_vSize.y));
			pSprite->SetSize(Vec((float)Image.m_vSize.x, (float)Image.m_vSize.y));
			aLooks.push_back(pSprite);
		}
	};
	LoadRow(g_TrashImage, 2, m_Renderer.m_aItemLooks);
	LoadRow(g_LitterImage, 4, m_Renderer.m_aLitterLooks);
}

int CGuests::GetPeopleCount()
{
	return g_nGuestPeople;
}

void CGuests::Add(int nCount)
{
	LoadLooks();
	if (m_WalkMap.GetExitDestination() < 0) return;
	const std::vector<std::pair<IntVec, int>>& aPlaces = m_WalkMap.GetDestinations()[m_WalkMap.GetExitDestination()].m_aPlaces;
	if (aPlaces.empty()) return;
	for (int n = 0; n < nCount; ++n)
	{
		const std::pair<IntVec, int>& Place = aPlaces[RandomInt(0, (int)aPlaces.size() - 1)];
		const Vec vPos(Place.first.x + Random(0.2f, 0.8f), Place.first.y + Random(0.2f, 0.8f));
		m_List.Add(vPos, Place.second, (uint8_t)RandomInt(0, g_nGuestPeople - 1), m_nNextID);
		const size_t nGuest = m_List.GetCount() - 1;
		m_List.m_aLane[nGuest] = Random(-0.25f, 0.25f);
		m_List.m_aPlans[nGuest] = (uint8_t)RandomInt(3, 8);
		m_List.m_aMoney[nGuest] = RandomInt(30, 120) * 50; //15 to 60
		m_List.m_aGenerosity[nGuest] = Random(1.f, 2.2f);
		m_List.m_aColdLimit[nGuest] = Random(20, CPool::s_nComfortable);
		m_List.m_aLikedTemperature[nGuest] = Random(g_fMinLiked, g_fMaxLiked);
		m_List.m_aDirtLimit[nGuest] = Random(0.2f, 0.6f);
		m_List.m_aMood[nGuest] = Random(0.6f, 0.8f);
		m_List.m_aHunger[nGuest] = Random(0, 0.4f);
		m_List.m_aThirst[nGuest] = Random(0, 0.4f);
		m_List.m_aToilet[nGuest] = Random(0, 0.4f);
		PickGoal(nGuest);
		if (m_List.m_aGoal[nGuest] == GuestGoal_Enter) ++m_nNextID;
		else m_List.Remove(nGuest); //nothing to come for
	}
}

void CGuests::LookAround(size_t nGuest)
{
	//not while it has a problem, or thinks about it already
	const uint8_t nThought = m_List.m_aThought[nGuest];
	if (!m_List.m_aEntered[nGuest] || nThought == GuestThought_Pretty || (nThought != GuestThought_None && nThought < GuestThought_GoodSwim)) return;
	if (Random(0, 1) >= g_fPrettyChance) return;
	if (m_WalkMap.GetMap().GetSceneryAround(GetTile(m_List.m_aPos[nGuest]), g_nPrettyDistance) >= g_fPrettyScenery) Think(nGuest, GuestThought_Pretty, 0.04f);
}

void CGuests::LookAtLitter(size_t nGuest)
{
	if (!m_List.m_aEntered[nGuest] || m_List.m_aThought[nGuest] == GuestThought_Litter) return;
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]), vSize = m_WalkMap.GetSize();
	int nCount = 0;
	for (int y = (std::max)(vTile.y - 1, 0); y <= (std::min)(vTile.y + 1, vSize.y - 1); ++y)
	{
		for (int x = (std::max)(vTile.x - 1, 0); x <= (std::min)(vTile.x + 1, vSize.x - 1); ++x) nCount += m_aLitterCount[y * vSize.x + x];
	}
	if (nCount > 0 && Random(0, 1) < (std::min)(nCount * g_fLitterChance, g_fMaxLitterChance)) Think(nGuest, GuestThought_Litter, -0.04f);
}

bool CGuests::ArePoolsSame() const
{
	int nPools = 0;
	CPool::EKind eKind = CPool::Kind_Cool;
	for (const SDestination& Pool : m_WalkMap.GetDestinations())
	{
		if (Pool.m_eType != EDestinationType::Pool || Pool.m_aPlaces.empty()) continue; //no places: it isn't open
		if (nPools++ == 0) eKind = CPool::GetKind(Pool.m_fTemperature);
		else if (CPool::GetKind(Pool.m_fTemperature) != eKind) return false;
	}
	return nPools > 1;
}

void CGuests::LookAtPools(size_t nGuest)
{
	//it is already thinking about it
	const uint8_t nThought = m_List.m_aThought[nGuest];
	if (nThought == GuestThought_DirtyPoolNear || nThought == GuestThought_TooDirty) return;
	if (Random(0, 1) >= g_fNoticeChance) return;
	for (int n = 0; n < (int)m_WalkMap.GetDestinations().size(); ++n)
	{
		const SDestination& Pool = m_WalkMap.GetDestinations()[n];
		if (Pool.m_eType != EDestinationType::Pool || Pool.m_fDirt <= m_List.m_aDirtLimit[nGuest]) continue;
		if (Pool.m_aPlaces.empty() || !IsPoolNear(nGuest, Pool.m_nObjectID)) continue; //no places: it isn't open
		Think(nGuest, GuestThought_DirtyPoolNear, -0.04f);
		return;
	}
}

bool CGuests::IsPoolNear(size_t nGuest, int nPoolID) const
{
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	for (int y = -g_nNoticeDistance; y <= g_nNoticeDistance; ++y)
	{
		for (int x = -g_nNoticeDistance; x <= g_nNoticeDistance; ++x)
		{
			const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile + IntVec(x, y), m_List.m_aLevel[nGuest]);
			if (pSurface && pSurface->m_nPoolID == nPoolID) return true;
		}
	}
	return false;
}

bool CGuests::PickTarget(size_t nGuest)
{
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	const SWalkSurface* pSurface = GetSurface(nGuest);
	if (!pSurface)
	{
		m_List.m_aState[nGuest] = GuestState_Stopped;
		m_List.m_aWait[nGuest] = 1;
		return true;
	}

	//it held it long enough. Not outside of the park, and not in a foot-washing pool
	if (m_List.m_aTrash[nGuest] && m_List.m_aTrashTime[nGuest] <= 0 && m_List.m_aGoal[nGuest] != GuestGoal_ThrowAway
		&& !pSurface->m_bWater && pSurface->m_fWashing <= 0 && m_WalkMap.GetMap().IsOwned(vTile)) DropTrash(nGuest);

	//what it was doing is over, or goes on. Every new goal starts in the next frame
	if (m_List.m_aFacility[nGuest] != 0)
	{
		FinishFacility(nGuest);
		return true;
	}
	const EGuestGoal eGoal = (EGuestGoal)m_List.m_aGoal[nGuest];
	if (eGoal == GuestGoal_None)
	{
		PickGoal(nGuest);
		return true;
	}
	if (eGoal == GuestGoal_Swim && pSurface->m_bWater)
	{
		//m_aTries is 1 once the time of this swim has started, it can already be in the water when it wants to swim again
		if (m_List.m_aTries[nGuest] == 0)
		{
			m_List.m_aTries[nGuest] = 1;
			std::vector<int>& aTried = m_List.m_aTriedPools[nGuest];
			if (std::find(aTried.begin(), aTried.end(), pSurface->m_nPoolID) == aTried.end()) aTried.push_back(pSurface->m_nPoolID);
			m_List.m_aGoalTime[nGuest] = Random(25, 55);
		}
		//it stays a bit longer than it would come in, so it doesn't turn back right away
		const int nPool = m_List.m_aDestination[nGuest];
		const bool bTooDirty = nPool >= 0 && m_WalkMap.GetDestinations()[nPool].m_fDirt > m_List.m_aDirtLimit[nGuest] + 0.1f;
		if (pSurface->m_bSwimming && m_List.m_aGoalTime[nGuest] > 0 && !bTooDirty)
		{
			Swim(nGuest);
			return true;
		}
		m_List.m_aSwamLast[nGuest] = 1;
		if (m_List.m_aPlans[nGuest] > 0) --m_List.m_aPlans[nGuest];
		const CPool* pPool = nPool >= 0 ? m_WalkMap.GetMap().GetPool(m_WalkMap.GetDestinations()[nPool].m_nObjectID) : nullptr;
		const float fDensity = pPool ? (float)pPool->GetSwimmerDensity() : 0;
		const float fCrowded = Random(g_fCrowdedPool, g_fMaxCrowdedPool); //for this guest
		if (bTooDirty) Think(nGuest, GuestThought_TooDirty, -0.1f);
		else if (fDensity > fCrowded) Think(nGuest, GuestThought_CrowdedPool, -0.06f);
		else if (nPool >= 0 && !m_WalkMap.GetDestinations()[nPool].HasEntry() && Random(0, 1) < g_fNoLadderChance) Think(nGuest, GuestThought_NoLadder, -0.04f);
		else if (fDensity > fCrowded * g_fBusyPool) Think(nGuest, GuestThought_BusyPool, 0);
		else Think(nGuest, ArePoolsSame() && Random(0, 1) < g_fSamePoolsChance ? GuestThought_SamePools : GuestThought_GoodSwim, 0.08f); //it was still good
		PickGoal(nGuest);
		return true;
	}
	if (eGoal == GuestGoal_Sunbathe && pSurface->m_bSunbathing)
	{
		Sunbathe(nGuest);
		return true;
	}

	if (!pSurface->m_bWater)
	{
		LookAtPools(nGuest);
		LookAround(nGuest);
		LookAtLitter(nGuest);
		if (m_List.m_aTrash[nGuest] && eGoal != GuestGoal_ThrowAway)
		{
			//there is a trash can near its way, it goes on from there
			const int nTrashCan = FindTrashCan(nGuest, g_nTrashCanDetour);
			if (nTrashCan >= 0)
			{
				GoTo(nGuest, GuestGoal_ThrowAway, nTrashCan);
				return true;
			}
		}
	}
	const int nDestination = m_List.m_aDestination[nGuest];
	const uint16_t nHere = GetDistance(nGuest, nDestination);
	m_List.m_aState[nGuest] = GuestState_Stopped; //unless it goes on below
	if (eGoal == GuestGoal_Swim && nHere != g_nFar && pSurface->m_nWaterLinks != 0)
	{
		//Into the water, at a ladder or stairs if there are any here. At a plain edge if there is no ladder near, or sometimes just so
		int aEdges[4], aEntries[4];
		int nEdges = 0, nEntries = 0;
		for (int i = 0; i < 4; ++i)
		{
			const SWalkSurface* pNext = pSurface->HasWaterLink(i) ? m_WalkMap.FindSurface(vTile + g_aWalkDirections[i], pSurface->m_aNextLevel[i]) : nullptr;
			if (!pNext || pNext->m_nPoolID != m_WalkMap.GetDestinations()[nDestination].m_nObjectID) continue;
			aEdges[nEdges++] = i;
			if (pSurface->HasEntry(i)) aEntries[nEntries++] = i;
		}
		if (nEntries > 0 || (nEdges > 0 && (nHere >= s_nPlainEdgeCost || Random(0, 1) < g_fJumpChance)))
		{
			if (m_List.m_aTrash[nGuest]) DropTrash(nGuest); //it doesn't take it into the water
			Step(nGuest, nEntries > 0 ? aEntries[RandomInt(0, nEntries - 1)] : aEdges[RandomInt(0, nEdges - 1)]);
			return true;
		}
	}
	if (nHere == 0)
	{
		if (eGoal == GuestGoal_Leave) return false; //it leaves
		if (eGoal == GuestGoal_Swim)
		{
			PickGoal(nGuest);
			return true;
		}
		EnterFacility(nGuest);
		return true;
	}
	if (nDestination >= 0 ? nHere == g_nFar : m_List.m_aGoalTime[nGuest] <= 0)
	{
		if (eGoal == GuestGoal_EatFromHand) FinishMeal(nGuest);
		//there is no way any more, or it walked around enough
		PickGoal(nGuest);
		m_List.m_aWait[nGuest] = Random(0.2f, 1);
		return true;
	}

	auto GetNextDistance = [&](IntVec vPos, int nLevel)
	{
		const std::vector<uint16_t>& aDistance = m_WalkMap.GetDestinations()[nDestination].m_aDistance;
		const int nIndex = m_WalkMap.GetSurfaceIndex(vPos, nLevel);
		return nIndex >= 0 && nIndex < (int)aDistance.size() ? aDistance[nIndex] : g_nFar;
	};
	const int nLast = m_List.m_aDirection[nGuest];
	const int nBack = nLast == -1 ? -1 : (nLast + 2) % 4;
	int nEdge = -1;
	if (nDestination >= 0)
	{
		//On the way: a step that gets closer. On a wide road or a plaza there are usually two of these, it likes to go on straight,
		//so the guests stay in their lanes and spread over the road. Sometimes it goes out of the shortest way a bit, while its slack lasts
		if (!pSurface->m_bWater && Random(0, 1) < 0.03f)
		{
			m_List.m_aWait[nGuest] = Random(1, 3);
			return true;
		}
		int aCloser[4], aOther[4];
		int nCloser = 0, nOther = 0;
		int aCrowd[4] = {};
		for (int i = 0; i < 4; ++i)
		{
			if (!pSurface->HasLink(i)) continue;
			const IntVec vNext = vTile + g_aWalkDirections[i];
			int nNext = GetNextDistance(vNext, pSurface->m_aNextLevel[i]);
			if (pSurface->m_bWater && nNext != g_nFar && !pSurface->HasEntry(i))
			{
				//climbing out at a plain edge, only if the ladder is farther
				const SWalkSurface* pNext = m_WalkMap.FindSurface(vNext, pSurface->m_aNextLevel[i]);
				if (pNext && !pNext->m_bWater) nNext = nNext + s_nPlainEdgeCost < nHere ? nNext : g_nFar;
			}
			const int nIndex = m_WalkMap.GetSurfaceIndex(vNext, pSurface->m_aNextLevel[i]);
			aCrowd[i] = nIndex >= 0 && nIndex < (int)m_aSurfaceCrowd.size() ? m_aSurfaceCrowd[nIndex] : 0;
			if (nNext < nHere) aCloser[nCloser++] = i;
			else if (nNext != g_nFar && i != nBack) aOther[nOther++] = i;
		}

		//The crowd cost: a step is chosen by a weight that gets smaller fast with the guests on that tile,
		//going on straight weighs more, so the guests keep their lanes unless their lane is crowded
		auto PickByCrowd = [&](const int* aEdges, int nEdges)
		{
			float aWeights[4];
			float fSum = 0;
			for (int k = 0; k < nEdges; ++k)
			{
				const float fFree = 1.f / (1 + aCrowd[aEdges[k]]);
				aWeights[k] = fFree * fFree * (aEdges[k] == nLast ? 3.f : aEdges[k] == nBack ? 0.2f : 1.f);
				fSum += aWeights[k];
			}
			float fPick = Random(0, fSum);
			for (int k = 0; k < nEdges; ++k)
			{
				fPick -= aWeights[k];
				if (fPick <= 0) return aEdges[k];
			}
			return aEdges[nEdges - 1];
		};
		int nLeastCrowd = INT_MAX, nLeastOther = INT_MAX;
		for (int k = 0; k < nCloser; ++k) nLeastCrowd = (std::min)(nLeastCrowd, aCrowd[aCloser[k]]);
		for (int k = 0; k < nOther; ++k) nLeastOther = (std::min)(nLeastOther, aCrowd[aOther[k]]);
		//a step out of the way: sometimes, or more often when the way on is crowded and the side is not
		const bool bAvoid = nOther > 0 && nCloser > 0 && nLeastCrowd >= 3 && nLeastOther + 2 <= nLeastCrowd;
		if (nOther > 0 && m_List.m_aSlack[nGuest] >= 2 && Random(0, 1) < (bAvoid ? 0.5f : 0.15f))
		{
			nEdge = PickByCrowd(aOther, nOther);
			m_List.m_aSlack[nGuest] -= 2; //one step away and one back
		}
		else if (nCloser > 0)
		{
			nEdge = PickByCrowd(aCloser, nCloser);
		}
	}
	else
	{
		//no destination: it walks around
		if (Random(0, 1) < 0.15f)
		{
			m_List.m_aWait[nGuest] = Random(1, 4);
			return true;
		}
		int aEdges[4];
		int nEdges = 0;
		for (int i = 0; i < 4; ++i)
		{
			if (pSurface->HasLink(i)) aEdges[nEdges++] = i;
		}
		if (nEdges > 0)
		{
			//it likes to go on straight, and rarely turns back
			nEdge = aEdges[RandomInt(0, nEdges - 1)];
			if (nLast != -1 && pSurface->HasLink(nLast) && Random(0, 1) < 0.6f) nEdge = nLast;
			else if (nEdge == nBack && nEdges > 1) nEdge = aEdges[RandomInt(0, nEdges - 1)];
		}
	}
	if (nEdge == -1)
	{
		m_List.m_aWait[nGuest] = 1;
		return true;
	}
	m_List.m_aState[nGuest] = nDestination >= 0 ? GuestState_Walking : GuestState_Wandering;
	Step(nGuest, nEdge);
	return true;
}

void CGuests::Step(size_t nGuest, int nEdge)
{
	const IntVec vTile = GetTile(m_List.m_aPos[nGuest]);
	const SWalkSurface* pSurface = GetSurface(nGuest);
	m_List.m_aDirection[nGuest] = (int8_t)nEdge;

	//A point of the next tile in its lane: somewhere along the way, and to the side by its lane, so the guests don't walk in one line
	const float fAlong = Random(0.25f, 0.75f);
	const float fSide = (std::min)((std::max)(0.5f + m_List.m_aLane[nGuest] + Random(-0.1f, 0.1f), 0.15f), 0.85f);
	m_List.m_aTarget[nGuest] = GetStepPoint(vTile, nEdge, fSide, fAlong);
	const SWalkSurface* pNext = m_WalkMap.FindSurface(vTile + g_aWalkDirections[nEdge], pSurface->m_aNextLevel[nEdge]);
	if (pNext && pNext->m_nTakenSide >= 0)
	{
		//not through the bench or the trash can
		const float fSpace = 0.4f;
		const IntVec vNext = vTile + g_aWalkDirections[nEdge];
		Vec& vTarget = m_List.m_aTarget[nGuest];
		if (pNext->m_nTakenSide == 0) vTarget.y = (std::max)(vTarget.y, vNext.y + fSpace);
		if (pNext->m_nTakenSide == 1) vTarget.x = (std::min)(vTarget.x, vNext.x + 1 - fSpace);
		if (pNext->m_nTakenSide == 2) vTarget.y = (std::min)(vTarget.y, vNext.y + 1 - fSpace);
		if (pNext->m_nTakenSide == 3) vTarget.x = (std::max)(vTarget.x, vNext.x + fSpace);
	}
	if ((m_List.m_aGoal[nGuest] == GuestGoal_Eat || m_List.m_aGoal[nGuest] == GuestGoal_Drink) && GetDistance(nGuest, m_List.m_aDestination[nGuest]) == 1)
	{
		//to the window of the stall
		const IntVec vNext = vTile + g_aWalkDirections[nEdge];
		if (const SFacility* pStall = m_Park.GetFacility(m_WalkMap.GetDestinations()[m_List.m_aDestination[nGuest]].m_nObjectID))
		{
			const IntVec vSide = pStall->m_vTile - vNext;
			const float fShift = Random(-0.3f, 0.3f);
			if (std::abs(vSide.x) + std::abs(vSide.y) == 1) m_List.m_aTarget[nGuest] = Vec(vNext.x + 0.5f + vSide.x * 0.35f + vSide.y * fShift, vNext.y + 0.5f + vSide.y * 0.35f + vSide.x * fShift);
		}
	}
	m_List.m_aTargetLevel[nGuest] = pSurface->m_aNextLevel[nEdge];
}

void CGuests::CountFacilities()
{
	for (auto& Item : m_Park.GetFacilities()) Item.second.m_nInside = Item.second.m_nComing = 0;
	m_aHidden.assign(m_List.GetCount(), 0);
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		if (m_List.m_aFacility[i] == 0)
		{
			const int nDestination = m_List.m_aDestination[i];
			if (m_List.m_aGoal[i] != GuestGoal_Sit || nDestination < 0) continue;
			if (SFacility* pSeat = m_Park.GetFacility(m_WalkMap.GetDestinations()[nDestination].m_nObjectID)) ++pSeat->m_nComing;
			continue;
		}
		if (SFacility* pFacility = m_Park.GetFacility(m_List.m_aFacility[i]))
		{
			++pFacility->m_nInside;
			m_aHidden[i] = pFacility->GetInfo().m_bInside ? 1 : 0;
		}
		else m_List.m_aWait[i] = 0; //it was removed, the guest comes out
	}
}

std::vector<std::pair<int, int>> CGuests::CountPoolGuests() const
{
	std::vector<std::pair<int, int>> aGuests(m_WalkMap.GetDestinations().size(), { 0,0 });
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		const int nPool = m_List.m_aDestination[i];
		if (m_List.m_aGoal[i] == GuestGoal_Swim && nPool >= 0 && nPool < (int)aGuests.size()) ++(m_List.m_aState[i] == GuestState_Swimming ? aGuests[nPool].first : aGuests[nPool].second);
	}
	return aGuests;
}

std::vector<double> CGuests::CountSwimmers() const
{
	std::vector<double> aSwimmers(m_WalkMap.GetDestinations().size(), 0);
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		const int nPool = m_List.m_aDestination[i];
		if (m_List.m_aState[i] == GuestState_Swimming && nPool >= 0 && nPool < (int)aSwimmers.size()) aSwimmers[nPool] += m_List.m_aDirt[i];
	}
	return aSwimmers;
}

void CGuests::CountCrowd()
{
	CountFacilities();
	const IntVec vSize = m_WalkMap.GetSize();
	//where they are, and where they go: the ones coming there will be there soon
	m_aSurfaceCrowd.assign(m_WalkMap.GetSurfaceCount(), 0);
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		if (IsAway(i)) continue;
		const Vec vPos = m_List.m_aPos[i], vTarget = m_List.m_aTarget[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const int nIndex = m_WalkMap.GetSurfaceIndex(vTile, m_List.m_aLevel[i]);
		if (nIndex >= 0 && m_aSurfaceCrowd[nIndex] < 0xFFFF) ++m_aSurfaceCrowd[nIndex];
		if (vTargetTile == vTile) continue;
		const int nTarget = m_WalkMap.GetSurfaceIndex(vTargetTile, m_List.m_aTargetLevel[i]);
		if (nTarget >= 0 && m_aSurfaceCrowd[nTarget] < 0xFFFF) ++m_aSurfaceCrowd[nTarget];
	}

	//the guests by tiles: counted on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = vSize.x * vSize.y;
	m_aLitterCount.assign(nTiles, 0);
	for (const SLitter& Litter : m_Park.GetLitter())
	{
		const IntVec vTile = GetTile(Litter.m_vPos);
		++m_aLitterCount[vTile.y * vSize.x + vTile.x];
	}
	const int nCount = (int)m_List.GetCount();
	m_aBucketStart.assign(nTiles + 1, 0);
	m_aBucketGuests.resize(nCount);
	std::vector<int> aTiles(nCount);
	for (int i = 0; i < nCount; ++i)
	{
		const Vec vPos = m_List.m_aPos[i];
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), vSize.y - 1);
		aTiles[i] = y * vSize.x + x;
		++m_aBucketStart[aTiles[i] + 1];
	}
	for (int n = 0; n < nTiles; ++n) m_aBucketStart[n + 1] += m_aBucketStart[n];
	std::vector<int> aNext(m_aBucketStart.begin(), m_aBucketStart.end() - 1);
	for (int i = 0; i < nCount; ++i) m_aBucketGuests[aNext[aTiles[i]]++] = i;
}

void CGuests::Separate(float fFrame)
{
	const IntVec vSize = m_WalkMap.GetSize();
	//Each guest looks at the ones on its tile and the 8 around it, on the same level, and steps away from the ones that are too close.
	//A push never takes it to an other tile, so it stays on its road
	const float fRadius = 0.25f; //in tiles
	const float fPush = 0.8f * fFrame; //tiles per second, when they are at the same place
	const int nMaxLooks = 24; //in a big crowd it doesn't look at everyone
	const int nCount = (int)m_List.GetCount();
	if ((int)m_aBucketGuests.size() != nCount) return;
	for (int i = 0; i < nCount; ++i)
	{
		if (IsAway(i) || m_List.m_aState[i] == GuestState_Sunbathing) continue; //nobody pushes them
		Vec& vPos = m_List.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const int nLevel = m_List.m_aLevel[i];
		float fPushX = 0, fPushY = 0;
		int nLooks = 0;
		for (int dy = -1; dy <= 1 && nLooks < nMaxLooks; ++dy)
		{
			for (int dx = -1; dx <= 1 && nLooks < nMaxLooks; ++dx)
			{
				const IntVec vOther = vTile + IntVec(dx, dy);
				if (vOther.x < 0 || vOther.x >= vSize.x || vOther.y < 0 || vOther.y >= vSize.y) continue;
				const int nTile = vOther.y * vSize.x + vOther.x;
				for (int b = m_aBucketStart[nTile]; b < m_aBucketStart[nTile + 1] && nLooks < nMaxLooks; ++b)
				{
					const int j = m_aBucketGuests[b];
					if (j == i || m_List.m_aLevel[j] != nLevel || IsAway(j)) continue;
					++nLooks;
					float ox = vPos.x - m_List.m_aPos[j].x, oy = vPos.y - m_List.m_aPos[j].y;
					float fDistance = std::sqrt(ox * ox + oy * oy);
					if (fDistance >= fRadius) continue;
					if (fDistance < 0.001f)
					{
						//at the same place: they go to opposite sides, by their index
						const float fAngle = (float)((i < j ? i : j) % 8) * 0.785f;
						ox = std::cos(fAngle) * (i < j ? 1.f : -1.f);
						oy = std::sin(fAngle) * (i < j ? 1.f : -1.f);
						fDistance = 1;
					}
					const float fStrength = (fRadius - (std::min)(fDistance, fRadius)) / fRadius;
					fPushX += ox / fDistance * fStrength;
					fPushY += oy / fDistance * fStrength;
				}
			}
		}
		if (fPushX == 0 && fPushY == 0) continue;
		const float fLength = std::sqrt(fPushX * fPushX + fPushY * fPushY);
		const float fScale = fPush * (std::min)(fLength, 1.f) / fLength;
		//a push that would take it over an edge is dropped on that axis, its own walking still can
		const float x = vPos.x + fPushX * fScale, y = vPos.y + fPushY * fScale;
		if ((int)std::floor(x) == vTile.x) vPos.x = x;
		if ((int)std::floor(y) == vTile.y) vPos.y = y;
	}
}

void CGuests::Update(float fFrame)
{
	if (fFrame <= 0)
	{
		//paused: they only have to be drawn
		CountFacilities();
		Show();
		return;
	}

	//new guests come at the exits
	m_fArrival += m_fArrivalRate * fFrame;
	if (m_fArrival >= 1)
	{
		const int nNew = (int)m_fArrival;
		m_fArrival -= nNew;
		Add(nNew);
	}
	CountCrowd();

	std::vector<size_t> aLeaving;
	const size_t nCount = m_List.GetCount();
	for (size_t i = 0; i < nCount; ++i)
	{
		m_List.m_aTimeInPark[i] += fFrame;
		UpdateNeeds(i, fFrame);
		const float fStep = (m_List.m_aState[i] == GuestState_Swimming ? g_fSwimSpeed : m_List.m_aMeal[i] ? g_fCarryingSpeed : g_fGuestSpeed) * fFrame;
		if (m_List.m_aSeated[i])
		{
			MoveSeated(i, fFrame);
			continue;
		}
		if (m_List.m_aWait[i] > 0)
		{
			m_List.m_aWait[i] -= fFrame;
			continue;
		}

		Vec& vPos = m_List.m_aPos[i];
		const Vec vTarget = m_List.m_aTarget[i];
		const float dx = vTarget.x - vPos.x, dy = vTarget.y - vPos.y;
		const float fDistance = std::sqrt(dx * dx + dy * dy);
		const IntVec vOldTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		if (fDistance <= fStep)
		{
			vPos = vTarget;
			m_List.m_aLevel[i] = m_List.m_aTargetLevel[i];
			const SWalkSurface* pSurface = GetSurface(i);
			if (pSurface && pSurface->m_fWashing > 0) m_List.m_aDirt[i] = (std::min)(m_List.m_aDirt[i], 1 - pSurface->m_fWashing); //standing there longer doesn't help
			if (!PickTarget(i)) aLeaving.push_back(i);
		}
		else
		{
			vPos = Vec(vPos.x + dx / fDistance * fStep, vPos.y + dy / fDistance * fStep);
			//over the edge it is on the surface of the target
			if (IntVec((int)std::floor(vPos.x), (int)std::floor(vPos.y)) != vOldTile) m_List.m_aLevel[i] = m_List.m_aTargetLevel[i];
		}
	}

	//from the back, so the ones moved to their places are not on the list any more
	for (auto it = aLeaving.rbegin(); it != aLeaving.rend(); ++it)
	{
		if (m_List.m_aEntered[*it]) m_Park.AddReview(m_List.m_aMood[*it]);
		m_List.Remove(*it);
	}
	if (!aLeaving.empty()) CountCrowd(); //the buckets have the old indices
	else CountFacilities();

	Separate(fFrame);
	Show();
}

void CGuests::Show()
{
	LoadLooks(); //there can be litter without guests
	const IntVec vSize = m_WalkMap.GetSize();
	//sorted by tiles: count them on each tile, the starts are the sums of the counts before, then they are put to their places
	const int nTiles = vSize.x * vSize.y;
	const size_t nCount = m_List.GetCount();
	std::vector<int>& aStart = m_Renderer.m_aGuestTileStart;
	aStart.assign(nTiles + 1, 0);
	std::vector<int> aTiles(nCount);
	for (size_t i = 0; i < nCount; ++i)
	{
		const Vec vPos = GetShownPos(i);
		const int x = (std::min)((std::max)((int)std::floor(vPos.x), 0), vSize.x - 1);
		const int y = (std::min)((std::max)((int)std::floor(vPos.y), 0), vSize.y - 1);
		aTiles[i] = y * vSize.x + x;
		if (!IsHidden(i)) ++aStart[aTiles[i] + 1];
	}
	const std::vector<SLitter>& aLitter = m_Park.GetLitter();
	for (const SLitter& Litter : aLitter)
	{
		const IntVec vTile = GetTile(Litter.m_vPos);
		++aStart[vTile.y * vSize.x + vTile.x + 1];
	}
	for (int n = 0; n < nTiles; ++n) aStart[n + 1] += aStart[n];

	std::vector<SGuestSprite>& aSprites = m_Renderer.m_aGuestSprites;
	aSprites.resize(aStart.back());
	std::vector<int> aNext(aStart.begin(), aStart.end() - 1);
	for (const SLitter& Litter : aLitter)
	{
		const IntVec vTile = GetTile(Litter.m_vPos);
		SGuestSprite Sprite;
		Sprite.m_fX = Litter.m_vPos.x - vTile.x;
		Sprite.m_fY = Litter.m_vPos.y - vTile.y;
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile, Litter.m_nLevel);
		Sprite.m_nHeight = (int)std::lround((pSurface ? pSurface->GetHeight(Sprite.m_fX, Sprite.m_fY) : Litter.m_nLevel) * 16);
		if (pSurface && pSurface->m_fWashing > 0) Sprite.m_nHeight -= g_nFootBathDepth;
		Sprite.m_nLook = (uint8_t)Litter.m_nLook;
		Sprite.m_bLitter = true;
		aSprites[aNext[vTile.y * vSize.x + vTile.x]++] = Sprite;
	}
	for (size_t i = 0; i < nCount; ++i)
	{
		if (IsHidden(i)) continue;
		const int nTile = aTiles[i];
		const Vec vPos = GetShownPos(i);
		const float u = vPos.x - (nTile % vSize.x), v = vPos.y - (nTile / vSize.x);
		const SWalkSurface* pSurface = m_WalkMap.FindSurface({ nTile % vSize.x, nTile / vSize.x }, m_List.m_aLevel[i]);

		SGuestSprite& Sprite = aSprites[aNext[nTile]++];
		Sprite.m_fX = u;
		Sprite.m_fY = v;
		Sprite.m_nHeight = GetShownHeight(i);
		EGuestPose ePose = m_List.m_aSwimwear[i] ? GuestPose_Swimwear : GuestPose_Clothes;
		if (m_List.m_aState[i] == GuestState_Sunbathing) ePose = GuestPose_Sunbathing;
		if (m_List.m_aSeated[i] && m_List.m_aSeatWay[i] >= 1 && m_List.m_aState[i] == GuestState_Eating) ePose = m_List.m_aSwimwear[i] ? GuestPose_SittingSwimwear : GuestPose_Sitting;
		if (pSurface && pSurface->m_bWater) ePose = GuestPose_Swimming;
		Sprite.m_nLook = (uint8_t)(ePose * g_nGuestPeople + m_List.m_aLook[i]);
		Sprite.m_nGuest = m_List.m_aID[i];
		Sprite.m_nItem = !m_List.m_aMeal[i] ? 0 : m_List.m_aMeal[i]->m_eType == EFacilityType::Food ? 1 : 2;
		if (!m_List.m_aMeal[i] && m_List.m_aTrash[i] && ePose != GuestPose_Swimming && ePose != GuestPose_Sunbathing) Sprite.m_nItem = 2 + m_List.m_aTrash[i];
		Sprite.m_bLitter = false;
		Sprite.m_bStaff = false; //the list is used again in every frame
	}
}

void CGuests::OnWalkMapChanged()
{
	//the trash on a removed path is gone too
	std::vector<SLitter>& aLitter = m_Park.GetLitter();
	aLitter.erase(std::remove_if(aLitter.begin(), aLitter.end(), [&](const SLitter& Litter)
	{
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(GetTile(Litter.m_vPos), Litter.m_nLevel);
		return !pSurface || pSurface->m_bWater;
	}), aLitter.end());

	//the guests whose road is gone go to an other one, the ones whose target is gone choose again
	std::vector<std::pair<IntVec, int>> aPlaces;
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		const Vec vPos = m_List.m_aPos[i];
		const IntVec vTile = { (int)std::floor(vPos.x), (int)std::floor(vPos.y) };
		const Vec vTarget = m_List.m_aTarget[i];
		const IntVec vTargetTile = { (int)std::floor(vTarget.x), (int)std::floor(vTarget.y) };
		const SWalkSurface* pSurface = m_WalkMap.FindSurface(vTile, m_List.m_aLevel[i]);
		if (!pSurface)
		{
			//to the tile next to it, like when a table was put here
			const int nLevel = m_List.m_aLevel[i];
			float fLeast = 2;
			IntVec vNearest;
			for (const IntVec& vDirection : g_aWalkDirections)
			{
				const SWalkSurface* pNext = m_WalkMap.FindSurface(vTile + vDirection, nLevel);
				const float fDistance = std::abs(vTile.x + vDirection.x + 0.5f - vPos.x) + std::abs(vTile.y + vDirection.y + 0.5f - vPos.y);
				if (!pNext || pNext->m_bWater || fDistance >= fLeast) continue;
				fLeast = fDistance;
				vNearest = vTile + vDirection;
			}
			if (fLeast >= 2 && aPlaces.empty())
			{
				aPlaces = m_WalkMap.GetPlaces();
				aPlaces.erase(std::remove_if(aPlaces.begin(), aPlaces.end(),
					[&](const std::pair<IntVec, int>& Place) { return m_WalkMap.FindSurface(Place.first, Place.second)->m_bWater; }), aPlaces.end());
			}
			if (fLeast >= 2 && aPlaces.empty()) break;
			std::pair<IntVec, int> Place(vNearest, nLevel);
			if (fLeast >= 2)
			{
				//or to the nearest one, like when a whole pool was removed
				auto GetWay = [&](const std::pair<IntVec, int>& Other)
				{
					const float dx = Other.first.x + 0.5f - vPos.x, dy = Other.first.y + 0.5f - vPos.y;
					return dx * dx + dy * dy + std::abs(Other.second - nLevel);
				};
				Place = *std::min_element(aPlaces.begin(), aPlaces.end(), [&](const std::pair<IntVec, int>& A, const std::pair<IntVec, int>& B) { return GetWay(A) < GetWay(B); });
			}
			std::uniform_real_distribution<float> Offset(0.2f, 0.8f);
			m_List.m_aPos[i] = Vec(Place.first.x + Offset(m_Random), Place.first.y + Offset(m_Random));
			m_List.m_aLevel[i] = (int16_t)Place.second;
			m_List.m_aTarget[i] = m_List.m_aPos[i];
			m_List.m_aTargetLevel[i] = (int16_t)Place.second;
			m_List.m_aDirection[i] = -1;
			if (m_List.m_aSeated[i])
			{
				//its path is gone, it looks for an other seat
				m_List.m_aSeated[i] = 0;
				m_List.m_aState[i] = GuestState_Stopped;
				m_List.m_aWait[i] = 0;
			}
			if (m_List.m_aState[i] == GuestState_Sunbathing || m_List.m_aState[i] == GuestState_Swimming)
			{
				m_List.m_aState[i] = GuestState_Stopped;
				m_List.m_aWait[i] = 0;
			}
		}
		else if (vTargetTile != vTile)
		{
			//the link it is walking over can be gone
			int nEdge = -1;
			for (int k = 0; k < 4; ++k)
			{
				if (vTile + g_aWalkDirections[k] == vTargetTile) nEdge = k;
			}
			if (nEdge == -1 || !(pSurface->HasLink(nEdge) || pSurface->HasWaterLink(nEdge)) || pSurface->m_aNextLevel[nEdge] != m_List.m_aTargetLevel[i])
			{
				m_List.m_aTarget[i] = vPos;
				m_List.m_aTargetLevel[i] = m_List.m_aLevel[i];
			}
		}
	}
}

int CGuests::FindGuest(uint32_t nID) const
{
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		if (m_List.m_aID[i] == nID) return (int)i;
	}
	return -1;
}

int CGuests::CountInPark() const
{
	return (int)std::count(m_List.m_aEntered.begin(), m_List.m_aEntered.end(), (uint8_t)1);
}

std::vector<std::pair<int, std::string>> CGuests::CountThoughts() const
{
	std::map<uint8_t, int> mCounts;
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		if (m_List.m_aEntered[i] && m_List.m_aThought[i] != GuestThought_None) ++mCounts[m_List.m_aThought[i]];
	}
	std::vector<std::pair<int, std::string>> aThoughts;
	for (const auto& Item : mCounts) aThoughts.push_back({ Item.second, GetThoughtText(Item.first) });
	std::stable_sort(aThoughts.begin(), aThoughts.end(), [](const std::pair<int, std::string>& A, const std::pair<int, std::string>& B) { return A.first > B.first; });
	return aThoughts;
}

bool CGuests::GetInfo(uint32_t nID, SGuestInfo& Info) const
{
	const int i = FindGuest(nID);
	if (i < 0) return false;
	const std::vector<SDestination>& aDestinations = m_WalkMap.GetDestinations();
	const int nDestination = m_List.m_aDestination[i];
	const std::string sDestination = nDestination >= 0 && nDestination < (int)aDestinations.size() ? aDestinations[nDestination].m_sName : std::string();
	Info.m_nID = nID;
	Info.m_vPos = GetShownPos(i);
	Info.m_nHeight = GetShownHeight(i);
	Info.m_fTimeInPark = m_List.m_aTimeInPark[i];
	Info.m_sThought = GetThoughtText(m_List.m_aThought[i]);
	Info.m_nMoney = m_List.m_aMoney[i];
	Info.m_nSpent = m_List.m_aSpent[i];
	Info.m_bSwimwear = m_List.m_aSwimwear[i] != 0;
	Info.m_bLeaving = m_List.m_aLeaving[i] != GuestLeaving_No;
	Info.m_fMood = m_List.m_aMood[i];
	Info.m_fHunger = m_List.m_aHunger[i];
	Info.m_fThirst = m_List.m_aThirst[i];
	Info.m_fToilet = m_List.m_aToilet[i];

	const std::string sEating = m_List.m_aMeal[i] && m_List.m_aMeal[i]->m_eType == EFacilityType::Drink ? "Drinking" : "Eating";
	switch (m_List.m_aState[i])
	{
	case GuestState_Eating: Info.m_sStatus = m_List.m_aMeal[i] ? sEating + " at " + sDestination : "At " + sDestination; break;
	case GuestState_Queueing: Info.m_sStatus = "Waiting at " + sDestination; break;
	case GuestState_Using: Info.m_sStatus = "At " + sDestination; break;
	case GuestState_Swimming: Info.m_sStatus = "Swimming"; break;
	case GuestState_Sunbathing: Info.m_sStatus = "Sunbathing"; break;
	default:
		if (Info.m_bLeaving) Info.m_sStatus = GetLeavingText(m_List.m_aLeaving[i]);
		else if (m_List.m_aGoal[i] == GuestGoal_EatFromHand) Info.m_sStatus = sEating;
		else if (nDestination < 0) Info.m_sStatus = "Wandering around";
		else Info.m_sStatus = "Walking to " + sDestination;
		break;
	}
	return true;
}

void CGuests::SetNeed(EFacilityType eType)
{
	std::vector<float>& aNeed = eType == EFacilityType::Food ? m_List.m_aHunger : eType == EFacilityType::Drink ? m_List.m_aThirst : m_List.m_aToilet;
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		aNeed[i] = (std::max)(aNeed[i], 0.8f);
		m_List.m_aRetry[i] = 0;
	}
}

void CGuests::SendHome(uint32_t nID)
{
	const int i = FindGuest(nID);
	if (i < 0) return;
	m_List.m_aLeaving[i] = GuestLeaving_SentHome;
	if (m_List.m_aFacility[i] != 0) return; //it goes when it is done there
	if (m_List.m_aState[i] == GuestState_Sunbathing) m_List.m_aState[i] = GuestState_Stopped;
	m_List.m_aWait[i] = 0;
	PickGoal(i);
}
