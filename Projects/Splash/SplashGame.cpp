#pragma once
#include "SplashGame.h"
#include "Handy2D.h"
#include <array>
#include <algorithm>
#include <stdlib.h>
#include <random>
#include "Map/TiledMapRenderer.h"
#include "Assets/Asset.h"
#include "Assets/EdgeAsset.h"
#include "Gui/PoolWindow.h"

const double PI = 3.141592653589793238463;

namespace {
	std::random_device r;
	std::default_random_engine e1(r());
	std::uniform_int_distribution<int> random_4(0, 3);
}








CSplashGame* CSplashGame::m_pInstance;

bool CSplashGame::Load()
{
	Time::target_fps = 120;

	CDataStore::GetInstance().LoadFile("assets/tree.json");
	CDataStore::GetInstance().LoadFile("assets/bush.json");
	CDataStore::GetInstance().LoadFile("assets/fence.json");
	CDataStore::GetInstance().LoadFile("assets/path.json");
	CDataStore::GetInstance().LoadFile("assets/testpool.json");
	CDataStore::GetInstance().LoadFile("assets/grass.json");
	CDataStore::GetInstance().LoadFile("assets/sand.json");
	CDataStore::GetInstance().LoadFile("assets/selector.json");
	CDataStore::GetInstance().LoadFile("assets/cliff_dirt.json");

	SDLManager::SetClearColor(0, 0, 0, 1);
	
	CTexture::LoadTexture("resources/box0.png", "box0");
	CTexture::LoadTexture("resources/box1.png", "box1");
	CTexture::LoadTexture("resources/box2.png", "box2");
	CTexture::LoadTexture("resources/box3.png", "box3");
	CTexture::LoadTexture("resources/fence0.png", "fence0");
	CTexture::LoadTexture("resources/fence1.png", "fence1");
	CTexture::LoadTexture("resources/fence2.png", "fence2");
	CTexture::LoadTexture("resources/fence3.png", "fence3");

	for (int i = 0; i < 4; ++i)
	{
		const std::string sName = "selector_quarter" + std::to_string(i);
		CTexture::LoadTexture("resources/" + sName + ".png", sName, true);

		//the corners have 9 shapes: both edges can go down, level or up (0-2), see CTiledMap::UpdateSelector
		for (int nShape = 0; nShape < 9; ++nShape)
		{
			const std::string sCorner = std::to_string(i) + "_" + std::to_string(nShape / 3) + std::to_string(nShape % 3);
			CTexture::LoadTexture("resources/selector_corner/" + sCorner + ".png", "selector_corner" + sCorner, true);
		}

		for (const char* sShape : { "_level", "_leftup", "_rightup" })
		{
			const std::string sEdge = std::to_string(i) + sShape;
			CTexture::LoadTexture("resources/selector_edge/" + sEdge + ".png", "selector_edge" + sEdge, true);
		}
	}

	for (const char* sWater : { "full", "half0", "half1", "half2", "half3" })
	{
		CTexture::LoadTexture(std::string("resources/water/") + sWater + ".png", std::string("water_") + sWater, true);
	}

	/*
	for (int i = 1; i <= 19; ++i)
	{
		std::ostringstream stringStream;
		stringStream << std::setfill('0') << std::setw(4) << i;
		std::string copyOfStr = stringStream.str();
		CTexture::LoadTexture("resources/tiles/" + copyOfStr + ".png", copyOfStr);
	}
	*/
	root = std::make_shared<CGameObject>();

	m_pTiledMap = new CTiledMap();
	SDLManager::Instance.AddLayer(&m_pTiledMap->m_Renderer);
	m_pTiledMap->m_Renderer.SetCamera({ 0,0 }, 0);

	m_pTiledMap->InitTestMap();
	m_pTiledMap->SetObjectToBuild(CDataStore::GetInstance().Get<CAsset>("tree"));

	m_pGui = new CGuiLayer(IntRect(0, 0, 1024, 512));
	SDLManager::Instance.AddLayer(m_pGui);

	{
		std::shared_ptr<CGuiImage> pTerrainUpButton = PNEW(CGuiImage);
		pTerrainUpButton->SetImage("resources/gui/terrain_move_up.png");
		pTerrainUpButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetInteractionMode(EInteraction_TerrainUp);
			Event.m_bPropagation = false;
		});
		pTerrainUpButton->SetSize({ 32,32 });
		pTerrainUpButton->SetPosition({ 0,0 });
		m_pGui->GetRootElement()->AddChild(pTerrainUpButton);
	}

	{
		std::shared_ptr<CGuiImage> pTerrainDownButton = PNEW(CGuiImage);
		pTerrainDownButton->SetImage("resources/gui/terrain_move_down.png");
		pTerrainDownButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetInteractionMode(EInteraction_TerrainDown);
			Event.m_bPropagation = false;
		});
		pTerrainDownButton->SetSize({ 32,32 });
		pTerrainDownButton->SetPosition({ 32,0 });
		m_pGui->GetRootElement()->AddChild(pTerrainDownButton);
	}

	{
		std::shared_ptr<CGuiImage> pTreeButton = PNEW(CGuiImage);
		pTreeButton->SetImage("resources/gui/build_tree.png");
		pTreeButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetObjectToBuild(CDataStore::GetInstance().Get<CAsset>("tree"));
			m_pTiledMap->SetInteractionMode(EInteraction_ObjectBuild);
			Event.m_bPropagation = false;
		});
		pTreeButton->SetSize({ 32,32 });
		pTreeButton->SetPosition({ 64,0 });
		m_pGui->GetRootElement()->AddChild(pTreeButton);
	}

	{
		std::shared_ptr<CGuiImage> pBushButton = PNEW(CGuiImage);
		pBushButton->SetImage("resources/gui/build_bush.png");
		pBushButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetObjectToBuild(CDataStore::GetInstance().Get<CAsset>("bush"));
			m_pTiledMap->SetInteractionMode(EInteraction_ObjectBuild);
			Event.m_bPropagation = false;
		});
		pBushButton->SetSize({ 32,32 });
		pBushButton->SetPosition({ 96,0 });
		m_pGui->GetRootElement()->AddChild(pBushButton);
	}

	{
		std::shared_ptr<CGuiImage> pWaterUpButton = PNEW(CGuiImage);
		pWaterUpButton->SetImage("resources/gui/water_move_up.png");
		pWaterUpButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetInteractionMode(EInteraction_WaterUp);
			Event.m_bPropagation = false;
		});
		pWaterUpButton->SetSize({ 32,32 });
		pWaterUpButton->SetPosition({ 128,0 });
		m_pGui->GetRootElement()->AddChild(pWaterUpButton);
	}

	{
		std::shared_ptr<CGuiImage> pWaterDownButton = PNEW(CGuiImage);
		pWaterDownButton->SetImage("resources/gui/water_move_down.png");
		pWaterDownButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetInteractionMode(EInteraction_WaterDown);
			Event.m_bPropagation = false;
		});
		pWaterDownButton->SetSize({ 32,32 });
		pWaterDownButton->SetPosition({ 160,0 });
		m_pGui->GetRootElement()->AddChild(pWaterDownButton);
	}

	{
		std::shared_ptr<CGuiImage> pRailingButton = PNEW(CGuiImage);
		pRailingButton->SetImage("resources/gui/build_railing.png");
		pRailingButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetEdgeToBuild(CDataStore::GetInstance().Get<CEdgeAsset>("fence"));
			m_pTiledMap->SetInteractionMode(EInteraction_EdgeBuild);
			Event.m_bPropagation = false;
		});
		pRailingButton->SetSize({ 32,32 });
		pRailingButton->SetPosition({ 192,0 });
		m_pGui->GetRootElement()->AddChild(pRailingButton);
	}

	{
		std::shared_ptr<CGuiImage> pRoadButton = PNEW(CGuiImage);
		pRoadButton->SetImage("resources/gui/build_road.png");
		pRoadButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetRoadToBuild(0);
			m_pTiledMap->SetInteractionMode(EInteraction_RoadBuild);
			Event.m_bPropagation = false;
		});
		pRoadButton->SetSize({ 32,32 });
		pRoadButton->SetPosition({ 224,0 });
		m_pGui->GetRootElement()->AddChild(pRoadButton);
	}

	{
		std::shared_ptr<CGuiImage> pPoolButton = PNEW(CGuiImage);
		pPoolButton->SetImage("resources/gui/build_pool.png");
		pPoolButton->AddClickEventListener([&](SClickEvent& Event) {
			m_pTiledMap->SetPoolToBuild(0);
			m_pTiledMap->SetInteractionMode(EInteraction_PoolBuild);
			Event.m_bPropagation = false;
		});
		pPoolButton->SetSize({ 32,32 });
		pPoolButton->SetPosition({ 256,0 });
		m_pGui->GetRootElement()->AddChild(pPoolButton);
	}

	return true;
}

void CSplashGame::OpenPoolWindow(int nPoolID)
{
	PGuiElement& pWindow = m_mPoolWindows[nPoolID];
	if (!pWindow)
	{
		//next to the mouse, but completely on the screen
		pWindow = CPoolWindow::Create(m_pTiledMap, nPoolID);
		const IntVec vMaxPos = m_pGui->GetRect().GetSize() - pWindow->GetSize();
		const IntVec vPos = Input::GetMousePos() + IntVec(20, 20);
		pWindow->SetPosition({ (std::max)(0, (std::min)(vPos.x, vMaxPos.x)), (std::max)(0, (std::min)(vPos.y, vMaxPos.y)) });
	}
	m_pGui->GetRootElement()->AddChild(pWindow);
}


void CSplashGame::Resize()
{
	IntVec vWinSize = SDLManager::GetSize();
	m_pGui->SetRect(IntRect(0, 0, vWinSize.x, vWinSize.y));
	m_pTiledMap->m_Renderer.SetRect(IntRect(0, 0, vWinSize.x, vWinSize.y));
	//pMenuBg->SetSize(vWinSize);
	m_bResized = false;
}

void CSplashGame::Update()
{
	root->UpdateInternal(Vec(0, 0));

	if (m_bResized)
	{
		Resize();
	}

	m_pTiledMap->Update();

	UpdateGui();
	//pFPS->SetText("fps:" + std::to_string(Time::fps) + " sprites:" + std::to_string(SDLManager::drawnum));
}

void CSplashGame::UpdateGui()
{

}

void CSplashGame::OnResize()
{
	m_bResized = true;
}

bool CSplashGame::IsCursorAboveGui() const
{
	return m_pGui->IsCursorAboveElement();
}
