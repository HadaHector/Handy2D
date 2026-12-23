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
#include "Gui/MainMenu.h"
#include "Gui/MenuWindow.h"
#include "Gui/DebugWindow.h"
#include "Gui/ListWindow.h"
#include "IO/GameFiles.h"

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
	for (const char* sFacility : { "entrance", "changing", "toilet", "food", "drink", "shower", "table", "bench", "trashcan" })
	{
		CDataStore::GetInstance().LoadFile(std::string("assets/") + sFacility + ".json");
	}
	CDataStore::GetInstance().LoadFile("assets/wooden.json");
	CDataStore::GetInstance().LoadFile("assets/concrete.json");
	CDataStore::GetInstance().LoadFile("assets/testpool.json");
	CDataStore::GetInstance().LoadFile("assets/grass.json");
	CDataStore::GetInstance().LoadFile("assets/sand.json");
	CDataStore::GetInstance().LoadFile("assets/selector.json");
	for (int i = 0; i < 4; ++i) CTexture::LoadTexture("resources/selector_door/" + std::to_string(i) + ".png", "selector_door" + std::to_string(i), true);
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

	m_pGui = new CGuiLayer(IntRect(0, 0, 1024, 512));
	SDLManager::Instance.AddLayer(m_pGui);

	if (m_bStartTestMap) StartLevel("");
	else OpenMainMenu();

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
	const char* g_sQuickSave = "Quick save";
	const char* g_sTestMap = "Test park";
	const int g_nMenuGuests = 60; //in the park behind the main menu
	const int g_nLeastSize = 24, g_nLargestSize = 96, g_nSizeStep = 8; //of a new level, in tiles
}

void CSplashGame::CloseWindows()
{
	//the IDs can be the same in the new map
	for (auto& Window : m_mPoolWindows) Window.second->Remove();
	m_mPoolWindows.clear();
	for (auto& Window : m_mFacilityWindows) Window.second->Remove();
	m_mFacilityWindows.clear();
	for (auto& Window : m_mGuestWindows) Window.second->Remove();
	m_mGuestWindows.clear();
}

void CSplashGame::StartState(EGameState eState)
{
	m_eState = eState;
	m_pTiledMap->SetLevelEditor(eState == EGameState::Editor); //puts the tool away too, that can open the window of a pool
	m_pTiledMap->ResetGameSpeed();
	if (m_pTiledMap->IsUnderground()) m_pTiledMap->ToggleUnderground();

	CloseWindows();
	m_pPoolBuildWindow.reset();
	m_pMenuWindow.reset();
	const std::vector<PGuiElement> aElements = m_pGui->GetRootElement()->GetChildren();
	for (const PGuiElement& pElement : aElements) pElement->Remove();
	if (eState == EGameState::Menu) m_pGui->GetRootElement()->AddChild(CMainMenu::Create());
	else m_pGui->GetRootElement()->AddChild(CToolbar::Create(m_pTiledMap));
}

void CSplashGame::OpenMenuWindow(const PGuiWindow& pWindow)
{
	if (IsMenuWindowOpen()) m_pMenuWindow->Close();
	m_pMenuWindow = pWindow;
	const IntVec vPos = (m_pGui->GetRect().GetSize() - pWindow->GetSize()) / 2;
	pWindow->SetPosition({ (std::max)(0, vPos.x), (std::max)(0, vPos.y) });
	m_pGui->GetRootElement()->AddChild(pWindow);
}

void CSplashGame::ToggleDebugWindow()
{
	if (m_pDebugWindow && m_pDebugWindow->IsOpen())
	{
		m_pDebugWindow->Close();
		return;
	}
	if (!m_pDebugWindow)
	{
		//in the lower right corner
		m_pDebugWindow = CDebugWindow::Create(m_pTiledMap);
		const IntVec vPos = m_pGui->GetRect().GetSize() - m_pDebugWindow->GetSize() - IntVec(10, 10);
		m_pDebugWindow->SetPosition({ (std::max)(0, vPos.x), (std::max)(0, vPos.y) });
	}
	m_pGui->GetRootElement()->AddChild(m_pDebugWindow);
}

bool CSplashGame::IsMenuWindowOpen() const
{
	return m_pMenuWindow && m_pMenuWindow->IsOpen();
}

bool CSplashGame::CanMoveCamera() const
{
	return m_eState != EGameState::Menu && !m_pGui->HasFocus();
}

void CSplashGame::ShowError(const std::string& sTitle, const std::string& sError)
{
	SDL_Log("%s: %s", sTitle.c_str(), sError.c_str());
	OpenMenuWindow(CMenuWindow::Create(sTitle, { sError }, { { "OK", nullptr } }, 560));
}

void CSplashGame::AskDemolish(const std::string& sName, int nPrice, const std::string& sNote, const std::function<bool()>& Demolish)
{
	const std::string sTitle = "Demolish";
	if (!m_pTiledMap->CanPay(nPrice))
	{
		OpenMenuWindow(CMenuWindow::Create(sTitle, { "Demolishing " + sName + " costs $" + std::to_string(nPrice) + ".", "You don't have enough money." }, { { "OK", nullptr } }, 300));
		return;
	}
	std::vector<std::string> aLines = { "Do you want to demolish " + sName + "?" };
	if (!sNote.empty()) aLines.push_back(sNote);
	if (!m_pTiledMap->IsEditing()) aLines.push_back("It costs $" + std::to_string(nPrice) + ".");
	OpenMenuWindow(CMenuWindow::Create(sTitle, aLines, { { "Demolish", [Demolish]() { Demolish(); } }, { "Cancel", nullptr } }, 300));
}

void CSplashGame::AskDemolishPool(int nPoolID)
{
	const CPool* pPool = m_pTiledMap->GetPool(nPoolID);
	if (!pPool) return;
	AskDemolish(pPool->GetName(), m_pTiledMap->GetPoolDemolishPrice(nPoolID), m_pTiledMap->HasPoolThings(nPoolID) ? "Everything that belongs to it goes too." : "",
		[this, nPoolID]() { return m_pTiledMap->DemolishPool(nPoolID); });
}

void CSplashGame::AskDemolishFacility(int nFacilityID)
{
	const SFacility* pFacility = m_pTiledMap->GetPark().GetFacility(nFacilityID);
	if (!pFacility) return;
	AskDemolish(pFacility->m_sName, m_pTiledMap->GetFacilityDemolishPrice(nFacilityID), "", [this, nFacilityID]() { return m_pTiledMap->DemolishFacility(nFacilityID); });
}

void CSplashGame::OpenMainMenu()
{
	m_pTiledMap->SetInteractionMode(EInteraction_Select);
	m_pTiledMap->InitTestMap();
	m_pTiledMap->AddGuests(g_nMenuGuests);
	StartState(EGameState::Menu);
}

void CSplashGame::OpenLevelList()
{
	CListWindow::SSettings Settings;
	Settings.m_sTitle = "Start new park";
	for (const GameFiles::SFile& File : GameFiles::FindLevels()) Settings.m_aItems.push_back({ File.m_sName, "", File.m_sName });
	Settings.m_aItems.push_back({ g_sTestMap, "", "" });
	Settings.m_sAction = "Start";
	Settings.m_OnAction = [this](const std::string& sName) { StartLevel(sName); };
	OpenMenuWindow(CListWindow::Create(Settings));
}

void CSplashGame::OpenEditorList()
{
	CListWindow::SSettings Settings;
	Settings.m_sTitle = "Scenario editor";
	for (const GameFiles::SFile& File : GameFiles::FindLevels()) Settings.m_aItems.push_back({ File.m_sName, File.m_sDate, File.m_sName });
	Settings.m_sEmpty = "There are no levels yet";
	Settings.m_sAction = "Edit";
	Settings.m_OnAction = [this](const std::string& sName) { EditLevel(sName); };
	Settings.m_sExtra = "New level";
	Settings.m_OnExtra = [this]() { OpenNewLevelWindow(); };
	OpenMenuWindow(CListWindow::Create(Settings));
}

void CSplashGame::OpenLoadWindow()
{
	CListWindow::SSettings Settings;
	Settings.m_sTitle = "Load park";
	for (const GameFiles::SFile& File : GameFiles::FindSaves()) Settings.m_aItems.push_back({ File.m_sName, File.m_sDate, File.m_sName });
	Settings.m_sEmpty = "There are no saved parks";
	Settings.m_sAction = "Load";
	Settings.m_OnAction = [this](const std::string& sName)
	{
		if (!LoadPark(sName)) return;
		m_sSaveName = sName == g_sQuickSave ? "" : sName;
		m_pTiledMap->LookAtPark();
	};
	OpenMenuWindow(CListWindow::Create(Settings));
}

void CSplashGame::OpenSaveWindow()
{
	const bool bLevel = m_eState == EGameState::Editor;
	const std::string& sLevel = m_pTiledMap->GetLevelName();
	CListWindow::SSettings Settings;
	Settings.m_sTitle = bLevel ? "Save level" : "Save park";
	for (const GameFiles::SFile& File : bLevel ? GameFiles::FindLevels() : GameFiles::FindSaves()) Settings.m_aItems.push_back({ File.m_sName, File.m_sDate, File.m_sName });
	Settings.m_sEmpty = bLevel ? "There are no levels yet" : "There are no saved parks";
	Settings.m_sAction = "Save";
	Settings.m_bNameInput = true;
	Settings.m_sName = bLevel ? m_sEditedLevel : !m_sSaveName.empty() ? m_sSaveName : sLevel.empty() ? g_sTestMap : sLevel;
	Settings.m_OnAction = [this, bLevel](const std::string& sName)
	{
		if (bLevel) SaveLevel(sName, true);
		else SavePark(sName, true);
	};
	OpenMenuWindow(CListWindow::Create(Settings));
}

void CSplashGame::OpenGameMenu()
{
	if (IsMenuWindowOpen())
	{
		m_pMenuWindow->Close();
		return;
	}
	const bool bLevel = m_eState == EGameState::Editor;
	auto AskFirst = [this, bLevel](const std::string& sTitle, const std::function<void()>& Action)
	{
		return [this, bLevel, sTitle, Action]()
		{
			OpenMenuWindow(CMenuWindow::Create(sTitle, { bLevel ? "Changes that aren't saved will be lost." : "What happened since the last save will be lost." }, { { sTitle, Action }, { "Cancel", nullptr } }, 300));
		};
	};
	std::vector<CMenuWindow::SOption> aOptions;
	aOptions.push_back({ bLevel ? "Save level" : "Save park", [this]() { OpenSaveWindow(); } });
	if (!bLevel) aOptions.push_back({ "Load park", [this]() { OpenLoadWindow(); } });
	aOptions.push_back({ "Main menu", AskFirst("Main menu", [this]() { OpenMainMenu(); }) });
	aOptions.push_back({ "Exit", AskFirst("Exit", [this]() { Quit(); }) });
	OpenMenuWindow(CMenuWindow::Create(bLevel ? "Scenario editor" : "Game", {}, aOptions));
}

void CSplashGame::OpenLevelSettings()
{
	CTiledMap* pMap = m_pTiledMap;
	auto GetMonthText = [](int nMonth)
	{
		static const char* s_aMonths[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
		return std::string(s_aMonths[(nMonth + 11) % 12]);
	};
	auto Step = [](int nMonth, int nChange) { return (nMonth - 1 + nChange + 12) % 12 + 1; };
	const std::vector<CSettingsWindow::SRow> aRows = {
		{ "Money at the start", [pMap]() { return FormatMoney(pMap->GetPark().GetMoney()); }, [pMap](int nChange)
		{
			const long long nMoney = pMap->GetPark().GetMoney();
			const long long nStep = nMoney + nChange < 2000000 ? 50000 : 500000; //$500, or $5000 from $20000
			pMap->GetPark().SetMoney((std::max)(0LL, nMoney + nChange * nStep));
		} },
		{ "First month of the season", [pMap, GetMonthText]() { return GetMonthText(pMap->GetPark().GetCalendar().GetFirstMonth()); }, [pMap, Step](int nChange)
		{
			const CCalendar& Calendar = pMap->GetPark().GetCalendar();
			pMap->GetPark().SetSeason(Step(Calendar.GetFirstMonth(), nChange), Calendar.GetLastMonth());
		} },
		{ "Last month of the season", [pMap, GetMonthText]() { return GetMonthText(pMap->GetPark().GetCalendar().GetLastMonth()); }, [pMap, Step](int nChange)
		{
			const CCalendar& Calendar = pMap->GetPark().GetCalendar();
			pMap->GetPark().SetSeason(Calendar.GetFirstMonth(), Step(Calendar.GetLastMonth(), nChange));
		} },
		{ "Possible guests in a month", [pMap]() { return std::to_string((int)(pMap->GetGuestRate() * CCalendar::s_nMonthLength + 0.5)); }, [pMap](int nChange)
		{
			const int nStep = 60;
			const int nGuests = (int)(pMap->GetGuestRate() * CCalendar::s_nMonthLength + 0.5) + nChange * nStep;
			pMap->SetGuestRate((std::max)(nStep, nGuests) / (double)CCalendar::s_nMonthLength);
		} }
	};
	OpenMenuWindow(CSettingsWindow::Create("Level settings", aRows));
}

void CSplashGame::OpenNewLevelWindow()
{
	auto SizeRow = [this](const std::string& sName, int IntVec::*pSide)
	{
		return CSettingsWindow::SRow{ sName, [this, pSide]() { return std::to_string(m_vNewLevelSize.*pSide) + " tiles"; }, [this, pSide](int nChange)
		{
			m_vNewLevelSize.*pSide = (std::min)((std::max)(m_vNewLevelSize.*pSide + nChange * g_nSizeStep, g_nLeastSize), g_nLargestSize);
		} };
	};
	OpenMenuWindow(CSettingsWindow::Create("New level", { SizeRow("Width of the map", &IntVec::x), SizeRow("Length of the map", &IntVec::y) }, "Create", [this]()
	{
		m_pTiledMap->SetInteractionMode(EInteraction_Select);
		m_pTiledMap->InitNewLevel(m_vNewLevelSize);
		m_pTiledMap->LookAtPark();
		m_sEditedLevel.clear();
		StartState(EGameState::Editor);
	}));
}

void CSplashGame::StartLevel(const std::string& sName)
{
	m_pTiledMap->SetInteractionMode(EInteraction_Select);
	if (sName.empty())
	{
		m_pTiledMap->InitTestMap();
	}
	else
	{
		std::string sError;
		if (!m_pTiledMap->LoadFromFile(GameFiles::GetLevelPath(sName), sError))
		{
			ShowError("The level can't be loaded", sError);
			return;
		}
		if (!sError.empty()) SDL_Log("%s", sError.c_str());
		m_pTiledMap->SetLevelName(sName);
		m_pTiledMap->LookAtPark();
	}
	m_sSaveName.clear();
	StartState(EGameState::Park);
}

void CSplashGame::EditLevel(const std::string& sName)
{
	m_pTiledMap->SetInteractionMode(EInteraction_Select);
	std::string sError;
	if (!m_pTiledMap->LoadFromFile(GameFiles::GetLevelPath(sName), sError))
	{
		ShowError("The level can't be loaded", sError);
		return;
	}
	m_pTiledMap->LookAtPark();
	m_sEditedLevel = sName;
	StartState(EGameState::Editor);
	if (!sError.empty()) ShowError("The level isn't complete", sError);
}

bool CSplashGame::LoadPark(const std::string& sName)
{
	m_pTiledMap->SetInteractionMode(EInteraction_Select);
	std::string sError;
	if (!m_pTiledMap->LoadFromFile(GameFiles::GetSavePath(sName), sError))
	{
		ShowError("The park can't be loaded", sError);
		return false;
	}
	if (!sError.empty()) SDL_Log("%s", sError.c_str());
	StartState(EGameState::Park);
	return true;
}

void CSplashGame::SavePark(const std::string& sName, bool bAsk)
{
	const std::string sPath = GameFiles::GetSavePath(sName);
	if (bAsk && GameFiles::Exists(sPath))
	{
		OpenMenuWindow(CMenuWindow::Create("Save park", { "There is a saved park with this name:", sName }, { { "Replace it", [this, sName]() { SavePark(sName, false); } }, { "Cancel", [this]() { OpenSaveWindow(); } } }, 300));
		return;
	}
	std::string sError;
	if (!m_pTiledMap->SaveToFile(sPath, sError)) ShowError("The park can't be saved", sError);
	else if (sName != g_sQuickSave) m_sSaveName = sName;
}

void CSplashGame::SaveLevel(const std::string& sName, bool bAsk)
{
	const std::string sPath = GameFiles::GetLevelPath(sName);
	if (bAsk && GameFiles::Exists(sPath))
	{
		OpenMenuWindow(CMenuWindow::Create("Save level", { "There is a level with this name:", sName }, { { "Replace it", [this, sName]() { SaveLevel(sName, false); } }, { "Cancel", [this]() { OpenSaveWindow(); } } }, 300));
		return;
	}
	std::string sError;
	if (!m_pTiledMap->SaveToFile(sPath, sError)) ShowError("The level can't be saved", sError);
	else m_sEditedLevel = sName;
}

void CSplashGame::QuickSave()
{
	if (m_eState == EGameState::Park) SavePark(g_sQuickSave, false);
	else if (!m_sEditedLevel.empty()) SaveLevel(m_sEditedLevel, false);
	else OpenSaveWindow();
}

void CSplashGame::QuickLoad()
{
	if (m_eState == EGameState::Park) LoadPark(g_sQuickSave); //the camera stays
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

	//these can ask for something later too
	const std::vector<std::function<void()>> aActions = std::move(m_aLater);
	m_aLater.clear();
	for (const std::function<void()>& Action : aActions) Action();

	if (m_eState != EGameState::Menu && !m_pGui->HasFocus())
	{
		if (Input::GetKey(KEY_F5).pressed) QuickSave();
		if (Input::GetKey(KEY_F9).pressed) QuickLoad();
		if (Input::GetKey(KEY_F2).pressed && m_eState == EGameState::Park) ToggleDebugWindow();
		if (Input::GetKey(KEY_R).pressed) m_pTiledMap->TurnBuilding();
		if (Input::GetKey(KEY_F3).pressed) m_pTiledMap->CycleWalkView();
		if (Input::GetKey(KEY_KP_PLUS).pressed) m_pTiledMap->ChangeGameSpeed(1);
		if (Input::GetKey(KEY_KP_MINUS).pressed) m_pTiledMap->ChangeGameSpeed(-1);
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
	return m_eState == EGameState::Menu || m_pGui->IsCursorAboveElement();
}
