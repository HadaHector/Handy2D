#pragma once
#include "Handy2D.h"

class CGuiWindow;
POINTER_TYPEDEFS(GuiWindow)

//A window with a title bar to drag it and a close button. It comes to the front when it is clicked.
class CGuiWindow : public CGuiFrame
{
public:
	static PGuiWindow Create(const std::string& sTitle, IntVec vContentSize);

	void SetTitle(const std::string& sTitle) { m_pTitle->SetText(sTitle); }
	const PGuiElement& GetContent() const { return m_pContent; } //put everything in here, its 0,0 is below the title bar
	virtual void Close(); //removes the window, adding it again opens it
	bool IsOpen() const { return !m_pParent.expired(); }

	virtual void Render() override;
	virtual void OnPress(SClickEvent& Event) override;
protected:
	void Init(const std::string& sTitle, IntVec vContentSize); //creates the parts, derived windows call it after they are created
private:
	PGuiFrame m_pTitleBar;
	PGuiText m_pTitle;
	PGuiButton m_pCloseButton;
	PGuiElement m_pContent;

	bool m_bDragged = false;
	IntVec m_vGrabPos; //where the title bar was grabbed, from the corner of the window
};
