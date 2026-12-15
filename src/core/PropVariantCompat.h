#pragma once
// Minimal replacement for propvarutil.h functions to avoid MinGW shlwapi.h bug
// Only defines functions not provided by MinGW headers

#include <windows.h>
#include <propkey.h>
#include <strsafe.h>

// MinGW provides PropVariantInit (void) and PropVariantClear (void) in propidl.h
// We need InitPropVariantFromString and InitPropVariantFromBoolean

// InitPropVariantFromString - creates VT_LPWSTR from PCWSTR
inline HRESULT InitPropVariantFromString(PCWSTR psz, PROPVARIANT* ppropvar) {
    if (!psz || !ppropvar) return E_INVALIDARG;
    PropVariantInit(ppropvar);  // Use MinGW's void version
    size_t len = 0;
    StringCchLengthW(psz, STRSAFE_MAX_CCH, &len);
    LPWSTR pwsz = (LPWSTR)CoTaskMemAlloc((len + 1) * sizeof(WCHAR));
    if (!pwsz) return E_OUTOFMEMORY;
    StringCchCopyW(pwsz, len + 1, psz);
    ppropvar->vt = VT_LPWSTR;
    ppropvar->pwszVal = pwsz;
    return S_OK;
}

// InitPropVariantFromBoolean - creates VT_BOOL from BOOL
inline HRESULT InitPropVariantFromBoolean(BOOL fVal, PROPVARIANT* ppropvar) {
    if (!ppropvar) return E_INVALIDARG;
    PropVariantInit(ppropvar);  // Use MinGW's void version
    ppropvar->vt = VT_BOOL;
    ppropvar->boolVal = fVal ? VARIANT_TRUE : VARIANT_FALSE;
    return S_OK;
}