#pragma once

// Internal capability shared by the MSHTML control and the script adapter.
interface __declspec(uuid("A2D252D3-A73F-4938-BBDB-D009B9BBE79B")) IQuadooMSHTMLBrowser : IUnknown
{
	STDMETHOD(StartInitialLoad)(VOID) = 0;
	STDMETHOD(GetScriptDispatch)(IDispatch** dispatch) = 0;
	STDMETHOD(GetDOMDispatch)(IDispatch** dispatch) = 0;
};
