#pragma once
#include "mfc_shim.h"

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
// MultiByteToWideChar — Win32 codepage → UTF-16 conversion. Stubbed
// to copy bytes 1:1 (UTF-8 / ASCII assumption); telnet_phases passes
// it through but the result feeds an inert charset path on the port.
inline int MultiByteToWideChar(UINT /*cp*/, DWORD /*flags*/,
                               const char * mbStr, int mbLen,
                               WCHAR * wStr, int wLen) {
    if (!mbStr) return 0;
    if (mbLen < 0) mbLen = static_cast<int>(std::strlen(mbStr));
    if (!wStr || wLen == 0) return mbLen;
    int n = std::min(mbLen, wLen);
    for (int i = 0; i < n; ++i) wStr[i] = static_cast<unsigned char>(mbStr[i]);
    return n;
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
