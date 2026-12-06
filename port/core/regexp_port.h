#pragma once
#include "../xml/platform.h"
#include <set>
#include <iterator>
#include <algorithm>
namespace mushregexp {
using std::vector;
using std::string;
using std::set;
using LONGLONG=long long;
struct LARGE_INTEGER {long long QuadPart;};
void QueryPerformanceCounter(LARGE_INTEGER *);
inline CString (*translateMessage)(const char *)=nullptr;
inline CString Translate(const char *text) {return translateMessage?translateMessage(text):CString(text);}
CString TFormat(const char *,...);
const CString Convert_PCRE_Runtime_Error(int);
bool IsStringNumber(const string &,bool bSigned=false);
CString ConvertToRegularExpression(const CString &,bool bWholeLine=true,bool bMakeAsterisksWildcards=true);
char *_itoa(int,char *,int);
using ::App;
#include "upstream_regexp.h"
}
