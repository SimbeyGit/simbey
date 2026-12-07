#include "WebBrowserPage.h"
#include <mshtmdid.h>
#include <IDispIds.h>
#include <wininet.h>
#include <shlwapi.h>
#include "Library\Util\StackBSTR.h"

namespace QF
{
	static const UINT ClosePageMessage = WM_APP + 1;
	static const WCHAR CleanupClass[] = L"QuadooForm.WebBrowserCleanup";
	static const WCHAR FormEncoding[] = L"application/x-www-form-urlencoded";

	static BOOL IsWebURL(PCWSTR url)
	{
		return url && (!StrCmpNIW(url, L"http://", StaticLength(L"http://")) ||
			!StrCmpNIW(url, L"https://", StaticLength(L"https://")));
	}

	static BOOL Origin(PCWSTR url, URL_COMPONENTSW* parts)
	{
		ZeroMemory(parts, sizeof(*parts));
		parts->dwStructSize = sizeof(*parts);
		parts->dwHostNameLength = 1;
		parts->dwUserNameLength = 1;
		parts->dwPasswordLength = 1;
		return IsWebURL(url) && InternetCrackUrlW(url, 0, 0, parts) && parts->dwHostNameLength &&
			!parts->dwUserNameLength && !parts->dwPasswordLength;
	}

	static BOOL SameOrigin(PCWSTR first, PCWSTR second)
	{
		URL_COMPONENTSW a;
		URL_COMPONENTSW b;
		return Origin(first, &a) && Origin(second, &b) && a.nScheme == b.nScheme && a.nPort == b.nPort &&
			a.dwHostNameLength == b.dwHostNameLength &&
			!StrCmpNIW(a.lpszHostName, b.lpszHostName, a.dwHostNameLength);
	}

	static BOOL IsHTMLMime(PCWSTR value)
	{
		if(!value)
			return FALSE;
		while(*value == L' ' || *value == L'\t')
			value++;
		const UINT length = StaticLength(L"text/html");
		return !StrCmpNIW(value, L"text/html", length) &&
			(!value[length] || value[length] == L';' || value[length] == L' ' ||
				value[length] == L'\t' || value[length] == L'\r' || value[length] == L'\n');
	}

	static PCWSTR ResponseHeader(PCWSTR headers, PCWSTR name, UINT length)
	{
		while(headers && *headers)
		{
			if(!StrCmpNIW(headers, name, length))
				return headers + length;
			headers = StrChrW(headers, L'\n');
			if(headers)
				headers++;
		}
		return NULL;
	}

	static BOOL EventCancelled(IHTMLEventObj* event);

	static BOOL HasCachedBody(PCWSTR url)
	{
		BOOL found = FALSE;
		DWORD bytes = 0;
		GetUrlCacheEntryInfoW(url, NULL, &bytes);
		if(bytes >= sizeof(INTERNET_CACHE_ENTRY_INFOW))
		{
			PBYTE buffer = __new BYTE[bytes];
			if(buffer)
			{
				INTERNET_CACHE_ENTRY_INFOW* entry = reinterpret_cast<INTERNET_CACHE_ENTRY_INFOW*>(buffer);
				found = GetUrlCacheEntryInfoW(url, entry, &bytes) && (entry->dwSizeLow || entry->dwSizeHigh) &&
					entry->lpszLocalFileName && GetFileAttributesW(entry->lpszLocalFileName) != INVALID_FILE_ATTRIBUTES;
				__delete_array buffer;
			}
		}
		return found;
	}

	CBrowserRequest::CBrowserRequest(RSTRING source, BOOL isInline) :
		text(source),
		inlineHTML(isInline)
	{
		ZeroMemory(&request, sizeof(request));
		request.cbSize = sizeof(request);
	}

	CBrowserRequest::~CBrowserRequest()
	{
		ReleaseBindInfo(&request);
	}

	class CBrowserBind : public CBaseUnknown, public IBindStatusCallback, public IHttpNegotiate
	{
		CBrowserPage* m_page;
		TStackRef<IBinding> m_binding;
		TStackRef<CBrowserRequest> m_request;

	public:
		IMP_BASE_UNKNOWN
		BEGIN_UNK_MAP
			UNK_INTERFACE(IBindStatusCallback)
			UNK_INTERFACE(IHttpNegotiate)
		END_UNK_MAP

		CBrowserBind(CBrowserPage* page, CBrowserRequest* request) :
			m_page(page),
			m_request(request)
		{
		}

		VOID Disconnect()
		{
			TStackRef<IBinding> binding;
			m_page = NULL;
			binding.Attach(m_binding.Detach());
			if(binding)
				binding->Abort();
		}

		STDMETHOD(OnStartBinding)(DWORD, IBinding* binding)
		{
			if(!m_page || !m_page->IsCurrent())
				return E_ABORT;
			m_binding = binding;
			return S_OK;
		}

		STDMETHOD(GetPriority)(LONG*)
		{
			return E_NOTIMPL;
		}

		STDMETHOD(OnLowResource)(DWORD)
		{
			return S_OK;
		}

		STDMETHOD(OnProgress)(ULONG, ULONG, ULONG status, LPCWSTR text)
		{
			if(!m_page || !m_page->IsCurrent())
				return E_ABORT;
			switch(status)
			{
			case BINDSTATUS_REDIRECTING:
				m_page->m_http = 0;
				m_page->m_htmlMime = FALSE;
				m_page->m_cached = FALSE;
				if(!IsWebURL(text) || (m_request->request.dwBindVerb == BINDVERB_POST &&
					!SameOrigin(m_request->text.c_wstr(), text)))
				{
					m_page->m_error = E_ACCESSDENIED;
					return E_ABORT;
				}
				m_page->m_hadCache = HasCachedBody(text);
				break;
			case BINDSTATUS_USINGCACHEDCOPY:
				m_page->m_cached = TRUE;
				break;
			case BINDSTATUS_MIMETYPEAVAILABLE:
			case BINDSTATUS_VERIFIEDMIMETYPEAVAILABLE:
				m_page->m_htmlMime = IsHTMLMime(text);
				if(status == BINDSTATUS_VERIFIEDMIMETYPEAVAILABLE && !m_page->m_htmlMime)
				{
					m_page->m_error = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
					return E_ABORT;
				}
				break;
			}
			return S_OK;
		}

		STDMETHOD(OnStopBinding)(HRESULT result, LPCWSTR)
		{
			TStackRef<CBrowserBind> alive(this);
			m_binding.Release();
			if(m_page)
			{
				CBrowserPage::Call call(m_page);
				m_page->m_transport = result;
				m_page->m_transportDone = TRUE;
				m_page->Notify();
			}
			return S_OK;
		}

		STDMETHOD(GetBindInfo)(DWORD* flags, BINDINFO* info)
		{
			*flags = BINDF_ASYNCHRONOUS | BINDF_ASYNCSTORAGE;
			return m_request->request.dwBindVerb == BINDVERB_POST ? CopyBindInfo(&m_request->request, info) : S_OK;
		}

		STDMETHOD(OnDataAvailable)(DWORD, DWORD, FORMATETC*, STGMEDIUM*)
		{
			return S_OK;
		}

		STDMETHOD(OnObjectAvailable)(REFIID, IUnknown* object)
		{
			if(!m_page || !m_page->IsCurrent())
				return E_ABORT;
			CBrowserPage::Call call(m_page);
			HRESULT result = m_page->AcceptObject(object);
			if(FAILED(result))
				m_page->m_error = result;
			m_page->Notify();
			return result;
		}

		STDMETHOD(BeginningTransaction)(LPCWSTR url, LPCWSTR, DWORD, LPWSTR* headers)
		{
			HRESULT hr = S_OK;
			*headers = NULL;
			if(m_page && url)
				m_page->m_hadCache = HasCachedBody(url);
			if(m_request->request.dwBindVerb == BINDVERB_POST)
			{
				static const WCHAR contentType[] = L"Content-Type: application/x-www-form-urlencoded\r\n";
				*headers = static_cast<LPWSTR>(CoTaskMemAlloc(sizeof(contentType)));
				CheckAlloc(*headers);
				CopyMemory(*headers, contentType, sizeof(contentType));
			}
		Cleanup:
			return hr;
		}

		STDMETHOD(OnResponse)(DWORD code, LPCWSTR headers, LPCWSTR, LPWSTR* additional)
		{
			if(additional)
				*additional = NULL;
			if(!m_page || !m_page->IsCurrent())
				return E_ABORT;
			m_page->m_http = code;
			if(code >= 400)
				return E_ABORT;
			if(code == 304 && !m_page->m_hadCache)
			{
				m_page->m_error = HRESULT_FROM_WIN32(ERROR_NO_DATA);
				return E_ABORT;
			}
			if(code >= 200 && code < 300 && code != 204)
			{
				PCWSTR mime = ResponseHeader(headers, L"Content-Type:", StaticLength(L"Content-Type:"));
				PCWSTR disposition = ResponseHeader(headers, L"Content-Disposition:", StaticLength(L"Content-Disposition:"));
				if(disposition || (mime && !IsHTMLMime(mime)))
				{
					m_page->m_error = HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED);
					return E_ABORT;
				}
				if(mime)
					m_page->m_htmlMime = TRUE;
			}
			return S_OK;
		}
	};

	class CBrowserEvents : public CBaseUnknown, public IDispatch
	{
		CBrowserPage* m_page;
		TStackRef<IHTMLFormElement> m_form;

	public:
		IMP_BASE_UNKNOWN
		BEGIN_UNK_MAP
			UNK_INTERFACE(IDispatch)
			if(riid == (m_form ? DIID_HTMLFormElementEvents2 : DIID_HTMLDocumentEvents2))
			{
				*ppvObj = static_cast<IDispatch*>(this);
				CBaseUnknown::AddRef();
				goto exit;
			}
		END_UNK_MAP

		CBrowserEvents(CBrowserPage* page, IHTMLFormElement* form = NULL) :
			m_page(page),
			m_form(form)
		{
		}

		VOID Disconnect()
		{
			m_page = NULL;
		}

		STDMETHOD(GetTypeInfoCount)(UINT*)
		{
			return E_NOTIMPL;
		}

		STDMETHOD(GetTypeInfo)(UINT, LCID, ITypeInfo**)
		{
			return E_NOTIMPL;
		}

		STDMETHOD(GetIDsOfNames)(REFIID, LPOLESTR*, UINT, LCID, DISPID*)
		{
			return E_NOTIMPL;
		}

		STDMETHOD(Invoke)(DISPID id, REFIID, LCID, WORD, DISPPARAMS* parameters, VARIANT* result, EXCEPINFO*, UINT*)
		{
			TStackRef<CBrowserEvents> alive(this);
			if(result)
			{
				VariantInit(result);
				result->vt = VT_BOOL;
				result->boolVal = VARIANT_TRUE;
			}
			if(!m_page || !m_page->IsCurrent())
				return S_OK;
			CBrowserPage* page = m_page;
			CBrowserPage::Call call(page);
			if(!m_form && id == DISPID_HTMLDOCUMENTEVENTS2_ONREADYSTATECHANGE)
			{
				page->Notify();
				return S_OK;
			}
			if(!m_form && id == DISPID_HTMLDOCUMENTEVENTS2_ONPROPERTYCHANGE && page->m_ready)
			{
				page->m_formsDirty = TRUE;
				page->Notify();
			}
			const BOOL submitting = m_form && id == DISPID_HTMLFORMELEMENTEVENTS2_ONSUBMIT;
			const BOOL clicking = !m_form && id == DISPID_HTMLDOCUMENTEVENTS2_ONCLICK;
			if(!submitting && !clicking)
				return S_OK;
			TStackRef<IHTMLEventObj> event;
			if(parameters && parameters->cArgs && parameters->rgvarg[0].vt == VT_DISPATCH && parameters->rgvarg[0].pdispVal)
				parameters->rgvarg[0].pdispVal->QueryInterface(IID_PPV_ARGS(&event));
			if(!event && page->m_document)
			{
				TStackRef<IHTMLWindow2> window;
				if(SUCCEEDED(page->m_document->get_parentWindow(&window)) && window)
					window->get_event(&event);
			}
			BOOL cancel = submitting;
			HRESULT status = clicking ? page->Click(event, &cancel) : page->Submit(m_form, event, &cancel);
			if(FAILED(status) || !page->IsCurrent() || EventCancelled(event))
				cancel = TRUE;
			if(cancel && event)
			{
				VARIANT value;
				VariantInit(&value);
				value.vt = VT_BOOL;
				value.boolVal = VARIANT_FALSE;
				event->put_returnValue(value);
			}
			if(result)
			{
				VariantInit(result);
				result->vt = VT_BOOL;
				result->boolVal = cancel ? VARIANT_FALSE : VARIANT_TRUE;
			}
			return S_OK;
		}
	};

	CBrowserPage::Call::Call(CBrowserPage* page) :
		m_page(page)
	{
		page->AddRef();
		page->m_calls++;
	}

	CBrowserPage::Call::~Call()
	{
		if(!--m_page->m_calls)
		{
			if(m_page->m_notifyAfterCall)
			{
				m_page->m_notifyAfterCall = FALSE;
				m_page->Notify();
			}
			if(!m_page->m_owner && m_page->m_cleanupWindow)
				PostMessageW(m_page->m_cleanupWindow, ClosePageMessage, 0, 0);
		}
		m_page->Release();
	}

	CBrowserPage::CBrowserPage(CWebBrowser* owner, UINT_PTR generation, CBrowserRequest* request) :
		m_owner(owner),
		m_generation(generation),
		m_request(request),
		m_cookie(0),
		m_http(0),
		m_transport(E_PENDING),
		m_error(S_OK),
		m_calls(0),
		m_inputDepth(0),
		m_inputUsed(FALSE),
		m_notifyAfterCall(FALSE),
		m_oleInitialized(FALSE),
		m_transportDone(FALSE),
		m_cached(FALSE),
		m_hadCache(FALSE),
		m_htmlMime(FALSE),
		m_activated(FALSE),
		m_ready(FALSE),
		m_formsDirty(FALSE),
		m_closing(FALSE),
		m_inputWindow(NULL),
		m_cleanupWindow(NULL)
	{
	}

	CBrowserPage::~CBrowserPage()
	{
		Assert(!m_cleanupWindow && !m_oleInitialized);
	}

	BOOL CBrowserPage::IsCurrent() const
	{
		return m_owner && m_owner->Current(const_cast<CBrowserPage*>(this));
	}

	VOID CBrowserPage::Notify()
	{
		if(m_owner)
			m_owner->Schedule();
	}

	LRESULT CALLBACK CBrowserPage::CleanupProc(HWND window, UINT message, WPARAM wp, LPARAM lp)
	{
		CBrowserPage* page = reinterpret_cast<CBrowserPage*>(GetWindowLongPtrW(window, GWLP_USERDATA));
		if(message == WM_NCCREATE)
		{
			page = static_cast<CBrowserPage*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
			SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(page));
			page->AddRef();
		}
		else if(page && message == ClosePageMessage)
		{
			if(!page->m_calls && !page->m_owner)
				page->Close();
			return 0;
		}
		else if(page && message == WM_NCDESTROY)
		{
			SetWindowLongPtrW(window, GWLP_USERDATA, 0);
			page->Release();
		}
		return DefWindowProcW(window, message, wp, lp);
	}

	HRESULT CBrowserPage::OpenCleanupWindow()
	{
		HRESULT hr = S_OK;
		WNDCLASSW info = {0};
		info.lpfnWndProc = CleanupProc;
		info.hInstance = g_hInstance;
		info.lpszClassName = CleanupClass;
		if(!RegisterClassW(&info))
		{
			DWORD error = GetLastError();
			CheckIf(error != ERROR_CLASS_ALREADY_EXISTS, HRESULT_FROM_WIN32(error));
		}
		m_cleanupWindow = CreateWindowExW(0, CleanupClass, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, g_hInstance, this);
		CheckIfGetLastError(!m_cleanupWindow);
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::Open(HWND window)
	{
		HRESULT hr;
		Call call(this);
		m_hwndHost = window;
		Check(OleInitialize(NULL));
		m_oleInitialized = TRUE;
		Check(OpenCleanupWindow());
		Check(m_request->inlineHTML ? LoadHTML() : LoadURL());
	Cleanup:
		return hr;
	}

	VOID CBrowserPage::ClearPermission()
	{
		m_permittedForm.Release();
		m_permittedURL = static_cast<RSTRING>(NULL);
	}

	VOID CBrowserPage::Retire()
	{
		m_owner = NULL;
		ClearPermission();
		if(!m_calls)
			Close();
	}

	VOID CBrowserPage::Close()
	{
		TStackRef<CBrowserPage> alive(this);
		if(m_closing)
			return;
		m_closing = TRUE;
		if(m_inputWindow)
		{
			RemoveWindowSubclass(m_inputWindow, InputProc, reinterpret_cast<UINT_PTR>(this));
			m_inputWindow = NULL;
		}
		if(m_bind)
		{
			m_bind->Disconnect();
			m_bind.Release();
		}
		while(m_forms.Length())
			RemoveForm(m_forms.Length() - 1);
		if(m_events)
			m_events->Disconnect();
		if(m_cookie)
		{
			ComDisconnect(m_document, DIID_HTMLDocumentEvents2, m_cookie);
			m_cookie = 0;
		}
		m_events.Release();
		m_document.Release();
		if(m_fInPlaceActive)
		{
			TStackRef<IOleInPlaceObject> active;
			if(SUCCEEDED(GetDocObj(IID_PPV_ARGS(&active))))
				active->InPlaceDeactivate();
			if(m_fInPlaceActive)
				OnInPlaceDeactivate();
		}
		ReleaseDocObj();
		if(m_cleanupWindow)
		{
			HWND window = m_cleanupWindow;
			m_cleanupWindow = NULL;
			DestroyWindow(window);
		}
		if(m_oleInitialized)
		{
			m_oleInitialized = FALSE;
			OleUninitialize();
		}
	}

	HRESULT CBrowserPage::ConnectDocument()
	{
		HRESULT hr;
		Check(GetDocObj(IID_PPV_ARGS(&m_document)));
		m_events.Attach(__new CBrowserEvents(this));
		CheckAlloc(m_events);
		Check(ComConnect(m_document, static_cast<IDispatch*>(m_events), DIID_HTMLDocumentEvents2, &m_cookie));
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::AcceptObject(IUnknown* object)
	{
		HRESULT hr;
		TStackRef<IOleObject> candidate;
		TStackRef<IHTMLDocument2> document;
		CLSID clsid;
		Check(object->QueryInterface(IID_PPV_ARGS(&candidate)));
		Check(candidate.QueryInterface(&document));
		Check(candidate->GetUserClassID(&clsid));
		CheckIf(clsid != __uuidof(HTMLDocument), HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED));
		if(m_pOleObject)
		{
			CheckIf(!SameObject(m_pOleObject, candidate), E_UNEXPECTED);
		}
		else
		{
			SetInterface(m_pOleObject, static_cast<IOleObject*>(candidate));
			Check(candidate->SetClientSite(static_cast<IOleClientSite*>(this)));
			Check(ConnectDocument());
		}
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::LoadURL()
	{
		HRESULT hr;
		TStackRef<IMoniker> moniker;
		TStackRef<IBindCtx> context;
		TStackRef<IOleObject> immediate;
		CheckIf(!IsWebURL(m_request->text.c_wstr()), INET_E_UNKNOWN_PROTOCOL);
		m_hadCache = HasCachedBody(m_request->text.c_wstr());
		m_bind.Attach(__new CBrowserBind(this, m_request));
		CheckAlloc(m_bind);
		Check(CreateAsyncBindCtx(0, m_bind, NULL, &context));
		Check(CreateURLMoniker(NULL, m_request->text.c_wstr(), &moniker));
		Check(moniker->BindToObject(context, NULL, IID_PPV_ARGS(&immediate)));
		if(immediate)
		{
			Check(AcceptObject(immediate));
			if(!m_transportDone)
			{
				m_transportDone = TRUE;
				m_transport = S_OK;
			}
		}
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::LoadHTML()
	{
		HRESULT hr;
		VARIANT text;
		SAFEARRAY* values = NULL;
		LONG index = 0;
		VariantInit(&text);
		Check(Initialize(L"htmlfile", m_hwndHost));
		m_activated = TRUE;
		Check(ConnectDocument());
		text.vt = VT_BSTR;
		text.bstrVal = SysAllocStringLen(m_request->text.c_wstr(), m_request->text.Length());
		CheckAlloc(text.bstrVal);
		values = SafeArrayCreateVector(VT_VARIANT, 0, 1);
		CheckAlloc(values);
		Check(SafeArrayPutElement(values, &index, &text));
		Check(m_document->write(values));
		Check(m_document->close());
		m_transportDone = TRUE;
		m_transport = S_OK;
	Cleanup:
		if(values)
			SafeArrayDestroy(values);
		VariantClear(&text);
		return hr;
	}

	HRESULT CBrowserPage::ActivateObject()
	{
		HRESULT hr;
		RECT client;
		CheckIfGetLastError(!GetClientRect(m_hwndHost, &client));
		Check(m_pOleObject->SetHostNames(L"QuadooForm WebBrowser", NULL));
		Check(m_pOleObject->DoVerb(OLEIVERB_INPLACEACTIVATE, NULL, static_cast<IOleClientSite*>(this), 0, m_hwndHost, &client));
		m_activated = TRUE;
		Check(SetObjectRects(&client, &client));
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::Completion(CRString& location)
	{
		HRESULT hr;
		BSTR state = NULL;
		BSTR url = NULL;
		Call call(this);
		CheckIf(m_http >= 400, MAKE_HRESULT(SEVERITY_ERROR, FACILITY_HTTP, m_http));
		Check(m_error);
		CheckIfIgnore(!m_transportDone, S_FALSE);
		Check(m_transport);
		if(!m_request->inlineHTML)
		{
			CheckIf(m_http == 204 || (m_http == 304 && (!m_document || !m_hadCache)), HRESULT_FROM_WIN32(ERROR_NO_DATA));
			CheckIf(!m_document || !m_htmlMime, HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED));
			CheckIf(!(m_http >= 200 && m_http < 300) && m_http != 304 && !(m_http == 0 && m_cached && m_hadCache),
				HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
		}
		if(!m_activated)
		{
			Check(ActivateObject());
		}
		Check(m_document->get_readyState(&state));
		CheckIfIgnore(!state || lstrcmpiW(state, L"complete"), S_FALSE);
		if(!m_request->inlineHTML)
		{
			Check(m_document->get_URL(&url));
			CheckIf(!IsWebURL(url), HRESULT_FROM_WIN32(ERROR_INVALID_DATA));
			Check(RStrCreateW(SysStringLen(url), url, &location));
		}
		Check(RefreshForms());
		AttachInput();
	Cleanup:
		SysFreeString(state);
		SysFreeString(url);
		return hr;
	}

	VOID CBrowserPage::RemoveForm(sysint index)
	{
		FormConnection entry;
		m_forms.Remove(index, &entry);
		entry.sink->Disconnect();
		ComDisconnect(entry.form, DIID_HTMLFormElementEvents2, entry.cookie);
		entry.sink->Release();
		entry.form->Release();
	}

	HRESULT CBrowserPage::RefreshForms()
	{
		HRESULT hr;
		TStackRef<IHTMLElementCollection> forms;
		TStackRef<IHTMLDocument3> tree;
		TStackRef<IHTMLElement> root;
		LONG count;
		m_formsDirty = FALSE;
		Check(m_document->get_forms(&forms));
		Check(forms->get_length(&count));
		for(LONG index = 0; index < count && IsCurrent(); index++)
		{
			VARIANT position = {VT_I4};
			VARIANT unused = {VT_EMPTY};
			TStackRef<IDispatch> dispatch;
			TStackRef<IHTMLFormElement> form;
			TStackRef<CBrowserEvents> sink;
			position.lVal = index;
			Check(forms->item(position, unused, &dispatch));
			if(!dispatch || FAILED(dispatch.QueryInterface(&form)))
				continue;
			sysint existing;
			for(existing = 0; existing < m_forms.Length(); existing++)
			{
				if(SameObject(m_forms[existing].form, form))
					break;
			}
			if(existing == m_forms.Length())
			{
				sink.Attach(__new CBrowserEvents(this, form));
				CheckAlloc(sink);
				FormConnection connection = {form, sink, 0};
				Check(ComConnect(form, static_cast<IDispatch*>(sink), DIID_HTMLFormElementEvents2, &connection.cookie));
				hr = m_forms.Append(connection);
				if(FAILED(hr))
					ComDisconnect(form, DIID_HTMLFormElementEvents2, connection.cookie);
				Check(hr);
				sink.Detach();
				form->AddRef();
			}
		}
		Check(m_document.QueryInterface(&tree));
		Check(tree->get_documentElement(&root));
		for(sysint index = m_forms.Length(); index > 0; index--)
		{
			TStackRef<IHTMLElement> element;
			VARIANT_BOOL attached = VARIANT_FALSE;
			if(root && SUCCEEDED(m_forms[index - 1].form->QueryInterface(IID_PPV_ARGS(&element))) &&
				SUCCEEDED(root->contains(element, &attached)) && attached == VARIANT_FALSE)
				RemoveForm(index - 1);
		}
		hr = S_OK;
	Cleanup:
		return hr;
	}

	BOOL CALLBACK CBrowserPage::FindInputWindow(HWND window, LPARAM data)
	{
		WCHAR name[64];
		if(GetClassNameW(window, name, ARRAYSIZE(name)) && !lstrcmpW(name, L"Internet Explorer_Server"))
		{
			*reinterpret_cast<HWND*>(data) = window;
			return FALSE;
		}
		return TRUE;
	}

	VOID CBrowserPage::AttachInput()
	{
		if(!m_inputWindow && m_hwndHost)
		{
			HWND child = NULL;
			EnumChildWindows(m_hwndHost, FindInputWindow, reinterpret_cast<LPARAM>(&child));
			if(child && SetWindowSubclass(child, InputProc, reinterpret_cast<UINT_PTR>(this), reinterpret_cast<DWORD_PTR>(this)))
				m_inputWindow = child;
		}
	}

	LRESULT CALLBACK CBrowserPage::InputProc(HWND window, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
	{
		CBrowserPage* page = reinterpret_cast<CBrowserPage*>(data);
		Call call(page);
		if(message == WM_NCDESTROY)
		{
			page->m_inputWindow = NULL;
			RemoveWindowSubclass(window, InputProc, id);
		}
		const BOOL submissionInput = message == WM_LBUTTONUP ||
			((message == WM_KEYDOWN || message == WM_CHAR) && wp == VK_RETURN);
		if(submissionInput)
		{
			if(!page->m_inputDepth++)
			{
				page->ClearPermission();
				page->m_inputUsed = FALSE;
				if(page->m_ready && page->IsCurrent())
					page->RefreshForms();
			}
		}
		LRESULT result = DefSubclassProc(window, message, wp, lp);
		if(submissionInput && !--page->m_inputDepth)
			page->ClearPermission();
		return result;
	}

	static BOOL EventCancelled(IHTMLEventObj* event)
	{
		VARIANT value;
		VariantInit(&value);
		BOOL cancelled = event && SUCCEEDED(event->get_returnValue(&value)) && value.vt == VT_BOOL && value.boolVal == VARIANT_FALSE;
		VariantClear(&value);
		return cancelled;
	}

	static BOOL CurrentTarget(PCWSTR target)
	{
		return !target || !*target || !lstrcmpiW(target, L"_self");
	}

	static HRESULT GetBase(IHTMLDocument2* document, IHTMLBaseElement** base)
	{
		HRESULT hr;
		TStackRef<IHTMLDocument3> tree;
		TStackRef<IHTMLElementCollection> list;
		TStackRef<IDispatch> first;
		CStackBSTR tag(L"base", StaticLength(L"base"));
		VARIANT index = {VT_I4};
		VARIANT unused = {VT_EMPTY};
		LONG count;
		CheckAlloc(static_cast<BSTR>(tag));
		Check(document->QueryInterface(IID_PPV_ARGS(&tree)));
		Check(tree->getElementsByTagName(tag, &list));
		Check(list->get_length(&count));
		CheckIfIgnore(!count, S_FALSE);
		Check(list->item(index, unused, &first));
		Check(first->QueryInterface(IID_PPV_ARGS(base)));
	Cleanup:
		return hr;
	}

	static BOOL SupportedTarget(IHTMLDocument2* document, PCWSTR target)
	{
		if(target && *target)
			return CurrentTarget(target);
		TStackRef<IHTMLBaseElement> base;
		if(FAILED(GetBase(document, &base)))
			return FALSE;
		CStackBSTR baseTarget;
		return !base || (SUCCEEDED(base->get_target(&baseTarget)) && CurrentTarget(baseTarget));
	}

	static BOOL SameDocumentFragment(PCWSTR from, PCWSTR to)
	{
		if(!from || !to)
			return FALSE;
		PCWSTR hash = StrChrW(to, L'#');
		if(!hash)
			return FALSE;
		PCWSTR originalHash = StrChrW(from, L'#');
		INT original = originalHash ? static_cast<INT>(originalHash - from) : lstrlenW(from);
		return original == hash - to && !StrCmpNW(from, to, original);
	}

	HRESULT CBrowserPage::Click(IHTMLEventObj* event, BOOL* cancel)
	{
		HRESULT hr;
		TStackRef<IHTMLElement> element;
		TStackRef<IHTMLAnchorElement> anchor;
		CStackBSTR href;
		CStackBSTR target;
		CStackBSTR documentURL;
		CRString destination;
		CRString frame;
		CheckIfIgnore(!m_ready || !event, S_FALSE);
		Check(event->get_srcElement(&element));
		while(element && FAILED(element.QueryInterface(&anchor)))
		{
			TStackRef<IHTMLElement> parent;
			Check(element->get_parentElement(&parent));
			element = parent;
		}
		CheckIfIgnore(!anchor, S_FALSE);
		Check(anchor->get_href(&href));
		CheckIfIgnore(!SysStringLen(href), S_FALSE);
		Check(anchor->get_target(&target));
		Check(RStrCreateW(SysStringLen(href), href, &destination));
		Check(RStrCreateW(SysStringLen(target), target ? static_cast<BSTR>(target) : L"", &frame));
		{
			TStackRef<CWebBrowser> owner(m_owner);
			BOOL cancelled = FALSE;
			HRESULT emitted = owner->Emit(L"OnHyperlink", destination, frame, NULL, S_OK, 0, &cancelled);
			owner->ReportCallback(emitted, L"OnHyperlink");
			Check(emitted);
			*cancel = TRUE;
			CheckIfIgnore(cancelled || EventCancelled(event) || !IsCurrent(), S_FALSE);
			CheckIfIgnore(!SupportedTarget(m_document, target), S_FALSE);
			Check(m_document->get_URL(&documentURL));
			if(SameDocumentFragment(documentURL, href))
			{
				*cancel = FALSE;
			}
			else if(IsWebURL(href))
			{
				Check(owner->Queue(destination, FALSE));
			}
		}
	Cleanup:
		return hr;
	}

	static HRESULT Attribute(IHTMLElement* element, PCWSTR name, UINT length, CRString& text)
	{
		HRESULT hr;
		VARIANT value;
		VariantInit(&value);
		CStackBSTR attribute(name, length);
		CheckAlloc(static_cast<BSTR>(attribute));
		Check(element->getAttribute(attribute, 2, &value));
		Check(RStrCreateW(value.vt == VT_BSTR ? SysStringLen(value.bstrVal) : 0, value.vt == VT_BSTR ? value.bstrVal : L"", &text));
	Cleanup:
		VariantClear(&value);
		return hr;
	}

	static HRESULT FormDestination(IHTMLDocument2* document, IHTMLFormElement* form, CRString& address)
	{
		HRESULT hr;
		TStackRef<IHTMLBaseElement> base;
		CStackBSTR action;
		CStackBSTR origin;
		CStackBSTR baseHref;
		CStackBSTR method;
		CStackBSTR encoding;
		CStackBSTR target;
		WCHAR baseURL[INTERNET_MAX_URL_LENGTH];
		WCHAR resolved[INTERNET_MAX_URL_LENGTH];
		DWORD length = 0;
		Check(form->get_method(&method));
		CheckIfIgnore(!method || lstrcmpiW(method, L"POST"), S_FALSE);
		Check(form->get_target(&target));
		CheckIfIgnore(!SupportedTarget(document, target), S_FALSE);
		Check(form->get_encoding(&encoding));
		CheckIfIgnore(SysStringLen(encoding) && lstrcmpiW(encoding, FormEncoding), S_FALSE);
		Check(form->get_action(&action));
		Check(document->get_URL(&origin));
		Check(GetBase(document, &base));
		PCWSTR effectiveBase = origin;
		if(base)
		{
			Check(base->get_href(&baseHref));
			if(SysStringLen(baseHref))
			{
				Check(CoInternetCombineUrl(origin, baseHref, 0, baseURL, ARRAYSIZE(baseURL), &length, 0));
				effectiveBase = baseURL;
			}
		}
		if(SysStringLen(action))
		{
			Check(CoInternetCombineUrl(effectiveBase, action, 0, resolved, ARRAYSIZE(resolved), &length, 0));
		}
		else
		{
			CheckIf(!origin || SysStringLen(origin) >= ARRAYSIZE(resolved), E_INVALIDARG);
			CopyMemory(resolved, static_cast<BSTR>(origin), (SysStringLen(origin) + 1) * sizeof(WCHAR));
		}
		CheckIfIgnore(!SameOrigin(origin, resolved), S_FALSE);
		Check(RStrCreateW(lstrlenW(resolved), resolved, &address));
	Cleanup:
		return hr;
	}

	static HRESULT ValidateSubmitters(IHTMLFormElement* form)
	{
		HRESULT hr;
		LONG count;
		Check(form->get_length(&count));
		for(LONG index = 0; index < count; index++)
		{
			VARIANT position = {VT_I4};
			VARIANT unused = {VT_EMPTY};
			TStackRef<IDispatch> dispatch;
			TStackRef<IHTMLElement4> element;
			position.lVal = index;
			Check(form->item(position, unused, &dispatch));
			if(!dispatch || FAILED(dispatch.QueryInterface(&element)))
				continue;
			PCWSTR names[] = {L"formaction", L"formmethod", L"formenctype", L"formtarget"};
			const UINT lengths[] = {StaticLength(L"formaction"), StaticLength(L"formmethod"),
				StaticLength(L"formenctype"), StaticLength(L"formtarget")};
			for(UINT attribute = 0; attribute < ARRAYSIZE(names); attribute++)
			{
				CStackBSTR name(names[attribute], lengths[attribute]);
				TStackRef<IHTMLDOMAttribute> node;
				VARIANT_BOOL specified = VARIANT_FALSE;
				CheckAlloc(static_cast<BSTR>(name));
				Check(element->getAttributeNode(name, &node));
				if(node)
				{
					Check(node->get_specified(&specified));
					CheckIfIgnore(specified != VARIANT_FALSE, S_FALSE);
				}
			}
		}
		hr = S_OK;
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::Submit(IHTMLFormElement* form, IHTMLEventObj* event, BOOL* cancel)
	{
		HRESULT hr;
		TStackRef<IHTMLElement> element;
		TStackRef<IDispatch> dispatch;
		CRString action;
		CRString method;
		CRString address;
		CStackBSTR rawMethod;
		ClearPermission();
		*cancel = TRUE;
		CheckIfIgnore(!m_ready, S_FALSE);
		Check(form->QueryInterface(IID_PPV_ARGS(&element)));
		Check(form->QueryInterface(IID_PPV_ARGS(&dispatch)));
		Check(Attribute(element, L"action", StaticLength(L"action"), action));
		Check(form->get_method(&rawMethod));
		if(SysStringLen(rawMethod))
		{
			CharUpperBuffW(rawMethod, SysStringLen(rawMethod));
			Check(RStrCreateW(SysStringLen(rawMethod), rawMethod, &method));
		}
		else
		{
			Check(RStrCreateW(StaticLength(L"GET"), L"GET", &method));
		}
		{
			TStackRef<CWebBrowser> owner(m_owner);
			BOOL cancelled = m_request->inlineHTML;
			HRESULT emitted = owner->Emit(L"OnSubmit", action, method, dispatch, S_OK, 0, &cancelled);
			owner->ReportCallback(emitted, L"OnSubmit");
			Check(emitted);
			CheckIfIgnore(cancelled || !event || EventCancelled(event) || !IsCurrent() || m_inputDepth != 1 || m_inputUsed, S_FALSE);
			Check(ValidateSubmitters(form));
			CheckIfIgnore(hr == S_FALSE, S_FALSE);
			Check(FormDestination(m_document, form, address));
			CheckIfIgnore(hr == S_FALSE, S_FALSE);
			m_inputUsed = TRUE;
			m_permittedForm = form;
			m_permittedURL = address;
			*cancel = FALSE;
		}
	Cleanup:
		return hr;
	}

	HRESULT CBrowserPage::FollowSubmission(DWORD flags, IBindStatusCallback* binding, IHlink* link)
	{
		HRESULT hr;
		TStackRef<IHTMLFormElement> form(m_permittedForm);
		CRString expected(m_permittedURL);
		CRString current;
		LPWSTR address = NULL;
		LPWSTR fragment = NULL;
		LPWSTR target = NULL;
		BINDINFO info = {sizeof(info)};
		DWORD bindFlags = 0;
		ClearPermission();
		CheckIfIgnore(!form || m_inputDepth != 1 || !binding || !link || !IsCurrent() || (flags & HLNF_OPENINNEWWINDOW), S_FALSE);
		Check(link->GetStringReference(HLINKGETREF_DEFAULT, &address, &fragment));
		Check(link->GetTargetFrameName(&target));
		CheckIfIgnore(!address || !CurrentTarget(target) || (fragment && *fragment) || !(expected == RSTRING_CAST(address)), S_FALSE);
		Check(FormDestination(m_document, form, current));
		CheckIfIgnore(hr == S_FALSE || !(expected == current), S_FALSE);
		Check(binding->GetBindInfo(&bindFlags, &info));
		CheckIfIgnore(info.dwBindVerb != BINDVERB_POST || info.stgmedData.tymed != TYMED_HGLOBAL ||
			!info.stgmedData.hGlobal || info.cbstgmedData > GlobalSize(info.stgmedData.hGlobal) || !IsCurrent(), S_FALSE);
		// Carry the encoded payload under the new bind's default transport and TLS policy.
		info.dwOptions = 0;
		info.dwOptionsFlags &= BINDINFO_OPTIONS_ENABLE_UTF8 | BINDINFO_OPTIONS_DISABLE_UTF8 | BINDINFO_OPTIONS_USE_IE_ENCODING;
		Check(m_owner->Queue(expected, FALSE, &info));
	Cleanup:
		ReleaseBindInfo(&info);
		CoTaskMemFree(target);
		CoTaskMemFree(fragment);
		CoTaskMemFree(address);
		return hr;
	}

	STDMETHODIMP CBrowserPage::QueryService(REFGUID service, REFIID iid, VOID** object)
	{
		if(service == __uuidof(IHlinkFrame) || service == __uuidof(INewWindowManager))
			return QueryInterface(iid, object);
		*object = NULL;
		return E_NOINTERFACE;
	}

	STDMETHODIMP CBrowserPage::OnInPlaceDeactivate()
	{
		BOOL unlock = m_fInPlaceActive && m_pOleObject;
		CDocObjHost::OnInPlaceDeactivate();
		if(unlock)
			OleLockRunning(m_pOleObject, FALSE, FALSE);
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::Invoke(DISPID id, REFIID iid, LCID locale, WORD flags, DISPPARAMS* parameters,
		VARIANT* result, EXCEPINFO* exception, UINT* argument)
	{
		if(id == DISPID_AMBIENT_DLCONTROL && result)
		{
			VariantInit(result);
			result->vt = VT_I4;
			result->lVal = DLCTL_DLIMAGES | DLCTL_VIDEOS | DLCTL_BGSOUNDS | DLCTL_NOFRAMES | DLCTL_NO_FRAMEDOWNLOAD;
			return S_OK;
		}
		return CDocObjHost::Invoke(id, iid, locale, flags, parameters, result, exception, argument);
	}

	STDMETHODIMP CBrowserPage::SetBrowseContext(IHlinkBrowseContext*)
	{
		return E_NOTIMPL;
	}

	STDMETHODIMP CBrowserPage::GetBrowseContext(IHlinkBrowseContext** context)
	{
		*context = NULL;
		return E_NOTIMPL;
	}

	STDMETHODIMP CBrowserPage::Navigate(DWORD flags, IBindCtx*, IBindStatusCallback* binding, IHlink* link)
	{
		Call call(this);
		HRESULT result = FollowSubmission(flags, binding, link);
		if(FAILED(result) && m_owner)
			m_owner->ReportCallback(result, L"OnSubmit");
		return E_ABORT;
	}

	STDMETHODIMP CBrowserPage::OnNavigate(DWORD, IMoniker*, LPCWSTR, LPCWSTR, DWORD)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::UpdateHlink(ULONG, IMoniker*, LPCWSTR, LPCWSTR)
	{
		return E_NOTIMPL;
	}

	STDMETHODIMP CBrowserPage::EvaluateNewWindow(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, BOOL, DWORD, DWORD)
	{
		ClearPermission();
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::ShowContextMenu(DWORD, POINT*, IUnknown*, IDispatch*)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::GetHostInfo(DOCHOSTUIINFO*)
	{
		return E_NOTIMPL;
	}

	STDMETHODIMP CBrowserPage::ShowUI(DWORD, IOleInPlaceActiveObject*, IOleCommandTarget*, IOleInPlaceFrame*, IOleInPlaceUIWindow*)
	{
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::HideUI()
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::UpdateUI()
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::EnableModeless(BOOL)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::OnDocWindowActivate(BOOL)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::OnFrameWindowActivate(BOOL)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::ResizeBorder(LPCRECT, IOleInPlaceUIWindow*, BOOL)
	{
		return S_OK;
	}

	STDMETHODIMP CBrowserPage::TranslateAccelerator(LPMSG, const GUID*, DWORD)
	{
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::GetOptionKeyPath(LPOLESTR* path, DWORD)
	{
		*path = NULL;
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::GetDropTarget(IDropTarget*, IDropTarget** target)
	{
		*target = NULL;
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::GetExternal(IDispatch** dispatch)
	{
		*dispatch = NULL;
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::TranslateUrl(DWORD, OLECHAR*, OLECHAR** translated)
	{
		*translated = NULL;
		return S_FALSE;
	}

	STDMETHODIMP CBrowserPage::FilterDataObject(IDataObject*, IDataObject** filtered)
	{
		*filtered = NULL;
		return S_FALSE;
	}
}
