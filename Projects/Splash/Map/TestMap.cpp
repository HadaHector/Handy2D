#include "TiledMap.h"
#include "Handy2D.h"
#include <algorithm>
#include <cassert>
#include <climits>
#include <cmath>
#include <random>
#include "SplashGame.h"
#include "Assets/Asset.h"
#include "Assets/TileAsset.h"
#include "Assets/CliffAsset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/RoadAsset.h"
#include "Assets/PoolAsset.h"
#include "Assets/SupportAsset.h"

//The map to try things on, it is in the list of the levels and runs behind the main menu

void CTiledMap::InitTestMap()
{
	std::random_device r;
	std::default_random_engine e1(r());
	std::uniform_int_distribution<int> random_4(0, 3);

	IntVec vMapSize = { 48,48 };
	ClearMap(vMapSize);
	AddMissingTypes();
	m_Park.SetSeason(5, 9); //May to September
	m_Park.SetMoney(500000); //$5000 to start with
	SetEditing(true); //until everything is there

	for (int y = 0; y < vMapSize.y; ++y)
	{
		for (int x = 0; x < vMapSize.x; ++x)
		{
			STileData& Tile = GetTileData({ x,y });

			//a patch of sand around the hollow
			/*
			if (x >= 1 && x <= 7 && y >= 1 && y <= 7)
			{
				Tile.m_nTileType = 1;
			}
			*/

			int nHeight = 3;
			if (x <= 4 && x>=2 && y >= 2 && y<= 4)
			{
				Tile.m_nHeigth = 2;
				Tile.m_nWaterHeight = nHeight; //a lake in the hollow
				Tile.m_aHeights[0] = nHeight;
				Tile.m_aHeights[1] = nHeight;
				Tile.m_aHeights[2] = nHeight;
				Tile.m_aHeights[3] = nHeight;
			}
			else
			{
				Tile.m_nHeigth = nHeight;
				Tile.m_aHeights[0] = nHeight;
				Tile.m_aHeights[1] = nHeight;
				Tile.m_aHeights[2] = nHeight;
				Tile.m_aHeights[3] = nHeight;
			}
			

			if (x == 2)
			{
				if (y == 2)
				{
					Tile.m_aHeights[2] = 2;
					Tile.m_nHeigth = nHeight;
				}
				if (y == 3)
				{
					Tile.m_aHeights[1] = 2;
					Tile.m_aHeights[2] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[1] = 2;
					Tile.m_nHeigth = nHeight;
				}
			}
			if (x == 3)
			{
				if (y == 2)
				{
					Tile.m_aHeights[2] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 3)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[1] = 2;
					Tile.m_aHeights[2] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[1] = 2;
				}
			}
			if (x == 4)
			{
				if (y == 2)
				{
					Tile.m_aHeights[3] = 2;
					Tile.m_nHeigth = nHeight;
				}
				if (y == 3)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_aHeights[3] = 2;
				}
				if (y == 4)
				{
					Tile.m_aHeights[0] = 2;
					Tile.m_nHeigth = nHeight;
				}
			}

			
			/*
			if (random_4(e1) == 0)
			{
				std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
				pSprite->SetTexture(CTexture::GetTexture("resources/tree.png"));
				pSprite->SetSize({ 64,64 });
				m_Renderer.AddSprite({ x,y }, STileSpriteData::Object, { pSprite, 32 + nHeight * 16, random_4(e1) });
			}
			*/
			/*
			else if (random_4(e1) == 0)
			{
				std::vector<std::shared_ptr<CSprite>> aSprites;
				for (int i = 0; i < 4; ++i)
				{
					std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
					pSprite->SetTexture(CTexture::GetTexture(std::string("box") + std::to_string(i)));
					pSprite->SetSize({ 64,64 });
					aSprites.push_back(pSprite);
				}
				m_Renderer.AddSprite({ x,y }, STileSpriteData::Object, { aSprites, 32 + nHeight * 16, random_4(e1) });
			}

			if (random_4(e1) == 0)
			{
				std::vector<std::shared_ptr<CSprite>> aSprites;
				for (int i = 0; i < 4; ++i)
				{
					std::shared_ptr<CImageSprite> pSprite = std::make_shared<CImageSprite>();
					pSprite->SetTexture(CTexture::GetTexture(std::string("fence") + std::to_string(i)));
					pSprite->SetSize({ 64,48 });
					aSprites.push_back(pSprite);
				}
				int nSide = random_4(e1);
				m_Renderer.AddSprite({ x,y }, (STileSpriteData::ETileSpriteSlot) ((int)STileSpriteData::Side0 + nSide), { aSprites, 16 + nHeight * 16, nSide });
			}
			*/
		}
	}

	//more ground below everything, for the pipes
	const int nRaise = 3;
	for (STileData& Tile : m_aTiles)
	{
		Tile.m_nHeigth += nRaise;
		for (int& nHeight : Tile.m_aHeights) nHeight += nRaise;
		if (Tile.m_nWaterHeight > 0) Tile.m_nWaterHeight += nRaise;
	}

	for (int y = 0; y < vMapSize.y; ++y)
	{
		for (int x = 0; x < vMapSize.x; ++x)
		{
			UpdateTerrainSprites({ x,y });
		}
	}

	const int nGround = 3 + nRaise;
	m_nRoadLevel = nGround + 2;
	auto AddTestRoad = [this](IntVec vPos, int nHeight, int nSlope = -1, uint8_t nRoadType = 0)
	{
		SRoad Road;
		Road.m_nHeight = nHeight;
		Road.m_nSlope = nSlope;
		Road.m_nRoadType = nRoadType;
		AddRoad(Road, vPos);
	};
	auto AddPath = [&](IntVec vFrom, IntVec vTo)
	{
		for (int y = vFrom.y; y <= vTo.y; ++y)
		{
			for (int x = vFrom.x; x <= vTo.x; ++x) AddTestRoad({ x,y }, nGround);
		}
	};
	//a pool with a sunbathing area around it, X: shallow, O: deep, #: sunbathing
	struct STestPart { IntVec m_vTile; EPoolTool m_ePart; int m_nEdge; };
	auto AddTestPool = [&](IntVec vPos, const std::vector<std::string>& aPool, const std::vector<STestPart>& aParts = {})
	{
		CPool& Pool = CreatePool(0);
		for (int y = 0; y < (int)aPool.size(); ++y)
		{
			for (int x = 0; x < (int)aPool[y].size(); ++x)
			{
				const IntVec vTile = vPos + IntVec(x, y);
				if (aPool[y][x] == '#') AddTestRoad(vTile, nGround, -1, 1);
				else if (aPool[y][x] != '.') AddPoolTile(Pool, vTile, aPool[y][x] == 'O' ? 1 : 0);
			}
		}
		for (const STestPart& Part : aParts) AddPoolPart(Part.m_vTile, nGround, Part.m_ePart, Part.m_nEdge);
		Pool.FillAtOnce(GetPoolCapacity(Pool));
	};

	//the small pool with an island and some corners
	AddTestPool({ 8,9 }, {
		"##########",
		"##########",
		"##XXXOOO##",
		"##XXXOOO##",
		"##XX.XOO##",
		"##XXXX..##",
		"####X#####",
		"##########"
	});
	//the large one
	AddTestPool({ 27,8 }, {
		"##############",
		"####.#.##.####",
		"##XXXXXXXXXX##",
		"##XXXXXXXXXX##",
		"##XXOOOOOOXX##",
		"##XXOOOOOOXX##",
		"##XXOOOOOOXX##",
		"##XXXXXXXXXX##",
		"##XXXXXXXXXX##",
		"##############",
		"##############"
	}, { { { 30,16 }, EPoolTool::Stairs, 2 }, { { 29,13 }, EPoolTool::Ladder, 3 }, { { 38,13 }, EPoolTool::Ladder, 1 } });

	//its foot-washing pools, at a ladder and the stairs
	AddTestRoad({ 28,13 }, nGround, -1, 2);
	AddTestRoad({ 30,17 }, nGround, -1, 2);

	//The wide main streets, one from the south and one from the west. They are narrow at the entrances
	AddPath({ 23,40 }, { 23,vMapSize.y - 1 });
	AddPath({ 23,10 }, { 24,39 });
	AddPath({ 0,24 }, { 6,24 });
	AddPath({ 7,24 }, { 40,25 });
	//to the pools
	AddPath({ 18,13 }, { 22,14 });
	AddPath({ 12,17 }, { 13,23 });
	AddPath({ 25,13 }, { 26,14 });
	AddPath({ 33,19 }, { 34,23 });

	//a road in the shape of an 8, it crosses itself with a bridge
	{
		const IntVec vFrom = { 28,30 }, vMiddle = { 33,35 }, vTo = { 38,40 };

		//everything on the ground: the two loops, and the way under the bridge
		for (int i = 0; i <= 5; ++i)
		{
			AddTestRoad(vFrom + IntVec(i, 0), nGround);
			AddTestRoad(vFrom + IntVec(0, i), nGround);
			AddTestRoad(vTo - IntVec(i, 0), nGround);
			AddTestRoad(vTo - IntVec(0, i), nGround);
		}
		AddPath({ vMiddle.x,vFrom.y }, { vMiddle.x,vTo.y });

		//the bridge: three levels up, three flat tiles, and down again
		for (int i = 0; i < 3; ++i)
		{
			AddTestRoad({ vFrom.x + 1 + i,vMiddle.y }, nGround + i, 1);
			AddTestRoad({ vMiddle.x - 1 + i,vMiddle.y }, nGround + 3);
			AddTestRoad({ vTo.x - 1 - i,vMiddle.y }, nGround + i, 3);
		}

		//to the main streets
		AddPath({ 25,vMiddle.y }, { 27,vMiddle.y });
		AddPath({ vMiddle.x,26 }, { vMiddle.x,29 });
	}

	//what the guests need, next to the streets. The tables stand on a path
	for (const IntVec& vTable : { IntVec(27,26), IntVec(29,26), IntVec(16,23), IntVec(22,30) }) AddTestRoad(vTable, nGround);
	{
		struct SPlace { const char* m_sAsset; IntVec m_vTile; int m_nSide; }; //the side of the door
		const SPlace aPlaces[] = {
			{ "entrance",{ 23,43 } },{ "entrance",{ 3,24 } },
			{ "changing",{ 19,12 },2 },{ "changing",{ 20,15 },0 },{ "changing",{ 25,15 },0 },{ "changing",{ 25,12 },2 },{ "changing",{ 32,20 },1 },
			{ "toilet",{ 21,12 },2 },{ "toilet",{ 35,21 },3 },{ "toilet",{ 15,26 },0 },{ "toilet",{ 25,29 },3 },
			{ "food",{ 28,26 },0 },{ "food",{ 17,23 },2 },{ "food",{ 22,31 },1 },
			{ "drink",{ 25,20 },3 },{ "drink",{ 30,26 },0 },{ "drink",{ 11,20 },1 },{ "drink",{ 22,18 },1 },
			{ "shower",{ 26,15 } },{ "shower",{ 35,19 } },
			{ "table",{ 27,26 } },{ "table",{ 29,26 } },{ "table",{ 16,23 } },{ "table",{ 22,30 } },
			{ "bench",{ 19,24 } },{ "bench",{ 24,32 } },{ "bench",{ 26,25 } },
			{ "trashcan",{ 21,25 } },{ "trashcan",{ 28,24 } }
		};
		for (const SPlace& Place : aPlaces)
		{
			CreateObject(CDataStore::GetInstance().Get<CAsset>(Place.m_sAsset), Place.m_vTile, Place.m_nSide);
		}
	}

	//The land of the park, up to the two entrances. One corner is missing
	std::vector<IntVec> aLand;
	for (int y = 6; y <= 42; ++y)
	{
		for (int x = 4; x <= 43; ++x)
		{
			if (x < 41 || y < 28) aLand.push_back({ x,y });
		}
	}
	SetOwned(aLand, true);

	//The water comes in from the north. The pump of the small pool is on its island, the large pool has only places for a pump, a heater and a filter
	CreateObject(CDataStore::GetInstance().Get<CAsset>("intake"), { 18,5 });
	CreateObject(CDataStore::GetInstance().Get<CAsset>("pump"), { 12,13 });
	CreateObject(CDataStore::GetInstance().Get<CAsset>("heater"), { 14,14 });
	CreateObject(CDataStore::GetInstance().Get<CAsset>("filter"), { 15,14 });
	BuildPipes({ { 18,5 }, nGround - 1 }, { { 12,13 }, nGround - 1 });
	SetEditing(false);

	m_Renderer.LookAt({ { 25,22 } }, nGround);
	SetGuestRate(1);
	m_WalkMap.MarkAllChanged();
}
