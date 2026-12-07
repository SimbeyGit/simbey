#pragma once

#include "Published\QuadooVM.h"

// ActiveScript owns COM initialization for QVM_AUTO_COM.  QVM_THREAD_COM
// initializes COM at each execution boundary with CQVMThreadCOM.  The original
// global reference management remains in place for QVM and WQVM.
#if !defined(QVM_AUTO_COM) && !defined(QVM_THREAD_COM)
	#define QVM_GLOBAL_COM
#endif

class CQVMThreadCOM
{
private:
	HRESULT m_hr;
	BOOL m_fUninitialize;

	CQVMThreadCOM (const CQVMThreadCOM&);
	CQVMThreadCOM& operator= (const CQVMThreadCOM&);

public:
	CQVMThreadCOM ();
	~CQVMThreadCOM ();

	inline HRESULT Result (VOID) const { return m_hr; }
};

#ifdef	QVM_GLOBAL_COM
	VOID QVMAddRefCom (VOID);
	VOID QVMReleaseCom (VOID);
#endif

HRESULT QVMCreateObject (RSTRING rstrName, __out QuadooVM::QVARIANT* pqvWrapper);
HRESULT QVMGetActiveObject (RSTRING rstrName, __out QuadooVM::QVARIANT* pqvWrapper);
HRESULT QVMGetComponent (RSTRING rstrComponent, __out QuadooVM::QVARIANT* pqvWrapper);

HRESULT QVMWrapDispatchObject (IDispatch* pdispObject, __deref_out IQuadooObject** ppObject);
HRESULT QVMWrapQuadooObject (IQuadooObject* pObject, __deref_out IDispatch** ppdispObject);

HRESULT QVMConvertToVariant (QuadooVM::QVARIANT* pqvIn, __out VARIANT* pvOut);
HRESULT QVMDereferenceVariant (VARIANT* pvDest, VARIANT* pvSrc);
HRESULT QVMConvertFromVariant (VARIANT* pvIn, __out QuadooVM::QVARIANT* pqvOut);
HRESULT QVMConvertArray (IQuadooArray* pArray, __out VARIANT* pvArray);
