#include "regexp_port.h"
#include <ctime>
#if defined(__sun)
#include <sys/time.h>
#endif
namespace mushregexp {
RegexpPreferences App;
void QueryPerformanceCounter(LARGE_INTEGER *counter) {
#if defined(__sun)
    // Solaris 7's native monotonic clock; CLOCK_MONOTONIC is a later interface.
    counter->QuadPart=gethrtime();
#else
    timespec now={};
    if(clock_gettime(CLOCK_MONOTONIC,&now)!=0)throw std::runtime_error("Cannot read monotonic clock");
    counter->QuadPart=static_cast<long long>(now.tv_sec)*1000000000+now.tv_nsec;
#endif
}
CString TFormat(const char *format,...) {
    va_list ap;va_start(ap,format);CString text;text.FormatV(format,ap);va_end(ap);return text;
}
char *_itoa(int value,char *out,int base) {
    if(base<2||base>36){*out=0;return out;}
    bool negative=value<0&&base==10;
    unsigned int magnitude=negative?0u-static_cast<unsigned>(value):static_cast<unsigned>(value);
    char digits[40];unsigned n=0;
    do{digits[n++]="0123456789abcdefghijklmnopqrstuvwxyz"[magnitude%base];magnitude/=base;}while(magnitude);
    char *p=out;if(negative)*p++='-';while(n)*p++=digits[--n];*p=0;return out;
}
}
