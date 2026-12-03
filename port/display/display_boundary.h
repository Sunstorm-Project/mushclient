// Native platform services for the original CLine/CStyle and ANSI implementation.
#pragma once
#include "../stdafx.h"
#include "../xml/platform.h"
#include <cassert>
#include <ctime>
#include <new>
using std::min;
using std::max;
#ifndef ASSERT
#define ASSERT(value) assert(value)
#endif
#define TRACE3(format,a,b,c) TRACE(format,a,b,c)
struct LARGE_INTEGER {std::int64_t QuadPart=0;};
inline void QueryPerformanceCounter(LARGE_INTEGER *value) {
    timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
    value->QuadPart=std::int64_t(now.tv_sec)*1000000000+now.tv_nsec;
}
inline void AfxThrowMemoryException(){throw std::bad_alloc();}
#include "output_types.h"
extern COLORREF xterm_256_colours[256];
void Generate256colours();
void SetDefaultAnsiColours(COLORREF *,COLORREF *);
void SetDefaultCustomColours(COLORREF *,COLORREF *);
