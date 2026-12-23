#pragma once
#include "Handy2D.h"

class CMainMenu;
POINTER_TYPEDEFS(MainMenu)

//What is on the screen when the game starts. A park is running behind it.
class CMainMenu : public CGuiElement
{
public:
	static PMainMenu Create();
	virtual void Render() override;
private:
	PGuiImage m_pShade; //over the whole screen
	PGuiText m_pTitle;
	PGuiFrame m_pPanel; //with the buttons, hidden while a window is open
};
