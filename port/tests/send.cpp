#include "../solaris/startup.h"
#include "world.h"
using namespace mushworld;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
int main(){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try{
  WorldOptions w;w.m_pSocket=&w;
  std::vector<std::string> packets,echoes;
  w.onPacket=[&](const std::string &s){packets.push_back(s);};
  w.onDisplay=[&](const std::string &s,int flags){require((flags&USER_INPUT)!=0,"input flag");echoes.push_back(s);};
  w.SendMsg("one\r\ntwo\r\n",true,false,false);
  require(packets.size()==2&&packets[0]=="one\r\n"&&packets[1]=="two\r\n"&&echoes.size()==2,"original line splitting and echo");
  packets.clear();echoes.clear();
  w.SendMsg(CString(std::string("a\xff",2)),true,false,false);
  require(packets.size()==1&&packets[0]==std::string("a\xff\xff\r\n",5),"original IAC escaping");
  packets.clear();echoes.clear();w.m_bNoEcho=true;
  w.SendMsg("password",true,false,false);
  require(packets.size()==1&&echoes.empty(),"original negotiated echo suppression");
  w.m_bNoEcho=false;packets.clear();
  w.onPluginSend=[](const std::string &name,const CString &){return name!=ON_PLUGIN_SEND;};
  w.SendMsg("cancelled",true,false,false);require(packets.empty(),"original send cancellation");
  w.onPluginSend=nullptr;
  w.m_bEnableSpamPrevention=true;w.m_iSpamLineCount=3;w.m_strSpamMessage="look";
  for(int i=0;i<4;++i)w.SendMsg("n",false,false,false);
  require(packets.size()==5&&packets[3]=="look\r\n"&&packets[4]=="n\r\n","original spam prevention");
  require(w.DoEvaluateSpeedwalk("2n {gate} Oe (enter/out)")=="north\r\nnorth\r\nopen east\r\nenter\r\n","original speedwalk expansion");
  require(w.DoReverseSpeedwalk("2n e")=="w 2s","original reverse speedwalk");
  require(w.DoEvaluateSpeedwalk("100n")[0]=='*'&&w.DoEvaluateSpeedwalk("(enter")[0]=='*',"original speedwalk validation");
  w.m_bEnableSpamPrevention=false;w.m_iSpeedWalkDelay=100;packets.clear();
  w.SendMsg("north\r\nsouth",false,true,false);
  require(packets.empty()&&w.m_QueuedCommandsList.GetCount()==2,"original command queue");
  w.queueTimer.OnTimer(0);require(packets.size()==1&&packets[0]=="north\r\n","original queue tick");
  w.queueTimer.ChangeTimerRate(0);require(packets.size()==2&&packets[1]=="south\r\n"&&w.m_QueuedCommandsList.IsEmpty(),"original queue flush");
  puts("Original MUSHclient send/queue regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"Send regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"Send regression: %s\n",e.what());return 1;}
}
