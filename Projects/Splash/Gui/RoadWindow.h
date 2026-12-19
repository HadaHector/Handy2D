#pragma once
#include "ToolWindow.h"

//The tool window of the roads, with the level and slope of the raised ones, and the style of their supports
class CRoadWindow : public CToolWindow
{
public:
	static PToolWindow Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions);
	virtual void Render() override;
private:
	void InitSettings(int nTop);

	PGuiText m_pLevel;
	PGuiButton m_pLower;
	PGuiButton m_pHigher;
	PGuiButton m_aSlopes[3]; //in the order of ERoadSlope
	std::vector<PGuiButton> m_aSupports; //in the order of the types in the map
};
