#pragma once

#include <hlink.h>
#include <mshtmhst.h>
#include <olectl.h>
#define IObjectArray IShellObjectArray
#define IObjectCollection IShellObjectCollection
#include <shobjidl.h>
#undef IObjectCollection
#undef IObjectArray
#include "QVMWrapperAPI.h"
#include "Published\QuadooParser.h"
#include "Runtime.h"

class CProbeSite :
	public CDocObjHost,
	public IServiceProvider,
	public IHlinkFrame,
	public INewWindowManager,
	public IDocHostUIHandler,
	public IInternetHostSecurityManager
{
	BOOL m_inline;
	BOOL m_blockSubmit;
	BOOL m_canCapturePost;
	CRString m_postURL;
	BINDINFO m_post;

public:
	UINT m_navigations;
	UINT m_popups;
	UINT m_formDenials;

	CProbeSite(BOOL inlineDocument, BOOL blockSubmit) :
		m_inline(inlineDocument),
		m_blockSubmit(blockSubmit),
		m_canCapturePost(FALSE),
		m_navigations(0),
		m_popups(0),
		m_formDenials(0)
	{
		ZeroMemory(&m_post, sizeof(m_post));
		m_post.cbSize = sizeof(m_post);
	}

	~CProbeSite()
	{
		ReleaseBindInfo(&m_post);
	}

	VOID PermitFixturePost(RSTRING url)
	{
		m_postURL = url;
		m_canCapturePost = TRUE;
	}

	const BINDINFO* CapturedPost()
	{
		return m_post.dwBindVerb == BINDVERB_POST ? &m_post : NULL;
	}

	HRESULT SetBoundObject(HWND window, IOleObject* object)
	{
		HRESULT hr;
		CheckIf(m_pOleObject || !IsWindow(window), E_UNEXPECTED);
		m_hwndHost = window;
		SetInterface(m_pOleObject, object);
		Check(object->SetClientSite(static_cast<IOleClientSite*>(this)));
	Cleanup:
		return hr;
	}

	HRESULT ActivateBoundObject()
	{
		HRESULT hr;
		RECT bounds;
		CheckIf(!m_pOleObject, E_UNEXPECTED);
		CheckIfGetLastError(!GetClientRect(m_hwndHost, &bounds));
		Check(m_pOleObject->SetHostNames(L"QuadooForm WebBrowser spike", NULL));
		Check(m_pOleObject->DoVerb(OLEIVERB_INPLACEACTIVATE, NULL, static_cast<IOleClientSite*>(this), 0, m_hwndHost, &bounds));
	Cleanup:
		return hr;
	}

	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IServiceProvider)
		UNK_INTERFACE(IHlinkFrame)
		UNK_INTERFACE(INewWindowManager)
		UNK_INTERFACE(IDocHostUIHandler)
		UNK_INTERFACE(IInternetHostSecurityManager)
		hr = CDocObjHost::VirtualQueryInterface(riid, ppvObj);
		goto exit;
	END_UNK_MAP

	STDMETHOD(QueryService)(REFGUID service, REFIID iid, VOID** object)
	{
		*object = NULL;
		if(service == SID_SHlinkFrame || service == __uuidof(INewWindowManager) ||
			(m_inline && service == __uuidof(IInternetHostSecurityManager)))
			return QueryInterface(iid, object);
		return E_NOINTERFACE;
	}

	STDMETHOD(SetBrowseContext)(IHlinkBrowseContext*)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(GetBrowseContext)(IHlinkBrowseContext** context)
	{
		*context = NULL;
		return E_NOTIMPL;
	}

	STDMETHOD(Navigate)(DWORD flags, IBindCtx* context, IBindStatusCallback* callback, IHlink* link)
	{
		LPWSTR address = NULL;
		LPWSTR anchor = NULL;
		m_navigations++;
		if(link)
			link->GetStringReference(HLINKGETREF_DEFAULT, &address, &anchor);
		printf("  hlink: veto flags=%lx address=%ls anchor=%ls bindContext=%d bindCallback=%d\n",
			flags, address ? address : L"", anchor ? anchor : L"", context != NULL, callback != NULL);
		if(callback)
		{
			BINDINFO request = {sizeof(request)};
			DWORD bindFlags = 0;
			if(SUCCEEDED(callback->GetBindInfo(&bindFlags, &request)))
			{
				printf("  hlink: request verb=%lu payload=%lu bytes\n", request.dwBindVerb, request.cbstgmedData);
				if(m_canCapturePost && address && m_postURL == RSTRING_CAST(address) && request.dwBindVerb == BINDVERB_POST)
				{
					m_canCapturePost = FALSE;
					HRESULT captured = CopyBindInfo(&request, &m_post);
					printf("  hlink: capture approved fixture POST 0x%08lx\n", captured);
				}
			}
			ReleaseBindInfo(&request);
		}
		CoTaskMemFree(anchor);
		CoTaskMemFree(address);
		return E_ABORT;
	}

	STDMETHOD(OnNavigate)(DWORD, IMoniker*, LPCWSTR, LPCWSTR, DWORD)
	{
		return S_OK;
	}

	STDMETHOD(UpdateHlink)(ULONG, IMoniker*, LPCWSTR, LPCWSTR)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(EvaluateNewWindow)(LPCWSTR url, LPCWSTR, LPCWSTR, LPCWSTR, BOOL, DWORD, DWORD)
	{
		m_popups++;
		printf("  new window: denied %ls\n", url ? url : L"");
		return S_FALSE;
	}

	STDMETHOD(GetSecurityId)(BYTE*, DWORD*, DWORD_PTR)
	{
		return INET_E_DEFAULT_ACTION;
	}

	STDMETHOD(ProcessUrlAction)(DWORD action, BYTE* policy, DWORD size, BYTE*, DWORD, DWORD, DWORD)
	{
		if(m_blockSubmit && (action == URLACTION_HTML_SUBMIT_FORMS ||
			action == URLACTION_HTML_SUBMIT_FORMS_FROM || action == URLACTION_HTML_SUBMIT_FORMS_TO))
		{
			if(size < sizeof(DWORD))
				return E_INVALIDARG;
			DWORD denied = URLPOLICY_DISALLOW;
			CopyMemory(policy, &denied, sizeof(denied));
			m_formDenials++;
			printf("  security: denied form URL action %lx\n", action);
			return S_OK;
		}
		return INET_E_DEFAULT_ACTION;
	}

	STDMETHOD(QueryCustomPolicy)(REFGUID, BYTE** policy, DWORD* size, BYTE*, DWORD, DWORD)
	{
		*policy = NULL;
		*size = 0;
		return INET_E_DEFAULT_ACTION;
	}

	STDMETHOD(ShowContextMenu)(DWORD, POINT*, IUnknown*, IDispatch*)
	{
		return S_OK;
	}

	STDMETHOD(GetHostInfo)(DOCHOSTUIINFO*)
	{
		return E_NOTIMPL;
	}

	STDMETHOD(ShowUI)(DWORD, IOleInPlaceActiveObject*, IOleCommandTarget*, IOleInPlaceFrame*, IOleInPlaceUIWindow*)
	{
		return S_FALSE;
	}

	STDMETHOD(HideUI)()
	{
		return S_OK;
	}

	STDMETHOD(UpdateUI)()
	{
		return S_OK;
	}

	STDMETHOD(EnableModeless)(BOOL)
	{
		return S_OK;
	}

	STDMETHOD(OnDocWindowActivate)(BOOL)
	{
		return S_OK;
	}

	STDMETHOD(OnFrameWindowActivate)(BOOL)
	{
		return S_OK;
	}

	STDMETHOD(ResizeBorder)(LPCRECT, IOleInPlaceUIWindow*, BOOL)
	{
		return S_OK;
	}

	STDMETHOD(TranslateAccelerator)(LPMSG, const GUID*, DWORD)
	{
		return S_FALSE;
	}

	STDMETHOD(GetOptionKeyPath)(LPOLESTR* path, DWORD)
	{
		*path = NULL;
		return S_FALSE;
	}

	STDMETHOD(GetDropTarget)(IDropTarget*, IDropTarget** target)
	{
		*target = NULL;
		return S_FALSE;
	}

	STDMETHOD(GetExternal)(IDispatch** dispatch)
	{
		*dispatch = NULL;
		puts("  window.external: none");
		return S_FALSE;
	}

	STDMETHOD(TranslateUrl)(DWORD, OLECHAR* url, OLECHAR** translated)
	{
		*translated = NULL;
		printf("  TranslateUrl: %ls\n", url);
		return S_FALSE;
	}

	STDMETHOD(FilterDataObject)(IDataObject*, IDataObject** filtered)
	{
		*filtered = NULL;
		return S_FALSE;
	}
};

static HRESULT LoadInline(IHTMLDocument2* document, PCWSTR html, UINT length)
{
	HRESULT hr;
	SAFEARRAY* arguments = NULL;
	VARIANT markup;
	LONG index = 0;
	VariantInit(&markup);
	arguments = SafeArrayCreateVector(VT_VARIANT, 0, 1);
	CheckAlloc(arguments);
	markup.vt = VT_BSTR;
	markup.bstrVal = SysAllocStringLen(html, length);
	CheckAlloc(markup.bstrVal);
	Check(SafeArrayPutElement(arguments, &index, &markup));
	Check(document->write(arguments));
	Check(document->close());
Cleanup:
	VariantClear(&markup);
	if(arguments)
		SafeArrayDestroy(arguments);
	return hr;
}

static HRESULT FindElement(IHTMLDocument2* document, PCWSTR name, IHTMLElement** element)
{
	HRESULT hr;
	TStackRef<IHTMLDocument3> tree;
	BSTR id = SysAllocString(name);
	CheckAlloc(id);
	Check(document->QueryInterface(IID_PPV_ARGS(&tree)));
	Check(tree->getElementById(id, element));
	CheckIf(!*element, HRESULT_FROM_WIN32(ERROR_NOT_FOUND));
Cleanup:
	SysFreeString(id);
	return hr;
}

class CInteractionSink : public CBaseUnknown, public IDispatch
{
	TStackRef<IHTMLDocument2> m_document;
	TStackRef<IHTMLFormElement> m_form;
	TStackRef<IQuadooComponent> m_label;
	TStackRef<CProbeSite> m_site;
	BOOL m_inline;

	HRESULT OnClick();
	HRESULT OnSubmit();

public:
	UINT m_clicks;
	UINT m_submits;
	HRESULT m_result;
	BOOL m_cancel;
	CRString m_link;

	CInteractionSink(IHTMLDocument2* document, IHTMLFormElement* form, IQuadooComponent* label, BOOL inlineDocument,
		CProbeSite* site = NULL) :
		m_document(document),
		m_form(form),
		m_label(label),
		m_site(site),
		m_inline(inlineDocument),
		m_clicks(0),
		m_submits(0),
		m_result(S_OK),
		m_cancel(FALSE)
	{
	}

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

	STDMETHOD(Invoke)(DISPID id, REFIID, LCID, WORD, DISPPARAMS* params, VARIANT* result, EXCEPINFO*, UINT*)
	{
		m_cancel = FALSE;
		if(!m_form && id == DISPID_HTMLDOCUMENTEVENTS2_ONCLICK)
			m_result = OnClick();
		else if(m_form && id == DISPID_HTMLFORMELEMENTEVENTS2_ONSUBMIT)
		{
			m_result = OnSubmit();
			if(FAILED(m_result))
				m_cancel = TRUE;
		}
		else
			return S_OK;
		if(result)
		{
			VariantInit(result);
			result->vt = VT_BOOL;
			result->boolVal = m_cancel ? VARIANT_FALSE : VARIANT_TRUE;
		}
		if(m_cancel && params && params->cArgs && params->rgvarg[0].vt == VT_DISPATCH && params->rgvarg[0].pdispVal)
		{
			TStackRef<IHTMLEventObj> event;
			if(SUCCEEDED(params->rgvarg[0].pdispVal->QueryInterface(IID_PPV_ARGS(&event))))
			{
				VARIANT cancelled;
				VariantInit(&cancelled);
				cancelled.vt = VT_BOOL;
				cancelled.boolVal = VARIANT_FALSE;
				event->put_returnValue(cancelled);
			}
		}
		return S_OK;
	}
};

inline HRESULT CInteractionSink::OnClick()
{
	HRESULT hr;
	TStackRef<IHTMLWindow2> window;
	TStackRef<IHTMLEventObj> event;
	TStackRef<IHTMLElement> element;
	BSTR href = NULL;
	BSTR target = NULL;
	Check(m_document->get_parentWindow(&window));
	Check(window->get_event(&event));
	CheckIfIgnore(!event, S_FALSE);
	Check(event->get_srcElement(&element));
	while(element)
	{
		TStackRef<IHTMLAnchorElement> anchor;
		TStackRef<IHTMLElement> parent;
		if(SUCCEEDED(element->QueryInterface(IID_PPV_ARGS(&anchor))))
		{
			Check(anchor->get_href(&href));
			Check(anchor->get_target(&target));
			if(SysStringLen(href))
			{
				CRString destination;
				Check(RStrCreateW(SysStringLen(href), href, &destination));
				m_link = destination;
				m_clicks++;
				m_cancel = target && 0 == lstrcmpiW(target, L"_blank");
				printf("  OnHyperlink: %ls target=%ls cancel=%d\n", href, target ? target : L"", m_cancel);
			}
			break;
		}
		Check(element->get_parentElement(&parent));
		element = parent;
	}
Cleanup:
	SysFreeString(target);
	SysFreeString(href);
	return hr;
}

static HRESULT LabelText(IQuadooComponent* label, RSTRING value, CRString& actual)
{
	HRESULT hr;
	TStackRef<IQuadooProperties> props;
	TStackRef<IQuadooPropertyDescriptors> descriptors;
	UINT index;
	UINT count;
	Check(label->GetProperties(&props));
	Check(props->GetDescriptors(&descriptors));
	Check(descriptors->GetCount(&count));
	for(index = 0; index < count; index++)
	{
		TStackRef<IQuadooPropertyDescriptor> descriptor;
		CRString name;
		Check(descriptors->GetAt(index, &descriptor));
		Check(descriptor->GetName(&name));
		if(name == RSTRING_CAST(L"Caption"))
			break;
	}
	CheckIf(index == count, DISP_E_MEMBERNOTFOUND);
	if(value)
	{
		Check(props->SetValueString(index, value));
	}
	Check(props->GetValueString(index, &actual));
Cleanup:
	return hr;
}

class CScriptBrowser : public CBaseUnknown, public CQuadooObjectImpl
{
	TStackRef<IHTMLDocument2> m_document;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE_PATH(IQuadooObject, CQuadooObjectImpl)
	END_UNK_MAP

	CScriptBrowser(IHTMLDocument2* document) :
		m_document(document)
	{
	}

	STDMETHOD(GetProperty)(IQuadooVM*, RSTRING name, QuadooVM::QVARIANT* result)
	{
		HRESULT hr;
		TStackRef<IDispatch> dispatch;
		CRString member(name);
		result->eType = QuadooVM::Null;
		if(member == RSTRING_CAST(L"Script"))
		{
			Check(m_document->get_Script(&dispatch));
		}
		else if(member == RSTRING_CAST(L"DOM"))
		{
			TStackRef<IHTMLDocument3> tree;
			TStackRef<IHTMLElement> root;
			Check(m_document->QueryInterface(IID_PPV_ARGS(&tree)));
			Check(tree->get_documentElement(&root));
			Check(root->QueryInterface(IID_PPV_ARGS(&dispatch)));
		}
		else
		{
			CheckIf(TRUE, DISP_E_MEMBERNOTFOUND);
		}
		Check(QVMWrapDispatchObject(dispatch, &result->pObject));
		result->eType = QuadooVM::Object;
	Cleanup:
		return hr;
	}
};

class CScriptSubmit : public CBaseUnknown, public CQuadooObjectImpl
{
	TStackRef<IQuadooEventArgs> m_args;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE_PATH(IQuadooObject, CQuadooObjectImpl)
	END_UNK_MAP

	CScriptSubmit(IQuadooEventArgs* args) :
		m_args(args)
	{
	}

	STDMETHOD(GetProperty)(IQuadooVM*, RSTRING name, QuadooVM::QVARIANT* result)
	{
		HRESULT hr = S_OK;
		CRString member(name);
		result->eType = QuadooVM::Null;
		if(member == RSTRING_CAST(L"Action") || member == RSTRING_CAST(L"Method"))
		{
			Check(m_args->GetString(member == RSTRING_CAST(L"Action") ? 0 : 1, &result->rstrVal));
			result->eType = QuadooVM::String;
		}
		else if(member == RSTRING_CAST(L"Form"))
		{
			TStackRef<IQuadooEventObjectArgs> objects;
			TStackRef<IUnknown> object;
			TStackRef<IDispatch> dispatch;
			Check(m_args.QueryInterface(&objects));
			Check(objects->GetObject(2, &object));
			Check(object->QueryInterface(IID_PPV_ARGS(&dispatch)));
			Check(QVMWrapDispatchObject(dispatch, &result->pObject));
			result->eType = QuadooVM::Object;
		}
		else if(member == RSTRING_CAST(L"Cancel"))
		{
			BOOL cancelled;
			Check(m_args->GetBool(3, &cancelled));
			result->eType = QuadooVM::Bool;
			result->fVal = cancelled != FALSE;
		}
		else
		{
			hr = DISP_E_MEMBERNOTFOUND;
		}
	Cleanup:
		return hr;
	}

	STDMETHOD(SetProperty)(IQuadooVM*, RSTRING name, QuadooVM::QVARIANT* value)
	{
		HRESULT hr;
		CheckIf(!(CRString(name) == RSTRING_CAST(L"Cancel")), E_ACCESSDENIED);
		CheckIf(value->eType != QuadooVM::Bool, DISP_E_TYPEMISMATCH);
		Check(m_args->SetBool(3, value->fVal));
	Cleanup:
		return hr;
	}
};

class CScriptLabel : public CBaseUnknown, public CQuadooObjectImpl
{
	TStackRef<IQuadooComponent> m_label;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE_PATH(IQuadooObject, CQuadooObjectImpl)
	END_UNK_MAP

	CScriptLabel(IQuadooComponent* label) :
		m_label(label)
	{
	}

	STDMETHOD(SetProperty)(IQuadooVM*, RSTRING name, QuadooVM::QVARIANT* value)
	{
		HRESULT hr;
		CRString actual;
		CheckIf(!(CRString(name) == RSTRING_CAST(L"Caption")), DISP_E_MEMBERNOTFOUND);
		CheckIf(value->eType != QuadooVM::String, DISP_E_TYPEMISMATCH);
		Check(LabelText(m_label, value->rstrVal, actual));
	Cleanup:
		return hr;
	}
};

class CCompilerTrace : public IQuadooCompilerStatus
{
public:
	VOID STDMETHODCALLTYPE OnCompilerAddFile(PCWSTR, INT)
	{
	}

	VOID STDMETHODCALLTYPE OnCompilerStatus(PCWSTR)
	{
	}

	VOID STDMETHODCALLTYPE OnCompilerError(HRESULT code, INT line, PCWSTR file, PCWSTR message)
	{
		printf("  script compiler: %ls:%d 0x%08lx %ls\n", file, line, code, message);
	}

	STDMETHODIMP OnCompilerResolvePath(PCWSTR, PWSTR, INT)
	{
		return E_NOTIMPL;
	}
};

static HRESULT RunFixtureScript(PCWSTR function, IQuadooObject* first, IQuadooObject* second, QuadooVM::QVARIANT* result)
{
	HRESULT hr;
	HRESULT registered;
	CCompilerTrace compiler;
	TStackRef<ISequentialStream> executable;
	TStackRef<IQuadooInstanceLoader> loader;
	TStackRef<IQuadooVM> vm;
	TStackRef<IQuadooObject> exception;
	QuadooVM::QVARIANT value = {QuadooVM::Object};
	ULONG ordinal;
	DWORD count;
	static const WCHAR program[] = L"WebBrowserSpike";
	static const WCHAR script[] =
		L"function CheckBrowser(Browser) {"
		L" var echo = Browser.Script.Echo(\"round trip\");"
		L" Browser.DOM.className = \"spike\";"
		L" return echo + \" \" + Browser.DOM.tagName;"
		L"}"
		L"function OnSubmit(args, Label) {"
		L" Label.Caption = args.Form.username.value + \", \" + args.Form.age.value;"
		L" if(args.Cancel) { args.Cancel = true; }"
		L" return args.Action + \" \" + args.Method;"
		L"}";
	Check(QuadooAllocStream(&executable));
	Check(QuadooParseTextToStream(program, StaticLength(program), script, StaticLength(script), 0, executable, NULL, &compiler));
	Check(QVMCreateLoader(NULL, &loader));
	Check(loader->AddInstance(RSTRING_CAST(program), NULL, executable, QuadooStreamDataSize(executable), NULL));
	Check(loader->LoadVM(RSTRING_CAST(program), &registered, &vm));
	Check(vm->RunConstructor(&exception));
	CheckIf(exception, E_FAIL);
	Check(vm->FindFunction(function, &ordinal, &count));
	CheckIf(count != (second ? 2 : 1), DISP_E_BADPARAMCOUNT);
	if(second)
	{
		value.pObject = second;
		Check(vm->PushValue(&value));
	}
	value.pObject = first;
	Check(vm->PushValue(&value));
	Check(vm->RunFunction(ordinal, result));
	CheckIf(result->eType == QuadooVM::Object, E_FAIL);
Cleanup:
	if(FAILED(hr) && result->eType == QuadooVM::Object)
	{
		QuadooVM::QVARIANT description = {QuadooVM::Null};
		QuadooVM::QVPARAMS empty = {0};
		if(SUCCEEDED(result->pObject->Invoke(NULL, RSTRING_CAST(L"ToString"), &empty, &description)) &&
			description.eType == QuadooVM::String)
			printf("  QuadooScript: %ls\n", RStrToWide(description.rstrVal));
		QVMClearVariant(&description);
	}
	if(vm)
		vm->Unload();
	return hr;
}

inline HRESULT CInteractionSink::OnSubmit()
{
	HRESULT hr;
	static const QF::ArgumentSpec properties[] =
	{
		{L"Action", QuadooForm::ValueString, FALSE},
		{L"Method", QuadooForm::ValueString, FALSE},
		{L"Form", QuadooForm::ValueObject, FALSE},
		{L"Cancel", QuadooForm::ValueBool, TRUE}
	};
	static const QF::EventSpec spec = {L"OnSubmit", 0, ARRAYSIZE(properties), properties, 0};
	TStackRef<IHTMLElement> element;
	TStackRef<QF::CEventArgs> args;
	TStackRef<CScriptSubmit> scriptArgs;
	TStackRef<CScriptLabel> scriptLabel;
	CRString action;
	CRString method;
	CRString expected;
	CRString actual;
	BSTR attribute = NULL;
	BSTR verb = NULL;
	BSTR submission = NULL;
	BSTR base = NULL;
	VARIANT raw;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	BOOL cancelled = FALSE;
	VariantInit(&raw);
	m_submits++;
	m_cancel = m_inline;
	Check(m_form->QueryInterface(IID_PPV_ARGS(&element)));
	attribute = SysAllocString(L"action");
	CheckAlloc(attribute);
	Check(element->getAttribute(attribute, 2, &raw));
	Check(RStrCreateW(raw.vt == VT_BSTR ? SysStringLen(raw.bstrVal) : 0, raw.vt == VT_BSTR ? raw.bstrVal : L"", &action));
	Check(m_form->get_method(&verb));
	if(SysStringLen(verb))
	{
		CharUpperBuffW(verb, SysStringLen(verb));
		Check(RStrCreateW(SysStringLen(verb), verb, &method));
	}
	else
	{
		Check(RStrCreateW(StaticLength(L"GET"), L"GET", &method));
	}
	args.Attach(__new QF::CEventArgs(&spec, m_label));
	CheckAlloc(args);
	Check(args->Initialize());
	args->SetNativeString(0, action);
	args->SetNativeString(1, method);
	args->SetNativeObject(2, m_form);
	args->SetNativeValue(3, m_inline);
	Check(args->GetBool(3, &cancelled));
	printf("  OnSubmit: action=%ls method=%ls defaultCancel=%d\n", action.c_wstr(), method.c_wstr(), cancelled);
	CheckIf(!(action == RSTRING_CAST(L"/action")), E_UNEXPECTED);
	CheckIf(!(method == RSTRING_CAST(L"POST")) && !(method == RSTRING_CAST(L"GET")), E_UNEXPECTED);
	scriptArgs.Attach(__new CScriptSubmit(args));
	CheckAlloc(scriptArgs);
	scriptLabel.Attach(__new CScriptLabel(m_label));
	CheckAlloc(scriptLabel);
	Check(RunFixtureScript(L"OnSubmit", scriptArgs, scriptLabel, &result));
	Check(RStrFormatW(&expected, L"%ls %ls", action.c_wstr(), method.c_wstr()));
	CheckIf(result.eType != QuadooVM::String || !(expected == result.rstrVal), E_UNEXPECTED);
	Check(LabelText(m_label, NULL, actual));
	CheckIf(!(actual == RSTRING_CAST(L"Ada, 37")), E_UNEXPECTED);
	printf("  QuadooForm Label: %ls\n", actual.c_wstr());
	m_cancel = args->Cancelled();
	if(m_site && !m_inline && !m_cancel && method == RSTRING_CAST(L"POST"))
	{
		WCHAR resolved[512];
		DWORD length = ARRAYSIZE(resolved);
		CRString address;
		Check(m_form->get_action(&submission));
		Check(m_document->get_URL(&base));
		Check(CoInternetCombineUrl(base, submission, 0, resolved, ARRAYSIZE(resolved), &length, 0));
		Check(RStrCreateW(lstrlenW(resolved), resolved, &address));
		m_site->PermitFixturePost(address);
	}
Cleanup:
	QVMClearVariant(&result);
	VariantClear(&raw);
	SysFreeString(base);
	SysFreeString(submission);
	SysFreeString(verb);
	SysFreeString(attribute);
	return hr;
}

struct FormConnection
{
	IHTMLFormElement* form;
	CInteractionSink* sink;
	DWORD cookie;
};

class CFormConnections
{
	TArray<FormConnection> m_connections;

public:
	~CFormConnections()
	{
		for(sysint index = 0; index < m_connections.Length(); index++)
		{
			FormConnection& entry = m_connections[index];
			ComDisconnect(entry.form, DIID_HTMLFormElementEvents2, entry.cookie);
			entry.sink->Release();
			entry.form->Release();
		}
	}

	HRESULT Scan(IHTMLDocument2* document, IQuadooComponent* label, BOOL inlineDocument, CProbeSite* site)
	{
		HRESULT hr;
		TStackRef<IHTMLElementCollection> forms;
		LONG count;
		Check(document->get_forms(&forms));
		Check(forms->get_length(&count));
		for(LONG index = 0; index < count; index++)
		{
			TStackRef<IDispatch> dispatch;
			TStackRef<IHTMLFormElement> form;
			TStackRef<CInteractionSink> sink;
			VARIANT position = {VT_I4};
			VARIANT noIndex = {VT_EMPTY};
			position.lVal = index;
			Check(forms->item(position, noIndex, &dispatch));
			Check(dispatch->QueryInterface(IID_PPV_ARGS(&form)));
			BOOL connected = FALSE;
			for(sysint prior = 0; prior < m_connections.Length(); prior++)
			{
				TStackRef<IUnknown> currentIdentity;
				TStackRef<IUnknown> priorIdentity;
				Check(form->QueryInterface(IID_PPV_ARGS(&currentIdentity)));
				Check(m_connections[prior].form->QueryInterface(IID_PPV_ARGS(&priorIdentity)));
				if(static_cast<IUnknown*>(currentIdentity) == static_cast<IUnknown*>(priorIdentity))
					connected = TRUE;
			}
			if(connected)
				continue;
			sink.Attach(__new CInteractionSink(document, form, label, inlineDocument, site));
			CheckAlloc(sink);
			FormConnection entry = {form, sink, 0};
			Check(ComConnect(form, static_cast<IDispatch*>(sink), DIID_HTMLFormElementEvents2, &entry.cookie));
			hr = m_connections.Append(entry);
			if(FAILED(hr))
				ComDisconnect(form, DIID_HTMLFormElementEvents2, entry.cookie);
			Check(hr);
			form.Detach();
			sink.Detach();
		}
	Cleanup:
		return hr;
	}

	UINT Submits(HRESULT* result)
	{
		UINT count = 0;
		*result = S_OK;
		for(sysint index = 0; index < m_connections.Length(); index++)
		{
			CInteractionSink* sink = m_connections[index].sink;
			count += sink->m_submits;
			if(FAILED(sink->m_result))
				*result = sink->m_result;
		}
		return count;
	}
};
