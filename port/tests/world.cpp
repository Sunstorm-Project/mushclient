#include "../solaris/startup.h"
#include "world.h"
#include <fstream>
#include <unistd.h>
using namespace mushworld;
static void require(bool ok,const char *why) {if(!ok)throw std::runtime_error(why);}
static void load(WorldOptions &w,CXMLelement &node) {
 w.Load_General_XML(node,0);
 w.Load_Colours_XML(node,0);
 w.Load_Triggers_XML(node,0,0);
 w.Load_Aliases_XML(node,0,0);
 w.Load_Variables_XML(node,0,0);
 w.Load_Macros_XML(node,0);w.Load_Keypad_XML(node,0);w.Load_Printing_XML(node,0);
}
int main(int argc,char **argv) {
#if defined(__sun)
    sst_sol7_run_init_array();
#endif
 try {
  require(argc==2,"scratch filename required");
  WorldOptions w;
  require(w.m_port==4000&&w.m_nWrapColumn==80,"upstream defaults");
  require(w.m_strWorldID.GetLength()==24,"world ID");
  require(w.m_macro_type[MAC_F2]==SEND_NOW&&w.m_macro_type[MAC_EXAMINE]==REPLACE_COMMAND,
          "original macro type defaults");
  require(w.m_nNormalPrintStyle[0]==FONT_NORMAL&&w.m_nBoldPrintStyle[0]==FONT_BOLD,
          "original printing defaults");
  {std::ofstream f(argv[1]);f<<"<muclient><world name='Original &amp; compatible' site='127.0.0.1' port='4057' naws='y' utf_8='y' wrap_column='100' display_my_input='n' password='c2VjcmV0' password_base64='y'><notes>keep &lt;this&gt;\nsecond line</notes></world><triggers><trigger name='Torch' match='You see *.' enabled='y' sequence='20'><send>get %1</send></trigger></triggers><aliases><alias name='Go' match='go *' enabled='y' sequence='50'><send>walk %1</send></alias></aliases><variables><variable name='Item'>torch</variable></variables><colours><ansi><normal><colour seq='2' rgb='#123456'/></normal><bold><colour seq='3' rgb='#abcdef'/></bold></ansi><custom><colour seq='16' text='#102030' back='#405060' name='custom default'/></custom></colours></muclient>";}
  CFile f(argv[1],0);CXMLparser p;p.BuildStructure(&f);
  auto *root=FindNode(p.m_xmlRoot,"muclient");require(root,"muclient");load(w,*root);
  require(w.errors.empty(),"original loader errors");
  require(w.m_mush_name=="Original & compatible"&&w.m_server=="127.0.0.1"&&w.m_port==4057,"connection options");
  require(w.m_bNAWS&&w.m_bUTF_8&&w.m_nWrapColumn==100&&!w.m_display_my_input,"numeric options");
  require(w.m_password=="secret","original base64 password decoding");
  require(w.m_normalcolour[1]==RGB(0x12,0x34,0x56)&&w.m_boldcolour[2]==RGB(0xab,0xcd,0xef)&&w.m_customtext[15]==RGB(0x10,0x20,0x30)&&w.m_customback[15]==RGB(0x40,0x50,0x60),"original palette import");
  require(w.m_notes=="keep <this>\r\nsecond line","original multiline options");
  require(w.GetTriggerMap().GetCount()==1&&w.GetAliasMap().GetCount()==1,"original automation import");
  CAlias *alias=nullptr;CTrigger *trigger=nullptr;
  require(w.GetAliasMap().Lookup("go",alias)&&w.GetTriggerMap().Lookup("torch",trigger),"original case-insensitive label keys");
  require(mushregexp::regexec(alias->regexp,"go north")&&alias->regexp->GetWildcard(1)=="north","original alias wildcard match");
  require(mushregexp::regexec(trigger->regexp,"You see torch.")&&trigger->regexp->GetWildcard(1)=="torch","original trigger wildcard match");
  CVariable *variable=nullptr;
  require(w.GetVariableMap().Lookup("item",variable)&&variable->strContents=="torch","original variable loading");
  CString expanded=w.FixSendText("go %1 @item %% %N",eSendToWorld,alias->regexp,"lua",false,true,true,false,false,true,"Go");
  require(expanded=="go north torch % Go","original wildcard/variable/name expansion");
  w.onClipboard=[](CString &text,bool){text="clipboard";return true;};
  require(w.FixSendText("%C",eSendToWorld,nullptr,"lua",false,false,true,false,false,true,nullptr)=="clipboard","clipboard platform hook");
  int item=0,start=0,end=0;CString reply;
  w.m_enable_triggers=true;
  require(w.EvaluateTrigger("You see torch.",reply,item,start,end)==trigger&&reply=="get torch","original trigger evaluation/expansion");
  f.Close();
  {std::ofstream out(argv[1]);out<<"<muclient><macros><macro name='F2' type='insert'><send>torch &amp; lantern</send></macro>"
      "<macro name='F3' type='replace'><send>look</send></macro><macro name='F4' type='send_now'><send>north</send></macro></macros>"
      "<keypad><key name='Ctrl+1'><send>southwest</send></key></keypad>"
      "<printing><ansi><normal><style seq='2' bold='y' italic='y'/></normal>"
      "<bold><style seq='3' bold='n' underline='y'/></bold></ansi></printing></muclient>";}
  {CFile extra(argv[1],0);CXMLparser parser;parser.BuildStructure(&extra);load(w,*FindNode(parser.m_xmlRoot,"muclient"));}
  require(w.errors.empty()&&w.m_macros[MAC_F2]=="torch & lantern"&&w.m_macro_type[MAC_F2]==ADD_TO_COMMAND,
          "original macro import and XML decoding");
  require(w.m_macro_type[MAC_F3]==REPLACE_COMMAND&&w.m_macro_type[MAC_F4]==SEND_NOW,
          "all original macro types");
  require(w.m_keypad[eCtrl_Keypad_1]=="southwest","original keypad import");
  require(w.m_nNormalPrintStyle[1]==(FONT_BOLD|FONT_ITALIC)&&w.m_nBoldPrintStyle[2]==FONT_UNDERLINE,
          "original printing mask import");
  CArchive saved;w.Save_General_XML(saved);w.Save_Triggers_XML(saved);w.Save_Aliases_XML(saved);w.Save_Variables_XML(saved);w.Save_Colours_XML(saved);
  w.Save_Macros_XML(saved);w.Save_Keypad_XML(saved);w.Save_Printing_XML(saved);
  require(saved.str().find("password_base64=\"y\"")!=std::string::npos,"original password serialization");
  {CFile output(argv[1],CFile::modeCreate|CFile::modeReadWrite);CArchive disk(&output,CArchive::store);
   disk.WriteString("<muclient>");disk.WriteString(saved.str().c_str());disk.WriteString("</muclient>");disk.Flush();output.Close();}
  CFile f2(argv[1],0);CArchive input(&f2,CArchive::load);
  require(input.GetFile()==&f2&&IsArchiveXML(input),"original XML archive detection and file association");
  CXMLparser p2;p2.BuildStructure(input.GetFile());WorldOptions roundtrip;
  load(roundtrip,*FindNode(p2.m_xmlRoot,"muclient"));
  require(roundtrip.m_normalcolour[1]==w.m_normalcolour[1]&&roundtrip.m_boldcolour[2]==w.m_boldcolour[2]&&roundtrip.m_customtext[15]==w.m_customtext[15]&&roundtrip.m_customback[15]==w.m_customback[15]&&roundtrip.m_strCustomColourName[15]==w.m_strCustomColourName[15],"original palette roundtrip");
  require(roundtrip.errors.empty(),"roundtrip errors");
  for(unsigned i=0;i<MACRO_COUNT;++i)require(roundtrip.m_macros[i]==w.m_macros[i]&&roundtrip.m_macro_type[i]==w.m_macro_type[i],"all macro values/types roundtrip");
  for(unsigned i=0;i<eKeypad_Max_Items;++i)require(roundtrip.m_keypad[i]==w.m_keypad[i],"all keypad values roundtrip");
  for(unsigned i=0;i<8;++i)require(roundtrip.m_nNormalPrintStyle[i]==w.m_nNormalPrintStyle[i]&&roundtrip.m_nBoldPrintStyle[i]==w.m_nBoldPrintStyle[i],"all printing masks roundtrip");
  require(roundtrip.m_server==w.m_server&&roundtrip.m_port==w.m_port&&roundtrip.m_notes==w.m_notes&&roundtrip.m_password==w.m_password,"upstream save/load roundtrip");
  require(roundtrip.m_strWorldID.GetLength()==24&&roundtrip.m_strWorldID!=w.m_strWorldID,"original duplicate world ID handling");
  CAlias *alias2=nullptr;CTrigger *trigger2=nullptr;
  require(roundtrip.GetAliasMap().Lookup("go",alias2)&&roundtrip.GetTriggerMap().Lookup("torch",trigger2),"roundtrip original automation labels");
  require(*alias==*alias2&&*trigger==*trigger2,"original automation fields roundtrip");
  CVariable *variable2=nullptr;require(roundtrip.GetVariableMap().Lookup("item",variable2)&&variable2->strContents=="torch","original variable roundtrip");
  bool writeRejected=false;
  try{CArchive readOnlyFile(&f2,CArchive::store);readOnlyFile.WriteString("must not write");}
  catch(CFileException *e){e->Delete();writeRejected=true;}
  require(writeRejected,"native archive write errors retain file-exception contract");
  const std::string document="<muclient><variables/></muclient>";
  std::string wide("\xff\xfe",2);for(char c:document){wide+=c;wide+='\0';}
  for(const std::string &text:{document,std::string("\xef\xbb\xbf")+document,wide}){
   CFile file(argv[1],CFile::modeCreate|CFile::modeReadWrite);file.Write(text.data(),text.size());file.Flush();file.SeekToBegin();
   CArchive archive(&file,CArchive::load);require(IsArchiveXML(archive),"original archive detection for ASCII UTF-8 and UTF-16LE");
   CXMLparser parser;parser.BuildStructure(archive.GetFile());require(FindNode(parser.m_xmlRoot,"muclient")!=nullptr,"archive detection resets file position");
  }
  unlink(argv[1]);puts("Original MUSHclient world/alias/trigger load-save regression passed");return 0;
 }catch(CException *e){fprintf(stderr,"World regression: %s\n",e->what());e->Delete();return 1;}
 catch(const std::exception &e){fprintf(stderr,"World regression: %s\n",e.what());return 1;}
}
