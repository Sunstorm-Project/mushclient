Widget spellDialogParent=nullptr;

void spellCheckNotepad(Notepad &pad){
    if(!world || hasModalTool() || !XmTextGetEditable(pad.editor))return;
    const string original=getText(pad.editor);
    if(original.empty())return;
    XmTextPosition first,last;
    if(!XmTextGetSelectionPosition(pad.editor,&first,&last)){
        first=0;
        last=XmTextGetLastPosition(pad.editor);
    }
    const auto start=localBytePosition(original,first);
    const auto end=localBytePosition(original,last);
    const auto text=encoding(original.substr(start,end-start),nl_langinfo(CODESET),"UTF-8");
    struct RestoreParent {
        Widget &value;
        Widget saved;
        ~RestoreParent(){value=saved;}
    } restore{spellDialogParent,spellDialogParent};
    spellDialogParent=pad.shell;
    const auto checked=world->SpellCheckDlg(text.c_str());
    if(checked.vt!=mushworld::VT_BSTR ||
       std::find(notepads.begin(),notepads.end(),&pad)==notepads.end() ||
       getText(pad.editor)!=original)return;
    const auto local=encoding(checked.bstrVal.str(),"UTF-8",nl_langinfo(CODESET));
    XmTextReplace(pad.editor,first,last,const_cast<char*>(local.c_str()));
    XmTextSetInsertionPosition(pad.editor,first+localCharacterCount(local));
}

void bindSpellCheck(mushworld::WorldOptions &doc){
    const CString installed=CString(installedDataDirectory)+"spell/";
    const CString local=Make_Absolute_Path("spell/");
    if(access(installed+"spellchecker.lua",R_OK)==0)doc.spellAssetsDirectory=installed;
    else if(access(local+"spellchecker.lua",R_OK)==0)doc.spellAssetsDirectory=local;
    const char *home=getenv("HOME");
    doc.spellStateDirectory=Make_Absolute_Path(CString(home && *home ? home : ".")+"/.mushclient-spell/");
    doc.onSpellCheckDialog=[this](const string &word,const vector<string> &suggestions){
        return spellCheckDialog(word,suggestions);
    };
}

std::optional<std::pair<string,string>> spellCheckDialog(const string &word,const vector<string> &suggestions){
    Widget dialog=mapDialog(spellDialogParent?spellDialogParent:shell,"spellCheckDialog","Spell Check");
    Widget fields=XtVaCreateManagedWidget("spellCheck",xmRowColumnWidgetClass,dialog,NULL);
    Widget replacement=mapField(fields,"replacement","Word",word);
    setLabel(XtVaCreateManagedWidget("suggestionsLabel",xmLabelWidgetClass,fields,NULL),"Suggestions");
    Widget list=XmCreateScrolledList(fields,const_cast<char*>("suggestions"),nullptr,0);
    XtVaSetValues(list,XmNvisibleItemCount,8,XmNselectionPolicy,XmBROWSE_SELECT,NULL);
    for(const auto &suggestion:suggestions){
        XmString item=label(encoding(suggestion,"UTF-8",nl_langinfo(CODESET)));
        XmListAddItemUnselected(list,item,0);
        XmStringFree(item);
    }
    XtManageChild(list);
    if(!suggestions.empty())XmListSelectPos(list,1,False);
    string action;
    auto accept=[&](const char *choice){
        action=choice;
        XtCallCallbacks(dialog,XmNokCallback,nullptr);
    };
    Widget actions=XtVaCreateManagedWidget("spellActions",xmRowColumnWidgetClass,fields,
        XmNorientation,XmHORIZONTAL,NULL);
    mapButton(actions,"ignore","Ignore",[&]{accept("ignore");});
    mapButton(actions,"ignoreAll","Ignore All",[&]{accept("ignoreall");});
    mapButton(actions,"add","Add",[&]{accept("add");});
    Widget changeAll=mapButton(actions,"changeAll","Change All",[&]{accept("changeall");});
    Widget change=XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON);
    setLabel(change,"Change");
    auto selectedWord=[&](){
        string value=mapValue(replacement).str();
        if(value!=word)return value;
        int *positions=nullptr,count=0;
        if(XmListGetSelectedPos(list,&positions,&count)){
            const auto index=std::size_t(positions[0]-1);
            XtFree(reinterpret_cast<char*>(positions));
            if(index<suggestions.size())return suggestions[index];
        }
        return value;
    };
    std::function<void()> refresh=[&]{
        const auto candidate=selectedWord();
        const bool canChange=!candidate.empty() && candidate!=word;
        XtSetSensitive(change,canChange);
        XtSetSensitive(changeAll,canChange);
    };
    const auto run=[](Widget,XtPointer data,XtPointer){(*static_cast<std::function<void()>*>(data))();};
    XtAddCallback(replacement,XmNvalueChangedCallback,run,&refresh);
    XtAddCallback(list,XmNbrowseSelectionCallback,run,&refresh);
    XtAddCallback(list,XmNdefaultActionCallback,[](Widget,XtPointer data,XtPointer){
        Widget popup=static_cast<Widget>(data);
        if(XtIsSensitive(XmSelectionBoxGetChild(popup,XmDIALOG_OK_BUTTON)))
            XtCallCallbacks(popup,XmNokCallback,nullptr);
    },dialog);
    styleDialog(dialog,"Spell Check");
    refresh();
    const bool previous=inputToolOpen;
    inputToolOpen=true;
    const bool accepted=dialogAccepted(dialog,replacement);
    if(action.empty())action="change";
    const string result=action=="change" || action=="changeall" ? selectedWord() : word;
    XtDestroyWidget(dialog);
    inputToolOpen=previous;
    if(!accepted)return std::nullopt;
    return std::make_pair(action,result);
}
