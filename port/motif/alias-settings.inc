Widget sendDestination(Widget options,unsigned initial,std::vector<Widget> &choices){
    using namespace mushworld;
    Widget pane=XmCreatePulldownMenu(options,const_cast<char*>("destinations"),nullptr,0);
    Widget dest=XmCreateOptionMenu(options,const_cast<char*>("sendTo"),nullptr,0);
    const char *destinations[]={"World","Command","Output","Status","Notepad (new)","Notepad (append)","Log file","Notepad (replace)","Command queue","Variable","Execute","Speedwalk","Script","Immediate","Script (after omit)"};
    static_assert(sizeof(destinations)/sizeof(*destinations)==eSendToLast,"send destinations");

    for(const char *caption:destinations){
        Widget choice=XtVaCreateManagedWidget("destination",xmPushButtonWidgetClass,pane,NULL);
        setLabel(choice,caption);choices.push_back(choice);
    }
    XtVaSetValues(dest,XmNsubMenuId,pane,XmNmenuHistory,choices.at(initial<choices.size()?initial:0),NULL);
    setLabel(XmOptionLabelGadget(dest),"Send to");XtManageChild(dest);
    return dest;
}

// Edit a world alias in place so its match history and plugin-wizard selection survive.
string editAlias(Widget owner,const string &key){
    using namespace mushworld;
    CAlias defaults;
    defaults.bIgnoreCase=world->m_bDefaultAliasIgnoreCase;
    defaults.bRegexp=world->m_bDefaultAliasRegexp;
    defaults.bExpandVariables=world->m_bDefaultAliasExpandVariables;
    defaults.bKeepEvaluating=world->m_bDefaultAliasKeepEvaluating;
    defaults.iSequence=world->m_iDefaultAliasSequence;
    defaults.iSendTo=world->m_iDefaultAliasSendTo;
    CAlias *item=&defaults;
    if(!key.empty()&&!world->m_AliasMap.Lookup(key.c_str(),item))return "";
    if(item->bIncluded||item->bExecutingScript){message(owner,"This alias is included or executing and cannot be changed.");return key;}
    auto version=item->nUpdateNumber;
    const char *title=key.empty()?"Add Alias":"Change Alias";
    Widget dialog=mapDialog(owner,"editAlias",title);
    Widget columns=XtVaCreateManagedWidget("columns",xmRowColumnWidgetClass,dialog,XmNorientation,XmHORIZONTAL,NULL);
    Widget fields=XtVaCreateManagedWidget("fields",xmRowColumnWidgetClass,columns,NULL);
    Widget options=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,columns,NULL);
    Widget match=mapField(fields,"match","Alias",item->name.str());
    CString original=item->contents,shown=original;shown.Replace("\r\n","\n");
    Widget send=mapField(fields,"send","Send",shown.str(),4);
    Widget name=mapField(fields,"name","Label",item->strLabel.str());
    Widget script=mapField(fields,"script","Script",item->strProcedure.str());
    Widget group=mapField(fields,"group","Group",item->strGroup.str());
    Widget variable=mapField(fields,"variable","Variable",item->strVariable.str());
    Widget sequence=mapField(options,"sequence","Sequence",std::to_string(item->iSequence));
    XtVaSetValues(sequence,XmNcolumns,8,NULL);
    std::vector<Widget> choices;
    Widget dest=sendDestination(options,item->iSendTo,choices);
    std::vector<std::function<bool(CAlias &,bool)>> flags;
    auto toggle=[&](const char *id,const char *caption,auto member){
        Widget w=mapToggle(options,id,caption,item->*member);
        flags.push_back([w,member](CAlias &alias,bool apply){
            bool value=XmToggleButtonGetState(w),changed=bool(alias.*member)!=value;
            if(apply)alias.*member=value;
            return changed;
        });
        return w;
    };
    toggle("enabled","Enabled",&CAlias::bEnabled);
    Widget ignore=toggle("ignoreCase","Ignore case",&CAlias::bIgnoreCase);
    Widget regex=toggle("regexp","Regular expression",&CAlias::bRegexp);
    Widget expand=toggle("expand","Expand variables",&CAlias::bExpandVariables);
    toggle("keep","Keep evaluating",&CAlias::bKeepEvaluating);
    toggle("once","One shot",&CAlias::bOneShot);
    toggle("echo","Echo alias",&CAlias::bEchoAlias);
    toggle("omitLog","Omit from log",&CAlias::bOmitFromLog);
    toggle("omitOutput","Omit from output",&CAlias::bOmitFromOutput);
    toggle("omitHistory","Omit from command history",&CAlias::bOmitFromCommandHistory);
    toggle("menu","Menu",&CAlias::bMenu);
    toggle("temporary","Temporary",&CAlias::bTemporary);
    mapButton(fields,"convert","Convert to regular expression",[&]{
        if(XmToggleButtonGetState(regex))return;
        setText(match,encoding(ConvertToRegularExpression(mapValue(match)).str(),"UTF-8",nl_langinfo(CODESET)));
        XmToggleButtonSetState(regex,True,False);
    });
    mapButton(fields,"reverse","Reverse speedwalk",[&]{
        CString result=world->DoReverseSpeedwalk(mapValue(send));
        if(!result.IsEmpty()&&result[0]=='*')message(dialog,result.Mid(1).str());
        else setText(send,encoding(result.str(),"UTF-8",nl_langinfo(CODESET)));
    });
    styleDialog(dialog,title);string result=key;
    auto trimmed=[&](Widget w){CString s=mapValue(w);s.TrimLeft();s.TrimRight();return s;};
    while(dialogAccepted(dialog)){
        if(!key.empty()&&(!world->m_AliasMap.Lookup(key.c_str(),item)||item->nUpdateNumber!=version||item->bIncluded||item->bExecutingScript)){
            message(owner,"This alias changed while it was being edited. Reopen it to see its current value.");break;
        }
        CString pattern=mapValue(match),contents=mapValue(send),label=trimmed(name),proc=trimmed(script);
        CString grp=trimmed(group),var=trimmed(variable),seq=trimmed(sequence);
        Widget choice=nullptr;XtVaGetValues(dest,XmNmenuHistory,&choice,NULL);
        int target=std::find(choices.begin(),choices.end(),choice)-choices.begin();
        char *end=nullptr;long order=strtol(seq,&end,10);
        if(seq.IsEmpty()||*end||order<0||order>10000||target>=eSendToLast){message(dialog,"Choose a destination and a sequence between 0 and 10000.");continue;}
        bool regular=XmToggleButtonGetState(regex);
        if(pattern.IsEmpty()||(!regular&&pattern.Find("**")>=0)){message(dialog,"Enter an alias match without adjacent wildcard asterisks.");continue;}
        auto invalid=[](const CString &text,bool multiline){
            for(unsigned char c:text.str())if(c<16&&!(multiline&&(c=='\n'||c=='\r'||c=='\t')))return true;
            return false;
        };
        if(invalid(pattern,false)||invalid(contents,true)){message(dialog,"Match or send text contains an invalid control character.");continue;}
        if((!label.IsEmpty()&&CheckLabel(label))||(!proc.IsEmpty()&&CheckLabel(proc,true))||
           (!var.IsEmpty()&&CheckLabel(var))||(target==eSendToVariable&&var.IsEmpty())){
            message(dialog,"Check the alias label, script and variable names.");continue;
        }
        if(contents.IsEmpty()&&proc.IsEmpty()){message(dialog,"Enter send text or a script subroutine.");continue;}
        if(target==eSendToSpeedwalk&&contents.Find('%')<0&&(!XmToggleButtonGetState(expand)||contents.Find('@')<0)){
            CString walk=world->DoEvaluateSpeedwalk(contents);
            if(!walk.IsEmpty()&&walk[0]=='*'){message(dialog,walk.Mid(1).str());continue;}
        }
        if(contents==shown)contents=original;
        else{contents.Replace("\r\n","\n");contents.Replace("\n","\r\n");}
        bool changed=key.empty()||item->name!=pattern||item->contents!=contents||item->strLabel!=label||
            item->strProcedure!=proc||item->strVariable!=var||item->strGroup!=grp||item->iSequence!=order||item->iSendTo!=target;
        for(auto &flag:flags)if(flag(*item,false))changed=true;
        if(!changed)break;
        CString lookup=label;lookup.MakeLower();
        if(lookup.IsEmpty()){
            if(!key.empty()&&item->strLabel.IsEmpty())lookup=key.c_str();
            else lookup.Format("*alias%s",(LPCTSTR)App.GetUniqueString());
        }
        CAlias *other=nullptr;
        if(world->m_AliasMap.Lookup(lookup,other)&&other!=item){message(dialog,"This alias label is already in use.");continue;}
        int modifiers=XmToggleButtonGetState(ignore)?PCRE_CASELESS:0;
#if ALIASES_USE_UTF8
        if(world->m_bUTF_8)modifiers|=PCRE_UTF8;
#endif
        std::unique_ptr<t_regexp> compiled;
        try{compiled.reset(regcomp(regular?pattern:ConvertToRegularExpression(pattern),modifiers));}
        catch(CException *e){message(dialog,e->what());e->Delete();continue;}
        CString warning;
        DISPID procedure=DISPID_UNKNOWN;
        if(!proc.IsEmpty()&&world->GetScriptEngine())procedure=world->GetProcedureDispid(proc,"Alias",label,warning);
        if(key.empty())item=new CAlias;
        if(lookup.str()!=key){
            world->m_AliasMap.SetAt(lookup,item);
            if(!key.empty())world->m_AliasMap.RemoveKey(key.c_str());
        }
        item->strInternalName=lookup;item->name=pattern;item->contents=contents;item->strLabel=label;item->strProcedure=proc;
        item->strGroup=grp;item->strVariable=var;item->iSequence=order;item->iSendTo=target;
        for(auto &flag:flags)flag(*item,true);
        delete item->regexp;item->regexp=compiled.release();item->dispid=procedure;
        item->nUpdateNumber=App.GetUniqueNumber();world->SortAliases();
        if(!item->bTemporary)world->SetModifiedFlag();
        result=lookup.str();if(!warning.IsEmpty())message(owner,warning.str());break;
    }
    XtDestroyWidget(dialog);return result;
}

bool usesDefaultAliases() const{return world&&world->m_bUseDefaultAliases&&!defaultAliasesFile.empty();}

static void aliasFilterInfo(lua_State *L,mushworld::CAlias *alias){
    using namespace mushworld;
    FilterInfo info{L};
    info.flag("echo_alias",alias->bEchoAlias);
    info.flag("enabled",alias->bEnabled);
    info.flag("expand_variables",alias->bExpandVariables);
    info.text("group",alias->strGroup.str());
    info.flag("ignore_case",alias->bIgnoreCase);
    info.flag("keep_evaluating",alias->bKeepEvaluating);
    info.text("match",alias->name.str());
    info.flag("menu",alias->bMenu);
    info.text("name",alias->strLabel.str());
    info.flag("omit_from_command_history",alias->bOmitFromCommandHistory);
    info.flag("omit_from_log",alias->bOmitFromLog);
    info.flag("omit_from_output",alias->bOmitFromOutput);
    info.flag("one_shot",alias->bOneShot);
    info.flag("regexp",alias->bRegexp);
    info.text("script",alias->strProcedure.str());
    info.text("send",alias->contents.str());
    info.number("send_to",alias->iSendTo);
    info.number("sequence",alias->iSequence);
    info.number("user",alias->iUserOption);
    info.text("variable",alias->strVariable.str());
    info.number("invocation_count",alias->nInvocationCount);
    info.number("times_matched",alias->nMatched);
    info.flag("temporary",alias->bTemporary);
    info.flag("included",alias->bIncluded);
    if(time_t matched=alias->tWhenMatched.GetTime()){
        char stamp[128];struct tm tm;
        if(localtime_r(&matched,&tm)&&strftime(stamp,sizeof stamp,"%x %X",&tm))info.text("when_matched",stamp);
    }
    info.flag("script_valid",alias->dispid!=DISPID_UNKNOWN);
    if(auto *rx=alias->regexp){
        info.number("match_count",rx->m_iCount);info.text("last_match",rx->m_sTarget);
        if(!rx->m_program)info.number("execution_error",rx->m_iExecutionError);
        if(App.m_iCounterFrequency)info.number("execution_time",double(rx->iTimeTaken)/App.m_iCounterFrequency);
        info.number("match_attempts",rx->m_iMatchAttempts);
    }
}

void aliasSettings(){
    using namespace mushworld;
    if(!world)return;
    Widget dialog=mapDialog(shell,"aliases","Aliases");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("contents",xmRowColumnWidgetClass,dialog,NULL);
    Widget enable=mapToggle(box,"enableAliases","Enable aliases",world->m_enable_aliases);
    Widget defaults=mapToggle(box,"useDefaultAliases","Override with default aliases",world->m_bUseDefaultAliases);
    XtSetSensitive(defaults,!defaultAliasesFile.empty());
    Widget list=XmCreateScrolledList(box,const_cast<char*>("aliasList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmEXTENDED_SELECT,NULL);XtManageChild(list);
    Widget filterRow=XtVaCreateManagedWidget("filterControls",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget filter=mapToggle(filterRow,"filter","Filter",false);
    Widget summary=XtVaCreateManagedWidget("summary",xmLabelWidgetClass,filterRow,NULL);
    std::vector<string> keys;
    std::function<void()> sensitivity;
    auto refresh=[&](const string &selection){
        XmListDeleteAllItems(list);keys.clear();
        std::vector<string> visible;
        size_t hidden=filterList(visible,world->m_AliasMap,filter,world->m_strAliasesFilter,"Alias filter",aliasFilterInfo);
        std::set<string> included(visible.begin(),visible.end());
        for(unsigned i=0;i<world->m_AliasArray.GetSize();++i){
            CAlias *item=world->m_AliasArray[i];
            auto found=world->m_AliasRevMap.find(item);if(found==world->m_AliasRevMap.end())continue;
            if(!included.count(found->second))continue;
            keys.push_back(found->second);
            string row=std::to_string(item->iSequence)+"    "+item->name.str()+"    "+item->strLabel.str()+"    "+item->strGroup.str();
            XmString str=label(encoding(row,"UTF-8",nl_langinfo(CODESET)));XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(keys.back()==selection)XmListSelectPos(list,keys.size(),False);
        }
        listFilterSummary(summary,keys.size(),hidden);if(sensitivity)sensitivity();
    };
    auto selected=[&](){
        int *positions=nullptr,count=0;std::vector<string> selection;
        if(XmListGetSelectedPos(list,&positions,&count)){
            for(int i=0;i<count;++i)if(positions[i]>0&&size_t(positions[i])<=keys.size())selection.push_back(keys[positions[i]-1]);
            XtFree(reinterpret_cast<char*>(positions));
        }
        return selection;
    };
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget addButton=mapButton(row,"add","Add...",[&]{refresh(editAlias(dialog,""));});
    std::function<void()> change=[&]{auto items=selected();if(!usesDefaultAliases()&&items.size()==1)refresh(editAlias(dialog,items.front()));};
    Widget changeButton=mapButton(row,"change","Change...",change);
    Widget remove=mapButton(row,"delete","Delete",[&]{
        auto selection=selected();if(selection.empty())return;
        std::map<string,long long> versions;CAlias *item=nullptr;
        for(const auto &key:selection){
            if(!world->m_AliasMap.Lookup(key.c_str(),item))continue;
            if(item->bIncluded||item->bExecutingScript){message(dialog,"An included or executing alias cannot be deleted.");return;}
            versions[key]=item->nUpdateNumber;
        }
        if(versions.empty())return;
        string prompt=versions.size()==1?"Delete alias "+versions.begin()->first+"?":"Delete "+std::to_string(versions.size())+" selected aliases?";
        if(confirmItemRemoval&&!confirmQuestion(prompt.c_str(),true))return;
        for(const auto &entry:versions)
            if(world->m_AliasMap.Lookup(entry.first.c_str(),item)&&item->nUpdateNumber==entry.second&&!item->bIncluded)
                world->DeleteAlias(entry.first.c_str());
        refresh("");
    });
    Widget copyButton=mapButton(row,"copy","Copy",[&]{
        auto selection=selected();if(selection.empty())return;
        CArchive out;world->Save_Header_XML(out,"aliases",false);
        for(const auto &key:selection){
            CAlias *item=nullptr;
            if(world->m_AliasMap.Lookup(key.c_str(),item))world->Save_One_Alias_XML(out,item);
        }
        world->Save_Footer_XML(out,"aliases");
        if(!writeClipboard(out.str().c_str(),world->m_bUTF_8))message(dialog,"Cannot copy aliases to the clipboard.");
    });
    mapButton(row,"paste","Paste",[&]{
        CString xml;if(!clipboard(xml,world->m_bUTF_8))return;
        CMemFile bytes(xml,xml.GetLength());CArchive in(&bytes,CArchive::load);
        try{if(importWorldSet(XML_ALIASES,in,false,true))refresh("");}
        catch(CException *e){message(dialog,e->what());e->Delete();}
    });
    Widget loadButton=mapButton(row,"load","Load...",[&]{itemSetFile(dialog,XML_ALIASES,false);refresh("");});
    Widget saveButton=mapButton(row,"save","Save...",[&]{itemSetFile(dialog,XML_ALIASES,true);});
    auto invoke=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    std::function<void()> reload=[&]{refresh("");};
    XtAddCallback(filter,XmNvalueChangedCallback,invoke,&reload);
    mapButton(filterRow,"editFilter","Edit filter...",[&]{
        if(editListFilter(dialog,"aliasFilter","Edit alias filter",world->m_strAliasesFilter))refresh("");
    });
    Widget query=mapField(box,"findText","Find in aliases","");
    mapButton(box,"findNext","Find Next",[&]{
        CString needle=mapValue(query);needle.MakeLower();if(needle.IsEmpty())return;
        auto items=selected();auto last=items.empty()?keys.end():std::find(keys.begin(),keys.end(),items.back());
        size_t start=last==keys.end()?0:size_t(last-keys.begin()+1);
        for(size_t n=0;n<keys.size();++n){
            size_t index=(start+n)%keys.size();CAlias *item=nullptr;
            if(!world->m_AliasMap.Lookup(keys[index].c_str(),item))continue;
            CString text=item->name+"\t"+item->contents+"\t"+item->strLabel+"\t"+item->strGroup+"\t"+item->strProcedure;
            text.MakeLower();
            if(text.Find(needle)>=0){
                XmListDeselectAllItems(list);XmListSelectPos(list,index+1,False);XmListSetPos(list,index+1);sensitivity();return;
            }
        }
        message(dialog,"No matching alias.");
    });
    auto move=[&](int direction){
        auto selection=selected();CAlias *item=nullptr;
        if(selection.size()!=1||usesDefaultAliases()||!world->m_AliasMap.Lookup(selection.front().c_str(),item))return;
        int sequence=item->iSequence,nearest=-1;bool same=false;
        for(unsigned i=0;i<world->m_AliasArray.GetSize();++i){
            auto *peer=world->m_AliasArray[i];if(peer==item)continue;
            int n=peer->iSequence;
            if(n==sequence)same=true;
            else if(direction<0&&n<sequence)nearest=n;
            else if(direction>0&&n>sequence&&nearest<0)nearest=n;
        }
        if(same)nearest=sequence+direction;
        if(nearest<0||nearest>10000){message(dialog,direction<0?"Cannot move this alias up.":"Cannot move this alias down.");return;}
        item->iSequence=nearest;item->nUpdateNumber=App.GetUniqueNumber();
        world->SortAliases();world->SetModifiedFlag();refresh(selection.front());
    };
    Widget up=mapButton(filterRow,"up","Move Up",[&]{move(-1);});
    Widget down=mapButton(filterRow,"down","Move Down",[&]{move(1);});
    std::function<void()> enabled=[&]{world->m_enable_aliases=XmToggleButtonGetState(enable);world->SetModifiedFlag();};
    sensitivity=[&]{
        bool local=!usesDefaultAliases();size_t count=selected().size();
        XtSetSensitive(addButton,local);XtSetSensitive(loadButton,local);
        XtSetSensitive(changeButton,local&&count==1);XtSetSensitive(remove,local&&count>0);
        XtSetSensitive(up,local&&count==1);XtSetSensitive(down,local&&count==1);
        XtSetSensitive(copyButton,local&&count>0);XtSetSensitive(saveButton,!keys.empty());
    };
    XtAddCallback(list,XmNextendedSelectionCallback,invoke,&sensitivity);
    std::function<void()> selectDefaults=[&]{
        bool use=XmToggleButtonGetState(defaults);
        if(use&&!world->m_AliasMap.IsEmpty()&&!confirmQuestion("Replace this world's aliases with the default set next time you open it?",true)){
            XmToggleButtonSetState(defaults,False,False);return;
        }
        world->m_bUseDefaultAliases=use;world->SetModifiedFlag();sensitivity();
    };
    XtAddCallback(defaults,XmNvalueChangedCallback,invoke,&selectDefaults);sensitivity();
    XtAddCallback(enable,XmNvalueChangedCallback,invoke,&enabled);
    XtAddCallback(list,XmNdefaultActionCallback,invoke,&change);
    refresh("");styleDialog(dialog,"Aliases");dialogAccepted(dialog);XtDestroyWidget(dialog);
}
