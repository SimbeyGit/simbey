#pragma once

#include <mshtml.h>
#include <mshtmhst.h>
#include <urlmon.h>
#include <hlink.h>
#define IObjectArray IShellObjectArray
#define IObjectCollection IShellObjectCollection
#include <shobjidl.h>
#undef IObjectCollection
#undef IObjectArray
#include "..\..\QuadooUI\QuadooUI\DocObjHost.h"
#include "WebBrowser.h"

namespace QF
{
	class CBrowserRequest : public CBaseUnknown
	{
	public:
		EMPTY_UNK_MAP

		CRString text;
		BOOL inlineHTML;
		BINDINFO request;

		CBrowserRequest(RSTRING source, BOOL isInline);
		~CBrowserRequest();
	};

	class CBrowserBind;
	class CBrowserEvents;

	class CBrowserPage : public CDocObjHost, public IServiceProvider, public IHlinkFrame,
		public INewWindowManager, public IDocHostUIHandler
	{
		friend CBrowserBind;
		friend CBrowserEvents;
		friend CWebBrowser;

		struct FormConnection
		{
			IHTMLFormElement* form;
			CBrowserEvents* sink;
			DWORD cookie;
		};

		class Call
		{
			CBrowserPage* m_page;
		public:
			Call(CBrowserPage* page);
			~Call();
		};

		CWebBrowser* m_owner;
		UINT_PTR m_generation;
		TStackRef<CBrowserRequest> m_request;
		TStackRef<CBrowserBind> m_bind;
		TStackRef<IHTMLDocument2> m_document;
		TStackRef<CBrowserEvents> m_events;
		DWORD m_cookie;
		TArray<FormConnection> m_forms;
		TStackRef<IHTMLFormElement> m_permittedForm;
		CRString m_permittedURL;
		DWORD m_http;
		HRESULT m_transport;
		HRESULT m_error;
		UINT m_calls;
		UINT m_inputDepth;
		BOOL m_inputUsed;
		BOOL m_notifyAfterCall;
		BOOL m_oleInitialized;
		BOOL m_transportDone;
		BOOL m_cached;
		BOOL m_hadCache;
		BOOL m_htmlMime;
		BOOL m_activated;
		BOOL m_ready;
		BOOL m_formsDirty;
		BOOL m_closing;
		HWND m_inputWindow;
		HWND m_cleanupWindow;

		static LRESULT CALLBACK CleanupProc(HWND window, UINT message, WPARAM wp, LPARAM lp);
		static BOOL CALLBACK FindInputWindow(HWND window, LPARAM data);
		static LRESULT CALLBACK InputProc(HWND window, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data);
		HRESULT OpenCleanupWindow();
		VOID Retire();
		VOID Close();
		VOID Notify();
		BOOL IsCurrent() const;
		VOID ClearPermission();
		HRESULT ConnectDocument();
		HRESULT RefreshForms();
		VOID RemoveForm(sysint index);
		VOID AttachInput();
		HRESULT AcceptObject(IUnknown* object);
		HRESULT LoadHTML();
		HRESULT LoadURL();
		HRESULT ActivateObject();
		HRESULT Completion(CRString& location);
		HRESULT Click(IHTMLEventObj* event, BOOL* cancel);
		HRESULT Submit(IHTMLFormElement* form, IHTMLEventObj* event, BOOL* cancel);
		HRESULT FollowSubmission(DWORD flags, IBindStatusCallback* binding, IHlink* link);

	public:
		IMP_BASE_UNKNOWN
		BEGIN_UNK_MAP
			UNK_INTERFACE(IServiceProvider)
			UNK_INTERFACE(IHlinkFrame)
			UNK_INTERFACE(INewWindowManager)
			UNK_INTERFACE(IDocHostUIHandler)
			UNK_CHAIN_TO(CDocObjHost)
		END_UNK_MAP

		CBrowserPage(CWebBrowser* owner, UINT_PTR generation, CBrowserRequest* request);
		virtual ~CBrowserPage();
		HRESULT Open(HWND window);

		STDMETHOD(QueryService)(REFGUID service, REFIID iid, VOID** object);
		STDMETHOD(OnInPlaceDeactivate)(VOID);
		STDMETHOD(Invoke)(DISPID id, REFIID iid, LCID locale, WORD flags, DISPPARAMS* parameters,
			VARIANT* result, EXCEPINFO* exception, UINT* argument);
		STDMETHOD(SetBrowseContext)(IHlinkBrowseContext* context);
		STDMETHOD(GetBrowseContext)(IHlinkBrowseContext** context);
		STDMETHOD(Navigate)(DWORD flags, IBindCtx* context, IBindStatusCallback* binding, IHlink* link);
		STDMETHOD(OnNavigate)(DWORD flags, IMoniker* moniker, LPCWSTR location, LPCWSTR name, DWORD reserved);
		STDMETHOD(UpdateHlink)(ULONG id, IMoniker* moniker, LPCWSTR location, LPCWSTR name);
		STDMETHOD(EvaluateNewWindow)(LPCWSTR url, LPCWSTR name, LPCWSTR context, LPCWSTR features, BOOL replace, DWORD flags, DWORD time);

		STDMETHOD(ShowContextMenu)(DWORD menu, POINT* point, IUnknown* reserved, IDispatch* object);
		STDMETHOD(GetHostInfo)(DOCHOSTUIINFO* info);
		STDMETHOD(ShowUI)(DWORD id, IOleInPlaceActiveObject* active, IOleCommandTarget* command, IOleInPlaceFrame* frame, IOleInPlaceUIWindow* window);
		STDMETHOD(HideUI)();
		STDMETHOD(UpdateUI)();
		STDMETHOD(EnableModeless)(BOOL enabled);
		STDMETHOD(OnDocWindowActivate)(BOOL active);
		STDMETHOD(OnFrameWindowActivate)(BOOL active);
		STDMETHOD(ResizeBorder)(LPCRECT bounds, IOleInPlaceUIWindow* frame, BOOL active);
		STDMETHOD(TranslateAccelerator)(LPMSG message, const GUID* group, DWORD command);
		STDMETHOD(GetOptionKeyPath)(LPOLESTR* path, DWORD reserved);
		STDMETHOD(GetDropTarget)(IDropTarget* original, IDropTarget** target);
		STDMETHOD(GetExternal)(IDispatch** dispatch);
		STDMETHOD(TranslateUrl)(DWORD flags, OLECHAR* original, OLECHAR** translated);
		STDMETHOD(FilterDataObject)(IDataObject* original, IDataObject** filtered);
	};
}
