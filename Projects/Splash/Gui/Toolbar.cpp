#include "Toolbar.h"
#include "RoadWindow.h"
#include "TerrainWindow.h"
#include "Map/TiledMapRenderer.h"
#include "Assets/Asset.h"
#include "Assets/EdgeAsset.h"

namespace
{
	const int g_nButtonSize = 36;
	const int g_nMargin = 4;
	const int g_nGap = 2;
	const std::string g_sIcons = "resources/gui/icons/";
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
	auto Object = [pMap](const std::string& sAsset) { return [pMap, sAsset]() {
		pMap->SetObjectToBuild(CDataStore::GetInstance().Get<CAsset>(sAsset));
		pMap->SetInteractionMode(EInteraction_ObjectBuild);
	}; };

	pToolbar->AddButton(g_sIcons + "rotate.png", [pMap]() { pMap->m_Renderer.Rotate(); });
	pToolbar->AddSeparator();

	pToolbar->AddTool(g_sIcons + "terrain.png", CTerrainWindow::Create(pMap, "Terrain", {
		{ "Drag land up or down", g_sIcons + "terrain_move.png", Mode(EInteraction_LandMove) },
		{ "Paint grass", g_sIcons + "paint_grass.png", Paint(0) },
		{ "Paint sand", g_sIcons + "paint_sand.png", Paint(1) },
		{ "Raise water", g_sIcons + "water_up.png", Mode(EInteraction_WaterUp) }, //the water tools are only for the map editor, not for the final game
		{ "Lower water", g_sIcons + "water_down.png", Mode(EInteraction_WaterDown) }
	}));
	pToolbar->AddTool(g_sIcons + "road.png", CRoadWindow::Create(pMap, "Roads", {
		{ "Path on the ground", g_sIcons + "road.png", [pMap]() { pMap->SetRoadToBuild(0); pMap->SetInteractionMode(EInteraction_RoadBuild); } },
		{ "Raised path", g_sIcons + "road_raised.png", [pMap]() { pMap->SetRoadToBuild(0); pMap->SetInteractionMode(EInteraction_RaisedRoadBuild); } }
	}));
	pToolbar->AddTool(g_sIcons + "pool.png", CToolWindow::Create(pMap, "Features", {
		{ "Pool", g_sIcons + "pool.png", [pMap]() { pMap->SetPoolToBuild(0); pMap->SetInteractionMode(EInteraction_PoolBuild); } }
	}));
	pToolbar->AddTool(g_sIcons + "tree.png", CToolWindow::Create(pMap, "Decorations", {
		{ "Tree", g_sIcons + "tree.png", Object("tree") },
		{ "Bush", g_sIcons + "bush.png", Object("bush") },
		{ "Railing", g_sIcons + "railing.png", [pMap]() {
			pMap->SetEdgeToBuild(CDataStore::GetInstance().Get<CEdgeAsset>("fence"));
			pMap->SetInteractionMode(EInteraction_EdgeBuild);
		} }
	}));

	//the game speed: slower, the speed, faster (also numpad - and +). The slowest is paused
	pToolbar->m_pMap = pMap;
	pToolbar->AddSeparator();
	pToolbar->AddButton(g_sIcons + "slower.png", [pMap]() { pMap->ChangeGameSpeed(-1); });
	pToolbar->m_pSpeed = PNEW(CGuiText);
	pToolbar->m_pSpeed->SetFont("tahoma.ttf", 12);
	pToolbar->m_pSpeed->SetColor({ 30,50,55,255 });
	pToolbar->m_pSpeed->SetAlign(EHA_Center, EVA_Center);
	pToolbar->m_pSpeed->SetPosition({ pToolbar->m_nNextX, g_nMargin });
	pToolbar->m_pSpeed->SetSize({ 48, g_nButtonSize });
	pToolbar->AddChild(pToolbar->m_pSpeed);
	pToolbar->Extend(48);
	pToolbar->AddButton(g_sIcons + "faster.png", [pMap]() { pMap->ChangeGameSpeed(1); });
	return pToolbar;
}

void CToolbar::Extend(int nWidth)
{
	m_nNextX += nWidth + g_nGap;
	SetSize({ m_nNextX - g_nGap + g_nMargin, g_nButtonSize + 2 * g_nMargin });
}

PGuiButton CToolbar::AddButton(const std::string& sIcon, std::function<void()> OnClick)
{
	PGuiButton pButton = PNEW(CGuiButton);
	pButton->SetImage("resources/gui/button.png", 3);
	pButton->SetIcon(sIcon, { 26,26 });
	pButton->SetPosition({ m_nNextX, g_nMargin });
	pButton->SetSize({ g_nButtonSize,g_nButtonSize });
	pButton->AddClickEventListener([OnClick](SClickEvent& Event) {
		Event.m_bPropagation = false;
		OnClick();
	});
	AddChild(pButton);
	Extend(g_nButtonSize);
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
	CGuiFrame::Render();
}
