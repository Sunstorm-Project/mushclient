// Native platform services for the original CLine/CStyle and ANSI implementation.
#pragma once
#include "../stdafx.h"
#include "../xml/platform.h"
#include <cassert>
#include <ctime>
#if defined(__sun)
#include <sys/time.h>
#endif
#include <new>
using std::min;
using std::max;
#ifndef ASSERT
#define ASSERT(value) assert(value)
#endif
#define TRACE3(format,a,b,c) TRACE(format,a,b,c)
struct LARGE_INTEGER {std::int64_t QuadPart=0;};
inline void QueryPerformanceCounter(LARGE_INTEGER *value) {
#if defined(__sun)
    // Native Solaris 7 libc rejects the compatibility CLOCK_MONOTONIC id.
    // gethrtime is the native monotonic nanosecond counter (Solaris 2.3+).
    // https://docs.oracle.com/cd/E19455-01/806-0627/6j9vhfmt5/index.html
    value->QuadPart=gethrtime();
#else
    timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
    value->QuadPart=std::int64_t(now.tv_sec)*1000000000+now.tv_nsec;
#endif
}
inline void AfxThrowMemoryException(){throw std::bad_alloc();}
#include "output_types.h"
enum class MxpRecommendation { ignored, unknown, protectedOption, invalid, applied };
extern COLORREF xterm_256_colours[256];
void Generate256colours();
void SetDefaultAnsiColours(COLORREF *,COLORREF *);
void SetDefaultCustomColours(COLORREF *,COLORREF *);
