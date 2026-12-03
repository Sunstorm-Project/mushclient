// Owned native text result for original methods returning EMPTY/NULL/BSTR.
// This is an internal value boundary, not an implementation of the COM ABI.
#pragma once
#include "../mfc_shim.h"
namespace mushworld {
enum NativeStringKind { VT_EMPTY=0, VT_NULL=1, VT_BSTR=8 };
struct NativeStringVariant {
    NativeStringKind vt=VT_EMPTY;
    CString bstrVal; // Internal MUSHclient text stays in its UTF-8 byte encoding.
};
inline void VariantInit(NativeStringVariant *value){*value=NativeStringVariant{};}
inline void VariantClear(NativeStringVariant *value){VariantInit(value);}
}
