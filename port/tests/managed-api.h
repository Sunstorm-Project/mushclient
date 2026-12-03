// Original Lua management APIs exercised through paragraph and timer dispatch.
#pragma once
static void testManagedApi(){
    WorldOptions doc;BindLuaCallbacks(doc);std::string error,wire,notes;
    doc.onScriptError=[&](const CString &text){error=text.str();};
    doc.onPacket=[&](const std::string &text){wire+=text;};
    doc.onDisplay=[&](const std::string &text,int){notes+=text;};
    doc.m_iConnectPhase=eConnectConnectedToMud;doc.m_pSocket=&doc;doc.m_display_my_input=false;
    doc.m_nativeScriptOwner.reset(new CScriptEngine(doc));doc.m_ScriptEngine=doc.m_nativeScriptOwner.get();
    require(!doc.m_ScriptEngine->CreateScriptEngine(),"managed API engine");
    int scriptNumber=0;
    auto run=[&](const char *code){++scriptNumber;if(doc.m_ScriptEngine->Parse(code,"Original trigger/timer API regression"))
        throw std::runtime_error("Managed API script "+std::to_string(scriptNumber)+": "+error);};
    run(R"lua(
local f=trigger_flag
assert(GetTriggerList()==nil and IsTrigger('missing')==error_code.eTriggerNotFound)
assert(AddTrigger('empty','','',f.Enabled,-1,0,'')==error_code.eTriggerCannotBeEmpty)
assert(AddTriggerEx('bad','x','',f.Enabled,-1,0,'','',0,10001)==error_code.eTriggerSequenceOutOfRange)
assert(AddTriggerEx('bad','x','',f.Enabled,-1,0,'','',99,100)==error_code.eTriggerSendToInvalid)
assert(AddTrigger('capture','^You see (?P<object>.+)\\.$','get %1',f.Enabled+f.RegularExpression,-1,0,'')==0)
assert(AddTrigger('capture','x','',f.Enabled,-1,0,'')==error_code.eTriggerAlreadyExists)
local code,match,send,flags,colour,wildcard,sound,script=GetTrigger(' CAPTURE ')
assert(code==0 and send=='get %1' and flags==f.Enabled+f.RegularExpression and colour==-1 and wildcard==0 and sound=='' and script=='')
assert(GetTriggerList()[1]=='capture' and GetTriggerInfo('capture',9)==true)
assert(SetTriggerOption('capture','group','objects')==0 and GetTriggerOption('capture','group')=='objects')
assert(SetTriggerOption('capture','sequence','17')==0 and GetTriggerInfo('capture',16)==17)
assert(SetTriggerOption('capture','match','(')==error_code.eBadRegularExpression)
assert(EnableTrigger('capture',false)==0 and GetTriggerInfo('capture',8)==false)
assert(EnableTriggerGroup('objects',true)==1 and GetTriggerInfo('capture',8)==true)
)lua");
    auto receive=[&](const char *text){size_t n=std::strlen(text);CLine line(0,n+1,0,WHITE,BLACK,false);
        std::memcpy(line.text,text,n);line.len=n;line.styleList.GetTail()->iLength=n;line.hard_return=true;
        CLineList lines;lines.AddTail(&line);auto paragraph=doc.BeginParagraph(lines);doc.FinishParagraph(*paragraph);};
    receive("You see torch.");
    require(wire=="get torch\r\n","API-created trigger reaches original sender");wire.clear();
    run(R"lua(
assert(GetTriggerWildcard('capture','object')=='torch' and GetTriggerInfo('capture',101)=='torch')
assert(GetTriggerInfo('capture',21)==1 and type(GetTriggerInfo('capture',22))=='number')
assert(DeleteTriggerGroup('objects')==1 and DeleteTrigger('capture')==error_code.eTriggerNotFound)
function trigger_callback(name,line,w,styles)
  assert(DeleteTrigger(name)==error_code.eItemInUse and DeleteTemporaryTriggers()==0)
  assert(w[1]=='goblin' and styles[1].text=='hit goblin'); SetVariable('trigger_callback',w[1])
  StopEvaluatingTriggers(true)
end
assert(AddTrigger('callback','hit *','',trigger_flag.Enabled+trigger_flag.Temporary,-1,0,'','trigger_callback')==0)
assert(AddTrigger('once','once','',trigger_flag.Enabled+trigger_flag.OneShot,-1,0,'')==0)
)lua");
    receive("hit goblin");receive("once");
    run(R"lua(
assert(GetVariable('trigger_callback')=='goblin' and GetTriggerInfo('callback',20)==1)
assert(IsTrigger('once')==error_code.eTriggerNotFound and DeleteTemporaryTriggers()==1 and GetTriggerList()==nil)
local f=timer_flag
assert(GetTimerList()==nil and IsTimer('missing')==error_code.eTimerNotFound)
assert(AddTimer('bad',0,0,0,'',f.Enabled)==error_code.eTimeInvalid)
assert(AddTimer('bad',24,0,1,'',f.Enabled)==error_code.eTimeInvalid)
assert(AddTimer('periodic',0,1,2.5,'tick',f.Enabled)==0)
local code,h,m,s,text,flags,script=GetTimer(' PERIODIC ')
assert(code==0 and h==0 and m==1 and s==2.5 and text=='tick' and flags==f.Enabled and script=='')
assert(GetTimerList()[1]=='periodic' and GetTimerInfo('periodic',3)==2.5)
assert(type(GetTimerInfo('periodic',12))=='number' and math.abs(GetTimerInfo('periodic',12)-os.time()-62.5)<3)
assert(GetTimerInfo('periodic',13)>59 and GetTimerInfo('periodic',13)<=63)
assert(SetTimerOption('periodic','second','3.25')==0 and GetTimerOption('periodic','second')==3.25)
assert(SetTimerOption('periodic','group','clock')==0 and EnableTimerGroup('clock',false)==1)
assert(GetTimerInfo('periodic',6)==false and EnableTimer('periodic',true)==0)
assert(ResetTimer('periodic')==0); ResetTimers()
assert(DeleteTimerGroup('clock')==1 and DeleteTimer('periodic')==error_code.eTimerNotFound)
function timer_callback(name)
  assert(DeleteTimer(name)==error_code.eItemInUse and DeleteTimerGroup('protected')==0)
  SetVariable('timer_callback',name)
end
assert(AddTimer('callback',0,0,1,'timer action',f.Enabled+f.OneShot+f.Temporary,'timer_callback')==0)
assert(SetTimerOption('callback','group','protected')==0)
assert(DoAfter(0.01,'wrong')==error_code.eTimeInvalid)
assert(DoAfterSpecial(1,'wrong',99)==error_code.eOptionOutOfRange)
assert(DoAfter(1,'delayed command')==0 and DoAfterNote(1,'delayed note')==0)
assert(DoAfterSpeedWalk(1,'2n')==0)
)lua");
    for(POSITION pos=doc.m_TimerMap.GetStartPosition();pos;){CString name;CTimer *timer;
        doc.m_TimerMap.GetNextAssoc(pos,name,timer);timer->tFireTime=CmcDateTime::GetTimeNow()-CmcDateTimeSpan(0,0,0,2);}
    doc.CheckTimers();
    run("assert(GetVariable('timer_callback')=='callback' and GetTimerList()==nil); assert(AddTimer('temporary',0,0,1,'',timer_flag.Temporary)==0 and DeleteTemporaryTimers()==1)");
    require(wire.find("timer action\r\n")!=std::string::npos&&wire.find("delayed command\r\n")!=std::string::npos&&
        wire.find("north\r\nnorth\r\n")!=std::string::npos&&notes.find("delayed note")!=std::string::npos,
        "original delayed command/note/speedwalk and scripted one-shot dispatch");
    PluginImportContext plugin;doc.m_CurrentPlugin=&plugin;
    run("assert(AddTimer('private',0,0,1,'',timer_flag.Enabled)==0 and AddTrigger('private','x','',trigger_flag.Enabled,-1,0,'')==0)");
    doc.m_CurrentPlugin=nullptr;
    run("assert(IsTimer('private')==error_code.eTimerNotFound and IsTrigger('private')==error_code.eTriggerNotFound)");
    run(R"lua(
assert(AddTimer('switch',1,7,3.5,'',0)==0)
assert(SetTimerOption('switch','at_time','y')==0)
assert(GetTimerInfo('switch',1)==1 and GetTimerInfo('switch',2)==7 and GetTimerInfo('switch',3)==3.5)
assert(SetTimerOption('switch','at_time','n')==0)
assert(GetTimerInfo('switch',1)==1 and GetTimerInfo('switch',2)==7 and GetTimerInfo('switch',3)==3.5)
assert(DeleteTimer('switch')==0)
)lua");
}
