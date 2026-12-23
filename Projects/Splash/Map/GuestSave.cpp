#include "GuestSave.h"
#include "Park.h"
#include "TiledMap.h"
#include "Assets/Asset.h"
#include <algorithm>

//Saving and loading the guests: they go on with what they did

std::vector<SSavedGuest> CGuests::GetSaved() const
{
	std::vector<SSavedGuest> aResult;
	for (size_t i = 0; i < m_List.GetCount(); ++i)
	{
		SSavedGuest Saved;
		Saved.m_nID = (int)m_List.m_aID[i];
		Saved.m_nLook = m_List.m_aLook[i];
		Saved.m_fX = m_List.m_aPos[i].x;
		Saved.m_fY = m_List.m_aPos[i].y;
		Saved.m_nLevel = m_List.m_aLevel[i];
		Saved.m_fTargetX = m_List.m_aTarget[i].x;
		Saved.m_fTargetY = m_List.m_aTarget[i].y;
		Saved.m_nTargetLevel = m_List.m_aTargetLevel[i];
		Saved.m_eState = (EGuestState)m_List.m_aState[i];
		Saved.m_eGoal = (EGuestGoal)m_List.m_aGoal[i];
		Saved.m_eLeaving = (EGuestLeaving)m_List.m_aLeaving[i];
		Saved.m_eThought = (EGuestThought)m_List.m_aThought[i];
		Saved.m_eTrash = (EGuestTrash)m_List.m_aTrash[i];
		Saved.m_fSeatX = m_List.m_aSeat[i].x;
		Saved.m_fSeatY = m_List.m_aSeat[i].y;
		Saved.m_aTriedPools = m_List.m_aTriedPools[i];
		for (const auto& Item : CDataStore::GetInstance().GetAll<CAsset>())
		{
			if (m_List.m_aMeal[i] == &Item.second.GetFacility()) Saved.m_sMeal = Item.first;
		}

		const int nDestination = m_List.m_aDestination[i];
		if (nDestination >= 0 && nDestination < (int)m_WalkMap.GetDestinations().size())
		{
			const SDestination& Destination = m_WalkMap.GetDestinations()[nDestination];
			Saved.m_eDestination = Destination.m_eType;
			if (Destination.m_eType == EDestinationType::Pool) Saved.m_nDestinationPool = Destination.m_nObjectID;
			const SFacility* pFacility = Destination.m_eType == EDestinationType::Facility ? m_Park.GetFacility(Destination.m_nObjectID) : nullptr;
			if (pFacility)
			{
				Saved.m_nDestinationX = pFacility->m_vTile.x;
				Saved.m_nDestinationY = pFacility->m_vTile.y;
				Saved.m_bUsing = m_List.m_aFacility[i] == pFacility->m_nID;
			}
		}

		Saved.m_fTimeInPark = m_List.m_aTimeInPark[i];
		Saved.m_fWait = m_List.m_aWait[i];
		Saved.m_fGoalTime = m_List.m_aGoalTime[i];
		Saved.m_nTries = m_List.m_aTries[i];
		Saved.m_nPlans = m_List.m_aPlans[i];
		Saved.m_bEntered = m_List.m_aEntered[i] != 0;
		Saved.m_bSwimwear = m_List.m_aSwimwear[i] != 0;
		Saved.m_bSwamLast = m_List.m_aSwamLast[i] != 0;
		Saved.m_fMealTime = m_List.m_aMealTime[i];
		Saved.m_fTrashTime = m_List.m_aTrashTime[i];
		Saved.m_bSeated = m_List.m_aSeated[i] != 0;
		Saved.m_fSeatWay = m_List.m_aSeatWay[i];
		Saved.m_fHunger = m_List.m_aHunger[i];
		Saved.m_fThirst = m_List.m_aThirst[i];
		Saved.m_fToilet = m_List.m_aToilet[i];
		Saved.m_fDirt = m_List.m_aDirt[i];
		Saved.m_fMood = m_List.m_aMood[i];
		Saved.m_fRetry = m_List.m_aRetry[i];
		Saved.m_nMoney = m_List.m_aMoney[i];
		Saved.m_nSpent = m_List.m_aSpent[i];
		Saved.m_fGenerosity = m_List.m_aGenerosity[i];
		Saved.m_fColdLimit = m_List.m_aColdLimit[i];
		Saved.m_fLikedTemperature = m_List.m_aLikedTemperature[i];
		Saved.m_fDirtLimit = m_List.m_aDirtLimit[i];
		Saved.m_nDirection = m_List.m_aDirection[i];
		Saved.m_nSlack = m_List.m_aSlack[i];
		Saved.m_fLane = m_List.m_aLane[i];
		aResult.push_back(Saved);
	}
	return aResult;
}

void CGuests::Restore(const std::vector<SSavedGuest>& aGuests)
{
	LoadLooks();
	const std::vector<SDestination>& aDestinations = m_WalkMap.GetDestinations();
	for (const SSavedGuest& Saved : aGuests)
	{
		if (Saved.m_nID <= 0 || FindGuest(Saved.m_nID) >= 0) continue;
		m_List.Add(Vec((float)Saved.m_fX, (float)Saved.m_fY), Saved.m_nLevel, (uint8_t)(std::max)(0, (std::min)(Saved.m_nLook, GetPeopleCount() - 1)), Saved.m_nID);
		const size_t i = m_List.GetCount() - 1;
		m_nNextID = (std::max)(m_nNextID, (uint32_t)Saved.m_nID + 1);
		m_List.m_aTarget[i] = Vec((float)Saved.m_fTargetX, (float)Saved.m_fTargetY);
		m_List.m_aTargetLevel[i] = (int16_t)Saved.m_nTargetLevel;
		m_List.m_aState[i] = Saved.m_eState;
		m_List.m_aGoal[i] = Saved.m_eGoal;
		m_List.m_aLeaving[i] = Saved.m_eLeaving;
		m_List.m_aThought[i] = Saved.m_eThought;
		m_List.m_aTrash[i] = Saved.m_eTrash;
		m_List.m_aSeat[i] = Vec((float)Saved.m_fSeatX, (float)Saved.m_fSeatY);
		m_List.m_aTriedPools[i] = Saved.m_aTriedPools;
		const CAsset* pStall = Saved.m_sMeal.empty() ? nullptr : CDataStore::GetInstance().Get<CAsset>(Saved.m_sMeal);
		m_List.m_aMeal[i] = pStall ? &pStall->GetFacility() : nullptr;
		m_List.m_aTimeInPark[i] = (float)Saved.m_fTimeInPark;
		m_List.m_aWait[i] = (float)Saved.m_fWait;
		m_List.m_aGoalTime[i] = (float)Saved.m_fGoalTime;
		m_List.m_aTries[i] = (int8_t)Saved.m_nTries;
		m_List.m_aPlans[i] = (uint8_t)Saved.m_nPlans;
		m_List.m_aEntered[i] = Saved.m_bEntered ? 1 : 0;
		m_List.m_aSwimwear[i] = Saved.m_bSwimwear ? 1 : 0;
		m_List.m_aSwamLast[i] = Saved.m_bSwamLast ? 1 : 0;
		m_List.m_aMealTime[i] = (float)Saved.m_fMealTime;
		m_List.m_aTrashTime[i] = (float)Saved.m_fTrashTime;
		m_List.m_aSeated[i] = Saved.m_bSeated ? 1 : 0;
		m_List.m_aSeatWay[i] = (float)Saved.m_fSeatWay;
		m_List.m_aHunger[i] = (float)Saved.m_fHunger;
		m_List.m_aThirst[i] = (float)Saved.m_fThirst;
		m_List.m_aToilet[i] = (float)Saved.m_fToilet;
		m_List.m_aDirt[i] = (float)Saved.m_fDirt;
		m_List.m_aMood[i] = (float)Saved.m_fMood;
		m_List.m_aRetry[i] = (float)Saved.m_fRetry;
		m_List.m_aMoney[i] = Saved.m_nMoney;
		m_List.m_aSpent[i] = Saved.m_nSpent;
		m_List.m_aGenerosity[i] = (float)Saved.m_fGenerosity;
		m_List.m_aColdLimit[i] = (float)Saved.m_fColdLimit;
		m_List.m_aLikedTemperature[i] = (float)Saved.m_fLikedTemperature;
		m_List.m_aDirtLimit[i] = (float)Saved.m_fDirtLimit;
		m_List.m_aDirection[i] = (int8_t)Saved.m_nDirection;
		m_List.m_aSlack[i] = (uint8_t)Saved.m_nSlack;
		m_List.m_aLane[i] = (float)Saved.m_fLane;

		const SFacility* pFacility = Saved.m_eDestination == EDestinationType::Facility ? m_Park.FindFacilityAt({ Saved.m_nDestinationX, Saved.m_nDestinationY }) : nullptr;
		const int nObjectID = pFacility ? pFacility->m_nID : Saved.m_nDestinationPool;
		int nDestination = -1;
		for (int n = 0; n < (int)aDestinations.size() && Saved.m_eDestination != EDestinationType::Unused; ++n)
		{
			if (aDestinations[n].m_eType != Saved.m_eDestination) continue;
			const bool bObject = Saved.m_eDestination == EDestinationType::Facility || Saved.m_eDestination == EDestinationType::Pool;
			if (!bObject || aDestinations[n].m_nObjectID == nObjectID) nDestination = n;
		}
		m_List.m_aDestination[i] = (int16_t)nDestination;
		if (Saved.m_bUsing && pFacility) m_List.m_aFacility[i] = pFacility->m_nID;
		if (Saved.m_eDestination != EDestinationType::Unused && nDestination < 0)
		{
			//that isn't there any more, it chooses again
			m_List.m_aGoal[i] = GuestGoal_None;
			m_List.m_aState[i] = GuestState_Stopped;
			m_List.m_aSeated[i] = 0;
			m_List.m_aWait[i] = 0;
		}
	}
	OnWalkMapChanged(); //if the map isn't the same any more
}
