#pragma once
#include "mfc_shim.h"
#include <iconv.h>
#include <cerrno>

using std::string;
using std::vector;

CString Translate(LPCTSTR);
CString TFormat(const char *, ...);
void StringToVector(std::string, std::vector<std::string> &, std::string, bool);
extern "C" int _pcre_valid_utf(const unsigned char *, int, int *);

#define CP_THREAD_ACP 3
#define CP_UTF8 65001
#define MB_PRECOMPOSED 1
inline int UMessageBox(LPCTSTR s, UINT type = 0, UINT helpid = 0) {
    return AfxMessageBox(s, type, helpid);
}
// Win32 UTF-16 conversion boundary used by the original output wrapping code.
// Other legacy codepages still use the existing single-byte fallback.
inline int MultiByteToWideChar(UINT cp,DWORD,const char *bytes,int length,WCHAR *out,int capacity) {
    if(!bytes)return 0;
    if(length<0)length=std::strlen(bytes)+1;
    if(cp!=CP_UTF8){if(out&&capacity<length)return 0;for(int i=0;out&&i<length;++i)out[i]=static_cast<unsigned char>(bytes[i]);return length;}
    // The original wrapper queries length for every byte. ASCII needs no converter.
    if(!out&&std::all_of(bytes,bytes+length,[](unsigned char c){return c<0x80;}))return length;
    iconv_t converter=iconv_open("UTF-16LE","UTF-8");if(converter==(iconv_t)-1)return 0;
#if defined(__sun)
    const char *input=bytes;
#else
    char *input=const_cast<char*>(bytes);
#endif
    size_t left=length;std::vector<unsigned char> converted;
    while(left){char block[256],*next=block;size_t room=sizeof block;
        size_t result=iconv(converter,&input,&left,&next,&room);
        converted.insert(converted.end(),block,next);
        if(result==(size_t)-1&&errno!=E2BIG){
            // Flags=0 permits replacement of an invalid or incomplete sequence.
            converted.push_back(0xfd);converted.push_back(0xff);
            if(errno==EINVAL)left=0;else{++input;--left;}
        }
    }
    iconv_close(converter);int count=converted.size()/2;
    if(out){if(capacity<count)return 0;for(int i=0;i<count;++i)out[i]=converted[2*i]|(unsigned(converted[2*i+1])<<8);}
    return count;
}
inline int WideCharToMultiByte(UINT /*cp*/, DWORD /*flags*/,
                               const WCHAR * wStr, int wLen,
                               char * mbStr, int mbLen,
                               const char * /*defaultChar*/ = nullptr,
                               BOOL * /*usedDefaultChar*/ = nullptr) {
    if (!wStr) return 0;
    if (wLen < 0) { wLen = 0; while (wStr[wLen]) ++wLen; }
    if (!mbStr || mbLen == 0) return wLen;
    int n = std::min(wLen, mbLen);
    for (int i = 0; i < n; ++i) mbStr[i] = static_cast<char>(wStr[i] & 0xFF);
    return n;
}
