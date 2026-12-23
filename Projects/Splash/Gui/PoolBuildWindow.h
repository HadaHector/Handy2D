#pragma once
#include "GuiWindow.h"

class CTiledMap;

//The tools of the pool building mode. It is open as long as the mode is on (CTiledMap::EditPool), closing it ends the mode
class CPoolBuildWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap);
	virtual void Render() override;
	virtual void Close() override;
	static std::string GetStatusText(const CTiledMap& Map); //what the pool tool would do now, empty: nothing
private:
	static const int s_nTools = 3;
	static const int s_nParts = 3;
	static const int s_nDevices = 3;

	PGuiButton AddButton(int nX, int nWidth, std::function<void()> OnClick);
	void AddSeparator(int nX);
	PGuiText AddText(int nY);
	std::string GetToolText(int nTool) const; //its name and price
	std::string GetPartText(int nPart) const;
	std::string GetDeviceText(int nDevice) const;

	CTiledMap* m_pMap = nullptr;
	PGuiButton m_aTools[s_nTools];
	PGuiButton m_aParts[s_nParts];
	PGuiButton m_aDevices[s_nDevices];
	PGuiImage m_aDeviceImages[s_nDevices];
	PGuiText m_pStatus;
	PGuiText m_pHint;
};
