#pragma once
#include "GuiWindow.h"

class CTiledMap;

//Shortcuts for testing the game, F2 opens it in a park. To extend it, add a row or a button in Create
class CDebugWindow : public CGuiWindow
{
public:
	static PGuiWindow Create(CTiledMap* pMap);
	virtual void Render() override;
private:
	struct SButton
	{
		std::string m_sText;
		std::function<void()> m_OnClick;
	};
	struct SRow
	{
		std::function<std::string()> m_GetText; //made in every frame, it can show a value
		std::vector<SButton> m_aButtons;
	};
	std::vector<SRow> m_aRows;
	std::vector<PGuiText> m_aTexts;
};
