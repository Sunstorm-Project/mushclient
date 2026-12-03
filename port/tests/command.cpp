#include "../solaris/startup.h"
#include "world.h"
#include <fstream>
#include <unistd.h>
using namespace mushworld;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
static void load(WorldOptions &w,const char *path,const char *xml){
 {std::ofstream f(path);f<<xml;}
 CFile f(path,0);CXMLparser parser;parser.BuildStructure(&f);
 auto *root=FindNode(parser.m_xmlRoot,"muclient");require(root,"fixture root");
 w.Load_Aliases_XML(*root,0,0);w.Load_Variables_XML(*root,0,0);
 require(w.errors.empty(),"original loader diagnostics");
}
int main(int argc,char **argv){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try{
  require(argc==2,"disposable scratch filename required");WorldOptions w;w.m_pSocket=&w;
  std::vector<std::string> packets,display;
  w.onPacket=[&](const std::string &s){packets.push_back(s);};
  w.onDisplay=[&](const std::string &s,int){display.push_back(s);};
  load(w,argv[1],R"XML(<muclient><aliases>
<alias name='Go' match='go *' enabled='y' expand_variables='y' sequence='20'><send>walk %1 @item</send></alias>
<alias name='One' match='once' enabled='y' one_shot='y'><send>single</send></alias>
<alias name='Store' match='store *' enabled='y' send_to='9' variable='Item'><send>%1</send></alias>
<alias name='Show' match='show *' enabled='y' send_to='2'><send>Note %1</send></alias>
<alias name='Loop' match='loop' enabled='y' send_to='10'><send>loop</send></alias>
<alias name='First' match='order' enabled='y' keep_evaluating='y' sequence='10'><send>first</send></alias>
<alias name='Second' match='order' enabled='y' sequence='30'><send>second</send></alias>
<alias name='Disabled' match='go *' enabled='n' sequence='1'><send>wrong</send></alias>
</aliases><variables><variable name='Item'>torch</variable></variables></muclient>)XML");
  require(w.Execute("go north")==eOK&&packets==std::vector<std::string>{"walk north torch\r\n"},"original alias dispatch and wildcard/variable expansion");
  packets.clear();w.Execute("store lamp");require(packets.empty(),"variable action must not fall through to world");
  w.Execute("go east");require(packets==std::vector<std::string>{"walk east lamp\r\n"},"original SetVariable action");
  packets.clear();w.Execute("order");require(packets==std::vector<std::string>{"first\r\n","second\r\n"},"original sequence and keep-evaluating behavior");
  packets.clear();w.Execute("once");CAlias *alias=nullptr;
  require(!w.GetAliasMap().Lookup("one",alias)&&w.modified,"original one-shot deletion and document flag");
  w.Execute("once");require(packets==std::vector<std::string>{"single\r\n","once\r\n"},"original unmatched fallback after one-shot deletion");
  packets.clear();w.m_enable_command_stack=true;w.m_strCommandStackCharacter=";";
  w.Execute("go west;look;;here");require(packets==std::vector<std::string>{"walk west lamp\r\n","look;here\r\n"},"original command stacking and doubled delimiter");
  packets.clear();w.Execute(";say a;b");require(packets==std::vector<std::string>{"say a;b\r\n"},"original leading delimiter bypass");
  packets.clear();w.Execute("loop");require(packets.empty()&&w.m_iExecutionDepth==0,"original recursion limit and depth restoration");
  require(w.GetAliasMap().Lookup("loop",alias)&&!alias->bExecutingScript&&alias->nMatched==MAX_EXECUTION_DEPTH,"original recursive alias state");
  display.clear();w.Execute("show hello");require(packets.empty()&&!display.empty()&&display.back()=="Note hello\r\n","original output action");
  w.Execute("");require(packets==std::vector<std::string>{"\r\n"},"original empty-command handling");
  packets.clear();w.m_enable_aliases=false;w.Execute("go south");require(packets==std::vector<std::string>{"go south\r\n"},"original disabled-alias fallback");
  packets.clear();w.m_pSocket=nullptr;w.Execute("look");require(packets.empty()&&w.m_iExecutionDepth==0,"offline connection boundary");
  w.m_pSocket=&w;w.m_enable_aliases=true;w.modified=false;
  PluginImportContext negative,positive;negative.m_iSequence=-1;positive.m_iSequence=1;
  w.m_CurrentPlugin=&negative;
  load(w,argv[1],"<muclient><aliases><alias name='Plug' match='plug' enabled='y' one_shot='y'><send>negative</send></alias></aliases></muclient>");
  w.m_CurrentPlugin=&positive;
  load(w,argv[1],"<muclient><aliases><alias name='Plug' match='plug' enabled='y'><send>positive</send></alias></aliases></muclient>");
  w.m_CurrentPlugin=nullptr;
  load(w,argv[1],"<muclient><aliases><alias name='Plug' match='plug' enabled='y'><send>main</send></alias></aliases></muclient>");
  w.modified=false;w.m_PluginList={&negative,&positive};packets.clear();
  w.Execute("plug");require(packets==std::vector<std::string>{"negative\r\n","main\r\n","positive\r\n"},"original plugin sequence and world context ordering");
  require(!negative.m_AliasMap.Lookup("plug",alias)&&positive.m_AliasMap.Lookup("plug",alias)&&!w.modified,"original plugin one-shot deletion isolation");
  w.m_PluginList.clear();
  unlink(argv[1]);puts("Original MUSHclient command/alias execution regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"Command regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"Command regression: %s\n",e.what());return 1;}
}
