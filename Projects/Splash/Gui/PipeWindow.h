#pragma once
#include "ToolWindow.h"

//The tool window of the pipes: how deep they are built, and what the next ones would cost
class CPipeWindow : public CToolWindow
{
public:
	static PToolWindow Create(CTiledMap* pMap, const std::string& sTitle, const std::vector<SToolOption>& aOptions);
	virtual void Render() override;
private:
	void InitSettings(int nTop);

	PGuiText m_pDepth;
	PGuiButton m_pDeeper;
	PGuiButton m_pHigher;
	PGuiText m_pStatus;
};
