#pragma once
#include "WalkMap.h"
#include <random>

class CTiledMapRenderer;
class CPark;
struct SFacility;
struct SFacilityInfo;
struct SSavedGuest;
enum class EFacilityType;

//The guests, in arrays: one element for each guest in every array. 
struct SGuestList
{
	std::vector<Vec> m_aPos; //on the map, in tiles: tile x,y is from x to x+1
	std::vector<Vec> m_aTarget; //where it walks now, on its tile or the next one
	std::vector<int16_t> m_aLevel; //the surface it is on, on the tile of m_aPos
	std::vector<int16_t> m_aTargetLevel; //the surface of the target
	std::vector<int8_t> m_aDirection; //the edge it went over last, it likes to go on that way. -1: none
	std::vector<float> m_aWait; //seconds it still stands there
	std::vector<uint8_t> m_aLook; //which person
	std::vector<int16_t> m_aDestination; //where it goes, an index into CWalkMap::GetDestinations(). -1: it just walks around
	std::vector<uint8_t> m_aSlack; //how many steps it can still go out of the shortest way, on the way to its destination
	std::vector<float> m_aLane; //how far right of the middle of the tiles it likes to walk, in tiles
	std::vector<uint32_t> m_aID; //stays the same while it is in the park, the index doesn't. 0 is no guest
	std::vector<float> m_aTimeInPark; //seconds of the game
	std::vector<uint8_t> m_aState; //EGuestState, what it does now

	//what it wants
	std::vector<uint8_t> m_aGoal; //EGuestGoal
	std::vector<float> m_aGoalTime; //seconds until it has enough of walking around or swimming
	std::vector<int8_t> m_aTries; //the tiles it still goes on to on the sunbathing area, how often it tried to get into a full facility, or 1 while it swims
	std::vector<uint8_t> m_aPlans; //how many times it still wants to swim or lie in the sun before it goes home
	std::vector<uint8_t> m_aLeaving; //EGuestLeaving, why it goes home
	std::vector<uint8_t> m_aEntered; //1: it paid at the entrance
	std::vector<uint8_t> m_aSwimwear; //1: it changed its clothes
	std::vector<uint8_t> m_aSwamLast; //1: it swam since it was in the sun
	std::vector<int> m_aFacility; //the ID of the facility it uses now, 0: none

	//its food or drink, from the stall until it finished it
	std::vector<const SFacilityInfo*> m_aMeal; //of the stall it is from, nullptr: none
	std::vector<float> m_aMealTime; //seconds it still eats
	std::vector<uint8_t> m_aTrash; //what remained of it in its hand: EGuestTrash
	std::vector<float> m_aTrashTime; //seconds until it drops it
	//A sitting guest stays on the path for everything else, it is only shown on its seat
	std::vector<uint8_t> m_aSeated; //1: it sits or stands under a shower, or goes between the path and its place
	std::vector<Vec> m_aSeat; //on the map, in tiles
	std::vector<float> m_aSeatWay; //0: on the path, 1: at its place

	//from 0 to 1
	std::vector<float> m_aHunger, m_aThirst, m_aToilet;
	std::vector<float> m_aDirt; //what it brings into the water, 1 if it didn't wash
	std::vector<float> m_aMood; //1 is the best
	std::vector<float> m_aRetry; //seconds until it looks again for something it didn't find
	std::vector<uint8_t> m_aThought; //EGuestThought, the last one

	std::vector<int> m_aMoney; //in cents
	std::vector<int> m_aSpent;
	std::vector<float> m_aGenerosity; //it pays this many times the fair price
	std::vector<float> m_aColdLimit; //it doesn't swim in colder water, in Celsius
	std::vector<std::vector<int>> m_aTriedPools; //the IDs of the ones it swam in
	std::vector<float> m_aLikedTemperature; //of the water, it goes to such a pool more often
	std::vector<float> m_aDirtLimit; //it doesn't go into dirtier water, 0-1

	size_t GetCount() const { return m_aPos.size(); }
	void Clear();
	void Add(Vec vPos, int nLevel, uint8_t nLook, uint32_t nID);
	void Remove(size_t nGuest); //the last one is moved to its place
};

enum EGuestState : uint8_t
{
	GuestState_Walking, //to its destination
	GuestState_Wandering, //without a destination
	GuestState_Stopped, //for a moment, on the way
	GuestState_Queueing, //the facility is full
	GuestState_Using, //a facility
	GuestState_Swimming,
	GuestState_Sunbathing,
	GuestState_Eating //on a seat
};

enum EGuestTrash : uint8_t
{
	GuestTrash_None,
	GuestTrash_Food,
	GuestTrash_Drink
};

enum EGuestGoal : uint8_t
{
	GuestGoal_None, //it has to choose one
	GuestGoal_Enter, //pay at an entrance
	GuestGoal_Toilet,
	GuestGoal_Drink,
	GuestGoal_Eat,
	GuestGoal_Sit, //with its meal
	GuestGoal_ThrowAway, //its trash, into a trash can
	GuestGoal_EatFromHand, //there was no free seat near
	GuestGoal_ChangeToSwim,
	GuestGoal_Shower, //before swimming
	GuestGoal_ChangeBack, //before it goes home
	GuestGoal_Swim,
	GuestGoal_Sunbathe,
	GuestGoal_Stroll,
	GuestGoal_Leave
};

enum EGuestLeaving : uint8_t
{
	GuestLeaving_No,
	GuestLeaving_Done,
	GuestLeaving_NoMoney,
	GuestLeaving_Unhappy,
	GuestLeaving_NotInside, //the entrance is too expensive, or there is no way to one
	GuestLeaving_SentHome
};

enum EGuestThought : uint8_t
{
	GuestThought_None,
	GuestThought_NoToilet,
	GuestThought_NoDrink,
	GuestThought_NoFood,
	GuestThought_NoChangingRoom,
	GuestThought_NoPool,
	GuestThought_TooCold,
	GuestThought_TooDirty,
	GuestThought_DirtyPoolNear,
	GuestThought_NoSunArea,
	GuestThought_TooExpensive,
	GuestThought_EntranceTooExpensive,
	GuestThought_TooFull,
	GuestThought_NoLadder,
	GuestThought_CrowdedPool,
	GuestThought_NoSeat,
	GuestThought_Litter,
	GuestThought_NoMoney,
	GuestThought_GoodSwim,
	GuestThought_BusyPool, //neither good nor bad
	GuestThought_SamePools,
	GuestThought_GoodSun,
	GuestThought_GoodFood,
	GuestThought_GoodDrink,
	GuestThought_Pretty
};

//What a window shows of a guest
struct SGuestInfo
{
	uint32_t m_nID = 0;
	Vec m_vPos; //on the map, in tiles
	int m_nHeight = 0; //of its feet, in pixels
	std::string m_sStatus;
	std::string m_sThought;
	float m_fTimeInPark = 0;
	int m_nMoney = 0, m_nSpent = 0; //in cents
	bool m_bSwimwear = false;
	bool m_bLeaving = false;
	float m_fMood = 0, m_fHunger = 0, m_fThirst = 0, m_fToilet = 0; //from 0 to 1
};

//The guests: they come at the exits of the map, pay at an entrance, and do what they want and need in the park until they go home.
//They find their way by the distance fields. Each frame it moves them and fills the renderer's guest lists.
class CGuests
{
public:
	CGuests(const CWalkMap& WalkMap, CTiledMapRenderer& Renderer, CPark& Park) : m_WalkMap(WalkMap), m_Renderer(Renderer), m_Park(Park) {}

	void Add(int nCount); //at random exits with a way to an entrance, if there are any. The walk map has to be up to date
	void Clear() { m_List.Clear(); }
	size_t GetCount() const { return m_List.GetCount(); }
	std::vector<SSavedGuest> GetSaved() const;
	void Restore(const std::vector<SSavedGuest>& aGuests); //after loading, the walk map and the facilities have to be ready
	void SetArrivalRate(float fPerSecond) { m_fArrivalRate = fPerSecond; } //new guests come at the exits
	bool GetInfo(uint32_t nID, SGuestInfo& Info) const; //false: it is not in the park (any more)
	int CountInPark() const; //the ones that paid at the entrance
	std::vector<std::pair<int, std::string>> CountThoughts() const; //of the ones in the park, the most common is the first
	std::vector<std::pair<int, int>> CountPoolGuests() const; //the ones who swim, and the ones who are on their way to a pool, by the index of its destination
	std::vector<double> CountSwimmers() const; //in the pools, by the index of their destination. Each counts as much as it is dirty
	void SetNeed(EFacilityType eType); //for testing: everyone in the park needs food, a drink or a toilet now
	void SendHome(uint32_t nID); //it goes to the nearest exit now
	void OnWalkMapChanged(); //the ones whose road is gone go to an other one, the ones whose next tile is gone choose again
	void Update(float fFrame); //fFrame: the seconds of the game in this frame, 0: paused
private:
	//what it wants
	void PickGoal(size_t nGuest); //what it does next, and where it goes for that
	bool PickNeed(size_t nGuest); //the toilet, food and drinks. false: it doesn't need anything, or can't get it
	void PickPlan(size_t nGuest); //swimming, sunbathing, or walking around
	void Leave(size_t nGuest, EGuestLeaving eReason);
	void GoTo(size_t nGuest, EGuestGoal eGoal, int nDestination);
	enum class ESearch { Found, None, TooExpensive, NoMoney };
	ESearch FindFacility(size_t nGuest, EFacilityType eType, int& nDestination); //a near one that isn't too full, for a price it pays
	int FindNearest(size_t nGuest, EDestinationType eType, double fMinTemperature = -100, double fMaxDirt = 1) const; //-1: there is no way to any. The temperature and dirt are for the pools
	int FindPool(size_t nGuest); //One that is warm and clean enough for it, -1: none. By chance: more often a near one, one with the temperature it likes, one it has not tried yet, and one that is not full
	int FindShower(size_t nGuest, int nPool) const; //one on the way to this destination, or not far from it. -1: none
	uint16_t GetDistance(size_t nGuest, int nDestination) const; //in steps, 0xFFFF: no way
	int GetPriceFor(size_t nGuest, const SFacility& Facility) const; //changing back is free
	void ChangeMood(size_t nGuest, float fChange);
	void Think(size_t nGuest, EGuestThought eThought, float fMoodChange);
	void UpdateNeeds(size_t nGuest, float fFrame);

	void PickSeat(size_t nGuest); //a free table near, or a bench, or it eats from its hand
	void Sit(size_t nGuest, SFacility& Seat);
	void MoveSeated(size_t nGuest, float fFrame); //to its seat or under the shower, what it does there, and back to the path
	void FinishMeal(size_t nGuest);
	int FindTrashCan(size_t nGuest, int nMaxSteps) const; //the nearest one, -1: none
	void DropTrash(size_t nGuest); //on the ground
	int GetShownHeight(size_t nGuest) const; //of its feet at that place, in pixels
	Vec GetShownPos(size_t nGuest) const; //where it is drawn

	//what it does at its destination
	void EnterFacility(size_t nGuest);
	void FinishFacility(size_t nGuest);
	void Swim(size_t nGuest); //it is in the water
	void Sunbathe(size_t nGuest); //it is on the sunbathing area

	bool PickTarget(size_t nGuest); //false: it left the map
	void LookAtPools(size_t nGuest); //it can notice a dirty one while it walks by
	void LookAround(size_t nGuest); //it can notice that the place is pretty
	void LookAtLitter(size_t nGuest); //it can notice the trash on the ground
	bool IsPoolNear(size_t nGuest, int nPoolID) const;
	bool ArePoolsSame() const; //there are more open pools, all with the same kind of water
	void Step(size_t nGuest, int nEdge); //to the next tile over this edge
	void CountCrowd(); //m_aSurfaceCrowd, and the guests by tiles
	void Separate(float fFrame); //pushes the ones that are too close apart
	void Show(); //puts them into the renderer's lists
	void LoadLooks();
	static int GetPeopleCount(); //the different looks
	bool IsHidden(size_t nGuest) const { return m_aHidden[nGuest] != 0; } //it is in a building
	bool IsAway(size_t nGuest) const { return IsHidden(nGuest) || m_List.m_aSeated[nGuest]; } //it isn't in the way of the others
	void CountFacilities(); //the guests in each, and m_aHidden

	int FindGuest(uint32_t nID) const; //its index, -1: none
	const SWalkSurface* GetSurface(size_t nGuest) const; //the one it is on
	float Random(float fFrom, float fTo) { return std::uniform_real_distribution<float>(fFrom, fTo)(m_Random); }
	int RandomInt(int nFrom, int nTo) { return std::uniform_int_distribution<int>(nFrom, nTo)(m_Random); } //both can come

	const CWalkMap& m_WalkMap;
	CTiledMapRenderer& m_Renderer;
	CPark& m_Park;
	SGuestList m_List;
	float m_fArrivalRate = 0; //guests per second
	float m_fArrival = 0; //when it gets to 1, a guest comes
	uint32_t m_nNextID = 1;
	std::vector<uint16_t> m_aSurfaceCrowd; //by surface index: the guests on it and the ones going there, counted every frame
	std::vector<int> m_aBucketStart, m_aBucketGuests; //the guests of tile i are m_aBucketGuests[m_aBucketStart[i]] to [m_aBucketStart[i+1]], made every frame
	std::vector<uint16_t> m_aLitterCount; //by tiles, made every frame
	std::vector<uint8_t> m_aHidden; //by guest, made every frame
	std::mt19937 m_Random{ std::random_device{}() };
};
