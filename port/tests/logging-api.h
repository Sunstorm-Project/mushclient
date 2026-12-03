// Original log API, formatter and paragraph/command logging behavior.
#pragma once
static void testLoggingApi(){
 std::string path="/tmp/mush-log-api-"+std::to_string(long(getpid()))+".log";
 struct Cleanup{std::string path;~Cleanup(){unlink(path.c_str());}}cleanup{path};
 auto content=[&]{std::ifstream file(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(file),{});};
 WorldOptions doc;BindLuaCallbacks(doc);doc.m_mush_name="Test & World";doc.m_name="Player%name";
 require(doc.FormatTime(CTime::GetCurrentTime(),"%N|%P|%%",false)=="Test & World|Player%name|%","original log format substitutions preserve literal percent");
 require(doc.FormatTime(CTime::GetCurrentTime(),"%N",true)=="Test &amp; World","HTML log substitutions escape world name");
 require(doc.CloseLog()==eLogFileNotOpen&&doc.FlushLog()==eLogFileNotOpen&&doc.WriteLog("closed")==eLogFileNotOpen,"closed log errors");
 std::string error;doc.onScriptError=[&](const CString &text){error=text.str();};
 doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
 require(!doc.m_ScriptEngine->CreateScriptEngine(),"logging API Lua engine");
 lua_pushstring(static_cast<CScriptEngine*>(doc.m_ScriptEngine)->L,path.c_str());lua_setglobal(static_cast<CScriptEngine*>(doc.m_ScriptEngine)->L,"logging_path");
 auto run=[&](const char *code){if(doc.m_ScriptEngine->Parse(code,"Original logging API regression"))throw std::runtime_error(error);};
 run("assert(not IsLogOpen());assert(OpenLog(logging_path,false)==0 and IsLogOpen());assert(OpenLog(logging_path,false)==error_code.eLogFileAlreadyOpen);assert(WriteLog('first')==0 and FlushLog()==0)");
 require(content()=="first\n","Lua log write and flush persist text");
 doc.m_strLogFilePostamble="end %N%nnext";run("assert(CloseLog()==0 and not IsLogOpen())");
 require(content()=="first\nend Test & World\nnext\n","original close postamble and newline substitutions");
 doc.m_strLogFilePostamble="";doc.m_strAutoLogFileName=path.c_str();
 run("assert(OpenLog('',true)==0 and WriteLog('second')==0 and CloseLog()==0)");
 require(content().find("next\nsecond\n")!=std::string::npos,"automatic filename and append mode");
 require(CTime(2020,1,5,3,4,0).Format("%#I:%M %%#I")=="3:04 %#I","automatic log uses unpadded hour and preserves literal percent");
 doc.m_strLogFilePreamble="begin%n%N";doc.m_bLogHTML=true;
 doc.StartAutomaticLog();require(doc.IsLogOpen() && doc.CloseLog()==eOK,"automatic session log lifecycle");
 auto automatic=content();
 require(automatic.find("second\nbegin\nTest &amp; World\n<br>\nTest &amp; World - ")!=std::string::npos &&
         automatic.find("<br><br>")!=std::string::npos,"automatic log appends HTML session header");
 require(doc.OpenLog(path.c_str(),false)==eOK,"command log open");
 doc.m_log_input=true;doc.m_bLogHTML=true;doc.m_bLogInColour=false;
 doc.m_strLogLinePreambleInput="[";doc.m_strLogLinePostambleInput="]";
 doc.LogCommand("<north>\r\n");doc.CloseLog();
 require(content()=="[&lt;north&gt;]\n","original input HTML escaping and line wrappers");
 auto paragraph=[&](const char *text,bool note){
  size_t size=std::strlen(text);auto line=std::make_unique<CLine>(0,size+1,0,WHITE,BLACK,false);
  std::memcpy(line->text,text,size);line->len=size;line->styleList.GetTail()->iLength=size;line->hard_return=true;
  line->flags=note?COMMENT:0;CLineList lines;lines.AddTail(line.get());
  if(note)doc.LogNoteParagraph(lines);else{auto result=doc.BeginParagraph(lines);doc.FinishParagraph(*result);}
 };
 doc.m_bLogHTML=false;doc.m_strLogLinePreambleOutput="O:";doc.m_strLogLinePostambleOutput="!";
 require(doc.OpenLog(path.c_str(),false)==eOK,"output log open");
 paragraph("You see torch.",false);doc.CloseLog();
 require(content()=="O:You see torch.!\n","original processed-output logging");
 run("assert(AddTrigger('hidden','secret','',trigger_flag.Enabled,-1,0,'')==0 and SetTriggerOption('hidden','omit_from_log','y')==0)");
 require(doc.OpenLog(path.c_str(),false)==eOK,"omission log open");paragraph("secret",false);doc.CloseLog();
 require(content().empty(),"trigger omission suppresses logging");
 doc.m_bLogHTML=true;doc.m_bLogNotes=true;doc.m_strLogLinePreambleNotes="N:";doc.m_strLogLinePostambleNotes="?";
 require(doc.OpenLog(path.c_str(),false)==eOK,"notes log open");paragraph("<note>",true);doc.CloseLog();
 require(content()=="N:&lt;note&gt;?\n","original note logging and escaping");
 CLineList history;std::vector<std::unique_ptr<CLine>> owned;
 auto addHistory=[&](const char *text,int flags,bool hard){
  size_t size=std::strlen(text);auto line=std::make_unique<CLine>(0,size+1,0,WHITE,BLACK,false);
  std::memcpy(line->text,text,size);line->len=size;line->styleList.GetTail()->iLength=size;
  line->hard_return=hard;line->flags=flags;history.AddTail(line.get());owned.push_back(std::move(line));
 };
 addHistory("hidden",0,true);addHistory("wrap",LOG_LINE,false);addHistory("ped",LOG_LINE,true);
 addHistory("secret input",USER_INPUT,true);addHistory("last",COMMENT,true);addHistory("",0,false);
 doc.m_log_input=false;doc.m_bLogHTML=false;
 require(doc.OpenLog(path.c_str(),false)==eOK,"retrospective open");
 doc.WriteSessionHeader(history,history.GetCount(),false,false,"begin%n%N");
 require(content()=="begin\nTest & World\nO:wrapped!\nN:last?\n","retrospective hard wraps, preambles and input/trigger omission");
 doc.CloseLog();
 require(doc.OpenLog(path.c_str(),false)==eOK,"retrospective suffix open");
 doc.WriteSessionHeader(history,1,false,false,"");
 require(content()=="N:last?\n","retrospective count starts before unfinished tail");doc.CloseLog();
 doc.m_bLogRaw=true;require(doc.OpenLog(path.c_str(),false)==eOK,"raw log open");
 doc.LogCommand("not raw");paragraph("not raw",false);paragraph("not raw",true);
 const char raw[]={'x',0,char(255),'y'};doc.WriteToLog(raw,sizeof raw);doc.CloseLog();
 require(content()==std::string(raw,sizeof raw),"raw logging preserves binary and suppresses formatted paths");
}
