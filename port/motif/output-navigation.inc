bool recallInProgress=false;
long lastGoTo=1;
string lastRecall;
bool recallCase=false,recallRegexp=false,recallCommands=true,recallServer=true,recallNotes=true;

void goToLine(){
    if(!world || !world->GetLinesInBufferCount())return;
    Widget dialog=mapDialog(shell,"goToLine","Go To Line");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget target=mapField(box,"line","Line number",std::to_string(lastGoTo));
    styleDialog(dialog,"Go To Line");
    while(dialogAccepted(dialog)){
        long line;
        const long count=world->GetLinesInBufferCount();
        if(!transferNumber(target,1,line,count)){
            message(dialog,"Enter a line number from 1 to "+std::to_string(count)+".");
            continue;
        }
        lastGoTo=line;
        const int row=line-1;
        outputSelection=std::make_pair(OutputPosition{row,0},OutputPosition{row+1,0});
        if(line==count)outputSelection->second={row,SIZE_MAX};
        selectedOutputLine=row;
        highlightOutputLine=false;
        if(row<top || row>=top+visibleRows)top=std::max(0,row-visibleRows/2);
        outputPaused=true;
        updateScroll();
        redraw();
        break;
    }
    XtDestroyWidget(dialog);
}

void showRecall(const string &query,bool matchCase,bool regexp,bool commands,bool server,bool notes,long count){
    auto &doc=*world;
    Widget progressDialog=nullptr;
    bool cancelled=false;
    std::function<bool(long,long)> progress;
    if(doc.GetLinesInBufferCount()>500){
        progressDialog=XmCreateWorkingDialog(shell,const_cast<char*>("recallProgress"),nullptr,0);
        XtVaSetValues(progressDialog,XmNdialogStyle,XmDIALOG_FULL_APPLICATION_MODAL,NULL);
        XtVaSetValues(XtParent(progressDialog),XmNdeleteResponse,XmUNMAP,NULL);
        XtUnmanageChild(XmMessageBoxGetChild(progressDialog,XmDIALOG_OK_BUTTON));
        XtUnmanageChild(XmMessageBoxGetChild(progressDialog,XmDIALOG_HELP_BUTTON));
        auto cancel=[](Widget,XtPointer data,XtPointer){*static_cast<bool*>(data)=true;};
        XtAddCallback(progressDialog,XmNcancelCallback,cancel,&cancelled);
        XtAddCallback(progressDialog,XmNunmapCallback,cancel,&cancelled);
        styleDialog(progressDialog,"Recalling Text");
        recallInProgress=true;
        XtManageChild(progressDialog);

        progress=[&](long done,long total){
            XmString text=label(std::to_string(done)+" of "+std::to_string(total)+" lines searched");
            XtVaSetValues(progressDialog,XmNmessageString,text,NULL);
            XmStringFree(text);
            // Process dialog input and painting while socket and timer callbacks
            // wait for the search to finish, so the live output indices stay valid.
            for(int events=0;events<32 && !cancelled && (XtAppPending(context)&XtIMXEvent);++events)
                XtAppProcessEvent(context,XtIMXEvent);
            return !cancelled;
        };
    }
    CString recalled;
    CString errorText;
    try{
        recalled=doc.RecallText(query.c_str(),matchCase,regexp,commands,server,notes,count,
            doc.m_strRecallLinePreamble,progress);
    }catch(CException *error){
        errorText=error->what();
        error->Delete();
    }catch(const std::exception &error){
        errorText=error.what();
    }
    const bool wasCancelled=cancelled;
    if(progressDialog)XtDestroyWidget(progressDialog);
    recallInProgress=false;
    if(!errorText.IsEmpty())message(shell,errorText.str());
    else if(!recalled.IsEmpty())note("Recall: "+query,recalled.str(),false,true,true,true,false);
    else if(!wasCancelled)message(shell,"Text not found in the output buffer.");
}

void recallOutput(){
    if(recallInProgress || !world || !world->GetLinesInBufferCount())return;
    const auto selected=selectedOutputText();
    if(!selected.empty() && selected.find("\r\n")==string::npos){
        showRecall(selected,false,false,true,true,true,0);
        return;
    }
    Widget dialog=mapDialog(shell,"recallOutput","Recall Text");
    Widget box=XtVaCreateManagedWidget("options",xmRowColumnWidgetClass,dialog,NULL);
    Widget query=mapField(box,"query","Find text",lastRecall);
    Widget lines=mapField(box,"lines","Lines to search (0 for all)",std::to_string(world->GetLinesInBufferCount()));
    Widget preamble=mapField(box,"preamble","Line preamble",world->m_strRecallLinePreamble.str());
    Widget matchCase=mapToggle(box,"matchCase","Match case",recallCase);
    Widget regexp=mapToggle(box,"regexp","Regular expression",recallRegexp);
    Widget commands=mapToggle(box,"commands","Commands",recallCommands);
    Widget server=mapToggle(box,"server","World output",recallServer);
    Widget notes=mapToggle(box,"notes","Notes",recallNotes);
    styleDialog(dialog,"Recall Text");
    while(dialogAccepted(dialog)){
        long count;
        const CString text=mapValue(query);
        if(text.IsEmpty() || !transferNumber(lines,0,count,world->GetLinesInBufferCount())){
            message(dialog,"Enter search text and a valid line count.");
            continue;
        }
        lastRecall=text.str();
        recallCase=XmToggleButtonGetState(matchCase);
        recallRegexp=XmToggleButtonGetState(regexp);
        recallCommands=XmToggleButtonGetState(commands);
        recallServer=XmToggleButtonGetState(server);
        recallNotes=XmToggleButtonGetState(notes);
        const CString prefix=mapValue(preamble);
        if(world->m_strRecallLinePreamble!=prefix){
            world->m_strRecallLinePreamble=prefix;
            world->SetModifiedFlag();
        }
        XtDestroyWidget(dialog);
        showRecall(lastRecall,recallCase,recallRegexp,recallCommands,recallServer,recallNotes,count);
        return;
    }
    XtDestroyWidget(dialog);
}
