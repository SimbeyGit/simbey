#pragma once
#include "Runtime.h"

namespace QF
{
	class CTrackBar : public TWindowInterface<CWinControl, IQuadooWinControl>
	{
		typedef TWindowInterface<CWinControl, IQuadooWinControl> Super;
		UINT m_positionVersion;
		VOID Synchronize(BOOL range);
		HRESULT NotifyPosition(PCWSTR eventName, INT position);
		static HRESULT ValidateRange(INT minimum, INT maximum, INT frequency, INT ticks);
	protected:
		virtual HRESULT CreateNative();
		virtual HRESULT NativeCreated();
		virtual VOID NativeStyle(PCWSTR* name, DWORD* style, DWORD* extended);
		virtual HRESULT ApplyNative(PCWSTR name);
		virtual HRESULT ArrangeNative(const QuadooForm::Rect* bounds, BOOL changed);
		virtual HRESULT SetValue(UINT property, QuadooProperty::Type type, IJSONValue* value);
	public:
		CTrackBar(CFactory* factory, IQuadooConstructionContext* context, IQuadooControlContainer* parent);
		static const TypeSpec* Type();
		STDMETHOD(HandleMessage)(HWND window, UINT message, WPARAM wp, LPARAM lp, BOOL* handled, LRESULT* result);
	};
	HRESULT RegisterTrackBarFactory(IQuadooControlRegistry* registry);
}
