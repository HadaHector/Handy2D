#pragma once
#include "Handy2D.h"
#include <array>
#include <functional>
#include <algorithm>
#include <stdlib.h>


class CSplashGame;


enum class EGameState
{
	Menu, //the main menu, the test map runs behind it
	Park,
	Editor //the scenario editor
};

class CSplashGame : public CGameLogic
{
	std::vector<PGuiImage> aImages;
	std::shared_ptr<CGameObject> root;
	CGuiLayer *m_pGui;
	class CTiledMap *m_pTiledMap;

	bool m_bResized = false;
	static CSplashGame* m_pInstance;

	PGuiElement pMenu;
	std::map<int, PGuiElement> m_mPoolWindows; //by pool ID, also the closed ones, they remember their place
	PGuiElement m_pPoolBuildWindow; //also when it is closed, it remembers its place
	std::map<int, PGuiElement> m_mFacilityWindows; //the same by facility ID
	std::map<uint32_t, PGuiElement> m_mGuestWindows; //by guest ID, only the open ones

	EGameState m_eState = EGameState::Menu;
	bool m_bStartTestMap = false;
	std::vector<std::function<void()>> m_aLater;
	std::shared_ptr<class CGuiWindow> m_pMenuWindow; //the last one of the menus, lists and questions, there is one at a time
	std::shared_ptr<class CGuiWindow> m_pDebugWindow; //also when it is closed, it remembers its place
	std::string m_sSaveName; //the last save or load of this park, empty: none
	std::string m_sEditedLevel; //its name in the editor, empty: it wasn't saved yet
	IntVec m_vNewLevelSize = { 48,48 };

	void CloseWindows(); //of the pools, facilities and guests
	void StartState(EGameState eState); //after the map was changed: makes the GUI of this state
	void OpenMenuWindow(const std::shared_ptr<class CGuiWindow>& pWindow); //in the middle of the screen
	void ShowError(const std::string& sTitle, const std::string& sError);
	void AskDemolish(const std::string& sName, int nPrice, const std::string& sNote, const std::function<bool()>& Demolish); //the price is in dollars, the note can be empty
	bool LoadPark(const std::string& sName);
	void SavePark(const std::string& sName, bool bAsk); //bAsk: before it replaces an other one
	void SaveLevel(const std::string& sName, bool bAsk);
	void StartLevel(const std::string& sName); //empty: the test map
	void EditLevel(const std::string& sName);

public:
	CSplashGame() { m_pInstance = this; }
	void SetStartTestMap(bool bOn) { m_bStartTestMap = bOn; } //the game starts with the test map, not with the main menu
	virtual bool Load() override;
	void Resize();
	void UpdateGui();
	void OpenPoolWindow(int nPoolID); //or brings it to the front if it is open
	void OpenPoolBuildWindow(); //the tools of the pool building mode, the map opens and closes it with the mode
	void ClosePoolBuildWindow();
	void DeletePoolWindow(int nPoolID); //the pool doesn't exist anymore
	void OpenFacilityWindow(int nFacilityID); //the same for a facility
	void DeleteFacilityWindow(int nFacilityID);
	void AskDemolishPool(int nPoolID); //these ask first, then remove the whole thing
	void AskDemolishFacility(int nFacilityID);
	void OpenGuestWindow(uint32_t nGuestID); //or brings it to the front if it is open
	void QuickSave(); //F5: a park has a save of its own for this, a level is saved to its file
	void QuickLoad(); //F9
	void ToggleDebugWindow(); //F2, only in a park

	//Does it at the start of the next frame. The things that replace the map or the windows can't run inside a click on them
	void DoLater(const std::function<void()>& Action) { m_aLater.push_back(Action); }
	void OpenMainMenu();
	void OpenLevelList();
	void OpenEditorList();
	void OpenLoadWindow();
	void OpenSaveWindow(); //for the park, or the level in the editor
	void OpenGameMenu(); //or closes it
	void OpenLevelSettings();
	void OpenNewLevelWindow();
	void Quit() { m_bRunning = false; }
	bool IsMenuWindowOpen() const;
	bool CanMoveCamera() const; //not in the main menu, and not while a text is typed
	virtual void Update() override;
	virtual void OnResize() override;
	static CSplashGame* GetInstance() { return m_pInstance; }

	bool IsCursorAboveGui() const;
};

