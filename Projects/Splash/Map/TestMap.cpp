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

//The map to try things on, until there are real levels

void CTiledMap::InitTestMap()
{
	std::random_device r;
	std::default_random_engine e1(r());
	std::uniform_int_distribution<int> random_4(0, 3);

	IntVec vMapSize = { 20,20 };
	SetSize(vMapSize);
	m_aTileTypes = { TDataLink<CTileAsset>("grass"), TDataLink<CTileAsset>("sand") };
	m_aRoadTypes = { TDataLink<CRoadAsset>("path") };
	m_aSupportTypes = { TDataLink<CSupportAsset>("wooden"), TDataLink<CSupportAsset>("concrete") };
	m_aPoolTypes = { TDataLink<CPoolAsset>("testpool") };
	m_CliffType.SetName("dirt");
	m_SelectorType.SetName("selector");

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

	for (int y = 0; y < vMapSize.y; ++y)
	{
		for (int x = 0; x < vMapSize.x; ++x)
		{
			UpdateTerrainSprites({ x,y });
		}
	}

	//a pool with an island and some corners, X: shallow, O: deep
	{
		const std::vector<std::string> aPool = {
			"XXXOOO",
			"XXXOOO",
			"XX.XOO",
			"XXXX..",
			"..X..."
		};
		CPool& Pool = CreatePool(0);
		for (int y = 0; y < (int)aPool.size(); ++y)
		{
			for (int x = 0; x < (int)aPool[y].size(); ++x)
			{
				if (aPool[y][x] != '.') AddPoolTile(Pool, { x + 6, y + 1 }, aPool[y][x] == 'O' ? 1 : 0);
			}
		}
		Pool.FillAtOnce(GetPoolCapacity(Pool));
	}

	//a road in the shape of an 8, it crosses itself with a bridge
	{
		const int nGround = 3;
		const int nFrom = 6, nMiddle = 11, nTo = 16;

		auto AddTestRoad = [this](IntVec vPos, int nHeight, int nSlope = -1)
		{
			SRoad Road;
			Road.m_nHeight = nHeight;
			Road.m_nSlope = nSlope;
			AddRoad(Road, vPos);
		};

		//everything on the ground: the two loops, and the way under the bridge
		for (int i = nFrom; i <= nMiddle; ++i)
		{
			AddTestRoad({ i,nFrom }, nGround);
			AddTestRoad({ nFrom,i }, nGround);
		}
		for (int i = nMiddle; i <= nTo; ++i)
		{
			AddTestRoad({ i,nTo }, nGround);
			AddTestRoad({ nTo,i }, nGround);
		}
		for (int y = nFrom; y <= nTo; ++y)
		{
			AddTestRoad({ nMiddle,y }, nGround);
		}

		//the bridge: three levels up, three flat tiles, and down again
		for (int i = 0; i < 3; ++i)
		{
			AddTestRoad({ nFrom + 1 + i,nMiddle }, nGround + i, 1);
			AddTestRoad({ nMiddle - 1 + i,nMiddle }, nGround + 3);
			AddTestRoad({ nTo - 1 - i,nMiddle }, nGround + i, 3);
		}

		//two ways out of the map: from the left side of the upper loop, and down from the lower loop
		for (int x = 0; x < nFrom; ++x) AddTestRoad({ x,nMiddle }, nGround);
		for (int y = nTo + 1; y < vMapSize.y; ++y) AddTestRoad({ nTo,y }, nGround);

		//places for the guests to go to: two corners, and the top of the bridge
		AddDestination({ { { nFrom,nFrom }, nGround } });
		AddDestination({ { { nTo,nTo }, nGround } });
		AddDestination({ { { nMiddle,nMiddle }, nGround + 3 } });
	}
	

	
	SetGuestArrivalRate(1);
}
