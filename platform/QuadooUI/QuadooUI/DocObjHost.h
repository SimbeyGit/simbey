#pragma once

#include "Library\Core\BaseUnknown.h"

class CDocObjHost :
	public CBaseUnknown,
	public IOleClientSite,
	public IOleInPlaceSite,
	public IOleInPlaceFrame,
	public IDispatch
{
public:
	static HRESULT Create (PCWSTR pcwzCLSID, HWND hwnd, __deref_out CDocObjHost** ppDOH);

	CDocObjHost ();
	virtual ~CDocObjHost ();

	HRESULT Initialize (PCWSTR pcwzCLSID, HWND hwnd);
	HRESULT SetObjectRects (LPCRECT prcPos, LPCRECT prcClip);
	HRESULT GetDocObj (REFIID riid, __deref_out PVOID* ppvObj);
	HRESULT ReleaseDocObj (VOID);

	IMP_BASE_UNKNOWN

	BEGIN_UNK_MAP
		UNK_INTERFACE(IDispatch)
		UNK_INTERFACE(IOleClientSite)
		UNK_INTERFACE_PATH(IOleWindow, IOleInPlaceSite)
		UNK_INTERFACE(IOleInPlaceSite)
		UNK_INTERFACE(IOleInPlaceFrame)
		UNK_INTERFACE(IOleInPlaceUIWindow)
	END_UNK_MAP

	// IOleClientSite
	STDMETHOD(SaveObject)() { return E_NOTIMPL; }
	STDMETHOD(GetMoniker)(DWORD, DWORD, __deref_out IMoniker**) { return E_NOTIMPL; }
	STDMETHOD(GetContainer)(__deref_out LPOLECONTAINER*) { return E_NOTIMPL; }
	STDMETHOD(ShowObject)() { return S_OK; }
	STDMETHOD(OnShowWindow)(BOOL) { return E_NOTIMPL; }
	STDMETHOD(RequestNewObjectLayout)() { return E_NOTIMPL; }

	// IOleWindow
	STDMETHOD(GetWindow)(__out HWND*);
	STDMETHOD(ContextSensitiveHelp)(BOOL) { return E_NOTIMPL; }

	// IOleInPlaceSite
	STDMETHOD(CanInPlaceActivate)() { return S_OK; }
	STDMETHOD(OnInPlaceActivate)();
	STDMETHOD(OnUIActivate)(VOID);
	STDMETHOD(GetWindowContext)(__deref_out IOleInPlaceFrame**, __deref_out IOleInPlaceUIWindow**, LPRECT, LPRECT, LPOLEINPLACEFRAMEINFO);
	STDMETHOD(Scroll)(SIZE) { return S_OK; }
	STDMETHOD(OnUIDeactivate)(BOOL);
	STDMETHOD(OnInPlaceDeactivate)();
	STDMETHOD(DiscardUndoState)() { return E_NOTIMPL; }
	STDMETHOD(DeactivateAndUndo)() { return E_NOTIMPL; }
	STDMETHOD(OnPosRectChange)(LPCRECT) { return E_NOTIMPL; }

	// IOleInPlaceUIWindow
	STDMETHOD(GetBorder)(LPRECT) { return E_NOTIMPL; }
	STDMETHOD(RequestBorderSpace)(LPCBORDERWIDTHS) { return E_NOTIMPL; }
	STDMETHOD(SetBorderSpace)(LPCBORDERWIDTHS) { return E_NOTIMPL; }
	STDMETHOD(SetActiveObject)(LPOLEINPLACEACTIVEOBJECT, LPCOLESTR) { return E_NOTIMPL; }

	// IOleInPlaceFrame
	STDMETHOD(InsertMenus)(HMENU, LPOLEMENUGROUPWIDTHS) { return E_NOTIMPL; }
	STDMETHOD(SetMenu)(HMENU, HOLEMENU, HWND) { return E_NOTIMPL; }
	STDMETHOD(RemoveMenus)(HMENU) { return E_NOTIMPL; }
	STDMETHOD(SetStatusText)(LPCOLESTR) { return E_NOTIMPL; }
	STDMETHOD(EnableModeless)(BOOL) { return E_NOTIMPL; }
	STDMETHOD(TranslateAccelerator)(LPMSG, WORD) { return E_NOTIMPL; }

	// IDispatch
	STDMETHOD(GetTypeInfoCount)(__out UINT*) { return E_NOTIMPL; }
	STDMETHOD(GetTypeInfo)(UINT, LCID, __deref_out ITypeInfo**) { return E_NOTIMPL; }
	STDMETHOD(GetIDsOfNames)(REFIID, LPOLESTR*, UINT, LCID, DISPID*) { return E_NOTIMPL; }
	STDMETHOD(Invoke)(DISPID dispIdMember, REFIID riid, LCID lcid, WORD wFlags, __in DISPPARAMS* pDispParams, __out VARIANT* pVarResult, __out EXCEPINFO* pExcepInfo, __out UINT* puArgErr);

protected:
	IOleObject* m_pOleObject;
	bool m_fInPlaceActive;
	bool m_fUIActive;
	HWND m_hwndHost;
};
