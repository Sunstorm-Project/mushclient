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
inline CString Translate(const char *text) {return text;}
CString TFormat(const char *,...);
const CString Convert_PCRE_Runtime_Error(int);
bool IsStringNumber(const string &,bool bSigned=false);
CString ConvertToRegularExpression(const CString &,bool bWholeLine=true,bool bMakeAsterisksWildcards=true);
char *_itoa(int,char *,int);
#include "regexp_preferences.h"
struct RegexpPreferences {bool m_bRegexpMatchEmpty=kRegexpMatchEmpty;long long m_iCounterFrequency=1000000000;};
extern RegexpPreferences App;
#include "upstream_regexp.h"
}
