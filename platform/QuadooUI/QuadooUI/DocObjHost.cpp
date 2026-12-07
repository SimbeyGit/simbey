#include <windows.h>
#include <oleidl.h>
#include <IDispIds.h>
#include <mshtmdid.h>
#include "Library\Core\CoreDefs.h"
#include "DocObjHost.h"

static HWND GetTopHWNDParent (HWND hwnd)
{
	HWND hwndRoot = GetAncestor(hwnd, GA_ROOT);
	return hwndRoot ? hwndRoot : hwnd;
}

HRESULT CDocObjHost::Create (PCWSTR pcwzCLSID, HWND hwnd, __deref_out CDocObjHost** ppDOH)
{
	HRESULT hr;
	CDocObjHost* pHost = NULL;

	CheckIf(NULL == ppDOH, E_POINTER);
	*ppDOH = NULL;

	pHost = __new CDocObjHost;
	CheckAlloc(pHost);

	Check(pHost->Initialize(pcwzCLSID, hwnd));

	*ppDOH = pHost;
	pHost = NULL;

Cleanup:
	SafeRelease(pHost);
	return hr;
}

CDocObjHost::CDocObjHost () :
	m_pOleObject(NULL),
	m_fInPlaceActive(false),
	m_fUIActive(false),
	m_hwndHost(NULL)
{
}

CDocObjHost::~CDocObjHost ()
{
	SafeRelease(m_pOleObject);
}

HRESULT CDocObjHost::Initialize (PCWSTR pcwzCLSID, HWND hwnd)
{
	HRESULT hr = E_FAIL;
	CLSID clsid = {0};

	CheckIf(NULL == pcwzCLSID, E_INVALIDARG);
	CheckIf(!IsWindow(hwnd), E_INVALIDARG);
	Assert(NULL == m_pOleObject);

	m_hwndHost = hwnd;

	if(SUCCEEDED(CLSIDFromString(const_cast<LPOLESTR>(pcwzCLSID), &clsid)) ||
		SUCCEEDED(CLSIDFromProgID(pcwzCLSID, &clsid)))
	{
		Check(CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&m_pOleObject)));
	}
	else
	{
		hr = E_INVALIDARG;
		goto Cleanup;
	}

	Check(m_pOleObject->SetClientSite(static_cast<IOleClientSite*>(this)));

	{
		TStackRef<IPersistStreamInit> srPersistStreamInit;
		if(SUCCEEDED(m_pOleObject->QueryInterface(IID_PPV_ARGS(&srPersistStreamInit))))
			Check(srPersistStreamInit->InitNew());
	}

	m_pOleObject->SetHostNames(L"QuadooUIDocObjHost", NULL);

	{
		RECT rc = {0};
		SIZE size;

		GetClientRect(hwnd, &rc);
		size.cx = rc.right - rc.left;
		size.cy = rc.bottom - rc.top;

		m_pOleObject->SetExtent(DVASPECT_CONTENT, &size);
		Check(m_pOleObject->DoVerb(OLEIVERB_INPLACEACTIVATE, NULL, static_cast<IOleClientSite*>(this), 0, hwnd, &rc));
	}

Cleanup:
	if(FAILED(hr))
	{
		if(m_pOleObject)
		{
			m_pOleObject->SetClientSite(NULL);
			SafeRelease(m_pOleObject);
		}
		m_hwndHost = NULL;
	}
	return hr;
}

HRESULT CDocObjHost::ReleaseDocObj (VOID)
{
	if(m_pOleObject)
	{
		m_pOleObject->Close(OLECLOSE_NOSAVE);
		m_pOleObject->SetClientSite(NULL);
		SafeRelease(m_pOleObject);
	}
	return S_OK;
}

HRESULT CDocObjHost::SetObjectRects (LPCRECT prcPos, LPCRECT prcClip)
{
	HRESULT hr = S_OK;
	TStackRef<IOleInPlaceObject> srInPlaceObject;

	if(m_pOleObject)
	{
		Check(m_pOleObject->QueryInterface(IID_PPV_ARGS(&srInPlaceObject)));
		Check(srInPlaceObject->SetObjectRects(prcPos, prcClip));
	}

Cleanup:
	return hr;
}

HRESULT CDocObjHost::GetDocObj (REFIID riid, __deref_out PVOID* ppvObj)
{
	HRESULT hr;

	CheckIf(NULL == ppvObj, E_POINTER);
	*ppvObj = NULL;
	CheckIf(NULL == m_pOleObject, E_UNEXPECTED);
	Check(m_pOleObject->QueryInterface(riid, ppvObj));

Cleanup:
	return hr;
}

STDMETHODIMP CDocObjHost::GetWindow (__out HWND* phwnd)
{
	HRESULT hr = E_POINTER;

	if(phwnd)
	{
		*phwnd = m_hwndHost;
		hr = S_OK;
	}

	return hr;
}

STDMETHODIMP CDocObjHost::OnInPlaceActivate ()
{
	Assert(!m_fInPlaceActive);
	m_fInPlaceActive = true;
	OleLockRunning(m_pOleObject, TRUE, FALSE);
	return S_OK;
}

STDMETHODIMP CDocObjHost::OnUIActivate (VOID)
{
	m_fUIActive = true;
	return S_OK;
}

STDMETHODIMP CDocObjHost::GetWindowContext (
	__deref_out IOleInPlaceFrame** ppFrame,
	__deref_out IOleInPlaceUIWindow** ppDoc,
	LPRECT lprcPosRect,
	LPRECT lprcClipRect,
	__inout LPOLEINPLACEFRAMEINFO lpFrameInfo)
{
	HRESULT hr;

	CheckIf(NULL == ppFrame || NULL == ppDoc || NULL == lprcPosRect || NULL == lprcClipRect || NULL == lpFrameInfo, E_POINTER);

	Check(QueryInterface(IID_IOleInPlaceFrame, reinterpret_cast<PVOID*>(ppFrame)));
	*ppDoc = NULL;

	GetClientRect(m_hwndHost, lprcPosRect);
	GetClientRect(m_hwndHost, lprcClipRect);

	if(lpFrameInfo->cb == sizeof(OLEINPLACEFRAMEINFO))
	{
		lpFrameInfo->fMDIApp = FALSE;
		lpFrameInfo->hwndFrame = GetTopHWNDParent(m_hwndHost);
		lpFrameInfo->haccel = NULL;
		lpFrameInfo->cAccelEntries = 0;
	}

Cleanup:
	return hr;
}

STDMETHODIMP CDocObjHost::OnUIDeactivate (BOOL fUndoable)
{
	UNREFERENCED_PARAMETER(fUndoable);
	m_fUIActive = false;
	return S_OK;
}

STDMETHODIMP CDocObjHost::OnInPlaceDeactivate ()
{
	m_fInPlaceActive = false;
	return S_OK;
}

STDMETHODIMP CDocObjHost::Invoke (DISPID dispIdMember, REFIID, LCID, WORD, __in DISPPARAMS*, __out VARIANT* pVarResult, __out EXCEPINFO*, __out UINT*)
{
	HRESULT hr = DISP_E_MEMBERNOTFOUND;

	if(DISPID_AMBIENT_SILENT == dispIdMember && pVarResult)
	{
		pVarResult->vt = VT_BOOL;
		pVarResult->boolVal = VARIANT_TRUE;
		hr = S_OK;
	}

	return hr;
}
