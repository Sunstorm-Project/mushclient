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
    Widget pane=XmCreatePulldownMenu(options,const_cast<char*>("destinations"),nullptr,0);
    Widget dest=XmCreateOptionMenu(options,const_cast<char*>("sendTo"),nullptr,0);
    const char *destinations[]={"World","Command","Output","Status","Notepad (new)","Notepad (append)","Log file","Notepad (replace)","Command queue","Variable","Execute","Speedwalk","Script","Immediate","Script (after omit)"};
    static_assert(sizeof(destinations)/sizeof(*destinations)==eSendToLast,"alias destinations");
    std::vector<Widget> choices;
    for(const char *caption:destinations){
        Widget choice=XtVaCreateManagedWidget("destination",xmPushButtonWidgetClass,pane,NULL);
        setLabel(choice,caption);choices.push_back(choice);
    }
    XtVaSetValues(dest,XmNsubMenuId,pane,XmNmenuHistory,choices.at(item->iSendTo<choices.size()?item->iSendTo:0),NULL);
    setLabel(XmOptionLabelGadget(dest),"Send to");XtManageChild(dest);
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

void aliasSettings(){
    using namespace mushworld;
    if(!world)return;
    Widget dialog=mapDialog(shell,"aliases","Aliases");
    XtUnmanageChild(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON));
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("contents",xmRowColumnWidgetClass,dialog,NULL);
    Widget enable=mapToggle(box,"enableAliases","Enable aliases",world->m_enable_aliases);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("aliasList"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNwidth,500,XmNselectionPolicy,XmBROWSE_SELECT,NULL);XtManageChild(list);
    std::vector<string> keys;
    auto refresh=[&](const string &selection){
        XmListDeleteAllItems(list);keys.clear();
        for(unsigned i=0;i<world->m_AliasArray.GetSize();++i){
            CAlias *item=world->m_AliasArray[i];
            auto found=world->m_AliasRevMap.find(item);if(found==world->m_AliasRevMap.end())continue;
            keys.push_back(found->second);
            string row=std::to_string(item->iSequence)+"    "+item->name.str()+"    "+item->strLabel.str()+"    "+item->strGroup.str();
            XmString str=label(encoding(row,"UTF-8",nl_langinfo(CODESET)));XmListAddItemUnselected(list,str,0);XmStringFree(str);
            if(keys.back()==selection)XmListSelectPos(list,keys.size(),False);
        }
    };
    auto selected=[&](){
        int *positions=nullptr,count=0;string key;
        if(XmListGetSelectedPos(list,&positions,&count)){
            if(count&&positions[0]>0&&size_t(positions[0])<=keys.size())key=keys[positions[0]-1];
            XtFree(reinterpret_cast<char*>(positions));
        }
        return key;
    };
    Widget row=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(row,"add","Add...",[&]{refresh(editAlias(dialog,""));});
    std::function<void()> change=[&]{string key=selected();if(!key.empty())refresh(editAlias(dialog,key));};
    mapButton(row,"change","Change...",change);
    mapButton(row,"delete","Delete",[&]{
        string key=selected();CAlias *item=nullptr;
        if(key.empty()||!world->m_AliasMap.Lookup(key.c_str(),item))return;
        if(item->bIncluded||item->bExecutingScript){message(dialog,"This alias is included or executing and cannot be deleted.");return;}
        auto version=item->nUpdateNumber;
        if(confirmItemRemoval&&!confirmQuestion(("Delete alias "+item->name.str()+"?").c_str(),true))return;
        if(world->m_AliasMap.Lookup(key.c_str(),item)&&item->nUpdateNumber==version&&!item->bIncluded)world->DeleteAlias(key.c_str());
        refresh("");
    });
    auto invoke=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    std::function<void()> enabled=[&]{world->m_enable_aliases=XmToggleButtonGetState(enable);world->SetModifiedFlag();};
    XtAddCallback(enable,XmNvalueChangedCallback,invoke,&enabled);
    XtAddCallback(list,XmNdefaultActionCallback,invoke,&change);
    refresh("");styleDialog(dialog,"Aliases");dialogAccepted(dialog);XtDestroyWidget(dialog);
}
