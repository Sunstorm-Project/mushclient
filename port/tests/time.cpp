#include "time_boundary.h"
#include "../solaris/startup.h"
#include <stdexcept>
#include <unistd.h>
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
try{
 CmcDateTime epoch(1899,12,30,0,0,0);require(epoch.m_dt==0&&epoch.GetDayOfWeek()==7,"OLE epoch/Saturday");
 CmcDateTime positive(2.25);require(positive.GetYear()==1900&&positive.GetMonth()==1&&positive.GetDay()==1&&positive.GetHour()==6,"documented positive OLE date");
 CmcDateTime negative(-1.25);require(negative.GetYear()==1899&&negative.GetMonth()==12&&negative.GetDay()==29&&negative.GetHour()==6,"documented negative OLE date");
 CmcDateTime unixDate(25569.0);require(unixDate.GetYear()==1970&&unixDate.GetMonth()==1&&unixDate.GetDay()==1&&unixDate.GetDayOfWeek()==5,"Unix epoch/Thursday");
 CmcDateTime leap(2000,2,29,12,34,56);require(leap.GetStatus()==CmcDateTime::valid&&leap.GetDayOfYear()==60&&leap.GetMinute()==34&&leap.GetSecond()==56,"Gregorian leap date");
 CmcDateTime march=leap+CmcDateTimeSpan(1,0,0,0);require(march.GetMonth()==3&&march.GetDay()==1,"original date/span arithmetic");
 CmcDateTime invalid(1900,2,29,0,0,0);require(invalid.GetStatus()==CmcDateTime::invalid,"non-leap century validation");
 CmcDateTime upper(9999,12,31,23,59,59);require(upper.GetYear()==9999&&upper.GetMonth()==12&&upper.GetDay()==31,"calendar fields independent of 32-bit time_t");
 CmcDateTimeSpan quarter(0,0,0,0.25);require(std::fabs(quarter.GetTotalSeconds()-0.25)<1e-9,"original fractional-second span");
 CmcDateTime before=CmcDateTime::GetTimeNow();usleep(20000);CmcDateTime after=CmcDateTime::GetTimeNow();
 require((after-before).GetTotalSeconds()>0,"native high-resolution counter advances original clock");
 puts("Original MUSHclient date/time regression passed");return 0;
 }catch(const std::exception &e){fprintf(stderr,"Time regression: %s\n",e.what());return 1;}}
