#include "../solaris/startup.h"
#include "world.h"
#include <fstream>
#include <unistd.h>
using mushworld::WorldOptions;
static void require(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
static void load(WorldOptions &world,const char *path,const std::string &triggers){
 {std::ofstream out(path);out<<"<muclient><triggers>"<<triggers<<"</triggers></muclient>";}
 CFile file(path,0);CXMLparser parser;parser.BuildStructure(&file);
 world.Load_Triggers_XML(*FindNode(parser.m_xmlRoot,"muclient"),0,0);
 require(world.errors.empty(),"original trigger XML import");
}
struct Paragraph {
 std::vector<std::unique_ptr<CLine>> owned;CLineList lines;
 Paragraph(std::initializer_list<const char*> parts,int foreground=WHITE,int flags=0){
  for(const char *text:parts){size_t n=std::strlen(text);auto line=std::make_unique<CLine>(owned.size(),n+1,0,foreground,BLACK,false);
   std::memcpy(line->text,text,n);line->len=n;line->styleList.GetTail()->iLength=n;line->flags=flags;
   lines.AddTail(line.get());owned.push_back(std::move(line));}
  owned.back()->hard_return=true;
 }
};
int main(int argc,char **argv){
#if defined(__sun)
 sst_sol7_run_init_array();
#endif
 try{
 require(argc==2,"disposable XML filename required");WorldOptions world;world.m_pSocket=&world;world.m_display_my_input=false;
 std::string wire,display,clipboard;world.onClipboardWrite=[&](const CString &s,bool){clipboard=s.str();};world.onPacket=[&](const std::string &s){wire+=s;};world.onDisplay=[&](const std::string &s,int){display+=s;};
 load(world,argv[1],
 "<trigger name='disabled' match='You see *.' enabled='n' sequence='0'><send>wrong</send></trigger>"
 "<trigger name='capture' match='You see *.' enabled='y' sequence='10' keep_evaluating='y' send_to='9' variable='seen' clipboard_arg='1'><send>%1</send></trigger>"
 "<trigger name='action' match='You see *.' enabled='y' sequence='20' one_shot='y' omit_from_output='y'><send>get %1</send></trigger>"
 "<trigger name='later' match='You see *.' enabled='y' sequence='30'><send>later</send></trigger>");
 Paragraph first{"You see ","torch."};auto state=world.BeginParagraph(first.lines);
 require(state->text=="You see torch."&&state->omit&&wire=="get torch\r\n","paragraph dispatch/omit/stop ordering");
 mushworld::CVariable *variable=nullptr;require(world.GetVariableMap().Lookup("seen",variable)&&variable->strContents=="torch","trigger wildcard variable action");
 require(clipboard=="torch","trigger clipboard wildcard action");
 world.FinishParagraph(*state);mushworld::CTrigger *item=nullptr;require(!world.GetTriggerMap().Lookup("action",item),"one-shot cleanup");
 wire.clear();Paragraph again{"You see torch."};state=world.BeginParagraph(again.lines);world.FinishParagraph(*state);
 require(!state->omit&&wire=="later\r\n","one-shot executes only once");
 wire.clear();Paragraph echo({"You see torch."},WHITE,USER_INPUT);state=world.BeginParagraph(echo.lines);world.FinishParagraph(*state);
 require(wire.empty(),"input echo must not fire incoming triggers");
 {
  WorldOptions colours;colours.m_pSocket=&colours;colours.m_display_my_input=false;
  colours.onPacket=[&](const std::string &s){wire+=s;};
  load(colours,argv[1],"<trigger name='red' match='torch' regexp='y' enabled='y' match_text_colour='y' text_colour='1' custom_colour='17' other_text_colour='#00ff00' other_back_colour='#000040' make_bold='y'><send>red match</send></trigger>");
  Paragraph white{"torch."};state=colours.BeginParagraph(white.lines);colours.FinishParagraph(*state);require(wire.empty(),"colour mismatch must not execute");
  Paragraph red({"torch."},RED);state=colours.BeginParagraph(red.lines);colours.FinishParagraph(*state);
  require(wire=="red match\r\n"&&state->changedColour,"colour-matched trigger action");
  auto *line=red.owned[0].get();require(line->styleList.GetCount()==2,"trigger style split");
  CStyle *style=line->styleList.GetHead();COLORREF f,b;colours.GetStyleRGB(style,f,b);
  require(style->iLength==5&&(style->iFlags&HILITE)&&f==RGB(0,255,0)&&b==RGB(0,0,64),"original trigger colour/style application");
  require(line->styleList.GetTail()->iLength==1&&line->styleList.GetTail()->iForeColour==RED,"unmatched style preserved");
 }
 {
  WorldOptions multi;multi.onDisplay=[&](const std::string &s,int){display+=s;};display.clear();
  load(multi,argv[1],"<trigger name='multi' match='^first\\nsecond\\n$' regexp='y' multi_line='y' lines_to_match='2' enabled='y' send_to='2'><send>MULTI</send></trigger>");
  Paragraph a{"first"};state=multi.BeginParagraph(a.lines);multi.FinishParagraph(*state);require(display.empty(),"multiline requires second line");
  Paragraph b{"second"};state=multi.BeginParagraph(b.lines);multi.FinishParagraph(*state);require(display.find("MULTI")!=std::string::npos,"original multiline trigger assembly");
 }
 {
  WorldOptions ordered;ordered.m_pSocket=&ordered;ordered.m_display_my_input=false;wire.clear();ordered.onPacket=[&](const std::string&s){wire+=s;};
  mushworld::PluginImportContext before,after;before.m_iSequence=-1;after.m_iSequence=1;ordered.m_PluginList={&before,&after};
  ordered.m_CurrentPlugin=&before;load(ordered,argv[1],"<trigger name='same' match='order' enabled='y' one_shot='y'><send>before</send></trigger>");
  ordered.m_CurrentPlugin=nullptr;load(ordered,argv[1],"<trigger name='same' match='order' enabled='y' one_shot='y'><send>world</send></trigger>");
  ordered.m_CurrentPlugin=&after;load(ordered,argv[1],"<trigger name='same' match='order' enabled='y' one_shot='y'><send>after</send></trigger>");
  ordered.m_CurrentPlugin=nullptr;Paragraph p{"order"};state=ordered.BeginParagraph(p.lines);ordered.FinishParagraph(*state);
  require(wire=="before\r\nworld\r\nafter\r\n","original plugin/world sequence order");
  require(before.m_TriggerMap.IsEmpty()&&after.m_TriggerMap.IsEmpty()&&ordered.m_TriggerMap.IsEmpty(),"one-shot plugin context isolation");
 }
 {
  WorldOptions unloaded;
  mushworld::PluginImportContext plugin;
  unloaded.m_PluginList.push_back(&plugin);
  unloaded.m_CurrentPlugin=&plugin;
  load(unloaded,argv[1],"<trigger name='pending' match='unload' enabled='y' one_shot='y'><send>ignored</send></trigger>");
  unloaded.m_CurrentPlugin=nullptr;
  Paragraph p{"unload"};
  state=unloaded.BeginParagraph(p.lines);
  require(!state->oneShots.empty(),"plugin one-shot is pending before removal");
  // Keep the retired object alive so a stale access is detected deterministically.
  unloaded.m_PluginList.clear();
  unloaded.FinishParagraph(*state);
  mushworld::CTrigger *pending=nullptr;
  require(plugin.m_TriggerMap.Lookup("pending",pending),"paragraph cleanup must skip a removed plugin");
 }
 unlink(argv[1]);puts("Original MUSHclient trigger dispatch/style/omission regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"Trigger regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"Trigger regression: %s\n",e.what());return 1;}
}
