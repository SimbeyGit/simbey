#pragma once

#include "..\Core\StringCore.h"

class CStackBSTR
{
private:
	BSTR m_bstrValue;

public:
	CStackBSTR ()
	{
		m_bstrValue = NULL;
	}

	CStackBSTR (BSTR bstrTakeOwnership)
	{
		m_bstrValue = bstrTakeOwnership;
	}

	CStackBSTR (PCWSTR pcwzDup)
	{
		m_bstrValue = SysAllocString(pcwzDup);
	}

	CStackBSTR (PCWSTR pcwzDup, INT cchDup)
	{
		m_bstrValue = SysAllocStringLen(pcwzDup, cchDup);
	}

	~CStackBSTR ()
	{
		Clear();
	}

	operator BSTR () const
	{
		return m_bstrValue;
	}

	BSTR* operator& ()
	{
		Assert(NULL == m_bstrValue);
		return &m_bstrValue;
	}

	VOID Attach (BSTR bstrValue)
	{
		if(m_bstrValue)
			SysFreeString(m_bstrValue);
		m_bstrValue = bstrValue;
	}

	BSTR Detach (VOID)
	{
		BSTR bstrValue = m_bstrValue;
		m_bstrValue = NULL;
		return bstrValue;
	}

	UINT Length (VOID)
	{
		return SysStringLen(m_bstrValue);
	}

	HRESULT Append (PCWSTR pcwzValue, INT cchValue)
	{
		HRESULT hr;

		if(0 < cchValue)
		{
			INT cchOriginalValue = m_bstrValue ? SysStringLen(m_bstrValue) : 0;
			BSTR bstrNew = SysAllocStringLen(NULL, cchOriginalValue + cchValue);

			CheckAlloc(bstrNew);
			CopyMemory(bstrNew, m_bstrValue, cchOriginalValue * sizeof(WCHAR));
			CopyMemory(bstrNew + cchOriginalValue, pcwzValue, cchValue * sizeof(WCHAR));

			if(m_bstrValue)
				SysFreeString(m_bstrValue);
			m_bstrValue = bstrNew;
			hr = S_OK;
		}
		else
			hr = S_FALSE;

	Cleanup:
		return hr;
	}

	HRESULT Append (PCWSTR pcwzValue)
	{
		return Append(pcwzValue, TStrLenChecked(pcwzValue));
	}

	HRESULT AppendBSTR (BSTR bstrValue)
	{
		return Append(bstrValue, SysStringLen(bstrValue));
	}

	HRESULT StrDup (__deref_out PWSTR* ppwzDup, __out_opt INT* pcchDup = NULL)
	{
		INT cchValue = m_bstrValue ? SysStringLen(m_bstrValue) : 0;
		HRESULT hr = TDuplicateCchString(m_bstrValue, cchValue, ppwzDup);
		if(pcchDup)
			*pcchDup = cchValue;
		return hr;
	}

	VOID Clear (VOID)
	{
		if(m_bstrValue)
		{
			SysFreeString(m_bstrValue);
			m_bstrValue = NULL;
		}
	}
};
