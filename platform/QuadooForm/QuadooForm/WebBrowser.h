#pragma once

#include "Runtime.h"
#include "WebBrowserAutomation.h"

struct _tagBINDINFO;

namespace QF
{
	class CBrowserPage;
	class CBrowserRequest;

	class CWebBrowser : public TWindowInterface<CWinControl, IQuadooWinControl>,
		public IQuadooWebBrowser, public IQuadooMSHTMLBrowser
	{
		typedef TWindowInterface<CWinControl, IQuadooWinControl> Super;
		friend CBrowserPage;

		TStackRef<CBrowserPage> m_page;
		TStackRef<CBrowserRequest> m_pending;
		TStackRef<IJSONValue> m_empty;
		UINT_PTR m_generation;
		BOOL m_runtime;
		BOOL m_started;
		BOOL m_posted;
		BOOL m_replace;

		HRESULT Queue(RSTRING text, BOOL inlineHTML, const _tagBINDINFO* post = NULL);
		HRESULT QueueSource();
		VOID Work();
		VOID RetirePage();
		HRESULT SetLocation(RSTRING location);
		HRESULT Emit(PCWSTR name, RSTRING first, RSTRING second, IUnknown* form, HRESULT error, UINT status, BOOL* cancel);
		BOOL Current(CBrowserPage* page) const;
		CBrowserPage* ReadyPage() const;

	protected:
		virtual HRESULT CreateNative();
		virtual HRESULT DestroyNative();
		virtual VOID NativeDestroyed(BOOL content);
		virtual VOID NativeStyle(PCWSTR* name, DWORD* style, DWORD* extended);
		virtual LRESULT Message(HWND window, UINT message, WPARAM wp, LPARAM lp, BOOL content, BOOL* handled);
		virtual HRESULT SetValue(UINT property, QuadooProperty::Type type, IJSONValue* value);

	public:
		IMP_BASE_UNKNOWN
		BEGIN_UNK_MAP
			UNK_INTERFACE(IQuadooWebBrowser)
			UNK_INTERFACE(IQuadooMSHTMLBrowser)
			UNK_CHAIN_TO(Super)
		END_UNK_MAP

		CWebBrowser(CFactory* factory, IQuadooConstructionContext* context, IQuadooControlContainer* parent);
		virtual ~CWebBrowser();
		static const TypeSpec* Type();
		HRESULT Schedule();

		STDMETHOD(StartInitialLoad)(VOID);
		STDMETHOD(GetLocation)(RSTRING* location);
		STDMETHOD(GetScriptDispatch)(IDispatch** dispatch);
		STDMETHOD(GetDOMDispatch)(IDispatch** dispatch);
		STDMETHOD(Print)(VOID);
	};

	HRESULT RegisterWebBrowserFactory(IQuadooControlRegistry* registry);
}
