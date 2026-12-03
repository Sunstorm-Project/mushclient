// Native implementations of the Windows services used by original mcdatetime.cpp.
#pragma once
#include "../display/display_boundary.h"
#include <cmath>
#include <sys/time.h>
using WORD=std::uint16_t;
using DATE=double;
using LONGLONG=long long;
inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *value){value->QuadPart=1000000000;return TRUE;}
struct SYSTEMTIME {WORD wYear=0,wMonth=0,wDayOfWeek=0,wDay=0,wHour=0,wMinute=0,wSecond=0,wMilliseconds=0;};
inline void GetLocalTime(SYSTEMTIME *value){
    timeval now{};gettimeofday(&now,nullptr);std::time_t seconds=now.tv_sec;std::tm civil{};
    if(!localtime_r(&seconds,&civil))return;
    value->wYear=civil.tm_year+1900;value->wMonth=civil.tm_mon+1;value->wDay=civil.tm_mday;value->wDayOfWeek=civil.tm_wday;
    value->wHour=civil.tm_hour;value->wMinute=civil.tm_min;value->wSecond=civil.tm_sec;value->wMilliseconds=now.tv_usec/1000;
}
// OLE DATE contract: day zero is 1899-12-30; the absolute fractional part is
// time of day, including negative dates. Calendar fields do not use time_t.
// https://learn.microsoft.com/en-us/cpp/atl-mfc-shared/reference/coledatetime-class
class COleDateTime {
    int year=-1,month=-1,day=-1,hour=-1,minute=-1,second=-1,weekday=-1,yearday=-1;
    static bool leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
    static long firstDay(int y){return y*365L+y/4-y/100+y/400+1-(leap(y)?1:0);}
public:
    explicit COleDateTime(double value){
        if(!std::isfinite(value)||value<=-657435.0||value>=2958466.0)return;
        long days=static_cast<long>(value);
        long seconds=static_cast<long>(std::floor(std::fabs(value-days)*86400.0+0.5));
        if(seconds==86400){++days;seconds=0;}
        long ordinal=days+693959;int low=100,high=10000;
        if(ordinal<firstDay(low)||ordinal>=firstDay(high))return;
        while(low+1<high){int middle=(low+high)/2;if(firstDay(middle)<=ordinal)low=middle;else high=middle;}
        year=low;int remaining=ordinal-firstDay(year);yearday=remaining+1;
        const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
        month=1;for(int i=0;i<11;++i){int count=lengths[i]+(i==1&&leap(year)?1:0);if(remaining<count)break;remaining-=count;++month;}
        day=remaining+1;weekday=((days+6)%7+7)%7+1;
        hour=seconds/3600;minute=seconds/60%60;second=seconds%60;
    }
    int GetYear() const{return year;}int GetMonth() const{return month;}int GetDay() const{return day;}
    int GetHour() const{return hour;}int GetMinute() const{return minute;}int GetSecond() const{return second;}
    int GetDayOfWeek() const{return weekday;}int GetDayOfYear() const{return yearday;}
};
class COleDateTimeSpan {
public:
    enum DateTimeSpanStatus {valid=0,invalid=1,null=2};
    double span=0;DateTimeSpanStatus status=valid;
    void SetStatus(DateTimeSpanStatus value){status=value;}
    operator double() const{return span;}
};
#include "timer_datetime.h"
