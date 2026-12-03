// Owned native results for original script methods.
// This is an internal value boundary, not an implementation of the COM ABI.
#pragma once
#include "../mfc_shim.h"
#include <memory>
#include <ctime>
#include <vector>
namespace mushworld {
enum NativeStringKind { VT_EMPTY=0, VT_NULL=1, VT_I2=2, VT_I4=3,
    VT_R4=4, VT_R8=5, VT_DATE=7, VT_BSTR=8, VT_BOOL=11,
    VT_VARIANT=12, VT_ARRAY=8192 };
struct NativeStringVariant {
    int vt=VT_EMPTY;
    CString bstrVal; // Internal MUSHclient text stays in its UTF-8 byte encoding.
    short iVal=0;long lVal=0;float fltVal=0;double dblVal=0;
    BOOL boolVal=FALSE;
    std::time_t date=0; // Native epoch seconds, not an OLE DATE.
    std::shared_ptr<std::vector<NativeStringVariant>> array;
    NativeStringVariant()=default;
    explicit NativeStringVariant(const CString &text):vt(VT_BSTR),bstrVal(text){}
};
inline void VariantInit(NativeStringVariant *value){*value=NativeStringVariant{};}
inline void VariantClear(NativeStringVariant *value){VariantInit(value);}
// The original one-dimensional result builders use owned storage here. This
// adapter has no SAFEARRAY layout or external COM allocation requirements.
class NativeValueArray {
    NativeStringVariant value;
public:
    void CreateOneDim(int,size_t count){value.vt=VT_ARRAY+VT_VARIANT;
        value.array=std::make_shared<std::vector<NativeStringVariant>>(count);}
    void PutElement(const long *index,const NativeStringVariant *element){value.array->at(*index)=*element;}
    NativeStringVariant Detach(){NativeStringVariant result=std::move(value);value={};return result;}
};
}
