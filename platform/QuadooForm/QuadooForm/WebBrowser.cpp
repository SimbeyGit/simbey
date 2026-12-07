#include "WebBrowserPage.h"
#include <mshtmcid.h>

namespace QF
{
	static const UINT BrowserWorkMessage = WM_APP + 0x354;
	static const DWORD Stored = QuadooForm::PropertySerializable;
	static const PropertySpec properties[] =
	{
		{L"Width", QuadooProperty::Int, Stored | QuadooForm::PropertyAffectsLayout, 320, 3},
		{L"Height", QuadooProperty::Int, Stored | QuadooForm::PropertyAffectsLayout, 200, 4},
		{L"HTML", QuadooProperty::Memo, Stored, 0, 24},
		{L"URL", QuadooProperty::String, Stored, 0, 25},
		{L"Location", QuadooProperty::String, QuadooForm::PropertyReadOnly | QuadooForm::PropertyRuntimeOnly | QuadooForm::PropertyHidden, 0, 26}
	};
	static const ArgumentSpec loaded[] = {{L"URL", QuadooForm::ValueString, FALSE}};
	static const ArgumentSpec failed[] =
	{
		{L"URL", QuadooForm::ValueString, FALSE},
		{L"ErrorCode", QuadooForm::ValueInt, FALSE},
		{L"HTTPStatus", QuadooForm::ValueInt, FALSE}
	};
	static const ArgumentSpec hyperlink[] =
	{
		{L"URL", QuadooForm::ValueString, FALSE},
		{L"Target", QuadooForm::ValueString, FALSE},
		{L"Cancel", QuadooForm::ValueBool, TRUE}
	};
	static const ArgumentSpec submission[] =
	{
		{L"Action", QuadooForm::ValueString, FALSE},
		{L"Method", QuadooForm::ValueString, FALSE},
		{L"Form", QuadooForm::ValueObject, FALSE},
		{L"Cancel", QuadooForm::ValueBool, TRUE}
	};
	static const EventSpec events[] =
	{
		{L"OnLoad", 0, ARRAYSIZE(loaded), loaded, 40},
		{L"OnLoadError", 0, ARRAYSIZE(failed), failed, 41},
		{L"OnHyperlink", 0, ARRAYSIZE(hyperlink), hyperlink, 42},
		{L"OnSubmit", 0, ARRAYSIZE(submission), submission, 43}
	};

	const TypeSpec* CWebBrowser::Type()
	{
		static const TypeSpec type = {L"WebBrowser", NativeWindowType(), properties, ARRAYSIZE(properties),
			events, ARRAYSIZE(events), IDI_PALETTE_WEBBROWSER};
		return &type;
	}

	HRESULT RegisterWebBrowserFactory(IQuadooControlRegistry* registry)
	{
		HRESULT hr;
		TStackRef<CFactory> factory;
		factory.Attach(__new TFactory<CWebBrowser>);
		CheckAlloc(factory);
		Check(factory->Initialize());
		Check(registry->RegisterFactory(factory));
	Cleanup:
		return hr;
	}

	CWebBrowser::CWebBrowser(CFactory* factory, IQuadooConstructionContext* context, IQuadooControlContainer* parent) :
		Super(factory, context, parent),
		m_generation(0),
		m_runtime(FALSE),
		m_started(FALSE),
		m_posted(FALSE),
		m_replace(FALSE)
	{
	}

	CWebBrowser::~CWebBrowser()
	{
		RetirePage();
	}

	HRESULT CWebBrowser::CreateNative()
	{
		HRESULT hr;
		CRString html;
		CRString url;
		QuadooForm::ContextMode mode;
		Check(StoredString(L"HTML", &html));
		Check(StoredString(L"URL", &url));
		CheckIf(!html.IsEmpty() && !url.IsEmpty(), QuadooForm::EInvalidDefinition);
		CheckIf(!url.IsEmpty() && lstrlenW(url.c_wstr()) != url.Length(), QuadooForm::EInvalidDefinition);
		Check(StoredValue(L"Location", &m_empty));
		Check(m_context->GetMode(&mode));
		m_runtime = mode == QuadooForm::Runtime;
		Check(Super::CreateNative());
	Cleanup:
		return hr;
	}

	VOID CWebBrowser::NativeStyle(PCWSTR* name, DWORD* style, DWORD* extended)
	{
		Super::NativeStyle(name, style, extended);
		*style |= WS_TABSTOP | WS_CLIPCHILDREN;
	}

	HRESULT CWebBrowser::DestroyNative()
	{
		RetirePage();
		m_pending.Release();
		return Super::DestroyNative();
	}

	VOID CWebBrowser::NativeDestroyed(BOOL content)
	{
		RetirePage();
		Super::NativeDestroyed(content);
	}

	HRESULT CWebBrowser::SetValue(UINT index, QuadooProperty::Type type, IJSONValue* value)
	{
		HRESULT hr;
		TStackRef<CWebBrowser> keepAlive(this);
		TStackRef<IJSONValue> normalized;
		TStackRef<IJSONValue> emptySource;
		CRString source;
		CRString otherValue;
		UINT html = FindProperty(L"HTML");
		UINT url = FindProperty(L"URL");
		if(index != html && index != url)
			return Super::SetValue(index, type, value);
		Check(CheckAlive());
		CheckIf(type != QuadooProperty::String && !(index == html && type == QuadooProperty::Memo), DISP_E_TYPEMISMATCH);
		Check(NormalizeValue(m_values[index].spec, value, &normalized));
		CheckIfIgnore(!JSONCompare(m_values[index].value, normalized), S_FALSE);
		Check(normalized->GetString(&source));
		CheckIf(index == url && !source.IsEmpty() && lstrlenW(source.c_wstr()) != source.Length(), E_INVALIDARG);
		{
			UINT other = index == html ? url : html;
			Check(m_values[other].value->GetString(&otherValue));
			if(!source.IsEmpty() && !otherValue.IsEmpty())
			{
				Check(JSONCreateString(RSTRING_CAST(L""), &emptySource));
			}
			if(m_started && (!source.IsEmpty() || otherValue.IsEmpty()))
			{
				Check(Queue(source, index == html));
			}
			if(emptySource)
			{
				ReplaceInterface(m_values[other].value, static_cast<IJSONValue*>(emptySource));
				m_values[other].dirty = TRUE;
			}
			ReplaceInterface(m_values[index].value, static_cast<IJSONValue*>(normalized));
			m_values[index].dirty = TRUE;
		}
		Check(FlushNotifications());
	Cleanup:
		return hr;
	}

	STDMETHODIMP CWebBrowser::StartInitialLoad()
	{
		HRESULT hr;
		Check(CheckAlive());
		CheckIfIgnore(!m_runtime || m_started, S_FALSE);
		m_started = TRUE;
		Check(QueueSource());
	Cleanup:
		return hr;
	}

	HRESULT CWebBrowser::QueueSource()
	{
		HRESULT hr;
		CRString html;
		CRString url;
		Check(StoredString(L"HTML", &html));
		Check(StoredString(L"URL", &url));
		if(!html.IsEmpty())
		{
			Check(Queue(html, TRUE));
		}
		else if(!url.IsEmpty())
		{
			Check(Queue(url, FALSE));
		}
	Cleanup:
		return hr;
	}

	HRESULT CWebBrowser::Schedule()
	{
		HRESULT hr = S_OK;
		if(!m_posted && m_state == QuadooForm::Ready && m_hwnd)
		{
			CheckIfGetLastError(!PostMessageW(m_hwnd, BrowserWorkMessage, 0, 0));
			m_posted = TRUE;
		}
	Cleanup:
		return hr;
	}

	HRESULT CWebBrowser::Queue(RSTRING text, BOOL inlineHTML, const BINDINFO* post)
	{
		HRESULT hr;
		TStackRef<CBrowserRequest> request;
		Check(CheckAlive());
		if(RStrLen(text))
		{
			CheckIf(!inlineHTML && lstrlenW(RStrToWide(text)) != RStrLen(text), E_INVALIDARG);
			request.Attach(__new CBrowserRequest(text, inlineHTML));
			CheckAlloc(request);
			if(post)
			{
				Check(CopyBindInfo(post, &request->request));
			}
		}
		Check(Schedule());
		m_pending = request;
		m_replace = TRUE;
		m_generation++;
		if(m_page)
			m_page->ClearPermission();
		Check(SetLocation(NULL));
	Cleanup:
		return hr;
	}

	HRESULT CWebBrowser::SetLocation(RSTRING location)
	{
		HRESULT hr;
		TStackRef<IJSONValue> value;
		if(RStrLen(location))
		{
			Check(JSONCreateString(location, &value));
		}
		else
		{
			value = m_empty;
		}
		{
			UINT index = FindProperty(L"Location");
			if(JSONCompare(m_values[index].value, value))
			{
				ReplaceInterface(m_values[index].value, static_cast<IJSONValue*>(value));
				m_values[index].dirty = TRUE;
			}
		}
		hr = S_OK;
	Cleanup:
		return hr;
	}

	BOOL CWebBrowser::Current(CBrowserPage* page) const
	{
		return m_hwnd && m_state == QuadooForm::Ready && m_page == page && m_generation == page->m_generation;
	}

	CBrowserPage* CWebBrowser::ReadyPage() const
	{
		return m_page && Current(m_page) && m_page->m_ready ? static_cast<CBrowserPage*>(m_page) : NULL;
	}

	VOID CWebBrowser::RetirePage()
	{
		TStackRef<CBrowserPage> page;
		page.Attach(m_page.Detach());
		if(page)
			page->Retire();
	}

	VOID CWebBrowser::Work()
	{
		m_posted = FALSE;
		if(m_state != QuadooForm::Ready || !m_hwnd)
			return;
		if(m_page && m_page->m_calls)
		{
			m_page->m_notifyAfterCall = TRUE;
			return;
		}

		if(m_replace)
		{
			TStackRef<CBrowserRequest> request;
			request.Attach(m_pending.Detach());
			m_replace = FALSE;
			UINT_PTR generation = m_generation;
			RetirePage();
			if(!m_hwnd || m_state != QuadooForm::Ready || generation != m_generation)
				return;
			InvalidateRect(m_hwnd, NULL, TRUE);
			if(!request)
			{
				ReportCallback(FlushNotifications(), L"Location");
				return;
			}
			m_page.Attach(__new CBrowserPage(this, generation, request));
			if(!m_page)
			{
				ReportCallback(Emit(L"OnLoadError", request->inlineHTML ? NULL : static_cast<RSTRING>(request->text),
					NULL, NULL, E_OUTOFMEMORY, 0, NULL), L"OnLoadError");
				return;
			}
			TStackRef<CBrowserPage> page(m_page);
			HRESULT started = page->Open(m_hwnd);
			if(FAILED(started))
				page->m_error = started;
		}
		TStackRef<CBrowserPage> page(m_page);
		if(!page || !Current(page))
			return;
		if(page->m_ready)
		{
			if(page->m_formsDirty)
			{
				CBrowserPage::Call call(page);
				page->RefreshForms();
			}
			return;
		}

		CRString location;
		HRESULT status = page->Completion(location);
		if(status == S_FALSE || !Current(page))
			return;
		if(SUCCEEDED(status))
			status = SetLocation(location);
		if(SUCCEEDED(status))
		{
			page->m_ready = TRUE;
			ReportCallback(FlushNotifications(), L"Location");
			if(Current(page))
				ReportCallback(Emit(L"OnLoad", location, NULL, NULL, S_OK, 0, NULL), L"OnLoad");
		}
		else
		{
			UINT_PTR generation = m_generation;
			RetirePage();
			if(m_state == QuadooForm::Ready && m_hwnd && generation == m_generation)
			{
				InvalidateRect(m_hwnd, NULL, TRUE);
				ReportCallback(FlushNotifications(), L"Location");
				if(m_state == QuadooForm::Ready && generation == m_generation)
					ReportCallback(Emit(L"OnLoadError", page->m_request->inlineHTML ? NULL :
						static_cast<RSTRING>(page->m_request->text), NULL, NULL, status, page->m_http, NULL), L"OnLoadError");
			}
		}
	}

	HRESULT CWebBrowser::Emit(PCWSTR name, RSTRING first, RSTRING second, IUnknown* form, HRESULT error, UINT status, BOOL* cancel)
	{
		HRESULT hr = S_OK;
		TStackRef<CWebBrowser> alive(this);
		if(m_state == QuadooForm::Ready)
		{
			for(sysint n = 0; n < m_bindings.Length(); n++)
			{
				const Binding& binding = m_bindings[n];
				if(!binding.delegate || lstrcmpW(binding.spec->name, name))
					continue;
				TStackRef<IQuadooDelegate> delegate(binding.delegate);
				TStackRef<CEventArgs> args;
				args.Attach(__new CEventArgs(binding.spec, Control()));
				CheckAlloc(args);
				Check(args->Initialize());
				args->SetNativeString(0, first ? first : RSTRING_CAST(L""));
				if(form)
				{
					args->SetNativeString(1, second);
					args->SetNativeObject(2, form);
					args->SetNativeValue(3, *cancel);
				}
				else if(cancel)
				{
					args->SetNativeString(1, second ? second : RSTRING_CAST(L""));
					args->SetNativeValue(2, *cancel);
				}
				else if(FAILED(error))
				{
					args->SetNativeValue(1, error);
					args->SetNativeValue(2, status);
				}
				Check(delegate->Invoke(args));
				if(cancel)
					*cancel = args->Cancelled();
				break;
			}
		}
	Cleanup:
		return hr;
	}

	LRESULT CWebBrowser::Message(HWND window, UINT message, WPARAM wp, LPARAM lp, BOOL content, BOOL* handled)
	{
		if(message == BrowserWorkMessage)
		{
			*handled = TRUE;
			Work();
			return 0;
		}
		if(message == WM_PAINT && !m_runtime)
		{
			PAINTSTRUCT paint;
			RECT bounds;
			HDC dc = BeginPaint(window, &paint);
			GetClientRect(window, &bounds);
			FillRect(dc, &bounds, GetSysColorBrush(COLOR_WINDOW));
			FrameRect(dc, &bounds, GetSysColorBrush(COLOR_3DSHADOW));
			if(m_font)
				SelectObject(dc, m_font);
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
			DrawTextW(dc, L"WebBrowser", StaticLength(L"WebBrowser"), &bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
			EndPaint(window, &paint);
			*handled = TRUE;
			return 0;
		}
		LRESULT result = Super::Message(window, message, wp, lp, content, handled);
		TStackRef<CBrowserPage> page(ReadyPage());
		if(page && message == WM_SIZE)
		{
			CBrowserPage::Call call(page);
			RECT bounds;
			if(GetClientRect(window, &bounds))
				page->SetObjectRects(&bounds, &bounds);
		}
		if(page && message == WM_SETFOCUS && page->m_inputWindow)
			::SetFocus(page->m_inputWindow);
		return result;
	}

	STDMETHODIMP CWebBrowser::GetLocation(RSTRING* location)
	{
		HRESULT hr;
		CheckIf(!location, E_POINTER);
		*location = NULL;
		Check(CheckAlive());
		Check(StoredString(L"Location", location));
	Cleanup:
		return hr;
	}

	STDMETHODIMP CWebBrowser::GetScriptDispatch(IDispatch** dispatch)
	{
		HRESULT hr;
		TStackRef<CBrowserPage> page;
		CheckIf(!dispatch, E_POINTER);
		*dispatch = NULL;
		Check(CheckAlive());
		page = ReadyPage();
		CheckIfIgnore(!page, S_FALSE);
		{
			CBrowserPage::Call call(page);
			Check(page->m_document->get_Script(dispatch));
			CheckIfIgnore(!*dispatch, S_FALSE);
		}
	Cleanup:
		return hr;
	}

	STDMETHODIMP CWebBrowser::GetDOMDispatch(IDispatch** dispatch)
	{
		HRESULT hr;
		TStackRef<CBrowserPage> page;
		TStackRef<IHTMLDocument3> document;
		TStackRef<IHTMLElement> root;
		CheckIf(!dispatch, E_POINTER);
		*dispatch = NULL;
		Check(CheckAlive());
		page = ReadyPage();
		CheckIfIgnore(!page, S_FALSE);
		{
			CBrowserPage::Call call(page);
			Check(page->m_document.QueryInterface(&document));
			Check(document->get_documentElement(&root));
			CheckIfIgnore(!root, S_FALSE);
			Check(root.QueryInterface(dispatch));
		}
	Cleanup:
		return hr;
	}

	STDMETHODIMP CWebBrowser::Print()
	{
		HRESULT hr;
		TStackRef<CBrowserPage> page;
		TStackRef<IOleCommandTarget> target;
		Check(CheckAlive());
		page = ReadyPage();
		CheckIf(!page, QuadooForm::EInvalidState);
		{
			CBrowserPage::Call call(page);
			Check(page->GetDocObj(IID_PPV_ARGS(&target)));
			CheckIgnore(target->Exec(&CGID_MSHTML, IDM_PRINT, OLECMDEXECOPT_PROMPTUSER, NULL, NULL), OLECMDERR_E_CANCELED);
		}
	Cleanup:
		return hr == OLECMDERR_E_CANCELED ? S_FALSE : hr;
	}
}
