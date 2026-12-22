#pragma once
#include "SplashGame.h"
#include "Handy2D.h"
#include <array>
#include <algorithm>
#include <stdlib.h>
#include <random>
#include "Map/TiledMap.h"
#include "Assets/Asset.h"
#include "Gui/PoolWindow.h"
#include "Gui/PoolBuildWindow.h"
#include "Gui/GuestWindow.h"
#include "Gui/FacilityWindow.h"
#include "Gui/Toolbar.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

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
	CDataStore::GetInstance().LoadFile("assets/parkfence.json");
	CDataStore::GetInstance().LoadFile("assets/pipe.json");
	CDataStore::GetInstance().LoadFile("assets/intake.json");
	CDataStore::GetInstance().LoadFile("assets/pump.json");
	CDataStore::GetInstance().LoadFile("assets/heater.json");
	CDataStore::GetInstance().LoadFile("assets/filter.json");
	CDataStore::GetInstance().LoadFile("assets/path.json");
	CDataStore::GetInstance().LoadFile("assets/sundeck.json");
	CDataStore::GetInstance().LoadFile("assets/footbath.json");
	for (const char* sFacility : { "entrance", "changing", "toilet", "food", "drink", "shower" })
	{
		CDataStore::GetInstance().LoadFile(std::string("assets/") + sFacility + ".json");
	}
	CDataStore::GetInstance().LoadFile("assets/wooden.json");
	CDataStore::GetInstance().LoadFile("assets/concrete.json");
	CDataStore::GetInstance().LoadFile("assets/testpool.json");
	CDataStore::GetInstance().LoadFile("assets/grass.json");
	CDataStore::GetInstance().LoadFile("assets/sand.json");
	CDataStore::GetInstance().LoadFile("assets/selector.json");
	CDataStore::GetInstance().LoadFile("assets/cliff_dirt.json");

	SDLManager::SetClearColor(0, 0, 0, 1);
	
	CTexture::LoadTexture("resources/broken.png", "broken", true);
	CTexture::LoadTexture("resources/facilities/shower_water.png", "showerwater", true);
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

	m_pGui = new CGuiLayer(IntRect(0, 0, 1024, 512));
	SDLManager::Instance.AddLayer(m_pGui);

	m_pGui->GetRootElement()->AddChild(CToolbar::Create(m_pTiledMap));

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

void CSplashGame::OpenPoolBuildWindow()
{
	if (!m_pPoolBuildWindow)
	{
		//at the bottom of the screen, in the middle
		m_pPoolBuildWindow = CPoolBuildWindow::Create(m_pTiledMap);
		const IntVec vMaxPos = m_pGui->GetRect().GetSize() - m_pPoolBuildWindow->GetSize();
		m_pPoolBuildWindow->SetPosition({ (std::max)(0, vMaxPos.x / 2), (std::max)(0, vMaxPos.y - 20) });
	}
	if (!std::static_pointer_cast<CGuiWindow>(m_pPoolBuildWindow)->IsOpen()) m_pGui->GetRootElement()->AddChild(m_pPoolBuildWindow);
}

void CSplashGame::ClosePoolBuildWindow()
{
	if (m_pPoolBuildWindow && std::static_pointer_cast<CGuiWindow>(m_pPoolBuildWindow)->IsOpen()) std::static_pointer_cast<CGuiWindow>(m_pPoolBuildWindow)->Close();
}


void CSplashGame::OpenFacilityWindow(int nFacilityID)
{
	PGuiElement& pWindow = m_mFacilityWindows[nFacilityID];
	if (!pWindow)
	{
		//next to the mouse, but completely on the screen
		pWindow = CFacilityWindow::Create(m_pTiledMap, nFacilityID);
		const IntVec vMaxPos = m_pGui->GetRect().GetSize() - pWindow->GetSize();
		const IntVec vPos = Input::GetMousePos() + IntVec(20, 20);
		pWindow->SetPosition({ (std::max)(0, (std::min)(vPos.x, vMaxPos.x)), (std::max)(0, (std::min)(vPos.y, vMaxPos.y)) });
	}
	m_pGui->GetRootElement()->AddChild(pWindow);
}

void CSplashGame::DeleteFacilityWindow(int nFacilityID)
{
	auto it = m_mFacilityWindows.find(nFacilityID);
	if (it == m_mFacilityWindows.end()) return;
	it->second->Remove();
	m_mFacilityWindows.erase(it);
}

void CSplashGame::OpenGuestWindow(uint32_t nGuestID)
{
	//the closed ones are forgotten, there can be many guests
	for (auto it = m_mGuestWindows.begin(); it != m_mGuestWindows.end();)
	{
		if (std::static_pointer_cast<CGuiWindow>(it->second)->IsOpen()) ++it;
		else it = m_mGuestWindows.erase(it);
	}
	PGuiElement& pWindow = m_mGuestWindows[nGuestID];
	if (!pWindow)
	{
		//next to the mouse, but completely on the screen
		pWindow = CGuestWindow::Create(m_pTiledMap, nGuestID);
		const IntVec vMaxPos = m_pGui->GetRect().GetSize() - pWindow->GetSize();
		const IntVec vPos = Input::GetMousePos() + IntVec(20, 20);
		pWindow->SetPosition({ (std::max)(0, (std::min)(vPos.x, vMaxPos.x)), (std::max)(0, (std::min)(vPos.y, vMaxPos.y)) });
	}
	m_pGui->GetRootElement()->AddChild(pWindow);
}

void CSplashGame::DeletePoolWindow(int nPoolID)
{
	auto it = m_mPoolWindows.find(nPoolID);
	if (it == m_mPoolWindows.end()) return;
	it->second->Remove();
	m_mPoolWindows.erase(it);
}

namespace
{
	//The saves are in the user's own folder: %APPDATA%\SplashTycoon\saves. One save for now. The path is UTF-8
	std::string GetSavePath()
	{
		wchar_t* sAppData = nullptr;
		size_t nSize = 0;
		if (_wdupenv_s(&sAppData, &nSize, L"APPDATA") != 0 || !sAppData)
		{
			free(sAppData);
			return "saves/park.json"; //next to the game, if there is no such folder
		}
		const std::wstring sPath = std::wstring(sAppData) + L"\\SplashTycoon\\saves\\park.json";
		free(sAppData);
		const int nLength = WideCharToMultiByte(CP_UTF8, 0, sPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
		std::string sResult(nLength, '\0');
		WideCharToMultiByte(CP_UTF8, 0, sPath.c_str(), -1, &sResult[0], nLength, nullptr, nullptr);
		sResult.resize(nLength - 1);
		return sResult;
	}
}

void CSplashGame::SaveMap()
{
	std::string sError;
	const std::string sPath = GetSavePath();
	if (!m_pTiledMap->SaveToFile(sPath, sError))
	{
		SDL_Log("Saving failed: %s", sError.c_str());
		return;
	}
	SDL_Log("Saved to %s", sPath.c_str());
}

void CSplashGame::LoadMap()
{
	std::string sError;
	const std::string sPath = GetSavePath();
	if (!m_pTiledMap->LoadFromFile(sPath, sError))
	{
		SDL_Log("Loading failed: %s", sError.c_str());
		return;
	}
	if (!sError.empty()) SDL_Log("%s", sError.c_str());
	SDL_Log("Loaded %s", sPath.c_str());

	//the windows of the old pools, the IDs can be the same in the new map
	for (auto& Window : m_mPoolWindows)
	{
		Window.second->Remove();
	}
	m_mPoolWindows.clear();
	for (auto& Window : m_mFacilityWindows)
	{
		Window.second->Remove();
	}
	m_mFacilityWindows.clear();
	//the guests are new too
	for (auto& Window : m_mGuestWindows)
	{
		Window.second->Remove();
	}
	m_mGuestWindows.clear();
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

	if (Input::GetKey(KEY_F5).pressed) SaveMap();
	if (Input::GetKey(KEY_F9).pressed) LoadMap();
	if (Input::GetKey(KEY_F3).pressed) m_pTiledMap->CycleWalkView();
	if (Input::GetKey(KEY_KP_PLUS).pressed) m_pTiledMap->ChangeGameSpeed(1);
	if (Input::GetKey(KEY_KP_MINUS).pressed) m_pTiledMap->ChangeGameSpeed(-1);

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
