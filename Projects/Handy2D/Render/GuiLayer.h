#pragma once
#include "Core/Macros.h"
#include "RenderLayer.h"
#include "TextboxSprite.h"
#include <functional>

enum class EGuiResizeEffect
{
	None,
	Up,
	Down,
	Both
};

enum EHorizontalAlign {
	EHA_Left,
	EHA_Center,
	EHA_Right
};

enum EVerticalAlign {
	EVA_Top,
	EVA_Center,
	EVA_Bottom
};

//how an element positions its children
enum class EGuiPositioning
{
	Relative, //from the upper left corner of the element, they move together with it
	Fixed //from the upper left corner of the screen, wherever the element is
};

class CGuiLayer;
class CGuiElement;

POINTER_TYPEDEFS(GuiElement)

struct SClickEvent
{
	bool m_bPropagation = true;
	IntVec m_vElemPos;
	IntVec m_vScreenPos;
	int m_nButton;
	WGuiElement m_pInitiator;
};

class CGuiElement : public std::enable_shared_from_this<CGuiElement>
{
public:
	CGuiElement();
	virtual EGuiResizeEffect GetResizeEffect() { return EGuiResizeEffect::None; }
	std::vector<PGuiElement>& GetChildren() { return m_aChildren; }

	void AddChild(PGuiElement elem); //if it already has a parent, it is moved here
	void RemoveChild(PGuiElement elem);
	void Remove(); //removes it from its parent
	void SetChildPositioning(EGuiPositioning ePositioning) { m_eChildPositioning = ePositioning; }
	EGuiPositioning GetChildPositioning() const { return m_eChildPositioning; }
	virtual void SetPosition(const IntVec& pos) { m_vPosition = pos; }
	IntVec GetPosition() const { return m_vPosition; } //as it was set, see EGuiPositioning
	IntVec GetScreenPosition() const;
	virtual void SetSize(const IntVec& size) { m_vSize = size; }
	IntVec GetSize() const { return m_vSize; }

	virtual void Render();
	void SetLayer(CGuiLayer* pLayer); //also for everything inside it
	CGuiLayer* GetLayer() const { return m_pLayer; } //nullptr: it isn't on the screen

	int AddClickEventListener(std::function<void(SClickEvent&)> Event);
	void ClearClickEventListeners() { m_aClickEventHandlers.clear(); }
	virtual void OnClick(SClickEvent& Event);
	//a mouse button was pressed above it or above something inside it, the click comes only when it is released
	virtual void OnPress(SClickEvent& Event);
	void BringToFront(); //above the other children of its parent
	std::map<std::string, std::string>& Properties() { return m_mProperties; }
	void SetVisible(bool bVis) { m_bVisible = bVis; }
	bool IsVisible() const { return m_bVisible; }
	bool IsClickable() const { return m_bClickable; }
	void SetClickable(bool bOn) { m_bClickable = bOn; }
protected:

	std::vector<PGuiElement> m_aChildren;
	bool m_bVisible = true;
	bool m_bClickable = false;
	EGuiPositioning m_eChildPositioning = EGuiPositioning::Relative;
	IntVec m_vPosition;
	IntVec m_vSize;

	CGuiLayer* m_pLayer = nullptr;
	WGuiElement m_pParent;

	std::map<std::string, std::string> m_mProperties;

	std::vector<std::function<void(SClickEvent&)>> m_aClickEventHandlers;
};

enum EValidity
{
	EUnknown,
	EValid,
	EInvalid
};

class CGuiImage : public CGuiElement
{
public:
	CGuiImage();
	void SetImage(const std::string& sPath);
	void SetColor(Color color); //tint
	virtual void Render();
	virtual void SetSize(const IntVec& size) { m_vSize = size; m_eValid = EUnknown;}
private:
	void CalcSize();

	std::string m_sImagePath;
	Color m_Color = { 255,255,255,255 };
	std::shared_ptr<CImageSprite> m_pSprite;

	EValidity m_eValid = EUnknown;

	IntVec m_vUsedSize;
};

POINTER_TYPEDEFS(GuiImage)

class CGuiText : public CGuiElement
{
public:
	CGuiText();
	void SetText(const std::string& sText);
	void SetFont(const std::string& sFont, int nFontSize);
	virtual void SetSize(const IntVec& size) override;
	virtual void Render();
	void SetAlign(EHorizontalAlign eHAlign, EVerticalAlign eVAlign);
	void SetColor(Color color);
private:

	void CheckValidity();

	std::string m_sText;
	std::string m_sFont;
	Color m_Color;
	int m_nFontSize = 8;
	std::shared_ptr<CTextSprite> m_pSprite;
	EHorizontalAlign m_eHAlign = EHA_Center;
	EVerticalAlign m_eVAlign = EVA_Center;

	EValidity m_eValid = EUnknown;
};

POINTER_TYPEDEFS(GuiText)

class CGuiTextbox : public CGuiElement
{
public:
	CGuiTextbox();
	
	virtual void Render() override;
	void Clear();
	void AddBlock(const STextBlock& Block);
	void SetDynamic(bool d) { m_pSprite->SetDynamic(d); }
	bool IsDynamic() const { return m_pSprite->IsDynamic(); }
	void SetAlign(EHorizontalAlign eHAlign, EVerticalAlign eVAlign);
	virtual void SetSize(const IntVec& size);
private:

	Color m_Color;
	int m_nFontSize = 8;
	std::shared_ptr<CTextboxSprite> m_pSprite;
	EValidity m_eValid = EUnknown;
};

POINTER_TYPEDEFS(GuiTextbox)

struct SAlignSettings
{
	IntVec size;

};

struct ElementRect
{
	ElementRect() {};
	IntRect rect;
	WGuiElement element;
};

class CGuiLayer :
	public CRenderLayer
{
public:
	CGuiLayer(const IntRect& Rect);
	~CGuiLayer();

	void Render();
	virtual void HandleEvents() override;
	void AddRenderData(std::weak_ptr<CSprite> pSprite, WGuiElement pElem);
	PGuiElement GetRootElement() { return m_pRoot; }

	bool IsCursorAboveElement() const { return m_bCursorAboveElement; }
	bool IsHovered(const CGuiElement* pElem) const { return pElem && m_pHoveredElement.lock().get() == pElem; } //it is the topmost clickable one at the mouse
	//the element that gets the typed text. It loses it when something else is clicked, or it is removed
	void SetFocus(PGuiElement pElem) { m_pFocusedElement = pElem; }
	bool IsFocused(const CGuiElement* pElem) const { return pElem && m_pFocusedElement.lock().get() == pElem; }
	bool HasFocus() const;
	bool IsPressed(const CGuiElement* pElem, int nButton) const; //nButton is held since it was pressed above this element, the mouse can be anywhere now
private:
	PGuiElement m_pRoot;

	std::vector<std::weak_ptr<CSprite>> m_aRenderArray;
	std::vector<ElementRect> m_aRects;

	bool m_bCursorAboveElement = false;
	WGuiElement m_pHoveredElement;
	WGuiElement m_pFocusedElement;
	WGuiElement m_aPressedElements[3]; //where the left, right and middle buttons were pressed, the click needs the same element
};

POINTER_TYPEDEFS(GuiLayer)

