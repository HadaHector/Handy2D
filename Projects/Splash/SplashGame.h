#pragma once
#include "Handy2D.h"
#include <array>
#include <algorithm>
#include <stdlib.h>


class CSplashGame;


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

public:
	CSplashGame() { m_pInstance = this; }
	virtual bool Load() override;
	void Resize();
	void UpdateGui();
	void OpenPoolWindow(int nPoolID); //or brings it to the front if it is open
	void OpenPoolBuildWindow(); //the tools of the pool building mode, the map opens and closes it with the mode
	void ClosePoolBuildWindow();
	void DeletePoolWindow(int nPoolID); //the pool doesn't exist anymore
	void OpenFacilityWindow(int nFacilityID); //the same for a facility
	void DeleteFacilityWindow(int nFacilityID);
	void OpenGuestWindow(uint32_t nGuestID); //or brings it to the front if it is open
	void SaveMap(); //F5
	void LoadMap(); //F9
	virtual void Update() override;
	virtual void OnResize() override;
	static CSplashGame* GetInstance() { return m_pInstance; }

	bool IsCursorAboveGui() const;
};

