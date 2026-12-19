#pragma once
#include "Handy2D.h"

//A bar that shows a value between 0 and 1
class CGuiProgressBar : public CGuiFrame
{
public:
	CGuiProgressBar();
	void SetValue(double fValue);
	double GetValue() const { return m_fValue; }
	void SetBarColor(Color color) { m_pBar->SetColor(color); }
	virtual void Render() override;
private:
	double m_fValue = 0;
	PGuiFrame m_pBar;
};

POINTER_TYPEDEFS(GuiProgressBar)
