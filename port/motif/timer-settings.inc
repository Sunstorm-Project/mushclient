string editTimer(Widget owner,const string &key){
    using namespace mushworld;
    CTimer defaults;defaults.bEnabled=true;defaults.iSendTo=world->m_iDefaultTimerSendTo;
    CTimer *item=&defaults;
    if(!key.empty()&&!world->m_TimerMap.Lookup(key.c_str(),item))return "";
    if(item->bIncluded||item->bExecutingScript){message(owner,"This timer is included or executing and cannot be edited.");return key;}
    auto version=key.empty()?0:item->nUpdateNumber;
    const char *title=key.empty()?"Add Timer":"Change Timer";
    Widget d=mapDialog(owner,"editTimer",title);
    Widget cols=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,d,XmNorientation,XmHORIZONTAL,NULL);
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,cols,NULL);
    Widget schedule=XtVaCreateManagedWidget("schedule",xmRowColumnWidgetClass,cols,NULL);
    Widget name=mapField(fields,"name","Label",item->strLabel.str());
    Widget group=mapField(fields,"group","Group",item->strGroup.str());
    CString original=item->strContents,shown=original;shown.Replace("\r\n","\n");
    Widget send=mapField(fields,"send","Send",shown.str(),4);
    XtVaSetValues(send,XmNmaxLength,32000,NULL);
    Widget script=mapField(fields,"script","Script",item->strProcedure.str());
    Widget variable=mapField(fields,"variable","Variable",item->strVariable.str());
    std::vector<Widget> choices;
    Widget dest=sendDestination(fields,item->iSendTo,choices);
    Widget mode=XmCreateRadioBox(schedule,const_cast<char*>("mode"),nullptr,0);
    Widget every=mapToggle(mode,"every","Every",item->iType==CTimer::eInterval);
    mapToggle(mode,"at","At time",item->iType==CTimer::eAtTime);XtManageChild(mode);
    struct TimeFields {Widget row,hour,minute,second;};
    auto clockFields=[&](const char *id,const char *caption,int h,int m,double sec){
        Widget row=XtVaCreateManagedWidget(id,xmRowColumnWidgetClass,schedule,XmNorientation,XmHORIZONTAL,NULL);
        setLabel(XtVaCreateManagedWidget("caption",xmLabelWidgetClass,row,NULL),caption);
        auto field=[&](const char *name,const string &value,int width){
            Widget w=XtVaCreateManagedWidget(name,xmTextWidgetClass,row,XmNcolumns,width,NULL);setText(w,value);return w;
        };
        char seconds[32];snprintf(seconds,sizeof seconds,"%.15g",sec);
        return TimeFields{row,field("hour",std::to_string(h),2),field("minute",std::to_string(m),2),field("second",seconds,8)};
    };
    setLabel(XtVaCreateManagedWidget("units",xmLabelWidgetClass,schedule,NULL),"Hours   Minutes   Seconds");
    auto interval=clockFields("interval","Interval",item->iEveryHour,item->iEveryMinute,item->fEverySecond);
    auto offset=clockFields("offset","Offset",item->iOffsetHour,item->iOffsetMinute,item->fOffsetSecond);
    auto at=clockFields("atTime","At time",item->iAtHour,item->iAtMinute,item->fAtSecond);
    std::function<void()> modeChanged=[&]{
        bool periodic=XmToggleButtonGetState(every);
        XtSetSensitive(interval.row,periodic);XtSetSensitive(offset.row,periodic);XtSetSensitive(at.row,!periodic);
    };
    XtAddCallback(every,XmNvalueChangedCallback,[](Widget,XtPointer p,XtPointer){(*static_cast<std::function<void()>*>(p))();},&modeChanged);
    modeChanged();
    Widget enabled=mapToggle(schedule,"enabled","Enabled",item->bEnabled);
    Widget once=mapToggle(schedule,"once","One shot",item->bOneShot);
    Widget closed=mapToggle(schedule,"closed","Active when disconnected",item->bActiveWhenClosed);
    Widget temporary=mapToggle(schedule,"temporary","Temporary",item->bTemporary);
    Widget omitOutput=mapToggle(schedule,"omitOutput","Omit from output",item->bOmitFromOutput);
    Widget omitLog=mapToggle(schedule,"omitLog","Omit from log",item->bOmitFromLog);
    styleDialog(d,title);string result=key;
    auto trimmed=[&](Widget w){CString s=mapValue(w);s.TrimLeft();s.TrimRight();return s;};
    auto readTime=[&](const TimeFields &t,int &h,int &m,double &sec){
        CString hours=trimmed(t.hour),minutes=trimmed(t.minute),seconds=trimmed(t.second);
        char *end=nullptr;
        long hh=strtol(hours,&end,10);if(hours.IsEmpty()||*end||hh<0||hh>23)return false;
        long mm=strtol(minutes,&end,10);if(minutes.IsEmpty()||*end||mm<0||mm>59)return false;
        sec=strtod(seconds,&end);if(seconds.IsEmpty()||*end||!(sec>=0&&sec<=59.99999))return false;
        h=hh;m=mm;return true;
    };
    while(dialogAccepted(d)){
        if(!key.empty()&&(!world->m_TimerMap.Lookup(key.c_str(),item)||item->nUpdateNumber!=version||item->bIncluded||item->bExecutingScript)){
            message(owner,"This timer changed while it was being edited. Reopen it to see its current value.");break;
        }
        CTimer draft;
        if(!readTime(interval,draft.iEveryHour,draft.iEveryMinute,draft.fEverySecond)||
           !readTime(offset,draft.iOffsetHour,draft.iOffsetMinute,draft.fOffsetSecond)||
           !readTime(at,draft.iAtHour,draft.iAtMinute,draft.fAtSecond)){
            message(d,"Enter hours from 0 to 23, minutes from 0 to 59 and seconds from 0 to 59.99999.");continue;
        }
        draft.iType=XmToggleButtonGetState(every)?CTimer::eInterval:CTimer::eAtTime;
        double period=draft.iEveryHour*3600+draft.iEveryMinute*60+draft.fEverySecond;
        double delay=draft.iOffsetHour*3600+draft.iOffsetMinute*60+draft.fOffsetSecond;
        if(draft.iType==CTimer::eInterval&&period<=delay){message(d,"The interval must be greater than zero and longer than the offset.");continue;}
        draft.strLabel=trimmed(name);draft.strProcedure=trimmed(script);
        draft.strGroup=trimmed(group);draft.strVariable=trimmed(variable);
        Widget choice=nullptr;XtVaGetValues(dest,XmNmenuHistory,&choice,NULL);
        draft.iSendTo=std::find(choices.begin(),choices.end(),choice)-choices.begin();
        if(draft.iSendTo>=choices.size()||(!draft.strLabel.IsEmpty()&&CheckLabel(draft.strLabel))||
           (!draft.strProcedure.IsEmpty()&&CheckLabel(draft.strProcedure,true))||
           (!draft.strVariable.IsEmpty()&&CheckLabel(draft.strVariable))||(draft.iSendTo==eSendToVariable&&draft.strVariable.IsEmpty())){
            message(d,"Check the destination, label, variable and script names.");continue;
        }
        draft.strContents=mapValue(send);
        if(draft.strContents==shown)draft.strContents=original;
        else{draft.strContents.Replace("\r\n","\n");draft.strContents.Replace("\n","\r\n");}
        if(draft.strContents.IsEmpty()&&draft.strProcedure.IsEmpty()){message(d,"Enter send text or a script subroutine.");continue;}
        if(draft.iSendTo==eSendToSpeedwalk){
            CString walk=world->DoEvaluateSpeedwalk(draft.strContents);
            if(!walk.IsEmpty()&&walk[0]=='*'){message(d,walk.Mid(1).str());continue;}
        }
        draft.bEnabled=XmToggleButtonGetState(enabled);draft.bOneShot=XmToggleButtonGetState(once);
        draft.bActiveWhenClosed=XmToggleButtonGetState(closed);draft.bTemporary=XmToggleButtonGetState(temporary);
        draft.bOmitFromLog=XmToggleButtonGetState(omitLog);draft.bOmitFromOutput=XmToggleButtonGetState(omitOutput);
        draft.iUserOption=item->iUserOption;
        if(!key.empty()&&draft==*item&&draft.bTemporary==item->bTemporary)break;
        CString lookup=draft.strLabel;lookup.MakeLower();
        if(lookup.IsEmpty()){
            if(!key.empty()&&item->strLabel.IsEmpty())lookup=key.c_str();
            else lookup.Format("*timer%s",(LPCTSTR)App.GetUniqueString());
        }
        CTimer *other=nullptr;
        if(world->m_TimerMap.Lookup(lookup,other)&&item!=other){message(d,"This timer label is already in use.");continue;}
        CString warning;
        if(!draft.strProcedure.IsEmpty()&&world->GetScriptEngine())
            draft.dispid=world->GetProcedureDispid(draft.strProcedure,"Timer",draft.strLabel,warning);
        if(key.empty()){
            item=new CTimer;item->nCreateSequence=CTimer::GetNextTimerSequence();
        }
        if(lookup.str()!=key){
            world->m_TimerMap.SetAt(lookup,item);
            if(!key.empty())world->m_TimerMap.RemoveKey(key.c_str());
        }
        item->iType=draft.iType;item->iSendTo=draft.iSendTo;
        item->iEveryHour=draft.iEveryHour;item->iEveryMinute=draft.iEveryMinute;item->fEverySecond=draft.fEverySecond;
        item->iOffsetHour=draft.iOffsetHour;item->iOffsetMinute=draft.iOffsetMinute;item->fOffsetSecond=draft.fOffsetSecond;
        item->iAtHour=draft.iAtHour;item->iAtMinute=draft.iAtMinute;item->fAtSecond=draft.fAtSecond;
        item->strLabel=draft.strLabel;item->strGroup=draft.strGroup;item->strVariable=draft.strVariable;
        item->strContents=draft.strContents;item->strProcedure=draft.strProcedure;item->dispid=draft.dispid;
        item->bEnabled=draft.bEnabled;item->bOneShot=draft.bOneShot;item->bTemporary=draft.bTemporary;
        item->bActiveWhenClosed=draft.bActiveWhenClosed;item->bOmitFromLog=draft.bOmitFromLog;item->bOmitFromOutput=draft.bOmitFromOutput;
        item->nUpdateNumber=App.GetUniqueNumber();world->ResetOneTimer(item);world->SortTimers();
        if(!item->bTemporary)world->SetModifiedFlag();
        result=lookup.str();if(!warning.IsEmpty())message(owner,warning.str());break;
    }
    XtDestroyWidget(d);return result;
}

static void timerFilterInfo(lua_State *L,mushworld::CTimer *t){
    using namespace mushworld;
    FilterInfo info{L};bool at=t->iType==CTimer::eAtTime;
    info.flag("active_closed",t->bActiveWhenClosed);info.flag("at_time",at);info.flag("enabled",t->bEnabled);
    info.text("group",t->strGroup.str());info.text("name",t->strLabel.str());
    info.number("hour",at?t->iAtHour:t->iEveryHour);info.number("minute",at?t->iAtMinute:t->iEveryMinute);
    info.number("second",at?t->fAtSecond:t->fEverySecond);
    info.number("offset_hour",t->iOffsetHour);info.number("offset_minute",t->iOffsetMinute);info.number("offset_second",t->fOffsetSecond);
    info.flag("omit_from_log",t->bOmitFromLog);info.flag("omit_from_output",t->bOmitFromOutput);info.flag("one_shot",t->bOneShot);
    info.text("script",t->strProcedure.str());info.text("send",t->strContents.str());info.number("send_to",t->iSendTo);
    info.flag("temporary",t->bTemporary);info.number("user",t->iUserOption);info.text("variable",t->strVariable.str());
    info.number("invocation_count",t->nInvocationCount);info.number("times_fired",t->nMatched);
    info.flag("included",t->bIncluded);info.flag("script_valid",t->dispid!=DISPID_UNKNOWN);
    auto date=[&](const char *field,const CmcDateTime &value){
        if(!value.GetTime()||value.GetStatus()!=CmcDateTime::valid)return;
        struct tm tm{};tm.tm_year=value.GetYear()-1900;tm.tm_mon=value.GetMonth()-1;tm.tm_mday=value.GetDay();
        tm.tm_hour=value.GetHour();tm.tm_min=value.GetMinute();tm.tm_sec=value.GetSecond();
        tm.tm_yday=value.GetDayOfYear()-1;tm.tm_wday=value.GetDayOfWeek()-1;tm.tm_isdst=-1;
        char stamp[128];if(strftime(stamp,sizeof stamp,"%x %X",&tm))info.text(field,stamp);
    };
    date("when_fired",t->tWhenFired);date("fire_time",t->tFireTime);
}

bool usesDefaultTimers() const{return world&&world->m_bUseDefaultTimers&&!defaultTimersFile.empty();}

void timerSettings(){
    using namespace mushworld;
    if(!world)return;
    Widget d=mapDialog(shell,"timers","Timers");
    XtUnmanageChild(XmSelectionBoxGetChild(d,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(d,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("controls",xmRowColumnWidgetClass,d,NULL);
    Widget enable=mapToggle(box,"enableTimers","Enable timers",world->m_bEnableTimers);
    Widget defaults=mapToggle(box,"useDefaultTimers","Override with default timers",world->m_bUseDefaultTimers);
    XtSetSensitive(defaults,!defaultTimersFile.empty());
    Widget list=XmCreateScrolledList(box,const_cast<char*>("timerList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);XtManageChild(list);
    Widget filterRow=XtVaCreateManagedWidget("filterControls",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget filter=mapToggle(filterRow,"filter","Filter",false);
    Widget summary=XtVaCreateManagedWidget("summary",xmLabelWidgetClass,filterRow,NULL);
    std::vector<string> keys;std::function<void()> sensitivity;
    auto refresh=[&](const string &select){
        XmListDeleteAllItems(list);
        size_t hidden=filterList(keys,world->m_TimerMap,filter,world->m_strTimersFilter,"Timer filter",timerFilterInfo);
        auto now=CmcDateTime::GetTimeNow();
        for(size_t i=0;i<keys.size();++i){
            CTimer *item=nullptr;world->m_TimerMap.Lookup(keys[i].c_str(),item);
            bool at=item->iType==CTimer::eAtTime;
            char when[64];snprintf(when,sizeof when,"%s %02d:%02d:%05.2f",at?"At":"Every",at?item->iAtHour:item->iEveryHour,
                at?item->iAtMinute:item->iEveryMinute,at?item->fAtSecond:item->fEverySecond);
            string schedule=when;
            if(!at&&(item->iOffsetHour||item->iOffsetMinute||item->fOffsetSecond)){
                snprintf(when,sizeof when," offset %02d:%02d:%05.2f",item->iOffsetHour,item->iOffsetMinute,item->fOffsetSecond);
                schedule+=when;
            }
            double remaining=(item->tFireTime-now).GetTotalSeconds();
            string next="-";
            if(remaining>=0){
                double unit=remaining>=86400?86400:remaining>=3600?3600:remaining>=60?60:1;
                next=std::to_string(long(remaining/unit))+(unit==86400?" d":unit==3600?" h":unit==60?" m":" s");
            }
            CString contents=item->strContents;contents.Replace("\r\n","\n");contents.Replace("\n","\\n");
            string row=schedule+"    "+contents.str()+"    "+item->strLabel.str()+"    "+item->strGroup.str()+"    "+next;
            XmString str=label(encoding(row,"UTF-8",nl_langinfo(CODESET)));
            XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(keys[i]==select)XmListSelectPos(list,i+1,False);
        }
        listFilterSummary(summary,keys.size(),hidden);
        if(sensitivity)sensitivity();
    };
    auto selection=[&](){
        int *positions=nullptr,count=0;std::vector<string> result;
        if(XmListGetSelectedPos(list,&positions,&count)){
            for(int i=0;i<count;++i)if(positions[i]>0&&size_t(positions[i])<=keys.size())result.push_back(keys[positions[i]-1]);
            XtFree(reinterpret_cast<char*>(positions));
        }
        return result;
    };
    auto selected=[&](){auto items=selection();return items.size()==1?items.front():string();};
    auto invoke=[](Widget,XtPointer p,XtPointer){(*static_cast<std::function<void()>*>(p))();};
    std::function<void()> reload=[&]{refresh(selected());};
    XtAddCallback(filter,XmNvalueChangedCallback,invoke,&reload);
    mapButton(filterRow,"editFilter","Edit filter...",[&]{
        if(editListFilter(d,"timerFilter","Edit timer filter",world->m_strTimersFilter))reload();
    });
    Widget query=mapField(box,"findText","Find in timers","");
    mapButton(box,"findNext","Find Next",[&]{
        CString needle=mapValue(query);needle.MakeLower();if(needle.IsEmpty())return;
        auto last=std::find(keys.begin(),keys.end(),selected());
        size_t start=last==keys.end()?0:size_t(last-keys.begin()+1);
        for(size_t n=0;n<keys.size();++n){
            size_t i=(start+n)%keys.size();CTimer *item=nullptr;
            if(!world->m_TimerMap.Lookup(keys[i].c_str(),item))continue;
            CString text=item->strContents+"\t"+item->strLabel+"\t"+item->strGroup+"\t"+item->strProcedure;text.MakeLower();
            if(text.Find(needle)>=0){XmListSelectPos(list,i+1,True);XmListSetPos(list,i+1);return;}
        }
        message(d,"No matching timer.");
    });
    std::function<void()> change=[&]{string key=selected();if(!usesDefaultTimers()&&!key.empty())refresh(editTimer(d,key));};
    std::function<void()> toggle=[&]{world->m_bEnableTimers=XmToggleButtonGetState(enable);world->SetModifiedFlag();};
    XtAddCallback(enable,XmNvalueChangedCallback,invoke,&toggle);XtAddCallback(list,XmNdefaultActionCallback,invoke,&change);
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget add=mapButton(row,"add","Add...",[&]{refresh(editTimer(d,""));});
    Widget edit=mapButton(row,"change","Change...",change);
    Widget remove=mapButton(row,"delete","Delete",[&]{
        std::map<string,long long> versions;CTimer *item=nullptr;
        for(const auto &key:selection()){
            if(!world->m_TimerMap.Lookup(key.c_str(),item))continue;
            if(item->bExecutingScript||item->bIncluded){message(d,"An included or executing timer cannot be deleted.");return;}
            versions[key]=item->nUpdateNumber;
        }
        if(versions.empty())return;
        string prompt=versions.size()==1?"Delete timer "+versions.begin()->first+"?":"Delete "+std::to_string(versions.size())+" selected timers?";
        if(confirmItemRemoval&&!confirmQuestion(prompt.c_str(),true))return;
        for(const auto &entry:versions)
            if(world->m_TimerMap.Lookup(entry.first.c_str(),item)&&item->nUpdateNumber==entry.second&&!item->bIncluded)world->DeleteTimer(entry.first.c_str());
        refresh("");
    });
    Widget copy=mapButton(row,"copy","Copy",[&]{
        auto items=selection();if(items.empty())return;
        CArchive out;world->Save_Header_XML(out,"timers",false);
        for(const auto &key:items){
            CTimer *item=nullptr;if(world->m_TimerMap.Lookup(key.c_str(),item))world->Save_One_Timer_XML(out,item);
        }
        world->Save_Footer_XML(out,"timers");
        if(!writeClipboard(out.str().c_str(),world->m_bUTF_8))message(d,"Cannot copy timers to the clipboard.");
    });
    mapButton(row,"paste","Paste",[&]{
        CString xml;if(!clipboard(xml,world->m_bUTF_8))return;
        CMemFile bytes(xml,xml.GetLength());CArchive in(&bytes,CArchive::load);
        try{if(importWorldSet(XML_TIMERS,in,false,true))refresh("");}
        catch(CException *e){message(d,e->what());e->Delete();}
    });
    Widget load=mapButton(row,"load","Load...",[&]{itemSetFile(d,XML_TIMERS,false);refresh("");});
    Widget save=mapButton(row,"save","Save...",[&]{itemSetFile(d,XML_TIMERS,true);});
    mapButton(row,"reset","Reset timers",[&]{world->ResetAllTimers(world->m_TimerMap);refresh(selected());});
    sensitivity=[&]{
        bool local=!usesDefaultTimers();size_t count=selection().size();
        XtSetSensitive(add,local);XtSetSensitive(load,local);XtSetSensitive(edit,local&&count==1);
        XtSetSensitive(remove,local&&count>0);XtSetSensitive(copy,local&&count>0);XtSetSensitive(save,!world->m_TimerMap.IsEmpty());
    };
    std::function<void()> selectDefaults=[&]{
        bool use=XmToggleButtonGetState(defaults);
        if(use&&!world->m_TimerMap.IsEmpty()&&!confirmQuestion("Replace this world's timers with the default set next time you open it?",true)){
            XmToggleButtonSetState(defaults,False,False);return;
        }
        world->m_bUseDefaultTimers=use;world->SetModifiedFlag();sensitivity();
    };
    XtAddCallback(defaults,XmNvalueChangedCallback,invoke,&selectDefaults);
    XtAddCallback(list,XmNextendedSelectionCallback,invoke,&sensitivity);
    refresh("");styleDialog(d,"Timers");dialogAccepted(d);XtDestroyWidget(d);
}
