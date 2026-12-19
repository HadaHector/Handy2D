#pragma once
#include "Handy2D.h"

class CGuiTabs;
POINTER_TYPEDEFS(GuiTabs)

//Tabs with icons, and a page for each of them below. Only the page of the active tab is visible.
class CGuiTabs : public CGuiElement
{
public:
	static PGuiTabs Create(IntVec vPageSize); //its own size has the tabs too
	static IntVec GetFullSize(IntVec vPageSize);

	PGuiElement AddTab(const std::string& sIcon); //the icon is 20x20. Returns the page, put the content in that
	void SetActive(int nTab);
	int GetActive() const { return m_nActive; }
private:
	class CTab : public CGuiFrame
	{
	public:
		bool m_bActive = false;
		virtual void Render() override;
	};

	struct STab
	{
		std::shared_ptr<CTab> m_pTab;
		PGuiElement m_pPage;
	};
	std::vector<STab> m_aTabs;
	PGuiFrame m_pBackground;
	int m_nActive = -1;
};
