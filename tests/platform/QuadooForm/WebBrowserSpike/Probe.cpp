#include <winsock2.h>
#include <windows.h>
#include <mshtml.h>
#include <mshtmdid.h>
#include <urlmon.h>
#include <shlwapi.h>
#include <stdio.h>
#include "DocObjHost.h"
#include "Library\Util\RString.h"
#include "Interaction.h"

#define SPIKE_FORMS_BODY \
	"<a id='link' href='/next'><b id='linkText'>ordinary link</b></a> " \
	"<a id='blank' href='/popup' target='_blank'>new window</a>" \
	"<form id='first' action='/action' method='post'>" \
	"<input id='username' name='username' value='Ada'><input name='age' value='37'>" \
	"<input type='submit' id='send' value='First'></form>" \
	"<form id='second' action='/action'>" \
	"<input name='username' value='Ada'><input name='age' value='37'>" \
	"<input type='submit' id='sendSecond' value='Second'></form>" \
	"<script>function Echo(s){return s;} function HasExternal(){return window.external != null;}" \
	"function CrossOrigin(s){try{var x=new XMLHttpRequest();x.open('GET',s,false);x.send();return true;}catch(e){return false;}}" \
	"function SetLocation(s){location.href=s;} function OpenPopup(s){return window.open(s,'_blank')==null;}" \
	"function SubmitToFrame(){var f=document.createElement('iframe');f.name='unsupported';document.body.appendChild(f);" \
	"var form=document.getElementById('first');form.target='unsupported';try{form.submit();}finally{form.target='';}}" \
	"function AddForm(){document.body.insertAdjacentHTML('beforeEnd',\"<form action='/action'>" \
	"<input name='username' value='Ada'><input name='age' value='37'>" \
	"<input type='submit' id='sendDynamic'></form>\");}</script>"

class CFixtureServer
{
	SOCKET m_socket;
	HANDLE m_worker;
	volatile LONG m_stopping;
	volatile LONG m_actions;
	volatile LONG m_expectedPosts;
	volatile LONG m_cacheRequests;
	volatile LONG m_revalidations;
	volatile LONG m_slowRequests;
	USHORT m_port;

	static DWORD WINAPI Serve(LPVOID state)
	{
		static_cast<CFixtureServer*>(state)->Run();
		return 0;
	}

	VOID Run()
	{
		while(!m_stopping)
		{
			fd_set incoming;
			timeval wait = {0, 50000};
			FD_ZERO(&incoming);
			FD_SET(m_socket, &incoming);
			if(select(0, &incoming, NULL, NULL, &wait) <= 0)
				continue;
			SOCKET client = accept(m_socket, NULL, NULL);
			if(client == INVALID_SOCKET)
				continue;
			Respond(client);
			closesocket(client);
		}
	}

	VOID Respond(SOCKET client)
	{
		DWORD timeout = 1000;
		CHAR request[4096];
		setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const CHAR*>(&timeout), sizeof(timeout));
		INT length = recv(client, request, sizeof(request) - 1, 0);
		if(length <= 0)
			return;
		request[length] = '\0';
		PCSTR path = StrChrA(request, ' ');
		if(path)
			path++;
		PCSTR end = path ? StrChrA(path, ' ') : NULL;
		PCSTR status = "200 OK";
		PCSTR headers = "Cache-Control: no-store\r\n";
		PCSTR mime = "text/html";
		PCSTR body = "<html><body id='ok'>fixture success<script>function Echo(s){return s;} function ExternalType(){return typeof window.external;}</script></body></html>";
		if(!end || (0 != StrCmpNA(request, "GET ", 4) && 0 != StrCmpNA(request, "POST ", 5)))
		{
			printf("  server: non-HTTP input (TLS mismatch fixture)\n");
			return;
		}
		printf("  server: %.*s\n", static_cast<INT>(end - request), request);
		if(0 == StrCmpNA(path, "/redirect-error", 15))
		{
			status = "302 Found";
			headers = "Location: /missing\r\n";
			body = "";
		}
		else if(0 == StrCmpNA(path, "/redirect", 9))
		{
			status = "302 Found";
			headers = "Location: /ok\r\n";
			body = "";
		}
		else if(0 == StrCmpNA(path, "/missing", 8))
		{
			status = "404 Not Found";
			body = "<html><body id='missing'>fixture 404 response</body></html>";
		}
		else if(0 == StrCmpNA(path, "/broken", 7))
		{
			status = "500 Internal Server Error";
			body = "";
		}
		else if(0 == StrCmpNA(path, "/drop", 5))
		{
			return;
		}
		else if(0 == StrCmpNA(path, "/forms", 6))
		{
			body = "<html><body>" SPIKE_FORMS_BODY "</body></html>";
		}
		else if(0 == StrCmpNA(path, "/early", 6))
		{
			body = "<html><body><script>var startupBlocked=window.open('/popup?startup','_blank')==null;"
				"function StartupBlocked(){return startupBlocked;}</script></body></html>";
		}
		else if(0 == StrCmpNA(path, "/cached", 7))
		{
			headers = "Cache-Control: public, max-age=3600\r\n";
			InterlockedIncrement(&m_cacheRequests);
		}
		else if(0 == StrCmpNA(path, "/revalidate", 11))
		{
			headers = "Cache-Control: public, max-age=0\r\nETag: \"qf-spike\"\r\nLast-Modified: Mon, 1 Jan 2024 00:00:00 GMT\r\n";
			if(StrStrIA(request, "If-None-Match:") || StrStrIA(request, "If-Modified-Since:"))
			{
				status = "304 Not Modified";
				body = "";
				InterlockedIncrement(&m_revalidations);
			}
		}
		else if(0 == StrCmpNA(path, "/empty", 6))
		{
			status = "204 No Content";
			body = "";
		}
		else if(0 == StrCmpNA(path, "/bare304", 8))
		{
			status = "304 Not Modified";
			body = "";
		}
		else if(0 == StrCmpNA(path, "/binary", 7))
		{
			mime = "application/octet-stream";
			body = "binary fixture";
		}
		else if(0 == StrCmpNA(path, "/slow", 5))
		{
			InterlockedIncrement(&m_slowRequests);
			Sleep(450);
		}
		else if(0 == StrCmpNA(path, "/action", 7) || 0 == StrCmpNA(path, "/popup", 6) ||
			0 == StrCmpNA(path, "/cross-origin", 13) ||
			0 == StrCmpNA(path, "/next", 5))
		{
			InterlockedIncrement(&m_actions);
			if(0 == StrCmpNA(request, "POST /action ", 13))
			{
				PCSTR payload = StrStrA(request, "\r\n\r\n");
				while(payload && request + length - (payload + 4) < 19 && length < sizeof(request) - 1)
				{
					INT received = recv(client, request + length, sizeof(request) - length - 1, 0);
					if(received <= 0)
						break;
					length += received;
					request[length] = '\0';
				}
				if(payload && 0 == StrCmpNA(payload + 4, "username=Ada&age=37", 19))
				{
					InterlockedIncrement(&m_expectedPosts);
					puts("  server: verified username=Ada&age=37 in POST body");
				}
			}
		}
		CHAR response[2048];
		INT count = _snprintf_s(response, ARRAYSIZE(response), _TRUNCATE,
			"HTTP/1.1 %s\r\n%sContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
			status, headers, mime, lstrlenA(body), body);
		if(count > 0)
			send(client, response, count, 0);
	}

public:
	CFixtureServer() :
		m_socket(INVALID_SOCKET),
		m_worker(NULL),
		m_stopping(0),
		m_actions(0),
		m_expectedPosts(0),
		m_cacheRequests(0),
		m_revalidations(0),
		m_slowRequests(0),
		m_port(0)
	{
	}

	~CFixtureServer()
	{
		InterlockedExchange(&m_stopping, 1);
		if(m_worker)
		{
			WaitForSingleObject(m_worker, INFINITE);
			CloseHandle(m_worker);
		}
		if(m_socket != INVALID_SOCKET)
			closesocket(m_socket);
	}

	HRESULT Start()
	{
		HRESULT hr = S_OK;
		sockaddr_in local = {0};
		INT size = sizeof(local);
		m_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		CheckIf(m_socket == INVALID_SOCKET, HRESULT_FROM_WIN32(WSAGetLastError()));
		local.sin_family = AF_INET;
		local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		CheckIf(SOCKET_ERROR == bind(m_socket, reinterpret_cast<const sockaddr*>(&local), size), HRESULT_FROM_WIN32(WSAGetLastError()));
		CheckIf(SOCKET_ERROR == getsockname(m_socket, reinterpret_cast<sockaddr*>(&local), &size), HRESULT_FROM_WIN32(WSAGetLastError()));
		m_port = ntohs(local.sin_port);
		CheckIf(SOCKET_ERROR == listen(m_socket, SOMAXCONN), HRESULT_FROM_WIN32(WSAGetLastError()));
		m_worker = CreateThread(NULL, 0, Serve, this, 0, NULL);
		CheckIf(!m_worker, HRESULT_FROM_WIN32(GetLastError()));
	Cleanup:
		return hr;
	}

	USHORT Port() const
	{
		return m_port;
	}

	LONG Actions()
	{
		return InterlockedCompareExchange(&m_actions, 0, 0);
	}

	LONG ExpectedPosts()
	{
		return InterlockedCompareExchange(&m_expectedPosts, 0, 0);
	}

	LONG CacheRequests()
	{
		return InterlockedCompareExchange(&m_cacheRequests, 0, 0);
	}

	LONG Revalidations()
	{
		return InterlockedCompareExchange(&m_revalidations, 0, 0);
	}

	LONG SlowRequests()
	{
		return InterlockedCompareExchange(&m_slowRequests, 0, 0);
	}
};

class CBindTrace : public CBaseUnknown, public IBindStatusCallback, public IHttpNegotiate
{
	TStackRef<IBindStatusCallback> m_previous;
	TStackRef<IBinding> m_binding;
	TStackRef<CProbeSite> m_site;
	HWND m_window;
	BINDINFO m_post;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IBindStatusCallback)
		UNK_INTERFACE(IHttpNegotiate)
	END_UNK_MAP

	DWORD m_http;
	BOOL m_stopped;
	HRESULT m_status;
	HRESULT m_attachStatus;
	TStackRef<IOleObject> m_object;
	CRString m_redirect;

	CBindTrace() :
		m_window(NULL),
		m_http(0),
		m_stopped(FALSE),
		m_status(E_PENDING),
		m_attachStatus(E_PENDING)
	{
		ZeroMemory(&m_post, sizeof(m_post));
		m_post.cbSize = sizeof(m_post);
	}

	~CBindTrace()
	{
		ReleaseBindInfo(&m_post);
	}

	VOID SetSite(CProbeSite* site, HWND window)
	{
		m_site = site;
		m_window = window;
	}

	HRESULT SetPost(const BINDINFO* post)
	{
		return post ? CopyBindInfo(post, &m_post) : S_OK;
	}

	VOID Abort()
	{
		TStackRef<IBinding> binding(m_binding);
		if(binding)
			binding->Abort();
	}

	HRESULT AttachTo(IBindCtx* context)
	{
		return RegisterBindStatusCallback(context, this, &m_previous, 0);
	}

	STDMETHOD(OnStartBinding)(DWORD reserved, IBinding* binding)
	{
		puts("  bind: start");
		m_binding = binding;
		return m_previous ? m_previous->OnStartBinding(reserved, binding) : S_OK;
	}

	STDMETHOD(GetPriority)(LONG* priority)
	{
		return m_previous ? m_previous->GetPriority(priority) : E_NOTIMPL;
	}

	STDMETHOD(OnLowResource)(DWORD reserved)
	{
		return m_previous ? m_previous->OnLowResource(reserved) : S_OK;
	}

	STDMETHOD(OnProgress)(ULONG progress, ULONG maximum, ULONG status, LPCWSTR text)
	{
		if(status == BINDSTATUS_REDIRECTING)
		{
			printf("  bind: redirect %ls\n", text ? text : L"");
			CRString url;
			if(text && SUCCEEDED(RStrCreateW(lstrlenW(text), text, &url)))
				m_redirect = url;
		}
		return m_previous ? m_previous->OnProgress(progress, maximum, status, text) : S_OK;
	}

	STDMETHOD(OnStopBinding)(HRESULT status, LPCWSTR error)
	{
		m_stopped = TRUE;
		m_status = status;
		m_binding.Release();
		printf("  bind: stop 0x%08lx\n", status);
		return m_previous ? m_previous->OnStopBinding(status, error) : S_OK;
	}

	STDMETHOD(GetBindInfo)(DWORD* flags, BINDINFO* info)
	{
		if(m_previous)
			return m_previous->GetBindInfo(flags, info);
		*flags = BINDF_ASYNCHRONOUS | BINDF_ASYNCSTORAGE | BINDF_GETNEWESTVERSION | BINDF_NOWRITECACHE;
		return m_post.dwBindVerb == BINDVERB_POST ? CopyBindInfo(&m_post, info) : S_OK;
	}

	STDMETHOD(OnDataAvailable)(DWORD flags, DWORD size, FORMATETC* format, STGMEDIUM* storage)
	{
		return m_previous ? m_previous->OnDataAvailable(flags, size, format, storage) : S_OK;
	}

	STDMETHOD(OnObjectAvailable)(REFIID iid, IUnknown* object)
	{
		if(object)
		{
			object->QueryInterface(IID_PPV_ARGS(&m_object));
			printf("  bind: object available, IOleObject=%d\n", !!m_object);
			if(m_object && m_site)
			{
				TStackRef<IHTMLDocument2> document;
				BSTR state = NULL;
				m_attachStatus = m_object->QueryInterface(IID_PPV_ARGS(&document));
				if(FAILED(m_attachStatus))
					return m_attachStatus;
				document->get_readyState(&state);
				printf("  bind: document readyState before attaching site=%ls\n", state ? state : L"");
				SysFreeString(state);
				m_attachStatus = m_site->SetBoundObject(m_window, m_object);
				return m_attachStatus;
			}
		}
		return m_previous ? m_previous->OnObjectAvailable(iid, object) : S_OK;
	}

	STDMETHOD(BeginningTransaction)(LPCWSTR url, LPCWSTR request, DWORD reserved, LPWSTR* headers)
	{
		TStackRef<IHttpNegotiate> negotiate;
		*headers = NULL;
		if(m_previous)
			m_previous.QueryInterface(&negotiate);
		if(m_post.dwBindVerb == BINDVERB_POST)
		{
			static const WCHAR contentType[] = L"Content-Type: application/x-www-form-urlencoded\r\n";
			*headers = static_cast<LPWSTR>(CoTaskMemAlloc(sizeof(contentType)));
			if(!*headers)
				return E_OUTOFMEMORY;
			CopyMemory(*headers, contentType, sizeof(contentType));
		}
		return negotiate ? negotiate->BeginningTransaction(url, request, reserved, headers) : S_OK;
	}

	STDMETHOD(OnResponse)(DWORD code, LPCWSTR response, LPCWSTR request, LPWSTR* headers)
	{
		TStackRef<IHttpNegotiate> negotiate;
		*headers = NULL;
		m_http = code;
		printf("  bind: HTTP %lu\n", code);
		if(m_previous)
			m_previous.QueryInterface(&negotiate);
		return negotiate ? negotiate->OnResponse(code, response, request, headers) : S_OK;
	}
};

class CObservedMoniker : public CBaseUnknown, public IMoniker
{
	TStackRef<IMoniker> m_moniker;
	TStackRef<CBindTrace> m_trace;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IMoniker)
		UNK_INTERFACE_PATH(IPersist, IMoniker)
		UNK_INTERFACE_PATH(IPersistStream, IMoniker)
	END_UNK_MAP

	CObservedMoniker(IMoniker* moniker, CBindTrace* trace) :
		m_moniker(moniker),
		m_trace(trace)
	{
	}

	STDMETHOD(GetClassID)(CLSID* clsid)
	{
		return m_moniker->GetClassID(clsid);
	}

	STDMETHOD(IsDirty)()
	{
		return m_moniker->IsDirty();
	}

	STDMETHOD(Load)(IStream* stream)
	{
		return m_moniker->Load(stream);
	}

	STDMETHOD(Save)(IStream* stream, BOOL clear)
	{
		return m_moniker->Save(stream, clear);
	}

	STDMETHOD(GetSizeMax)(ULARGE_INTEGER* size)
	{
		return m_moniker->GetSizeMax(size);
	}

	STDMETHOD(BindToObject)(IBindCtx* context, IMoniker* left, REFIID iid, VOID** object)
	{
		puts("  moniker: BindToObject");
		return m_moniker->BindToObject(context, left, iid, object);
	}

	STDMETHOD(BindToStorage)(IBindCtx* context, IMoniker* left, REFIID iid, VOID** object)
	{
		HRESULT hr;
		puts("  moniker: BindToStorage");
		Check(m_trace->AttachTo(context));
		Check(m_moniker->BindToStorage(context, left, iid, object));
	Cleanup:
		return hr;
	}

	STDMETHOD(Reduce)(IBindCtx* context, DWORD depth, IMoniker** left, IMoniker** reduced)
	{
		return m_moniker->Reduce(context, depth, left, reduced);
	}

	STDMETHOD(ComposeWith)(IMoniker* right, BOOL onlyNonGeneric, IMoniker** composite)
	{
		return m_moniker->ComposeWith(right, onlyNonGeneric, composite);
	}

	STDMETHOD(Enum)(BOOL forward, IEnumMoniker** items)
	{
		return m_moniker->Enum(forward, items);
	}

	STDMETHOD(IsEqual)(IMoniker* other)
	{
		return m_moniker->IsEqual(other);
	}

	STDMETHOD(Hash)(DWORD* hash)
	{
		return m_moniker->Hash(hash);
	}

	STDMETHOD(IsRunning)(IBindCtx* context, IMoniker* left, IMoniker* newlyRunning)
	{
		return m_moniker->IsRunning(context, left, newlyRunning);
	}

	STDMETHOD(GetTimeOfLastChange)(IBindCtx* context, IMoniker* left, FILETIME* time)
	{
		return m_moniker->GetTimeOfLastChange(context, left, time);
	}

	STDMETHOD(Inverse)(IMoniker** inverse)
	{
		return m_moniker->Inverse(inverse);
	}

	STDMETHOD(CommonPrefixWith)(IMoniker* other, IMoniker** prefix)
	{
		return m_moniker->CommonPrefixWith(other, prefix);
	}

	STDMETHOD(RelativePathTo)(IMoniker* other, IMoniker** relative)
	{
		return m_moniker->RelativePathTo(other, relative);
	}

	STDMETHOD(GetDisplayName)(IBindCtx* context, IMoniker* left, LPOLESTR* name)
	{
		return m_moniker->GetDisplayName(context, left, name);
	}

	STDMETHOD(ParseDisplayName)(IBindCtx* context, IMoniker* left, LPOLESTR name, ULONG* eaten, IMoniker** moniker)
	{
		return m_moniker->ParseDisplayName(context, left, name, eaten, moniker);
	}

	STDMETHOD(IsSystemMoniker)(DWORD* type)
	{
		return m_moniker->IsSystemMoniker(type);
	}
};

static VOID Pump(DWORD duration)
{
	DWORD start = GetTickCount();
	do
	{
		MSG msg;
		while(PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		MsgWaitForMultipleObjects(0, NULL, FALSE, 15, QS_ALLINPUT);
	} while(GetTickCount() - start < duration);
}

namespace QF
{
	// Events.cpp also contains layout and identity helpers outside this probe.
	UINT SystemDPI(HWND)
	{
		DebugBreak();
		return 96;
	}

	HRESULT ValidateVisualComponentIdentity(IQuadooControlContainer*, RSTRING, REFGUID, BOOL)
	{
		DebugBreak();
		return E_NOTIMPL;
	}
}

static HRESULT RunPageMethod(IHTMLDocument2* document, RSTRING name, RSTRING input, QuadooVM::QVARIANT* result)
{
	HRESULT hr;
	TStackRef<IDispatch> dispatch;
	TStackRef<IQuadooObject> wrapper;
	QuadooVM::QVPARAMS parameters = {0};
	QuadooVM::QVARIANT argument = {QuadooVM::Null};
	if(input)
	{
		argument.eType = QuadooVM::String;
		argument.rstrVal = input;
		parameters.cArgs = 1;
		parameters.pqvArgs = &argument;
	}
	Check(document->get_Script(&dispatch));
	Check(QVMWrapDispatchObject(dispatch, &wrapper));
	Check(wrapper->Invoke(NULL, name, &parameters, result));
Cleanup:
	return hr;
}

static HRESULT ProbeDOM(IHTMLDocument2* document)
{
	HRESULT hr;
	TStackRef<IHTMLDocument3> tree;
	TStackRef<IHTMLElement> root;
	TStackRef<CScriptBrowser> browser;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	BSTR actual = NULL;
	browser.Attach(__new CScriptBrowser(document));
	CheckAlloc(browser);
	Check(RunFixtureScript(L"CheckBrowser", browser, NULL, &result));
	CheckIf(result.eType != QuadooVM::String || !(CRString(result.rstrVal) == RSTRING_CAST(L"round trip HTML")), E_FAIL);
	Check(document->QueryInterface(IID_PPV_ARGS(&tree)));
	Check(tree->get_documentElement(&root));
	Check(root->get_className(&actual));
	CheckIf(!actual || 0 != lstrcmpW(actual, L"spike"), E_FAIL);
	puts("  Script.Echo, DOM.tagName and DOM.className round-trip passed");
Cleanup:
	SysFreeString(actual);
	QVMClearVariant(&result);
	return hr;
}

static HRESULT ActivateElement(IHTMLDocument2* document, PCWSTR id, BOOL keyboard)
{
	HRESULT hr;
	TStackRef<IHTMLElement> element;
	Check(FindElement(document, id, &element));
	if(keyboard)
	{
		TStackRef<IHTMLElement2> focus;
		Check(element->QueryInterface(IID_PPV_ARGS(&focus)));
		Check(focus->focus());
		HWND target = GetFocus();
		WCHAR cls[80];
		CheckIf(!GetClassNameW(target, cls, ARRAYSIZE(cls)), E_FAIL);
		printf("  keyboard: focus=%ls\n", cls);
		CheckIf(0 != lstrcmpW(cls, L"Internet Explorer_Server"), E_FAIL);
		CheckIf(!PostMessageW(target, WM_KEYDOWN, VK_RETURN, 1), HRESULT_FROM_WIN32(GetLastError()));
		CheckIf(!PostMessageW(target, WM_KEYUP, VK_RETURN, 0xC0000001), HRESULT_FROM_WIN32(GetLastError()));
		Pump(150);
	}
	else
	{
		HRESULT click = element->click();
		CheckIf(FAILED(click) && click != E_ABORT, click);
		hr = S_OK;
	}
Cleanup:
	return hr;
}

static HRESULT MakeLabel(IQuadooControl** form, IQuadooControl** label)
{
	HRESULT hr;
	TStackRef<IQuadooConstructionContext> context;
	TStackRef<IJSONValue> json;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooControlContainer> container;
	QuadooForm::ContextOptions options = {0};
	static const WCHAR source[] = L"{\"type\":\"Form\",\"name\":\"SpikeForm\",\"properties\":{\"Visible\":false},"
		L"\"children\":[{\"type\":\"Label\",\"name\":\"Status\",\"properties\":{\"Caption\":\"Waiting\"}}]}";
	options.cbSize = sizeof(options);
	options.DPI = 96;
	options.Mode = QuadooForm::Runtime;
	Check(QuadooCreateConstructionContext(&options, &context));
	Check(JSONParse(NULL, source, StaticLength(source), &json));
	Check(json->GetObject(&definition));
	Check(QuadooCreateControl(context, NULL, definition, form));
	Check((*form)->QueryInterface(IID_PPV_ARGS(&container)));
	Check(container->FindControl(RSTRING_CAST(L"Status"), label));
Cleanup:
	return hr;
}

static HRESULT StartObjectBind(PCWSTR url, CBindTrace* trace, IBindCtx** context, IOleObject** immediate)
{
	HRESULT hr;
	TStackRef<IMoniker> moniker;
	Check(CreateAsyncBindCtx(0, trace, NULL, context));
	Check(CreateURLMoniker(NULL, url, &moniker));
	Check(moniker->BindToObject(*context, NULL, IID_IOleObject, reinterpret_cast<VOID**>(immediate)));
Cleanup:
	return hr;
}

static HRESULT BindingOutcome(CBindTrace* bind, HRESULT started)
{
	HRESULT outcome = bind->m_stopped ? bind->m_status : started;
	if(FAILED(started))
		outcome = started;
	else if(bind->m_http >= 400)
		outcome = MAKE_HRESULT(SEVERITY_ERROR, FACILITY_HTTP, bind->m_http);
	else if(SUCCEEDED(outcome) && (!bind->m_stopped || bind->m_http < 200 || bind->m_http >= 300))
		outcome = E_UNEXPECTED;
	return outcome;
}

static HRESULT ReadLocation(IHTMLDocument2* document, BOOL inlineDocument, CRString& location)
{
	HRESULT hr;
	BSTR address = NULL;
	if(document && !inlineDocument)
	{
		Check(document->get_URL(&address));
	}
	Check(RStrCreateW(SysStringLen(address), address ? address : L"", &location));
Cleanup:
	SysFreeString(address);
	return hr;
}

static HRESULT ProbeSecurity(IHTMLDocument2* document, PCWSTR address, BOOL inlineDocument, USHORT port)
{
	HRESULT hr;
	TStackRef<IInternetSecurityManager> security;
	TStackRef<IServiceProvider> services;
	TStackRef<IInternetHostSecurityManager> documentSecurity;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	CRString crossOrigin;
	DWORD zone;
	BYTE expected[512];
	BYTE actual[512];
	DWORD expectedSize = sizeof(expected);
	DWORD actualSize = sizeof(actual);
	Check(CoInternetCreateSecurityManager(NULL, &security, 0));
	Check(security->MapUrlToZone(address, &zone, 0));
	Check(security->GetSecurityId(address, expected, &expectedSize, 0));
	HRESULT idStatus = document->QueryInterface(IID_PPV_ARGS(&services));
	if(SUCCEEDED(idStatus))
		idStatus = services->QueryService(__uuidof(IInternetHostSecurityManager), IID_PPV_ARGS(&documentSecurity));
	if(SUCCEEDED(idStatus))
		idStatus = documentSecurity->GetSecurityId(actual, &actualSize, 0);
	BOOL matches = SUCCEEDED(idStatus) && expectedSize == actualSize &&
		0 == memcmp(expected, actual, actualSize);
	printf("  security: default URL zone=%lu document security ID status=0x%08lx matches=%d\n", zone, idStatus, matches);
	if(!inlineDocument)
	{
		Check(RStrFormatW(&crossOrigin, L"http://localhost:%u/cross-origin", port));
		Check(RunPageMethod(document, RSTRING_CAST(L"CrossOrigin"), crossOrigin, &result));
		CheckIf(result.eType != QuadooVM::Bool || result.fVal, E_ACCESSDENIED);
		puts("  cross-origin XMLHttpRequest denied");
	}
	hr = S_OK;
Cleanup:
	QVMClearVariant(&result);
	return hr;
}

static HRESULT ProbeOwnedBind(HWND window, PCWSTR url, DWORD expectedHttp, const BINDINFO* post = NULL);

static HRESULT ProbeInteractions(HWND window, CFixtureServer* server, BOOL inlineDocument, BOOL policy)
{
	HRESULT hr;
	TStackRef<CProbeSite> host;
	TStackRef<IHTMLDocument2> document;
	TStackRef<IQuadooControl> form;
	TStackRef<IQuadooControl> label;
	TStackRef<CBindTrace> binding;
	TStackRef<IBindCtx> bindContext;
	TStackRef<IOleObject> immediate;
	TStackRef<CInteractionSink> clicks;
	TStackRef<IHTMLElement> first;
	TStackRef<IHTMLFormElement> formElement;
	DWORD cookie = 0;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	CRString url;
	CRString html;
	CRString location;
	BSTR address = NULL;
	const LONG initialRequests = server->Actions();
	printf("\ninteractions: inline=%d inlineFormPolicy=%d\n", inlineDocument, policy);
	Check(MakeLabel(&form, &label));
	host.Attach(__new CProbeSite(inlineDocument, policy));
	CheckAlloc(host);
	if(inlineDocument)
	{
		Check(host->Initialize(L"htmlfile", window));
		Check(host->GetDocObj(IID_PPV_ARGS(&document)));
		Check(RStrFormatW(&html, L"<html><head><base href='http://127.0.0.1:%u/'></head><body>%hs</body></html>",
			server->Port(), SPIKE_FORMS_BODY));
		Check(LoadInline(document, html.c_wstr(), RStrLen(html)));
	}
	else
	{
		HRESULT started;
		Check(RStrFormatW(&url, L"http://127.0.0.1:%u/forms", server->Port()));
		binding.Attach(__new CBindTrace);
		CheckAlloc(binding);
		binding->SetSite(host, window);
		started = StartObjectBind(url.c_wstr(), binding, &bindContext, &immediate);
		Pump(650);
		Check(BindingOutcome(binding, started));
		Check(binding->m_attachStatus);
		Check(host->ActivateBoundObject());
		Check(host->GetDocObj(IID_PPV_ARGS(&document)));
	}
	Pump(650);
	Check(document->get_URL(&address));
	Check(ReadLocation(document, inlineDocument, location));
	CheckIf((inlineDocument != FALSE) != location.IsEmpty(), E_UNEXPECTED);
	printf("  document URL=%ls Location='%ls'\n", address ? address : L"", location.c_wstr());
	Check(ProbeDOM(document));
	Check(RunPageMethod(document, RSTRING_CAST(L"HasExternal"), NULL, &result));
	CheckIf(result.eType != QuadooVM::Bool || result.fVal, E_UNEXPECTED);
	puts("  page verified window.external == null");
	QVMClearVariant(&result);
	Check(ProbeSecurity(document, address, inlineDocument, server->Port()));
	{
		CFormConnections forms;
		HRESULT handler;
		UINT original;
		clicks.Attach(__new CInteractionSink(document, NULL, NULL, inlineDocument));
		CheckAlloc(clicks);
		Check(ComConnect(document, static_cast<IDispatch*>(clicks), DIID_HTMLDocumentEvents2, &cookie));
		Check(forms.Scan(document, label, inlineDocument, host));
		Check(ActivateElement(document, L"send", FALSE));
		Pump(200);
		UINT count = forms.Submits(&handler);
		Check(handler);
		CheckIf(count != 1, E_FAIL);
		if(inlineDocument)
		{
			HRESULT keyboard = ActivateElement(document, L"username", TRUE);
			printf("  Enter in text field: activation=0x%08lx submits=%u\n", keyboard, forms.Submits(&handler));
			Check(handler);
			Check(keyboard);
			CheckIf(forms.Submits(&handler) != 2, E_FAIL);
			Check(ActivateElement(document, L"sendSecond", FALSE));
			Pump(150);
			Check(RunPageMethod(document, RSTRING_CAST(L"AddForm"), NULL, &result));
			QVMClearVariant(&result);
			Check(forms.Scan(document, label, inlineDocument, host));
			Check(ActivateElement(document, L"sendDynamic", FALSE));
			Pump(150);
			CheckIf(forms.Submits(&handler) < 3, E_FAIL);
			Check(handler);
			CheckIf(server->Actions() != initialRequests, HRESULT_FROM_WIN32(ERROR_NETWORK_ACCESS_DENIED));
			CheckIf(host->m_navigations, E_FAIL);
			Check(FindElement(document, L"first", &first));
			Check(first->QueryInterface(IID_PPV_ARGS(&formElement)));
			original = forms.Submits(&handler);
			const LONG beforeDirect = server->Actions();
			HRESULT direct = formElement->submit();
			Pump(350);
			printf("  form.submit(): hr=0x%08lx eventDelta=%u networkDelta=%ld\n", direct,
				forms.Submits(&handler) - original, server->Actions() - beforeDirect);
			CheckIf(forms.Submits(&handler) != original, E_FAIL);
			CheckIf(server->Actions() != beforeDirect, HRESULT_FROM_WIN32(ERROR_NETWORK_ACCESS_DENIED));
			original = clicks->m_clicks;
			Check(ActivateElement(document, L"linkText", FALSE));
			Pump(180);
			HRESULT enterLink = ActivateElement(document, L"link", TRUE);
			printf("  ordinary link click plus Enter: Enter=0x%08lx hyperlinkDelta=%u\n", enterLink, clicks->m_clicks - original);
			Check(enterLink);
			CheckIf(clicks->m_clicks - original != 2, E_FAIL);
			original = clicks->m_clicks;
			Check(ActivateElement(document, L"blank", FALSE));
			Pump(150);
			printf("  target blank: hyperlinkDelta=%u\n", clicks->m_clicks - original);
			CheckIf(clicks->m_clicks - original != 1, E_FAIL);
			Check(RStrFormatW(&url, L"http://127.0.0.1:%u/popup", server->Port()));
			HRESULT opened = RunPageMethod(document, RSTRING_CAST(L"OpenPopup"), url, &result);
			Pump(230);
			printf("  window.open: hr=0x%08lx resultType=%d blocked=%d\n", opened, result.eType,
				result.eType == QuadooVM::Bool && result.fVal);
			Check(opened);
			CheckIf(result.eType != QuadooVM::Bool || !result.fVal || !host->m_popups, E_FAIL);
			QVMClearVariant(&result);
			url = static_cast<RSTRING>(NULL);
			Check(RStrFormatW(&url, L"http://127.0.0.1:%u/next", server->Port()));
			original = clicks->m_clicks;
			HRESULT scriptLocation = RunPageMethod(document, RSTRING_CAST(L"SetLocation"), url, &result);
			Pump(230);
			printf("  location.href: hr=0x%08lx hyperlinkDelta=%u\n", scriptLocation, clicks->m_clicks - original);
			CheckIf(clicks->m_clicks != original, E_FAIL);
		}
	}
	CheckIf(server->Actions() != initialRequests, HRESULT_FROM_WIN32(ERROR_NETWORK_ACCESS_DENIED));
	printf("  totals: hlink=%u newWindows=%u formDenials=%u networkDelta=%ld\n",
		host->m_navigations, host->m_popups, host->m_formDenials, server->Actions() - initialRequests);
	if(!inlineDocument)
	{
		CRString action;
		const LONG received = server->ExpectedPosts();
		const BINDINFO* post = host->CapturedPost();
		CheckIf(!post || post->cbstgmedData != 19, E_FAIL);
		Check(RStrFormatW(&action, L"http://127.0.0.1:%u/action", server->Port()));
		Check(ComDisconnect(document, DIID_HTMLDocumentEvents2, cookie));
		cookie = 0;
		Check(host->ReleaseDocObj());
		puts("\nreplaying the approved fixture form through the host-owned URL bind");
		Check(ProbeOwnedBind(window, action.c_wstr(), 200, post));
		CheckIf(server->ExpectedPosts() != received + 1 || server->Actions() != initialRequests + 1, E_FAIL);
	}
Cleanup:
	QVMClearVariant(&result);
	SysFreeString(address);
	if(cookie)
		ComDisconnect(document, DIID_HTMLDocumentEvents2, cookie);
	if(binding)
		binding->Abort();
	if(host)
		host->ReleaseDocObj();
	if(form)
		form->Destroy();
	return hr;
}

class CDocumentTrace : public CBaseUnknown, public IDispatch
{
	TStackRef<IHTMLDocument2> m_document;

public:
	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IDispatch)
		if(riid == DIID_HTMLDocumentEvents2)
		{
			*ppvObj = static_cast<IDispatch*>(this);
			CBaseUnknown::AddRef();
			goto exit;
		}
	END_UNK_MAP

	CDocumentTrace(IHTMLDocument2* document) :
		m_document(document)
	{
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

	STDMETHOD(Invoke)(DISPID id, REFIID, LCID, WORD, DISPPARAMS*, VARIANT*, EXCEPINFO*, UINT*)
	{
		if(id == DISPID_HTMLDOCUMENTEVENTS2_ONREADYSTATECHANGE)
		{
			BSTR state = NULL;
			BSTR url = NULL;
			m_document->get_readyState(&state);
			m_document->get_URL(&url);
			printf("  document: state=%ls url=%ls\n", state ? state : L"", url ? url : L"");
			SysFreeString(url);
			SysFreeString(state);
		}
		return S_OK;
	}
};

static HRESULT ProbeURL(HWND window, PCWSTR url, UINT mode)
{
	HRESULT hr;
	TStackRef<CDocObjHost> host;
	TStackRef<IHTMLDocument2> document;
	TStackRef<IPersistMoniker> persist;
	TStackRef<IMoniker> moniker;
	TStackRef<IBindCtx> context;
	TStackRef<CBindTrace> bind;
	TStackRef<CObservedMoniker> observed;
	TStackRef<CDocumentTrace> events;
	DWORD cookie = 0;
	BSTR state = NULL;
	BSTR address = NULL;
	BSTR bodyText = NULL;
	HRESULT load;
	const PCSTR modes[] = {"CHTMLHost baseline", "registered bind context", "observed moniker"};
	printf("\n%s %ls\n", modes[mode], url);
	Check(CDocObjHost::Create(L"htmlfile", window, &host));
	Check(host->GetDocObj(IID_PPV_ARGS(&document)));
	Check(host->GetDocObj(IID_PPV_ARGS(&persist)));
	events.Attach(__new CDocumentTrace(document));
	CheckAlloc(events);
	Check(ComConnect(document, static_cast<IDispatch*>(events), DIID_HTMLDocumentEvents2, &cookie));
	Check(CreateURLMoniker(NULL, url, &moniker));
	if(mode)
	{
		bind.Attach(__new CBindTrace);
		CheckAlloc(bind);
		if(mode == 1)
		{
			Check(CreateBindCtx(0, &context));
			Check(RegisterBindStatusCallback(context, bind, NULL, 0));
		}
		else
		{
			observed.Attach(__new CObservedMoniker(moniker, bind));
			CheckAlloc(observed);
			moniker = static_cast<IMoniker*>(observed);
		}
	}
	load = persist->Load(FALSE, moniker, context, 0);
	printf("  load: 0x%08lx\n", load);
	Pump(900);
	Check(document->get_readyState(&state));
	Check(document->get_URL(&address));
	printf("  final: state=%ls location=%ls bound=%d http=%lu bindStatus=0x%08lx\n",
		state ? state : L"", address ? address : L"", bind ? bind->m_stopped : 0,
		bind ? bind->m_http : 0, bind ? bind->m_status : E_PENDING);
	{
		TStackRef<IHTMLElement> body;
		if(SUCCEEDED(document->get_body(&body)) && body && SUCCEEDED(body->get_innerText(&bodyText)))
			printf("  body: %.100ls\n", bodyText ? bodyText : L"");
	}
Cleanup:
	SysFreeString(bodyText);
	SysFreeString(address);
	SysFreeString(state);
	if(cookie)
		ComDisconnect(document, DIID_HTMLDocumentEvents2, cookie);
	if(host)
		host->ReleaseDocObj();
	return hr;
}

static HRESULT ProbeOwnedBind(HWND window, PCWSTR url, DWORD expectedHttp, const BINDINFO* post)
{
	HRESULT hr;
	TStackRef<CBindTrace> bind;
	TStackRef<IBindCtx> context;
	TStackRef<IOleObject> object;
	TStackRef<CProbeSite> site;
	TStackRef<IHTMLDocument2> document;
	BSTR address = NULL;
	BSTR state = NULL;
	CRString location;
	HRESULT started;
	HRESULT outcome;
	printf("\nowned object bind %ls\n", url);
	bind.Attach(__new CBindTrace);
	CheckAlloc(bind);
	Check(bind->SetPost(post));
	site.Attach(__new CProbeSite(FALSE, FALSE));
	CheckAlloc(site);
	bind->SetSite(site, window);
	started = StartObjectBind(url, bind, &context, &object);
	printf("  bind call: 0x%08lx\n", started);
	Pump(900);
	outcome = BindingOutcome(bind, started);
	printf("  result: status=0x%08lx http=%lu completed=%d redirectedTo=%ls document=%d\n",
		outcome, bind->m_http, bind->m_stopped, bind->m_redirect.IsEmpty() ? L"" : bind->m_redirect.c_wstr(),
		!!object || !!bind->m_object);
	CheckIf(bind->m_http != expectedHttp, E_FAIL);
	CheckIf(SUCCEEDED(outcome) != (expectedHttp >= 200 && expectedHttp < 300), E_FAIL);
	if(SUCCEEDED(outcome))
	{
		Check(bind->m_attachStatus);
		Check(site->ActivateBoundObject());
		Check(site->GetDocObj(IID_PPV_ARGS(&document)));
		Pump(220);
		Check(document->get_URL(&address));
		Check(document->get_readyState(&state));
		printf("  bound doc: state=%ls location=%ls\n", state, address);
		CheckIf(!state || lstrcmpW(state, L"complete"), E_UNEXPECTED);
		CheckIf(!address || lstrcmpW(address, bind->m_redirect.IsEmpty() ? url : bind->m_redirect.c_wstr()), E_UNEXPECTED);
		Check(ReadLocation(document, FALSE, location));
		if(StrStrW(url, L"/early"))
		{
			QuadooVM::QVARIANT result = {QuadooVM::Null};
			HRESULT script = RunPageMethod(document, RSTRING_CAST(L"StartupBlocked"), NULL, &result);
			BOOL blocked = SUCCEEDED(script) && result.eType == QuadooVM::Bool && result.fVal;
			QVMClearVariant(&result);
			printf("  parsing-time popup blocked=%d siteVetoes=%u\n", blocked, site->m_popups);
			CheckIf(!blocked || !site->m_popups, E_UNEXPECTED);
		}
	}
	{
		static const QF::ArgumentSpec successArgs[] = {{L"URL", QuadooForm::ValueString, FALSE}};
		static const QF::ArgumentSpec failureArgs[] =
		{
			{L"URL", QuadooForm::ValueString, FALSE},
			{L"ErrorCode", QuadooForm::ValueInt, FALSE},
			{L"HTTPStatus", QuadooForm::ValueInt, FALSE}
		};
		static const QF::EventSpec success = {L"OnLoad", 0, ARRAYSIZE(successArgs), successArgs, 0};
		static const QF::EventSpec failure = {L"OnLoadError", 0, ARRAYSIZE(failureArgs), failureArgs, 0};
		TStackRef<QF::CEventArgs> args;
		CRString eventURL;
		CRString eventName;
		INT code = 0;
		INT http = 0;
		args.Attach(__new QF::CEventArgs(FAILED(outcome) ? &failure : &success, NULL));
		CheckAlloc(args);
		Check(args->Initialize());
		args->SetNativeString(0, FAILED(outcome) ? RSTRING_CAST(url) : static_cast<RSTRING>(location));
		if(FAILED(outcome))
		{
			args->SetNativeValue(1, outcome);
			args->SetNativeValue(2, bind->m_http);
			Check(args->GetInt(1, &code));
			Check(args->GetInt(2, &http));
			CheckIf(code != outcome || http != static_cast<INT>(expectedHttp), E_FAIL);
		}
		Check(args->GetEventName(&eventName));
		Check(args->GetString(0, &eventURL));
		if(FAILED(outcome))
			printf("  %ls: URL=%ls ErrorCode=0x%08x HTTPStatus=%d\n", eventName.c_wstr(), eventURL.c_wstr(), code, http);
		else
			printf("  %ls: URL=%ls\n", eventName.c_wstr(), eventURL.c_wstr());
	}
	hr = S_OK;
Cleanup:
	SysFreeString(state);
	SysFreeString(address);
	if(bind)
		bind->Abort();
	if(site)
		site->ReleaseDocObj();
	return hr;
}

static HRESULT ProbeFollowedLink(HWND window, USHORT port)
{
	HRESULT hr;
	TStackRef<CProbeSite> site;
	TStackRef<IHTMLDocument2> document;
	TStackRef<CInteractionSink> events;
	CRString source;
	CRString destination;
	CRString html;
	DWORD cookie = 0;
	Check(RStrFormatW(&source, L"http://127.0.0.1:%u/redirect", port));
	Check(RStrFormatW(&html, L"<html><a id='follow' href='%ls'><b>follow redirect</b></a></html>", source.c_wstr()));
	site.Attach(__new CProbeSite(TRUE, FALSE));
	CheckAlloc(site);
	Check(site->Initialize(L"htmlfile", window));
	Check(site->GetDocObj(IID_PPV_ARGS(&document)));
	Check(LoadInline(document, html.c_wstr(), RStrLen(html)));
	Pump(150);
	events.Attach(__new CInteractionSink(document, NULL, NULL, TRUE));
	CheckAlloc(events);
	Check(ComConnect(document, static_cast<IDispatch*>(events), DIID_HTMLDocumentEvents2, &cookie));
	Check(ActivateElement(document, L"follow", FALSE));
	CheckIf(events->m_clicks != 1 || events->m_cancel || !(source == events->m_link), E_FAIL);
	destination = events->m_link;
	Check(ComDisconnect(document, DIID_HTMLDocumentEvents2, cookie));
	cookie = 0;
	Check(site->ReleaseDocObj());
	puts("\nfollowing the approved anchor through the host-owned URL bind");
	Check(ProbeOwnedBind(window, destination.c_wstr(), 200));
Cleanup:
	if(cookie)
		ComDisconnect(document, DIID_HTMLDocumentEvents2, cookie);
	if(site)
		site->ReleaseDocObj();
	return hr;
}

#include "ControlTests.h"

static HRESULT Run(PCSTR mode, PCWSTR certificateURL)
{
	HRESULT hr;
	CFixtureServer server;
	HWND window = NULL;
	WCHAR url[256];
	const PCWSTR paths[] = {L"/ok", L"/redirect", L"/redirect-error", L"/missing", L"/broken", L"/drop", L"/tls"};
	Check(server.Start());
	window = CreateWindowExW(0, L"STATIC", L"QuadooForm WebBrowser spike", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
		0, 0, 440, 350, NULL, NULL, GetModuleHandleW(NULL), NULL);
	CheckIf(!window, HRESULT_FROM_WIN32(GetLastError()));
	if(0 == lstrcmpA(mode, "--control"))
	{
		Check(ProbeBrowserControl(&server, certificateURL));
	}
	else if(0 == lstrcmpA(mode, "--interactions"))
	{
		Check(ProbeInteractions(window, &server, TRUE, FALSE));
		Check(ProbeInteractions(window, &server, TRUE, TRUE));
		Check(ProbeInteractions(window, &server, FALSE, FALSE));
		Check(ProbeFollowedLink(window, server.Port()));
	}
	else if(0 == lstrcmpA(mode, "--owned-bind"))
	{
		const DWORD expected[] = {200, 200, 404, 404, 500, 0, 0};
		for(UINT n = 0; n < ARRAYSIZE(paths); n++)
		{
			_snwprintf_s(url, ARRAYSIZE(url), _TRUNCATE, L"%ls://127.0.0.1:%u%ls",
				n == ARRAYSIZE(paths) - 1 ? L"https" : L"http", server.Port(), paths[n]);
			Check(ProbeOwnedBind(window, url, expected[n]));
		}
		_snwprintf_s(url, ARRAYSIZE(url), _TRUNCATE, L"http://127.0.0.1:%u/early", server.Port());
		Check(ProbeOwnedBind(window, url, 200));
	}
	else
	{
		for(UINT n = 0; n < ARRAYSIZE(paths); n++)
		{
			_snwprintf_s(url, ARRAYSIZE(url), _TRUNCATE, L"%ls://127.0.0.1:%u%ls",
				n == ARRAYSIZE(paths) - 1 ? L"https" : L"http", server.Port(), paths[n]);
			for(UINT mode = 0; mode < 3; mode++)
				Check(ProbeURL(window, url, mode));
		}
	}
Cleanup:
	if(window)
		DestroyWindow(window);
	return hr;
}

static VOID WINAPI TraceError(HRESULT hr, PCSTR file, UINT line)
{
	printf("  check: %s:%u 0x%08lx\n", file, line, hr);
}

int main(int argc, char** argv)
{
	WSADATA sockets;
	_SetAssertCallback(TraceError);
	HRESULT hr = OleInitialize(NULL);
	if(SUCCEEDED(hr))
	{
		INT status = WSAStartup(MAKEWORD(2, 2), &sockets);
		if(status)
			hr = HRESULT_FROM_WIN32(status);
		else
		{
			WCHAR certificate[512];
			PCWSTR url = NULL;
			if(argc > 2 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, argv[2], -1, certificate, ARRAYSIZE(certificate)))
				url = certificate;
			hr = Run(argc > 1 ? argv[1] : "", url);
			WSACleanup();
		}
		OleUninitialize();
	}
	printf("\nSpike exit: 0x%08lx\n", hr);
	return FAILED(hr);
}
