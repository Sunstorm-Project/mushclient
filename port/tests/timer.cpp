#include "../solaris/startup.h"
#include "world.h"
#include <fstream>
#include <unistd.h>
using namespace mushworld;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
static void load(WorldOptions &world,const char *path,const std::string &xml){
 {std::ofstream out(path);out<<xml;}
 CFile file(path,0);CXMLparser parser;parser.BuildStructure(&file);
 world.Load_Timers_XML(*FindNode(parser.m_xmlRoot,"muclient"),0,0);
 require(world.errors.empty(),"original timer XML import");
}
static CTimer *find(WorldOptions &world,const char *name){CTimer *timer=nullptr;require(world.GetTimerMap().Lookup(name,timer),name);return timer;}
static void due(CTimer *timer){timer->tFireTime=CmcDateTime::GetTimeNow()-CmcDateTimeSpan(1,0,0,0);}
int main(int argc,char **argv){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try{
 require(argc==2,"disposable XML filename required");WorldOptions world;world.m_pSocket=&world;world.m_display_my_input=false;
 std::string wire,display;world.onPacket=[&](const std::string&s){wire+=s;};world.onDisplay=[&](const std::string&s,int){display+=s;};
 const std::string fixture="<muclient><timers>"
 "<timer name='every' enabled='y' minute='1' second='0' offset_second='0.25'><send>periodic</send></timer>"
 "<timer name='once' enabled='y' second='1' one_shot='y' send_to='9' variable='fired'><send>yes</send></timer>"
 "<timer name='closed' enabled='y' second='1' one_shot='y' active_closed='y' send_to='2'><send>CLOSED_TIMER</send></timer>"
 "<timer name='disabled' enabled='n' second='1'><send>wrong</send></timer>"
 "<timer name='daily' enabled='y' at_time='y' hour='0' minute='0' second='0'><send>daily</send></timer>"
 "</timers></muclient>";
 load(world,argv[1],fixture);
 require(world.GetTimerMap().GetCount()==5,"all timer definitions loaded");
 {
  const char duplicate[]="<muclient><timers><timer name='every' second='2'><send>duplicate</send></timer></timers></muclient>";
  {std::ofstream out(argv[1]);out<<duplicate;}
  CFile file(argv[1],CFile::modeRead);CXMLparser parser;parser.BuildStructure(&file);
  world.Load_Timers_XML(*FindNode(parser.m_xmlRoot,"muclient"),0,0);
  require(world.errors.size()==1&&world.errors.front().find("Duplicate timer label \"every\"")!=std::string::npos,
          "duplicate timer diagnostic includes the label");
  require(world.GetTimerMap().GetCount()==5,"duplicate label leaves timer map unchanged");
  world.errors.clear();
 }
 CTimer *periodic=find(world,"every");require(periodic->iEveryMinute==1&&std::fabs(periodic->fOffsetSecond-0.25)<1e-9,"fractional offset import");
 CArchive saved;world.Save_Timers_XML(saved);WorldOptions roundtrip;load(roundtrip,argv[1],"<muclient>"+saved.str()+"</muclient>");
 require(*find(roundtrip,"every")==*periodic&&*find(roundtrip,"daily")==*find(world,"daily"),"original timer serialization roundtrip");
 due(periodic);due(find(world,"once"));due(find(world,"closed"));due(find(world,"disabled"));
 world.m_iConnectPhase=eConnectNotConnected;world.CheckTimers();
 require(wire.empty()&&display.find("CLOSED_TIMER")!=std::string::npos,"closed-world timer eligibility");
 CTimer *removed=nullptr;require(!world.GetTimerMap().Lookup("closed",removed),"closed one-shot deleted");
 world.m_iConnectPhase=eConnectConnectedToMud;world.CheckTimers();
 require(wire=="periodic\r\n","connected periodic timer dispatch");
 CVariable *variable=nullptr;require(world.GetVariableMap().Lookup("fired",variable)&&variable->strContents=="yes","one-shot variable action");
 require(!world.GetTimerMap().Lookup("once",removed),"one-shot cleanup");
 require(periodic->tFireTime>CmcDateTime::GetTimeNow(),"late timer rescheduled into future");
 world.m_bEnableTimers=false;due(periodic);world.CheckTimers();require(wire=="periodic\r\n","global timer disable gate");
 world.m_bEnableTimers=true;world.CheckTimers();require(wire=="periodic\r\nperiodic\r\n","timer enabled again");
 world.ResetOneTimer(find(world,"daily"));auto *daily=find(world,"daily");require(daily->tFireTime>CmcDateTime::GetTimeNow()&&daily->tFireTime.GetHour()==0,"daily at-time rollover");
 {
  PluginImportContext plugin;plugin.m_iSequence=1;world.m_CurrentPlugin=&plugin;
  load(world,argv[1],"<muclient><timers><timer name='plugin' enabled='y' second='1' one_shot='y'><send>plugin timer</send></timer></timers></muclient>");
  due(find(world,"plugin"));world.m_CurrentPlugin=nullptr;world.m_PluginList.push_back(&plugin);world.CheckTimers();
  require(wire.find("plugin timer\r\n")!=std::string::npos&&plugin.m_TimerMap.IsEmpty(),"plugin timer context and one-shot cleanup");
  world.m_PluginList.clear();
 }
 unlink(argv[1]);puts("Original MUSHclient timer scheduling/dispatch/XML regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"Timer regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"Timer regression: %s\n",e.what());return 1;}
}
