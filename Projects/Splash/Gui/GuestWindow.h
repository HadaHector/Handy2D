#pragma once
#include "GuiWindow.h"
#include "GuiTabs.h"
#include "GuiMapPreview.h"
#include "GuiProgressBar.h"

class CTiledMap;

//Shows a guest: a picture of where it is, what it does, its stats, and a few buttons
class CGuestWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap, uint32_t nGuestID);
	virtual void Render() override;
private:
	enum { Stat_Time, Stat_Money, Stat_Spent, Stat_Clothes, Stat_Count };
	enum { Bar_Mood, Bar_Hunger, Bar_Thirst, Bar_Toilet, Bar_Count };

	void InitOverview(const PGuiElement& pPage);
	static PGuiText AddText(const PGuiElement& pPage, IntVec vPos, IntVec vSize, EHorizontalAlign eAlign, const std::string& sText = "");
	PGuiButton AddButton(const PGuiElement& pPage, IntVec vPos, const std::string& sText, std::function<void()> OnClick);

	CTiledMap* m_pMap = nullptr;
	uint32_t m_nGuestID = 0;
	bool m_bGone = false; //it left the park, the window shows the last things

	PGuiMapPreview m_pPreview;
	PGuiText m_pStatus;
	PGuiText m_pThought;
	PGuiProgressBar m_aBars[Bar_Count];
	PGuiText m_aStats[Stat_Count];
	PGuiButton m_pSendHome;
};
