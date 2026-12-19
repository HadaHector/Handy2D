#pragma once
#include "GuiLayer.h"

//An image that can be stretched to any size without distorting its corners (9-slice). It needs a size.
class CGuiFrame : public CGuiElement
{
public:
	CGuiFrame();
	void SetImage(const std::string& sPath, int nBorder); //nBorder: size of the corners in the image
	void SetColor(Color color) { m_pSprite->SetColor(color); } //tint
	virtual void Render() override;
protected:
	std::shared_ptr<CFrameSprite> m_pSprite;
};

POINTER_TYPEDEFS(GuiFrame)

//A button with a text and/or an icon. Its image has 4 frames of the same size next to each other: normal, hover, pressed, disabled.
class CGuiButton : public CGuiFrame
{
public:
	void SetText(const std::string& sText, const std::string& sFont, int nFontSize, Color color);
	void SetIcon(const std::string& sPath, IntVec vSize);
	void SetEnabled(bool bEnabled); //disabled: it still covers what is below it, but it can't be clicked
	bool IsEnabled() const { return m_bEnabled; }
	void SetSelected(bool bSelected) { m_bSelected = bSelected; } //looks pressed all the time, for the active one of more options
	bool IsSelected() const { return m_bSelected; }
	virtual void Render() override;
	virtual void OnClick(SClickEvent& Event) override;
private:
	void UpdateTextColor();

	bool m_bEnabled = true;
	bool m_bSelected = false;
	Color m_TextColor;
	PGuiText m_pText;
	PGuiImage m_pIcon;
};

POINTER_TYPEDEFS(GuiButton)
