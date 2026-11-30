#include "TrackBar.h"

namespace QF
{
	static const DWORD Stored = QuadooForm::PropertySerializable;
	static const EnumSpec orientations[] = {{L"Horizontal",0},{L"Vertical",1}};
	static const EnumSpec marks[] = {{L"BottomRight",0},{L"TopLeft",1},{L"Both",2}};
	static const EnumSpec styles[] = {{L"None",0},{L"Auto",1}};
	static const PropertySpec properties[] =
	{
		{L"Width",QuadooProperty::Int,Stored | QuadooForm::PropertyAffectsLayout,150,3},
		{L"Height",QuadooProperty::Int,Stored | QuadooForm::PropertyAffectsLayout,45,4},
		{L"Min",QuadooProperty::Int,Stored,0,24,NULL,0,NULL,INT_MIN,INT_MAX,TRUE},
		{L"Max",QuadooProperty::Int,Stored,10,25,NULL,0,NULL,INT_MIN,INT_MAX,TRUE},
		{L"Position",QuadooProperty::Int,Stored,0,26,NULL,0,NULL,INT_MIN,INT_MAX,TRUE},
		{L"Frequency",QuadooProperty::Int,Stored,1,27,NULL,0,NULL,1,INT_MAX,TRUE},
		{L"LineSize",QuadooProperty::Int,Stored,1,28,NULL,0,NULL,1,INT_MAX,TRUE},
		{L"PageSize",QuadooProperty::Int,Stored,2,29,NULL,0,NULL,1,INT_MAX,TRUE},
		{L"Orientation",QuadooProperty::Enum,Stored,0,30,orientations,ARRAYSIZE(orientations)},
		{L"TickMarks",QuadooProperty::Enum,Stored,0,31,marks,ARRAYSIZE(marks)},
		{L"TickStyle",QuadooProperty::Enum,Stored,1,32,styles,ARRAYSIZE(styles)}
	};
	static const ArgumentSpec positionArgs[] = {{L"Position",QuadooForm::ValueInt,FALSE}};
	static const EventSpec events[] =
	{
		{L"OnChange",0,ARRAYSIZE(positionArgs),positionArgs,3},
		{L"OnTracking",0,ARRAYSIZE(positionArgs),positionArgs,20}
	};

	const TypeSpec* CTrackBar::Type()
	{
		static const TypeSpec type = {L"TrackBar",NativeWindowType(),properties,ARRAYSIZE(properties),events,ARRAYSIZE(events),IDI_PALETTE_TRACKBAR};
		return &type;
	}

	HRESULT RegisterTrackBarFactory(IQuadooControlRegistry* registry)
	{
		HRESULT hr;
		TStackRef<CFactory> factory;
		factory.Attach(__new TFactory<CTrackBar>);
		CheckAlloc(factory);
		Check(factory->Initialize());
		Check(registry->RegisterFactory(factory));
	Cleanup:
		return hr;
	}

	CTrackBar::CTrackBar(CFactory* factory, IQuadooConstructionContext* context, IQuadooControlContainer* parent) :
		Super(factory,context,parent), m_positionVersion(0)
	{
	}

	HRESULT CTrackBar::ValidateRange(INT minimum, INT maximum, INT frequency, INT ticks)
	{
		HRESULT hr = S_OK;
		LONGLONG span = static_cast<LONGLONG>(maximum) - minimum;
		// The native control computes its range using signed 32-bit arithmetic.
		// Automatic ticks allocate entries, even when they cannot fit on screen.
		CheckIf(span < 0 || span > INT_MAX || frequency < 1,E_INVALIDARG);
		CheckIf(ticks && span / frequency > 65535,E_INVALIDARG);
	Cleanup:
		return hr;
	}

	HRESULT CTrackBar::CreateNative()
	{
		HRESULT hr;
		INITCOMMONCONTROLSEX controls = {sizeof(controls),ICC_BAR_CLASSES};
		TStackRef<IJSONValue> value;
		Check(ValidateRange(Integer(L"Min"),Integer(L"Max"),Integer(L"Frequency"),Integer(L"TickStyle")));
		INT position = max(Integer(L"Min"),min(Integer(L"Max"),Integer(L"Position")));
		if(position != Integer(L"Position"))
		{
			Check(JSONCreateInteger(position,&value));
			Check(SetStoredValue(L"Position",value));
			Check(Dirty(L"Position"));
		}
		CheckIf(!InitCommonControlsEx(&controls),HrEnsureLastError());
		Check(Super::CreateNative());
	Cleanup:
		return hr;
	}

	HRESULT CTrackBar::NativeCreated()
	{
		HRESULT hr;
		Check(Super::NativeCreated());
		Synchronize(TRUE);
	Cleanup:
		return hr;
	}

	VOID CTrackBar::NativeStyle(PCWSTR* name, DWORD* style, DWORD* extended)
	{
		Super::NativeStyle(name,style,extended);
		*name = TRACKBAR_CLASSW;
		*style |= WS_TABSTOP | TBS_FIXEDLENGTH;
		if(Integer(L"Orientation"))
		{
			*style |= TBS_VERT;
		}
		*style |= Integer(L"TickStyle") ? TBS_AUTOTICKS : TBS_NOTICKS;
		if(Integer(L"TickMarks") == 1)
		{
			*style |= TBS_TOP;
		}
		else if(Integer(L"TickMarks") == 2)
		{
			*style |= TBS_BOTH;
		}
	}

	VOID CTrackBar::Synchronize(BOOL range)
	{
		if(m_hwnd)
		{
			if(range)
			{
				LONG style = GetWindowLongW(m_hwnd,GWL_STYLE);
				// Disable automatic allocation until both endpoints and the frequency
				// agree. Moving a range must not generate ticks for intermediate limits.
				SetWindowLongW(m_hwnd,GWL_STYLE,style & ~TBS_AUTOTICKS);
				SendMessageW(m_hwnd,TBM_CLEARTICS,FALSE,0);
				SendMessageW(m_hwnd,TBM_SETRANGEMIN,FALSE,Integer(L"Min"));
				SendMessageW(m_hwnd,TBM_SETRANGEMAX,FALSE,Integer(L"Max"));
				SetWindowLongW(m_hwnd,GWL_STYLE,style);
				if(style & TBS_AUTOTICKS)
				{
					SendMessageW(m_hwnd,TBM_SETTICFREQ,Integer(L"Frequency"),0);
				}
				SendMessageW(m_hwnd,TBM_SETLINESIZE,0,Integer(L"LineSize"));
				SendMessageW(m_hwnd,TBM_SETPAGESIZE,0,Integer(L"PageSize"));
				SendMessageW(m_hwnd,TBM_SETTHUMBLENGTH,MulDiv(16,m_dpi,96),0);
			}
			SendMessageW(m_hwnd,TBM_SETPOS,TRUE,Integer(L"Position"));
		}
	}

	HRESULT CTrackBar::ApplyNative(PCWSTR name)
	{
		HRESULT hr;
		if(!lstrcmpW(name,L"Orientation") || !lstrcmpW(name,L"TickMarks") || !lstrcmpW(name,L"TickStyle"))
		{
			Check(ReplaceNative());
		}
		else
		{
			Check(Super::ApplyNative(name));
		}
	Cleanup:
		return hr;
	}

	HRESULT CTrackBar::ArrangeNative(const QuadooForm::Rect* bounds, BOOL changed)
	{
		HRESULT hr;
		Check(Super::ArrangeNative(bounds,changed));
		if(m_hwnd)
		{
			SendMessageW(m_hwnd,TBM_SETTHUMBLENGTH,MulDiv(16,m_dpi,96),0);
		}
	Cleanup:
		return hr;
	}

	HRESULT CTrackBar::NotifyPosition(PCWSTR eventName, INT position)
	{
		HRESULT hr = S_OK;
		QuadooForm::ContextMode mode;
		if(m_state == QuadooForm::Ready)
		{
			Check(m_context->GetMode(&mode));
			if(mode != QuadooForm::Design)
			{
				Check(Dispatch(eventName,NULL,position));
			}
		}
	Cleanup:
		return hr;
	}

	HRESULT CTrackBar::SetValue(UINT property, QuadooProperty::Type type, IJSONValue* value)
	{
		HRESULT hr;
		TStackRef<CControl> keepAlive(this);
		TStackRef<IJSONValue> normalized;
		TStackRef<IJSONValue> clamped;
		Check(CheckAlive());
		CheckIf(property >= static_cast<UINT>(m_values.Length()),DISP_E_MEMBERNOTFOUND);
		PCWSTR name = m_values[property].spec->name;
		if(lstrcmpW(name,L"Min") && lstrcmpW(name,L"Max") && lstrcmpW(name,L"Position") &&
			lstrcmpW(name,L"Frequency") && lstrcmpW(name,L"TickStyle") &&
			lstrcmpW(name,L"LineSize") && lstrcmpW(name,L"PageSize"))
		{
			Check(Super::SetValue(property,type,value));
			goto Cleanup;
		}
		CheckIf(type != m_values[property].spec->type &&
			!(type == QuadooProperty::Int && m_values[property].spec->type == QuadooProperty::Enum),DISP_E_TYPEMISMATCH);
		Check(NormalizeValue(m_values[property].spec,value,&normalized));
		INT number;
		Check(normalized->GetInteger(&number));
		INT minimum = !lstrcmpW(name,L"Min") ? number : Integer(L"Min");
		INT maximum = !lstrcmpW(name,L"Max") ? number : Integer(L"Max");
		INT frequency = !lstrcmpW(name,L"Frequency") ? number : Integer(L"Frequency");
		INT ticks = !lstrcmpW(name,L"TickStyle") ? number : Integer(L"TickStyle");
		Check(ValidateRange(minimum,maximum,frequency,ticks));
		if(!lstrcmpW(name,L"TickStyle"))
		{
			Check(Super::SetValue(property,type,normalized));
			goto Cleanup;
		}
		INT oldPosition = Integer(L"Position");
		INT position = !lstrcmpW(name,L"Position") ? number : oldPosition;
		position = max(minimum,min(maximum,position));
		if(position != oldPosition)
		{
			Check(JSONCreateInteger(position,&clamped));
		}
		if(!lstrcmpW(name,L"Position") && position != number)
		{
			normalized.Release();
			Check(JSONCreateInteger(position,&normalized));
		}
		CheckIfIgnore(!JSONCompare(m_values[property].value,normalized) && position == oldPosition,S_FALSE);
		// All allocation and validation precedes publication. Observers see the
		// new range and clamped position together, including during reentrancy.
		Check(SetStoredValue(name,normalized));
		Check(Dirty(name));
		if(position != oldPosition && lstrcmpW(name,L"Position"))
		{
			Check(SetStoredValue(L"Position",clamped));
			Check(Dirty(L"Position"));
		}
		if(position != oldPosition)
		{
			m_positionVersion++;
		}
		UINT version = m_positionVersion;
		Synchronize(lstrcmpW(name,L"Position") != 0);
		Check(FlushNotifications());
		if(version == m_positionVersion && position != oldPosition)
		{
			Check(NotifyPosition(L"OnChange",position));
		}
	Cleanup:
		return hr;
	}

	STDMETHODIMP CTrackBar::HandleMessage(HWND window, UINT message, WPARAM wp, LPARAM lp, BOOL* handled, LRESULT* result)
	{
		HRESULT hr;
		TStackRef<CTrackBar> keepAlive(this);
		CheckIf(!handled || !result,E_POINTER);
		*handled = FALSE;
		*result = 0;
		Check(CheckAlive());
		if(window == m_hwnd && reinterpret_cast<HWND>(lp) == window &&
			(message == WM_HSCROLL || message == WM_VSCROLL))
		{
			TStackRef<IJSONValue> value;
			INT position = static_cast<INT>(SendMessageW(window,TBM_GETPOS,0,0));
			*handled = TRUE;
			Check(JSONCreateInteger(position,&value));
			Check(SetNamedValue(L"Position",QuadooProperty::Int,value));
			if(LOWORD(wp) == TB_THUMBTRACK && m_state == QuadooForm::Ready &&
				m_hwnd == window && position == Integer(L"Position"))
			{
				Check(NotifyPosition(L"OnTracking",position));
			}
		}
		else
		{
			Check(Super::HandleMessage(window,message,wp,lp,handled,result));
		}
	Cleanup:
		return hr;
	}
}
