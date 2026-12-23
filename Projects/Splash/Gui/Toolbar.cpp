#include "Toolbar.h"
#include "RoadWindow.h"
#include "TerrainWindow.h"
#include "MoneyWindow.h"
#include "StaffWindow.h"
#include "ParkWindow.h"
#include "PipeWindow.h"
#include "SplashGame.h"
#include "Map/TiledMap.h"
#include "Assets/Asset.h"
#include "Assets/EdgeAsset.h"
#include "Assets/RoadAsset.h"
#include "Assets/PoolAsset.h"
#include "Assets/PipeAsset.h"

namespace
{
	const int g_nButtonSize = 36;
	const int g_nMargin = 4;
	const int g_nGap = 2;
	const std::string g_sIcons = "resources/gui/icons/";

	//the name of an option with the price of what it builds, like Snack bar - $250
	template <class T>
	std::string WithPrice(const std::string& sName, const std::string& sAsset)
	{
		const T* pAsset = CDataStore::GetInstance().Get<T>(sAsset);
		return pAsset ? sName + " - $" + std::to_string(pAsset->GetBuildPrice()) : sName;
	}
}

PToolbar CToolbar::Create(CTiledMap* pMap)
{
	PToolbar pToolbar = PNEW(CToolbar);
	pToolbar->SetImage("resources/gui/window.png", 4);
	pToolbar->m_nNextX = g_nMargin;

	auto Mode = [pMap](EInteractionMode eMode) { return [pMap, eMode]() { pMap->SetInteractionMode(eMode); }; };
	auto Paint = [pMap](uint8_t nTileType) { return [pMap, nTileType]() {
		pMap->SetGroundToPaint(nTileType);
		pMap->SetInteractionMode(EInteraction_GroundPaint);
	}; };
	auto Land = [pMap](bool bOwned) { return [pMap, bOwned]() {
		pMap->SetLandToPaint(bOwned);
		pMap->SetInteractionMode(EInteraction_LandOwn);
	}; };
	auto Object = [pMap](const std::string& sAsset) { return [pMap, sAsset]() {
		pMap->SetObjectToBuild(CDataStore::GetInstance().Get<CAsset>(sAsset));
		pMap->SetInteractionMode(EInteraction_ObjectBuild);
	}; };

	auto Game = [](void (CSplashGame::*OnClick)()) { return [OnClick]() { CSplashGame::GetInstance()->DoLater([OnClick]() { (CSplashGame::GetInstance()->*OnClick)(); }); }; };
	pToolbar->AddButton(g_sIcons + "menu.png", Game(&CSplashGame::OpenGameMenu));
	pToolbar->AddSeparator();
	pToolbar->AddButton(g_sIcons + "rotate.png", [pMap]() { pMap->m_Renderer.Rotate(); });
	pToolbar->m_pUnderground = pToolbar->AddButton(g_sIcons + "underground.png", [pMap]() { pMap->ToggleUnderground(); });
	pToolbar->AddSeparator();

	pToolbar->AddTool(g_sIcons + "terrain.png", CTerrainWindow::Create(pMap, "Terrain", {
		{ "Drag land up or down", g_sIcons + "terrain_move.png", Mode(EInteraction_LandMove) },
		{ "Paint grass", g_sIcons + "paint_grass.png", Paint(0) },
		{ "Paint sand", g_sIcons + "paint_sand.png", Paint(1) },
		{ "Raise water", g_sIcons + "water_up.png", Mode(EInteraction_WaterUp), true },
		{ "Lower water", g_sIcons + "water_down.png", Mode(EInteraction_WaterDown), true },
		{ "Add land to the park", g_sIcons + "land_add.png", Land(true), true },
		{ "Take land from the park", g_sIcons + "land_remove.png", Land(false), true }
	}));
	pToolbar->AddTool(g_sIcons + "road.png", CRoadWindow::Create(pMap, "Roads", {
		{ WithPrice<CRoadAsset>("Path on the ground", "path"), g_sIcons + "road.png", [pMap]() { pMap->SetRoadToBuild("path"); pMap->SetInteractionMode(EInteraction_RoadBuild); } },
		{ WithPrice<CRoadAsset>("Raised path", "path"), g_sIcons + "road_raised.png", [pMap]() { pMap->SetRoadToBuild("path"); pMap->SetInteractionMode(EInteraction_RaisedRoadBuild); } }
	}));
	pToolbar->AddTool(g_sIcons + "pool.png", CToolWindow::Create(pMap, "Features", {
		{ WithPrice<CPoolAsset>("Pool", "testpool") + " a tile", g_sIcons + "pool.png", [pMap]() { pMap->SetPoolToBuild(0); pMap->SetInteractionMode(EInteraction_PoolBuild); } },
		{ WithPrice<CRoadAsset>("Sunbathing area", "sundeck"), g_sIcons + "sundeck.png", [pMap]() { pMap->SetRoadToBuild("sundeck"); pMap->SetInteractionMode(EInteraction_RoadBuild); } }
	}));
	pToolbar->AddTool(g_sIcons + "pipe.png", CPipeWindow::Create(pMap, "Pipes", {
		{ WithPrice<CPipeAsset>("Water pipe", "pipe"), g_sIcons + "pipe.png", Mode(EInteraction_PipeBuild) },
		{ "Water intake (outside of the park)", g_sIcons + "intake.png", Object("intake"), true } //like the entrances
	}));
	PToolWindow pFacilities = CToolWindow::Create(pMap, "Facilities", {
		{ WithPrice<CAsset>("Changing room", "changing"), g_sIcons + "changing.png", Object("changing") },
		{ WithPrice<CAsset>("Toilet", "toilet"), g_sIcons + "toilet.png", Object("toilet") },
		{ WithPrice<CAsset>("Shower", "shower"), g_sIcons + "shower.png", Object("shower") },
		{ WithPrice<CAsset>("Snack bar", "food"), g_sIcons + "food.png", Object("food") },
		{ WithPrice<CAsset>("Drink stand", "drink"), g_sIcons + "drink.png", Object("drink") },
		{ WithPrice<CAsset>("Table (on a path)", "table"), g_sIcons + "table.png", Object("table") },
		{ WithPrice<CAsset>("Bench (side of a path)", "bench"), g_sIcons + "bench.png", Object("bench") },
		{ WithPrice<CAsset>("Trash can (side of a path)", "trashcan"), g_sIcons + "trashcan.png", Object("trashcan") },
		{ "Entrance (on a path)", g_sIcons + "entrance.png", Object("entrance"), true } //the level says where they are
	});
	pFacilities->AddTurnButton();
	pToolbar->AddTool(g_sIcons + "food.png", pFacilities);
	pToolbar->AddTool(g_sIcons + "tree.png", CToolWindow::Create(pMap, "Decorations", {
		{ WithPrice<CAsset>("Tree", "tree"), g_sIcons + "tree.png", Object("tree") },
		{ WithPrice<CAsset>("Bush", "bush"), g_sIcons + "bush.png", Object("bush") },
		{ WithPrice<CEdgeAsset>("Railing", "fence"), g_sIcons + "railing.png", [pMap]() {
			pMap->SetEdgeToBuild(CDataStore::GetInstance().Get<CEdgeAsset>("fence"));
			pMap->SetInteractionMode(EInteraction_EdgeBuild);
		} }
	}));

	if (pMap->IsLevelEditor())
	{
		pToolbar->m_pMap = pMap;
		pToolbar->AddSeparator();
		pToolbar->AddButton(g_sIcons + "level_settings.png", Game(&CSplashGame::OpenLevelSettings));
		return pToolbar;
	}

	//the game speed: slower, the speed, faster (also numpad - and +). The slowest is paused
	pToolbar->m_pMap = pMap;
	pToolbar->AddSeparator();
	pToolbar->AddButton(g_sIcons + "slower.png", [pMap]() { pMap->ChangeGameSpeed(-1); });
	pToolbar->m_pSpeed = pToolbar->AddLabel(48);
	pToolbar->AddButton(g_sIcons + "faster.png", [pMap]() { pMap->ChangeGameSpeed(1); });

	pToolbar->AddSeparator();
	pToolbar->m_pDate = pToolbar->AddLabel(88);

	pToolbar->AddSeparator();
	CToolbar* pThis = pToolbar.get(); //only a plain pointer: a shared one would keep the toolbar alive forever
	pToolbar->m_pParkWindow = CParkWindow::Create(pMap);
	pToolbar->m_pParkWindow->SetPosition({ pToolbar->m_nNextX, g_nButtonSize + 2 * g_nMargin + 4 }); //below its button
	pToolbar->m_pRating = pToolbar->AddButton("", [pThis]() { pThis->ToggleWindow(pThis->m_pParkWindow); }, 84);

	pToolbar->m_pMoneyWindow = CMoneyWindow::Create(pMap);
	pToolbar->m_pMoneyWindow->SetPosition({ pToolbar->m_nNextX, g_nButtonSize + 2 * g_nMargin + 4 });
	pToolbar->m_pMoney = pToolbar->AddButton("", [pThis]() { pThis->ToggleWindow(pThis->m_pMoneyWindow); }, 88);

	pToolbar->m_pStaffWindow = CStaffWindow::Create(pMap);
	pToolbar->m_pStaffWindow->SetPosition({ pToolbar->m_nNextX, g_nButtonSize + 2 * g_nMargin + 4 });
	pToolbar->m_pStaff = pToolbar->AddButton(g_sIcons + "staff.png", [pThis]() { pThis->ToggleWindow(pThis->m_pStaffWindow); });

	if (!pMap->GetLevelName().empty()) return pToolbar;
	pToolbar->AddSeparator(); //only on the test map, the levels are made in the scenario editor
	pToolbar->m_pEditor = pToolbar->AddButton(g_sIcons + "editor.png", [pMap]() { pMap->SetEditing(!pMap->IsEditing()); });
	return pToolbar;
}

PGuiText CToolbar::AddLabel(int nWidth)
{
	PGuiText pText = PNEW(CGuiText);
	pText->SetFont("tahoma.ttf", 12);
	pText->SetColor({ 30,50,55,255 });
	pText->SetAlign(EHA_Center, EVA_Center);
	pText->SetPosition({ m_nNextX, g_nMargin });
	pText->SetSize({ nWidth, g_nButtonSize });
	AddChild(pText);
	Extend(nWidth);
	return pText;
}

void CToolbar::Extend(int nWidth)
{
	m_nNextX += nWidth + g_nGap;
	SetSize({ m_nNextX - g_nGap + g_nMargin, g_nButtonSize + 2 * g_nMargin });
}

PGuiButton CToolbar::AddButton(const std::string& sIcon, std::function<void()> OnClick, int nWidth)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	if (!sIcon.empty()) pButton->SetIcon(sIcon, { 26,26 });
	pButton->SetPosition({ m_nNextX, g_nMargin });
	if (nWidth <= 0) nWidth = g_nButtonSize;
	pButton->SetSize({ nWidth,g_nButtonSize });
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	AddChild(pButton);
	Extend(nWidth);
	return pButton;
}

void CToolbar::AddSeparator()
{
	PGuiImage pSeparator = PNEW(CGuiImage);
	pSeparator->SetImage("resources/gui/toolbar_separator.png");
	pSeparator->SetPosition({ m_nNextX + 3, g_nMargin + 2 });
	pSeparator->SetSize({ 2, g_nButtonSize - 4 });
	AddChild(pSeparator);
	Extend(8);
}

void CToolbar::AddTool(const std::string& sIcon, const PToolWindow& pWindow)
{
	STool Tool;
	Tool.m_pWindow = pWindow;
	Tool.m_pWindow->SetPosition({ m_nNextX, g_nButtonSize + 2 * g_nMargin + 4 }); //below its button

	const int nTool = (int)m_aTools.size();
	Tool.m_pButton = AddButton(sIcon, [this, nTool]() { ToggleTool(nTool); });
	m_aTools.push_back(Tool);
}

void CToolbar::ToggleTool(int nTool)
{
	const bool bOpen = !m_aTools[nTool].m_pWindow->IsOpen();
	for (STool& Tool : m_aTools)
	{
		if (Tool.m_pWindow->IsOpen()) Tool.m_pWindow->Close();
	}

	PGuiElement pParent = m_pParent.lock();
	if (bOpen && pParent)
	{
		pParent->AddChild(m_aTools[nTool].m_pWindow);
		m_aTools[nTool].m_pWindow->SelectOption(0);
	}
}

void CToolbar::ToggleWindow(const PGuiWindow& pWindow)
{
	PGuiElement pParent = m_pParent.lock();
	if (pWindow->IsOpen()) pWindow->Close();
	else if (pParent) pParent->AddChild(pWindow);
}

void CToolbar::Render()
{
	for (STool& Tool : m_aTools)
	{
		Tool.m_pButton->SetSelected(Tool.m_pWindow->IsOpen());
	}
	if (m_pSpeed && m_pMap && m_pMap->GetGameSpeed() != m_fShownSpeed)
	{
		m_fShownSpeed = m_pMap->GetGameSpeed();
		char sSpeed[16];
		snprintf(sSpeed, sizeof(sSpeed), m_fShownSpeed <= 0 ? "Paused" : m_fShownSpeed < 1 ? "x%.2g" : "x%.0f", m_fShownSpeed);
		m_pSpeed->SetText(sSpeed);
	}
	if (m_pUnderground && m_pMap) m_pUnderground->SetSelected(m_pMap->IsUnderground());
	if (m_pEditor && m_pMap) m_pEditor->SetSelected(m_pMap->IsEditing());
	if (m_pMoney && m_pMap && m_pMap->GetPark().GetMoney() != m_nShownMoney)
	{
		m_nShownMoney = m_pMap->GetPark().GetMoney();
		m_pMoney->SetText(FormatMoney(m_nShownMoney), "tahoma.ttf", 12, { 30,50,55,255 });
	}
	const int nRating = m_pMap ? (int)(m_pMap->GetPark().GetRating() * 100 + 0.5) : 0;
	if (m_pRating && nRating != m_nShownRating)
	{
		m_nShownRating = nRating;
		m_pRating->SetText("Rating " + std::to_string(nRating) + "%", "tahoma.ttf", 12, { 30,50,55,255 });
	}
	if (m_pParkWindow) m_pRating->SetSelected(m_pParkWindow->IsOpen());
	if (m_pMoneyWindow) m_pMoney->SetSelected(m_pMoneyWindow->IsOpen());
	if (m_pStaffWindow) m_pStaff->SetSelected(m_pStaffWindow->IsOpen());
	if (m_pDate && m_pMap && m_pMap->GetPark().GetCalendar().GetDate() != m_sShownDate)
	{
		m_sShownDate = m_pMap->GetPark().GetCalendar().GetDate();
		m_pDate->SetText(m_sShownDate);
	}
	CGuiFrame::Render();
}
