bool historyOpen=false;
CString historyQuery;
bool historyMatchCase=false,historyRegexp=false,historyBackwards=false;

bool hasModalTool() const {
    return recallInProgress || immediateOpen || historyOpen || inputToolOpen || readingClipboard || worldSaveInProgress || scriptSavePickerOpen || progressDialogs!=0;
}

void commandHistory(){
    if(historyOpen || !world || world->commandView.m_msgList.IsEmpty())return;
    auto &doc=*world;
    auto &history=doc.commandView.m_msgList;
    std::vector<CString> rows;
    rows.reserve(history.GetCount());
    for(POSITION pos=history.GetHeadPosition();pos;)rows.push_back(history.GetNext(pos));

    Widget dialog=mapDialog(shell,"commandHistory","Command History");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_OK_BUTTON),"Recall");
    setLabel(XmSelectionBoxGetChild(dialog,XmDIALOG_CANCEL_BUTTON),"Close");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Arg sizing;XtSetArg(sizing,XmNlistSizePolicy,XmCONSTANT);
    Widget list=XmCreateScrolledList(box,const_cast<char*>("commands"),&sizing,1);
    XtVaSetValues(list,XmNvisibleItemCount,10,XmNselectionPolicy,XmBROWSE_SELECT,XmNwidth,520,NULL);
    for(const auto &command:rows){
        string preview=command.str().substr(0,command.str().find_first_of("\r\n"));
        if(preview.size()>64){
            size_t end=64;
            while((preview[end]&0xc0)==0x80)--end;
            preview.resize(end);
            preview+="...";
        }
        XmString text=label(encoding(preview,"UTF-8",nl_langinfo(CODESET)));
        XmListAddItemUnselected(list,text,0);
        XmStringFree(text);
    }
    XtManageChild(list);
    Widget preview=mapField(box,"preview","Selected command","",3,false);
    auto selected=[&]{
        int *positions=nullptr,count=0;
        if(!XmListGetSelectedPos(list,&positions,&count))return -1;
        const int index=positions[0]-1;
        XtFree(reinterpret_cast<char*>(positions));
        return index;
    };
    std::function<void()> showSelection=[&]{
        const int index=selected();
        setText(preview,index<0?"":encoding(rows[index].str(),"UTF-8",nl_langinfo(CODESET)));
    };
    XtAddCallback(list,XmNbrowseSelectionCallback,[](Widget,XtPointer data,XtPointer){
        (*static_cast<std::function<void()>*>(data))();
    },&showSelection);
    XtAddCallback(list,XmNdefaultActionCallback,[](Widget,XtPointer data,XtPointer){
        XtCallCallbacks(static_cast<Widget>(data),XmNokCallback,nullptr);
    },dialog);
    XmListSelectPos(list,int(rows.size()),False);
    XmListSetBottomPos(list,int(rows.size()));
    showSelection();

    Widget search=mapField(box,"search","Find",historyQuery.str());
    Widget options=XtVaCreateManagedWidget("searchOptions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    Widget matchCase=mapToggle(options,"matchCase","Match case",historyMatchCase);
    Widget regexp=mapToggle(options,"regexp","Regular expression",historyRegexp);
    Widget backwards=mapToggle(options,"backwards","Backwards",historyBackwards);
    auto find=[&](bool again){
        const CString query=mapValue(search);
        if(query.IsEmpty())return;
        historyQuery=query;
        historyMatchCase=XmToggleButtonGetState(matchCase);
        historyRegexp=XmToggleButtonGetState(regexp);
        historyBackwards=XmToggleButtonGetState(backwards);
        std::unique_ptr<mushregexp::t_regexp> pattern;
        if(historyRegexp){
            try{
                pattern.reset(mushregexp::regcomp(query,(historyMatchCase?0:PCRE_CASELESS)|(doc.m_bUTF_8?PCRE_UTF8:0)));
            }catch(CException *error){
                message(dialog,error->what());
                error->Delete();
                return;
            }
        }
        CString needle=query;
        if(!historyMatchCase && !pattern)needle.MakeLower();
        const int count=rows.size(),step=historyBackwards?-1:1;
        const int start=again && selected()>=0?selected()+step:historyBackwards?count-1:0;
        for(int i=start;i>=0 && i<count;i+=step){
            CString candidate=rows[i];
            if(!historyMatchCase && !pattern)candidate.MakeLower();
            if(pattern?mushregexp::regexec(pattern.get(),candidate):candidate.Find(needle)>=0){
                XmListSelectPos(list,i+1,True);
                XmListSetPos(list,i+1);
                return;
            }
        }
        XmListDeselectAllItems(list);
        showSelection();
        message(dialog,"Command not found.");
    };
    Widget actions=XtVaCreateManagedWidget("actions",xmRowColumnWidgetClass,box,XmNorientation,XmHORIZONTAL,NULL);
    mapButton(actions,"find","Find",[&]{find(false);});
    mapButton(actions,"findNext","Find Next",[&]{find(true);});
    mapButton(actions,"send","Do",[&]{
        const int index=selected();
        if(index<0)return;
        try{doc.commandView.SendCommand(rows[index],TRUE);}
        catch(CException *error){message(dialog,error->what());error->Delete();}
    });
    mapButton(actions,"notepad","Notepad",[&]{
        const int index=selected();
        if(index>=0)note("Notepad: "+doc.m_mush_name.str(),rows[index].str(),false,true,true,true);
    });
    styleDialog(dialog,"Command History");
    historyOpen=true;
    while(dialogAccepted(dialog)){
        const int index=selected();
        if(index<0 || doc.commandView.CheckTyping(&doc,rows[index]))continue;
        doc.commandView.SetCommand(rows[index]);
        XmProcessTraversal(input,XmTRAVERSE_CURRENT);
        break;
    }
    XtDestroyWidget(dialog);
    historyOpen=false;
}
