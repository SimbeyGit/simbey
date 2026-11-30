// A public-interface-only control with a deliberately unrelated window class.
// It borrows a standard descriptor implementation so this test stays focused on
// routing, rather than introducing another property-storage implementation.
class CScrollMessageProbe : public CBaseUnknown, public IQuadooWinControl, public IQuadooMessageHandler
{
	TStackRef<IQuadooProperties> m_properties;
	IQuadooControlContainer* m_parent;
	HWND m_window;
	GUID m_id;
	QuadooForm::ComponentState m_state;
	QuadooForm::Rect m_bounds;
public:
	UINT messages;
	BOOL accept;
	CScrollMessageProbe() : m_parent(NULL), m_window(NULL), m_state(QuadooForm::Ready), messages(0), accept(TRUE)
	{
		ZeroMemory(&m_bounds,sizeof(m_bounds));
	}
	~CScrollMessageProbe()
	{
		Destroy();
	}
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IQuadooComponent)
		UNK_INTERFACE(IQuadooControl)
		UNK_INTERFACE(IQuadooWinControl)
		UNK_INTERFACE(IQuadooMessageHandler)
	END_UNK_MAP
	HRESULT Initialize(IQuadooControlContainer* parent, IQuadooComponent* metadataSource)
	{
		HRESULT hr;
		TStackRef<IQuadooChildWindowHost> nativeHost;
		HWND host;
		m_parent = parent;
		Check(CoCreateGuid(&m_id));
		Check(metadataSource->GetProperties(&m_properties));
		Check(parent->QueryInterface(&nativeHost));
		Check(nativeHost->GetChildHostHandle(&host));
		m_window = CreateWindowExW(0,L"STATIC",L"",WS_CHILD,0,0,1,1,host,NULL,GetModuleHandle(NULL),NULL);
		CheckIf(!m_window,HrEnsureLastError());
		Check(parent->RegisterControl(this));
	Cleanup:
		return hr;
	}
	STDMETHOD(GetID)(GUID* id)
	{
		*id = m_id;
		return S_OK;
	}
	STDMETHOD(GetName)(RSTRING* name)
	{
		return RStrCreateW(LSP(L"ScrollProbe"),name);
	}
	STDMETHOD(SetName)(RSTRING)
	{
		return E_NOTIMPL;
	}
	STDMETHOD(GetTypeName)(RSTRING* name)
	{
		return RStrCreateW(LSP(L"ScrollProbe"),name);
	}
	STDMETHOD(GetProperties)(IQuadooProperties** properties)
	{
		return m_properties.CopyTo(properties);
	}
	STDMETHOD(GetState)(QuadooForm::ComponentState* state)
	{
		*state = m_state;
		return S_OK;
	}
	STDMETHOD(Destroy)()
	{
		HRESULT hr = S_FALSE;
		if(m_state < QuadooForm::Destroying)
		{
			m_state = QuadooForm::Destroying;
			hr = m_parent ? m_parent->UnregisterControl(this) : S_OK;
			if(hr == HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
			{
				hr = S_OK;
			}
			if(m_window)
			{
				DestroyWindow(m_window);
				m_window = NULL;
			}
			m_parent = NULL;
			m_state = QuadooForm::Destroyed;
		}
		return hr;
	}
	STDMETHOD(GetParent)(IQuadooControlContainer** parent)
	{
		*parent = m_parent;
		if(*parent)
		{
			(*parent)->AddRef();
		}
		return S_OK;
	}
	STDMETHOD(GetBounds)(QuadooForm::Rect* bounds)
	{
		*bounds = m_bounds;
		return S_OK;
	}
	STDMETHOD(SetBounds)(const QuadooForm::Rect* bounds)
	{
		m_bounds = *bounds;
		return S_OK;
	}
	STDMETHOD(GetEffectiveBounds)(QuadooForm::Rect* bounds)
	{
		return GetBounds(bounds);
	}
	STDMETHOD(GetVisible)(BOOL* visible)
	{
		*visible = FALSE;
		return S_OK;
	}
	STDMETHOD(SetVisible)(BOOL visible)
	{
		ShowWindow(m_window,visible ? SW_SHOWNA : SW_HIDE);
		return S_OK;
	}
	STDMETHOD(GetEnabled)(BOOL* enabled)
	{
		*enabled = IsWindowEnabled(m_window);
		return S_OK;
	}
	STDMETHOD(SetEnabled)(BOOL enabled)
	{
		EnableWindow(m_window,enabled);
		return S_OK;
	}
	STDMETHOD(GetHandle)(HWND* window)
	{
		*window = m_window;
		return S_OK;
	}
	STDMETHOD(SetFocus)()
	{
		::SetFocus(m_window);
		return S_OK;
	}
	STDMETHOD(GetTabOrder)(INT* order)
	{
		*order = 0;
		return S_OK;
	}
	STDMETHOD(SetTabOrder)(INT)
	{
		return S_OK;
	}
	STDMETHOD(HandleMessage)(HWND window, UINT message, WPARAM, LPARAM lp, BOOL* handled, LRESULT* result)
	{
		*handled = FALSE;
		*result = 0;
		if(window == m_window && reinterpret_cast<HWND>(lp) == window &&
			(message == WM_HSCROLL || message == WM_VSCROLL))
		{
			messages++;
			*handled = accept;
			*result = accept ? 0x1234 : 0;
		}
		return S_OK;
	}
};

static HRESULT TrackBarScrollRoutingTests()
{
	HRESULT hr;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooForm> form;
	TStackRef<IQuadooControl> source;
	TStackRef<CScrollMessageProbe> probe;
	HWND parent;
	HWND child;
	Check(Parse(L"{\"type\":\"Form\",\"name\":\"ScrollRouting\",\"children\":[{\"type\":\"TrackBar\",\"name\":\"Metadata\"}]}",&definition));
	Check(QuadooCreateForm(NULL,NULL,definition,&form));
	Check(form->FindControl(RSTRING_CAST(L"Metadata"),&source));
	probe.Attach(__new CScrollMessageProbe);
	CheckAlloc(probe);
	Check(probe->Initialize(form,source));
	Check(form->GetHandle(&parent));
	Check(probe->GetHandle(&child));
	REQUIRE(SendMessageW(parent,WM_HSCROLL,TB_LINEUP,reinterpret_cast<LPARAM>(child)) == 0x1234);
	REQUIRE(SendMessageW(parent,WM_VSCROLL,TB_LINEDOWN,reinterpret_cast<LPARAM>(child)) == 0x1234 && probe->messages == 2);
	probe->accept = FALSE;
	REQUIRE(SendMessageW(parent,WM_HSCROLL,TB_THUMBTRACK,reinterpret_cast<LPARAM>(child)) == 0 && probe->messages == 3);
	SendMessageW(parent,WM_VSCROLL,TB_LINEUP,reinterpret_cast<LPARAM>(parent));
	SendMessageW(parent,WM_HSCROLL,TB_LINEUP,0);
	REQUIRE(probe->messages == 3);
	Check(probe->Destroy());
	REQUIRE(!IsWindow(child));
	Check(form->Destroy());
Cleanup:
	if(probe)
	{
		probe->Destroy();
	}
	if(form)
	{
		form->Destroy();
	}
	return hr;
}
