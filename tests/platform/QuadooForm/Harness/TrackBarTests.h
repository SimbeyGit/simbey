#include "ScrollMessageProbe.h"

static HRESULT TrackInteger(IQuadooComponent* control, PCWSTR name, INT* value)
{
	HRESULT hr;
	TStackRef<IQuadooProperties> properties;
	UINT index;
	Check(Property(control,name,&properties,&index));
	Check(properties->GetValueInt(index,value));
Cleanup:
	return hr;
}

class CTrackEvents : public CBaseUnknown, public IQuadooEventsBinder, public IQuadooDelegate
{
public:
	UINT changes;
	UINT tracking;
	BOOL reenter;
	BOOL destroy;
	CTrackEvents() : changes(0), tracking(0), reenter(FALSE), destroy(FALSE)
	{
	}
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IQuadooEventsBinder)
		UNK_INTERFACE(IQuadooDelegate)
	END_UNK_MAP
	STDMETHOD(BindEvent)(RSTRING, IQuadooDelegate** value)
	{
		*value = this;
		AddRef();
		return S_OK;
	}
	STDMETHOD(PostBind)(IQuadooControl*)
	{
		return S_OK;
	}
	STDMETHOD(Invoke)(IQuadooEventArgs* args)
	{
		HRESULT hr;
		CRString name;
		TStackRef<IQuadooComponent> sender;
		INT position;
		INT stored;
		Check(args->GetEventName(&name));
		Check(args->GetSender(&sender));
		Check(args->GetInt(0,&position));
		Check(TrackInteger(sender,L"Position",&stored));
		REQUIRE(stored == position);
		if(name == RSTRING_CAST(L"OnChange"))
		{
			changes++;
			if(reenter)
			{
				reenter = FALSE;
				Check(SetInt(sender,L"Position",2));
			}
			if(destroy)
			{
				destroy = FALSE;
				Check(sender->Destroy());
			}
		}
		else
		{
			REQUIRE(name == RSTRING_CAST(L"OnTracking"));
			tracking++;
		}
	Cleanup:
		return hr;
	}
};

static HRESULT TrackBarNativeTests()
{
	HRESULT hr;
	TStackRef<IQuadooControlRegistry> registry;
	TStackRef<IQuadooControlFactory> factory;
	TStackRef<IQuadooFactoryLifetime> lifetime;
	TStackRef<IQuadooPaletteIcon> palette;
	TStackRef<CTrackEvents> events;
	TStackRef<IQuadooConstructionContext> context;
	TStackRef<IJSONObject> definition;
	TStackRef<IJSONObject> saved;
	TStackRef<IJSONObject> again;
	TStackRef<IQuadooControl> form;
	TStackRef<IQuadooControl> copy;
	TStackRef<IQuadooControlContainer> container;
	TStackRef<IQuadooControl> track;
	TStackRef<IQuadooWinControl> native;
	TStackRef<IQuadooLayoutControl> layout;
	TStackRef<IQuadooFormSerializer> serializer;
	HICON icon = NULL;
	HWND window;
	UINT before;
	UINT after;
	INT value;
	Check(TrackBarScrollRoutingTests());
	Check(QuadooGetControlRegistry(&registry));
	Check(registry->FindFactory(RSTRING_CAST(L"TrackBar"),&factory));
	Check(factory->QueryInterface(&lifetime));
	Check(factory->QueryInterface(&palette));
	Check(lifetime->GetLiveCount(&before));
	Check(palette->GetPaletteIcon(20,20,&icon));
	{
		ICONINFO info = {0};
		BITMAP bitmap;
		REQUIRE(GetIconInfo(icon,&info));
		BOOL valid = GetObject(info.hbmColor,sizeof(bitmap),&bitmap) && bitmap.bmWidth == 20 && bitmap.bmHeight == 20;
		DeleteObject(info.hbmColor);
		DeleteObject(info.hbmMask);
		REQUIRE(valid);
	}
	DestroyIcon(icon);
	icon = NULL;
	events.Attach(__new CTrackEvents);
	CheckAlloc(events);
	Check(Context(96,events,&context,registry));
	Check(Parse(L"{\"type\":\"Form\",\"name\":\"TrackForm\",\"children\":[{\"type\":\"TrackBar\",\"name\":\"Track\",\"events\":{\"OnChange\":\"Changed\",\"OnTracking\":\"Tracking\"}},{\"type\":\"Panel\",\"name\":\"Plain\",\"properties\":{\"Top\":60},\"children\":[{\"type\":\"TrackBar\",\"name\":\"Nested\"}]},{\"type\":\"ScrollingPanel\",\"name\":\"Scroll\",\"properties\":{\"Top\":120,\"Width\":100,\"Height\":80},\"children\":[{\"type\":\"TrackBar\",\"name\":\"Scrolling\",\"properties\":{\"Width\":200,\"Left\":20}}]}]}",&definition));
	Check(QuadooCreateControl(context,NULL,definition,&form));
	Check(form->QueryInterface(&container));
	Check(container->FindControl(RSTRING_CAST(L"Track"),&track));
	Check(track->QueryInterface(&native));
	Check(native->GetHandle(&window));
	REQUIRE(events->changes == 0 && events->tracking == 0);
	REQUIRE(SendMessageW(window,TBM_GETRANGEMIN,0,0) == 0 && SendMessageW(window,TBM_GETRANGEMAX,0,0) == 10);
	REQUIRE(SendMessageW(window,TBM_GETPOS,0,0) == 0);
	REQUIRE((GetWindowLongW(window,GWL_STYLE) & (WS_TABSTOP | TBS_AUTOTICKS)) == (WS_TABSTOP | TBS_AUTOTICKS));
	REQUIRE(SendMessageW(window,TBM_GETNUMTICS,0,0) == 11);
	{
		const IID* paths[] = {&__uuidof(IQuadooControl),&__uuidof(IQuadooWinControl),&__uuidof(IQuadooProperties),&__uuidof(IQuadooMessageHandler)};
		Check(CheckCOMIdentity(track,paths,ARRAYSIZE(paths)));
	}
	Check(SetInt(track,L"Position",5));
	REQUIRE(SetInt(track,L"Position",5) == S_FALSE && events->changes == 1);
	Check(SetInt(track,L"Max",4));
	Check(TrackInteger(track,L"Position",&value));
	REQUIRE(value == 4 && events->changes == 2 && SendMessageW(window,TBM_GETPOS,0,0) == 4);
	REQUIRE(SetInt(track,L"Min",5) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"Frequency",0) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"LineSize",0) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"PageSize",0) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"Orientation",2) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"TickMarks",3) == E_INVALIDARG);
	SendMessageW(window,TBM_SETPOS,TRUE,3);
	SendMessageW(GetParent(window),WM_HSCROLL,MAKEWPARAM(TB_THUMBTRACK,0xffff),reinterpret_cast<LPARAM>(window));
	REQUIRE(events->changes == 3 && events->tracking == 1);
	SendMessageW(GetParent(window),WM_HSCROLL,TB_THUMBPOSITION,reinterpret_cast<LPARAM>(window));
	SendMessageW(GetParent(window),WM_HSCROLL,TB_ENDTRACK,reinterpret_cast<LPARAM>(window));
	REQUIRE(events->changes == 3 && events->tracking == 1);
	SendMessageW(window,WM_KEYDOWN,VK_RIGHT,0);
	Check(TrackInteger(track,L"Position",&value));
	REQUIRE(value == 4 && events->changes == 4);
	events->reenter = TRUE;
	Check(SetInt(track,L"Position",1));
	Check(TrackInteger(track,L"Position",&value));
	REQUIRE(value == 2 && events->changes == 6);
	Check(SetInt(track,L"Frequency",1000));
	Check(SetInt(track,L"Min",-100000));
	Check(SetInt(track,L"Max",250000));
	Check(SetInt(track,L"Position",175000));
	SendMessageW(window,TBM_SETPOS,FALSE,175001);
	SendMessageW(GetParent(window),WM_HSCROLL,MAKEWPARAM(TB_THUMBPOSITION,1),reinterpret_cast<LPARAM>(window));
	Check(TrackInteger(track,L"Position",&value));
	REQUIRE(value == 175001);
	Check(SetInt(track,L"LineSize",5));
	Check(SetInt(track,L"PageSize",25));
	REQUIRE(SendMessageW(window,TBM_GETLINESIZE,0,0) == 5 && SendMessageW(window,TBM_GETPAGESIZE,0,0) == 25);
	Check(SetInt(track,L"Orientation",1));
	Check(SetInt(track,L"TickMarks",2));
	Check(native->GetHandle(&window));
	REQUIRE((GetWindowLongW(window,GWL_STYLE) & (TBS_VERT | TBS_BOTH)) == (TBS_VERT | TBS_BOTH));
	REQUIRE(SendMessageW(window,TBM_GETPOS,0,0) == 175001);
	Check(SetInt(track,L"TickStyle",0));
	Check(native->GetHandle(&window));
	REQUIRE(GetWindowLongW(window,GWL_STYLE) & TBS_NOTICKS);
	Check(SetInt(track,L"Frequency",1));
	Check(SetInt(track,L"Max",1000000000));
	REQUIRE(SendMessageW(window,TBM_GETRANGEMAX,0,0) == 1000000000 && SendMessageW(window,TBM_GETNUMTICS,0,0) <= 2);
	Check(SetInt(track,L"Max",250000));
	REQUIRE(SetInt(track,L"Min",INT_MIN) == E_INVALIDARG);
	REQUIRE(SetInt(track,L"Max",INT_MAX) == E_INVALIDARG);
	Check(form->QueryInterface(&layout));
	for(UINT dpi = 96; dpi <= 192; dpi += 48)
	{
		QuadooForm::Rect bounds = {0,0,400,300};
		QuadooForm::Rect effective;
		RECT rectangle;
		Check(layout->Arrange(&bounds,dpi));
		Check(track->GetEffectiveBounds(&effective));
		REQUIRE(GetWindowRect(window,&rectangle));
		REQUIRE(rectangle.right - rectangle.left == MulDiv(effective.Width,dpi,96));
		REQUIRE(SendMessageW(window,TBM_GETTHUMBLENGTH,0,0) == MulDiv(16,dpi,96));
		REQUIRE(SendMessageW(window,TBM_GETPOS,0,0) == 175001);
	}
	// Both ordinary and scrolling native child hosts must forward notifications.
	static PCWSTR const children[] = {L"Nested",L"Scrolling"};
	for(UINT n = 0; n < ARRAYSIZE(children); n++)
	{
		TStackRef<IQuadooControl> child;
		TStackRef<IQuadooWinControl> childWindow;
		TStackRef<IQuadooControlContainer> parent;
		TStackRef<IQuadooScrollable> scroll;
		QuadooForm::Point beforeScroll = {0,0};
		QuadooForm::Point afterScroll = {0,0};
		HWND handle;
		Check(container->FindControl(RSTRING_CAST(children[n]),&child));
		Check(child->GetParent(&parent));
		if(SUCCEEDED(parent->QueryInterface(&scroll)))
		{
			Check(scroll->GetScrollPosition(&beforeScroll));
		}
		Check(child->QueryInterface(&childWindow));
		Check(childWindow->GetHandle(&handle));
		SendMessageW(handle,TBM_SETPOS,FALSE,7);
		SendMessageW(GetParent(handle),WM_VSCROLL,TB_THUMBTRACK,reinterpret_cast<LPARAM>(handle));
		Check(TrackInteger(child,L"Position",&value));
		REQUIRE(value == 7);
		if(scroll)
		{
			Check(scroll->GetScrollPosition(&afterScroll));
			REQUIRE(beforeScroll.X == afterScroll.X && beforeScroll.Y == afterScroll.Y);
		}
	}
	Check(QuadooGetFormSerializer(&serializer));
	Check(serializer->Serialize(form,&saved));
	UINT changes = events->changes;
	Check(QuadooCreateControl(context,NULL,saved,&copy));
	REQUIRE(events->changes == changes);
	Check(serializer->Serialize(copy,&again));
	REQUIRE(!JSONCompareObjects(saved,again));
	Check(copy->Destroy());
	copy.Release();
	events->destroy = TRUE;
	SendMessageW(window,TBM_SETPOS,FALSE,2);
	UINT tracking = events->tracking;
	SendMessageW(GetParent(window),WM_VSCROLL,TB_THUMBTRACK,reinterpret_cast<LPARAM>(window));
	REQUIRE(!IsWindow(window) && events->tracking == tracking);
	REQUIRE(SetInt(track,L"Position",3) == QuadooForm::EDestroyed);
	Check(form->Destroy());
	track.Release();
	native.Release();
	Check(lifetime->GetLiveCount(&after));
	REQUIRE(after == before);
	definition.Release();
	Check(Parse(L"{\"type\":\"Form\",\"name\":\"InvalidTrack\",\"children\":[{\"type\":\"TrackBar\",\"properties\":{\"Min\":10,\"Max\":5}}]}",&definition));
	REQUIRE(QuadooCreateControl(context,NULL,definition,&copy) == E_INVALIDARG && !copy);
	definition.Release();
	Check(Parse(L"{\"type\":\"Form\",\"name\":\"InvalidTicks\",\"children\":[{\"type\":\"TrackBar\",\"properties\":{\"Max\":10000000}}]}",&definition));
	REQUIRE(QuadooCreateControl(context,NULL,definition,&copy) == E_INVALIDARG && !copy);
	Check(lifetime->GetLiveCount(&after));
	REQUIRE(after == before);
	definition.Release();
	Check(Parse(L"{\"type\":\"Form\",\"name\":\"LoadedTrackRanges\",\"children\":[{\"type\":\"TrackBar\",\"name\":\"Clamped\",\"properties\":{\"Min\":200,\"Max\":300,\"Position\":-1},\"events\":{\"OnChange\":\"Changed\"}},{\"type\":\"TrackBar\",\"name\":\"Negative\",\"properties\":{\"Min\":-2000000000,\"Max\":-1999999900,\"Position\":-1999999950}},{\"type\":\"TrackBar\",\"name\":\"Fixed\",\"properties\":{\"Min\":2,\"Max\":2,\"Position\":7}}]}",&definition));
	changes = events->changes;
	Check(QuadooCreateControl(context,NULL,definition,&copy));
	{
		TStackRef<IQuadooControlContainer> loaded;
		Check(copy->QueryInterface(&loaded));
		static PCWSTR const names[] = {L"Clamped",L"Negative",L"Fixed"};
		static const INT positions[] = {200,-1999999950,2};
		for(UINT n = 0; n < ARRAYSIZE(names); n++)
		{
			TStackRef<IQuadooControl> child;
			TStackRef<IQuadooWinControl> childWindow;
			HWND handle;
			Check(loaded->FindControl(RSTRING_CAST(names[n]),&child));
			Check(TrackInteger(child,L"Position",&value));
			Check(child->QueryInterface(&childWindow));
			Check(childWindow->GetHandle(&handle));
			REQUIRE(value == positions[n] && SendMessageW(handle,TBM_GETPOS,0,0) == value);
		}
	}
	REQUIRE(events->changes == changes);
	Check(copy->Destroy());
	copy.Release();
	Check(lifetime->GetLiveCount(&after));
	REQUIRE(after == before);
	hr = S_OK;
Cleanup:
	if(icon)
	{
		DestroyIcon(icon);
	}
	if(copy)
	{
		copy->Destroy();
	}
	if(form)
	{
		form->Destroy();
	}
	return hr;
}
