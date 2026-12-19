#pragma once
#include "ToolWindow.h"

//The tool window of the terrain, with the settings of the brush below the tools
class CTerrainWindow : public CToolWindow
{
public:
	static PToolWindow Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions);
	virtual void Render() override;
private:
	void InitSettings(int nTop);

	PGuiText m_pSize;
	PGuiButton m_pSmaller;
	PGuiButton m_pLarger;
	PGuiButton m_pSmooth;
};
