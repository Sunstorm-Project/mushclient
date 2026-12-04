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

void timerSettings(){
    using namespace mushworld;
    if(!world)return;
    Widget d=mapDialog(shell,"timers","Timers");
    XtUnmanageChild(XmSelectionBoxGetChild(d,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(d,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("controls",xmRowColumnWidgetClass,d,NULL);
    Widget enable=mapToggle(box,"enableTimers","Enable timers",world->m_bEnableTimers);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("timerList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmBROWSE_SELECT,NULL);XtManageChild(list);
    std::vector<string> keys;std::function<void()> sensitivity;
    auto refresh=[&](const string &select){
        keys.clear();XmListDeleteAllItems(list);CTimer *item=nullptr;CString key;
        for(POSITION pos=world->m_TimerMap.GetStartPosition();pos;){
            world->m_TimerMap.GetNextAssoc(pos,key,item);keys.push_back(key.str());
            bool at=item->iType==CTimer::eAtTime;
            char when[64];snprintf(when,sizeof when,"%s %02d:%02d:%09.6f",at?"At":"Every",at?item->iAtHour:item->iEveryHour,
                at?item->iAtMinute:item->iEveryMinute,at?item->fAtSecond:item->fEverySecond);
            XmString str=label(encoding(string(when)+"    "+item->strLabel.str()+"    "+item->strGroup.str(),"UTF-8",nl_langinfo(CODESET)));
            XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(key.str()==select)XmListSelectPos(list,keys.size(),False);
        }
        if(sensitivity)sensitivity();
    };
    auto selected=[&](){
        int *pos=nullptr,n=0;string key;
        if(XmListGetSelectedPos(list,&pos,&n)){if(n&&*pos>0&&size_t(*pos)<=keys.size())key=keys[*pos-1];XtFree(reinterpret_cast<char*>(pos));}
        return key;
    };
    auto invoke=[](Widget,XtPointer p,XtPointer){(*static_cast<std::function<void()>*>(p))();};
    std::function<void()> change=[&]{string key=selected();if(!key.empty())refresh(editTimer(d,key));};
    std::function<void()> toggle=[&]{world->m_bEnableTimers=XmToggleButtonGetState(enable);world->SetModifiedFlag();};
    XtAddCallback(enable,XmNvalueChangedCallback,invoke,&toggle);XtAddCallback(list,XmNdefaultActionCallback,invoke,&change);
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(row,"add","Add...",[&]{refresh(editTimer(d,""));});
    Widget edit=mapButton(row,"change","Change...",change);
    Widget remove=mapButton(row,"delete","Delete",[&]{
        string key=selected();CTimer *item=nullptr;
        if(!world->m_TimerMap.Lookup(key.c_str(),item))return;
        if(item->bExecutingScript||item->bIncluded){message(d,"This timer is included or executing and cannot be deleted.");return;}
        auto version=item->nUpdateNumber;
        if(confirmItemRemoval&&!confirmQuestion(("Delete timer "+key+"?").c_str(),true))return;
        if(world->m_TimerMap.Lookup(key.c_str(),item)&&item->nUpdateNumber==version&&!item->bIncluded)world->DeleteTimer(key.c_str());
        refresh("");
    });
    mapButton(row,"reset","Reset timers",[&]{world->ResetAllTimers(world->m_TimerMap);refresh(selected());});
    sensitivity=[&]{bool has=!selected().empty();XtSetSensitive(edit,has);XtSetSensitive(remove,has);};
    XtAddCallback(list,XmNbrowseSelectionCallback,invoke,&sensitivity);
    refresh("");styleDialog(d,"Timers");dialogAccepted(d);XtDestroyWidget(d);
}
